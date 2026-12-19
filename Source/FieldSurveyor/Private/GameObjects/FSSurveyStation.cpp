#include "GameObjects/FSSurveyStation.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "FGCharacterPlayer.h"
#include "FGDismantleInterface.h"
#include "FGInventoryComponent.h"
#include "FGPowerConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "FieldSurveyor.h"
#include "GameObjects/FSArt.h"
#include "GameObjects/FSItems.h"
#include "Hologram/FGBuildableHologram.h"
#include "Infrastructure/FSDismantling.h"
#include "Net/UnrealNetwork.h"
#include "Presentation/FSSurveyStationWidget.h"
#include "Survey/FSSurveySubsystem.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using namespace FieldSurveyor;

namespace
{
	// The art (Scripts/Art/blender_build.py): the cabinet, the dish, which turns on its own, and a
	// lamp's lens, which the station lights by swapping its material.
	const TCHAR* const CabinetArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyStation.SM_FSSurveyStation");
	const TCHAR* const DishArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyDish.SM_FSSurveyDish");
	const TCHAR* const LampArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyLamp.SM_FSSurveyLamp");
	// A lamp's material for each StatusLight: off, red, amber, green (Scripts/Art/unreal_import.py).
	const TCHAR* const LampMaterialArt[] = {
		TEXT("/FieldSurveyor/Art/Materials/MI_FSLampOff.MI_FSLampOff"),
		TEXT("/FieldSurveyor/Art/Materials/MI_FSLampRed.MI_FSLampRed"),
		TEXT("/FieldSurveyor/Art/Materials/MI_FSAtlasLamp.MI_FSAtlasLamp"),
		TEXT("/FieldSurveyor/Art/Materials/MI_FSAtlasGlow.MI_FSAtlasGlow"),
	};
	// Loaded once with the class defaults, and kept (FSArt::Load).
	UMaterialInterface* StationLampMaterials[UE_ARRAY_COUNT(LampMaterialArt)] = {};
	// Stand-ins from the engine's basic shapes (1 m cube, cylinder and sphere) if the art is missing.
	const TCHAR* const CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const CylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const SpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");

	// The cabinet, in cm: its screen faces -X, where the player stands; the power socket is on the
	// roof, at the back. These mirror the art's numbers (blender_build.py's "C++" marks), which it builds at
	// two thirds of these and scales by ArtScale.
	constexpr double ArtScale = 1.5;
	const FVector CabinetSize(120.0, 198.0, 285.0);
	constexpr double ScreenHeight = 139.0 * ArtScale;
	constexpr double ScreenDiameter = 55.0 * ArtScale;
	constexpr double DishDiameter = 64.0 * ArtScale;
	// The dish's turntable, on the mast on top (DISH_PIVOT).
	const FVector DishPivotAt(0.0, 0.0, 202.0 * ArtScale);
	// Where power wires attach, the tip of the connector on the roof (POWER_SOCKET): up, so the
	// station can stand with its back to a wall.
	const FVector PowerSocket(35.0 * ArtScale, 0.0, 201.5 * ArtScale);
	// The control board juts out to -83 at the front, the back panels' bolts to 63; the dish
	// reaches 83 above its pivot, past the whip antennas. The roof trim's sides reach 99 (OUTER):
	// two stations side by side 2 m apart leave a centimetre between their clearances.
	const FBox ClearanceBox(FVector(-83.0, -99.5, 0.0), FVector(63.0, 99.5, 386.0));

	// The control board's slope, from the screen's foot down to its front edge (slope()), and the
	// tile lamps on it (TILE_LAMPS): GridPitch apart, GridRise above the slope.
	const FVector SlopeTop = FVector(-32.0, 0.0, 108.0) * ArtScale;
	const FVector SlopeFront = FVector(-53.2, 0.0, 98.0) * ArtScale;
	constexpr double GridPitch = 3.2 * ArtScale;
	constexpr double GridRise = 2.3 * ArtScale;
	// The status beacon on the roof's front corner, at the user's left: the lamp stretched into a
	// tall dome (BEACON_AT, BEACON_SCALE). Unreal's Y is the art's turned round.
	const FVector StatusLampAt = FVector(-37.0, -54.0, 195.5) * ArtScale;
	const FVector StatusLampScale(4.5, 4.5, 8.0);
	// The work lights under the hood and under the control board, just off their lenses (the art
	// prints these as "FS_MODEL work light"), aimed at the board's middle and at the front's slots.
	// Unitless, as the game's own flashlight is (2.8, reaching 80 m); these light what is within a
	// metre or two. Their lenses are the cabinet's MI_FSLampOff slot, lit with MI_FSWorkLight.
	const FVector HoodLightAt(-56.47, 0.0, 251.15);
	const FVector HoodLightFacing(-0.0767, 0.0, -0.9971);
	const FVector DeskLightAt(-70.55, 0.0, 130.18);
	const FVector DeskLightFacing(0.2134, 0.0, -0.9770);
	const FColor WorkLightColour(255, 226, 178);
	const TCHAR* const WorkLightLensSlot = TEXT("MI_FSLampOff");
	const TCHAR* const WorkLightArt = TEXT("/FieldSurveyor/Art/Materials/MI_FSWorkLight.MI_FSWorkLight");
	UMaterialInterface* WorkLightMaterial = nullptr;

	// The stand-in sphere, 1 m across, shrunk to a lamp's lens.
	constexpr double StandInLampScale = 0.036;

	// How often the server looks whether the station's draw has changed.
	constexpr float PowerCheckSeconds = 1.f;

	constexpr float DishTurnsPerSecond = 1.f / static_cast<float>(Domain::Sweep::ArmTurnSeconds);
	constexpr float DishFramesPerSecond = 30.f;
	// Often enough for the beacon's blink (Domain::BlinkSeconds).
	constexpr float LampCheckSeconds = 0.1f;

	UStaticMeshComponent* MakeLamp(AFSSurveyStation* Station, USceneComponent* Root, const FName Name)
	{
		UStaticMeshComponent* Lamp = Station->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Lamp->SetupAttachment(Root);
		Lamp->SetMobility(EComponentMobility::Static);
		Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lamp->SetGenerateOverlapEvents(false);
		Lamp->SetCastShadow(false);
		return Lamp;
	}

	USpotLightComponent* MakeWorkLight(AFSSurveyStation* Station, USceneComponent* Root, const FName Name,
	                                   const FVector& At, const FVector& Facing, float Intensity, float Reach,
	                                   float OuterCone)
	{
		USpotLightComponent* Light = Station->CreateDefaultSubobject<USpotLightComponent>(Name);
		Light->SetupAttachment(Root);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeLocationAndRotation(At, Facing.Rotation());
		Light->IntensityUnits = ELightUnits::Unitless;
		Light->Intensity = Intensity;
		Light->AttenuationRadius = Reach;
		Light->OuterConeAngle = OuterCone;
		Light->InnerConeAngle = OuterCone / 2.f;
		Light->LightColor = WorkLightColour;
		Light->CastShadows = false;
		Light->VolumetricScatteringIntensity = 0.f;
		// Off until the station has power (UpdateLamps).
		Light->SetVisibleFlag(false);
		return Light;
	}

	void LightLamp(UStaticMeshComponent* Lamp, Domain::StatusLight Light)
	{
		UMaterialInterface* Material = StationLampMaterials[static_cast<int32>(Light)];
		if (!Lamp || !Material)
		{
			return;
		}
		for (int32 Slot = 0; Slot < Lamp->GetNumMaterials(); ++Slot)
		{
			Lamp->SetMaterial(Slot, Material);
		}
	}

	void CopyMesh(UStaticMeshComponent* To, const UStaticMeshComponent* From)
	{
		To->SetStaticMesh(From->GetStaticMesh());
		To->SetRelativeTransform(From->GetRelativeTransform());
	}
}

AFSSurveyStation::AFSSurveyStation()
{
	// An unscaled root, so the parts are placed in centimetres whatever the cabinet's scale.
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;

	CabinetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CabinetMesh"));
	CabinetMesh->SetupAttachment(Root);
	CabinetMesh->SetMobility(EComponentMobility::Static);

	ScreenMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ScreenMesh"));
	ScreenMesh->SetupAttachment(Root);
	ScreenMesh->SetMobility(EComponentMobility::Static);

	DishPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DishPivot"));
	DishPivot->SetupAttachment(Root);
	DishPivot->SetMobility(EComponentMobility::Movable);
	DishPivot->SetRelativeLocation(DishPivotAt);

	DishMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DishMesh"));
	DishMesh->SetupAttachment(DishPivot);
	DishMesh->SetMobility(EComponentMobility::Movable);

	PowerConnection = CreateDefaultSubobject<UFGPowerConnectionComponent>(TEXT("PowerConnection"));
	PowerConnection->SetupAttachment(Root);
	PowerConnection->SetRelativeLocation(PowerSocket);

	for (int32 Index = 0; Index < Domain::TileCount; ++Index)
	{
		UStaticMeshComponent* Lamp = MakeLamp(this, Root, *FString::Printf(TEXT("TileLamp%02d"), Index));
		Lamp->SetRelativeTransform(TileLampTransform(*Domain::Tile::FromIndex(Index)));
		TileLamps.Add(Lamp);
	}
	StatusLamp = MakeLamp(this, Root, TEXT("StatusLamp"));
	StatusLamp->SetRelativeLocation(StatusLampAt);
	StatusLamp->SetRelativeScale3D(StatusLampScale);
	HoodLight = MakeWorkLight(this, Root, TEXT("HoodLight"), HoodLightAt, HoodLightFacing, 0.2f, 220.f, 50.f);
	DeskLight = MakeWorkLight(this, Root, TEXT("DeskLight"), DeskLightAt, DeskLightFacing, 0.06f, 160.f, 60.f);

	mDisplayName = LOCTEXT("SurveyStationName", "Survey Station");
	mDescription = LOCTEXT("SurveyStationDescription",
	                       "Sweeps the whole planet for resource nodes from the Space Elevator, and charts the map tile by tile.");
	mHologramClass = AFGBuildableHologram::StaticClass();
	mIsUseable = true;
	mInteractWidgetSoftClass = UFSSurveyStationWidget::StaticClass();

	// Power: a draw at rest that grows with the charted tiles, a big one more while the arm turns.
	mPowerConsumption = SweepPowerMW;
	mPowerConsumptionExponent = 1.f;
	mMinimumProducingTime = 0.f;
	mMinimumStoppedTime = 0.f;
	mCanChangePotential = false;

	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		const AFSSurveyStation* Defaults = GetDefault<AFSSurveyStation>();
		CabinetMesh->SetStaticMesh(Defaults->CabinetMesh->GetStaticMesh());
		CabinetMesh->SetRelativeTransform(Defaults->CabinetMesh->GetRelativeTransform());
		ScreenMesh->SetStaticMesh(Defaults->ScreenMesh->GetStaticMesh());
		ScreenMesh->SetRelativeTransform(Defaults->ScreenMesh->GetRelativeTransform());
		DishMesh->SetStaticMesh(Defaults->DishMesh->GetStaticMesh());
		DishMesh->SetRelativeTransform(Defaults->DishMesh->GetRelativeTransform());
		for (int32 Index = 0; Index < TileLamps.Num() && Index < Defaults->TileLamps.Num(); ++Index)
		{
			CopyMesh(TileLamps[Index], Defaults->TileLamps[Index]);
		}
		CopyMesh(StatusLamp, Defaults->StatusLamp);
		mClearanceData = Defaults->mClearanceData;
	}
}

void AFSSurveyStation::ConfigureDefaults()
{
	AFSSurveyStation* Defaults = GetMutableDefault<AFSSurveyStation>();
	FFGClearanceData Clearance;
	Clearance.ClearanceBox = ClearanceBox;
	Defaults->mClearanceData = {Clearance};

	for (int32 Light = 0; Light < UE_ARRAY_COUNT(LampMaterialArt); ++Light)
	{
		StationLampMaterials[Light] = FSArt::LoadOwnOr<UMaterialInterface>(LampMaterialArt[Light], nullptr);
	}
	WorkLightMaterial = FSArt::LoadOwnOr<UMaterialInterface>(WorkLightArt, nullptr);
	// A lamp's lens has its foot at its origin; the stand-in sphere is centred on its own.
	UStaticMesh* Lamp = FSArt::LoadOwnOr<UStaticMesh>(LampArt, nullptr);
	UStaticMesh* LampShape = Lamp ? Lamp : FSArt::Load<UStaticMesh>(SpherePath);
	const double LampScale = Lamp ? 1.0 : StandInLampScale;
	for (int32 Index = 0; Index < Defaults->TileLamps.Num(); ++Index)
	{
		Defaults->TileLamps[Index]->SetStaticMesh(LampShape);
		Defaults->TileLamps[Index]->SetRelativeScale3D(FVector(LampScale));
	}
	Defaults->StatusLamp->SetStaticMesh(LampShape);
	Defaults->StatusLamp->SetRelativeScale3D(StatusLampScale * LampScale);

	UStaticMesh* Cabinet = FSArt::LoadOwnOr<UStaticMesh>(CabinetArt, nullptr);
	UStaticMesh* Dish = FSArt::LoadOwnOr<UStaticMesh>(DishArt, nullptr);
	if (Cabinet && Dish)
	{
		// The cabinet's model holds its screen; the dish's pivot is its origin.
		Defaults->CabinetMesh->SetStaticMesh(Cabinet);
		Defaults->CabinetMesh->SetRelativeTransform(FTransform::Identity);
		Defaults->ScreenMesh->SetStaticMesh(nullptr);
		Defaults->DishMesh->SetStaticMesh(Dish);
		Defaults->DishMesh->SetRelativeTransform(FTransform::Identity);
		return;
	}

	UE_LOG(LogFieldSurveyor, Warning, TEXT("Field Surveyor: the station's art is missing, so it stands in as basic shapes"));
	UStaticMesh* Cube = FSArt::Load<UStaticMesh>(CubePath);
	UStaticMesh* Cylinder = FSArt::Load<UStaticMesh>(CylinderPath);
	if (!Cube || !Cylinder)
	{
		UE_LOG(LogFieldSurveyor, Error, TEXT("Field Surveyor: the engine's basic shapes are missing"));
		return;
	}
	// The shapes are centred on their origin: the cube is lifted onto the floor.
	Defaults->CabinetMesh->SetStaticMesh(Cube);
	Defaults->CabinetMesh->SetRelativeLocation(FVector(0.0, 0.0, CabinetSize.Z / 2.0));
	Defaults->CabinetMesh->SetRelativeScale3D(CabinetSize / 100.0);

	Defaults->ScreenMesh->SetStaticMesh(Cylinder);
	Defaults->ScreenMesh->SetRelativeLocation(FVector(-CabinetSize.X / 2.0 - 2.0, 0.0, ScreenHeight));
	Defaults->ScreenMesh->SetRelativeRotation(FRotator(90.0, 0.0, 0.0));
	Defaults->ScreenMesh->SetRelativeScale3D(FVector(ScreenDiameter / 100.0, ScreenDiameter / 100.0, 0.04));

	// Tipped back on the pivot, which stands above the cube.
	Defaults->DishMesh->SetStaticMesh(Cylinder);
	Defaults->DishMesh->SetRelativeLocation(FVector(0.0, 0.0, 20.0));
	Defaults->DishMesh->SetRelativeRotation(FRotator(30.0, 0.0, 0.0));
	Defaults->DishMesh->SetRelativeScale3D(FVector(DishDiameter / 100.0, DishDiameter / 100.0, 0.06));
}

void AFSSurveyStation::BeginPlay()
{
	Super::BeginPlay();
	// The factory hooks its power info up to its power connection; done again here in case the
	// game only does that for connections it made itself.
	if (PowerConnection && GetPowerInfo())
	{
		PowerConnection->SetPowerInfo(GetPowerInfo());
	}
	if (HasAuthority() && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(PowerTimer, this, &AFSSurveyStation::UpdatePowerDraw, PowerCheckSeconds, true);
	}
	if (GetWorld() && GetNetMode() != NM_DedicatedServer)
	{
		GetWorld()->GetTimerManager().SetTimer(LampTimer, this, &AFSSurveyStation::UpdateLamps, LampCheckSeconds, true);
	}
	UpdateLamps();
	StartDish();
}

void AFSSurveyStation::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(DishTimer);
		GetWorld()->GetTimerManager().ClearTimer(PowerTimer);
		GetWorld()->GetTimerManager().ClearTimer(LampTimer);
	}
	Super::EndPlay(Reason);
}

void AFSSurveyStation::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFSSurveyStation, mCoupons);
	DOREPLIFETIME(AFSSurveyStation, mBlueSlugs);
	DOREPLIFETIME(AFSSurveyStation, mPowerShards);
	DOREPLIFETIME(AFSSurveyStation, mYellowSlugs);
	DOREPLIFETIME(AFSSurveyStation, mPurpleSlugs);
	DOREPLIFETIME(AFSSurveyStation, mPrint);
	DOREPLIFETIME(AFSSurveyStation, mLastSweepStart);
}

Domain::PowerItemCounts AFSSurveyStation::PowerItems() const
{
	return Domain::PowerItemCounts{.BlueSlugs = mBlueSlugs, .PowerShards = mPowerShards, .YellowSlugs = mYellowSlugs,
	                                 .PurpleSlugs = mPurpleSlugs};
}

int32 AFSSurveyStation::Count(Domain::PowerItem Item) const
{
	return PowerItems().CountOf(Item);
}

int32& AFSSurveyStation::CountRef(Domain::PowerItem Item)
{
	switch (Item)
	{
	case Domain::PowerItem::PowerShard: return mPowerShards;
	case Domain::PowerItem::YellowSlug: return mYellowSlugs;
	case Domain::PowerItem::PurpleSlug: return mPurpleSlugs;
	case Domain::PowerItem::BlueSlug:
	default: return mBlueSlugs;
	}
}

void AFSSurveyStation::AddCoupons(int32 Count)
{
	FlushNetDormancy();
	mCoupons = FMath::Max(0, mCoupons + Count);
	Changed();
}

void AFSSurveyStation::AddPowerItems(Domain::PowerItem Item, int32 Count)
{
	FlushNetDormancy();
	int32& Held = CountRef(Item);
	Held = FMath::Max(0, Held + Count);
	Changed();
}

int32 AFSSurveyStation::TakeBackTo(UFGInventoryComponent* Inventory)
{
	if (!Inventory || !HasAuthority())
	{
		return 0;
	}
	int32 Moved = 0;
	if (UClass* Coupon = FSItems::Coupon(); Coupon && mCoupons > 0)
	{
		const int32 Added = Inventory->AddStack(FInventoryStack(mCoupons, Coupon), true);
		AddCoupons(-Added);
		Moved += Added;
	}
	for (const Domain::PowerItem Item : FSItems::AllPowerItems)
	{
		UClass* Class = FSItems::PowerItem(Item);
		const int32 Held = Count(Item);
		if (Class && Held > 0)
		{
			const int32 Added = Inventory->AddStack(FInventoryStack(Held, Class), true);
			AddPowerItems(Item, -Added);
			Moved += Added;
		}
	}
	return Moved;
}

Application::SweepConditions AFSSurveyStation::SweepConditions() const
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this);
	return Application::SweepConditions{
		.Uplink = Survey ? Survey->Uplink() : std::nullopt,
		.HasPower = HasPower(),
		.LastSweepStartSeconds = mLastSweepStart >= 0.0 ? std::optional<double>(mLastSweepStart) : std::nullopt,
		.BlipSeconds = Domain::BlipSecondsFor(Survey ? Survey->Research() : Domain::ResearchDone()),
	};
}

Application::SweepOutcome AFSSurveyStation::Sweep(const Domain::ResourceSet& Chosen, Application::Purse& Payer)
{
	AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this);
	if (!Survey || !HasAuthority())
	{
		return {Application::SweepResult::NoUplink};
	}
	Application::SweepOutcome Outcome = Survey->StartSweep(Chosen, SweepConditions(), Payer);
	if (Outcome.Started)
	{
		FlushNetDormancy();
		mLastSweepStart = Outcome.Started->StartSeconds;
		Changed();
		StartDish();
	}
	return Outcome;
}

AFSSurveyStation::FTabletSweep AFSSurveyStation::CheckTabletSweep(const UWorld* World, const Domain::ResourceSet& Chosen,
                                                                  const Domain::ResourceSet& Scannable, Domain::WorldPoint Player,
                                                                  int32 PowerShards, double NowSeconds)
{
	std::vector<Application::RemoteStation> Stations;
	TArray<AFSSurveyStation*> Actors;
	if (World)
	{
		for (TActorIterator<AFSSurveyStation> It(const_cast<UWorld*>(World)); It; ++It)
		{
			Stations.push_back(Application::RemoteStation{.At = {It->GetActorLocation().X, It->GetActorLocation().Y},
			                                              .Conditions = It->SweepConditions()});
			Actors.Add(*It);
		}
	}
	FTabletSweep Through;
	Through.Check = Application::CheckRemoteSweep(Chosen, Scannable, Stations, Player, PowerShards, NowSeconds);
	Through.Station = Through.Check.Station ? Actors[static_cast<int32>(*Through.Check.Station)] : nullptr;
	return Through;
}

Application::SweepOutcome AFSSurveyStation::SweepFromTablet(const UWorld* World, const Domain::ResourceSet& Chosen,
                                                            Domain::WorldPoint Player, Application::Purse& Payer)
{
	AFSSurveySubsystem* Survey = World ? AFSSurveySubsystem::Get(World) : nullptr;
	if (!Survey || !Survey->Research().Has(Domain::Research::RemoteSweep))
	{
		return {Application::SweepResult::NoStation};
	}
	const FTabletSweep Through = CheckTabletSweep(World, Chosen, Survey->Scannable(), Player, Payer.PowerShards(), Survey->NowSeconds());
	if (!Through.Station || Through.Check.Result != Application::SweepResult::Started)
	{
		return {Through.Check.Result};
	}
	return Through.Station->Sweep(Chosen, Payer);
}

Application::ChartResult AFSSurveyStation::Chart(Domain::Tile Tile, Application::Purse& Payer)
{
	AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this);
	if (!Survey || !HasAuthority())
	{
		return Application::ChartResult::NotEnoughCoupons;
	}
	return Survey->ChartTile(Tile, Payer);
}

float AFSSurveyStation::PowerDrawMW(bool bSweeping) const
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this);
	return static_cast<float>(Domain::StationDrawMW(Survey ? Survey->Charted() : Domain::ChartedTiles(), bSweeping,
	                                                Survey ? Survey->Research() : Domain::ResearchDone()));
}

float AFSSurveyStation::PowerDrawMW() const
{
	return PowerDrawMW(IsSweeping());
}

void AFSSurveyStation::UpdatePowerDraw()
{
	UFGPowerInfoComponent* Info = GetPowerInfo();
	if (!Info || !HasAuthority())
	{
		return;
	}
	// The draw the factory set as it last started or stopped producing, with today's tiles.
	const float Wanted = IsProducing() ? GetProducingPowerConsumption() : GetIdlePowerConsumption();
	if (!FMath::IsNearlyEqual(Info->GetTargetConsumption(), Wanted, 0.01f))
	{
		Info->SetTargetConsumption(Wanted);
	}
}

bool AFSSurveyStation::IsSweeping() const
{
	return mLastSweepStart >= 0.0 && NowSeconds() < mLastSweepStart + Domain::Sweep::ArmTurnSeconds;
}

FTransform AFSSurveyStation::TileLampTransform(Domain::Tile Tile)
{
	const FVector Down = (SlopeFront - SlopeTop).GetSafeNormal();
	const FVector Up(Down.Z, 0.0, -Down.X);
	const FVector Centre = (SlopeTop + SlopeFront) / 2.0;
	const FVector At = Centre + Down * (Tile.Row() - 2.5) * GridPitch + FVector::RightVector * (Tile.Column() - 2.5) * GridPitch
		+ Up * GridRise;
	return FTransform(FRotationMatrix::MakeFromZ(Up).Rotator(), At);
}

bool AFSSurveyStation::IsTileLampLit(Domain::Tile Tile) const
{
	return bLampsLit && (LitTiles & (static_cast<uint64>(1) << Tile.Index())) != 0;
}

void AFSSurveyStation::UpdateLamps()
{
	const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this);
	const Domain::ChartedTiles Charted = Survey ? Survey->Charted() : Domain::ChartedTiles();
	const bool bPowered = HasPower();
	uint64 Lit = 0;
	for (int32 Index = 0; Index < TileLamps.Num(); ++Index)
	{
		if (Domain::IsTileLampLit(Charted, *Domain::Tile::FromIndex(Index), bPowered))
		{
			Lit |= static_cast<uint64>(1) << Index;
		}
	}
	for (int32 Index = 0; Index < TileLamps.Num(); ++Index)
	{
		const uint64 Bit = static_cast<uint64>(1) << Index;
		if (!bLampsLit || ((Lit ^ LitTiles) & Bit) != 0)
		{
			LightLamp(TileLamps[Index], (Lit & Bit) != 0 ? Domain::StatusLight::Green : Domain::StatusLight::Off);
		}
	}
	const Domain::StatusLight Status = Domain::StationStatusLight(
		{.Powered = bPowered, .ChartedCount = Charted.Count(), .Sweeping = IsSweeping(), .NowSeconds = NowSeconds()});
	if (!bLampsLit || Status != ShownStatus)
	{
		LightLamp(StatusLamp, Status);
	}
	if (!bLampsLit || bPowered != bWorkLightsOn)
	{
		LightWorkLights(bPowered);
	}
	LitTiles = Lit;
	ShownStatus = Status;
	bLampsLit = true;
}

void AFSSurveyStation::LightWorkLights(bool bOn)
{
	bWorkLightsOn = bOn;
	for (USpotLightComponent* Light : {HoodLight.Get(), DeskLight.Get()})
	{
		if (Light)
		{
			Light->SetVisibility(bOn);
		}
	}
	UMaterialInterface* Lens = bOn ? WorkLightMaterial : StationLampMaterials[static_cast<int32>(Domain::StatusLight::Off)];
	const int32 Slot = CabinetMesh ? CabinetMesh->GetMaterialIndex(WorkLightLensSlot) : INDEX_NONE;
	if (Lens && Slot != INDEX_NONE)
	{
		CabinetMesh->SetMaterial(Slot, Lens);
	}
}

double AFSSurveyStation::NowSeconds() const
{
	if (const AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this))
	{
		return Survey->NowSeconds();
	}
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

TArray<FItemAmount> AFSSurveyStation::HeldCredit() const
{
	TArray<FItemAmount> Held;
	if (mCoupons > 0 && FSItems::Coupon())
	{
		Held.Add(FItemAmount(FSItems::Coupon(), mCoupons));
	}
	for (const Domain::PowerItem Item : FSItems::AllPowerItems)
	{
		if (Count(Item) > 0 && FSItems::PowerItem(Item))
		{
			Held.Add(FItemAmount(FSItems::PowerItem(Item), Count(Item)));
		}
	}
	return Held;
}

void AFSSurveyStation::SetPrint(const FInventoryItem& Print)
{
	FlushNetDormancy();
	mPrint = Print;
	Changed();
}

bool AFSSurveyStation::TakePrintBackTo(UFGInventoryComponent* Inventory)
{
	if (!Inventory || !HasAuthority() || !HasPrint())
	{
		return false;
	}
	if (Inventory->AddStack(FInventoryStack(mPrint), false) < 1)
	{
		return false;
	}
	SetPrint(FInventoryItem());
	return true;
}

void AFSSurveyStation::GetDismantleRefund_Implementation(TArray<FInventoryStack>& out_refund, bool noBuildCostEnabled) const
{
	// The print first, so that it takes the first free slot, ahead of the build cost. Being
	// dismantled, the station hands it over itself (Dismantle_Implementation).
	if (HasPrint() && !FFSDismantling::IsDismantling())
	{
		out_refund.Add(FInventoryStack(mPrint));
	}
	// The building's own refund, apart: the game merges its stacks.
	TArray<FInventoryStack> Cost;
	Super::GetDismantleRefund_Implementation(Cost, noBuildCostEnabled);
	out_refund.Append(Cost);
	// The credit goes back to the player with the building.
	for (const FItemAmount& Credit : HeldCredit())
	{
		out_refund.Add(FInventoryStack(Credit.Amount, Credit.ItemClass));
	}
}

void AFSSurveyStation::Dismantle_Implementation()
{
	// The game takes the refund, then this, then hands the refund over: the print goes first.
	if (HasAuthority() && FFSDismantling::IsDismantling())
	{
		HandPrintOver(FFSDismantling::Inventory(), FFSDismantling::Player());
	}
	Super::Dismantle_Implementation();
}

void AFSSurveyStation::HandPrintOver(UFGInventoryComponent* Inventory, AFGCharacterPlayer* Player)
{
	if (!HasAuthority() || !HasPrint() || TakePrintBackTo(Inventory))
	{
		return;
	}
	// No room: a crate beside the station, as the game drops a refund, with the print whole.
	FDismantleHelpers::DropRefundOnGround(this, GetActorLocation(), {FInventoryStack(mPrint)}, Player);
	UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor: no room for the station's print; dropped it in a crate"));
	SetPrint(FInventoryItem());
}

void AFSSurveyStation::Changed()
{
	if (HasAuthority())
	{
		ForceNetUpdate();
	}
	OnChanged.Broadcast();
}

void AFSSurveyStation::OnRep_Slots()
{
	OnChanged.Broadcast();
}

void AFSSurveyStation::OnRep_LastSweep()
{
	StartDish();
	OnChanged.Broadcast();
}

void AFSSurveyStation::StartDish()
{
	if (GetWorld() && IsSweeping() && GetNetMode() != NM_DedicatedServer)
	{
		GetWorld()->GetTimerManager().SetTimer(DishTimer, this, &AFSSurveyStation::TurnDish, 1.f / DishFramesPerSecond, true);
	}
}

void AFSSurveyStation::TurnDish()
{
	if (!IsSweeping())
	{
		GetWorld()->GetTimerManager().ClearTimer(DishTimer);
		DishPivot->SetRelativeRotation(FRotator::ZeroRotator);
		return;
	}
	const double Turned = (NowSeconds() - mLastSweepStart) * DishTurnsPerSecond;
	DishPivot->SetRelativeRotation(FRotator(0.0, 360.0 * Turned, 0.0));
}

#undef LOCTEXT_NAMESPACE

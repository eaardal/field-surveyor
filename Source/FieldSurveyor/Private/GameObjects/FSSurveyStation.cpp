#include "GameObjects/FSSurveyStation.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FGInventoryComponent.h"
#include "FGPowerConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "FieldSurveyor.h"
#include "GameObjects/FSArt.h"
#include "GameObjects/FSItems.h"
#include "Hologram/FGBuildableHologram.h"
#include "Infrastructure/FSFieldArchitectLink.h"
#include "Net/UnrealNetwork.h"
#include "Presentation/FSSurveyStationWidget.h"
#include "Survey/FSSurveySubsystem.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "FieldSurveyor"

using namespace FieldSurveyor;

namespace
{
	// The art (Scripts/Art/blender_build.py): the cabinet, and the dish, which turns on its own.
	const TCHAR* const CabinetArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyStation.SM_FSSurveyStation");
	const TCHAR* const DishArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyDish.SM_FSSurveyDish");
	// Stand-ins from the engine's basic shapes (1 m cube, 1 m cylinder) if the art is missing.
	const TCHAR* const CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const CylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	// The cabinet, in cm: its screen faces -X, where the player stands; the power socket is at the
	// back. These mirror the art's numbers (blender_build.py's "C++" marks).
	const FVector CabinetSize(80.0, 100.0, 190.0);
	constexpr double ScreenHeight = 139.0;
	constexpr double ScreenDiameter = 55.0;
	constexpr double DishDiameter = 64.0;
	// The dish's turntable, on the mast on top (DISH_PIVOT).
	const FVector DishPivotAt(0.0, 0.0, 202.0);
	// Where power wires attach, the socket's tip (POWER_SOCKET).
	const FVector PowerSocket(43.0, 0.0, 60.0);
	// The control panel juts out to -55 at the front; the dish reaches 55 above its pivot.
	const FBox ClearanceBox(FVector(-55.0, -51.0, 0.0), FVector(44.0, 51.0, 257.0));

	// How often the server looks whether the station's draw has changed.
	constexpr float PowerCheckSeconds = 1.f;

	constexpr float DishTurnsPerSecond = 1.f / static_cast<float>(Domain::Sweep::ArmTurnSeconds);
	constexpr float DishFramesPerSecond = 30.f;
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
		mClearanceData = Defaults->mClearanceData;
	}
}

void AFSSurveyStation::ConfigureDefaults()
{
	AFSSurveyStation* Defaults = GetMutableDefault<AFSSurveyStation>();
	FFGClearanceData Clearance;
	Clearance.ClearanceBox = ClearanceBox;
	Defaults->mClearanceData = {Clearance};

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
	StartDish();
}

void AFSSurveyStation::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(DishTimer);
		GetWorld()->GetTimerManager().ClearTimer(PowerTimer);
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
	return static_cast<float>(Domain::StationDrawMW(Survey ? Survey->Charted() : Domain::ChartedTiles(), bSweeping));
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

FString AFSSurveyStation::PrintFlowsheet() const
{
	return FFSFieldArchitectLink::FlowsheetOf(mPrint).Get(FString());
}

void AFSSurveyStation::SetPrint(const FInventoryItem& Print)
{
	FlushNetDormancy();
	mPrint = Print;
	Changed();
}

bool AFSSurveyStation::InsertPrintFrom(TConstArrayView<UFGInventoryComponent*> Inventories, const FString& Flowsheet)
{
	if (Inventories.IsEmpty() || !Inventories[0] || !HasAuthority())
	{
		return false;
	}
	auto IsWanted = [&Flowsheet](const FInventoryStack& Stack)
	{
		const TOptional<FString> Shows = Stack.HasItems() ? FFSFieldArchitectLink::FlowsheetOf(Stack.Item) : TOptional<FString>();
		return Shows.IsSet() && (Flowsheet.IsEmpty() || *Shows == Flowsheet);
	};
	for (UFGInventoryComponent* Inventory : Inventories)
	{
		for (int32 Index = 0; Inventory && Index < Inventory->GetSizeLinear(); ++Index)
		{
			FInventoryStack Stack;
			if (!Inventory->GetStackFromIndex(Index, Stack) || !IsWanted(Stack))
			{
				continue;
			}
			if (HasPrint() && !TakePrintBackTo(Inventories[0]))
			{
				return false;
			}
			// The old print may have gone back into this very slot: look again.
			if (!Inventory->GetStackFromIndex(Index, Stack) || !IsWanted(Stack))
			{
				return false;
			}
			const FInventoryItem Print = Stack.Item;
			Inventory->RemoveFromIndex(Index, 1);
			SetPrint(Print);
			return true;
		}
	}
	return false;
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
	Super::GetDismantleRefund_Implementation(out_refund, noBuildCostEnabled);
	// The credit goes back to the player with the building.
	for (const FItemAmount& Credit : HeldCredit())
	{
		out_refund.Add(FInventoryStack(Credit.Amount, Credit.ItemClass));
	}
	if (HasPrint())
	{
		out_refund.Add(FInventoryStack(mPrint));
	}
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

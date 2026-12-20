#include "GameObjects/FSSurveyTablet.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "FGCharacterPlayer.h"
#include "FGHUD.h"
#include "FGPlayerController.h"
#include "FieldSurveyor.h"
#include "HAL/IConsoleManager.h"
#include "Infrastructure/FSText.h"
#include "Infrastructure/FSWorldReader.h"
#include "Survey/FSSurveySubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameObjects/FSArt.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Presentation/FSSurveyTabletWidget.h"
#include "Presentation/FSTabletLiveScreen.h"
#include "TimerManager.h"

namespace
{
	// The art (Scripts/Art/blender_build.py), its screen at -X; the middle of its round screen is
	// TabletCentreZ above its origin (TABLET_MIDDLE_Z).
	const TCHAR* const TabletArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyTablet.SM_FSSurveyTablet");
	constexpr double TabletCentreZ = 0.0;
	// A stand-in if the art is missing: the engine's 1 m cube, as a 28 x 19 x 5 cm box.
	const TCHAR* const TabletStandIn = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FVector TabletScale(0.05, 0.28, 0.19);
	// The screen's middle: low and to the right of the view, clear of the crosshair, the screen
	// turned to the eye and leaning in a little, as held in the right hand; the grip runs down out
	// of the view (HELD_OFFSET, HELD_TILT: the art's first-person preview shows it so).
	const FVector HeldOffset(42.0, 14.5, -6.5);
	const FRotator HeldTilt(-8.0, 19.0, -6.0);
	// How far its middle is above the mesh's origin: the art's, or the stand-in's (centred).
	double HeldCentreZ = 0.0;

	// The glass's material slot, which shows the live picture: its colours, and as its emission
	// mask the same picture, so the lines glow, as strong as FS.TabletScreenGlow says, in a colour
	// between white and the phosphor's green as FS.TabletScreenGreen says (FFSTabletLiveScreen). The game's material reads the mask from the picture's blue and
	// multiplies the glow by its Emissive Strenght (5.96), and by day by 0.8 (DayEmisIntenity;
	// 0.2 at night). So the default 0.15 lights a phosphor line about 0.24 by day. 2.5 glared in
	// the game (2026-12-08), and 0.5 over the bright map washed the whole glass out to mint (2026-12-09).
	const TCHAR* const ScreenSlot = TEXT("MI_FSTabletScreen");
	const FLinearColor Phosphor(0.15f, 1.f, 0.27f);
	// As bright as the phosphor's green, without its colour.
	const FLinearColor WhiteGlow(0.77f, 0.77f, 0.77f);
	TAutoConsoleVariable<float> CVarTabletScreenGlow(
		TEXT("FS.TabletScreenGlow"), 0.15f,
		TEXT("How strongly the Survey Tablet's screen glows in the hand: 0 not at all, 0.15 by default."), ECVF_Default);
	constexpr float ScreenDrawSeconds = 0.1f;
	constexpr float ArrivalCheckSeconds = 0.25f;

	FieldSurveyor::Domain::Route RouteOf(const TArray<FFSWaypointRecord>& Records)
	{
		std::vector<FieldSurveyor::Domain::Waypoint> Waypoints;
		Waypoints.reserve(Records.Num());
		for (const FFSWaypointRecord& Record : Records)
		{
			Waypoints.push_back({{Record.At.X, Record.At.Y}, FieldSurveyor::Domain::NodeId{FSText::ToStd(Record.Node)}});
		}
		return FieldSurveyor::Domain::Route::Through(Waypoints);
	}

	FFSWaypointRecord RecordOf(const FieldSurveyor::Domain::Waypoint& Waypoint)
	{
		FFSWaypointRecord Record;
		Record.At = FVector2D(Waypoint.At.X, Waypoint.At.Y);
		Record.Node = FSText::From(Waypoint.Node.Value());
		return Record;
	}
}

AFSSurveyTablet::AFSSurveyTablet()
{
	mEquipmentSlot = EEquipmentSlot::ES_ARMS;
	mArmAnimation = EArmEquipment::AE_Generic1Hand;
	mNeedsDefaultEquipmentMappingContext = true;
	mDefaultEquipmentActions = static_cast<uint8>(EDefaultEquipmentAction::PrimaryFire);
	// Ticks only while held by the local player, for the sway.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Held = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Held"));
	Held->SetupAttachment(Root);
	Held->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Held->SetCastShadow(false);
	Held->SetHiddenInGame(true);
	Held->SetRelativeLocation(HeldOffset);
	Held->SetRelativeRotation(HeldTilt);
	Held->SetRelativeScale3D(TabletScale);

	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		const AFSSurveyTablet* Defaults = GetDefault<AFSSurveyTablet>();
		Held->SetStaticMesh(Defaults->Held->GetStaticMesh());
		Held->SetRelativeTransform(Defaults->Held->GetRelativeTransform());
	}
}

void AFSSurveyTablet::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(ArrivalTimer, this, &AFSSurveyTablet::CheckArrival, ArrivalCheckSeconds, true);
	}
}

void AFSSurveyTablet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFSSurveyTablet, mRoute, COND_OwnerOnly);
}

FieldSurveyor::Domain::Route AFSSurveyTablet::CurrentRoute() const
{
	return RouteOf(mRoute);
}

void AFSSurveyTablet::AddWaypoint(const FieldSurveyor::Domain::Waypoint& Waypoint)
{
	if (HasAuthority())
	{
		Server_AddWaypoint_Implementation(RecordOf(Waypoint));
	}
	else
	{
		Server_AddWaypoint(RecordOf(Waypoint));
	}
}

void AFSSurveyTablet::RemoveWaypoint(int32 Index)
{
	if (HasAuthority())
	{
		Server_RemoveWaypoint_Implementation(Index);
	}
	else
	{
		Server_RemoveWaypoint(Index);
	}
}

void AFSSurveyTablet::ClearRoute()
{
	if (HasAuthority())
	{
		Server_ClearRoute_Implementation();
	}
	else
	{
		Server_ClearRoute();
	}
}

void AFSSurveyTablet::Server_AddWaypoint_Implementation(const FFSWaypointRecord& Waypoint)
{
	FieldSurveyor::Domain::Route Route = CurrentRoute();
	const FieldSurveyor::Domain::Route Asked = RouteOf({Waypoint});
	if (Asked.Next() && Route.Add(*Asked.Next()) == FieldSurveyor::Domain::AddWaypointResult::Added)
	{
		KeepRoute(Route);
	}
}

void AFSSurveyTablet::Server_RemoveWaypoint_Implementation(int32 Index)
{
	FieldSurveyor::Domain::Route Route = CurrentRoute();
	if (Index >= 0 && Route.RemoveAt(static_cast<size_t>(Index)))
	{
		KeepRoute(Route);
	}
}

void AFSSurveyTablet::Server_ClearRoute_Implementation()
{
	if (!mRoute.IsEmpty())
	{
		KeepRoute(FieldSurveyor::Domain::Route());
	}
}

void AFSSurveyTablet::ArriveAt(FieldSurveyor::Domain::WorldPoint Player)
{
	// Reached within twice the waypoint's ring on the screen, on the map the screen draws.
	AFSSurveySubsystem* Survey = AFSSurveySubsystem::Get(this);
	const FieldSurveyor::Domain::SurveyGrid Grid =
		Survey ? Survey->Grid() : *FieldSurveyor::Domain::SurveyGrid::Over(FFSWorldReader::DefaultMapBounds);
	FieldSurveyor::Domain::Route Route = CurrentRoute();
	if (Route.Arrive(Player, FFSTabletLiveScreen::ArrivalReach(Grid)) > 0)
	{
		KeepRoute(Route);
	}
}

void AFSSurveyTablet::CheckArrival()
{
	const AFGCharacterPlayer* Character = IsEquipped() ? GetInstigatorCharacter() : nullptr;
	if (Character && !mRoute.IsEmpty())
	{
		const FVector At = Character->GetActorLocation();
		ArriveAt({At.X, At.Y});
	}
}

void AFSSurveyTablet::KeepRoute(const FieldSurveyor::Domain::Route& Route)
{
	mRoute.Reset();
	for (const FieldSurveyor::Domain::Waypoint& Waypoint : Route.Waypoints())
	{
		mRoute.Add(RecordOf(Waypoint));
	}
	// Into the item in the player's equipment slot, as the game's Resource Scanner does after a
	// change; the item keeps it while the tablet is put away and in the save.
	if (IsEquipped())
	{
		FlushItemState();
	}
}

FFSTabletItemState AFSSurveyTablet::ItemState() const
{
	FFSTabletItemState State;
	State.Route = mRoute;
	return State;
}

void AFSSurveyTablet::UseItemState(const FFSTabletItemState& State)
{
	// Through the core, so a route kept by an older or edited item still keeps its rules.
	const FieldSurveyor::Domain::Route Kept = RouteOf(State.Route);
	mRoute.Reset();
	for (const FieldSurveyor::Domain::Waypoint& Waypoint : Kept.Waypoints())
	{
		mRoute.Add(RecordOf(Waypoint));
	}
}

void AFSSurveyTablet::LoadFromItemState_Implementation(const FFGDynamicStruct& State)
{
	Super::LoadFromItemState_Implementation(State);
	if (const FFSTabletItemState* Kept = State.GetValuePtr<FFSTabletItemState>())
	{
		UseItemState(*Kept);
	}
}

FFGDynamicStruct AFSSurveyTablet::SaveToItemState_Implementation() const
{
	return FFGDynamicStruct(ItemState());
}

void AFSSurveyTablet::ConfigureDefaults()
{
	AFSSurveyTablet* Defaults = GetMutableDefault<AFSSurveyTablet>();
	if (UStaticMesh* Own = FSArt::LoadOwnOr<UStaticMesh>(TabletArt, nullptr))
	{
		// Held by its middle, where the stand-in was.
		Defaults->Held->SetStaticMesh(Own);
		Defaults->Held->SetRelativeScale3D(FVector::OneVector);
		HeldCentreZ = TabletCentreZ;
	}
	else
	{
		UE_LOG(LogFieldSurveyor, Warning, TEXT("Field Surveyor: the tablet's art is missing, so it stands in as a box"));
		Defaults->Held->SetStaticMesh(FSArt::Load<UStaticMesh>(TabletStandIn));
		HeldCentreZ = 0.0;
	}
	const FTransform At = Defaults->HeldTransform();
	Defaults->Held->SetRelativeLocationAndRotation(At.GetLocation(), At.GetRotation());
}

FTransform AFSSurveyTablet::HeldTransform() const
{
	// Turned by the sway about its own middle, in the camera's frame.
	const FQuat Turn = HandSway.Turn().Quaternion() * HeldTilt.Quaternion();
	const FVector Middle = HeldOffset + HandSway.Offset();
	return FTransform(Turn, Middle - Turn.RotateVector(FVector(0.0, 0.0, HeldCentreZ)));
}

void AFSSurveyTablet::WasEquipped_Implementation()
{
	Super::WasEquipped_Implementation();
	const AFGCharacterPlayer* Character = GetInstigatorCharacter();
	UCameraComponent* Camera = Character ? Character->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera || !Character->IsLocallyControlled())
	{
		return;
	}
	// Held from the camera rather than the arms' hand socket: the arms are not drawn holding it yet.
	Held->AttachToComponent(Camera, FAttachmentTransformRules::KeepRelativeTransform);
	Held->SetHiddenInGame(false);
	HandSway = FFSHandSway();
	SetActorTickEnabled(true);
	StartScreen();
}

void AFSSurveyTablet::WasUnEquipped_Implementation()
{
	SetActorTickEnabled(false);
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ScreenTimer);
	}
	Held->SetHiddenInGame(true);
	Held->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	Super::WasUnEquipped_Implementation();
}

void AFSSurveyTablet::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AFGCharacterPlayer* Character = GetInstigatorCharacter();
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}
	HandSway.Advance(DeltaSeconds, Character->GetVelocity().Size2D(), Movement->IsMovingOnGround());
	const FTransform At = HeldTransform();
	Held->SetRelativeLocationAndRotation(At.GetLocation(), At.GetRotation());
}

void AFSSurveyTablet::FootDown()
{
	HandSway.FootDown();
}

void AFSSurveyTablet::StartScreen()
{
	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	const UObject* Controller = Character ? Character->GetController() : nullptr;
	const int32 Slot = Held->GetMaterialIndex(ScreenSlot);
	if (!Controller || Slot == INDEX_NONE || !GetWorld())
	{
		return;
	}
	if (!LiveScreen)
	{
		LiveScreen = MakeShared<FFSTabletLiveScreen>(Controller);
	}
	UTextureRenderTarget2D* Picture = LiveScreen->Target();
	if (!Picture)
	{
		return;
	}
	if (!ScreenMaterial)
	{
		ScreenMaterial = Held->CreateDynamicMaterialInstance(Slot);
	}
	if (!ScreenMaterial)
	{
		return;
	}
	ScreenMaterial->SetTextureParameterValue(TEXT("Albedo"), Picture);
	ScreenMaterial->SetTextureParameterValue(TEXT("ReflectionMap"), Picture);
	DrawScreen();
	GetWorld()->GetTimerManager().SetTimer(ScreenTimer, this, &AFSSurveyTablet::DrawScreen, ScreenDrawSeconds, true);
}

void AFSSurveyTablet::DrawScreen()
{
	if (LiveScreen)
	{
		LiveScreen->Draw(ScreenDrawSeconds, CurrentRoute());
	}
	if (ScreenMaterial)
	{
		// Read each time, so the glow can be tuned from the console while holding the tablet.
		const FLinearColor Glow = FMath::Lerp(WhiteGlow, Phosphor, FFSTabletLiveScreen::Green());
		ScreenMaterial->SetVectorParameterValue(TEXT("Emissive Color"),
		                                        Glow * FMath::Max(0.f, CVarTabletScreenGlow.GetValueOnGameThread()));
	}
}

void AFSSurveyTablet::HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action,
                                                         EDefaultEquipmentActionEvent ActionEvent)
{
	Super::HandleDefaultEquipmentActionEvent(Action, ActionEvent);
	if (Action == EDefaultEquipmentAction::PrimaryFire && ActionEvent == EDefaultEquipmentActionEvent::Pressed
		&& IsLocalInstigator())
	{
		OpenMap();
	}
}

void AFSSurveyTablet::OpenMap()
{
	AFGCharacterPlayer* Character = GetInstigatorCharacter();
	AFGPlayerController* Controller = Character ? Cast<AFGPlayerController>(Character->GetController()) : nullptr;
	AFGHUD* Hud = Controller ? Cast<AFGHUD>(Controller->GetHUD()) : nullptr;
	if (!Hud)
	{
		UE_LOG(LogFieldSurveyor, Warning, TEXT("Field Surveyor: no HUD to show the Survey Map on"));
		return;
	}
	// The way the game opens a building's screen, with the tablet as the object interacted with.
	Hud->OpenInteractUI(UFSSurveyTabletWidget::StaticClass(), this);
}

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
#include "GameFramework/CharacterMovementComponent.h"
#include "GameObjects/FSArt.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/FSSurveyTabletWidget.h"
#include "Presentation/FSTabletLiveScreen.h"
#include "TimerManager.h"

namespace
{
	// The art (Scripts/Art/blender_build.py), its origin under its feet and its screen at -X; the
	// middle of its case is TabletCentreZ above that (CASE_MIDDLE_Z).
	const TCHAR* const TabletArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyTablet.SM_FSSurveyTablet");
	// The pioneer's gloved hands on its grips, in the tablet's frame.
	const TCHAR* const HandsArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSTabletHands.SM_FSTabletHands");
	constexpr double TabletCentreZ = 10.3;
	// A stand-in if the art is missing: the engine's 1 m cube, as a 28 x 19 x 5 cm box.
	const TCHAR* const TabletStandIn = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FVector TabletScale(0.05, 0.28, 0.19);
	// The tablet's middle: low in the middle of the view, below the crosshair, all of it in sight
	// and its screen tipped up to the eye, the hands and forearms rising to it from the bottom
	// corners (HELD_OFFSET, HELD_TILT: the art's first-person preview shows it so).
	const FVector HeldOffset(48.0, 0.0, -12.5);
	const FRotator HeldTilt(-22.0, 0.0, 0.0);
	// How far its middle is above the mesh's origin: the art's, or the stand-in's (centred).
	double HeldCentreZ = 0.0;

	// The glass's material slot, which shows the live picture: its colours, and as its emission
	// mask the same picture, so the lines glow, in the phosphor's green as strong as
	// FS.TabletScreenGlow says. 2.5 glared in the game (2026-12-08).
	const TCHAR* const ScreenSlot = TEXT("MI_FSTabletScreen");
	const FLinearColor Phosphor(0.15f, 1.f, 0.27f);
	TAutoConsoleVariable<float> CVarTabletScreenGlow(
		TEXT("FS.TabletScreenGlow"), 0.5f,
		TEXT("How strongly the Survey Tablet's screen glows in the hand: 0 not at all, 0.5 by default."), ECVF_Default);
	constexpr float ScreenDrawSeconds = 0.1f;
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

	Hands = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hands"));
	Hands->SetupAttachment(Held);
	Hands->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hands->SetCastShadow(false);
	Hands->SetHiddenInGame(true);

	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		const AFSSurveyTablet* Defaults = GetDefault<AFSSurveyTablet>();
		Held->SetStaticMesh(Defaults->Held->GetStaticMesh());
		Held->SetRelativeTransform(Defaults->Held->GetRelativeTransform());
		Hands->SetStaticMesh(Defaults->Hands->GetStaticMesh());
	}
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
		Defaults->Hands->SetStaticMesh(FSArt::LoadOwnOr<UStaticMesh>(HandsArt, nullptr));
	}
	else
	{
		UE_LOG(LogFieldSurveyor, Warning, TEXT("Field Surveyor: the tablet's art is missing, so it stands in as a box"));
		Defaults->Held->SetStaticMesh(FSArt::Load<UStaticMesh>(TabletStandIn));
		HeldCentreZ = 0.0;
		// Not round a box: they would take its squashed scale.
		Defaults->Hands->SetStaticMesh(nullptr);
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
	Hands->SetHiddenInGame(false);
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
	Hands->SetHiddenInGame(true);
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
		LiveScreen->Draw(ScreenDrawSeconds);
	}
	if (ScreenMaterial)
	{
		// Read each time, so the glow can be tuned from the console while holding the tablet.
		ScreenMaterial->SetVectorParameterValue(TEXT("Emissive Color"),
		                                        Phosphor * FMath::Max(0.f, CVarTabletScreenGlow.GetValueOnGameThread()));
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

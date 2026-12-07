#include "GameObjects/FSSurveyTablet.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FGCharacterPlayer.h"
#include "FGHUD.h"
#include "FGPlayerController.h"
#include "FieldSurveyor.h"
#include "GameObjects/FSArt.h"
#include "Presentation/FSSurveyTabletWidget.h"

namespace
{
	// The art (Scripts/Art/blender_build.py), its origin under its feet and its screen at -X; the
	// middle of its case is TabletCentreZ above that (CASE_MIDDLE_Z).
	const TCHAR* const TabletArt = TEXT("/FieldSurveyor/Art/Meshes/SM_FSSurveyTablet.SM_FSSurveyTablet");
	constexpr double TabletCentreZ = 10.1;
	// A stand-in if the art is missing: the engine's 1 m cube, as a 24 x 18 x 5 cm box.
	const TCHAR* const TabletStandIn = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FVector TabletScale(0.05, 0.24, 0.18);
	// The tablet's middle: low and to the right of the view, tipped back towards the eye.
	const FVector HeldOffset(42.0, 16.0, -20.0);
	const FRotator HeldTilt(-25.0, -12.0, 0.0);
}

AFSSurveyTablet::AFSSurveyTablet()
{
	mEquipmentSlot = EEquipmentSlot::ES_ARMS;
	mArmAnimation = EArmEquipment::AE_Generic1Hand;
	mNeedsDefaultEquipmentMappingContext = true;
	mDefaultEquipmentActions = static_cast<uint8>(EDefaultEquipmentAction::PrimaryFire);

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
		const UStaticMeshComponent* Defaults = GetDefault<AFSSurveyTablet>()->Held;
		Held->SetStaticMesh(Defaults->GetStaticMesh());
		Held->SetRelativeTransform(Defaults->GetRelativeTransform());
	}
}

void AFSSurveyTablet::ConfigureDefaults()
{
	UStaticMeshComponent* Defaults = GetMutableDefault<AFSSurveyTablet>()->Held;
	if (UStaticMesh* Own = FSArt::LoadOwnOr<UStaticMesh>(TabletArt, nullptr))
	{
		// Held by its middle, where the stand-in was.
		Defaults->SetStaticMesh(Own);
		Defaults->SetRelativeScale3D(FVector::OneVector);
		Defaults->SetRelativeLocation(HeldOffset - HeldTilt.RotateVector(FVector(0.0, 0.0, TabletCentreZ)));
		return;
	}
	UE_LOG(LogFieldSurveyor, Warning, TEXT("Field Surveyor: the tablet's art is missing, so it stands in as a box"));
	Defaults->SetStaticMesh(FSArt::Load<UStaticMesh>(TabletStandIn));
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
}

void AFSSurveyTablet::WasUnEquipped_Implementation()
{
	Held->SetHiddenInGame(true);
	Held->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	Super::WasUnEquipped_Implementation();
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

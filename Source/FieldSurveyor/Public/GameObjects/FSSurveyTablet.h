#pragma once

#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "Presentation/FSHandSway.h"
#include "FSSurveyTablet.generated.h"

class FFSTabletLiveScreen;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

// The Survey Tablet in the hand: a small CRT held before the camera by a grip on either side, in a
// pair of gloved hands of its own (the game's arms are not drawn holding equipment made only in
// C++, as with Field Architect's Flowsheet Print). Its screen shows the Survey Map round the player,
// live (FFSTabletLiveScreen), and it sways with the player's walk (FFSHandSway), in step with the
// footfalls the game plays. Primary fire opens the same map fullscreen and view-only
// (UFSSurveyTabletWidget): charted tiles, their nodes, the pins and the player. It cannot sweep,
// chart or pin; blips from a running sweep do not show.
UCLASS()
class FIELDSURVEYOR_API AFSSurveyTablet : public AFGEquipment
{
	GENERATED_BODY()

	friend class FFSSurveyTabletSpec;

public:
	AFSSurveyTablet();

	// The art on the class defaults, once after engine init.
	static void ConfigureDefaults();

	// Opens the map on the local player's screen.
	void OpenMap();

	// The game played a footfall of the player holding it (FFSFootsteps).
	void FootDown();
	const FFSHandSway& Sway() const { return HandSway; }
	// Where the tablet sits before the eye, with the sway as it is now.
	FTransform HeldTransform() const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action,
	                                               EDefaultEquipmentActionEvent ActionEvent) override;
	virtual void WasEquipped_Implementation() override;
	virtual void WasUnEquipped_Implementation() override;

	UPROPERTY(VisibleAnywhere, Category = "Survey Tablet")
	TObjectPtr<USceneComponent> Root;

	// The tablet held before the local player's camera.
	UPROPERTY(VisibleAnywhere, Category = "Survey Tablet")
	TObjectPtr<UStaticMeshComponent> Held;

	// The hands holding it, in the tablet's own frame: a mesh of their own, so the item alone goes
	// on belts.
	UPROPERTY(VisibleAnywhere, Category = "Survey Tablet")
	TObjectPtr<UStaticMeshComponent> Hands;

	// The glass's material, showing the live screen's picture.
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScreenMaterial;

private:
	void StartScreen();
	void DrawScreen();

	FFSHandSway HandSway;
	TSharedPtr<FFSTabletLiveScreen> LiveScreen;
	FTimerHandle ScreenTimer;
};

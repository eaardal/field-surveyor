#pragma once

#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "FSSurveyTablet.generated.h"

class UStaticMeshComponent;

// The Survey Tablet in the hand: a small boxy CRT held before the camera (the arms are not drawn
// holding it, as with Field Architect's Flowsheet Print). Primary fire opens the Survey Map as the
// save knows it, fullscreen and view-only (UFSSurveyTabletWidget): charted tiles, their nodes, the
// pins and the player. It cannot sweep, chart or pin; blips from a running sweep do not show.
UCLASS()
class FIELDSURVEYOR_API AFSSurveyTablet : public AFGEquipment
{
	GENERATED_BODY()

	friend class FFSSurveyTabletSpec;

public:
	AFSSurveyTablet();

	// The stand-in mesh on the class defaults, once after engine init.
	static void ConfigureDefaults();

	// Opens the map on the local player's screen.
	void OpenMap();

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
};

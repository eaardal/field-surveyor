#pragma once

#include "CoreMinimal.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "FSSurveyTabletDescriptor.generated.h"

// The Survey Tablet as an item: one per stack, equipped in the hands.
UCLASS()
class FIELDSURVEYOR_API UFSSurveyTabletDescriptor : public UFGEquipmentDescriptor
{
	GENERATED_BODY()

public:
	UFSSurveyTabletDescriptor();

	// Icons and the belt mesh are game assets: filled in after engine init.
	static void ConfigureDefaults();
};

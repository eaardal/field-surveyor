#pragma once

#include "CoreMinimal.h"
#include "Resources/FGBuildingDescriptor.h"
#include "FSSurveyStationDescriptor.generated.h"

// What the build gun places: the Survey Station, in the build menu beside the HUB and the MAM.
UCLASS()
class FIELDSURVEYOR_API UFSSurveyStationDescriptor : public UFGBuildingDescriptor
{
	GENERATED_BODY()

public:
	UFSSurveyStationDescriptor();

	// Icons and build-menu categories are game assets: filled in after engine init.
	static void ConfigureDefaults();
};

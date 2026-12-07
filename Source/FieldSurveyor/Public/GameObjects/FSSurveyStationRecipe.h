#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FSSurveyStationRecipe.generated.h"

// Build-gun recipe for the Survey Station: 30 Iron Plate, 25 Cable, 100 Screws (all Tier 0 parts;
// Reinforced Iron Plate would need the Assembler, from Tier 2). Unlocked by the Tier 1 Field
// Research milestone.
UCLASS()
class FIELDSURVEYOR_API UFSSurveyStationRecipe : public UFGRecipe
{
	GENERATED_BODY()

public:
	UFSSurveyStationRecipe();

	// The ingredients are game item classes: filled in after engine init.
	static void ConfigureDefaults();
};

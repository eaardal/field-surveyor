#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FSSurveyTabletRecipe.generated.h"

// The Survey Tablet, made in the Equipment Workshop from 5 Iron Plate, 10 Wire and 2 Cable.
// Unlocked by the Tier 1 Field Research milestone, with the Survey Station.
UCLASS()
class FIELDSURVEYOR_API UFSSurveyTabletRecipe : public UFGRecipe
{
	GENERATED_BODY()

public:
	UFSSurveyTabletRecipe();

	static void ConfigureDefaults();
};

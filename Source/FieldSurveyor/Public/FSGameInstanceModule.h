#pragma once

#include "CoreMinimal.h"
#include "Module/GameInstanceModule.h"
#include "FSGameInstanceModule.generated.h"

// The mod's root game-instance module, found by SML as a native class: registers each player's
// line to the server about the survey (UFSSurveyRemote).
UCLASS()
class FIELDSURVEYOR_API UFSGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()

public:
	UFSGameInstanceModule();
};

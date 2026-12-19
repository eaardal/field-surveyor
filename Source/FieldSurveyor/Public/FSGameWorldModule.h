#pragma once

#include "CoreMinimal.h"
#include "Module/GameWorldModule.h"
#include "FSGameWorldModule.generated.h"

// The mod's root game-world module, found by SML as a native class: registers the survey
// subsystem in every game world, and the Field Survey tree in the MAM with its research.
UCLASS()
class FIELDSURVEYOR_API UFSGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()

public:
	UFSGameWorldModule();
};

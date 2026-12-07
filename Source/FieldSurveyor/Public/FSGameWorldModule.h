#pragma once

#include "CoreMinimal.h"
#include "Module/GameWorldModule.h"
#include "FSGameWorldModule.generated.h"

// The mod's root game-world module, found by SML as a native class. It will hold the mod's
// subsystems and unlocks.
UCLASS()
class FIELDSURVEYOR_API UFSGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()

public:
	UFSGameWorldModule();
};

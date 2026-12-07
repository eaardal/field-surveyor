#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Modules/ModuleManager.h"

FIELDSURVEYOR_API DECLARE_LOG_CATEGORY_EXTERN(LogFieldSurveyor, Log, All);

// The game module: game objects, game adapters and presentation.
class FFieldSurveyorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void OnWorldInitialized(UWorld* World, const UWorld::InitializationValues Values);

	FDelegateHandle WorldInitializedHandle;
};

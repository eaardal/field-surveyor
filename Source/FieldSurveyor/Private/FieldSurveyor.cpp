#include "FieldSurveyor.h"

#include "Engine/World.h"
#include "GameObjects/FSContentRegistration.h"
#include "Infrastructure/FSDismantling.h"
#include "Infrastructure/FSFootsteps.h"
#include "Misc/CoreDelegates.h"
#include "Replication/FGReplicationGraph.h"
#include "Survey/FSSurveySubsystem.h"

DEFINE_LOG_CATEGORY(LogFieldSurveyor);

void FFieldSurveyorModule::StartupModule()
{
	UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor module started"));
	// The survey is the same for every player, wherever they are.
	UFGReplicationGraph::RegisterCustomClassRepPolicy(TSoftClassPtr<AActor>(AFSSurveySubsystem::StaticClass()),
	                                                  EClassRepPolicy::CRP_RelevantAllConnections);
	FCoreDelegates::OnPostEngineInit.AddStatic(&FFSContentRegistration::OnPostEngineInit);
	// The tablet's sway keeps step with the footfalls the game plays.
	FFSFootsteps::Listen();
	// A Survey Station being dismantled hands its print back whole.
	FFSDismantling::Listen();
	WorldInitializedHandle =
		FWorldDelegates::OnPostWorldInitialization.AddRaw(this, &FFieldSurveyorModule::OnWorldInitialized);
}

void FFieldSurveyorModule::ShutdownModule()
{
	FWorldDelegates::OnPostWorldInitialization.Remove(WorldInitializedHandle);
}

void FFieldSurveyorModule::OnWorldInitialized(UWorld* World, const UWorld::InitializationValues Values)
{
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	// The schematic manager exists from BeginPlay on.
	World->OnWorldBeginPlay.AddLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
	{
		if (UWorld* Loaded = WeakWorld.Get())
		{
			FFSContentRegistration::GrantIfAlreadyResearched(Loaded);
		}
	});
}

IMPLEMENT_MODULE(FFieldSurveyorModule, FieldSurveyor)

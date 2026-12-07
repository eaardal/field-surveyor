#include "FieldSurveyor.h"

#include "Replication/FGReplicationGraph.h"
#include "Survey/FSSurveySubsystem.h"

DEFINE_LOG_CATEGORY(LogFieldSurveyor);

void FFieldSurveyorModule::StartupModule()
{
	UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor module started"));
	// The survey is the same for every player, wherever they are.
	UFGReplicationGraph::RegisterCustomClassRepPolicy(TSoftClassPtr<AActor>(AFSSurveySubsystem::StaticClass()),
	                                                  EClassRepPolicy::CRP_RelevantAllConnections);
}

void FFieldSurveyorModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FFieldSurveyorModule, FieldSurveyor)

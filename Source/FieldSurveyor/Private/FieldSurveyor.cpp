#include "FieldSurveyor.h"

DEFINE_LOG_CATEGORY(LogFieldSurveyor);

void FFieldSurveyorModule::StartupModule()
{
	UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor module started"));
}

void FFieldSurveyorModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FFieldSurveyorModule, FieldSurveyor)

#include "FSGameWorldModule.h"

#include "Survey/FSSurveySubsystem.h"

UFSGameWorldModule::UFSGameWorldModule()
{
	bRootModule = true;
	ModSubsystems.Add(AFSSurveySubsystem::StaticClass());
}

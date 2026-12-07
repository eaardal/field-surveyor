#include "FSGameInstanceModule.h"

#include "Survey/FSModConfiguration.h"
#include "Survey/FSSurveyRemote.h"

UFSGameInstanceModule::UFSGameInstanceModule()
{
	bRootModule = true;
	RemoteCallObjects.Add(UFSSurveyRemote::StaticClass());
	ModConfigurations.Add(UFSModConfiguration::StaticClass());
}

#include "FSGameInstanceModule.h"

#include "Survey/FSSurveyRemote.h"

UFSGameInstanceModule::UFSGameInstanceModule()
{
	bRootModule = true;
	RemoteCallObjects.Add(UFSSurveyRemote::StaticClass());
}

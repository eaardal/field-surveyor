#include "FSGameWorldModule.h"

#include "GameObjects/FSResearch.h"
#include "GameObjects/FSResearchTree.h"
#include "Survey/FSSurveySubsystem.h"

UFSGameWorldModule::UFSGameWorldModule()
{
	bRootModule = true;
	ModSubsystems.Add(AFSSurveySubsystem::StaticClass());
	// The Field Survey tree in the MAM, and its research.
	mSchematics = UFSResearch::All();
	mResearchTrees.Add(UFSResearchTree::StaticClass());
}

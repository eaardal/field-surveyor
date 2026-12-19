#include "GameObjects/FSContentRegistration.h"

#include "FGRecipeManager.h"
#include "FGSchematic.h"
#include "FGSchematicManager.h"
#include "FieldSurveyor.h"
#include "GameObjects/FSResearch.h"
#include "GameObjects/FSResearchTree.h"
#include "GameObjects/FSSurveyStation.h"
#include "GameObjects/FSSurveyStationDescriptor.h"
#include "GameObjects/FSSurveyStationRecipe.h"
#include "GameObjects/FSSurveyTablet.h"
#include "GameObjects/FSSurveyTabletDescriptor.h"
#include "GameObjects/FSSurveyTabletRecipe.h"
#include "Unlocks/FGUnlockRecipe.h"

namespace
{
	// The game's own recipe-unlock class, so the milestone screen shows ours like its other unlocks.
	const TCHAR* const UnlockRecipeClass = TEXT("/Game/FactoryGame/Unlocks/BP_UnlockRecipe.BP_UnlockRecipe_C");
}

void FFSContentRegistration::OnPostEngineInit()
{
	AFSSurveyStation::ConfigureDefaults();
	UFSSurveyStationDescriptor::ConfigureDefaults();
	UFSSurveyStationRecipe::ConfigureDefaults();
	AFSSurveyTablet::ConfigureDefaults();
	UFSSurveyTabletDescriptor::ConfigureDefaults();
	UFSSurveyTabletRecipe::ConfigureDefaults();
	// The research before its tree, whose nodes name it.
	UFSResearch::ConfigureDefaults();
	UFSResearchTree::ConfigureDefaults();
	if (!GIsEditor)
	{
		AddToFieldResearch();
	}
}

TArray<TSubclassOf<UFGRecipe>> FFSContentRegistration::FieldResearchRecipes()
{
	return {UFSSurveyStationRecipe::StaticClass(), UFSSurveyTabletRecipe::StaticClass()};
}

void FFSContentRegistration::AddToFieldResearch()
{
	UClass* Schematic = LoadClass<UFGSchematic>(nullptr, FieldResearch);
	if (!Schematic)
	{
		UE_LOG(LogFieldSurveyor, Error, TEXT("Field Surveyor: Field Research milestone not found at %s"), FieldResearch);
		return;
	}
	UFGSchematic* Defaults = Schematic->GetDefaultObject<UFGSchematic>();
	// Ours: the unlock holding the Survey Station, once added.
	UFGUnlockRecipe* Ours = nullptr;
	for (UFGUnlock* Unlock : Defaults->mUnlocks)
	{
		UFGUnlockRecipe* RecipeUnlock = Cast<UFGUnlockRecipe>(Unlock);
		if (RecipeUnlock && RecipeUnlock->mRecipes.Contains(UFSSurveyStationRecipe::StaticClass()))
		{
			Ours = RecipeUnlock;
		}
	}
	if (!Ours)
	{
		UClass* UnlockClass = LoadClass<UFGUnlockRecipe>(nullptr, UnlockRecipeClass);
		Ours = NewObject<UFGUnlockRecipe>(Defaults, UnlockClass ? UnlockClass : UFGUnlockRecipe::StaticClass());
		Defaults->mUnlocks.Add(Ours);
	}
	for (const TSubclassOf<UFGRecipe>& Recipe : FieldResearchRecipes())
	{
		if (!Ours->mRecipes.Contains(Recipe))
		{
			Ours->mRecipes.Add(Recipe);
			UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor: %s added to the Field Research milestone"), *Recipe->GetName());
		}
	}
}

void FFSContentRegistration::GrantIfAlreadyResearched(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(World);
	AFGRecipeManager* Recipes = AFGRecipeManager::Get(World);
	UClass* Schematic = LoadClass<UFGSchematic>(nullptr, FieldResearch);
	if (!Schematics || !Recipes || !Schematic || !Schematics->IsSchematicPurchased(Schematic))
	{
		return;
	}
	for (const TSubclassOf<UFGRecipe>& Recipe : FieldResearchRecipes())
	{
		if (!Recipes->IsRecipeAvailable(Recipe))
		{
			Recipes->AddAvailableRecipe(Recipe);
			UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor: Field Research already bought; %s granted"), *Recipe->GetName());
		}
	}
}

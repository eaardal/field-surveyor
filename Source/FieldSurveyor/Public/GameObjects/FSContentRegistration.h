#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class UFGRecipe;

// Puts the mod's content into the game: class defaults that need game assets, and the mod's
// recipes in the Tier 1 Field Research milestone (added at runtime; the game's own assets are not
// changed). Field Architect adds its own recipes to the same milestone, in an unlock of its own.
class FIELDSURVEYOR_API FFSContentRegistration
{
public:
	// Once, after engine init. The milestone is only patched in the game, not in the editor.
	static void OnPostEngineInit();

	// The recipes Field Research unlocks for the mod.
	static TArray<TSubclassOf<UFGRecipe>> FieldResearchRecipes();

	// On world begin play, server only: grants the recipes on saves where Field Research was
	// bought before the mod (or the recipe) was installed.
	static void GrantIfAlreadyResearched(UWorld* World);

	// Adds the recipes to the milestone's unlocks, in an unlock of the mod's own; again changes
	// nothing.
	static void AddToFieldResearch();

	static constexpr const TCHAR* FieldResearch = TEXT("/Game/FactoryGame/Schematics/Progression/Schematic_1-3.Schematic_1-3_C");
};

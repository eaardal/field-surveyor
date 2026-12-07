// What unlocks the mod's buildings, what they cost, and its settings.

#include "GameObjects/FSContentRegistration.h"

#include "Engine/World.h"
#include "FGSchematic.h"
#include "GameObjects/FSSurveyStation.h"
#include "GameObjects/FSSurveyStationDescriptor.h"
#include "GameObjects/FSSurveyStationRecipe.h"
#include "Misc/AutomationTest.h"
#include "Resources/FGItemDescriptor.h"
#include "Survey/FSModConfiguration.h"
#include "Survey/FSSurveySubsystem.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Configuration/Properties/ConfigPropertySection.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFSUnlocksSpec, "FieldSurveyor.Unlocks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	int32 UnlocksHolding(UClass* Schematic, UClass* Recipe)
	{
		int32 Holding = 0;
		for (const UFGUnlock* Unlock : Schematic->GetDefaultObject<UFGSchematic>()->mUnlocks)
		{
			const UFGUnlockRecipe* RecipeUnlock = Cast<UFGUnlockRecipe>(Unlock);
			Holding += RecipeUnlock && RecipeUnlock->mRecipes.Contains(Recipe) ? 1 : 0;
		}
		return Holding;
	}
END_DEFINE_SPEC(FFSUnlocksSpec)

void FFSUnlocksSpec::Define()
{
	BeforeEach([]() { FFSContentRegistration::OnPostEngineInit(); });

	It("puts the Survey Station in the Tier 1 Field Research milestone, once", [this]()
	{
		UClass* FieldResearch = LoadClass<UFGSchematic>(nullptr, FFSContentRegistration::FieldResearch);
		if (!TestNotNull(TEXT("Field Research"), FieldResearch))
		{
			return;
		}
		FFSContentRegistration::AddToFieldResearch();
		FFSContentRegistration::AddToFieldResearch();
		TestEqual(TEXT("in one unlock"), UnlocksHolding(FieldResearch, UFSSurveyStationRecipe::StaticClass()), 1);
		TestTrue(TEXT("the game's own milestone"), FieldResearch->GetPathName().Contains(TEXT("Schematic_1-3")));
	});

	It("builds the Survey Station in the build gun from 30 Iron Plate, 25 Cable and 100 Screws", [this]()
	{
		const UFSSurveyStationRecipe* Recipe = GetDefault<UFSSurveyStationRecipe>();
		TMap<FString, int32> Costs;
		for (const FItemAmount& Ingredient : Recipe->mIngredients)
		{
			Costs.Add(Ingredient.ItemClass ? Ingredient.ItemClass->GetName() : TEXT("none"), Ingredient.Amount);
		}
		TestEqual(TEXT("three parts"), Costs.Num(), 3);
		TestEqual(TEXT("iron plate"), Costs.FindRef(TEXT("Desc_IronPlate_C")), 30);
		TestEqual(TEXT("cable"), Costs.FindRef(TEXT("Desc_Cable_C")), 25);
		TestEqual(TEXT("screws"), Costs.FindRef(TEXT("Desc_IronScrew_C")), 100);
		TestTrue(TEXT("in the build gun"), Recipe->mProducedIn.Num() == 1
			&& Recipe->mProducedIn[0].ToSoftObjectPath().ToString().Contains(TEXT("BP_BuildGun")));
		TestTrue(TEXT("makes a Survey Station"), Recipe->mProduct.Num() == 1
			&& Recipe->mProduct[0].ItemClass == UFSSurveyStationDescriptor::StaticClass());
	});

	It("names the Survey Station in the build menu", [this]()
	{
		const UFSSurveyStationDescriptor* Descriptor = GetDefault<UFSSurveyStationDescriptor>();
		TestTrue(TEXT("builds the station"), Descriptor->mBuildableClass == AFSSurveyStation::StaticClass());
		TestEqual(TEXT("name"), Descriptor->mDisplayName.ToString(), FString(TEXT("Survey Station")));
		TestNotNull(TEXT("a build menu category"), Descriptor->mCategory.Get());
	});

	It("offers the tile price in the Mods menu, 5 coupons unless changed", [this]()
	{
		const UFSModConfiguration* Config = GetDefault<UFSModConfiguration>();
		TestEqual(TEXT("for this mod"), Config->ConfigId.ModReference, FString(TEXT("FieldSurveyor")));
		const UConfigPropertyInteger* Price = Config->RootSection
			? Cast<UConfigPropertyInteger>(Config->RootSection->SectionProperties.FindRef(UFSModConfiguration::TilePriceKey))
			: nullptr;
		if (TestNotNull(TEXT("tile price setting"), Price))
		{
			TestEqual(TEXT("default"), Price->DefaultValue, 5);
		}
		TestEqual(TEXT("without a configuration"), UFSModConfiguration::TilePrice(nullptr), 5);

		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		const AFSSurveySubsystem* Survey = World->SpawnActor<AFSSurveySubsystem>();
		TestEqual(TEXT("the survey's most a tile costs"), Survey->MostTilePrice(), 5);
		TestEqual(TEXT("the first tile's price"), Survey->TilePrice(), 1);
		World->DestroyWorld(false);
	});
}

#endif

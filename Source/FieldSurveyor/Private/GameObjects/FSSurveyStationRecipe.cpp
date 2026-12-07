#include "GameObjects/FSSurveyStationRecipe.h"

#include "GameObjects/FSSurveyStationDescriptor.h"
#include "Resources/FGItemDescriptor.h"

namespace
{
	const TCHAR* const BuildGun = TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C");

	struct FCost
	{
		const TCHAR* Item;
		int32 Amount;
	};
	const FCost Costs[] = {
		{TEXT("/Game/FactoryGame/Resource/Parts/IronPlate/Desc_IronPlate.Desc_IronPlate_C"), 30},
		{TEXT("/Game/FactoryGame/Resource/Parts/Cable/Desc_Cable.Desc_Cable_C"), 25},
		{TEXT("/Game/FactoryGame/Resource/Parts/IronScrew/Desc_IronScrew.Desc_IronScrew_C"), 100},
	};
}

UFSSurveyStationRecipe::UFSSurveyStationRecipe()
{
	mProduct = {FItemAmount(UFSSurveyStationDescriptor::StaticClass(), 1)};
	mProducedIn = {TSoftClassPtr<UObject>(FSoftObjectPath(BuildGun))};
	mManufactoringDuration = 1.f;
}

void UFSSurveyStationRecipe::ConfigureDefaults()
{
	UFSSurveyStationRecipe* Defaults = GetMutableDefault<UFSSurveyStationRecipe>();
	Defaults->mIngredients.Reset();
	for (const FCost& Cost : Costs)
	{
		if (UClass* Item = LoadClass<UFGItemDescriptor>(nullptr, Cost.Item))
		{
			Defaults->mIngredients.Add(FItemAmount(Item, Cost.Amount));
		}
	}
}

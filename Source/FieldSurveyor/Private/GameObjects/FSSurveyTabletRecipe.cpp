#include "GameObjects/FSSurveyTabletRecipe.h"

#include "GameObjects/FSSurveyTabletDescriptor.h"
#include "Resources/FGItemDescriptor.h"

namespace
{
	const TCHAR* const EquipmentWorkshop = TEXT("/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkshopComponent.BP_WorkshopComponent_C");

	struct FTabletCost
	{
		const TCHAR* Item;
		int32 Amount;
	};
	const FTabletCost TabletCosts[] = {
		{TEXT("/Game/FactoryGame/Resource/Parts/IronPlate/Desc_IronPlate.Desc_IronPlate_C"), 5},
		{TEXT("/Game/FactoryGame/Resource/Parts/Wire/Desc_Wire.Desc_Wire_C"), 10},
		{TEXT("/Game/FactoryGame/Resource/Parts/Cable/Desc_Cable.Desc_Cable_C"), 2},
	};
}

UFSSurveyTabletRecipe::UFSSurveyTabletRecipe()
{
	mProduct = {FItemAmount(UFSSurveyTabletDescriptor::StaticClass(), 1)};
	mProducedIn = {TSoftClassPtr<UObject>(FSoftObjectPath(EquipmentWorkshop))};
	mManufactoringDuration = 4.f;
}

void UFSSurveyTabletRecipe::ConfigureDefaults()
{
	UFSSurveyTabletRecipe* Defaults = GetMutableDefault<UFSSurveyTabletRecipe>();
	Defaults->mIngredients.Reset();
	for (const FTabletCost& Cost : TabletCosts)
	{
		if (UClass* Item = LoadClass<UFGItemDescriptor>(nullptr, Cost.Item))
		{
			Defaults->mIngredients.Add(FItemAmount(Item, Cost.Amount));
		}
	}
}

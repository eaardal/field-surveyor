#include "Infrastructure/FSCarriedPrints.h"

#include "Equipment/FGEquipment.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "FGInventoryComponentEquipment.h"
#include "GameFramework/PlayerController.h"
#include "Infrastructure/FSFieldArchitectLink.h"

namespace FSCarriedPrints
{
	TArray<UFGInventoryComponent*> InventoriesOf(const AFGCharacterPlayer* Character)
	{
		TArray<UFGInventoryComponent*> Inventories;
		if (!Character)
		{
			return Inventories;
		}
		if (UFGInventoryComponent* Inventory = Character->GetInventory())
		{
			Inventories.Add(Inventory);
		}
		if (UFGInventoryComponent* Hands = Character->GetEquipmentSlot(EEquipmentSlot::ES_ARMS))
		{
			Inventories.Add(Hands);
		}
		return Inventories;
	}

	TArray<FFSCarriedPrint> Of(const APlayerController* Player)
	{
		const AFGCharacterPlayer* Character = Player ? Cast<AFGCharacterPlayer>(Player->GetPawn()) : nullptr;
		const TArray<UFGInventoryComponent*> Inventories = InventoriesOf(Character);
		const bool bHasHands = Character && Character->GetEquipmentSlot(EEquipmentSlot::ES_ARMS);
		return In(Inventories, bHasHands ? Inventories.Num() - 1 : Inventories.Num());
	}

	TArray<FFSCarriedPrint> In(TConstArrayView<UFGInventoryComponent*> Inventories, int32 HandsFrom)
	{
		TArray<FFSCarriedPrint> Prints;
		for (int32 Which = 0; Which < Inventories.Num(); ++Which)
		{
			const UFGInventoryComponent* Inventory = Inventories[Which];
			for (int32 Index = 0; Inventory && Index < Inventory->GetSizeLinear(); ++Index)
			{
				FInventoryStack Stack;
				if (!Inventory->GetStackFromIndex(Index, Stack) || !Stack.HasItems())
				{
					continue;
				}
				if (const TOptional<FString> Flowsheet = FFSFieldArchitectLink::FlowsheetOf(Stack.Item))
				{
					for (int32 Each = 0; Each < Stack.NumItems; ++Each)
					{
						Count(Prints, *Flowsheet, Which >= HandsFrom);
					}
				}
			}
		}
		return Prints;
	}

	void Count(TArray<FFSCarriedPrint>& Prints, const FString& Flowsheet, bool bInHand)
	{
		FFSCarriedPrint* Found = Prints.FindByPredicate([&Flowsheet](const FFSCarriedPrint& Print) { return Print.Flowsheet == Flowsheet; });
		if (!Found)
		{
			Found = &Prints.Add_GetRef(FFSCarriedPrint{Flowsheet});
		}
		++Found->Count;
		Found->bInHand = Found->bInHand || bInHand;
	}
}

#pragma once

#include "CoreMinimal.h"

class AFGCharacterPlayer;
class APlayerController;
class UFGInventoryComponent;

// Prints of one Flowsheet that a player carries.
struct FFSCarriedPrint
{
	// The Flowsheet's id, from the print's item state.
	FString Flowsheet;
	int32 Count = 0;
	// One is in their hands (the arms equipment slot).
	bool bInHand = false;
};

// The Field Architect Flowsheet Prints a player carries: in their inventory and in their hands.
namespace FSCarriedPrints
{
	// Where a player carries prints: the inventory first, then the hands.
	FIELDSURVEYOR_API TArray<UFGInventoryComponent*> InventoriesOf(const AFGCharacterPlayer* Character);

	// One per Flowsheet, in the order they are found.
	FIELDSURVEYOR_API TArray<FFSCarriedPrint> Of(const APlayerController* Player);
	FIELDSURVEYOR_API TArray<FFSCarriedPrint> In(TConstArrayView<UFGInventoryComponent*> Inventories, int32 HandsFrom);

	// Counts one more print of the Flowsheet into the list.
	FIELDSURVEYOR_API void Count(TArray<FFSCarriedPrint>& Prints, const FString& Flowsheet, bool bInHand);
}

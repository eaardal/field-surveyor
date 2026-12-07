#pragma once

#include "CoreMinimal.h"

#include "Application/Purse.h"

class APlayerController;
class UFGInventoryComponent;

// The core's Purse port over a player's inventory: the FICSIT Coupons, Power Slugs and Power
// Shards they carry pay for a station's commands. Reading works on a client too (a player's own
// inventory replicates to them); only the server takes. Without an inventory it is empty.
class FIELDSURVEYOR_API FFSInventoryPurse final : public FieldSurveyor::Application::Purse
{
public:
	explicit FFSInventoryPurse(UFGInventoryComponent* InInventory) : Inventory(InInventory) {}

	// The inventory of the player's character, if it has one.
	static FFSInventoryPurse Of(const APlayerController* Player);

	virtual int Coupons() const override;
	virtual void TakeCoupons(int Count) override;
	virtual FieldSurveyor::Domain::PowerItemCounts PowerItems() const override;
	virtual void TakePowerItem(FieldSurveyor::Domain::PowerItem Item) override;

private:
	UFGInventoryComponent* Inventory;
};

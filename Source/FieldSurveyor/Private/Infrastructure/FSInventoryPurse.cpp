#include "Infrastructure/FSInventoryPurse.h"

#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameObjects/FSItems.h"

using namespace FieldSurveyor;

FFSInventoryPurse FFSInventoryPurse::Of(const APlayerController* Player)
{
	AFGCharacterPlayer* Character = Player ? Cast<AFGCharacterPlayer>(Player->GetPawn()) : nullptr;
	return FFSInventoryPurse(Character ? Character->GetInventory() : nullptr);
}

int FFSInventoryPurse::Coupons() const
{
	UClass* Coupon = FSItems::Coupon();
	return Inventory && Coupon ? Inventory->GetNumItems(Coupon) : 0;
}

void FFSInventoryPurse::TakeCoupons(int Count)
{
	if (UClass* Coupon = FSItems::Coupon(); Inventory && Coupon && Count > 0)
	{
		Inventory->Remove(Coupon, Count);
	}
}

int FFSInventoryPurse::PowerShards() const
{
	UClass* Shard = FSItems::PowerShard();
	return Inventory && Shard ? Inventory->GetNumItems(Shard) : 0;
}

void FFSInventoryPurse::TakePowerShards(int Count)
{
	if (UClass* Shard = FSItems::PowerShard(); Inventory && Shard && Count > 0)
	{
		Inventory->Remove(Shard, Count);
	}
}

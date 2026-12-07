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

Domain::PowerItemCounts FFSInventoryPurse::PowerItems() const
{
	auto CountOf = [this](Domain::PowerItem Item)
	{
		UClass* Class = FSItems::PowerItem(Item);
		return Inventory && Class ? Inventory->GetNumItems(Class) : 0;
	};
	return Domain::PowerItemCounts{.BlueSlugs = CountOf(Domain::PowerItem::BlueSlug),
	                               .PowerShards = CountOf(Domain::PowerItem::PowerShard),
	                               .YellowSlugs = CountOf(Domain::PowerItem::YellowSlug),
	                               .PurpleSlugs = CountOf(Domain::PowerItem::PurpleSlug)};
}

void FFSInventoryPurse::TakePowerItem(Domain::PowerItem Item)
{
	if (UClass* Class = FSItems::PowerItem(Item); Inventory && Class)
	{
		Inventory->Remove(Class, 1);
	}
}

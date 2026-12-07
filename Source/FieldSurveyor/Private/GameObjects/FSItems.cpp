#include "GameObjects/FSItems.h"

#include "GameObjects/FSArt.h"
#include "Resources/FGItemDescriptor.h"

namespace
{
	UClass* LoadItem(const TCHAR* Path)
	{
		UClass* Item = LoadClass<UFGItemDescriptor>(nullptr, Path);
		if (Item)
		{
			Item->AddToRoot();
		}
		return Item;
	}
}

namespace FSItems
{
	UClass* Coupon()
	{
		static UClass* Item = LoadItem(TEXT("/Game/FactoryGame/Resource/Parts/ResourceSinkCoupon/Desc_ResourceSinkCoupon.Desc_ResourceSinkCoupon_C"));
		return Item;
	}

	UClass* PowerShard()
	{
		return PowerItem(FieldSurveyor::Domain::PowerItem::PowerShard);
	}

	UClass* PowerItem(FieldSurveyor::Domain::PowerItem Item)
	{
		using FieldSurveyor::Domain::PowerItem;
		static UClass* Blue = LoadItem(TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal.Desc_Crystal_C"));
		static UClass* Shard = LoadItem(TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C"));
		static UClass* Yellow = LoadItem(TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk2.Desc_Crystal_mk2_C"));
		static UClass* Purple = LoadItem(TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk3.Desc_Crystal_mk3_C"));
		switch (Item)
		{
		case PowerItem::BlueSlug: return Blue;
		case PowerItem::PowerShard: return Shard;
		case PowerItem::YellowSlug: return Yellow;
		case PowerItem::PurpleSlug: return Purple;
		}
		return nullptr;
	}
}

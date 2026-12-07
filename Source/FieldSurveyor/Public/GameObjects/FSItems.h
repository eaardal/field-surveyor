#pragma once

#include "CoreMinimal.h"

#include "Domain/PowerItems.h"

// The game's items the Survey Station takes: FICSIT Coupons for charting, and Power Slugs and
// Power Shards for sweeps. Loaded by path once, and kept.
namespace FSItems
{
	FIELDSURVEYOR_API UClass* Coupon();
	FIELDSURVEYOR_API UClass* PowerItem(FieldSurveyor::Domain::PowerItem Item);

	// Every power item, in the order a sweep spends them.
	inline constexpr FieldSurveyor::Domain::PowerItem AllPowerItems[] = {
		FieldSurveyor::Domain::PowerItem::BlueSlug,
		FieldSurveyor::Domain::PowerItem::PowerShard,
		FieldSurveyor::Domain::PowerItem::YellowSlug,
		FieldSurveyor::Domain::PowerItem::PurpleSlug,
	};
}

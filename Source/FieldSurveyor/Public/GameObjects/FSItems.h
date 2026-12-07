#pragma once

#include "CoreMinimal.h"

#include "Domain/PowerItems.h"

// The game's items the Survey Station takes: FICSIT Coupons for charting, and Power Shards for
// sweeps. Loaded by path once, and kept.
namespace FSItems
{
	FIELDSURVEYOR_API UClass* Coupon();
	FIELDSURVEYOR_API UClass* PowerShard();
	// The power items an earlier version kept in a station as credit.
	FIELDSURVEYOR_API UClass* PowerItem(FieldSurveyor::Domain::PowerItem Item);

	// Every power item an earlier version kept as credit.
	inline constexpr FieldSurveyor::Domain::PowerItem AllPowerItems[] = {
		FieldSurveyor::Domain::PowerItem::BlueSlug,
		FieldSurveyor::Domain::PowerItem::PowerShard,
		FieldSurveyor::Domain::PowerItem::YellowSlug,
		FieldSurveyor::Domain::PowerItem::PurpleSlug,
	};
}

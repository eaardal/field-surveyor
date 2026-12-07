#pragma once

#include "Application/Purse.h"

// What a player carries, as plain counts, for specs: the starter project's inventory component
// is a stub.
class FFSSpecPurse final : public FieldSurveyor::Application::Purse
{
public:
	int CouponCount = 0;
	FieldSurveyor::Domain::PowerItemCounts Power;

	virtual int Coupons() const override { return CouponCount; }
	virtual void TakeCoupons(int Count) override { CouponCount -= Count; }
	virtual FieldSurveyor::Domain::PowerItemCounts PowerItems() const override { return Power; }
	virtual void TakePowerItem(FieldSurveyor::Domain::PowerItem Item) override
	{
		switch (Item)
		{
		case FieldSurveyor::Domain::PowerItem::BlueSlug: --Power.BlueSlugs; break;
		case FieldSurveyor::Domain::PowerItem::PowerShard: --Power.PowerShards; break;
		case FieldSurveyor::Domain::PowerItem::YellowSlug: --Power.YellowSlugs; break;
		case FieldSurveyor::Domain::PowerItem::PurpleSlug: --Power.PurpleSlugs; break;
		}
	}
};

#pragma once

#include "Application/Purse.h"

// What a player carries, as plain counts, for specs: the starter project's inventory component
// is a stub.
class FFSSpecPurse final : public FieldSurveyor::Application::Purse
{
public:
	int CouponCount = 0;
	int ShardCount = 0;

	virtual int Coupons() const override { return CouponCount; }
	virtual void TakeCoupons(int Count) override { CouponCount -= Count; }
	virtual int PowerShards() const override { return ShardCount; }
	virtual void TakePowerShards(int Count) override { ShardCount -= Count; }
};

#pragma once

#include "Application/Purse.h"

namespace FieldSurveyor::Tests
{
    // A purse as plain counts, recording what was taken.
    class FakePurse final : public Application::Purse
    {
    public:
        int CouponCount = 0;
        int ShardCount = 0;
        int ShardsTaken = 0;

        int Coupons() const override { return CouponCount; }

        void TakeCoupons(int count) override { CouponCount -= count; }

        int PowerShards() const override { return ShardCount; }

        void TakePowerShards(int count) override
        {
            ShardCount -= count;
            ShardsTaken += count;
        }
    };
}

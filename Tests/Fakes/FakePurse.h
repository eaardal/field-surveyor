#pragma once

#include "Application/Purse.h"

#include <vector>

namespace FieldSurveyor::Tests
{
    // A purse as plain counts, recording what was taken.
    class FakePurse final : public Application::Purse
    {
    public:
        int CouponCount = 0;
        Domain::PowerItemCounts Power;
        std::vector<Domain::PowerItem> PowerItemsTaken;

        int Coupons() const override { return CouponCount; }

        void TakeCoupons(int count) override { CouponCount -= count; }

        Domain::PowerItemCounts PowerItems() const override { return Power; }

        void TakePowerItem(Domain::PowerItem item) override
        {
            PowerItemsTaken.push_back(item);
            switch (item)
            {
            case Domain::PowerItem::BlueSlug: --Power.BlueSlugs; break;
            case Domain::PowerItem::PowerShard: --Power.PowerShards; break;
            case Domain::PowerItem::YellowSlug: --Power.YellowSlugs; break;
            case Domain::PowerItem::PurpleSlug: --Power.PurpleSlugs; break;
            }
        }
    };
}

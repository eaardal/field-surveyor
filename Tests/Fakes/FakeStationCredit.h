#pragma once

#include "Application/StationCredit.h"

#include <vector>

namespace FieldSurveyor::Tests
{
    // A station's slots as plain counts, recording what was taken.
    class FakeStationCredit final : public Application::StationCredit
    {
    public:
        int CouponCount = 0;
        Domain::PowerSlotContents Power;
        std::vector<Domain::PowerItem> PowerItemsTaken;

        int Coupons() const override { return CouponCount; }

        void TakeCoupons(int count) override { CouponCount -= count; }

        Domain::PowerSlotContents PowerItems() const override { return Power; }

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

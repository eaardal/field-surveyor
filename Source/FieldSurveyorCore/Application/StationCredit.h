#pragma once

#include "Domain/PowerSlot.h"

namespace FieldSurveyor::Application
{
    // Port: a Survey Station's Coupon slot and Power slot, which its commands are paid from.
    // The game adapter takes the items out of the station's inventory.
    class StationCredit
    {
    public:
        virtual ~StationCredit() = default;

        virtual int Coupons() const = 0;
        virtual void TakeCoupons(int count) = 0;

        virtual Domain::PowerSlotContents PowerItems() const = 0;
        virtual void TakePowerItem(Domain::PowerItem item) = 0;
    };
}

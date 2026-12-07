#pragma once

#include "Domain/PowerItems.h"

namespace FieldSurveyor::Application
{
    // Port: what the paying player carries, which a Survey Station's commands are paid from.
    // The game adapter takes the items out of the player's inventory.
    class Purse
    {
    public:
        virtual ~Purse() = default;

        virtual int Coupons() const = 0;
        virtual void TakeCoupons(int count) = 0;

        virtual Domain::PowerItemCounts PowerItems() const = 0;
        virtual void TakePowerItem(Domain::PowerItem item) = 0;
    };
}

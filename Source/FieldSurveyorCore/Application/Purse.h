#pragma once

namespace FieldSurveyor::Application
{
    // Port: what the paying player carries, which a Survey Station's commands are paid from:
    // FICSIT Coupons for charting, Power Shards for sweeps. The game adapter takes the items out
    // of the player's inventory.
    class Purse
    {
    public:
        virtual ~Purse() = default;

        virtual int Coupons() const = 0;
        virtual void TakeCoupons(int count) = 0;

        virtual int PowerShards() const = 0;
        virtual void TakePowerShards(int count) = 0;
    };
}

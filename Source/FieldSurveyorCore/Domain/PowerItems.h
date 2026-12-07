#pragma once

namespace FieldSurveyor::Domain
{
    // The power items an earlier version kept in a station as credit for sweeps; a station still
    // holding some hands them back from its screen. Sweeps now cost Power Shards
    // (Sweep::PowerShardCost) from what the player carries.
    enum class PowerItem
    {
        BlueSlug,
        PowerShard,
        YellowSlug,
        PurpleSlug,
    };

    // How many of each power item a purse holds.
    struct PowerItemCounts
    {
        int BlueSlugs = 0;
        int PowerShards = 0;
        int YellowSlugs = 0;
        int PurpleSlugs = 0;

        constexpr int CountOf(PowerItem item) const
        {
            switch (item)
            {
            case PowerItem::BlueSlug: return BlueSlugs;
            case PowerItem::PowerShard: return PowerShards;
            case PowerItem::YellowSlug: return YellowSlugs;
            case PowerItem::PurpleSlug: return PurpleSlugs;
            }
            return 0;
        }

        constexpr int Total() const { return BlueSlugs + PowerShards + YellowSlugs + PurpleSlugs; }
    };
}

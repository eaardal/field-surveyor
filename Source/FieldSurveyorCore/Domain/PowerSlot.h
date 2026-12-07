#pragma once

#include <optional>

namespace FieldSurveyor::Domain
{
    // What a sweep can spend, in the order it spends them: the least valuable first.
    enum class PowerItem
    {
        BlueSlug,
        PowerShard,
        YellowSlug,
        PurpleSlug,
    };

    // What a station's Power slot holds.
    struct PowerSlotContents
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

    // Empty when the slot holds nothing a sweep can spend.
    constexpr std::optional<PowerItem> NextPowerItemToSpend(const PowerSlotContents& contents)
    {
        for (const PowerItem item : {PowerItem::BlueSlug, PowerItem::PowerShard, PowerItem::YellowSlug, PowerItem::PurpleSlug})
        {
            if (contents.CountOf(item) > 0)
            {
                return item;
            }
        }
        return std::nullopt;
    }
}

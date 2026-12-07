#include "Application/StationCommands.h"

#include <algorithm>

namespace FieldSurveyor::Application
{
    using namespace Domain;

    ChartResult ChartTile(ChartedTiles& tiles, Tile tile, StationCredit& credit, int price)
    {
        if (tiles.IsCharted(tile))
        {
            return ChartResult::AlreadyCharted;
        }
        const int cost = std::max(price, 0);
        if (credit.Coupons() < cost)
        {
            return ChartResult::NotEnoughCoupons;
        }
        if (cost > 0)
        {
            credit.TakeCoupons(cost);
        }
        (void)tiles.Chart(tile);
        return ChartResult::Charted;
    }

    SweepOutcome StartSweep(const ResourceSet& chosen, const ResourceSet& scannable, const SweepConditions& conditions,
        StationCredit& credit, double nowSeconds)
    {
        if (chosen.empty())
        {
            return {SweepResult::NothingChosen};
        }
        if (!std::ranges::all_of(chosen, [&](const ResourceId& resource) { return scannable.contains(resource); }))
        {
            return {SweepResult::NotScannable};
        }
        if (!conditions.Uplink)
        {
            return {SweepResult::NoUplink};
        }
        if (!conditions.HasPower)
        {
            return {SweepResult::NoPower};
        }
        if (conditions.LastSweepStartSeconds && nowSeconds < *conditions.LastSweepStartSeconds + Sweep::ArmTurnSeconds)
        {
            return {SweepResult::ArmStillTurning};
        }
        const std::optional<PowerItem> item = NextPowerItemToSpend(credit.PowerItems());
        if (!item)
        {
            return {SweepResult::NoPowerItem};
        }

        credit.TakePowerItem(*item);
        return SweepOutcome{
            .Result = SweepResult::Started,
            .Started = Sweep{.Resources = chosen, .Origin = *conditions.Uplink, .StartSeconds = nowSeconds},
            .Spent = item,
        };
    }
}

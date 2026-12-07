#include "Application/StationCommands.h"

#include <algorithm>

namespace FieldSurveyor::Application
{
    using namespace Domain;

    ChartResult CheckChart(const ChartedTiles& tiles, Tile tile, int coupons, int price)
    {
        if (tiles.IsCharted(tile))
        {
            return ChartResult::AlreadyCharted;
        }
        return coupons < std::max(price, 0) ? ChartResult::NotEnoughCoupons : ChartResult::Charted;
    }

    ChartResult ChartTile(ChartedTiles& tiles, Tile tile, Purse& credit, int price)
    {
        if (const ChartResult check = CheckChart(tiles, tile, credit.Coupons(), price); check != ChartResult::Charted)
        {
            return check;
        }
        const int cost = std::max(price, 0);
        if (cost > 0)
        {
            credit.TakeCoupons(cost);
        }
        (void)tiles.Chart(tile);
        return ChartResult::Charted;
    }

    SweepResult CheckSweep(const ResourceSet& chosen, const ResourceSet& scannable, const SweepConditions& conditions,
        int powerShards, double nowSeconds)
    {
        if (chosen.empty())
        {
            return SweepResult::NothingChosen;
        }
        if (!std::ranges::all_of(chosen, [&](const ResourceId& resource) { return scannable.contains(resource); }))
        {
            return SweepResult::NotScannable;
        }
        if (!conditions.Uplink)
        {
            return SweepResult::NoUplink;
        }
        if (!conditions.HasPower)
        {
            return SweepResult::NoPower;
        }
        if (conditions.LastSweepStartSeconds && nowSeconds < *conditions.LastSweepStartSeconds + Sweep::ArmTurnSeconds)
        {
            return SweepResult::ArmStillTurning;
        }
        if (powerShards < Sweep::PowerShardCost)
        {
            return SweepResult::NoPowerShard;
        }
        return SweepResult::Started;
    }

    SweepOutcome StartSweep(const ResourceSet& chosen, const ResourceSet& scannable, const SweepConditions& conditions,
        Purse& credit, double nowSeconds)
    {
        if (const SweepResult check = CheckSweep(chosen, scannable, conditions, credit.PowerShards(), nowSeconds);
            check != SweepResult::Started)
        {
            return {check};
        }
        credit.TakePowerShards(Sweep::PowerShardCost);
        return SweepOutcome{
            .Result = SweepResult::Started,
            .Started = Sweep{.Resources = chosen, .Origin = *conditions.Uplink, .StartSeconds = nowSeconds},
        };
    }
}

#pragma once

#include "Application/StationCredit.h"
#include "Domain/ChartedTiles.h"
#include "Domain/CoreApi.h"
#include "Domain/Ids.h"
#include "Domain/PowerSlot.h"
#include "Domain/Sweep.h"
#include "Domain/Tile.h"
#include "Domain/WorldPoint.h"

#include <optional>

namespace FieldSurveyor::Application
{
    enum class [[nodiscard]] ChartResult
    {
        Charted,
        AlreadyCharted,
        NotEnoughCoupons,
    };

    // Charts the tile for `price` coupons from the station's Coupon slot (the mod setting, 5 by
    // default; 0 or below charts for free). Takes nothing unless it charts.
    FS_CORE_API ChartResult ChartTile(Domain::ChartedTiles& tiles, Domain::Tile tile, StationCredit& credit, int price);

    // What charting the tile would give, with this many coupons in the slot; changes nothing.
    FS_CORE_API ChartResult CheckChart(const Domain::ChartedTiles& tiles, Domain::Tile tile, int coupons, int price);

    // What the station knows when asked to sweep.
    struct SweepConditions
    {
        // The Space Elevator's position, when one stands in the world.
        std::optional<Domain::WorldPoint> Uplink;
        bool HasPower = false;
        // When this station last started a sweep.
        std::optional<double> LastSweepStartSeconds;
    };

    // Refusals in the order they are checked, so the player hears of the first that applies.
    enum class SweepResult
    {
        Started,
        NothingChosen,
        // A chosen resource is not one the player can scan for.
        NotScannable,
        NoUplink,
        NoPower,
        // The station's last sweep arm is still turning.
        ArmStillTurning,
        // The Power slot holds no Power Slug or Power Shard.
        NoPowerItem,
    };

    struct [[nodiscard]] SweepOutcome
    {
        SweepResult Result = SweepResult::Started;
        std::optional<Domain::Sweep> Started;
        std::optional<Domain::PowerItem> Spent;
    };

    // Starts a sweep for the chosen resources from the Space Elevator, spending the least valuable
    // power item in the station's Power slot. Takes nothing when it refuses.
    // What starting a sweep would give (Started when it would start), with this in the Power slot;
    // changes nothing.
    FS_CORE_API SweepResult CheckSweep(const Domain::ResourceSet& chosen, const Domain::ResourceSet& scannable,
        const SweepConditions& conditions, const Domain::PowerSlotContents& powerItems, double nowSeconds);

    FS_CORE_API SweepOutcome StartSweep(const Domain::ResourceSet& chosen, const Domain::ResourceSet& scannable,
        const SweepConditions& conditions, StationCredit& credit, double nowSeconds);
}

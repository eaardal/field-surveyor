#pragma once

#include "Application/Purse.h"
#include "Domain/ChartedTiles.h"
#include "Domain/CoreApi.h"
#include "Domain/Ids.h"
#include "Domain/Sweep.h"
#include "Domain/Tile.h"
#include "Domain/WorldPoint.h"

#include <cstddef>
#include <optional>
#include <span>

namespace FieldSurveyor::Application
{
    enum class [[nodiscard]] ChartResult
    {
        Charted,
        AlreadyCharted,
        NotEnoughCoupons,
    };

    // Charts the tile for `price` coupons from the payer's purse (the mod setting, 5 by
    // default; 0 or below charts for free). Takes nothing unless it charts.
    FS_CORE_API ChartResult ChartTile(Domain::ChartedTiles& tiles, Domain::Tile tile, Purse& credit, int price);

    // What charting the tile would give, with this many coupons in the purse; changes nothing.
    FS_CORE_API ChartResult CheckChart(const Domain::ChartedTiles& tiles, Domain::Tile tile, int coupons, int price);

    // What the station knows when asked to sweep.
    struct SweepConditions
    {
        // The Space Elevator's position, when one stands in the world.
        std::optional<Domain::WorldPoint> Uplink;
        bool HasPower = false;
        // When this station last started a sweep.
        std::optional<double> LastSweepStartSeconds;
        // How long the blips of a sweep started now last (Domain::BlipSecondsFor).
        double BlipSeconds = Domain::Sweep::DefaultBlipSeconds;
    };

    // Refusals in the order they are checked, so the player hears of the first that applies.
    enum class SweepResult
    {
        Started,
        NothingChosen,
        // A chosen resource is not one the player can scan for.
        NotScannable,
        // A Survey Tablet's sweep: no Survey Station stands anywhere to sweep through.
        NoStation,
        NoUplink,
        NoPower,
        // The station's last sweep arm is still turning.
        ArmStillTurning,
        // The purse holds fewer Power Shards than a sweep costs.
        NoPowerShard,
    };

    struct [[nodiscard]] SweepOutcome
    {
        SweepResult Result = SweepResult::Started;
        std::optional<Domain::Sweep> Started;
    };

    // What starting a sweep would give (Started when it would start), with this many Power Shards
    // in the purse; changes nothing.
    FS_CORE_API SweepResult CheckSweep(const Domain::ResourceSet& chosen, const Domain::ResourceSet& scannable,
        const SweepConditions& conditions, int powerShards, double nowSeconds);

    // Starts a sweep for the chosen resources from the Space Elevator, for Sweep::PowerShardCost
    // Power Shards from the payer's purse. Takes nothing when it refuses.
    FS_CORE_API SweepOutcome StartSweep(const Domain::ResourceSet& chosen, const Domain::ResourceSet& scannable,
        const SweepConditions& conditions, Purse& credit, double nowSeconds);

    // A Survey Station, as a Survey Tablet's sweep sees it: where it stands, and what it knows.
    struct RemoteStation
    {
        Domain::WorldPoint At;
        SweepConditions Conditions;
    };

    struct [[nodiscard]] RemoteSweepCheck
    {
        SweepResult Result = SweepResult::Started;
        // The station it would go through (an index into the stations given).
        std::optional<std::size_t> Station;
    };

    // Which station a Survey Tablet's sweep goes through, for a player at the point who carries
    // this many Power Shards: of the stations that would start it now, the nearest. Failing that,
    // the one nearest to starting it (a turning arm before no power, the nearest of equals), with
    // its refusal. Changes nothing; the sweep then starts through that station (StartSweep).
    FS_CORE_API RemoteSweepCheck CheckRemoteSweep(const Domain::ResourceSet& chosen,
        const Domain::ResourceSet& scannable, std::span<const RemoteStation> stations, Domain::WorldPoint player,
        int powerShards, double nowSeconds);
}

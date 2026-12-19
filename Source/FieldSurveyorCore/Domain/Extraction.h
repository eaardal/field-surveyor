#pragma once

#include "Domain/CoreApi.h"
#include "Domain/Node.h"
#include "Domain/Purity.h"

#include <optional>
#include <string>
#include <vector>

namespace FieldSurveyor::Domain
{
    // Which nodes a building takes from.
    enum class ExtractorFits
    {
        // An ore node: the miners.
        SolidNode,
        // A crude oil node: the oil extractor.
        FluidNode,
        // A Resource Well's satellite nodes: the Resource Well Extractor.
        WellSatellite,
        // A geyser: the geothermal generator.
        Geyser,
    };

    // A building that takes from a node, as the game defines it: what it gets on a Normal node at
    // 100%, per minute (items, or cubic metres for fluids), or for a geothermal generator the
    // range of megawatts its output swings through. A steady extractor's low and high are equal.
    struct Extractor
    {
        std::string Name;
        double NormalLow = 0.0;
        double NormalHigh = 0.0;
        ExtractorFits Fits = ExtractorFits::SolidNode;
        bool Overclockable = true;
    };

    // What a node's purity multiplies a building's rate by: the game's values by default.
    struct PurityMultipliers
    {
        double Impure = 0.5;
        double Normal = 1.0;
        double Pure = 2.0;

        constexpr double Of(Purity purity) const
        {
            switch (purity)
            {
            case Purity::Impure: return Impure;
            case Purity::Normal: return Normal;
            case Purity::Pure: return Pure;
            }
            return Normal;
        }
    };

    // The highest clock speed: three Power Shards, 250%.
    inline constexpr double MaxClock = 2.5;

    enum class YieldUnit
    {
        ItemsPerMinute,
        CubicMetresPerMinute,
        Megawatts,
    };

    struct Yield
    {
        double Low = 0.0;
        double High = 0.0;
    };

    // One line of a node's tooltip: a building, how many of them (an extractor on each of a
    // Resource Well's satellites), and what they get at 100% and, if it can be, overclocked.
    struct ExtractionRow
    {
        std::string Extractor;
        int Count = 1;
        YieldUnit Unit = YieldUnit::ItemsPerMinute;
        Yield AtFullClock;
        std::optional<Yield> Overclocked;
    };

    // The buildings that fit the node, in the order given, with what each gets from it. A fluid
    // resource node (crude oil) takes fluid extractors; a solid one, miners. A find takes none.
    FS_CORE_API std::vector<ExtractionRow> ExtractionTable(const Node& node, bool fluidResource,
        const std::vector<Extractor>& extractors, const PurityMultipliers& multipliers);

    // The building on a claimed node, as Extractor Telemetry reads it.
    struct ExtractorReading
    {
        // As the game names it: "Miner Mk.2", "Resource Well Pressurizer".
        std::string Building;
        // Its clock speed, 1 at 100%. For a Resource Well, the pressurizer's, which sets its
        // extractors'.
        double Clock = 1.0;
        int PowerShards = 0;
        // Somersloops in its slots, for a building that takes them: none of the game's own
        // extractors do.
        int Somersloops = 0;
        bool TakesSomersloops = false;
        // What its Somersloops multiply its output by: 1 without.
        double ProductionBoost = 1.0;
        // For a Resource Well: the extractors on its satellites.
        int SatelliteExtractors = 0;

        bool operator==(const ExtractorReading&) const = default;
    };

    // What the building on a node gets from it now.
    struct Output
    {
        YieldUnit Unit = YieldUnit::ItemsPerMinute;
        Yield Rate;
    };

    // What the building read on the node gets from it now, at its clock and production boost and
    // the node's purity. For a Resource Well, the extractors on its claimed satellites, added up,
    // at the pressurizer's clock; for a geyser, the generator's swing, which no clock changes.
    // Empty for a building the game's list does not hold (one of another mod's).
    FS_CORE_API std::optional<Output> OutputNow(const Node& node, bool fluidResource, const ExtractorReading& reading,
        const std::vector<Extractor>& extractors, const PurityMultipliers& multipliers);
}

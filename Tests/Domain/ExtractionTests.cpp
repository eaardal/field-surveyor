#include "Domain/Extraction.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace FieldSurveyor::Domain;
using Catch::Matchers::WithinAbs;

namespace
{
    const std::vector<Extractor> Extractors = {
        {.Name = "Miner Mk.1", .NormalLow = 60.0, .NormalHigh = 60.0, .Fits = ExtractorFits::SolidNode},
        {.Name = "Miner Mk.2", .NormalLow = 120.0, .NormalHigh = 120.0, .Fits = ExtractorFits::SolidNode},
        {.Name = "Oil Extractor", .NormalLow = 120.0, .NormalHigh = 120.0, .Fits = ExtractorFits::FluidNode},
        {.Name = "Resource Well Extractor", .NormalLow = 60.0, .NormalHigh = 60.0, .Fits = ExtractorFits::WellSatellite},
        {.Name = "Geothermal Generator", .NormalLow = 100.0, .NormalHigh = 300.0, .Fits = ExtractorFits::Geyser,
         .Overclockable = false},
    };

    Node NodeOf(NodeKind kind, Purity purity)
    {
        return Node{.Id = NodeId{"node"}, .Resource = ResourceId{"ore"}, .Kind = kind, .Purity = purity};
    }
}

TEST_CASE("A solid node lists its miners at 100% and at 250%, scaled by purity", "[Extraction]")
{
    const std::vector<ExtractionRow> rows =
        ExtractionTable(NodeOf(NodeKind::ResourceNode, Purity::Pure), false, Extractors, PurityMultipliers{});

    REQUIRE(rows.size() == 2);
    CHECK(rows[0].Extractor == "Miner Mk.1");
    CHECK(rows[0].Unit == YieldUnit::ItemsPerMinute);
    CHECK_THAT(rows[0].AtFullClock.Low, WithinAbs(120.0, 1e-9));
    REQUIRE(rows[0].Overclocked.has_value());
    CHECK_THAT(rows[0].Overclocked->Low, WithinAbs(300.0, 1e-9));
    CHECK(rows[1].Extractor == "Miner Mk.2");
    CHECK_THAT(rows[1].AtFullClock.Low, WithinAbs(240.0, 1e-9));
    CHECK_THAT(rows[1].Overclocked->High, WithinAbs(600.0, 1e-9));
}

TEST_CASE("An impure node halves the rate", "[Extraction]")
{
    const std::vector<ExtractionRow> rows =
        ExtractionTable(NodeOf(NodeKind::ResourceNode, Purity::Impure), false, Extractors, PurityMultipliers{});
    CHECK_THAT(rows[0].AtFullClock.Low, WithinAbs(30.0, 1e-9));
}

TEST_CASE("A fluid node lists the extractors for fluids, in cubic metres", "[Extraction]")
{
    const std::vector<ExtractionRow> rows =
        ExtractionTable(NodeOf(NodeKind::ResourceNode, Purity::Normal), true, Extractors, PurityMultipliers{});

    REQUIRE(rows.size() == 1);
    CHECK(rows[0].Extractor == "Oil Extractor");
    CHECK(rows[0].Unit == YieldUnit::CubicMetresPerMinute);
    CHECK_THAT(rows[0].AtFullClock.Low, WithinAbs(120.0, 1e-9));
    CHECK_THAT(rows[0].Overclocked->Low, WithinAbs(300.0, 1e-9));
}

TEST_CASE("A Resource Well adds up an extractor on every satellite", "[Extraction]")
{
    Node well = NodeOf(NodeKind::ResourceWell, Purity::Normal);
    well.Satellites = {
        WellSatellite{.Id = NodeId{"a"}, .Purity = Purity::Impure},
        WellSatellite{.Id = NodeId{"b"}, .Purity = Purity::Pure},
        WellSatellite{.Id = NodeId{"c"}, .Purity = Purity::Pure},
    };

    const std::vector<ExtractionRow> rows = ExtractionTable(well, true, Extractors, PurityMultipliers{});

    REQUIRE(rows.size() == 1);
    CHECK(rows[0].Extractor == "Resource Well Extractor");
    CHECK(rows[0].Count == 3);
    CHECK(rows[0].Unit == YieldUnit::CubicMetresPerMinute);
    CHECK_THAT(rows[0].AtFullClock.Low, WithinAbs(30.0 + 120.0 + 120.0, 1e-9));
    CHECK_THAT(rows[0].Overclocked->Low, WithinAbs(675.0, 1e-9));
}

TEST_CASE("A geyser lists its generator's range of power, which cannot be overclocked", "[Extraction]")
{
    const std::vector<ExtractionRow> rows =
        ExtractionTable(NodeOf(NodeKind::Geyser, Purity::Pure), false, Extractors, PurityMultipliers{});

    REQUIRE(rows.size() == 1);
    CHECK(rows[0].Unit == YieldUnit::Megawatts);
    CHECK_THAT(rows[0].AtFullClock.Low, WithinAbs(200.0, 1e-9));
    CHECK_THAT(rows[0].AtFullClock.High, WithinAbs(600.0, 1e-9));
    CHECK_FALSE(rows[0].Overclocked.has_value());
}

TEST_CASE("The game's purity multipliers are used when given", "[Extraction]")
{
    const PurityMultipliers modded{.Impure = 0.25, .Normal = 1.0, .Pure = 4.0};
    const std::vector<ExtractionRow> rows =
        ExtractionTable(NodeOf(NodeKind::ResourceNode, Purity::Pure), false, Extractors, modded);
    CHECK_THAT(rows[0].AtFullClock.Low, WithinAbs(240.0, 1e-9));
}

TEST_CASE("A node without a fitting extractor has an empty table", "[Extraction]")
{
    CHECK(ExtractionTable(NodeOf(NodeKind::Geyser, Purity::Normal), false, {}, PurityMultipliers{}).empty());
}

TEST_CASE("A miner's output now follows its clock speed and the node's purity", "[Extraction]")
{
    const ExtractorReading reading{.Building = "Miner Mk.2", .Clock = 1.5, .PowerShards = 1};
    const std::optional<Output> now =
        OutputNow(NodeOf(NodeKind::ResourceNode, Purity::Pure), false, reading, Extractors, PurityMultipliers{});
    REQUIRE(now.has_value());
    CHECK(now->Unit == YieldUnit::ItemsPerMinute);
    CHECK_THAT(now->Rate.Low, WithinAbs(360.0, 1e-9));
    CHECK_THAT(now->Rate.High, WithinAbs(360.0, 1e-9));
}

TEST_CASE("Somersloops multiply a building's output by its production boost", "[Extraction]")
{
    const ExtractorReading reading{.Building = "Miner Mk.1", .Clock = 1.0, .Somersloops = 1, .TakesSomersloops = true,
                                   .ProductionBoost = 2.0};
    const std::optional<Output> now =
        OutputNow(NodeOf(NodeKind::ResourceNode, Purity::Normal), false, reading, Extractors, PurityMultipliers{});
    REQUIRE(now.has_value());
    CHECK_THAT(now->Rate.Low, WithinAbs(120.0, 1e-9));
}

TEST_CASE("A Resource Well's output adds up its claimed satellites at the pressurizer's clock", "[Extraction]")
{
    Node well = NodeOf(NodeKind::ResourceWell, Purity::Normal);
    well.Satellites = {
        WellSatellite{.Id = NodeId{"a"}, .Purity = Purity::Impure, .Claimed = true},
        WellSatellite{.Id = NodeId{"b"}, .Purity = Purity::Pure, .Claimed = true},
        WellSatellite{.Id = NodeId{"c"}, .Purity = Purity::Pure, .Claimed = false},
    };
    const ExtractorReading reading{.Building = "Resource Well Pressurizer", .Clock = 2.0, .SatelliteExtractors = 2};
    const std::optional<Output> now = OutputNow(well, true, reading, Extractors, PurityMultipliers{});
    REQUIRE(now.has_value());
    CHECK(now->Unit == YieldUnit::CubicMetresPerMinute);
    CHECK_THAT(now->Rate.Low, WithinAbs((30.0 + 120.0) * 2.0, 1e-9));
}

TEST_CASE("A geothermal generator's output swings with the geyser, whatever its clock", "[Extraction]")
{
    const ExtractorReading reading{.Building = "Geothermal Generator"};
    const std::optional<Output> now =
        OutputNow(NodeOf(NodeKind::Geyser, Purity::Pure), false, reading, Extractors, PurityMultipliers{});
    REQUIRE(now.has_value());
    CHECK(now->Unit == YieldUnit::Megawatts);
    CHECK_THAT(now->Rate.Low, WithinAbs(200.0, 1e-9));
    CHECK_THAT(now->Rate.High, WithinAbs(600.0, 1e-9));
}

TEST_CASE("A building the game does not list gives no output", "[Extraction]")
{
    const ExtractorReading reading{.Building = "Modded Drill"};
    CHECK_FALSE(OutputNow(NodeOf(NodeKind::ResourceNode, Purity::Pure), false, reading, Extractors, PurityMultipliers{})
                    .has_value());
}

TEST_CASE("Finds list no buildings", "[Extraction]")
{
    CHECK(ExtractionTable(NodeOf(NodeKind::CrashSite, Purity::Normal), false, Extractors, PurityMultipliers{}).empty());
}

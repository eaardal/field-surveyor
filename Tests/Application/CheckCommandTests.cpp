#include "Application/StationCommands.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;
using FieldSurveyor::Application::ChartResult;
using FieldSurveyor::Application::CheckChart;
using FieldSurveyor::Application::CheckSweep;
using FieldSurveyor::Application::SweepConditions;
using FieldSurveyor::Application::SweepResult;

// The checks the screen runs to say why a button is off, before asking the server.

namespace
{
    const ResourceId Iron{"/Script/FactoryGame.Desc_OreIron_C"};
    const ResourceId Uranium{"/Script/FactoryGame.Desc_OreUranium_C"};
    const ResourceSet Scannable{Iron};
    const PowerSlotContents OneSlug{.BlueSlugs = 1};

    SweepConditions Ready()
    {
        return SweepConditions{.Uplink = WorldPoint{0.0, 0.0}, .HasPower = true};
    }
}

TEST_CASE("A sweep checks out when everything is ready", "[CheckSweep]")
{
    CHECK(CheckSweep({Iron}, Scannable, Ready(), OneSlug, 100.0) == SweepResult::Started);
}

TEST_CASE("A sweep check gives the first refusal, in the order a sweep checks them", "[CheckSweep]")
{
    CHECK(CheckSweep({}, Scannable, SweepConditions{}, PowerSlotContents{}, 0.0) == SweepResult::NothingChosen);
    CHECK(CheckSweep({Uranium}, Scannable, SweepConditions{}, PowerSlotContents{}, 0.0) == SweepResult::NotScannable);
    CHECK(CheckSweep({Iron}, Scannable, SweepConditions{}, PowerSlotContents{}, 0.0) == SweepResult::NoUplink);

    SweepConditions unpowered = Ready();
    unpowered.HasPower = false;
    CHECK(CheckSweep({Iron}, Scannable, unpowered, PowerSlotContents{}, 0.0) == SweepResult::NoPower);

    SweepConditions turning = Ready();
    turning.LastSweepStartSeconds = 95.0;
    CHECK(CheckSweep({Iron}, Scannable, turning, PowerSlotContents{}, 100.0) == SweepResult::ArmStillTurning);
    CHECK(CheckSweep({Iron}, Scannable, turning, OneSlug, 105.0) == SweepResult::Started);

    CHECK(CheckSweep({Iron}, Scannable, Ready(), PowerSlotContents{}, 100.0) == SweepResult::NoPowerItem);
}

TEST_CASE("A chart check gives what charting would", "[CheckChart]")
{
    ChartedTiles charted;
    const Tile tile = *Tile::At(2, 3);
    CHECK(CheckChart(charted, tile, 5, 5) == ChartResult::Charted);
    CHECK(CheckChart(charted, tile, 4, 5) == ChartResult::NotEnoughCoupons);
    CHECK(CheckChart(charted, tile, 0, 0) == ChartResult::Charted);
    (void)charted.Chart(tile);
    CHECK(CheckChart(charted, tile, 100, 5) == ChartResult::AlreadyCharted);
}

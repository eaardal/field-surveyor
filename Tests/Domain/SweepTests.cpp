#include "Domain/Sweep.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <numbers>

using namespace FieldSurveyor::Domain;
using Catch::Matchers::WithinAbs;

namespace
{
    const ResourceId Iron{"/Script/FactoryGame.Desc_OreIron_C"};
    const ResourceId Copper{"/Script/FactoryGame.Desc_OreCopper_C"};
    const ResourceId Coal{"/Script/FactoryGame.Desc_Coal_C"};

    // A sweep from (1000, 1000), started at 100 s.
    Sweep IronAndCopperSweep()
    {
        return Sweep{.Resources = {Iron, Copper}, .Origin = {1000.0, 1000.0}, .StartSeconds = 100.0};
    }
}

TEST_CASE("The arm turns once in 10 seconds, and blips last 30", "[Sweep]")
{
    CHECK(Sweep::ArmTurnSeconds == 10.0);
    CHECK(Sweep::DefaultBlipSeconds == 30.0);
    CHECK(IronAndCopperSweep().BlipSeconds == 30.0);
    CHECK(IronAndCopperSweep().EndSeconds() == 140.0);
}

TEST_CASE("Long-Persistence Phosphor holds blips for 2 minutes", "[Sweep]")
{
    CHECK(BlipSecondsFor({}) == 30.0);
    CHECK(BlipSecondsFor({Research::LongPersistencePhosphor}) == 120.0);
    Sweep sweep = IronAndCopperSweep();
    sweep.BlipSeconds = Sweep::PhosphorBlipSeconds;
    // Due east, so lit at 102.5 s: full until 5 s before the end, then fading.
    CHECK(sweep.BlipBrightness({1500.0, 1000.0}, 200.0) == 1.0);
    CHECK_THAT(sweep.BlipBrightness({1500.0, 1000.0}, 220.0), WithinAbs(0.5, 1e-9));
    CHECK(sweep.BlipBrightness({1500.0, 1000.0}, 222.5) == 0.0);
    CHECK(sweep.EndSeconds() == 230.0);
}

TEST_CASE("A sweep covers only the resources chosen for it", "[Sweep]")
{
    const Sweep sweep = IronAndCopperSweep();
    CHECK(sweep.Covers(Iron));
    CHECK(sweep.Covers(Copper));
    CHECK_FALSE(sweep.Covers(Coal));
}

TEST_CASE("The arm starts pointing north (up the map) and turns clockwise", "[Sweep]")
{
    const Sweep sweep = IronAndCopperSweep();
    CHECK_THAT(sweep.LightUpSeconds({1000.0, 500.0}), WithinAbs(100.0, 1e-9));  // north
    CHECK_THAT(sweep.LightUpSeconds({1500.0, 1000.0}), WithinAbs(102.5, 1e-9)); // east
    CHECK_THAT(sweep.LightUpSeconds({1000.0, 1500.0}), WithinAbs(105.0, 1e-9)); // south
    CHECK_THAT(sweep.LightUpSeconds({500.0, 1000.0}), WithinAbs(107.5, 1e-9));  // west
    CHECK_THAT(sweep.LightUpSeconds({1500.0, 500.0}), WithinAbs(101.25, 1e-9)); // north-east
}

TEST_CASE("A node right at the origin lights up at the start", "[Sweep]")
{
    CHECK(IronAndCopperSweep().LightUpSeconds({1000.0, 1000.0}) == 100.0);
}

TEST_CASE("The arm's angle shows while it turns, clockwise from north", "[Sweep]")
{
    const Sweep sweep = IronAndCopperSweep();
    CHECK_FALSE(sweep.ArmRadians(99.0).has_value());
    CHECK_THAT(*sweep.ArmRadians(100.0), WithinAbs(0.0, 1e-9));
    CHECK_THAT(*sweep.ArmRadians(102.5), WithinAbs(std::numbers::pi / 2.0, 1e-9));
    CHECK_THAT(*sweep.ArmRadians(109.0), WithinAbs(1.8 * std::numbers::pi, 1e-9));
    CHECK_FALSE(sweep.ArmRadians(110.0).has_value());
}

TEST_CASE("A blip is dark until the arm reaches it", "[Sweep]")
{
    const Sweep sweep = IronAndCopperSweep();
    const WorldPoint south{1000.0, 1500.0}; // lights at 105 s
    CHECK(sweep.BlipBrightness(south, 104.9) == 0.0);
    CHECK(sweep.BlipBrightness(south, 105.0) == 1.0);
}

TEST_CASE("A blip holds full brightness, then fades out by 30 s after it lit up", "[Sweep]")
{
    const Sweep sweep = IronAndCopperSweep();
    const WorldPoint south{1000.0, 1500.0}; // lights at 105 s
    CHECK(sweep.BlipBrightness(south, 105.0 + 30.0 - Sweep::BlipFadeSeconds) == 1.0);
    CHECK_THAT(sweep.BlipBrightness(south, 105.0 + 30.0 - Sweep::BlipFadeSeconds / 2.0), WithinAbs(0.5, 1e-9));
    CHECK(sweep.BlipBrightness(south, 135.0) == 0.0);
    CHECK(sweep.BlipBrightness(south, 200.0) == 0.0);
}

TEST_CASE("A sweep is over when its last blip has faded", "[Sweep]")
{
    const Sweep sweep = IronAndCopperSweep();
    CHECK(sweep.EndSeconds() == 140.0);
    CHECK_FALSE(sweep.IsOver(139.9));
    CHECK(sweep.IsOver(140.0));
}

#include "Application/StationCommands.h"
#include "Fakes/FakePurse.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace FieldSurveyor::Domain;
using FieldSurveyor::Application::StartSweep;
using FieldSurveyor::Application::SweepConditions;
using FieldSurveyor::Application::SweepResult;
using FieldSurveyor::Tests::FakePurse;

namespace
{
    const ResourceId Iron{"/Script/FactoryGame.Desc_OreIron_C"};
    const ResourceId Copper{"/Script/FactoryGame.Desc_OreCopper_C"};
    const ResourceId Uranium{"/Script/FactoryGame.Desc_OreUranium_C"};
    const ResourceSet Scannable{Iron, Copper};

    // A powered station with an uplink to a Space Elevator at (500, -200), that has not swept yet.
    SweepConditions Ready()
    {
        return SweepConditions{.Uplink = WorldPoint{500.0, -200.0}, .HasPower = true};
    }

    FakePurse TwoShards()
    {
        FakePurse credit;
        credit.ShardCount = 2;
        return credit;
    }
}

TEST_CASE("A sweep starts from the Space Elevator, now, for the chosen resources", "[StartSweep]")
{
    FakePurse credit = TwoShards();
    const auto outcome = StartSweep({Iron, Copper}, Scannable, Ready(), credit, 42.0);

    CHECK(outcome.Result == SweepResult::Started);
    REQUIRE(outcome.Started.has_value());
    CHECK(outcome.Started->Resources == ResourceSet{Iron, Copper});
    CHECK(outcome.Started->Origin == WorldPoint{500.0, -200.0});
    CHECK(outcome.Started->StartSeconds == 42.0);
}

TEST_CASE("A sweep spends one Power Shard", "[StartSweep]")
{
    FakePurse credit = TwoShards();
    const auto outcome = StartSweep({Iron}, Scannable, Ready(), credit, 0.0);
    CHECK(outcome.Result == SweepResult::Started);
    CHECK(Sweep::PowerShardCost == 1);
    CHECK(credit.ShardsTaken == 1);
    CHECK(credit.ShardCount == 1);
}

TEST_CASE("A sweep needs a Power Shard in the purse", "[StartSweep]")
{
    FakePurse credit;
    const auto outcome = StartSweep({Iron}, Scannable, Ready(), credit, 0.0);
    CHECK(outcome.Result == SweepResult::NoPowerShard);
    CHECK_FALSE(outcome.Started.has_value());
}

TEST_CASE("A refused sweep takes nothing", "[StartSweep]")
{
    struct Case
    {
        ResourceSet Chosen;
        SweepConditions Conditions;
        SweepResult Expected;
    };
    const std::vector<Case> cases{
        {{}, Ready(), SweepResult::NothingChosen},
        {{Iron, Uranium}, Ready(), SweepResult::NotScannable},
        {{Iron}, SweepConditions{.HasPower = true}, SweepResult::NoUplink},
        {{Iron}, SweepConditions{.Uplink = WorldPoint{}, .HasPower = false}, SweepResult::NoPower},
    };
    for (const Case& refused : cases)
    {
        FakePurse credit = TwoShards();
        const auto outcome = StartSweep(refused.Chosen, Scannable, refused.Conditions, credit, 0.0);
        CHECK(outcome.Result == refused.Expected);
        CHECK_FALSE(outcome.Started.has_value());
        CHECK(credit.ShardsTaken == 0);
    }
}

TEST_CASE("A station sweeps again only once its arm has turned", "[StartSweep]")
{
    FakePurse credit = TwoShards();
    SweepConditions conditions = Ready();
    conditions.LastSweepStartSeconds = 100.0;

    CHECK(StartSweep({Iron}, Scannable, conditions, credit, 109.9).Result == SweepResult::ArmStillTurning);
    CHECK(credit.ShardsTaken == 0);
    CHECK(StartSweep({Iron}, Scannable, conditions, credit, 110.0).Result == SweepResult::Started);
}

TEST_CASE("A sweep's blips last as long as the station's research says", "[StartSweep]")
{
    FakePurse credit = TwoShards();
    CHECK(StartSweep({Iron}, Scannable, Ready(), credit, 0.0).Started->BlipSeconds == Sweep::DefaultBlipSeconds);
    SweepConditions phosphor = Ready();
    phosphor.BlipSeconds = BlipSecondsFor({Research::LongPersistencePhosphor});
    CHECK(StartSweep({Iron}, Scannable, phosphor, credit, 0.0).Started->BlipSeconds == 120.0);
}

#include "Application/StationCommands.h"
#include "Fakes/FakeStationCredit.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace FieldSurveyor::Domain;
using FieldSurveyor::Application::StartSweep;
using FieldSurveyor::Application::SweepConditions;
using FieldSurveyor::Application::SweepResult;
using FieldSurveyor::Tests::FakeStationCredit;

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

    FakeStationCredit OneOfEach()
    {
        FakeStationCredit credit;
        credit.Power = {.BlueSlugs = 1, .PowerShards = 1, .YellowSlugs = 1, .PurpleSlugs = 1};
        return credit;
    }
}

TEST_CASE("A sweep starts from the Space Elevator, now, for the chosen resources", "[StartSweep]")
{
    FakeStationCredit credit = OneOfEach();
    const auto outcome = StartSweep({Iron, Copper}, Scannable, Ready(), credit, 42.0);

    CHECK(outcome.Result == SweepResult::Started);
    REQUIRE(outcome.Started.has_value());
    CHECK(outcome.Started->Resources == ResourceSet{Iron, Copper});
    CHECK(outcome.Started->Origin == WorldPoint{500.0, -200.0});
    CHECK(outcome.Started->StartSeconds == 42.0);
}

TEST_CASE("A sweep spends one power item, the least valuable", "[StartSweep]")
{
    FakeStationCredit credit;
    credit.Power = {.PowerShards = 2, .PurpleSlugs = 1};

    const auto outcome = StartSweep({Iron}, Scannable, Ready(), credit, 0.0);
    CHECK(outcome.Spent == PowerItem::PowerShard);
    CHECK(credit.PowerItemsTaken == std::vector<PowerItem>{PowerItem::PowerShard});
}

TEST_CASE("A sweep needs a power item in the Power slot", "[StartSweep]")
{
    FakeStationCredit credit;
    const auto outcome = StartSweep({Iron}, Scannable, Ready(), credit, 0.0);
    CHECK(outcome.Result == SweepResult::NoPowerItem);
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
        FakeStationCredit credit = OneOfEach();
        const auto outcome = StartSweep(refused.Chosen, Scannable, refused.Conditions, credit, 0.0);
        CHECK(outcome.Result == refused.Expected);
        CHECK_FALSE(outcome.Started.has_value());
        CHECK_FALSE(outcome.Spent.has_value());
        CHECK(credit.PowerItemsTaken.empty());
    }
}

TEST_CASE("A station sweeps again only once its arm has turned", "[StartSweep]")
{
    FakeStationCredit credit = OneOfEach();
    SweepConditions conditions = Ready();
    conditions.LastSweepStartSeconds = 100.0;

    CHECK(StartSweep({Iron}, Scannable, conditions, credit, 109.9).Result == SweepResult::ArmStillTurning);
    CHECK(credit.PowerItemsTaken.empty());
    CHECK(StartSweep({Iron}, Scannable, conditions, credit, 110.0).Result == SweepResult::Started);
}

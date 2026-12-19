#include "Application/StationCommands.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace FieldSurveyor::Domain;
using FieldSurveyor::Application::CheckRemoteSweep;
using FieldSurveyor::Application::RemoteStation;
using FieldSurveyor::Application::SweepConditions;
using FieldSurveyor::Application::SweepResult;

namespace
{
    const ResourceId Iron{"/Script/FactoryGame.Desc_OreIron_C"};
    const ResourceId Uranium{"/Script/FactoryGame.Desc_OreUranium_C"};
    const ResourceSet Scannable{Iron};
    const WorldPoint Elevator{0.0, 0.0};

    RemoteStation Ready(WorldPoint at)
    {
        return RemoteStation{.At = at, .Conditions = SweepConditions{.Uplink = Elevator, .HasPower = true}};
    }

    RemoteStation Unpowered(WorldPoint at)
    {
        return RemoteStation{.At = at, .Conditions = SweepConditions{.Uplink = Elevator, .HasPower = false}};
    }

    RemoteStation Turning(WorldPoint at)
    {
        RemoteStation station = Ready(at);
        station.Conditions.LastSweepStartSeconds = 95.0;
        return station;
    }
}

TEST_CASE("A Survey Tablet sweeps through the nearest station that can sweep now", "[RemoteSweep]")
{
    const std::vector<RemoteStation> stations{Ready({9000.0, 0.0}), Unpowered({100.0, 0.0}), Ready({2000.0, 0.0}),
                                              Turning({50.0, 0.0})};
    const auto check = CheckRemoteSweep({Iron}, Scannable, stations, {0.0, 0.0}, 1, 100.0);
    CHECK(check.Result == SweepResult::Started);
    CHECK(check.Station == 2u);
}

TEST_CASE("Without a station that can sweep, the tablet says why the most ready one can't", "[RemoteSweep]")
{
    const std::vector<RemoteStation> stations{Unpowered({100.0, 0.0}), Turning({9000.0, 0.0})};
    const auto check = CheckRemoteSweep({Iron}, Scannable, stations, {0.0, 0.0}, 1, 100.0);
    CHECK(check.Result == SweepResult::ArmStillTurning);
    CHECK(check.Station == 1u);
    const auto none = CheckRemoteSweep({Iron}, Scannable, std::vector<RemoteStation>{Unpowered({1.0, 0.0})}, {}, 1, 100.0);
    CHECK(none.Result == SweepResult::NoPower);
}

TEST_CASE("A tablet's sweep is paid from what its holder carries", "[RemoteSweep]")
{
    const std::vector<RemoteStation> stations{Ready({9000.0, 0.0}), Ready({100.0, 0.0})};
    const auto check = CheckRemoteSweep({Iron}, Scannable, stations, {0.0, 0.0}, 0, 100.0);
    CHECK(check.Result == SweepResult::NoPowerShard);
    CHECK(check.Station == 1u);
}

TEST_CASE("A tablet needs a Survey Station somewhere to sweep through", "[RemoteSweep]")
{
    const auto check = CheckRemoteSweep({Iron}, Scannable, std::vector<RemoteStation>{}, {0.0, 0.0}, 1, 100.0);
    CHECK(check.Result == SweepResult::NoStation);
    CHECK_FALSE(check.Station.has_value());
}

TEST_CASE("A tablet's sweep is refused for what was chosen before any station is asked", "[RemoteSweep]")
{
    CHECK(CheckRemoteSweep({}, Scannable, std::vector<RemoteStation>{}, {}, 1, 0.0).Result == SweepResult::NothingChosen);
    CHECK(CheckRemoteSweep({Uranium}, Scannable, std::vector<RemoteStation>{}, {}, 1, 0.0).Result
          == SweepResult::NotScannable);
}

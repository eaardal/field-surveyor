#include "Domain/StatusLight.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

TEST_CASE("A station without power shows red, whatever it has charted", "[StatusLight]")
{
    CHECK(StationStatusLight({.Powered = false, .ChartedCount = 0, .Sweeping = false, .NowSeconds = 0.0}) == StatusLight::Red);
    CHECK(StationStatusLight({.Powered = false, .ChartedCount = 12, .Sweeping = true, .NowSeconds = 3.0}) == StatusLight::Red);
}

TEST_CASE("A powered station with nothing to keep up waits in amber, as an idle machine does", "[StatusLight]")
{
    CHECK(StationStatusLight({.Powered = true, .ChartedCount = 0, .Sweeping = false, .NowSeconds = 0.0}) == StatusLight::Amber);
}

TEST_CASE("A powered station keeping charted tiles up shows green", "[StatusLight]")
{
    CHECK(StationStatusLight({.Powered = true, .ChartedCount = 1, .Sweeping = false, .NowSeconds = 0.0}) == StatusLight::Green);
    CHECK(StationStatusLight({.Powered = true, .ChartedCount = 36, .Sweeping = false, .NowSeconds = 7.7}) == StatusLight::Green);
}

TEST_CASE("While its arm turns the green blinks twice a second, charted tiles or not", "[StatusLight]")
{
    const auto At = [](double now) { return StationStatusLight({.Powered = true, .ChartedCount = 0, .Sweeping = true, .NowSeconds = now}); };
    CHECK(At(10.0) == StatusLight::Green);
    CHECK(At(10.2) == StatusLight::Green);
    CHECK(At(10.3) == StatusLight::Off);
    CHECK(At(10.5) == StatusLight::Green);
    CHECK(At(10.8) == StatusLight::Off);
}

TEST_CASE("A board lamp is lit while the station has power and its tile is charted", "[StatusLight]")
{
    ChartedTiles charted;
    (void)charted.Chart(*Tile::At(1, 4));
    CHECK(IsTileLampLit(charted, *Tile::At(1, 4), true));
    CHECK_FALSE(IsTileLampLit(charted, *Tile::At(4, 1), true));
    CHECK_FALSE(IsTileLampLit(charted, *Tile::At(1, 4), false));
}

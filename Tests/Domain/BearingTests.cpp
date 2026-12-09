#include "Domain/Bearing.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;
using Catch::Approx;

TEST_CASE("Two points are as far apart as the straight line between them", "[Bearing]")
{
    CHECK(DistanceCm({0.0, 0.0}, {300.0, 400.0}) == Approx(500.0));
    CHECK(DistanceCm({-300.0, 100.0}, {-300.0, 100.0}) == 0.0);
}

TEST_CASE("Bearings run clockwise from north, which is up the map", "[Bearing]")
{
    const WorldPoint From{1000.0, 1000.0};
    CHECK(BearingDegrees(From, {1000.0, 0.0}) == Approx(0.0));
    CHECK(BearingDegrees(From, {2000.0, 0.0}) == Approx(45.0));
    CHECK(BearingDegrees(From, {2000.0, 1000.0}) == Approx(90.0));
    CHECK(BearingDegrees(From, {1000.0, 2000.0}) == Approx(180.0));
    CHECK(BearingDegrees(From, {0.0, 1000.0}) == Approx(270.0));
    CHECK(BearingDegrees(From, {0.0, 0.0}) == Approx(315.0));
}

TEST_CASE("A point has no bearing from itself, so it reads north", "[Bearing]")
{
    CHECK(BearingDegrees({5.0, 5.0}, {5.0, 5.0}) == 0.0);
}

TEST_CASE("Angles wrap round into 0 to 360 degrees", "[Bearing]")
{
    CHECK(WrapDegrees(-10.0) == Approx(350.0));
    CHECK(WrapDegrees(720.0) == Approx(0.0));
    CHECK(WrapDegrees(365.0) == Approx(5.0));
}

TEST_CASE("The game's yaw turns into the bearing the player faces", "[Bearing]")
{
    // Yaw 0 looks along +X, east; yaw 90 along +Y, down the map, south.
    CHECK(BearingOfYaw(0.0) == Approx(90.0));
    CHECK(BearingOfYaw(90.0) == Approx(180.0));
    CHECK(BearingOfYaw(-90.0) == Approx(0.0));
    CHECK(BearingOfYaw(180.0) == Approx(270.0));
    CHECK(BearingOfYaw(-180.0) == Approx(270.0));
}

TEST_CASE("A bearing names the nearest of the eight compass points", "[Bearing]")
{
    CHECK(CompassPoint(0.0) == "N");
    CHECK(CompassPoint(22.0) == "N");
    CHECK(CompassPoint(23.0) == "NE");
    CHECK(CompassPoint(90.0) == "E");
    CHECK(CompassPoint(135.0) == "SE");
    CHECK(CompassPoint(200.0) == "S");
    CHECK(CompassPoint(225.0) == "SW");
    CHECK(CompassPoint(270.0) == "W");
    CHECK(CompassPoint(315.0) == "NW");
    CHECK(CompassPoint(337.6) == "N");
    CHECK(CompassPoint(-45.0) == "NW");
}

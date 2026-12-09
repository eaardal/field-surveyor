#include "Domain/Route.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace FieldSurveyor::Domain;
using Catch::Approx;

namespace
{
    const NodeId IronNode{"Persistent_Level:PersistentLevel.BP_ResourceNode1"};
    const NodeId CopperNode{"Persistent_Level:PersistentLevel.BP_ResourceNode2"};

    Waypoint Spot(double x, double y)
    {
        return Waypoint{{x, y}, NodeId{}};
    }

    Waypoint AtNode(const NodeId& node, double x, double y)
    {
        return Waypoint{{x, y}, node};
    }
}

TEST_CASE("A route keeps its waypoints in the order they were set, nodes and spots alike", "[Route]")
{
    Route route;
    CHECK(route.IsEmpty());
    CHECK(route.Add(AtNode(IronNode, 1000.0, 0.0)) == AddWaypointResult::Added);
    CHECK(route.Add(Spot(5000.0, 5000.0)) == AddWaypointResult::Added);
    CHECK(route.Add(AtNode(CopperNode, -2000.0, 300.0)) == AddWaypointResult::Added);
    REQUIRE(route.Count() == 3);
    CHECK(route.Waypoints()[0].IsNode());
    CHECK_FALSE(route.Waypoints()[1].IsNode());
    CHECK(route.Waypoints()[2].Node == CopperNode);
    REQUIRE(route.Next() != nullptr);
    CHECK(route.Next()->Node == IronNode);
}

TEST_CASE("A node is on a route once, while a spot may come again", "[Route]")
{
    Route route;
    (void)route.Add(AtNode(IronNode, 1000.0, 0.0));
    CHECK(route.Add(AtNode(IronNode, 1000.0, 0.0)) == AddWaypointResult::AlreadyOnRoute);
    (void)route.Add(Spot(0.0, 0.0));
    CHECK(route.Add(Spot(0.0, 0.0)) == AddWaypointResult::Added);
    CHECK(route.Count() == 3);
}

TEST_CASE("A route holds at most 20 waypoints", "[Route]")
{
    Route route;
    for (std::size_t i = 0; i < Route::MostWaypoints; ++i)
    {
        CHECK(route.Add(Spot(static_cast<double>(i) * 100.0, 0.0)) == AddWaypointResult::Added);
    }
    CHECK(route.Add(Spot(-1.0, -1.0)) == AddWaypointResult::Full);
    CHECK(route.Count() == 20);
}

namespace
{
    // 20 m for both kinds of waypoint.
    constexpr ArrivalReach Within20m{2000.0, 2000.0};
}

TEST_CASE("Reaching the first waypoint, within its reach, drops it and the route leads on to the next", "[Route]")
{
    Route route;
    (void)route.Add(Spot(10000.0, 0.0));
    (void)route.Add(Spot(20000.0, 0.0));
    CHECK(route.Arrive({7950.0, 0.0}, Within20m) == 0);
    CHECK(route.Count() == 2);
    CHECK(route.Arrive({10000.0, 1999.0}, Within20m) == 1);
    REQUIRE(route.Count() == 1);
    CHECK(route.Next()->At == WorldPoint{20000.0, 0.0});
}

TEST_CASE("Only the first waypoint counts: standing at a later one drops nothing", "[Route]")
{
    Route route;
    (void)route.Add(Spot(10000.0, 0.0));
    (void)route.Add(Spot(0.0, 0.0));
    CHECK(route.Arrive({0.0, 0.0}, Within20m) == 0);
    CHECK(route.Count() == 2);
}

TEST_CASE("Waypoints at the front that the player stands at all drop at once", "[Route]")
{
    Route route;
    (void)route.Add(AtNode(IronNode, 0.0, 0.0));
    (void)route.Add(Spot(500.0, 0.0));
    (void)route.Add(Spot(9000.0, 0.0));
    CHECK(route.Arrive({200.0, 0.0}, Within20m) == 2);
    REQUIRE(route.Count() == 1);
    CHECK(route.Next()->At == WorldPoint{9000.0, 0.0});
}

TEST_CASE("Reaching the last waypoint ends the route", "[Route]")
{
    Route route;
    (void)route.Add(Spot(0.0, 0.0));
    CHECK(route.Arrive({0.0, 0.0}, Within20m) == 1);
    CHECK(route.IsEmpty());
    CHECK(route.Next() == nullptr);
    CHECK(route.Arrive({0.0, 0.0}, Within20m) == 0);
}

TEST_CASE("A node and a spot each have their own reach", "[Route]")
{
    const ArrivalReach reach{10000.0, 2000.0};
    CHECK(reach.Of(AtNode(IronNode, 0.0, 0.0)) == 10000.0);
    CHECK(reach.Of(Spot(0.0, 0.0)) == 2000.0);

    Route route;
    (void)route.Add(AtNode(IronNode, 0.0, 0.0));
    (void)route.Add(Spot(30000.0, 0.0));
    CHECK(route.Arrive({9000.0, 0.0}, reach) == 1);
    CHECK(route.Arrive({27000.0, 0.0}, reach) == 0);
    CHECK(route.Arrive({28500.0, 0.0}, reach) == 1);
    CHECK(route.IsEmpty());
}

TEST_CASE("A waypoint is removed by its place in the route", "[Route]")
{
    Route route;
    (void)route.Add(Spot(0.0, 0.0));
    (void)route.Add(Spot(100.0, 0.0));
    (void)route.Add(Spot(200.0, 0.0));
    CHECK(route.RemoveAt(1));
    CHECK_FALSE(route.RemoveAt(2));
    REQUIRE(route.Count() == 2);
    CHECK(route.Waypoints()[1].At == WorldPoint{200.0, 0.0});
    route.Clear();
    CHECK(route.IsEmpty());
}

TEST_CASE("The waypoint nearest a point, within a distance, is the one picked", "[Route]")
{
    Route route;
    (void)route.Add(Spot(0.0, 0.0));
    (void)route.Add(Spot(1000.0, 0.0));
    CHECK(route.WaypointNear({900.0, 0.0}, 500.0) == std::optional<std::size_t>{1});
    CHECK(route.WaypointNear({400.0, 0.0}, 500.0) == std::optional<std::size_t>{0});
    CHECK_FALSE(route.WaypointNear({500.0, 3000.0}, 500.0).has_value());
}

TEST_CASE("A route runs from the player to the first waypoint, then on through each in turn", "[Route]")
{
    Route route;
    CHECK(route.LengthFrom({0.0, 0.0}) == 0.0);
    (void)route.Add(Spot(300.0, 400.0));
    (void)route.Add(Spot(300.0, 1400.0));
    CHECK(route.LengthFrom({0.0, 0.0}) == Approx(1500.0));
}

TEST_CASE("A route made from saved waypoints keeps their order, a node once, and at most 20", "[Route]")
{
    std::vector<Waypoint> saved{AtNode(IronNode, 0.0, 0.0), Spot(100.0, 0.0), AtNode(IronNode, 0.0, 0.0)};
    for (int i = 0; i < 30; ++i)
    {
        saved.push_back(Spot(static_cast<double>(i), 0.0));
    }
    const Route route = Route::Through(saved);
    REQUIRE(route.Count() == Route::MostWaypoints);
    CHECK(route.Waypoints()[0].Node == IronNode);
    CHECK(route.Waypoints()[1].At == WorldPoint{100.0, 0.0});
    CHECK_FALSE(route.Waypoints()[2].IsNode());
}

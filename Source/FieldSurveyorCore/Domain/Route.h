#pragma once

#include "Domain/CoreApi.h"
#include "Domain/Ids.h"
#include "Domain/WorldPoint.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace FieldSurveyor::Domain
{
    // A place on a Survey Tablet's route: a node, or any spot on the map.
    struct Waypoint
    {
        WorldPoint At;
        // The node it leads to; empty for a spot.
        NodeId Node;

        bool IsNode() const { return !Node.IsEmpty(); }

        friend bool operator==(const Waypoint&, const Waypoint&) = default;
    };

    enum class [[nodiscard]] AddWaypointResult
    {
        Added,
        // The node is on the route already.
        AlreadyOnRoute,
        // The route holds Route::MostWaypoints already.
        Full,
    };

    // How near across the ground the holder must come to reach a waypoint, by its kind: the
    // tablet's screen draws a node's waypoint round its marker, larger than a spot's.
    struct ArrivalReach
    {
        double NodeCm = 0.0;
        double SpotCm = 0.0;

        double Of(const Waypoint& waypoint) const { return waypoint.IsNode() ? NodeCm : SpotCm; }
    };

    // A Survey Tablet's route: waypoints followed in the order they were set. Reaching the first,
    // within its reach, drops it, and the route leads on to the next. A node is on a route at most
    // once; a spot may come again.
    class FS_CORE_API Route
    {
    public:
        static constexpr std::size_t MostWaypoints = 20;

        // A route through the waypoints, in their order: a node named again is left out, and so is
        // every waypoint past MostWaypoints.
        static Route Through(const std::vector<Waypoint>& waypoints);

        AddWaypointResult Add(const Waypoint& waypoint);
        // False when the route has no waypoint at the index.
        bool RemoveAt(std::size_t index);
        void Clear() { Stops.clear(); }

        // Drops the waypoints at the front of the route that the player stands within reach of,
        // and returns how many.
        int Arrive(WorldPoint player, ArrivalReach reach);

        // The waypoint nearest the point, within the distance.
        std::optional<std::size_t> WaypointNear(WorldPoint at, double withinCm) const;
        // How far the route runs from the point: to the first waypoint, then on through the rest.
        double LengthFrom(WorldPoint from) const;

        const std::vector<Waypoint>& Waypoints() const { return Stops; }
        // The waypoint the route leads to now; null at the route's end.
        const Waypoint* Next() const { return Stops.empty() ? nullptr : &Stops.front(); }
        bool IsEmpty() const { return Stops.empty(); }
        std::size_t Count() const { return Stops.size(); }

        friend bool operator==(const Route&, const Route&) = default;

    private:
        std::vector<Waypoint> Stops;
    };
}

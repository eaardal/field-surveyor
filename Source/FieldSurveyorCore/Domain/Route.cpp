#include "Domain/Route.h"

#include "Domain/Bearing.h"

#include <algorithm>

namespace FieldSurveyor::Domain
{
    Route Route::Through(const std::vector<Waypoint>& waypoints)
    {
        Route route;
        for (const Waypoint& waypoint : waypoints)
        {
            (void)route.Add(waypoint);
        }
        return route;
    }

    AddWaypointResult Route::Add(const Waypoint& waypoint)
    {
        if (waypoint.IsNode()
            && std::any_of(Stops.begin(), Stops.end(), [&](const Waypoint& stop) { return stop.Node == waypoint.Node; }))
        {
            return AddWaypointResult::AlreadyOnRoute;
        }
        if (Stops.size() >= MostWaypoints)
        {
            return AddWaypointResult::Full;
        }
        Stops.push_back(waypoint);
        return AddWaypointResult::Added;
    }

    bool Route::RemoveAt(std::size_t index)
    {
        if (index >= Stops.size())
        {
            return false;
        }
        Stops.erase(Stops.begin() + static_cast<std::ptrdiff_t>(index));
        return true;
    }

    int Route::Arrive(WorldPoint player, ArrivalReach reach)
    {
        int dropped = 0;
        while (!Stops.empty() && DistanceCm(player, Stops.front().At) <= reach.Of(Stops.front()))
        {
            Stops.erase(Stops.begin());
            ++dropped;
        }
        return dropped;
    }

    std::optional<std::size_t> Route::WaypointNear(WorldPoint at, double withinCm) const
    {
        std::optional<std::size_t> nearest;
        double nearestCm = withinCm;
        for (std::size_t index = 0; index < Stops.size(); ++index)
        {
            const double distance = DistanceCm(at, Stops[index].At);
            if (distance <= nearestCm)
            {
                nearestCm = distance;
                nearest = index;
            }
        }
        return nearest;
    }

    double Route::LengthFrom(WorldPoint from) const
    {
        double length = 0.0;
        WorldPoint previous = from;
        for (const Waypoint& stop : Stops)
        {
            length += DistanceCm(previous, stop.At);
            previous = stop.At;
        }
        return length;
    }
}

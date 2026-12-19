#pragma once

#include "Domain/Node.h"
#include "Domain/WorldPoint.h"

namespace FieldSurveyor::Domain
{
    // How near a player comes to a node to have seen it, across the map (centimetres).
    inline constexpr double SightRangeCm = 5000.0;

    // Whether a player at the point sees the node: within range of it, or of one of a Resource
    // Well's satellites. Never a find: those show only through their research.
    constexpr bool IsInSight(const Node& node, WorldPoint player)
    {
        if (IsFind(node.Kind))
        {
            return false;
        }
        auto inRange = [player](WorldPoint at)
        {
            const double dx = at.X - player.X;
            const double dy = at.Y - player.Y;
            return dx * dx + dy * dy <= SightRangeCm * SightRangeCm;
        };
        if (inRange(node.Location))
        {
            return true;
        }
        for (const WellSatellite& satellite : node.Satellites)
        {
            if (inRange(satellite.Location))
            {
                return true;
            }
        }
        return false;
    }
}

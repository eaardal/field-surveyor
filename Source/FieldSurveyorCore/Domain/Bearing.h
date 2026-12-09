#pragma once

#include "Domain/WorldPoint.h"

#include <cmath>
#include <numbers>
#include <string_view>

namespace FieldSurveyor::Domain
{
    // How far apart two points on the map are, in centimetres, across the ground.
    inline double DistanceCm(WorldPoint from, WorldPoint to)
    {
        return std::hypot(to.X - from.X, to.Y - from.Y);
    }

    // The angle turned into 0 to 360 degrees.
    inline double WrapDegrees(double degrees)
    {
        const double wrapped = std::fmod(degrees, 360.0);
        return wrapped < 0.0 ? wrapped + 360.0 : wrapped;
    }

    // The compass bearing from one point to another: degrees clockwise from north, which is up
    // the map (-Y). A point's bearing from itself is 0.
    inline double BearingDegrees(WorldPoint from, WorldPoint to)
    {
        const double east = to.X - from.X;
        const double south = to.Y - from.Y;
        if (east == 0.0 && south == 0.0)
        {
            return 0.0;
        }
        return WrapDegrees(std::atan2(east, -south) * 180.0 / std::numbers::pi);
    }

    // The bearing a player faces at the game's yaw, which is 0 along +X (east) and 90 along +Y
    // (south).
    inline double BearingOfYaw(double yawDegrees)
    {
        return WrapDegrees(yawDegrees + 90.0);
    }

    // The nearest of the eight compass points to the bearing: N, NE, E, SE, S, SW, W or NW.
    inline std::string_view CompassPoint(double bearingDegrees)
    {
        static constexpr std::string_view Points[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        const auto index = static_cast<int>(std::floor(WrapDegrees(bearingDegrees + 22.5) / 45.0)) % 8;
        return Points[index];
    }
}

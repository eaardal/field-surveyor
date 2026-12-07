#pragma once

namespace FieldSurveyor::Domain
{
    // A point on the world map, in world units (centimetres). X grows to the right of the map
    // and Y down it, so north is -Y. Reading the world maps the game's axes onto these.
    struct WorldPoint
    {
        double X = 0.0;
        double Y = 0.0;

        friend bool operator==(const WorldPoint&, const WorldPoint&) = default;
    };

    // A rectangle on the world map, from its top-left corner (Min) to its bottom-right (Max).
    struct WorldBounds
    {
        WorldPoint Min;
        WorldPoint Max;

        friend bool operator==(const WorldBounds&, const WorldBounds&) = default;
    };
}

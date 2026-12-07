#pragma once

#include "Domain/CoreApi.h"
#include "Domain/Tile.h"
#include "Domain/WorldPoint.h"

#include <optional>

namespace FieldSurveyor::Domain
{
    // The 6x6 grid over the world map's bounds.
    class FS_CORE_API SurveyGrid
    {
    public:
        // Empty unless the bounds have some width and height.
        static std::optional<SurveyGrid> Over(const WorldBounds& bounds);

        const WorldBounds& Bounds() const { return MapBounds; }

        // The tile that holds the point. A point on an edge between two tiles belongs to the one
        // right of it or below it; on the map's far edges, to the last tiles. Empty off the map.
        std::optional<Tile> TileAt(WorldPoint point) const;

        WorldBounds BoundsOf(Tile tile) const;

    private:
        explicit SurveyGrid(const WorldBounds& bounds) : MapBounds(bounds) {}

        WorldBounds MapBounds;
    };
}

#include "Domain/SurveyGrid.h"

#include <algorithm>
#include <cmath>

namespace FieldSurveyor::Domain
{
    namespace
    {
        // The column or row that holds a coordinate within [min, max]. Multiplying before dividing
        // keeps coordinates on inner edges exact, so they land in the next tile.
        int CellOf(double coordinate, double min, double max)
        {
            const double cell = std::floor((coordinate - min) * GridSize / (max - min));
            return std::clamp(static_cast<int>(cell), 0, GridSize - 1);
        }

        double EdgeOf(int cell, double min, double max)
        {
            return min + (max - min) * cell / GridSize;
        }
    }

    std::optional<SurveyGrid> SurveyGrid::Over(const WorldBounds& bounds)
    {
        // Written so that NaN bounds fail too.
        if (!(bounds.Max.X > bounds.Min.X && bounds.Max.Y > bounds.Min.Y))
        {
            return std::nullopt;
        }
        return SurveyGrid{bounds};
    }

    std::optional<Tile> SurveyGrid::TileAt(WorldPoint point) const
    {
        const WorldPoint& min = MapBounds.Min;
        const WorldPoint& max = MapBounds.Max;
        if (!(point.X >= min.X && point.X <= max.X && point.Y >= min.Y && point.Y <= max.Y))
        {
            return std::nullopt;
        }
        return Tile::At(CellOf(point.X, min.X, max.X), CellOf(point.Y, min.Y, max.Y));
    }

    WorldBounds SurveyGrid::BoundsOf(Tile tile) const
    {
        const WorldPoint& min = MapBounds.Min;
        const WorldPoint& max = MapBounds.Max;
        return WorldBounds{
            .Min = {EdgeOf(tile.Column(), min.X, max.X), EdgeOf(tile.Row(), min.Y, max.Y)},
            .Max = {EdgeOf(tile.Column() + 1, min.X, max.X), EdgeOf(tile.Row() + 1, min.Y, max.Y)},
        };
    }
}

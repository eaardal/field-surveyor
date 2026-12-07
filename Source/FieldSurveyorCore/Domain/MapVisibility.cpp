#include "Domain/MapVisibility.h"

#include <algorithm>

namespace FieldSurveyor::Domain
{
    MarkerVisibility VisibilityOf(const Node& node, const SurveyGrid& grid, const ChartedTiles& charted,
        const ResourceSet& scannable, std::span<const Sweep> sweeps, double nowSeconds)
    {
        const std::optional<Tile> tile = grid.TileAt(node.Location);
        if (tile && charted.IsCharted(*tile) && scannable.contains(node.Resource))
        {
            return MarkerVisibility{.Charted = true, .Brightness = 1.0};
        }

        double brightness = 0.0;
        for (const Sweep& sweep : sweeps)
        {
            if (sweep.Covers(node.Resource))
            {
                brightness = std::max(brightness, sweep.BlipBrightness(node.Location, nowSeconds));
            }
        }
        return MarkerVisibility{.Charted = false, .Brightness = brightness};
    }
}

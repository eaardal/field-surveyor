#include "Domain/MapVisibility.h"

#include <algorithm>

namespace FieldSurveyor::Domain
{
    MarkerVisibility VisibilityOf(const Node& node, const SurveyGrid& grid, const ChartedTiles& charted,
        const ResourceSet& scannable, std::span<const Sweep> sweeps, double nowSeconds)
    {
        // A find is nothing to the map before its research, looted or seen.
        if (IsFind(node.Kind) && !scannable.contains(node.Resource))
        {
            return MarkerVisibility{};
        }
        if (node.Claimed)
        {
            return IsPickup(node.Kind) ? MarkerVisibility{}
                                       : MarkerVisibility{.Reason = MarkerReason::Claimed, .Brightness = 1.0};
        }
        const std::optional<Tile> tile = grid.TileAt(node.Location);
        if (tile && charted.IsCharted(*tile) && scannable.contains(node.Resource))
        {
            return MarkerVisibility{.Reason = MarkerReason::Charted, .Brightness = 1.0};
        }
        if (node.Seen)
        {
            return MarkerVisibility{.Reason = MarkerReason::Seen, .Brightness = 1.0};
        }

        double brightness = 0.0;
        for (const Sweep& sweep : sweeps)
        {
            if (sweep.Covers(node.Resource))
            {
                brightness = std::max(brightness, sweep.BlipBrightness(node.Location, nowSeconds));
            }
        }
        return MarkerVisibility{.Reason = brightness > 0.0 ? MarkerReason::Blip : MarkerReason::Hidden,
            .Brightness = brightness};
    }
}

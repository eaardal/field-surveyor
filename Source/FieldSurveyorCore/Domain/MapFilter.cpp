#include "Domain/MapFilter.h"

#include <algorithm>

namespace FieldSurveyor::Domain
{
    std::map<ResourceId, PurityCounts> CountShown(std::span<const Node> nodes,
        std::span<const MarkerVisibility> visibility, const MapFilter& filter, const PinBoard& pins)
    {
        std::map<ResourceId, PurityCounts> counts;
        const std::size_t count = std::min(nodes.size(), visibility.size());
        for (std::size_t i = 0; i < count; ++i)
        {
            const Node& node = nodes[i];
            if (visibility[i].IsVisible() && filter.ShowsState(node, pins.TargetOf(node.Id).has_value()))
            {
                counts[node.Resource].Add(node.Purity);
            }
        }
        return counts;
    }
}

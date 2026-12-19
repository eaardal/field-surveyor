#include "Domain/Scannable.h"

namespace FieldSurveyor::Domain
{
    ResourceSet ScannableResources(const ResourceSet& scannerList, std::span<const Node> nodes, bool canTapWells,
        bool canTapGeysers, const ResearchDone& research)
    {
        ResourceSet scannable = scannerList;
        for (const Node& node : nodes)
        {
            const std::optional<Research> needs = ResearchFor(node.Kind);
            if ((node.Kind == NodeKind::ResourceWell && canTapWells) || (node.Kind == NodeKind::Geyser && canTapGeysers)
                || (needs && research.Has(*needs)))
            {
                scannable.insert(node.Resource);
            }
        }
        return scannable;
    }
}

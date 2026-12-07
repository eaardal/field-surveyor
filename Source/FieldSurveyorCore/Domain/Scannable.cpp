#include "Domain/Scannable.h"

namespace FieldSurveyor::Domain
{
    ResourceSet ScannableResources(const ResourceSet& scannerList, std::span<const Node> nodes, bool canTapWells,
        bool canTapGeysers)
    {
        ResourceSet scannable = scannerList;
        for (const Node& node : nodes)
        {
            if ((node.Kind == NodeKind::ResourceWell && canTapWells) || (node.Kind == NodeKind::Geyser && canTapGeysers))
            {
                scannable.insert(node.Resource);
            }
        }
        return scannable;
    }
}

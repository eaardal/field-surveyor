#pragma once

#include "Domain/StringId.h"

#include <set>

namespace FieldSurveyor::Domain
{
    struct NodeIdTag;
    struct ResourceIdTag;
    struct FlowsheetIdTag;
    struct SourceNodeIdTag;

    // A node's actor path name, which stays the same for nodes placed in the map.
    using NodeId = StringId<NodeIdTag>;
    // A resource item's class path, e.g. "/Script/FactoryGame.Desc_OreIron_C".
    using ResourceId = StringId<ResourceIdTag>;
    // A Field Architect Flowsheet's id.
    using FlowsheetId = StringId<FlowsheetIdTag>;
    // A Source node's id within its Flowsheet.
    using SourceNodeId = StringId<SourceNodeIdTag>;

    // Resources chosen for a sweep, or all those the player can scan for.
    using ResourceSet = std::set<ResourceId>;
}

#pragma once

#include "Domain/Ids.h"
#include "Domain/Purity.h"
#include "Domain/WorldPoint.h"

#include <vector>

namespace FieldSurveyor::Domain
{
    enum class NodeKind
    {
        // An ore or crude oil node, for a miner or an oil extractor.
        ResourceNode,
        // A Resource Well: the spot for its pressurizer, plus its satellite nodes.
        ResourceWell,
        // A geyser, for a geothermal generator.
        Geyser,
    };

    // One of a Resource Well's satellite nodes, for a Resource Well Extractor.
    struct WellSatellite
    {
        NodeId Id;
        Domain::Purity Purity = Domain::Purity::Normal;
        WorldPoint Location;
        // An extractor stands on it.
        bool Claimed = false;
    };

    // What the Survey Map marks: a resource node, a Resource Well or a geyser.
    struct Node
    {
        NodeId Id;
        ResourceId Resource;
        NodeKind Kind = NodeKind::ResourceNode;
        // For a Resource Well, its satellites carry the purities that matter.
        Domain::Purity Purity = Domain::Purity::Normal;
        // For a Resource Well, the pressurizer's spot.
        WorldPoint Location;
        // An extractor stands on it (for a Resource Well, a pressurizer).
        bool Claimed = false;
        // A player has come near it (Domain::IsInSight), or the game showed it on its own map.
        bool Seen = false;
        std::vector<WellSatellite> Satellites;
    };
}

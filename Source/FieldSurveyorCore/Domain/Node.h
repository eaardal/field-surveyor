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
        // The finds, which the station sweeps for once their research is done (Domain::ResearchFor).
        // A Blue, Yellow or Purple Power Slug, by its resource.
        PowerSlug,
        Somersloop,
        MercerSphere,
        // A crash site's drop pod, which holds a Hard Drive.
        CrashSite,
    };

    // Not a node for a building, but something lying in the world to pick up or loot.
    constexpr bool IsFind(NodeKind kind)
    {
        return kind == NodeKind::PowerSlug || kind == NodeKind::Somersloop || kind == NodeKind::MercerSphere
            || kind == NodeKind::CrashSite;
    }

    // A find that is gone once picked up; a crash site stays, looted.
    constexpr bool IsPickup(NodeKind kind)
    {
        return IsFind(kind) && kind != NodeKind::CrashSite;
    }

    // One of a Resource Well's satellite nodes, for a Resource Well Extractor.
    struct WellSatellite
    {
        NodeId Id;
        Domain::Purity Purity = Domain::Purity::Normal;
        WorldPoint Location;
        // An extractor stands on it.
        bool Claimed = false;
    };

    // What the Survey Map marks: a resource node, a Resource Well, a geyser, or a find.
    struct Node
    {
        NodeId Id;
        ResourceId Resource;
        NodeKind Kind = NodeKind::ResourceNode;
        // For a Resource Well, its satellites carry the purities that matter. A find has none, and
        // keeps Normal.
        Domain::Purity Purity = Domain::Purity::Normal;
        // For a Resource Well, the pressurizer's spot.
        WorldPoint Location;
        // An extractor stands on it (for a Resource Well, a pressurizer). A pickup has been picked
        // up; a crash site, looted.
        bool Claimed = false;
        // A player has come near it (Domain::IsInSight), or the game showed it on its own map. Never
        // a find.
        bool Seen = false;
        std::vector<WellSatellite> Satellites;
    };
}

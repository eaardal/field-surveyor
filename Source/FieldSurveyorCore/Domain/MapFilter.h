#pragma once

#include "Domain/CoreApi.h"
#include "Domain/Ids.h"
#include "Domain/MapVisibility.h"
#include "Domain/Node.h"
#include "Domain/PinBoard.h"
#include "Domain/Purity.h"

#include <map>
#include <span>

namespace FieldSurveyor::Domain
{
    // The Survey Map's filters: resource and purity toggles, plus claimed, unclaimed and pinned.
    struct MapFilter
    {
        // Resources toggled off.
        ResourceSet Hidden;
        bool ShowClaimed = true;
        bool ShowUnclaimed = true;
        // Only nodes that hold a pin.
        bool PinnedOnly = false;
        bool ShowImpure = true;
        bool ShowNormal = true;
        bool ShowPure = true;

        bool ShowsPurity(Purity purity) const
        {
            switch (purity)
            {
            case Purity::Impure: return ShowImpure;
            case Purity::Normal: return ShowNormal;
            case Purity::Pure: return ShowPure;
            }
            return true;
        }

        void ShowPurity(Purity purity, bool show)
        {
            switch (purity)
            {
            case Purity::Impure: ShowImpure = show; break;
            case Purity::Normal: ShowNormal = show; break;
            case Purity::Pure: ShowPure = show; break;
            }
        }

        // Whether the claimed and pinned filters let the node through, whatever its resource.
        bool ShowsState(const Node& node, bool pinned) const
        {
            if (PinnedOnly && !pinned)
            {
                return false;
            }
            return node.Claimed ? ShowClaimed : ShowUnclaimed;
        }

        // A Resource Well goes by its own purity, as the counts do. A find has no purity: the purity
        // toggles leave it alone.
        bool Shows(const Node& node, bool pinned) const
        {
            return !Hidden.contains(node.Resource) && (IsFind(node.Kind) || ShowsPurity(node.Purity))
                && ShowsState(node, pinned);
        }
    };

    struct PurityCounts
    {
        int Impure = 0;
        int Normal = 0;
        int Pure = 0;

        void Add(Purity purity)
        {
            switch (purity)
            {
            case Purity::Impure: ++Impure; break;
            case Purity::Normal: ++Normal; break;
            case Purity::Pure: ++Pure; break;
            }
        }

        int Total() const { return Impure + Normal + Pure; }

        bool operator==(const PurityCounts&) const = default;
    };

    // The list beside the map: the nodes it shows (charted, or lit by a sweep), counted by
    // resource and purity (a find, with no purity, as Normal). The claimed and pinned filters
    // apply, the resource and purity toggles do not, so a resource or purity toggled off still says
    // how many of it the map would show. `visibility` matches `nodes` one for one; nodes past its
    // end are not counted.
    FS_CORE_API std::map<ResourceId, PurityCounts> CountShown(std::span<const Node> nodes,
        std::span<const MarkerVisibility> visibility, const MapFilter& filter, const PinBoard& pins);
}

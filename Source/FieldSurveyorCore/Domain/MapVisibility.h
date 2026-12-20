#pragma once

#include "Domain/ChartedTiles.h"
#include "Domain/CoreApi.h"
#include "Domain/Ids.h"
#include "Domain/Node.h"
#include "Domain/SurveyGrid.h"
#include "Domain/Sweep.h"

#include <span>

namespace FieldSurveyor::Domain
{
    // Why a node shows on the Survey Map, the first that applies in this order.
    enum class MarkerReason
    {
        Hidden,
        // An extractor stands on it: for good.
        Claimed,
        // Its tile is charted, and its resource is one the player can scan for: for good.
        Charted,
        // A player has seen it: for good.
        Seen,
        // A sweep for its resource lit it: for a while.
        Blip,
    };

    // How a node shows on the Survey Map.
    struct MarkerVisibility
    {
        MarkerReason Reason = MarkerReason::Hidden;
        // 1 for a node shown for good or a lit blip, falling to 0 as a blip fades.
        double Brightness = 0.0;

        bool IsVisible() const { return Brightness > 0.0; }
    };

    // A find someone has picked up is gone. A claimed node (a looted crash site too), and one a player
    // has seen, show wherever they are. A charted tile shows every
    // node of every resource the player can scan for, so nodes of a resource researched later
    // appear by themselves. Anywhere else, a node shows only as a blip of a sweep for its
    // resource; of overlapping sweeps, the brightest blip counts. Finds show the same way, once their
    // research makes them scannable; before that not at all, looted crash sites included.
    FS_CORE_API MarkerVisibility VisibilityOf(const Node& node, const SurveyGrid& grid, const ChartedTiles& charted,
        const ResourceSet& scannable, std::span<const Sweep> sweeps, double nowSeconds);
}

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
    // How a node shows on the Survey Map.
    struct MarkerVisibility
    {
        // Shown because its tile is charted: for good, at full brightness.
        bool Charted = false;
        // 1 for a charted node or a lit blip, falling to 0 as a blip fades.
        double Brightness = 0.0;

        bool IsVisible() const { return Brightness > 0.0; }
    };

    // A charted tile shows every node of every resource the player can scan for, so nodes of a
    // resource researched later appear by themselves. Anywhere else, a node shows only as a blip
    // of a sweep for its resource; of overlapping sweeps, the brightest blip counts.
    FS_CORE_API MarkerVisibility VisibilityOf(const Node& node, const SurveyGrid& grid, const ChartedTiles& charted,
        const ResourceSet& scannable, std::span<const Sweep> sweeps, double nowSeconds);
}

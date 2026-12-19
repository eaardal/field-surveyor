#pragma once

#include "Domain/CoreApi.h"
#include "Domain/Ids.h"
#include "Domain/Node.h"
#include "Domain/Research.h"

#include <span>

namespace FieldSurveyor::Domain
{
    // What the player can sweep for, and what charted tiles show: the game's Resource Scanner
    // list (which its MAM research extends), plus the resources of Resource Wells once the player
    // can build a Resource Well Pressurizer, and geysers once they can build a Geothermal
    // Generator. The scanner's list has no water or nitrogen, so wells would otherwise never show.
    // And the resources of the finds whose research is done (Domain::ResearchFor).
    FS_CORE_API ResourceSet ScannableResources(const ResourceSet& scannerList, std::span<const Node> nodes,
        bool canTapWells, bool canTapGeysers, const ResearchDone& research);
}

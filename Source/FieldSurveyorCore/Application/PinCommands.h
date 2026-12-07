#pragma once

#include "Domain/CoreApi.h"
#include "Domain/FlowsheetDescription.h"
#include "Domain/Node.h"
#include "Domain/PinBoard.h"

namespace FieldSurveyor::Application
{
    enum class [[nodiscard]] PinToSourceResult
    {
        Pinned,
        // The node was pinned elsewhere: its pin moved here.
        Moved,
        Unchanged,
        // The node is not of the Source node's resource.
        WrongResource,
        // The Flowsheet has no such Source node.
        NoSuchSource,
    };

    // Pins the node to one of the Flowsheet's Source nodes. A node holds at most one pin, so
    // pinning it again moves the pin. The Flowsheet itself is never changed.
    FS_CORE_API PinToSourceResult PinToSource(Domain::PinBoard& pins, const Domain::Node& node,
        const Domain::FlowsheetDescription& flowsheet, const Domain::SourceNodeId& source);

    // Squares the pins with what Field Architect said of the Flowsheet: Missing drops all its
    // pins; Described drops those of Source nodes it no longer has; Unavailable (or no
    // description) changes nothing, so pins wait while Field Architect is away. True when pins
    // were dropped.
    FS_CORE_API bool ReconcilePins(Domain::PinBoard& pins, const Domain::FlowsheetId& flowsheet,
        Domain::DescribeStatus status, const Domain::FlowsheetDescription* description);
}

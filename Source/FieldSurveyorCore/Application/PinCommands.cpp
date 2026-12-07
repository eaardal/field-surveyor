#include "Application/PinCommands.h"

#include <set>

namespace FieldSurveyor::Application
{
    using namespace Domain;

    PinToSourceResult PinToSource(PinBoard& pins, const Node& node, const FlowsheetDescription& flowsheet,
        const SourceNodeId& source)
    {
        const SourceNode* target = flowsheet.FindSource(source);
        if (!target)
        {
            return PinToSourceResult::NoSuchSource;
        }
        if (target->Resource != node.Resource)
        {
            return PinToSourceResult::WrongResource;
        }
        switch (pins.PinNode(node.Id, PinTarget{flowsheet.Id, source}))
        {
        case PinResult::Pinned: return PinToSourceResult::Pinned;
        case PinResult::Moved: return PinToSourceResult::Moved;
        case PinResult::Unchanged: return PinToSourceResult::Unchanged;
        case PinResult::MissingId: return PinToSourceResult::NoSuchSource;
        }
        return PinToSourceResult::Unchanged;
    }

    bool ReconcilePins(PinBoard& pins, const FlowsheetId& flowsheet, DescribeStatus status,
        const FlowsheetDescription* description)
    {
        switch (status)
        {
        case DescribeStatus::Missing:
            return pins.DropFlowsheet(flowsheet) > 0;
        case DescribeStatus::Described:
        {
            if (!description)
            {
                return false;
            }
            std::set<SourceNodeId> existing;
            for (const SourceNode& source : description->Sources)
            {
                existing.insert(source.Id);
            }
            return pins.KeepSourceNodes(flowsheet, existing) > 0;
        }
        case DescribeStatus::Unavailable:
            return false;
        }
        return false;
    }
}

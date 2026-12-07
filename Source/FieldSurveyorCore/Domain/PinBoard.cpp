#include "Domain/PinBoard.h"

#include <iterator>

namespace FieldSurveyor::Domain
{
    PinBoard PinBoard::FromPins(const std::vector<Pin>& pins)
    {
        PinBoard board;
        for (const Pin& pin : pins)
        {
            (void)board.PinNode(pin.Node, pin.Target);
        }
        board.Changes = 0;
        return board;
    }

    PinResult PinBoard::PinNode(const NodeId& node, const PinTarget& target)
    {
        if (node.IsEmpty() || !target.IsComplete())
        {
            return PinResult::MissingId;
        }
        const auto [it, inserted] = Targets.try_emplace(node, target);
        if (!inserted)
        {
            if (it->second == target)
            {
                return PinResult::Unchanged;
            }
            it->second = target;
        }
        ++Changes;
        return inserted ? PinResult::Pinned : PinResult::Moved;
    }

    bool PinBoard::Unpin(const NodeId& node)
    {
        if (Targets.erase(node) == 0)
        {
            return false;
        }
        ++Changes;
        return true;
    }

    std::optional<PinTarget> PinBoard::TargetOf(const NodeId& node) const
    {
        const auto it = Targets.find(node);
        if (it == Targets.end())
        {
            return std::nullopt;
        }
        return it->second;
    }

    std::vector<NodeId> PinBoard::NodesPinnedTo(const PinTarget& target) const
    {
        std::vector<NodeId> nodes;
        for (const auto& [node, pinnedTo] : Targets)
        {
            if (pinnedTo == target)
            {
                nodes.push_back(node);
            }
        }
        return nodes;
    }

    std::map<SourceNodeId, std::vector<NodeId>> PinBoard::PinsFor(const FlowsheetId& flowsheet) const
    {
        std::map<SourceNodeId, std::vector<NodeId>> pins;
        for (const auto& [node, target] : Targets)
        {
            if (target.Flowsheet == flowsheet)
            {
                pins[target.Source].push_back(node);
            }
        }
        return pins;
    }

    int PinBoard::DropFlowsheet(const FlowsheetId& flowsheet)
    {
        const auto dropped = std::erase_if(Targets, [&](const auto& entry) { return entry.second.Flowsheet == flowsheet; });
        if (dropped > 0)
        {
            ++Changes;
        }
        return static_cast<int>(dropped);
    }

    int PinBoard::KeepSourceNodes(const FlowsheetId& flowsheet, const std::set<SourceNodeId>& existing)
    {
        const auto dropped = std::erase_if(Targets, [&](const auto& entry)
        {
            return entry.second.Flowsheet == flowsheet && !existing.contains(entry.second.Source);
        });
        if (dropped > 0)
        {
            ++Changes;
        }
        return static_cast<int>(dropped);
    }

    std::vector<Pin> PinBoard::All() const
    {
        std::vector<Pin> pins;
        pins.reserve(Targets.size());
        for (const auto& [node, target] : Targets)
        {
            pins.push_back(Pin{node, target});
        }
        return pins;
    }
}

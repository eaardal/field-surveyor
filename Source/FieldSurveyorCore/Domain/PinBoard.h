#pragma once

#include "Domain/CoreApi.h"
#include "Domain/Ids.h"

#include <compare>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace FieldSurveyor::Domain
{
    // A Source node in a Field Architect Flowsheet.
    struct PinTarget
    {
        FlowsheetId Flowsheet;
        SourceNodeId Source;

        bool IsComplete() const { return !Flowsheet.IsEmpty() && !Source.IsEmpty(); }

        friend bool operator==(const PinTarget&, const PinTarget&) = default;
        friend std::strong_ordering operator<=>(const PinTarget&, const PinTarget&) = default;
    };

    // A link from one node to a Source node.
    struct Pin
    {
        NodeId Node;
        PinTarget Target;

        friend bool operator==(const Pin&, const Pin&) = default;
    };

    enum class [[nodiscard]] PinResult
    {
        Pinned,
        // The node was pinned to another Source node; its pin moved.
        Moved,
        // The node was pinned to that Source node already.
        Unchanged,
        // The node, Flowsheet or Source node id is empty.
        MissingId,
    };

    // The save's pins. A node holds at most one pin; a Source node takes any number. Pins never
    // change the Flowsheets: Field Architect only reads them. The revision changes with every
    // change, so Field Architect can tell when to read them again.
    class FS_CORE_API PinBoard
    {
    public:
        // A board holding the pins, starting at revision 0. When pins name a node twice, the
        // last one counts; pins with empty ids are skipped.
        static PinBoard FromPins(const std::vector<Pin>& pins);

        PinResult PinNode(const NodeId& node, const PinTarget& target);

        // False when the node had no pin.
        bool Unpin(const NodeId& node);

        std::optional<PinTarget> TargetOf(const NodeId& node) const;

        // In node id order.
        std::vector<NodeId> NodesPinnedTo(const PinTarget& target) const;

        // The Flowsheet's pinned nodes by Source node, in node id order. Source nodes without
        // pins are left out.
        std::map<SourceNodeId, std::vector<NodeId>> PinsFor(const FlowsheetId& flowsheet) const;

        // Drops the Flowsheet's pins, when Field Architect reports it gone. Returns how many.
        int DropFlowsheet(const FlowsheetId& flowsheet);

        // Drops the pins of the Flowsheet's Source nodes that are not in `existing`, when Field
        // Architect reports them gone. Returns how many.
        int KeepSourceNodes(const FlowsheetId& flowsheet, const std::set<SourceNodeId>& existing);

        // In node id order.
        std::vector<Pin> All() const;

        int Count() const { return static_cast<int>(Targets.size()); }

        std::uint64_t Revision() const { return Changes; }

    private:
        std::map<NodeId, PinTarget> Targets;
        std::uint64_t Changes = 0;
    };
}

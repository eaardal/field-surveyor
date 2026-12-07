#include "Domain/PinBoard.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace FieldSurveyor::Domain;

namespace
{
    const NodeId NodeA{"Persistent_Level:PersistentLevel.BP_ResourceNode1"};
    const NodeId NodeB{"Persistent_Level:PersistentLevel.BP_ResourceNode2"};
    const NodeId NodeC{"Persistent_Level:PersistentLevel.BP_ResourceNode3"};

    const FlowsheetId Plates{"5b0c1a2e-0000-4000-8000-000000000001"};
    const FlowsheetId Wire{"5b0c1a2e-0000-4000-8000-000000000002"};

    const PinTarget PlatesIron{Plates, SourceNodeId{"source-iron"}};
    const PinTarget PlatesLimestone{Plates, SourceNodeId{"source-limestone"}};
    const PinTarget WireCopper{Wire, SourceNodeId{"source-copper"}};
}

TEST_CASE("Pinning a node links it to a Source node", "[PinBoard]")
{
    PinBoard board;
    CHECK(board.PinNode(NodeA, PlatesIron) == PinResult::Pinned);
    CHECK(board.TargetOf(NodeA) == PlatesIron);
    CHECK_FALSE(board.TargetOf(NodeB).has_value());
}

TEST_CASE("A Source node takes several nodes", "[PinBoard]")
{
    PinBoard board;
    (void)board.PinNode(NodeB, PlatesIron);
    (void)board.PinNode(NodeA, PlatesIron);
    CHECK(board.NodesPinnedTo(PlatesIron) == std::vector<NodeId>{NodeA, NodeB});
    CHECK(board.NodesPinnedTo(PlatesLimestone).empty());
}

TEST_CASE("A node holds one pin: pinning it again moves the pin", "[PinBoard]")
{
    PinBoard board;
    (void)board.PinNode(NodeA, PlatesIron);
    CHECK(board.PinNode(NodeA, WireCopper) == PinResult::Moved);
    CHECK(board.TargetOf(NodeA) == WireCopper);
    CHECK(board.NodesPinnedTo(PlatesIron).empty());
    CHECK(board.Count() == 1);
}

TEST_CASE("Pinning a node to its own Source node again changes nothing", "[PinBoard]")
{
    PinBoard board;
    (void)board.PinNode(NodeA, PlatesIron);
    const auto revision = board.Revision();
    CHECK(board.PinNode(NodeA, PlatesIron) == PinResult::Unchanged);
    CHECK(board.Revision() == revision);
}

TEST_CASE("A pin needs a node, a Flowsheet and a Source node", "[PinBoard]")
{
    PinBoard board;
    CHECK(board.PinNode(NodeId{}, PlatesIron) == PinResult::MissingId);
    CHECK(board.PinNode(NodeA, PinTarget{FlowsheetId{}, SourceNodeId{"source-iron"}}) == PinResult::MissingId);
    CHECK(board.PinNode(NodeA, PinTarget{Plates, SourceNodeId{}}) == PinResult::MissingId);
    CHECK(board.Count() == 0);
    CHECK(board.Revision() == 0);
}

TEST_CASE("Unpinning removes a node's pin", "[PinBoard]")
{
    PinBoard board;
    (void)board.PinNode(NodeA, PlatesIron);
    CHECK(board.Unpin(NodeA));
    CHECK_FALSE(board.TargetOf(NodeA).has_value());
    const auto revision = board.Revision();
    CHECK_FALSE(board.Unpin(NodeA));
    CHECK(board.Revision() == revision);
}

TEST_CASE("A Flowsheet's pins come grouped by Source node", "[PinBoard]")
{
    PinBoard board;
    (void)board.PinNode(NodeA, PlatesIron);
    (void)board.PinNode(NodeB, PlatesLimestone);
    (void)board.PinNode(NodeC, PlatesIron);
    (void)board.PinNode(NodeId{"Persistent_Level:PersistentLevel.BP_ResourceNode9"}, WireCopper);

    const auto pins = board.PinsFor(Plates);
    REQUIRE(pins.size() == 2);
    CHECK(pins.at(PlatesIron.Source) == std::vector<NodeId>{NodeA, NodeC});
    CHECK(pins.at(PlatesLimestone.Source) == std::vector<NodeId>{NodeB});
    CHECK(board.PinsFor(FlowsheetId{"no-such-flowsheet"}).empty());
}

TEST_CASE("Every change bumps the revision", "[PinBoard]")
{
    PinBoard board;
    CHECK(board.Revision() == 0);
    (void)board.PinNode(NodeA, PlatesIron);
    CHECK(board.Revision() == 1);
    (void)board.PinNode(NodeA, WireCopper);
    CHECK(board.Revision() == 2);
    (void)board.Unpin(NodeA);
    CHECK(board.Revision() == 3);
}

TEST_CASE("Dropping a Flowsheet drops its pins only", "[PinBoard]")
{
    PinBoard board;
    (void)board.PinNode(NodeA, PlatesIron);
    (void)board.PinNode(NodeB, PlatesLimestone);
    (void)board.PinNode(NodeC, WireCopper);

    CHECK(board.DropFlowsheet(Plates) == 2);
    CHECK(board.Count() == 1);
    CHECK(board.TargetOf(NodeC) == WireCopper);
    const auto revision = board.Revision();
    CHECK(board.DropFlowsheet(Plates) == 0);
    CHECK(board.Revision() == revision);
}

TEST_CASE("Keeping a Flowsheet's remaining Source nodes drops the pins of the others", "[PinBoard]")
{
    PinBoard board;
    (void)board.PinNode(NodeA, PlatesIron);
    (void)board.PinNode(NodeB, PlatesLimestone);
    (void)board.PinNode(NodeC, WireCopper);

    // Field Architect reports that the Plates Flowsheet has lost its limestone Source node.
    CHECK(board.KeepSourceNodes(Plates, {PlatesIron.Source}) == 1);
    CHECK(board.TargetOf(NodeA) == PlatesIron);
    CHECK_FALSE(board.TargetOf(NodeB).has_value());
    CHECK(board.TargetOf(NodeC) == WireCopper);
}

TEST_CASE("A board rebuilt from its pins holds the same pins", "[PinBoard]")
{
    PinBoard board;
    (void)board.PinNode(NodeB, PlatesIron);
    (void)board.PinNode(NodeA, WireCopper);

    const std::vector<Pin> pins = board.All();
    CHECK(pins == std::vector<Pin>{{NodeA, WireCopper}, {NodeB, PlatesIron}});
    const PinBoard loaded = PinBoard::FromPins(pins);
    CHECK(loaded.All() == pins);
}

TEST_CASE("Rebuilding from pins keeps one pin per node, the last given, and skips incomplete ones", "[PinBoard]")
{
    const PinBoard loaded = PinBoard::FromPins({{NodeA, PlatesIron}, {NodeA, WireCopper}, {NodeB, PinTarget{}}});
    CHECK(loaded.All() == std::vector<Pin>{{NodeA, WireCopper}});
}

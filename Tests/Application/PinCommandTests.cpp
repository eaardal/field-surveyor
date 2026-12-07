#include "Application/PinCommands.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;
using FieldSurveyor::Application::PinToSource;
using FieldSurveyor::Application::PinToSourceResult;
using FieldSurveyor::Application::ReconcilePins;

namespace
{
    const ResourceId Iron{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"};
    const ResourceId Copper{"/Game/FactoryGame/Resource/RawResources/OreCopper/Desc_OreCopper.Desc_OreCopper_C"};
    const FlowsheetId Plates{"flowsheet-plates"};

    Node Ore(const char* id, const ResourceId& resource, Purity purity)
    {
        return Node{.Id = NodeId{id}, .Resource = resource, .Kind = NodeKind::ResourceNode, .Purity = purity};
    }

    FlowsheetDescription PlatesFlowsheet()
    {
        return FlowsheetDescription{
            .Id = Plates,
            .Name = "Iron plates",
            .Sources = {
                SourceNode{.Id = SourceNodeId{"iron-in"}, .Resource = Iron, .PlannedPurity = Purity::Normal, .Machines = 2.0, .Rate = 120.0},
                SourceNode{.Id = SourceNodeId{"copper-in"}, .Resource = Copper, .PlannedPurity = Purity::Pure, .Machines = 1.0, .Rate = 60.0},
            },
        };
    }
}

TEST_CASE("Pins a node to a Source node of its resource", "[Pins]")
{
    PinBoard board;
    const FlowsheetDescription flowsheet = PlatesFlowsheet();
    CHECK(PinToSource(board, Ore("n1", Iron, Purity::Pure), flowsheet, SourceNodeId{"iron-in"}) == PinToSourceResult::Pinned);
    CHECK(board.TargetOf(NodeId{"n1"}) == PinTarget{Plates, SourceNodeId{"iron-in"}});
}

TEST_CASE("A Source node takes several nodes", "[Pins]")
{
    PinBoard board;
    const FlowsheetDescription flowsheet = PlatesFlowsheet();
    CHECK(PinToSource(board, Ore("n1", Iron, Purity::Pure), flowsheet, SourceNodeId{"iron-in"}) == PinToSourceResult::Pinned);
    CHECK(PinToSource(board, Ore("n2", Iron, Purity::Normal), flowsheet, SourceNodeId{"iron-in"}) == PinToSourceResult::Pinned);
    CHECK(board.NodesPinnedTo(PinTarget{Plates, SourceNodeId{"iron-in"}}).size() == 2);
}

TEST_CASE("Pinning a node again moves its pin", "[Pins]")
{
    PinBoard board;
    FlowsheetDescription other = PlatesFlowsheet();
    other.Id = FlowsheetId{"flowsheet-other"};
    CHECK(PinToSource(board, Ore("n1", Iron, Purity::Pure), PlatesFlowsheet(), SourceNodeId{"iron-in"}) == PinToSourceResult::Pinned);
    CHECK(PinToSource(board, Ore("n1", Iron, Purity::Pure), other, SourceNodeId{"iron-in"}) == PinToSourceResult::Moved);
    CHECK(PinToSource(board, Ore("n1", Iron, Purity::Pure), other, SourceNodeId{"iron-in"}) == PinToSourceResult::Unchanged);
    CHECK(board.Count() == 1);
}

TEST_CASE("Refuses a node of another resource, or a Source node the Flowsheet lacks", "[Pins]")
{
    PinBoard board;
    const FlowsheetDescription flowsheet = PlatesFlowsheet();
    CHECK(PinToSource(board, Ore("n1", Copper, Purity::Pure), flowsheet, SourceNodeId{"iron-in"}) == PinToSourceResult::WrongResource);
    CHECK(PinToSource(board, Ore("n1", Iron, Purity::Pure), flowsheet, SourceNodeId{"gone"}) == PinToSourceResult::NoSuchSource);
    CHECK(board.Count() == 0);
}

TEST_CASE("Tells when a pinned node's purity is not the planned one", "[Pins]")
{
    const FlowsheetDescription flowsheet = PlatesFlowsheet();
    const SourceNode& iron = *flowsheet.FindSource(SourceNodeId{"iron-in"});
    CHECK(PurityDiffers(Ore("n1", Iron, Purity::Pure), iron));
    CHECK_FALSE(PurityDiffers(Ore("n2", Iron, Purity::Normal), iron));
    CHECK(flowsheet.FindSource(SourceNodeId{"gone"}) == nullptr);
}

TEST_CASE("Drops a Flowsheet's pins when Field Architect reports it gone", "[Pins]")
{
    PinBoard board;
    const FlowsheetDescription flowsheet = PlatesFlowsheet();
    (void)PinToSource(board, Ore("n1", Iron, Purity::Pure), flowsheet, SourceNodeId{"iron-in"});
    CHECK(ReconcilePins(board, Plates, DescribeStatus::Missing, nullptr));
    CHECK(board.Count() == 0);
}

TEST_CASE("Drops the pins of Source nodes the Flowsheet no longer has", "[Pins]")
{
    PinBoard board;
    FlowsheetDescription flowsheet = PlatesFlowsheet();
    (void)PinToSource(board, Ore("n1", Iron, Purity::Pure), flowsheet, SourceNodeId{"iron-in"});
    (void)PinToSource(board, Ore("n2", Copper, Purity::Pure), flowsheet, SourceNodeId{"copper-in"});
    flowsheet.Sources.pop_back();
    CHECK(ReconcilePins(board, Plates, DescribeStatus::Described, &flowsheet));
    CHECK(board.Count() == 1);
    CHECK_FALSE(ReconcilePins(board, Plates, DescribeStatus::Described, &flowsheet));
}

TEST_CASE("Keeps every pin while Field Architect cannot say", "[Pins]")
{
    // Not installed, or its Flowsheets not loaded yet: the pins stay dormant.
    PinBoard board;
    (void)PinToSource(board, Ore("n1", Iron, Purity::Pure), PlatesFlowsheet(), SourceNodeId{"iron-in"});
    CHECK_FALSE(ReconcilePins(board, Plates, DescribeStatus::Unavailable, nullptr));
    CHECK_FALSE(ReconcilePins(board, Plates, DescribeStatus::Described, nullptr));
    CHECK(board.Count() == 1);
}

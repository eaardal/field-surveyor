#include "Domain/MapFilter.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace FieldSurveyor::Domain;

namespace
{
    const ResourceId Iron{"/Script/FactoryGame.Desc_OreIron_C"};
    const ResourceId Copper{"/Script/FactoryGame.Desc_OreCopper_C"};

    Node MakeNode(const char* id, const ResourceId& resource, Purity purity, bool claimed)
    {
        return Node{.Id = NodeId{id}, .Resource = resource, .Kind = NodeKind::ResourceNode, .Purity = purity,
                    .Location = WorldPoint{}, .Claimed = claimed};
    }

    PinBoard PinnedBoard(const char* node)
    {
        PinBoard board;
        (void)board.PinNode(NodeId{node}, PinTarget{FlowsheetId{"F"}, SourceNodeId{"S"}});
        return board;
    }

    const MarkerVisibility Charted{.Reason = MarkerReason::Charted, .Brightness = 1.0};
    const MarkerVisibility Hidden{.Reason = MarkerReason::Hidden, .Brightness = 0.0};
    const MarkerVisibility Blip{.Reason = MarkerReason::Blip, .Brightness = 0.5};
}

TEST_CASE("The map shows every node until filtered", "[MapFilter]")
{
    const MapFilter filter;
    CHECK(filter.Shows(MakeNode("a", Iron, Purity::Pure, true), false));
    CHECK(filter.Shows(MakeNode("b", Iron, Purity::Pure, false), false));
}

TEST_CASE("A resource toggled off is hidden", "[MapFilter]")
{
    MapFilter filter;
    filter.Hidden = {Iron};
    CHECK_FALSE(filter.Shows(MakeNode("a", Iron, Purity::Pure, false), false));
    CHECK(filter.Shows(MakeNode("b", Copper, Purity::Pure, false), false));
}

TEST_CASE("Claimed and unclaimed nodes can each be hidden", "[MapFilter]")
{
    MapFilter filter;
    filter.ShowClaimed = false;
    CHECK_FALSE(filter.Shows(MakeNode("a", Iron, Purity::Pure, true), false));
    CHECK(filter.Shows(MakeNode("b", Iron, Purity::Pure, false), false));
    filter.ShowClaimed = true;
    filter.ShowUnclaimed = false;
    CHECK(filter.Shows(MakeNode("a", Iron, Purity::Pure, true), false));
    CHECK_FALSE(filter.Shows(MakeNode("b", Iron, Purity::Pure, false), false));
}

TEST_CASE("Pinned only shows the pinned nodes", "[MapFilter]")
{
    MapFilter filter;
    filter.PinnedOnly = true;
    CHECK(filter.Shows(MakeNode("a", Iron, Purity::Pure, false), true));
    CHECK_FALSE(filter.Shows(MakeNode("b", Iron, Purity::Pure, false), false));
}

TEST_CASE("Counts the nodes the map shows by resource and purity", "[MapFilter]")
{
    const std::vector<Node> nodes{
        MakeNode("a", Iron, Purity::Pure, false),
        MakeNode("b", Iron, Purity::Pure, true),
        MakeNode("c", Iron, Purity::Impure, false),
        MakeNode("d", Copper, Purity::Normal, false),
        MakeNode("e", Copper, Purity::Normal, false),
    };
    const std::vector<MarkerVisibility> shown{Charted, Charted, Blip, Charted, Hidden};

    const auto counts = CountShown(nodes, shown, MapFilter{}, PinBoard{});
    REQUIRE(counts.size() == 2);
    CHECK(counts.at(Iron) == PurityCounts{.Impure = 1, .Normal = 0, .Pure = 2});
    CHECK(counts.at(Copper) == PurityCounts{.Impure = 0, .Normal = 1, .Pure = 0});
    CHECK(counts.at(Iron).Total() == 3);
}

TEST_CASE("Counts follow the claimed and pinned filters, but not the resource toggles", "[MapFilter]")
{
    // So a resource toggled off still says how many of it the map would show.
    const std::vector<Node> nodes{
        MakeNode("a", Iron, Purity::Pure, false),
        MakeNode("b", Iron, Purity::Pure, true),
        MakeNode("c", Copper, Purity::Normal, false),
    };
    const std::vector<MarkerVisibility> shown{Charted, Charted, Charted};

    MapFilter filter;
    filter.Hidden = {Iron};
    filter.ShowClaimed = false;
    const auto counts = CountShown(nodes, shown, filter, PinBoard{});
    CHECK(counts.at(Iron) == PurityCounts{.Pure = 1});

    filter.PinnedOnly = true;
    const auto pinned = CountShown(nodes, shown, filter, PinnedBoard("c"));
    CHECK_FALSE(pinned.contains(Iron));
    CHECK(pinned.at(Copper) == PurityCounts{.Normal = 1});
}

TEST_CASE("Counting skips nodes without a visibility", "[MapFilter]")
{
    const std::vector<Node> nodes{MakeNode("a", Iron, Purity::Pure, false), MakeNode("b", Iron, Purity::Pure, false)};
    const std::vector<MarkerVisibility> shown{Charted};
    CHECK(CountShown(nodes, shown, MapFilter{}, PinBoard{}).at(Iron).Total() == 1);
}

TEST_CASE("A purity toggled off hides its nodes of every resource", "[MapFilter]")
{
    MapFilter filter;
    filter.ShowPurity(Purity::Impure, false);
    CHECK_FALSE(filter.ShowsPurity(Purity::Impure));
    CHECK(filter.ShowsPurity(Purity::Normal));
    CHECK_FALSE(filter.Shows(MakeNode("a", Iron, Purity::Impure, false), false));
    CHECK_FALSE(filter.Shows(MakeNode("b", Copper, Purity::Impure, true), false));
    CHECK(filter.Shows(MakeNode("c", Iron, Purity::Normal, false), false));
    CHECK(filter.Shows(MakeNode("d", Iron, Purity::Pure, false), false));

    filter.ShowPurity(Purity::Impure, true);
    CHECK(filter.Shows(MakeNode("a", Iron, Purity::Impure, false), false));
}

TEST_CASE("The counts still count a purity toggled off, as they do a resource", "[MapFilter]")
{
    const std::vector<Node> nodes{MakeNode("a", Iron, Purity::Pure, false), MakeNode("b", Iron, Purity::Impure, false)};
    const std::vector<MarkerVisibility> visibility{Charted, Charted};
    MapFilter filter;
    filter.ShowPurity(Purity::Pure, false);

    const auto counts = CountShown(nodes, visibility, filter, PinBoard{});

    CHECK(counts.at(Iron) == PurityCounts{.Impure = 1, .Normal = 0, .Pure = 1});
}

TEST_CASE("The purity toggles leave finds alone: they have no purity", "[MapFilter]")
{
    MapFilter filter;
    filter.ShowImpure = false;
    filter.ShowNormal = false;
    filter.ShowPure = false;
    Node sphere = MakeNode("m", ResourceId{"/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C"}, Purity::Normal, false);
    sphere.Kind = NodeKind::MercerSphere;
    CHECK(filter.Shows(sphere, false));
    CHECK_FALSE(filter.Shows(MakeNode("a", Iron, Purity::Normal, false), false));
    filter.Hidden = {sphere.Resource};
    CHECK_FALSE(filter.Shows(sphere, false));
}

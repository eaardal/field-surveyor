#include "Domain/MapVisibility.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace FieldSurveyor::Domain;

namespace
{
    const ResourceId Iron{"/Script/FactoryGame.Desc_OreIron_C"};
    const ResourceId Uranium{"/Script/FactoryGame.Desc_OreUranium_C"};

    // A 600 x 600 map, so tile (0, 0) spans 0..100 each way.
    SurveyGrid SmallGrid()
    {
        return *SurveyGrid::Over({.Min = {0.0, 0.0}, .Max = {600.0, 600.0}});
    }

    Node IronNodeAt(WorldPoint location)
    {
        return Node{.Id = NodeId{"Persistent_Level:PersistentLevel.BP_ResourceNode1"},
            .Resource = Iron, .Kind = NodeKind::ResourceNode, .Purity = Purity::Pure, .Location = location};
    }

    ChartedTiles ChartedTopLeft()
    {
        ChartedTiles tiles;
        (void)tiles.Chart(*Tile::At(0, 0));
        return tiles;
    }

    // Swept from the map's centre at 0 s; the arm reaches north-west nodes near the end of its turn.
    Sweep IronSweep()
    {
        return Sweep{.Resources = {Iron}, .Origin = {300.0, 300.0}, .StartSeconds = 0.0};
    }
}

TEST_CASE("A node on a charted tile shows at full brightness without a sweep", "[MapVisibility]")
{
    const MarkerVisibility shown = VisibilityOf(IronNodeAt({50.0, 50.0}), SmallGrid(), ChartedTopLeft(), {Iron}, {}, 0.0);
    CHECK(shown.Reason == MarkerReason::Charted);
    CHECK(shown.Brightness == 1.0);
    CHECK(shown.IsVisible());
}

TEST_CASE("A node on a charted tile stays hidden while its resource cannot be scanned", "[MapVisibility]")
{
    // Uranium nodes appear once the scanner's research unlocks Uranium.
    Node node = IronNodeAt({50.0, 50.0});
    node.Resource = Uranium;
    const MarkerVisibility hidden = VisibilityOf(node, SmallGrid(), ChartedTopLeft(), {Iron}, {}, 0.0);
    CHECK_FALSE(hidden.IsVisible());
    CHECK(VisibilityOf(node, SmallGrid(), ChartedTopLeft(), {Iron, Uranium}, {}, 0.0).IsVisible());
}

TEST_CASE("A node on an uncharted tile is hidden without a sweep", "[MapVisibility]")
{
    const MarkerVisibility hidden = VisibilityOf(IronNodeAt({550.0, 50.0}), SmallGrid(), ChartedTopLeft(), {Iron}, {}, 0.0);
    CHECK(hidden.Reason == MarkerReason::Hidden);
    CHECK_FALSE(hidden.IsVisible());
}

TEST_CASE("A node on an uncharted tile shows as a blip of a sweep for its resource", "[MapVisibility]")
{
    const std::vector<Sweep> sweeps{IronSweep()};
    // Due east of the centre, so lit at 2.5 s.
    const Node node = IronNodeAt({550.0, 300.0});
    CHECK_FALSE(VisibilityOf(node, SmallGrid(), {}, {Iron}, sweeps, 2.0).IsVisible());
    const MarkerVisibility blip = VisibilityOf(node, SmallGrid(), {}, {Iron}, sweeps, 3.0);
    CHECK(blip.Reason == MarkerReason::Blip);
    CHECK(blip.Brightness == 1.0);
    CHECK_FALSE(VisibilityOf(node, SmallGrid(), {}, {Iron}, sweeps, 40.0).IsVisible());
}

TEST_CASE("A sweep for other resources shows nothing", "[MapVisibility]")
{
    const std::vector<Sweep> sweeps{Sweep{.Resources = {Uranium}, .Origin = {300.0, 300.0}, .StartSeconds = 0.0}};
    CHECK_FALSE(VisibilityOf(IronNodeAt({550.0, 300.0}), SmallGrid(), {}, {Iron, Uranium}, sweeps, 3.0).IsVisible());
}

TEST_CASE("Of overlapping sweeps, the brightest blip counts", "[MapVisibility]")
{
    // The first sweep's blip is fading at 32 s; the second lit it again at 22.5 s.
    const std::vector<Sweep> sweeps{IronSweep(), Sweep{.Resources = {Iron}, .Origin = {300.0, 300.0}, .StartSeconds = 20.0}};
    const MarkerVisibility blip = VisibilityOf(IronNodeAt({550.0, 300.0}), SmallGrid(), {}, {Iron}, sweeps, 32.0);
    CHECK(blip.Brightness == 1.0);
}

TEST_CASE("A node off the grid shows only as a blip", "[MapVisibility]")
{
    const std::vector<Sweep> sweeps{IronSweep()};
    const Node node = IronNodeAt({700.0, 300.0});
    CHECK_FALSE(VisibilityOf(node, SmallGrid(), ChartedTiles::FromMask(~0ULL), {Iron}, {}, 3.0).IsVisible());
    CHECK(VisibilityOf(node, SmallGrid(), {}, {Iron}, sweeps, 3.0).IsVisible());
}

TEST_CASE("A node a player has seen shows for good, charted or not, scannable or not", "[MapVisibility]")
{
    Node node = IronNodeAt({550.0, 50.0});
    node.Seen = true;
    const MarkerVisibility seen = VisibilityOf(node, SmallGrid(), {}, {}, {}, 0.0);
    CHECK(seen.Reason == MarkerReason::Seen);
    CHECK(seen.Brightness == 1.0);
}

TEST_CASE("A claimed node shows for good, charted or not", "[MapVisibility]")
{
    Node node = IronNodeAt({550.0, 50.0});
    node.Claimed = true;
    const MarkerVisibility claimed = VisibilityOf(node, SmallGrid(), {}, {}, {}, 0.0);
    CHECK(claimed.Reason == MarkerReason::Claimed);
    CHECK(claimed.Brightness == 1.0);

    node.Location = {50.0, 50.0};
    node.Seen = true;
    CHECK(VisibilityOf(node, SmallGrid(), ChartedTopLeft(), {Iron}, {}, 0.0).Reason == MarkerReason::Claimed);
}


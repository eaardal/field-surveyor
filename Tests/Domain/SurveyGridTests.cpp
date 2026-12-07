#include "Domain/SurveyGrid.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

namespace
{
    // A 600 x 600 map, so each tile is 100 x 100.
    SurveyGrid SmallGrid()
    {
        return *SurveyGrid::Over({.Min = {0.0, 0.0}, .Max = {600.0, 600.0}});
    }
}

TEST_CASE("The grid is 6 by 6, so 36 tiles", "[SurveyGrid]")
{
    CHECK(GridSize == 6);
    CHECK(TileCount == 36);
}

TEST_CASE("Tiles are numbered row by row from the top left", "[Tile]")
{
    CHECK(Tile::At(0, 0)->Index() == 0);
    CHECK(Tile::At(5, 0)->Index() == 5);
    CHECK(Tile::At(0, 1)->Index() == 6);
    CHECK(Tile::At(5, 5)->Index() == 35);
    CHECK(Tile::FromIndex(11) == Tile::At(5, 1));
    CHECK(Tile::FromIndex(11)->Column() == 5);
    CHECK(Tile::FromIndex(11)->Row() == 1);
}

TEST_CASE("There are no tiles off the grid", "[Tile]")
{
    CHECK_FALSE(Tile::At(-1, 0).has_value());
    CHECK_FALSE(Tile::At(0, 6).has_value());
    CHECK_FALSE(Tile::FromIndex(-1).has_value());
    CHECK_FALSE(Tile::FromIndex(36).has_value());
}

TEST_CASE("A point lands in the tile that holds it", "[SurveyGrid]")
{
    const SurveyGrid grid = SmallGrid();
    CHECK(grid.TileAt({50.0, 50.0}) == Tile::At(0, 0));
    CHECK(grid.TileAt({550.0, 150.0}) == Tile::At(5, 1));
    CHECK(grid.TileAt({250.0, 450.0}) == Tile::At(2, 4));
}

TEST_CASE("A point on an inner edge belongs to the tile right of it or below it", "[SurveyGrid]")
{
    const SurveyGrid grid = SmallGrid();
    CHECK(grid.TileAt({100.0, 0.0}) == Tile::At(1, 0));
    CHECK(grid.TileAt({0.0, 300.0}) == Tile::At(0, 3));
}

TEST_CASE("A point on the map's far edges belongs to the last tiles", "[SurveyGrid]")
{
    const SurveyGrid grid = SmallGrid();
    CHECK(grid.TileAt({600.0, 600.0}) == Tile::At(5, 5));
    CHECK(grid.TileAt({600.0, 10.0}) == Tile::At(5, 0));
}

TEST_CASE("A point outside the map is on no tile", "[SurveyGrid]")
{
    const SurveyGrid grid = SmallGrid();
    CHECK_FALSE(grid.TileAt({-0.5, 10.0}).has_value());
    CHECK_FALSE(grid.TileAt({10.0, 600.5}).has_value());
}

TEST_CASE("The grid fits bounds that do not start at zero", "[SurveyGrid]")
{
    // The game's world spans negative and positive coordinates.
    const SurveyGrid grid = *SurveyGrid::Over({.Min = {-300000.0, -360000.0}, .Max = {300000.0, 240000.0}});
    CHECK(grid.TileAt({-300000.0, -360000.0}) == Tile::At(0, 0));
    CHECK(grid.TileAt({-1.0, -60001.0}) == Tile::At(2, 2));
    CHECK(grid.TileAt({0.0, -60000.0}) == Tile::At(3, 3));
}

TEST_CASE("A tile's bounds are one sixth of the map each way", "[SurveyGrid]")
{
    const WorldBounds bounds = SmallGrid().BoundsOf(*Tile::At(2, 4));
    CHECK(bounds.Min == WorldPoint{200.0, 400.0});
    CHECK(bounds.Max == WorldPoint{300.0, 500.0});
}

TEST_CASE("A grid needs bounds of some size", "[SurveyGrid]")
{
    CHECK_FALSE(SurveyGrid::Over({.Min = {0.0, 0.0}, .Max = {0.0, 600.0}}).has_value());
    CHECK_FALSE(SurveyGrid::Over({.Min = {0.0, 600.0}, .Max = {600.0, 0.0}}).has_value());
}

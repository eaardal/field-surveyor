#include "Domain/ChartedTiles.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

TEST_CASE("No tile is charted at first", "[ChartedTiles]")
{
    const ChartedTiles tiles;
    CHECK(tiles.Count() == 0);
    CHECK_FALSE(tiles.IsCharted(*Tile::At(0, 0)));
    CHECK_FALSE(tiles.AllCharted());
}

TEST_CASE("Charting a tile marks it, once", "[ChartedTiles]")
{
    ChartedTiles tiles;
    CHECK(tiles.Chart(*Tile::At(2, 3)));
    CHECK(tiles.IsCharted(*Tile::At(2, 3)));
    CHECK_FALSE(tiles.IsCharted(*Tile::At(3, 2)));
    CHECK_FALSE(tiles.Chart(*Tile::At(2, 3)));
    CHECK(tiles.Count() == 1);
}

TEST_CASE("Charting all 36 tiles charts the planet", "[ChartedTiles]")
{
    ChartedTiles tiles;
    for (int index = 0; index < TileCount; ++index)
    {
        CHECK(tiles.Chart(*Tile::FromIndex(index)));
    }
    CHECK(tiles.Count() == 36);
    CHECK(tiles.AllCharted());
}

TEST_CASE("Charted tiles round-trip through a bit mask, one bit per tile index", "[ChartedTiles]")
{
    ChartedTiles tiles;
    (void)tiles.Chart(*Tile::FromIndex(0));
    (void)tiles.Chart(*Tile::FromIndex(35));
    CHECK(tiles.Mask() == ((1ULL << 35) | 1ULL));
    CHECK(ChartedTiles::FromMask(tiles.Mask()) == tiles);
}

TEST_CASE("Bits past the last tile are dropped", "[ChartedTiles]")
{
    const ChartedTiles tiles = ChartedTiles::FromMask(~0ULL);
    CHECK(tiles.Count() == 36);
    CHECK(tiles.Mask() == (1ULL << 36) - 1);
}

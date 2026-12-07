#include "Domain/TilePrice.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

namespace
{
    ChartedTiles FirstTiles(int count)
    {
        ChartedTiles tiles;
        for (int index = 0; index < count; ++index)
        {
            (void)tiles.Chart(*Tile::FromIndex(index));
        }
        return tiles;
    }
}

TEST_CASE("The first tiles cost 1, 2, 3 and 4 coupons, then the most a tile costs", "[TilePrice]")
{
    CHECK(NextTilePrice(FirstTiles(0), 5) == 1);
    CHECK(NextTilePrice(FirstTiles(1), 5) == 2);
    CHECK(NextTilePrice(FirstTiles(2), 5) == 3);
    CHECK(NextTilePrice(FirstTiles(3), 5) == 4);
    CHECK(NextTilePrice(FirstTiles(4), 5) == 5);
    CHECK(NextTilePrice(FirstTiles(5), 5) == 5);
    CHECK(NextTilePrice(FirstTiles(35), 5) == 5);
}

TEST_CASE("A lower or higher most a tile costs moves where the price flattens", "[TilePrice]")
{
    CHECK(NextTilePrice(FirstTiles(0), 2) == 1);
    CHECK(NextTilePrice(FirstTiles(1), 2) == 2);
    CHECK(NextTilePrice(FirstTiles(10), 2) == 2);
    CHECK(NextTilePrice(FirstTiles(7), 10) == 8);
}

TEST_CASE("At most 0 coupons a tile, every tile charts for free", "[TilePrice]")
{
    CHECK(NextTilePrice(FirstTiles(0), 0) == 0);
    CHECK(NextTilePrice(FirstTiles(12), 0) == 0);
    CHECK(NextTilePrice(FirstTiles(3), -4) == 0);
}

TEST_CASE("The whole planet costs 170 coupons at 5 a tile at most", "[TilePrice]")
{
    CHECK(WholeMapPrice(5) == 1 + 2 + 3 + 4 + 5 * 32);
    CHECK(WholeMapPrice(0) == 0);
}

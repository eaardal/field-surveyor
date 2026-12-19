#include "Domain/StationPower.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

TEST_CASE("At rest a station draws 1 MW, and 25 MW more for every charted tile", "[StationPower]")
{
    ChartedTiles charted;
    CHECK(StationDrawMW(charted, false, {}) == 1.0);
    (void)charted.Chart(*Tile::At(0, 0));
    CHECK(StationDrawMW(charted, false, {}) == 26.0);
    (void)charted.Chart(*Tile::At(3, 4));
    CHECK(StationDrawMW(charted, false, {}) == 51.0);
}

TEST_CASE("A sweep adds 100 MW to the draw for as long as its arm turns", "[StationPower]")
{
    ChartedTiles charted;
    CHECK(StationDrawMW(charted, true, {}) == 101.0);
    (void)charted.Chart(*Tile::At(2, 2));
    CHECK(StationDrawMW(charted, true, {}) == 126.0);
}

TEST_CASE("With the whole planet charted, a station draws 901 MW at rest", "[StationPower]")
{
    CHECK(StationDrawMW(ChartedTiles::FromMask(~std::uint64_t{0}), false, {}) == 901.0);
}

TEST_CASE("Efficient Upkeep cuts each tile's draw to 20 MW, and its second step to 15 MW", "[StationPower]")
{
    CHECK(UpkeepPerTileMW({}) == 25.0);
    CHECK(UpkeepPerTileMW({Research::EfficientUpkeep1}) == 20.0);
    CHECK(UpkeepPerTileMW({Research::EfficientUpkeep1, Research::EfficientUpkeep2}) == 15.0);
    ChartedTiles charted;
    (void)charted.Chart(*Tile::At(0, 0));
    (void)charted.Chart(*Tile::At(1, 0));
    CHECK(StationDrawMW(charted, false, {Research::EfficientUpkeep1}) == 41.0);
    CHECK(StationDrawMW(charted, true, {Research::EfficientUpkeep1, Research::EfficientUpkeep2}) == 131.0);
}

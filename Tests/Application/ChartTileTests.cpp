#include "Application/StationCommands.h"
#include "Fakes/FakeStationCredit.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;
using FieldSurveyor::Application::ChartResult;
using FieldSurveyor::Application::ChartTile;
using FieldSurveyor::Tests::FakeStationCredit;

TEST_CASE("Charting a tile takes the price from the Coupon slot", "[ChartTile]")
{
    ChartedTiles tiles;
    FakeStationCredit credit;
    credit.CouponCount = 7;

    CHECK(ChartTile(tiles, *Tile::At(1, 2), credit, 5) == ChartResult::Charted);
    CHECK(tiles.IsCharted(*Tile::At(1, 2)));
    CHECK(credit.CouponCount == 2);
}

TEST_CASE("Charting needs the whole price in the Coupon slot", "[ChartTile]")
{
    ChartedTiles tiles;
    FakeStationCredit credit;
    credit.CouponCount = 4;

    CHECK(ChartTile(tiles, *Tile::At(1, 2), credit, 5) == ChartResult::NotEnoughCoupons);
    CHECK_FALSE(tiles.IsCharted(*Tile::At(1, 2)));
    CHECK(credit.CouponCount == 4);
}

TEST_CASE("A charted tile is never bought twice", "[ChartTile]")
{
    ChartedTiles tiles;
    (void)tiles.Chart(*Tile::At(1, 2));
    FakeStationCredit credit;
    credit.CouponCount = 10;

    CHECK(ChartTile(tiles, *Tile::At(1, 2), credit, 5) == ChartResult::AlreadyCharted);
    CHECK(credit.CouponCount == 10);
}

TEST_CASE("At a price of 0 (or below) a tile charts for free", "[ChartTile]")
{
    ChartedTiles tiles;
    FakeStationCredit credit;

    CHECK(ChartTile(tiles, *Tile::At(0, 0), credit, 0) == ChartResult::Charted);
    CHECK(ChartTile(tiles, *Tile::At(0, 1), credit, -3) == ChartResult::Charted);
    CHECK(credit.CouponCount == 0);
}

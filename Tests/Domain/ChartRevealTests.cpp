#include "Domain/ChartReveal.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

namespace
{
    ChartReveal After(double seconds)
    {
        return ChartReveal{.ElapsedSeconds = seconds};
    }

    // Just into the beam's run, this share of the way down.
    constexpr double ScanAt(double share)
    {
        return ChartReveal::FlickerSeconds + share * ChartReveal::ScanSeconds;
    }
}

TEST_CASE("A charted tile's outline flickers on and off as the tube warms, before the beam starts", "[ChartReveal]")
{
    CHECK(After(0.02).Outline() == 1.0);
    CHECK(After(0.09).Outline() == 0.0);
    CHECK(After(0.14).Outline() == 1.0);
    CHECK(After(0.19).Outline() == 0.0);
    CHECK(After(0.30).Outline() == 1.0);
    CHECK(After(0.30).Scanned() == 0.0);
}

TEST_CASE("The beam draws the charted tile down from its north edge at a steady pace", "[ChartReveal]")
{
    CHECK(After(ScanAt(0.0)).Scanned() == 0.0);
    CHECK(After(ScanAt(0.25)).Scanned() == Catch::Approx(0.25));
    CHECK(After(ScanAt(0.5)).Scanned() == Catch::Approx(0.5));
    CHECK(After(ScanAt(1.0)).Scanned() == 1.0);
    CHECK(After(ScanAt(0.5)).Outline() == 1.0);
    CHECK(After(ScanAt(0.5)).Glow() == 0.0);
}

TEST_CASE("The fresh picture glows as the beam finishes, then settles", "[ChartReveal]")
{
    const double done = ScanAt(1.0);
    CHECK(After(done).Glow() == 1.0);
    const double halfway = After(done + ChartReveal::GlowSeconds / 2.0).Glow();
    CHECK(halfway > 0.0);
    CHECK(halfway < 0.5);
    CHECK(After(ChartReveal::TotalSeconds).Glow() == 0.0);
    CHECK(After(done + ChartReveal::GlowSeconds / 2.0).Outline() == halfway);
    CHECK(After(done + ChartReveal::GlowSeconds / 2.0).Scanned() == 1.0);
}

TEST_CASE("A reveal is over once the glow has settled", "[ChartReveal]")
{
    CHECK_FALSE(After(ChartReveal::TotalSeconds - 0.01).IsOver());
    CHECK(After(ChartReveal::TotalSeconds).IsOver());
}

TEST_CASE("A node pings as the beam passes its row", "[ChartReveal]")
{
    const ChartReveal reveal = After(ScanAt(0.5));
    CHECK_FALSE(reveal.SinceBeamPassed(0.75).has_value());
    REQUIRE(reveal.SinceBeamPassed(0.25).has_value());
    CHECK(*reveal.SinceBeamPassed(0.25) == Catch::Approx(0.25 * ChartReveal::ScanSeconds));
    CHECK(*reveal.SinceBeamPassed(0.5) == Catch::Approx(0.0).margin(1e-9));
}

TEST_CASE("A screen does not reveal the tiles charted before it first looked", "[ChartReveal]")
{
    const Tile north = *Tile::At(0, 0);
    TileReveals reveals;
    reveals.Update(ChartedTiles::FromMask(1), 5.0);
    CHECK_FALSE(reveals.Of(north, 5.0).has_value());
}

TEST_CASE("A screen reveals a tile charted while it looks, from when it saw it charted", "[ChartReveal]")
{
    const Tile first = *Tile::FromIndex(0);
    const Tile next = *Tile::FromIndex(1);
    TileReveals reveals;
    reveals.Update(ChartedTiles::FromMask(0b01), 5.0);
    reveals.Update(ChartedTiles::FromMask(0b11), 10.0);
    REQUIRE(reveals.Of(next, 10.0).has_value());
    CHECK(reveals.Of(next, 11.0)->ElapsedSeconds == Catch::Approx(1.0));
    CHECK_FALSE(reveals.Of(first, 10.0).has_value());
    CHECK_FALSE(reveals.Of(next, 10.0 + ChartReveal::TotalSeconds).has_value());

    // Seen again later, it is not revealed again.
    reveals.Update(ChartedTiles::FromMask(0b11), 20.0);
    CHECK_FALSE(reveals.Of(next, 20.0).has_value());
}

TEST_CASE("A screen shows tiles that arrive charted together as they are: the survey arriving, not a charting", "[ChartReveal]")
{
    // A client's screen opened before the server's survey reached it.
    TileReveals reveals;
    reveals.Update(ChartedTiles::FromMask(0), 5.0);
    reveals.Update(ChartedTiles::FromMask(0b111), 6.0);
    for (int index = 0; index < 3; ++index)
    {
        CHECK_FALSE(reveals.Of(*Tile::FromIndex(index), 6.0).has_value());
    }
    // A tile charted after that is drawn in.
    reveals.Update(ChartedTiles::FromMask(0b1111), 7.0);
    CHECK(reveals.Of(*Tile::FromIndex(3), 7.0).has_value());
}

TEST_CASE("A screen forgets a reveal whose tile is no longer charted", "[ChartReveal]")
{
    const Tile next = *Tile::FromIndex(1);
    TileReveals reveals;
    reveals.Update(ChartedTiles::FromMask(0b01), 5.0);
    reveals.Update(ChartedTiles::FromMask(0b11), 10.0);
    reveals.Update(ChartedTiles::FromMask(0b01), 10.5);
    CHECK_FALSE(reveals.Of(next, 10.6).has_value());
}

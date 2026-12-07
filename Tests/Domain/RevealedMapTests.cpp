#include "Domain/RevealedMap.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using namespace FieldSurveyor::Domain;

namespace
{
    // A 2 x 2 image, four bytes a pixel (blue, green, red, alpha), with the given red bytes and
    // an alpha that is the same everywhere.
    std::vector<std::uint8_t> RedOnly(std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d, std::uint8_t alpha = 255)
    {
        return {0, 0, a, alpha, 0, 0, b, alpha, 0, 0, c, alpha, 0, 0, d, alpha};
    }
}

TEST_CASE("The revealed map takes the channel that varies, not an alpha that is the same everywhere", "[RevealedMap]")
{
    const std::vector<std::uint8_t> raw = RedOnly(0, 100, 50, 0);
    const std::optional<RevealedMap> map = RevealedMapFromFogOfWar(raw);

    REQUIRE(map.has_value());
    CHECK(map->Resolution == 2);
    CHECK(map->Revealed == std::vector<std::uint8_t>{0, 200, 100, 0});
}

TEST_CASE("The game marks uncovered ground at half brightness: 128 and up is all revealed", "[RevealedMap]")
{
    // A save's fog of war: the red byte from 0 to 129, the alpha 255 everywhere.
    const std::optional<RevealedMap> map = RevealedMapFromFogOfWar(RedOnly(0, 64, 128, 129));

    REQUIRE(map.has_value());
    CHECK(map->Revealed == std::vector<std::uint8_t>{0, 128, 255, 255});
}

TEST_CASE("Where two channels vary, the brighter counts", "[RevealedMap]")
{
    const std::vector<std::uint8_t> raw = {10, 0, 0, 0, 0, 100, 0, 0, 0, 0, 0, 0, 90, 0, 40, 0};
    const std::optional<RevealedMap> map = RevealedMapFromFogOfWar(raw);

    REQUIRE(map.has_value());
    CHECK(map->Revealed == std::vector<std::uint8_t>{20, 200, 0, 180});
}

TEST_CASE("A fog of war set the same everywhere is all revealed only if every channel is set", "[RevealedMap]")
{
    const std::optional<RevealedMap> all = RevealedMapFromFogOfWar(std::vector<std::uint8_t>(16, 255));
    const std::optional<RevealedMap> none = RevealedMapFromFogOfWar(std::vector<std::uint8_t>(16, 0));
    const std::optional<RevealedMap> opaqueOnly = RevealedMapFromFogOfWar(RedOnly(0, 0, 0, 0, 255));

    REQUIRE(all.has_value());
    REQUIRE(none.has_value());
    REQUIRE(opaqueOnly.has_value());
    CHECK(all->Revealed == std::vector<std::uint8_t>{255, 255, 255, 255});
    CHECK(none->Revealed == std::vector<std::uint8_t>{0, 0, 0, 0});
    CHECK(opaqueOnly->Revealed == std::vector<std::uint8_t>{0, 0, 0, 0});
}

TEST_CASE("One byte a pixel is read as the one channel", "[RevealedMap]")
{
    const std::vector<std::uint8_t> raw = {0, 50, 100, 150, 200, 250, 0, 0, 7};
    const std::optional<RevealedMap> map = RevealedMapFromFogOfWar(raw);

    REQUIRE(map.has_value());
    CHECK(map->Resolution == 3);
    CHECK(map->Revealed == std::vector<std::uint8_t>{0, 100, 200, 255, 255, 255, 0, 0, 14});
}

TEST_CASE("Data that is not a square image is no revealed map", "[RevealedMap]")
{
    CHECK_FALSE(RevealedMapFromFogOfWar(std::vector<std::uint8_t>{}).has_value());
    CHECK_FALSE(RevealedMapFromFogOfWar(std::vector<std::uint8_t>(12, 1)).has_value());
}

TEST_CASE("A map point reads the pixel under it, row by row from the north", "[RevealedMap]")
{
    const std::optional<RevealedMap> map = RevealedMapFromFogOfWar(RedOnly(10, 20, 30, 40));

    REQUIRE(map.has_value());
    CHECK(map->At(0.1, 0.1) == 20);
    CHECK(map->At(0.9, 0.1) == 40);
    CHECK(map->At(0.1, 0.9) == 60);
    CHECK(map->At(0.9, 0.9) == 80);
    CHECK(map->At(-1.0, 2.0) == 60);
}

#pragma once

#include "Domain/Tile.h"

#include <bit>
#include <cstdint>

namespace FieldSurveyor::Domain
{
    // Which of the 36 tiles have been charted. Charting is permanent: there is no way back.
    class ChartedTiles
    {
    public:
        // Bit n is tile index n. Bits past the last tile are dropped.
        static constexpr ChartedTiles FromMask(std::uint64_t mask)
        {
            ChartedTiles tiles;
            tiles.Bits = mask & AllTiles;
            return tiles;
        }

        constexpr std::uint64_t Mask() const { return Bits; }

        constexpr bool IsCharted(Tile tile) const { return (Bits & BitOf(tile)) != 0; }

        // False when the tile was charted already.
        constexpr bool Chart(Tile tile)
        {
            if (IsCharted(tile))
            {
                return false;
            }
            Bits |= BitOf(tile);
            return true;
        }

        constexpr int Count() const { return std::popcount(Bits); }

        constexpr bool AllCharted() const { return Bits == AllTiles; }

        friend constexpr bool operator==(const ChartedTiles&, const ChartedTiles&) = default;

    private:
        static constexpr std::uint64_t AllTiles = (std::uint64_t{1} << TileCount) - 1;

        static constexpr std::uint64_t BitOf(Tile tile) { return std::uint64_t{1} << tile.Index(); }

        std::uint64_t Bits = 0;
    };
}

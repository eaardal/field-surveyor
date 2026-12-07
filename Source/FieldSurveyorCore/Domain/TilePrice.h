#pragma once

#include "Domain/ChartedTiles.h"
#include "Domain/Tile.h"

#include <algorithm>

namespace FieldSurveyor::Domain
{
    // What charting the next tile costs, in FICSIT Coupons: the first tile 1, the second 2, and so
    // on up to `most` (the mod setting, 5 by default), which every tile after costs. A `most` of 0
    // or below charts every tile for free.
    constexpr int NextTilePrice(const ChartedTiles& charted, int most)
    {
        return most <= 0 ? 0 : std::min(charted.Count() + 1, most);
    }

    // What charting all the tiles costs, one after the other.
    constexpr int WholeMapPrice(int most)
    {
        ChartedTiles charted;
        int total = 0;
        for (int index = 0; index < TileCount; ++index)
        {
            total += NextTilePrice(charted, most);
            (void)charted.Chart(*Tile::FromIndex(index));
        }
        return total;
    }
}

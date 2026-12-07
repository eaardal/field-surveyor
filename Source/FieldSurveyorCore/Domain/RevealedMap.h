#pragma once

#include "Domain/CoreApi.h"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace FieldSurveyor::Domain
{
    // How much of the world map the player has uncovered, from the game's fog of war: a square
    // grid over the whole map (the area the map image covers), row by row from the north-west,
    // each cell from 0 (hidden) to 255 (revealed).
    struct RevealedMap
    {
        int Resolution = 0;
        std::vector<std::uint8_t> Revealed;

        // The cell under a map point (0..1 across, 0..1 down), clamped to the map.
        FS_CORE_API std::uint8_t At(double across, double down) const;
    };

    // The fog of war's raw pixels as the game keeps them: a square image of four bytes a pixel
    // (or one). A channel that is the same everywhere (an opaque alpha) says nothing, so a cell
    // takes the brightest of the channels that vary. Where none varies, the map is all revealed
    // only if every channel is set. Empty for data that is no square image.
    //
    // A save's fog of war holds the reveal in its red byte, from 0 to about 128 where the player
    // has been (seen in a save in December 2026): 128 and up counts as all revealed.
    FS_CORE_API std::optional<RevealedMap> RevealedMapFromFogOfWar(std::span<const std::uint8_t> raw);
}

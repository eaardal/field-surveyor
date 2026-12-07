#pragma once

#include "Domain/ChartedTiles.h"
#include "Domain/Tile.h"

namespace FieldSurveyor::Domain
{
    // The colours of the Survey Station's status beacon, as the game's machines use them.
    enum class StatusLight
    {
        Off,
        Red,
        Amber,
        Green,
    };

    struct StationState
    {
        bool Powered = false;
        int ChartedCount = 0;
        bool Sweeping = false;
        double NowSeconds = 0.0;
    };

    // How long each half of the beacon's blink lasts while a sweep's arm turns.
    inline constexpr double BlinkSeconds = 0.25;

    // Red without power; amber when powered with nothing charted to keep up (an idle machine);
    // green while it keeps charted tiles up. While its arm turns it blinks green, twice a second.
    constexpr StatusLight StationStatusLight(const StationState& state)
    {
        if (!state.Powered)
        {
            return StatusLight::Red;
        }
        if (state.Sweeping)
        {
            const auto halves = static_cast<long long>(state.NowSeconds / BlinkSeconds);
            return halves % 2 == 0 ? StatusLight::Green : StatusLight::Off;
        }
        return state.ChartedCount > 0 ? StatusLight::Green : StatusLight::Amber;
    }

    // A lamp of the station's board, one a tile: lit while it has power and the tile is charted.
    constexpr bool IsTileLampLit(const ChartedTiles& charted, Tile tile, bool powered)
    {
        return powered && charted.IsCharted(tile);
    }
}

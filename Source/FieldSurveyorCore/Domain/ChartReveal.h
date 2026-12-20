#pragma once

#include "Domain/ChartedTiles.h"
#include "Domain/CoreApi.h"
#include "Domain/Tile.h"

#include <array>
#include <optional>

namespace FieldSurveyor::Domain
{
    // How the Survey Map draws a tile as it is charted, the way a CRT draws a new picture: the
    // tile's outline flickers as the tube warms, then the beam rasters the charted map down from the
    // tile's north edge at a steady pace, each node on it pinging as the beam passes its row, and
    // the fresh picture glows and settles.
    struct FS_CORE_API ChartReveal
    {
        static constexpr double FlickerSeconds = 0.35;
        static constexpr double ScanSeconds = 1.4;
        static constexpr double GlowSeconds = 0.8;
        static constexpr double TotalSeconds = FlickerSeconds + ScanSeconds + GlowSeconds;

        // Since the screen saw the tile charted.
        double ElapsedSeconds = 0.0;

        // How bright the tile's outline is: on and off while it flickers, lit while the beam draws,
        // fading with the glow.
        double Outline() const;
        // How far down the tile the beam has drawn the charted map: 0 at its north edge, 1 at its
        // south edge.
        double Scanned() const;
        // The fresh picture's glow over the whole tile: 1 as the beam finishes, settling to 0.
        double Glow() const;
        // How long ago the beam passed the row this share of the way down the tile; empty before.
        std::optional<double> SinceBeamPassed(double down) const;

        bool IsOver() const { return ElapsedSeconds >= TotalSeconds; }
    };

    // Which tiles a screen is revealing, by the screen's own clock. A screen shows the tiles charted
    // when it first looks as they are: they were charted before. So too several that arrive charted
    // together: the survey arriving, as a player charts one tile at a time.
    class FS_CORE_API TileReveals
    {
    public:
        void Update(const ChartedTiles& charted, double nowSeconds);

        // The tile's reveal while it runs; empty before and after.
        std::optional<ChartReveal> Of(Tile tile, double nowSeconds) const;

    private:
        std::optional<ChartedTiles> Known;
        // When the screen saw each tile charted, by tile index.
        std::array<std::optional<double>, TileCount> Started{};
    };
}

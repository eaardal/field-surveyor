#include "Domain/ChartReveal.h"

#include <algorithm>
#include <bit>
#include <cstdint>

namespace FieldSurveyor::Domain
{
    namespace
    {
        // The outline while the tube warms: lit until the first time, then off until the next, and
        // so on; lit from the last on.
        constexpr double FlickerSwitches[] = {0.06, 0.12, 0.16, 0.22};

        constexpr double ScanEndSeconds = ChartReveal::FlickerSeconds + ChartReveal::ScanSeconds;
    }

    double ChartReveal::Outline() const
    {
        if (ElapsedSeconds < FlickerSeconds)
        {
            const auto passed = std::ranges::count_if(FlickerSwitches, [this](double at) { return ElapsedSeconds >= at; });
            return passed % 2 == 0 ? 1.0 : 0.0;
        }
        if (ElapsedSeconds < ScanEndSeconds)
        {
            return 1.0;
        }
        return Glow();
    }

    double ChartReveal::Scanned() const
    {
        if (ElapsedSeconds >= ScanEndSeconds)
        {
            return 1.0;
        }
        return std::clamp((ElapsedSeconds - FlickerSeconds) / ScanSeconds, 0.0, 1.0);
    }

    double ChartReveal::Glow() const
    {
        if (ElapsedSeconds < ScanEndSeconds || ElapsedSeconds >= TotalSeconds)
        {
            return 0.0;
        }
        // Phosphor decays fast at first, then lingers.
        const double left = 1.0 - (ElapsedSeconds - ScanEndSeconds) / GlowSeconds;
        return left * left;
    }

    std::optional<double> ChartReveal::SinceBeamPassed(double down) const
    {
        const double passedAt = FlickerSeconds + std::clamp(down, 0.0, 1.0) * ScanSeconds;
        if (ElapsedSeconds < passedAt)
        {
            return std::nullopt;
        }
        return ElapsedSeconds - passedAt;
    }

    void TileReveals::Update(const ChartedTiles& charted, double nowSeconds)
    {
        // A player charts one tile at a time. Several new at once are the survey arriving (a
        // client's screen opened before the server's survey reached it): shown as they are.
        const std::uint64_t arrived = charted.Mask() & ~(Known ? Known->Mask() : 0);
        const bool bCharting = Known && std::popcount(arrived) == 1;
        for (int index = 0; index < TileCount; ++index)
        {
            const Tile tile = *Tile::FromIndex(index);
            std::optional<double>& started = Started[static_cast<size_t>(index)];
            if (!charted.IsCharted(tile))
            {
                started.reset();
            }
            else if (bCharting && (arrived & (std::uint64_t{1} << index)) != 0)
            {
                started = nowSeconds;
            }
        }
        Known = charted;
    }

    std::optional<ChartReveal> TileReveals::Of(Tile tile, double nowSeconds) const
    {
        const std::optional<double>& started = Started[static_cast<size_t>(tile.Index())];
        if (!started || nowSeconds >= *started + ChartReveal::TotalSeconds)
        {
            return std::nullopt;
        }
        return ChartReveal{.ElapsedSeconds = std::max(0.0, nowSeconds - *started)};
    }
}

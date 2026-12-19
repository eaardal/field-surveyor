#pragma once

#include "Domain/ChartedTiles.h"
#include "Domain/Research.h"

namespace FieldSurveyor::Domain
{
    // What a Survey Station draws from its power grid, in MW. Every station keeps every charted
    // tile up, scanning it all the time: each one costs it a steady draw, which Efficient Upkeep
    // cuts. A sweep draws more for as long as its arm turns.
    struct StationPower
    {
        static constexpr double RestMW = 1.0;
        static constexpr double TileUpkeepMW = 25.0;
        // With Efficient Upkeep I, then II.
        static constexpr double EfficientTileUpkeepMW = 20.0;
        static constexpr double MostEfficientTileUpkeepMW = 15.0;
        static constexpr double SweepMW = 100.0;
    };

    constexpr double UpkeepPerTileMW(const ResearchDone& research)
    {
        if (research.Has(Research::EfficientUpkeep2))
        {
            return StationPower::MostEfficientTileUpkeepMW;
        }
        return research.Has(Research::EfficientUpkeep1) ? StationPower::EfficientTileUpkeepMW : StationPower::TileUpkeepMW;
    }

    constexpr double StationDrawMW(const ChartedTiles& charted, bool sweeping, const ResearchDone& research)
    {
        return StationPower::RestMW + UpkeepPerTileMW(research) * charted.Count()
            + (sweeping ? StationPower::SweepMW : 0.0);
    }
}

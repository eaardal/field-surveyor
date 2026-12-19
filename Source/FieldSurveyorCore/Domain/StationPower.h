#pragma once

#include "Domain/ChartedTiles.h"

namespace FieldSurveyor::Domain
{
    // What a Survey Station draws from its power grid, in MW. Every station keeps every charted
    // tile up, scanning it all the time: each one costs it a steady draw. A sweep draws more for
    // as long as its arm turns.
    struct StationPower
    {
        static constexpr double RestMW = 1.0;
        static constexpr double PerChartedTileMW = 25.0;
        static constexpr double SweepMW = 100.0;
    };

    constexpr double StationDrawMW(const ChartedTiles& charted, bool sweeping)
    {
        return StationPower::RestMW + StationPower::PerChartedTileMW * charted.Count()
            + (sweeping ? StationPower::SweepMW : 0.0);
    }
}

#include "Domain/Sweep.h"

#include <cmath>
#include <numbers>

namespace FieldSurveyor::Domain
{
    namespace
    {
        constexpr double FullTurn = 2.0 * std::numbers::pi;
    }

    double Sweep::LightUpSeconds(WorldPoint point) const
    {
        const double east = point.X - Origin.X;
        const double north = Origin.Y - point.Y;
        if (east == 0.0 && north == 0.0)
        {
            return StartSeconds;
        }
        // The part of a turn from north, clockwise. Working in turns rather than radians keeps
        // the quarter points exact.
        double turn = std::atan2(east, north) / FullTurn;
        if (turn < 0.0)
        {
            turn += 1.0;
        }
        return StartSeconds + ArmTurnSeconds * turn;
    }

    std::optional<double> Sweep::ArmRadians(double nowSeconds) const
    {
        const double elapsed = nowSeconds - StartSeconds;
        if (elapsed < 0.0 || elapsed >= ArmTurnSeconds)
        {
            return std::nullopt;
        }
        return FullTurn * elapsed / ArmTurnSeconds;
    }

    double Sweep::BlipBrightness(WorldPoint point, double nowSeconds) const
    {
        const double age = nowSeconds - LightUpSeconds(point);
        if (age < 0.0 || age >= BlipSeconds)
        {
            return 0.0;
        }
        const double fadeStart = BlipSeconds - BlipFadeSeconds;
        if (age <= fadeStart)
        {
            return 1.0;
        }
        return (BlipSeconds - age) / BlipFadeSeconds;
    }
}

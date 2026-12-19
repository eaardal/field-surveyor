#pragma once

#include "Domain/CoreApi.h"
#include "Domain/Ids.h"
#include "Domain/Research.h"
#include "Domain/WorldPoint.h"

#include <optional>

namespace FieldSurveyor::Domain
{
    // One planet-wide scan for the chosen resources. A radar arm turns once round the map from
    // the Space Elevator, starting north and turning clockwise. Each node of a chosen resource
    // lights up as a blip when the arm passes it, and fades out 30 s after (2 minutes with
    // Long-Persistence Phosphor).
    struct FS_CORE_API Sweep
    {
        static constexpr double ArmTurnSeconds = 10.0;
        static constexpr double DefaultBlipSeconds = 30.0;
        static constexpr double PhosphorBlipSeconds = 120.0;
        // A blip holds full brightness, then fades over the last seconds of its life.
        static constexpr double BlipFadeSeconds = 5.0;
        // What a sweep costs the player who starts it.
        static constexpr int PowerShardCost = 1;

        ResourceSet Resources;
        // The Space Elevator's position: the arm's centre.
        WorldPoint Origin;
        // Server time, in seconds.
        double StartSeconds = 0.0;
        // How long each blip lasts, from when the arm passes it.
        double BlipSeconds = DefaultBlipSeconds;

        bool Covers(const ResourceId& resource) const { return Resources.contains(resource); }

        // When the arm passes the point. A point at the origin lights up at the start.
        double LightUpSeconds(WorldPoint point) const;

        // The arm's angle, clockwise from north, while it turns; empty before and after.
        std::optional<double> ArmRadians(double nowSeconds) const;

        // 1 while a blip at the point is lit, falling to 0 as it fades; 0 before the arm reaches
        // it and after it has faded.
        double BlipBrightness(WorldPoint point, double nowSeconds) const;

        // When the last blip has faded.
        double EndSeconds() const { return StartSeconds + ArmTurnSeconds + BlipSeconds; }

        bool IsOver(double nowSeconds) const { return nowSeconds >= EndSeconds(); }
    };
}

namespace FieldSurveyor::Domain
{
    // How long the blips of a sweep started now last.
    constexpr double BlipSecondsFor(const ResearchDone& research)
    {
        return research.Has(Research::LongPersistencePhosphor) ? Sweep::PhosphorBlipSeconds : Sweep::DefaultBlipSeconds;
    }
}

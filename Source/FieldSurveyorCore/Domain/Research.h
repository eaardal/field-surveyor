#pragma once

#include "Domain/Node.h"

#include <cstdint>
#include <initializer_list>
#include <optional>

namespace FieldSurveyor::Domain
{
    // The Field Survey research in the MAM.
    enum class Research
    {
        // Sweeps for Blue, Yellow and Purple Power Slugs.
        SlugSignatures,
        // Sweeps for crash sites.
        CrashSiteTriangulation,
        // Sweeps for Mercer Spheres.
        MercerResonance,
        // Sweeps for Somersloops.
        SomersloopResonance,
        // A claimed node tells what stands on it: the building, its clock, shards and Somersloops.
        ExtractorTelemetry,
        // Blips last 2 minutes (Domain::BlipSecondsFor).
        LongPersistencePhosphor,
        // A charted tile costs 20 MW, then 15 (Domain::UpkeepPerTileMW).
        EfficientUpkeep1,
        EfficientUpkeep2,
        // A Survey Tablet starts sweeps, through a Survey Station, and shows their blips.
        RemoteSweep,
    };

    inline constexpr Research AllResearch[] = {
        Research::SlugSignatures,     Research::CrashSiteTriangulation, Research::MercerResonance,
        Research::SomersloopResonance, Research::ExtractorTelemetry,    Research::LongPersistencePhosphor,
        Research::EfficientUpkeep1,   Research::EfficientUpkeep2,       Research::RemoteSweep,
    };

    // The research done in a save.
    class ResearchDone
    {
    public:
        constexpr ResearchDone() = default;
        constexpr ResearchDone(std::initializer_list<Research> done)
        {
            for (const Research each : done)
            {
                Add(each);
            }
        }

        static constexpr ResearchDone Everything()
        {
            ResearchDone all;
            for (const Research each : AllResearch)
            {
                all.Add(each);
            }
            return all;
        }

        constexpr bool Has(Research research) const { return (Bits & Bit(research)) != 0; }
        constexpr void Add(Research research) { Bits |= Bit(research); }

        friend constexpr bool operator==(const ResearchDone&, const ResearchDone&) = default;

    private:
        static constexpr std::uint32_t Bit(Research research)
        {
            return std::uint32_t{1} << static_cast<std::uint32_t>(research);
        }

        std::uint32_t Bits = 0;
    };

    // The research that lets the station find nodes of the kind; none for resource nodes, wells and
    // geysers, which follow the game's own research (Domain::ScannableResources).
    constexpr std::optional<Research> ResearchFor(NodeKind kind)
    {
        switch (kind)
        {
        case NodeKind::PowerSlug: return Research::SlugSignatures;
        case NodeKind::CrashSite: return Research::CrashSiteTriangulation;
        case NodeKind::MercerSphere: return Research::MercerResonance;
        case NodeKind::Somersloop: return Research::SomersloopResonance;
        case NodeKind::ResourceNode:
        case NodeKind::ResourceWell:
        case NodeKind::Geyser: break;
        }
        return std::nullopt;
    }
}

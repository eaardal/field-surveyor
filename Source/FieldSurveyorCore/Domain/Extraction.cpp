#include "Domain/Extraction.h"

#include <algorithm>

namespace FieldSurveyor::Domain
{
    namespace
    {
        ExtractorFits FitFor(const Node& node, bool fluidResource)
        {
            switch (node.Kind)
            {
            case NodeKind::ResourceWell: return ExtractorFits::WellSatellite;
            case NodeKind::Geyser: return ExtractorFits::Geyser;
            case NodeKind::ResourceNode:
            case NodeKind::PowerSlug:
            case NodeKind::Somersloop:
            case NodeKind::MercerSphere:
            case NodeKind::CrashSite: break;
            }
            return fluidResource ? ExtractorFits::FluidNode : ExtractorFits::SolidNode;
        }

        YieldUnit UnitFor(ExtractorFits fits)
        {
            switch (fits)
            {
            case ExtractorFits::SolidNode: return YieldUnit::ItemsPerMinute;
            case ExtractorFits::FluidNode:
            case ExtractorFits::WellSatellite: return YieldUnit::CubicMetresPerMinute;
            case ExtractorFits::Geyser: return YieldUnit::Megawatts;
            }
            return YieldUnit::ItemsPerMinute;
        }

        Yield Scaled(const Extractor& extractor, double factor)
        {
            return Yield{.Low = extractor.NormalLow * factor, .High = extractor.NormalHigh * factor};
        }
    }

    std::vector<ExtractionRow> ExtractionTable(const Node& node, bool fluidResource,
        const std::vector<Extractor>& extractors, const PurityMultipliers& multipliers)
    {
        if (IsFind(node.Kind))
        {
            return {};
        }
        const ExtractorFits fits = FitFor(node, fluidResource);
        // A Resource Well: an extractor on each satellite, added up.
        double purityFactor = multipliers.Of(node.Purity);
        int count = 1;
        if (fits == ExtractorFits::WellSatellite)
        {
            purityFactor = 0.0;
            for (const WellSatellite& satellite : node.Satellites)
            {
                purityFactor += multipliers.Of(satellite.Purity);
            }
            count = static_cast<int>(node.Satellites.size());
        }

        std::vector<ExtractionRow> rows;
        for (const Extractor& extractor : extractors)
        {
            if (extractor.Fits != fits)
            {
                continue;
            }
            ExtractionRow row{.Extractor = extractor.Name, .Count = count, .Unit = UnitFor(fits),
                              .AtFullClock = Scaled(extractor, purityFactor)};
            if (extractor.Overclockable)
            {
                row.Overclocked = Scaled(extractor, purityFactor * MaxClock);
            }
            rows.push_back(std::move(row));
        }
        return rows;
    }

    std::optional<Output> OutputNow(const Node& node, bool fluidResource, const ExtractorReading& reading,
        const std::vector<Extractor>& extractors, const PurityMultipliers& multipliers)
    {
        if (IsFind(node.Kind))
        {
            return std::nullopt;
        }
        const ExtractorFits fits = FitFor(node, fluidResource);
        // A well's pressurizer is not on the list: its satellites' extractor is. A miner goes by
        // its mark.
        const bool byMark = fits == ExtractorFits::SolidNode || fits == ExtractorFits::FluidNode;
        const auto fitting = [&](const Extractor& extractor)
        {
            return extractor.Fits == fits && (!byMark || extractor.Name == reading.Building);
        };
        const auto found = std::ranges::find_if(extractors, fitting);
        if (found == extractors.end())
        {
            return std::nullopt;
        }
        double factor = multipliers.Of(node.Purity);
        if (fits == ExtractorFits::WellSatellite)
        {
            factor = 0.0;
            for (const WellSatellite& satellite : node.Satellites)
            {
                factor += satellite.Claimed ? multipliers.Of(satellite.Purity) : 0.0;
            }
        }
        if (found->Overclockable)
        {
            factor *= reading.Clock;
        }
        factor *= reading.ProductionBoost;
        return Output{.Unit = UnitFor(fits), .Rate = Scaled(*found, factor)};
    }
}

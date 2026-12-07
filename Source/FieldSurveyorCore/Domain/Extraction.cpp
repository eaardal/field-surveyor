#include "Domain/Extraction.h"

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
            case NodeKind::ResourceNode: break;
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
}

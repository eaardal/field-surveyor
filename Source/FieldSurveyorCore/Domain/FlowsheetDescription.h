#pragma once

#include "Domain/Ids.h"
#include "Domain/Node.h"
#include "Domain/Purity.h"

#include <string>
#include <vector>

namespace FieldSurveyor::Domain
{
    // A Source node of a Field Architect Flowsheet, as Field Architect describes it: where the
    // plan takes a raw resource from the world.
    struct SourceNode
    {
        SourceNodeId Id;
        ResourceId Resource;
        // The planned extractor: its class path and its name.
        std::string Extractor;
        std::string ExtractorName;
        Purity PlannedPurity = Purity::Normal;
        double Machines = 0.0;
        // Items (or m³ of fluid) per minute.
        double Rate = 0.0;
    };

    // A Flowsheet as Field Architect describes it ("Describe a Flowsheet").
    struct FlowsheetDescription
    {
        FlowsheetId Id;
        std::string Name;
        std::vector<SourceNode> Sources;

        const SourceNode* FindSource(const SourceNodeId& source) const
        {
            for (const SourceNode& candidate : Sources)
            {
                if (candidate.Id == source)
                {
                    return &candidate;
                }
            }
            return nullptr;
        }
    };

    // What Field Architect said when asked to describe a Flowsheet.
    enum class DescribeStatus
    {
        Described,
        // Field Architect holds no such Flowsheet: it was deleted.
        Missing,
        // Field Architect is not installed, or cannot say yet.
        Unavailable,
    };

    // When a pinned node's purity is not the one the plan counts on, both mods say so.
    inline bool PurityDiffers(const Node& node, const SourceNode& source)
    {
        return node.Purity != source.PlannedPurity;
    }
}

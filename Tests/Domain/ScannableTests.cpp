#include "Domain/Scannable.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace FieldSurveyor::Domain;

namespace
{
    const ResourceId Iron{"/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"};
    const ResourceId Oil{"/Game/FactoryGame/Resource/RawResources/CrudeOil/Desc_LiquidOil.Desc_LiquidOil_C"};
    const ResourceId Water{"/Game/FactoryGame/Resource/RawResources/Water/Desc_Water.Desc_Water_C"};
    const ResourceId Nitrogen{"/Game/FactoryGame/Resource/RawResources/NitrogenGas/Desc_NitrogenGas.Desc_NitrogenGas_C"};
    const ResourceId Geyser{"/Game/FactoryGame/Resource/RawResources/Geyser/Desc_Geyser.Desc_Geyser_C"};

    Node NodeOf(const ResourceId& resource, NodeKind kind)
    {
        return Node{.Id = NodeId{resource.Value() + "-node"}, .Resource = resource, .Kind = kind};
    }

    const std::vector<Node> World{
        NodeOf(Iron, NodeKind::ResourceNode),
        NodeOf(Oil, NodeKind::ResourceNode),
        NodeOf(Water, NodeKind::ResourceWell),
        NodeOf(Nitrogen, NodeKind::ResourceWell),
        NodeOf(Geyser, NodeKind::Geyser),
    };
}

TEST_CASE("The player can sweep for what the Resource Scanner finds", "[Scannable]")
{
    CHECK(ScannableResources({Iron, Oil}, World, false, false) == ResourceSet{Iron, Oil});
}

TEST_CASE("Resource Wells become sweepable once a Resource Well Pressurizer can be built", "[Scannable]")
{
    CHECK(ScannableResources({Iron}, World, true, false) == ResourceSet{Iron, Water, Nitrogen});
}

TEST_CASE("Geysers become sweepable once a Geothermal Generator can be built", "[Scannable]")
{
    CHECK(ScannableResources({Iron}, World, false, true) == ResourceSet{Iron, Geyser});
}

TEST_CASE("Resources nowhere in the world are still sweepable when the scanner lists them", "[Scannable]")
{
    // A sweep for them finds nothing, as the scanner's would.
    CHECK(ScannableResources({Iron, ResourceId{"/Game/Mod/Desc_Unobtainium.Desc_Unobtainium_C"}}, {}, true, true).size() == 2);
}

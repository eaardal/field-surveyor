#include "Domain/Scannable.h"
#include "Domain/Research.h"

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
    const ResourceId BlueSlug{"/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal.Desc_Crystal_C"};
    const ResourceId PurpleSlug{"/Game/FactoryGame/Resource/Environment/Crystal/Desc_Crystal_mk3.Desc_Crystal_mk3_C"};
    const ResourceId Somersloop{"/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C"};
    const ResourceId MercerSphere{"/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C"};
    const ResourceId HardDrive{"/Game/FactoryGame/Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C"};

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

    const std::vector<Node> Finds{
        NodeOf(BlueSlug, NodeKind::PowerSlug),
        NodeOf(PurpleSlug, NodeKind::PowerSlug),
        NodeOf(Somersloop, NodeKind::Somersloop),
        NodeOf(MercerSphere, NodeKind::MercerSphere),
        NodeOf(HardDrive, NodeKind::CrashSite),
    };
}

TEST_CASE("The player can sweep for what the Resource Scanner finds", "[Scannable]")
{
    CHECK(ScannableResources({Iron, Oil}, World, false, false, {}) == ResourceSet{Iron, Oil});
}

TEST_CASE("Resource Wells become sweepable once a Resource Well Pressurizer can be built", "[Scannable]")
{
    CHECK(ScannableResources({Iron}, World, true, false, {}) == ResourceSet{Iron, Water, Nitrogen});
}

TEST_CASE("Geysers become sweepable once a Geothermal Generator can be built", "[Scannable]")
{
    CHECK(ScannableResources({Iron}, World, false, true, {}) == ResourceSet{Iron, Geyser});
}

TEST_CASE("Resources nowhere in the world are still sweepable when the scanner lists them", "[Scannable]")
{
    // A sweep for them finds nothing, as the scanner's would.
    CHECK(ScannableResources({Iron, ResourceId{"/Game/Mod/Desc_Unobtainium.Desc_Unobtainium_C"}}, {}, true, true, {}).size() == 2);
}

TEST_CASE("Finds are sweepable only once their research is done", "[Scannable]")
{
    CHECK(ScannableResources({Iron}, Finds, true, true, {}) == ResourceSet{Iron});
    CHECK(ScannableResources({Iron}, Finds, false, false, {Research::SlugSignatures})
          == ResourceSet{Iron, BlueSlug, PurpleSlug});
    CHECK(ScannableResources({}, Finds, false, false, {Research::CrashSiteTriangulation}) == ResourceSet{HardDrive});
    CHECK(ScannableResources({}, Finds, false, false, {Research::MercerResonance}) == ResourceSet{MercerSphere});
    CHECK(ScannableResources({}, Finds, false, false, {Research::SomersloopResonance}) == ResourceSet{Somersloop});
}

TEST_CASE("Research that finds nothing adds nothing to what can be swept for", "[Scannable]")
{
    CHECK(ScannableResources({Iron}, World, false, false, ResearchDone::Everything()) == ResourceSet{Iron});
}

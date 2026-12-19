#include "Domain/Sighting.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

namespace
{
    Node NodeAt(WorldPoint location)
    {
        return Node{.Id = NodeId{"Persistent_Level:PersistentLevel.BP_ResourceNode1"},
            .Resource = ResourceId{"/Script/FactoryGame.Desc_OreIron_C"}, .Location = location};
    }
}

TEST_CASE("A player sees a node within 50 m of it", "[Sighting]")
{
    CHECK(SightRangeCm == 5000.0);
    CHECK(IsInSight(NodeAt({1000.0, 1000.0}), {1000.0, 1000.0}));
    CHECK(IsInSight(NodeAt({1000.0, 1000.0}), {4000.0, 5000.0}));
    CHECK_FALSE(IsInSight(NodeAt({1000.0, 1000.0}), {4000.0, 5001.0}));
}

TEST_CASE("A player sees a Resource Well from near any of its satellites", "[Sighting]")
{
    Node well = NodeAt({0.0, 0.0});
    well.Kind = NodeKind::ResourceWell;
    well.Satellites = {WellSatellite{.Id = NodeId{"Sat1"}, .Location = {9000.0, 0.0}}};
    CHECK_FALSE(IsInSight(well, {-6000.0, 0.0}));
    CHECK(IsInSight(well, {13000.0, 0.0}));
    CHECK_FALSE(IsInSight(well, {14001.0, 0.0}));
}

TEST_CASE("Finds are never seen by walking past: they show through research", "[Sighting]")
{
    Node slug = NodeAt({1000.0, 1000.0});
    slug.Kind = NodeKind::PowerSlug;
    CHECK_FALSE(IsInSight(slug, {1000.0, 1000.0}));
    slug.Kind = NodeKind::CrashSite;
    CHECK_FALSE(IsInSight(slug, {1000.0, 1000.0}));
}

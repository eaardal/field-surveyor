#include "Domain/Research.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

TEST_CASE("No research is done at first", "[Research]")
{
    const ResearchDone none;
    for (const Research each : AllResearch)
    {
        CHECK_FALSE(none.Has(each));
    }
}

TEST_CASE("Research done is kept research by research", "[Research]")
{
    ResearchDone done;
    done.Add(Research::SlugSignatures);
    CHECK(done.Has(Research::SlugSignatures));
    CHECK_FALSE(done.Has(Research::MercerResonance));
    CHECK(done == ResearchDone{Research::SlugSignatures});
    CHECK(ResearchDone::Everything().Has(Research::RemoteSweep));
    CHECK(ResearchDone::Everything().Has(Research::EfficientUpkeep2));
}

TEST_CASE("Each kind of find needs its own research, and nodes need none of ours", "[Research]")
{
    CHECK(ResearchFor(NodeKind::PowerSlug) == Research::SlugSignatures);
    CHECK(ResearchFor(NodeKind::CrashSite) == Research::CrashSiteTriangulation);
    CHECK(ResearchFor(NodeKind::MercerSphere) == Research::MercerResonance);
    CHECK(ResearchFor(NodeKind::Somersloop) == Research::SomersloopResonance);
    CHECK_FALSE(ResearchFor(NodeKind::ResourceNode).has_value());
    CHECK_FALSE(ResearchFor(NodeKind::ResourceWell).has_value());
    CHECK_FALSE(ResearchFor(NodeKind::Geyser).has_value());
}

TEST_CASE("Slugs, Somersloops and Mercer Spheres are picked up; crash sites stay", "[Research]")
{
    CHECK(IsFind(NodeKind::PowerSlug));
    CHECK(IsFind(NodeKind::CrashSite));
    CHECK_FALSE(IsFind(NodeKind::ResourceWell));
    CHECK(IsPickup(NodeKind::Somersloop));
    CHECK(IsPickup(NodeKind::MercerSphere));
    CHECK(IsPickup(NodeKind::PowerSlug));
    CHECK_FALSE(IsPickup(NodeKind::CrashSite));
    CHECK_FALSE(IsPickup(NodeKind::Geyser));
}

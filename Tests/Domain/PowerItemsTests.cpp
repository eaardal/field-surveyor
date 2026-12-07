#include "Domain/PowerItems.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

// The items an earlier version kept in a station, handed back from its screen.

TEST_CASE("Power item counts count each kind of item", "[PowerItems]")
{
    const PowerItemCounts contents{.BlueSlugs = 4, .PowerShards = 3, .YellowSlugs = 2, .PurpleSlugs = 1};
    CHECK(contents.CountOf(PowerItem::BlueSlug) == 4);
    CHECK(contents.CountOf(PowerItem::PowerShard) == 3);
    CHECK(contents.CountOf(PowerItem::YellowSlug) == 2);
    CHECK(contents.CountOf(PowerItem::PurpleSlug) == 1);
    CHECK(contents.Total() == 10);
}

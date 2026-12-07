#include "Domain/PowerItems.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

TEST_CASE("A sweep spends the least valuable power item first", "[PowerItems]")
{
    // Blue Power Slug, then Power Shard, then Yellow, then Purple.
    CHECK(NextPowerItemToSpend({.BlueSlugs = 1, .PowerShards = 1, .YellowSlugs = 1, .PurpleSlugs = 1}) == PowerItem::BlueSlug);
    CHECK(NextPowerItemToSpend({.PowerShards = 2, .YellowSlugs = 1, .PurpleSlugs = 1}) == PowerItem::PowerShard);
    CHECK(NextPowerItemToSpend({.YellowSlugs = 3, .PurpleSlugs = 1}) == PowerItem::YellowSlug);
    CHECK(NextPowerItemToSpend({.PurpleSlugs = 1}) == PowerItem::PurpleSlug);
}

TEST_CASE("A purse without power items has nothing to spend", "[PowerItems]")
{
    CHECK_FALSE(NextPowerItemToSpend({}).has_value());
}

TEST_CASE("Power item counts count each kind of item", "[PowerItems]")
{
    const PowerItemCounts contents{.BlueSlugs = 4, .PowerShards = 3, .YellowSlugs = 2, .PurpleSlugs = 1};
    CHECK(contents.CountOf(PowerItem::BlueSlug) == 4);
    CHECK(contents.CountOf(PowerItem::PowerShard) == 3);
    CHECK(contents.CountOf(PowerItem::YellowSlug) == 2);
    CHECK(contents.CountOf(PowerItem::PurpleSlug) == 1);
    CHECK(contents.Total() == 10);
}

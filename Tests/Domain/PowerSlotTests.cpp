#include "Domain/PowerSlot.h"

#include <catch2/catch_test_macros.hpp>

using namespace FieldSurveyor::Domain;

TEST_CASE("A sweep spends the least valuable power item first", "[PowerSlot]")
{
    // Blue Power Slug, then Power Shard, then Yellow, then Purple.
    CHECK(NextPowerItemToSpend({.BlueSlugs = 1, .PowerShards = 1, .YellowSlugs = 1, .PurpleSlugs = 1}) == PowerItem::BlueSlug);
    CHECK(NextPowerItemToSpend({.PowerShards = 2, .YellowSlugs = 1, .PurpleSlugs = 1}) == PowerItem::PowerShard);
    CHECK(NextPowerItemToSpend({.YellowSlugs = 3, .PurpleSlugs = 1}) == PowerItem::YellowSlug);
    CHECK(NextPowerItemToSpend({.PurpleSlugs = 1}) == PowerItem::PurpleSlug);
}

TEST_CASE("An empty Power slot has nothing to spend", "[PowerSlot]")
{
    CHECK_FALSE(NextPowerItemToSpend({}).has_value());
}

TEST_CASE("Power slot contents count each kind of item", "[PowerSlot]")
{
    const PowerSlotContents contents{.BlueSlugs = 4, .PowerShards = 3, .YellowSlugs = 2, .PurpleSlugs = 1};
    CHECK(contents.CountOf(PowerItem::BlueSlug) == 4);
    CHECK(contents.CountOf(PowerItem::PowerShard) == 3);
    CHECK(contents.CountOf(PowerItem::YellowSlug) == 2);
    CHECK(contents.CountOf(PowerItem::PurpleSlug) == 1);
    CHECK(contents.Total() == 10);
}

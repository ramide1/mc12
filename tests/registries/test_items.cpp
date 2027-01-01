#include "mc125/registries/items.h"

#include <gtest/gtest.h>

namespace {

using namespace mc125::registries;

TEST(RegistriesItemsTest, ContainsAll141VanillaItemsAndKeyMetadata) {
    EXPECT_EQ(vanilla_item_count(), 141U);

    EXPECT_TRUE(is_valid_vanilla_item_id(256));
    EXPECT_TRUE(is_valid_vanilla_item_id(358));  // map
    EXPECT_TRUE(is_valid_vanilla_item_id(359));  // shears
    EXPECT_TRUE(is_valid_vanilla_item_id(373));  // potion
    EXPECT_TRUE(is_valid_vanilla_item_id(385));  // fire charge
    EXPECT_TRUE(is_valid_vanilla_item_id(2256)); // record 13
    EXPECT_TRUE(is_valid_vanilla_item_id(2266)); // record 11

    EXPECT_FALSE(is_valid_vanilla_item_id(255));
    EXPECT_FALSE(is_valid_vanilla_item_id(386));
    EXPECT_FALSE(is_valid_vanilla_item_id(2267));

    const auto& bow = get_item_info(261);
    EXPECT_EQ(bow.name, "bow");
    EXPECT_EQ(bow.max_stack_size, 1U);
    EXPECT_EQ(bow.max_damage, 384);
    EXPECT_TRUE(bow.is_damageable());

    const auto& dpick = get_item_info(278);
    EXPECT_EQ(dpick.max_damage, 1561);
    EXPECT_EQ(dpick.category, item_category::tool);

    const auto& bucket = get_item_info(325);
    EXPECT_EQ(bucket.max_stack_size, 16U);
    EXPECT_FALSE(bucket.is_damageable());

    const auto& rec11 = get_item_info(2266);
    EXPECT_EQ(rec11.category, item_category::record);
    EXPECT_EQ(rec11.max_stack_size, 1U);
}

}  // namespace

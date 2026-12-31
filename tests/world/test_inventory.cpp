#include "mc125/world/inventory.h"

#include <gtest/gtest.h>

namespace {

TEST(InventoryTest, AddsStacksSelectsAndConsumes) {
    mc125::world::hotbar hb;
    EXPECT_TRUE(hb.selected().empty());

    ASSERT_TRUE(hb.add_item(4, 3));  // 3 cobblestone
    EXPECT_EQ(hb.selected().item_id, 4);
    EXPECT_EQ(hb.selected().count, 3U);

    ASSERT_TRUE(hb.add_item(4, 62));  // fills slot 0 to 64, spills 1 to slot 1
    EXPECT_EQ(hb.at(0).count, 64U);
    EXPECT_EQ(hb.at(1).item_id, 4);
    EXPECT_EQ(hb.at(1).count, 1U);

    hb.scroll(1);
    EXPECT_EQ(hb.selected_index(), 1U);
    ASSERT_TRUE(hb.consume_selected());
    EXPECT_TRUE(hb.selected().empty());
}

}  // namespace

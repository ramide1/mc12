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


TEST(InventoryTest, PlayerInventoryClickSplitAndMerge) {
    mc125::world::player_inventory inv;
    inv.set_slot(0, {4, 10, 0});
    inv.click_slot(0, true);  // right-click takes half (5)
    EXPECT_EQ(inv.cursor().item_id, 4);
    EXPECT_EQ(inv.cursor().count, 5U);
    EXPECT_EQ(inv.at(0).count, 5U);

    inv.click_slot(1, true);  // place 1 into empty slot 1
    EXPECT_EQ(inv.at(1).item_id, 4);
    EXPECT_EQ(inv.at(1).count, 1U);
    EXPECT_EQ(inv.cursor().count, 4U);

    inv.click_slot(0, false);  // left-click merges remaining 4 into slot 0
    EXPECT_TRUE(inv.cursor().empty());
    EXPECT_EQ(inv.at(0).count, 9U);
}

}  // namespace

TEST(InventoryTest, RespectsVanillaMaxStackSizesFromItemRegistry) {
    mc125::world::hotbar hb;
    // Bow (261): max_stack_size = 1 -> adding 2 occupies 2 separate slots
    EXPECT_TRUE(hb.add_item(261, 2));
    EXPECT_EQ(hb.at(0).item_id, 261);
    EXPECT_EQ(hb.at(0).count, 1U);
    EXPECT_EQ(hb.at(1).item_id, 261);
    EXPECT_EQ(hb.at(1).count, 1U);

    // Bucket (325): max_stack_size = 16 -> adding 20 splits into 16 + 4
    EXPECT_TRUE(hb.add_item(325, 20));
    EXPECT_EQ(hb.at(2).item_id, 325);
    EXPECT_EQ(hb.at(2).count, 16U);
    EXPECT_EQ(hb.at(3).item_id, 325);
    EXPECT_EQ(hb.at(3).count, 4U);
}

TEST(InventoryTest, SupportsShiftClickArmorSlotsAndDefensePoints) {
    mc125::world::player_inventory inv;
    inv.set_slot(0U, mc125::world::item_stack{1, 32, 0});
    inv.shift_click_slot(0U);
    EXPECT_TRUE(inv.at(0U).empty());
    EXPECT_EQ(inv.at(27U).item_id, 1);
    EXPECT_EQ(inv.at(27U).count, 32U);

    // Shift-click back from hotbar to main inventory.
    inv.shift_click_slot(27U);
    EXPECT_TRUE(inv.at(27U).empty());
    EXPECT_EQ(inv.at(0U).item_id, 1);

    // Equip diamond chestplate (311) into armor slot 1.
    EXPECT_TRUE(mc125::world::is_armor_item_for_slot(311, 1U));
    EXPECT_FALSE(mc125::world::is_armor_item_for_slot(311, 0U));
    inv.set_slot(1U, mc125::world::item_stack{311, 1, 0});
    inv.click_slot(1U, false);
    inv.click_armor_slot(1U);
    EXPECT_EQ(inv.total_armor_points(), 8);
}

#include "mc125/world/tools.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(ToolsTest, DurabilityAndMiningSpeedMatchVanillaTiers) {
    EXPECT_EQ(tool_max_durability(270), 59);    // wood pickaxe
    EXPECT_EQ(tool_max_durability(274), 131);   // stone pickaxe
    EXPECT_EQ(tool_max_durability(257), 250);   // iron pickaxe
    EXPECT_EQ(tool_max_durability(278), 1561);  // diamond pickaxe
    EXPECT_EQ(tool_max_durability(285), 32);    // gold pickaxe

    EXPECT_FLOAT_EQ(tool_mining_speed(278, 1U), 8.0F);   // diamond pick on stone
    EXPECT_FLOAT_EQ(tool_mining_speed(285, 1U), 12.0F);  // gold pick on stone
    EXPECT_FLOAT_EQ(tool_mining_speed(278, 17U), 1.0F);  // diamond pick on log

    item_stack gold_pick{285, 1, 31};
    EXPECT_FALSE(apply_tool_damage(gold_pick, 1));
    EXPECT_EQ(gold_pick.damage, 32);
    EXPECT_TRUE(apply_tool_damage(gold_pick, 1));
    EXPECT_TRUE(gold_pick.empty());
}

TEST(ToolsTest, ComputesHardnessHarvestabilityAndBreakDuration) {
    EXPECT_LT(block_hardness(7U), 0.0F);        // bedrock unbreakable
    EXPECT_FLOAT_EQ(block_hardness(50U), 0.0F); // torch instant
    EXPECT_FLOAT_EQ(block_hardness(49U), 50.0F); // obsidian

    EXPECT_FALSE(can_tool_harvest_block(0, 1U));     // hand cannot harvest stone
    EXPECT_TRUE(can_tool_harvest_block(270, 1U));    // wooden pick can harvest stone
    EXPECT_FALSE(can_tool_harvest_block(257, 49U));  // iron pick cannot harvest obsidian
    EXPECT_TRUE(can_tool_harvest_block(278, 49U));   // diamond pick can harvest obsidian

    EXPECT_LT(mining_break_seconds(7U, 278), 0.0F);
    EXPECT_FLOAT_EQ(mining_break_seconds(50U, 0), 0.0F);
    EXPECT_LT(mining_break_seconds(1U, 278), mining_break_seconds(1U, 0));
    EXPECT_EQ(mining_crack_stage(0.0F), -1);
    EXPECT_EQ(mining_crack_stage(0.5F), 5);
    EXPECT_EQ(mining_crack_stage(1.0F), 9);
}

TEST(ToolsTest, AppliesEfficiencyEnchantmentToBreakDuration) {
    const float base_s = mining_break_seconds(1U, 278, 0);
    const float eff5_s = mining_break_seconds(1U, 278, 5);
    EXPECT_LT(eff5_s, base_s);
}

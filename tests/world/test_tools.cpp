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

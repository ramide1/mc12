#include "mc125/world/crafting.h"

#include <gtest/gtest.h>

namespace {

using mc125::world::crafting_grid;
using mc125::world::match_crafting_recipe;

TEST(CraftingTest, MatchesEssentialVanillaRecipes) {
    // 1 oak log anywhere in 2x2 -> 4 planks
    crafting_grid g2(2, 2);
    g2.set(1, 1, 17);
    const auto planks = match_crafting_recipe(g2);
    ASSERT_TRUE(planks.has_value());
    EXPECT_EQ(planks->item_id, 5);
    EXPECT_EQ(planks->count, 4);

    // 4 planks -> crafting table (58)
    g2 = crafting_grid(2, 2);
    g2.set(0, 0, 5); g2.set(1, 0, 5);
    g2.set(0, 1, 5); g2.set(1, 1, 5);
    const auto table = match_crafting_recipe(g2);
    ASSERT_TRUE(table.has_value());
    EXPECT_EQ(table->item_id, 58);
    EXPECT_EQ(table->count, 1);

    // Coal over stick in 3x3 -> 4 torches
    crafting_grid g3(3, 3);
    g3.set(2, 0, 263);
    g3.set(2, 1, 280);
    const auto torch = match_crafting_recipe(g3);
    ASSERT_TRUE(torch.has_value());
    EXPECT_EQ(torch->item_id, 50);
    EXPECT_EQ(torch->count, 4);

    // Stone pickaxe in 3x3
    g3 = crafting_grid(3, 3);
    g3.set(0, 0, 4); g3.set(1, 0, 4); g3.set(2, 0, 4);
    g3.set(1, 1, 280);
    g3.set(1, 2, 280);
    const auto pick = match_crafting_recipe(g3);
    ASSERT_TRUE(pick.has_value());
    EXPECT_EQ(pick->item_id, 274);
    EXPECT_EQ(pick->count, 1);

    // Invalid pattern -> nullopt
    g2 = crafting_grid(2, 2);
    g2.set(0, 0, 4);
    g2.set(1, 1, 17);
    EXPECT_FALSE(match_crafting_recipe(g2).has_value());
}

}  // namespace

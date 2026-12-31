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

TEST(CraftingTest, MatchesArmorAndSmeltingRecipes) {
    // Iron chestplate
    crafting_grid g3(3, 3);
    g3.set(0, 0, 265); g3.set(2, 0, 265);
    g3.set(0, 1, 265); g3.set(1, 1, 265); g3.set(2, 1, 265);
    g3.set(0, 2, 265); g3.set(1, 2, 265); g3.set(2, 2, 265);
    const auto chest = match_crafting_recipe(g3);
    ASSERT_TRUE(chest.has_value());
    EXPECT_EQ(chest->item_id, 307);

    const auto glass = mc125::world::match_smelting_recipe(12);
    ASSERT_TRUE(glass.has_value());
    EXPECT_EQ(glass->item_id, 20);

    const auto charcoal = mc125::world::match_smelting_recipe(17);
    ASSERT_TRUE(charcoal.has_value());
    EXPECT_EQ(charcoal->item_id, 263);
    EXPECT_EQ(charcoal->damage, 1);

    EXPECT_FALSE(mc125::world::match_smelting_recipe(7).has_value());
}

}  // namespace

TEST(CraftingTest, MatchesV2ShapedShapelessAndSmeltingRecipes) {
    using namespace mc125::world;
    crafting_grid g2(2, 2);
    g2.set(0, 0, 265);
    g2.set(1, 0, 318);
    const auto flint = match_crafting_recipe(g2);
    ASSERT_TRUE(flint.has_value());
    EXPECT_EQ(flint->item_id, 259);

    g2.set(0, 0, 369);
    g2.set(1, 0, -1);
    const auto powder = match_crafting_recipe(g2);
    ASSERT_TRUE(powder.has_value());
    EXPECT_EQ(powder->item_id, 377);
    EXPECT_EQ(powder->count, 2);

    const auto brick = match_smelting_recipe(337);
    ASSERT_TRUE(brick.has_value());
    EXPECT_EQ(brick->item_id, 336);
}

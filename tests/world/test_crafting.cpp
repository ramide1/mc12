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

TEST(CraftingTest, MatchesExpandedVanilla125Recipes) {
    // Redstone lamp (123): 4 redstone (331) around glowstone (89)
    crafting_grid g3(3, 3);
    g3.set(1, 0, 331);
    g3.set(0, 1, 331);
    g3.set(1, 1, 89);
    g3.set(2, 1, 331);
    g3.set(1, 2, 331);
    const auto lamp = match_crafting_recipe(g3);
    ASSERT_TRUE(lamp.has_value());
    EXPECT_EQ(lamp->item_id, 123);
    EXPECT_EQ(lamp->count, 1);

    // Powered rail (27): gold + stick + redstone
    crafting_grid rail(3, 3);
    rail.set(0, 0, 266); rail.set(2, 0, 266);
    rail.set(0, 1, 266); rail.set(1, 1, 280); rail.set(2, 1, 266);
    rail.set(0, 2, 266); rail.set(1, 2, 331); rail.set(2, 2, 266);
    const auto prail = match_crafting_recipe(rail);
    ASSERT_TRUE(prail.has_value());
    EXPECT_EQ(prail->item_id, 27);
    EXPECT_EQ(prail->count, 6);

    // Diamond boots (313)
    crafting_grid boots(3, 3);
    boots.set(0, 1, 264); boots.set(2, 1, 264);
    boots.set(0, 2, 264); boots.set(2, 2, 264);
    const auto dboots = match_crafting_recipe(boots);
    ASSERT_TRUE(dboots.has_value());
    EXPECT_EQ(dboots->item_id, 313);

    // Bread (297)
    crafting_grid bread_grid(3, 3);
    bread_grid.set(0, 0, 296); bread_grid.set(1, 0, 296); bread_grid.set(2, 0, 296);
    const auto bread = match_crafting_recipe(bread_grid);
    ASSERT_TRUE(bread.has_value());
    EXPECT_EQ(bread->item_id, 297);

    // Shapeless: 3-item fermented spider eye (376) and fire charge (385)
    crafting_grid fse(2, 2);
    fse.set(0, 0, 353); fse.set(1, 0, 375); fse.set(0, 1, 39);
    const auto fse_res = match_crafting_recipe(fse);
    ASSERT_TRUE(fse_res.has_value());
    EXPECT_EQ(fse_res->item_id, 376);

    crafting_grid fc(2, 2);
    fc.set(0, 0, 377); fc.set(1, 0, 263); fc.set(1, 1, 289);
    const auto fc_res = match_crafting_recipe(fc);
    ASSERT_TRUE(fc_res.has_value());
    EXPECT_EQ(fc_res->item_id, 385);
    EXPECT_EQ(fc_res->count, 3);

    // Shapeless uncrafting: iron block (42) -> 9 iron ingots (265)
    crafting_grid uncraft(2, 2);
    uncraft.set(0, 0, 42);
    const auto ingots = match_crafting_recipe(uncraft);
    ASSERT_TRUE(ingots.has_value());
    EXPECT_EQ(ingots->item_id, 265);
    EXPECT_EQ(ingots->count, 9);
}

TEST(CraftingTest, MatchesDyesWoolAndMetadataSlabs) {
    using namespace mc125::world;
    // 16 wool colors from dye metadata
    for (std::int16_t m = 0; m <= 15; ++m) {
        const auto w = dye_wool_result(m);
        ASSERT_TRUE(w.has_value());
        EXPECT_EQ(w->item_id, 35);
        EXPECT_EQ(w->damage, 15 - m);
    }
    EXPECT_FALSE(dye_wool_result(16).has_value());

    // Combined dyes
    const auto orange = combine_dye_recipes(1, 11);
    ASSERT_TRUE(orange.has_value());
    EXPECT_EQ(orange->damage, 14);
    EXPECT_EQ(orange->count, 2);

    const auto magenta = combine_dye_recipes(9, 5);
    ASSERT_TRUE(magenta.has_value());
    EXPECT_EQ(magenta->damage, 13);

    // Wool from string (2x2)
    crafting_grid str2(2, 2);
    str2.set(0, 0, 287); str2.set(1, 0, 287);
    str2.set(0, 1, 287); str2.set(1, 1, 287);
    const auto wool = match_crafting_recipe(str2);
    ASSERT_TRUE(wool.has_value());
    EXPECT_EQ(wool->item_id, 35);

    // Mushroom stew (shapeless 3)
    crafting_grid stew(2, 2);
    stew.set(0, 0, 281); stew.set(1, 0, 39); stew.set(0, 1, 40);
    const auto stew_res = match_crafting_recipe(stew);
    ASSERT_TRUE(stew_res.has_value());
    EXPECT_EQ(stew_res->item_id, 282);

    // Sandstone slab (44:1)
    crafting_grid slab(3, 3);
    slab.set(0, 0, 24); slab.set(1, 0, 24); slab.set(2, 0, 24);
    const auto slab_res = match_crafting_recipe(slab);
    ASSERT_TRUE(slab_res.has_value());
    EXPECT_EQ(slab_res->item_id, 44);
    EXPECT_EQ(slab_res->count, 6);
    EXPECT_EQ(slab_res->damage, 1);
}

TEST(CraftingTest, MatchesSmoothSandstoneAndLapisBlockUnpack) {
    using namespace mc125::world;
    crafting_grid g2(2, 2);
    g2.cells = {24, 24, 24, 24};
    auto r = match_crafting_recipe(g2);
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->item_id, 24);
    EXPECT_EQ(r->count, 4);
    EXPECT_EQ(r->damage, 2);

    crafting_grid g1(2, 2);
    g1.cells = {22, -1, -1, -1};
    auto lapis = match_crafting_recipe(g1);
    ASSERT_TRUE(lapis.has_value());
    EXPECT_EQ(lapis->item_id, 351);
    EXPECT_EQ(lapis->count, 9);
    EXPECT_EQ(lapis->damage, 4);
}

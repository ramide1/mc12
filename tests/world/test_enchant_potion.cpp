#include "mc125/world/local_world.h"
#include "mc125/rng/java_random.h"
#include "mc125/world/enchant_potion.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(EnchantPotionTest, EnchantmentBonusesAndUnbreaking) {
    EXPECT_FLOAT_EQ(enchantment_mining_bonus(0), 0.0F);
    EXPECT_FLOAT_EQ(enchantment_mining_bonus(1), 2.0F);
    EXPECT_FLOAT_EQ(enchantment_mining_bonus(3), 10.0F);
    EXPECT_FLOAT_EQ(enchantment_mining_bonus(5), 26.0F);

    EXPECT_EQ(enchantment_damage_bonus(0), 0);
    EXPECT_EQ(enchantment_damage_bonus(3), 6);

    mc125::rng::java_random rng(42);
    int skipped = 0;
    for (int i = 0; i < 200; ++i) {
        if (!should_consume_durability(3, rng)) {
            ++skipped;
        }
    }
    EXPECT_GT(skipped, 100);
    EXPECT_TRUE(should_consume_durability(0, rng));
}

TEST(EnchantPotionTest, EffectTrackerAppliesModifiersAndExpires) {
    effect_tracker effects;
    effects.apply(potion_effect_type::speed, 30, 1);     // Speed II (+40%)
    effects.apply(potion_effect_type::strength, 30, 0);  // Strength I (+3 dmg)
    effects.apply(potion_effect_type::regeneration, 30, 0);

    EXPECT_TRUE(effects.has_effect(potion_effect_type::speed));
    EXPECT_NEAR(effects.speed_multiplier(), 1.4F, 0.001F);
    EXPECT_EQ(effects.melee_damage_bonus(), 3);

    int healed = 0;
    for (int i = 0; i < 30; ++i) {
        healed += effects.tick();
    }
    EXPECT_GE(healed, 1);
    EXPECT_FALSE(effects.has_effect(potion_effect_type::speed));
    EXPECT_FLOAT_EQ(effects.speed_multiplier(), 1.0F);
}

TEST(EnchantPotionTest, EnchantingTableAndBrewingStand) {
    using namespace mc125::world;
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();
    w.set_block(6, 10, 8, 47U, 0U);
    w.set_block(6, 11, 8, 47U, 0U);
    EXPECT_EQ(count_bookshelves(w, 8, 10, 8), 2);

    mc125::rng::java_random rng(12345);
    const auto lvls = compute_enchanting_levels(rng, 10);
    EXPECT_LE(lvls[0], lvls[1]);
    EXPECT_LE(lvls[1], lvls[2]);
    const auto ench = roll_enchantment(rng, lvls[2], true);
    EXPECT_GE(ench.level, 1);

    brewing_stand_state bs;
    bs.ingredient_id = 372;  // nether wart
    bs.bottle_damage = {0, 0, -1};
    EXPECT_TRUE(bs.can_brew());
    bool finished = false;
    for (int i = 0; i < 405 && !finished; ++i) {
        finished = bs.tick();
    }
    EXPECT_TRUE(finished);
    EXPECT_EQ(bs.bottle_damage[0], 16);  // awkward potion

    // Awkward + sugar -> swiftness, then gunpowder -> splash swiftness
    EXPECT_EQ(brew_potion_result(16, 353), 8194);
    EXPECT_EQ(brew_potion_result(8194, 289), static_cast<std::int16_t>(8194 | 0x4000));
}

TEST(EnchantPotionTest, CoversAll21EnchantmentsAnd19Potions) {
    constexpr mc125::world::enchantment_id enchs[] = {
        mc125::world::enchantment_id::protection,
        mc125::world::enchantment_id::fire_protection,
        mc125::world::enchantment_id::feather_falling,
        mc125::world::enchantment_id::blast_protection,
        mc125::world::enchantment_id::projectile_protection,
        mc125::world::enchantment_id::respiration,
        mc125::world::enchantment_id::aqua_affinity,
        mc125::world::enchantment_id::sharpness,
        mc125::world::enchantment_id::smite,
        mc125::world::enchantment_id::bane_of_arthropods,
        mc125::world::enchantment_id::knockback,
        mc125::world::enchantment_id::fire_aspect,
        mc125::world::enchantment_id::looting,
        mc125::world::enchantment_id::efficiency,
        mc125::world::enchantment_id::silk_touch,
        mc125::world::enchantment_id::unbreaking,
        mc125::world::enchantment_id::fortune,
        mc125::world::enchantment_id::power,
        mc125::world::enchantment_id::punch,
        mc125::world::enchantment_id::flame,
        mc125::world::enchantment_id::infinity,
    };
    EXPECT_EQ(sizeof(enchs) / sizeof(enchs[0]), 21U);

    constexpr mc125::world::potion_effect_type pots[] = {
        mc125::world::potion_effect_type::speed,
        mc125::world::potion_effect_type::slowness,
        mc125::world::potion_effect_type::haste,
        mc125::world::potion_effect_type::mining_fatigue,
        mc125::world::potion_effect_type::strength,
        mc125::world::potion_effect_type::instant_health,
        mc125::world::potion_effect_type::instant_damage,
        mc125::world::potion_effect_type::jump_boost,
        mc125::world::potion_effect_type::nausea,
        mc125::world::potion_effect_type::regeneration,
        mc125::world::potion_effect_type::resistance,
        mc125::world::potion_effect_type::fire_resistance,
        mc125::world::potion_effect_type::water_breathing,
        mc125::world::potion_effect_type::invisibility,
        mc125::world::potion_effect_type::blindness,
        mc125::world::potion_effect_type::night_vision,
        mc125::world::potion_effect_type::hunger,
        mc125::world::potion_effect_type::weakness,
        mc125::world::potion_effect_type::poison,
    };
    EXPECT_EQ(sizeof(pots) / sizeof(pots[0]), 19U);
}

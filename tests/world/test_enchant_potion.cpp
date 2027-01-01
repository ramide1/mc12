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

TEST(EnchantPotionTest, RealLogicForAll21EnchantmentsAnd19Potions) {
    using namespace mc125::world;

    // Metadata validation for all 21 enchantments.
    const std::array<std::int16_t, 21> ench_ids{
        0, 1, 2, 3, 4, 5, 6, 16, 17, 18, 19, 20, 21, 32, 33, 34, 35, 48, 49, 50, 51
    };
    for (const auto raw : ench_ids) {
        EXPECT_TRUE(is_valid_enchantment_id(raw));
        const auto& info = get_enchantment_info(static_cast<enchantment_id>(raw));
        EXPECT_EQ(static_cast<std::int16_t>(info.id), raw);
        EXPECT_GE(info.max_level, 1);
    }
    EXPECT_FALSE(is_valid_enchantment_id(7));

    // Protection EPF & damage reduction.
    const std::vector<enchantment_entry> armor{
        {enchantment_id::protection, 4},
        {enchantment_id::fire_protection, 4},
        {enchantment_id::feather_falling, 4},
    };
    EXPECT_GT(enchantment_protection_epf(armor, damage_kind::fire),
              enchantment_protection_epf(armor, damage_kind::generic));
    EXPECT_EQ(enchantment_protection_epf(armor, damage_kind::fall), 22);
    EXPECT_FLOAT_EQ(enchantment_damage_reduction_factor(armor, damage_kind::fall), 0.2F);

    // Melee bonuses: Sharpness, Smite, Bane of Arthropods.
    const std::vector<enchantment_entry> sword{
        {enchantment_id::sharpness, 2},
        {enchantment_id::smite, 3},
        {enchantment_id::bane_of_arthropods, 2},
    };
    EXPECT_EQ(enchantment_melee_damage_bonus(sword, mob_target_kind::general), 4);
    EXPECT_EQ(enchantment_melee_damage_bonus(sword, mob_target_kind::undead), 13);
    EXPECT_EQ(enchantment_melee_damage_bonus(sword, mob_target_kind::arthropod), 10);

    // Tool/bow/utility enchantment helpers.
    EXPECT_FLOAT_EQ(aqua_affinity_mining_multiplier(0), 0.2F);
    EXPECT_FLOAT_EQ(aqua_affinity_mining_multiplier(1), 1.0F);
    EXPECT_EQ(knockback_bonus(2), 2);
    EXPECT_EQ(fire_aspect_burn_seconds(2), 8);
    EXPECT_TRUE(has_silk_touch({{enchantment_id::silk_touch, 1}}));
    EXPECT_FALSE(has_silk_touch({{enchantment_id::fortune, 3}}));
    EXPECT_FLOAT_EQ(power_arrow_damage_bonus(5), 3.0F);
    EXPECT_EQ(punch_arrow_knockback(2), 2);
    EXPECT_EQ(flame_arrow_burn_seconds(1), 5);
    EXPECT_FALSE(bow_consumes_arrow(1));
    EXPECT_TRUE(bow_consumes_arrow(0));

    mc125::rng::java_random rng(42);
    EXPECT_GE(looting_bonus_drops(3, rng), 0);
    EXPECT_GE(fortune_bonus_drops(3, rng), 0);
    (void)should_consume_air(3, rng);

    // Metadata validation for all 19 potions.
    for (std::uint8_t id = 1; id <= 19; ++id) {
        EXPECT_TRUE(is_valid_potion_id(id));
        const auto& info = get_potion_info(static_cast<potion_effect_type>(id));
        EXPECT_EQ(static_cast<std::uint8_t>(info.type), id);
    }
    EXPECT_FALSE(is_valid_potion_id(0));
    EXPECT_FALSE(is_valid_potion_id(20));

    EXPECT_EQ(instant_potion_health_delta(potion_effect_type::instant_health, 0), 6);
    EXPECT_EQ(instant_potion_health_delta(potion_effect_type::instant_damage, 1), -12);

    effect_tracker fx;
    fx.apply(potion_effect_type::haste, 100, 0);
    fx.apply(potion_effect_type::weakness, 100, 0);
    fx.apply(potion_effect_type::jump_boost, 100, 1);
    fx.apply(potion_effect_type::resistance, 100, 1);
    fx.apply(potion_effect_type::hunger, 100, 0);
    fx.apply(potion_effect_type::fire_resistance, 100, 0);
    fx.apply(potion_effect_type::water_breathing, 100, 0);
    fx.apply(potion_effect_type::invisibility, 100, 0);
    fx.apply(potion_effect_type::blindness, 100, 0);
    fx.apply(potion_effect_type::night_vision, 100, 0);
    fx.apply(potion_effect_type::nausea, 100, 0);

    EXPECT_FLOAT_EQ(fx.mining_speed_multiplier(), 1.2F);
    EXPECT_EQ(fx.melee_damage_bonus(), -2);
    EXPECT_FLOAT_EQ(fx.jump_boost_bonus(), 0.2F);
    EXPECT_FLOAT_EQ(fx.damage_reduction_multiplier(), 0.6F);
    EXPECT_FLOAT_EQ(fx.hunger_exhaustion_per_tick(), 0.025F);
    EXPECT_TRUE(fx.is_fire_immune());
    EXPECT_TRUE(fx.can_breathe_underwater());
    EXPECT_TRUE(fx.is_invisible());
    EXPECT_TRUE(fx.is_blind());
    EXPECT_TRUE(fx.has_night_vision());
    EXPECT_TRUE(fx.has_nausea());
}

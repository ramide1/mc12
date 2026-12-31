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

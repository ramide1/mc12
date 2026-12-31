#include "mc125/world/player_vitals.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(PlayerVitalsTest, FallDamageFollowsVanillaFormulaAndRespawns) {
    player_vitals v;
    EXPECT_EQ(v.update_fall(-3.0, true), 0);  // 3 blocks safe
    EXPECT_EQ(v.health, 20);

    EXPECT_EQ(v.update_fall(-6.0, false), 0);
    EXPECT_EQ(v.update_fall(-2.0, true), 5);  // floor(8.0 - 3.0) = 5
    EXPECT_EQ(v.health, 15);

    // Hurt cooldown blocks immediate second hit.
    EXPECT_FALSE(v.apply_damage(4));
    for (int i = 0; i < player_vitals::hurt_cooldown_ticks; ++i) {
        v.tick();
    }
    EXPECT_TRUE(v.apply_damage(15));
    EXPECT_TRUE(v.is_dead());

    v.respawn();
    EXPECT_FALSE(v.is_dead());
    EXPECT_EQ(v.health, 20);
    EXPECT_EQ(v.food, 20);
    EXPECT_EQ(v.air_ticks, player_vitals::max_air_ticks);
}

TEST(PlayerVitalsTest, DrowningDealsTwoDamageAfterAirDepletes) {
    player_vitals v;
    std::int16_t dmg = 0;
    for (int i = 0; i <= player_vitals::max_air_ticks; ++i) {
        dmg = static_cast<std::int16_t>(dmg + v.update_air(true));
        v.tick();
    }
    EXPECT_EQ(dmg, 2);
    EXPECT_EQ(v.health, 18);
    EXPECT_EQ(v.update_air(false), 0);
    EXPECT_EQ(v.air_ticks, player_vitals::max_air_ticks);
}

TEST(PlayerVitalsTest, ExhaustionDrainsFoodEatingRestoresAndRegenerates) {
    player_vitals v;
    v.saturation = 0.0F;
    v.add_exhaustion(12.0F);  // drains 3 food
    EXPECT_EQ(v.food, 17);

    v.health = 18;
    v.eat_food(4, 0.6F);  // food -> 20
    EXPECT_EQ(v.food, 20);
    for (int i = 0; i < 80; ++i) {
        v.tick();
    }
    EXPECT_EQ(v.health, 19);
}

TEST(PlayerVitalsTest, ArmorReducesIncomingDamage) {
    // Full diamond armor: 3 + 8 + 6 + 3 = 20 defense points (80% reduction)
    const int full_diamond = armor_defense_points(310) + armor_defense_points(311) +
                             armor_defense_points(312) + armor_defense_points(313);
    EXPECT_EQ(full_diamond, 20);
    EXPECT_EQ(compute_armor_damage(10, full_diamond), 2);
    EXPECT_EQ(compute_armor_damage(10, 0), 10);

    player_vitals v;
    EXPECT_TRUE(v.apply_armor_damage(10, full_diamond));
    EXPECT_EQ(v.health, 18);
}

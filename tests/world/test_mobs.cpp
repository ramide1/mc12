#include "mc125/world/mobs.h"
#include "mc125/world/local_world.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(MobsTest, PassiveMobWandersDeterministicallyAndLandsOnGround) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);

    mob_manager a(12345LL);
    mob_manager b(12345LL);
    (void)a.spawn(mob_type::pig, 8.5, 6.0, 8.5);
    (void)b.spawn(mob_type::pig, 8.5, 6.0, 8.5);

    for (int i = 0; i < 80; ++i) {
        a.tick(lw.world());
        b.tick(lw.world());
    }

    ASSERT_EQ(a.size(), 1U);
    EXPECT_DOUBLE_EQ(a.all()[0].x, b.all()[0].x);
    EXPECT_DOUBLE_EQ(a.all()[0].y, 4.0);
    EXPECT_DOUBLE_EQ(a.all()[0].z, b.all()[0].z);

    entity_tracker tracker;
    a.sync_to_tracker(tracker);
    EXPECT_EQ(tracker.size(), 1U);
}

TEST(MobsTest, DamageRemovesMobWhenHealthDepleted) {
    mob_manager mobs(7LL);
    const auto id = mobs.spawn(mob_type::chicken, 0.0, 4.0, 0.0);  // health=4
    EXPECT_FALSE(mobs.damage(id, 2));
    EXPECT_EQ(mobs.size(), 1U);
    EXPECT_TRUE(mobs.damage(id, 2));
    EXPECT_TRUE(mobs.empty());
}

TEST(MobsTest, HostileMobChasesAndDamagesTarget) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);

    mob_manager mobs(99LL);
    const auto id = mobs.spawn(mob_type::zombie, 5.0, 4.0, 5.0);
    EXPECT_GT(id, 0);
    EXPECT_TRUE(is_hostile_mob(mob_type::zombie));
    EXPECT_FALSE(is_hostile_mob(mob_type::pig));

    std::int16_t total_dmg = 0;
    for (int i = 0; i < 60; ++i) {
        total_dmg = static_cast<std::int16_t>(total_dmg + mobs.tick_with_target(lw.world(), 6.0, 4.0, 5.0));
    }
    EXPECT_GT(total_dmg, 0);
}

TEST(MobsTest, V2TamingAndHurtTicks) {
    using namespace mc125::world;
    mob_manager mgr(42);
    const auto wolf_id = mgr.spawn(mob_type::wolf, 0.0, 4.0, 0.0);
    EXPECT_FALSE(mgr.try_tame(wolf_id, 1));    // stone doesn't tame
    EXPECT_TRUE(mgr.try_tame(wolf_id, 352));   // bone tames wolf
    EXPECT_EQ(mgr.all()[0].health, 20);
    EXPECT_FALSE(mgr.damage(wolf_id, 2));
    EXPECT_GT(mgr.all()[0].hurt_ticks, 0);
}

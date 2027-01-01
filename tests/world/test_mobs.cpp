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

TEST(MobsTest, AppliesKnockbackAndChecksVanillaSpawnLightRules) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    w.set_block(4, 3, 4, 2U, 0U);  // grass below (4,4,4)

    mc125::world::mob_manager mobs(42);
    const auto id = mobs.spawn(mc125::world::mob_type::zombie, 4.5, 4.0, 4.5);
    EXPECT_TRUE(mobs.apply_knockback(id, 1.0, 0.0, 0.4));
    ASSERT_EQ(mobs.all().size(), 1U);
    EXPECT_GT(mobs.all()[0].vx, 0.3);
    EXPECT_DOUBLE_EQ(mobs.all()[0].vy, 0.4);

    // Default unlit section has light 0 -> hostile can spawn, passive cannot.
    EXPECT_TRUE(mc125::world::mob_manager::can_spawn_mob_at(
        w, mc125::world::mob_type::zombie, 4, 4, 4));
    EXPECT_FALSE(mc125::world::mob_manager::can_spawn_mob_at(
        w, mc125::world::mob_type::pig, 4, 4, 4));
}

TEST(MobsTest, HandlesLifecycleLootXpDespawnSunburnAndEvents) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    for (int x = -2; x <= 10; ++x) {
        for (int z = -2; z <= 6; ++z) {
            w.set_block(x, 3, z, 2U, 0U);
        }
    }

    mc125::world::mob_manager mobs(42);
    EXPECT_EQ(mc125::world::mob_xp_drop(mc125::world::mob_type::zombie), 5);
    EXPECT_EQ(mc125::world::mob_xp_drop(mc125::world::mob_type::pig), 2);
    EXPECT_FALSE(mc125::world::mob_loot_drops(mc125::world::mob_type::creeper).empty());
    EXPECT_TRUE(mc125::world::burns_in_sunlight(mc125::world::mob_type::zombie));
    EXPECT_FALSE(mc125::world::burns_in_sunlight(mc125::world::mob_type::pig));

    // Despawn > 128 blocks away.
    (void)mobs.spawn(mc125::world::mob_type::zombie, 200.0, 4.0, 0.0);
    EXPECT_EQ(mobs.despawn_far_mobs(0.0, 4.0, 0.0, 128.0), 1U);
    EXPECT_TRUE(mobs.empty());

    // Creeper fuse completes at <= 3 blocks and drains explosion event.
    (void)mobs.spawn(mc125::world::mob_type::creeper, 5.0, 4.0, 4.0);
    std::int16_t total_dmg = 0;
    for (int t = 0; t < 31; ++t) {
        total_dmg = static_cast<std::int16_t>(total_dmg + mobs.tick_with_target(w, 4.0, 4.0, 4.0));
    }
    EXPECT_GE(total_dmg, 12);
    const auto exps = mobs.drain_explosions();
    EXPECT_EQ(exps.size(), 1U);

    // Skeleton shoots arrows at medium range.
    (void)mobs.spawn(mc125::world::mob_type::skeleton, 8.0, 4.0, 0.0);
    (void)mobs.tick_with_target(w, 0.0, 4.0, 0.0);
    EXPECT_EQ(mobs.drain_arrows().size(), 1U);
}

#include "mc125/world/projectiles.h"
#include "mc125/world/local_world.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(ProjectilesTest, ArrowSticksInGroundAndHitsMob) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);

    mob_manager mobs(1LL);
    projectile_manager arrows;

    // Arrow fired downward sticks in grass/dirt floor at y=4.
    (void)arrows.spawn_arrow(2.5, 6.0, 2.5, 0.0, -0.5, 0.0);
    for (int i = 0; i < 20; ++i) {
        (void)arrows.tick(lw.world(), mobs);
    }
    ASSERT_EQ(arrows.size(), 1U);
    EXPECT_TRUE(arrows.all()[0].in_ground);

    // Arrow fired at a chicken (health=4) kills and consumes arrow.
    (void)mobs.spawn(mob_type::chicken, 8.0, 4.0, 8.0);
    (void)arrows.spawn_arrow(6.0, 4.5, 8.0, 1.0, 0.0, 0.0, 6);
    std::size_t hits = 0U;
    for (int i = 0; i < 10; ++i) {
        hits += arrows.tick(lw.world(), mobs);
    }
    EXPECT_EQ(hits, 1U);
    EXPECT_TRUE(mobs.empty());
    EXPECT_EQ(arrows.size(), 1U);  // only the ground-stuck arrow remains
}

TEST(ProjectilesTest, SpawnsThrowableKinds) {
    projectile_manager pm;
    (void)pm.spawn_throwable(projectile_kind::snowball, 0.0, 5.0, 0.0, 0.5, 0.1, 0.0);
    (void)pm.spawn_throwable(projectile_kind::ender_pearl, 1.0, 5.0, 0.0, 0.5, 0.1, 0.0);
    ASSERT_EQ(pm.size(), 2U);
    EXPECT_EQ(pm.all()[0].kind, projectile_kind::snowball);
    EXPECT_EQ(pm.all()[1].kind, projectile_kind::ender_pearl);
}

TEST(ProjectilesTest, ResolvesArrowHitAgainstPlayer) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    mc125::world::mob_manager mobs(1);
    mc125::world::projectile_manager pm;
    (void)pm.spawn_arrow(0.0, 0.9, 0.0, 0.0, 0.0, 0.0, 3);
    for (int i = 0; i < 4; ++i) {
        (void)pm.tick(w, mobs);
    }
    EXPECT_EQ(pm.check_player_hit(0.0, 0.0, 0.0, 1.0), 3);
    EXPECT_TRUE(pm.empty());
}

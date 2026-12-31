#include "mc125/render/mob_models.h"

#include <gtest/gtest.h>

using namespace mc125::render;
using namespace mc125::world;

TEST(MobModelsTest, BuildsArticulatedMeshesForAllMobTypes) {
    const mob_type types[] = {
        mob_type::pig, mob_type::sheep, mob_type::cow, mob_type::chicken,
        mob_type::creeper, mob_type::skeleton, mob_type::spider, mob_type::zombie
    };
    for (mob_type t : types) {
        passive_mob m;
        m.type = t;
        m.x = 2.0;
        m.y = 4.0;
        m.z = 3.0;
        m.vx = 0.1;  // moving -> triggers limb swing
        const auto mesh = build_mob_mesh(m, 1.0F);
        EXPECT_GT(mesh.quad_count(), 12U);
        EXPECT_EQ(mesh.indices.size() % 6U, 0U);
    }

    passive_mob spider;
    spider.type = mob_type::spider;
    // 3 body segments + 8 legs = 11 boxes * 6 faces = 66 quads
    EXPECT_EQ(build_mob_mesh(spider).quad_count(), 66U);

    passive_mob zombie;
    zombie.type = mob_type::zombie;
    // 2 legs + torso + 2 arms + head = 6 boxes * 6 faces = 36 quads
    EXPECT_EQ(build_mob_mesh(zombie).quad_count(), 36U);
}

TEST(MobModelsTest, CombinesManagerMobsIntoSingleMesh) {
    mob_manager mgr(123);
    (void)mgr.spawn(mob_type::pig, 0.0, 4.0, 0.0);
    (void)mgr.spawn(mob_type::zombie, 5.0, 4.0, 5.0);
    const auto combined = build_all_mobs_mesh(mgr, 0.5F);
    EXPECT_EQ(combined.quad_count(), 72U);
}

TEST(MobModelsTest, BuildsAllV2MobsNonMobEntitiesAndAnimations) {
    using namespace mc125::world;
    using namespace mc125::render;
    const mob_type v2_types[] = {
        mob_type::enderman, mob_type::blaze, mob_type::ghast, mob_type::zombie_pigman,
        mob_type::magma_cube, mob_type::slime, mob_type::silverfish, mob_type::cave_spider,
        mob_type::ender_dragon, mob_type::squid, mob_type::wolf, mob_type::ocelot,
        mob_type::villager, mob_type::snow_golem, mob_type::iron_golem,
    };
    for (const auto t : v2_types) {
        passive_mob m;
        m.type = t;
        m.vx = 0.05;
        const auto mesh = build_mob_mesh(m, 1.0F);
        EXPECT_GT(mesh.vertices.size(), 0U);
        EXPECT_GT(mesh.indices.size(), 0U);
        EXPECT_EQ(mesh.indices.size() % 3U, 0U);
    }

    // Hurt flash red tint
    passive_mob hurt;
    hurt.type = mob_type::zombie;
    hurt.hurt_ticks = 5;
    const auto hm = build_mob_mesh(hurt, 0.0F);
    ASSERT_FALSE(hm.vertices.empty());
    EXPECT_EQ(hm.vertices[0].r, 255U);

    // Non-mob entity meshes
    const non_mob_entity_kind kinds[] = {
        non_mob_entity_kind::minecart, non_mob_entity_kind::boat,
        non_mob_entity_kind::exp_orb, non_mob_entity_kind::painting,
        non_mob_entity_kind::primed_tnt, non_mob_entity_kind::falling_block,
    };
    for (const auto k : kinds) {
        const auto em = build_non_mob_entity_mesh(k, 1.0F, 2.0F, 3.0F, 45.0F);
        EXPECT_GT(em.vertices.size(), 0U);
        EXPECT_GT(em.indices.size(), 0U);
    }

    // First-person hand / held item mesh
    const auto hand = build_first_person_hand_mesh(0.5F, 1.2F, 276);
    EXPECT_GT(hand.vertices.size(), 0U);
    EXPECT_GT(hand.indices.size(), 0U);
}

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

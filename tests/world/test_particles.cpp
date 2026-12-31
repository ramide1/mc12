#include "mc125/world/particles.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(ParticlesTest, SpawnsBurstTicksAndExpires) {
    particle_manager pm;
    pm.spawn_block_burst(4.5, 4.5, 4.5, 8U);
    EXPECT_EQ(pm.size(), 8U);

    pm.tick();
    EXPECT_EQ(pm.size(), 8U);
    EXPECT_GT(pm.all()[0].y, 4.5);

    for (int i = 0; i < 20; ++i) {
        pm.tick();
    }
    EXPECT_TRUE(pm.empty());
}

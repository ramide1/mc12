#include "mc125/world/physics.h"

#include <gtest/gtest.h>

namespace {

using mc125::protocol::pkt_block_change;
using mc125::protocol::pkt_pre_chunk;
using mc125::world::player_body;
using mc125::world::step_player_physics;
using mc125::world::world_cache;

TEST(PhysicsTest, GravityLandsPlayerOnFloorAndAllowsJump) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    // Solid stone floor at y = 3 -> top surface at y = 4.0
    for (int z = 0; z < 16; ++z) {
        for (int x = 0; x < 16; ++x) {
            world.apply_block_change(pkt_block_change{x, 3, z, 1, 0});
        }
    }

    player_body body;
    body.x = 5.5;
    body.y = 6.0;
    body.z = 5.5;

    for (int i = 0; i < 60; ++i) {
        step_player_physics(body, world, 0.0, 0.0, false, 1.0 / 60.0);
    }
    EXPECT_TRUE(body.on_ground);
    EXPECT_NEAR(body.y, 4.0, 1e-3);

    step_player_physics(body, world, 0.0, 0.0, true, 1.0 / 60.0);
    EXPECT_FALSE(body.on_ground);
    EXPECT_GT(body.y, 4.0);
}

TEST(PhysicsTest, StopsHorizontalMovementAtSolidWall) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    for (int z = 0; z < 16; ++z) {
        for (int x = 0; x < 16; ++x) {
            world.apply_block_change(pkt_block_change{x, 3, z, 1, 0});
        }
    }
    // Wall at x = 7
    world.apply_block_change(pkt_block_change{7, 4, 5, 1, 0});
    world.apply_block_change(pkt_block_change{7, 5, 5, 1, 0});

    player_body body;
    body.x = 5.5;
    body.y = 4.0;
    body.z = 5.5;
    body.on_ground = true;

    for (int i = 0; i < 40; ++i) {
        step_player_physics(body, world, 0.1, 0.0, false, 1.0 / 60.0);
    }
    EXPECT_LE(body.x + player_body::half_width, 7.0 + 1e-3);
}

}  // namespace

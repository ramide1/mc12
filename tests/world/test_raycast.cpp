#include "mc125/world/raycast.h"

#include <gtest/gtest.h>

namespace {

using mc125::protocol::pkt_block_change;
using mc125::protocol::pkt_pre_chunk;
using mc125::world::raycast_blocks;
using mc125::world::world_cache;

TEST(RaycastTest, HitsSolidBlockAndReportsNormalAndPlacementCoord) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    world.apply_block_change(pkt_block_change{5, 10, 5, 1, 0});  // stone

    const auto hit = raycast_blocks(world, 2.5, 10.5, 5.5, 1.0, 0.0, 0.0, 5.0);
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->x, 5);
    EXPECT_EQ(hit->y, 10);
    EXPECT_EQ(hit->z, 5);
    EXPECT_EQ(hit->nx, -1);
    EXPECT_EQ(hit->ny, 0);
    EXPECT_EQ(hit->nz, 0);
    EXPECT_EQ(hit->place_x, 4);
    EXPECT_EQ(hit->place_y, 10);
    EXPECT_EQ(hit->place_z, 5);
    EXPECT_NEAR(hit->distance, 2.5, 1e-6);
}

TEST(RaycastTest, MissesWhenOutOfRangeOrZeroDirection) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    world.apply_block_change(pkt_block_change{10, 10, 5, 1, 0});

    EXPECT_FALSE(raycast_blocks(world, 2.5, 10.5, 5.5, 1.0, 0.0, 0.0, 5.0).has_value());
    EXPECT_FALSE(raycast_blocks(world, 2.5, 10.5, 5.5, 0.0, 0.0, 0.0, 5.0).has_value());
}

}  // namespace

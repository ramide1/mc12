#include "mc125/render/chunk_mesher.h"

#include <gtest/gtest.h>

#include <vector>

namespace {

using mc125::protocol::pkt_block_change;
using mc125::protocol::pkt_pre_chunk;
using mc125::render::block_face;
using mc125::render::build_chunk_mesh;
using mc125::render::terrain_tile_index;
using mc125::world::world_cache;

TEST(ChunkMesherTest, SingleBlockEmitsSixFaces) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    world.apply_block_change(pkt_block_change{5, 10, 5, 1, 0});  // stone

    const auto mesh = build_chunk_mesh(world, 0, 0);
    EXPECT_EQ(mesh.quad_count(), 6U);
    EXPECT_EQ(mesh.vertices.size(), 24U);
    EXPECT_EQ(mesh.indices.size(), 36U);
}

TEST(ChunkMesherTest, AdjacentOpaqueBlocksCullSharedFace) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    world.apply_block_change(pkt_block_change{5, 10, 5, 1, 0});
    world.apply_block_change(pkt_block_change{6, 10, 5, 4, 0});

    const auto mesh = build_chunk_mesh(world, 0, 0);
    // 12 total faces - 2 culled shared faces = 10 quads
    EXPECT_EQ(mesh.quad_count(), 10U);
}

TEST(ChunkMesherTest, GrassUsesDistinctTopBottomSideTiles) {
    EXPECT_EQ(terrain_tile_index(2, block_face::pos_y), 0U);
    EXPECT_EQ(terrain_tile_index(2, block_face::neg_y), 2U);
    EXPECT_EQ(terrain_tile_index(2, block_face::pos_x), 3U);
}

}  // namespace

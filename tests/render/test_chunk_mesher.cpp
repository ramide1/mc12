#include "mc125/render/chunk_mesher.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace {

using mc125::protocol::pkt_block_change;
using mc125::protocol::pkt_pre_chunk;
using mc125::render::block_face;
using mc125::render::build_chunk_mesh;
using mc125::render::mesh_options;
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

TEST(ChunkMesherTest, AppliesBlockLightSkyLightAndSmoothShadingAo) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    // Floor block at (5, 10, 5)
    world.apply_block_change(pkt_block_change{5, 10, 5, 1, 0});
    // Opaque occluder diagonally above one corner (+x, +y, +z) -> darkens top-face corner (1,1,1)
    world.apply_block_change(pkt_block_change{6, 11, 6, 1, 0});

    // High block_light above floor, zero sky_light
    world.set_block_light(5, 11, 5, 15U);
    world.set_sky_light(5, 11, 5, 0U);
    world.set_block_light(4, 11, 5, 15U);
    world.set_block_light(6, 11, 5, 15U);
    world.set_block_light(5, 11, 4, 15U);
    world.set_block_light(5, 11, 6, 15U);
    world.set_block_light(4, 11, 4, 15U);
    world.set_block_light(6, 11, 4, 15U);
    world.set_block_light(4, 11, 6, 15U);

    const auto smooth = build_chunk_mesh(world, 0, 0, mesh_options{true});
    const auto flat = build_chunk_mesh(world, 0, 0, mesh_options{false});

    auto find_top_quad = [](const mc125::render::chunk_mesh& m) -> std::size_t {
        for (std::size_t i = 0; i + 3U < m.vertices.size(); i += 4U) {
            bool all_top = true;
            for (std::size_t k = 0; k < 4U; ++k) {
                const auto& v = m.vertices[i + k];
                if (!(v.y == 11.0F && v.x >= 5.0F && v.x <= 6.0F && v.z >= 5.0F && v.z <= 6.0F)) {
                    all_top = false;
                    break;
                }
            }
            if (all_top) return i;
        }
        return m.vertices.size();
    };

    const std::size_t s_idx = find_top_quad(smooth);
    ASSERT_LT(s_idx, smooth.vertices.size());
    std::uint8_t shade_unoccluded = 0;
    std::uint8_t shade_occluded = 255;
    for (std::size_t k = 0; k < 4U; ++k) {
        const auto& v = smooth.vertices[s_idx + k];
        if (v.x == 5.0F && v.z == 5.0F) {
            shade_unoccluded = v.shade;
            EXPECT_EQ(v.block_light, 15U);
            EXPECT_EQ(v.sky_light, 0U);
        }
        if (v.x == 6.0F && v.z == 6.0F) {
            shade_occluded = v.shade;
        }
    }
    EXPECT_GT(shade_unoccluded, shade_occluded);

    // With flat lighting disabled, all top corners share the same shade
    const std::size_t f_idx = find_top_quad(flat);
    ASSERT_LT(f_idx, flat.vertices.size());
    std::uint8_t flat_min = 255;
    std::uint8_t flat_max = 0;
    for (std::size_t k = 0; k < 4U; ++k) {
        const auto& v = flat.vertices[f_idx + k];
        flat_min = std::min(flat_min, v.shade);
        flat_max = std::max(flat_max, v.shade);
    }
    EXPECT_EQ(flat_min, flat_max);
    EXPECT_EQ(flat_min, 255U);
}

TEST(ChunkMesherTest, UnlitFaceUsesLowShadeInsteadOfFullBright) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    world.apply_block_change(pkt_block_change{5, 10, 5, 1, 0});
    // Zero light everywhere in section 0 (default after set_block)
    const auto mesh = build_chunk_mesh(world, 0, 0, mesh_options{false});
    ASSERT_FALSE(mesh.vertices.empty());
    // Light 0 -> ~5% brightness (shade <= 20, not 255)
    for (const auto& v : mesh.vertices) {
        EXPECT_EQ(v.block_light, 0U);
        EXPECT_EQ(v.sky_light, 0U);
        EXPECT_LE(v.shade, 20U);
    }
}


TEST(ChunkMesherTest, RendersSlabTorchAndLoweredFluidShapes) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    w.set_block(2, 4, 2, 44U, 0U);  // slab
    w.set_block(6, 4, 6, 50U, 5U);  // torch
    w.set_block(10, 4, 10, 9U, 0U); // still water

    const auto mesh = mc125::render::build_chunk_mesh(w, 0, 0);
    // 3 non-cubic blocks * 6 faces = 18 quads
    EXPECT_EQ(mesh.indices.size(), 18U * 6U);

    bool found_half_height = false;
    bool found_water_top = false;
    for (const auto& v : mesh.vertices) {
        if (v.y > 4.49F && v.y < 4.51F) found_half_height = true;
        if (v.y > 4.87F && v.y < 4.88F) found_water_top = true;
    }
    EXPECT_TRUE(found_half_height);
    EXPECT_TRUE(found_water_top);
}


TEST(ChunkMesherTest, RendersFenceDoorAndStairsShapes) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    w.set_block(2, 4, 2, 85U, 0U);  // fence (6 faces)
    w.set_block(6, 4, 6, 64U, 0U);  // door (6 faces)
    w.set_block(10, 4, 10, 53U, 0U); // wood stairs (12 faces)

    const auto mesh = mc125::render::build_chunk_mesh(w, 0, 0);
    EXPECT_EQ(mesh.indices.size(), 24U * 6U);
}


TEST(ChunkMesherTest, BiomeTintMatchesVanillaRanges) {
    const auto forest = mc125::render::biome_tint_for_id(4U);
    const auto desert = mc125::render::biome_tint_for_id(2U);
    const auto swamp = mc125::render::biome_tint_for_id(6U);
    EXPECT_GT(forest.g, forest.r);
    EXPECT_GT(desert.r, desert.b);
    EXPECT_LT(swamp.g, forest.g);
}

}  // namespace

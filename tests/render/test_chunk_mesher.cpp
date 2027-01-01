#include "mc125/render/chunk_mesher.h"
#include "mc125/render/parallel_mesher.h"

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


TEST(ChunkMesherTest, AppliesBiomeTintToGrassTopAndLeaves) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    auto* col = w.find_chunk(0, 0);
    ASSERT_NE(col, nullptr);
    w.set_block(4, 4, 4, 2U, 0U);   // grass
    w.set_block(8, 4, 8, 18U, 0U);  // leaves

    const auto mesh = mc125::render::build_chunk_mesh(w, 0, 0);
    bool found_tinted_grass_top = false;
    bool found_tinted_leaves = false;
    for (std::size_t i = 0; i + 3U < mesh.vertices.size(); i += 4U) {
        const auto& v0 = mesh.vertices[i];
        const auto& v1 = mesh.vertices[i + 1U];
        const auto& v2 = mesh.vertices[i + 2U];
        const auto& v3 = mesh.vertices[i + 3U];
        const bool all_grass_top = (v0.y == 5.0F && v1.y == 5.0F && v2.y == 5.0F && v3.y == 5.0F &&
                                    v0.x >= 4.0F && v0.x <= 5.0F && v0.z >= 4.0F && v0.z <= 5.0F);
        if (all_grass_top) {
            EXPECT_GT(v0.g, v0.r);
            EXPECT_LT(v0.b, 255U);
            found_tinted_grass_top = true;
        }
        if (v0.x >= 8.0F && v0.x <= 9.0F && v0.z >= 8.0F && v0.z <= 9.0F && v0.g > v0.r && v0.b < 255U) {
            found_tinted_leaves = true;
        }
    }
    EXPECT_TRUE(found_tinted_grass_top);
    EXPECT_TRUE(found_tinted_leaves);
}

TEST(ChunkMesherTest, BuildsTranslucentPassForWaterGlassAndIce) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    w.set_block(2, 4, 2, 9U, 0U);   // still water
    w.set_block(6, 4, 6, 20U, 0U);  // glass
    w.set_block(10, 4, 10, 79U, 0U); // ice

    const auto tmesh = mc125::render::build_chunk_translucent_mesh(w, 0, 0);
    EXPECT_EQ(tmesh.quad_count(), 18U);
    bool found_water_alpha = false;
    bool found_glass_alpha = false;
    bool found_ice_alpha = false;
    for (const auto& v : tmesh.vertices) {
        if (v.a == 178U) found_water_alpha = true;
        if (v.a == 220U) found_glass_alpha = true;
        if (v.a == 190U) found_ice_alpha = true;
    }
    EXPECT_TRUE(found_water_alpha);
    EXPECT_TRUE(found_glass_alpha);
    EXPECT_TRUE(found_ice_alpha);
}

}  // namespace

TEST(ChunkMesherTest, BiomeTintCoversAll23VanillaBiomesInRange) {
    for (std::uint8_t id = 0U; id <= 22U; ++id) {
        const auto t = mc125::render::biome_tint_for_id(id);
        EXPECT_GE(t.r, 0.0F);
        EXPECT_LE(t.r, 1.0F);
        EXPECT_GE(t.g, 0.0F);
        EXPECT_LE(t.g, 1.0F);
        EXPECT_GE(t.b, 0.0F);
        EXPECT_LE(t.b, 1.0F);
    }
    const auto jungle = mc125::render::biome_tint_for_id(21U);
    const auto desert = mc125::render::biome_tint_for_id(2U);
    EXPECT_GT(jungle.g, desert.g);
}

TEST(ChunkMesherTest, ParallelMesherMatchesSequentialOutput) {
    using namespace mc125::render;
    mc125::world::world_cache world;
    std::vector<chunk_coord> coords;
    for (int cx = 0; cx < 4; ++cx) {
        world.apply_pre_chunk(pkt_pre_chunk{cx, 0, true});
        const int bx = cx * 16;
        world.apply_block_change(pkt_block_change{bx + 4, 10, 4, 1, 0});
        world.apply_block_change(pkt_block_change{bx + 5, 10, 4, 2, 0});
        coords.push_back(chunk_coord{cx, 0});
    }
    const auto par = build_chunk_meshes_parallel(world, coords, {}, 2);
    ASSERT_EQ(par.size(), coords.size());
    for (std::size_t i = 0; i < coords.size(); ++i) {
        const auto seq = build_chunk_mesh(world, coords[i].x, coords[i].z);
        EXPECT_EQ(par[i].vertices.size(), seq.vertices.size());
        EXPECT_EQ(par[i].indices.size(), seq.indices.size());
    }
}

TEST(ChunkMesherTest, RendersCrossedPlantQuadsForTallgrassAndFlowers) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    w.set_block(3, 4, 3, 31U, 0U);  // tallgrass
    w.set_block(5, 4, 5, 38U, 0U);  // red_rose

    const auto mesh = mc125::render::build_chunk_mesh(w, 0, 0);
    // 2 plants * 2 diagonal quads = 4 quads = 16 vertices, 24 indices
    EXPECT_EQ(mesh.vertices.size(), 16U);
    EXPECT_EQ(mesh.indices.size(), 24U);
}

TEST(ChunkMesherTest, RendersBedsRailsAndRedstoneWireWithPowerTint) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    w.set_block(2, 4, 2, 26U, 0U);   // bed (6 faces = 24 verts)
    w.set_block(4, 4, 4, 66U, 0U);   // rail (1 flat quad = 4 verts)
    w.set_block(6, 4, 6, 55U, 15U);  // powered redstone wire (1 flat quad = 4 verts)

    const auto mesh = mc125::render::build_chunk_mesh(w, 0, 0);
    EXPECT_EQ(mesh.vertices.size(), 32U);
    EXPECT_EQ(mesh.indices.size(), 48U);
    // Redstone wire vertex (last quad) should be strongly red-tinted when power=15.
    EXPECT_GT(mesh.vertices.back().r, 200U);
    EXPECT_EQ(mesh.vertices.back().b, 0U);
}

TEST(ChunkMesherTest, BuildsConnectedFencesTrapdoorsAndSortsTranslucents) {
    mc125::world::world_cache w;
    w.apply_pre_chunk(mc125::protocol::pkt_pre_chunk{0, 0, true});
    w.set_block(4, 4, 4, 85U, 0U);   // fence
    w.set_block(5, 4, 4, 1U, 0U);    // opaque stone neighbor -> fence connects +X
    w.set_block(2, 4, 2, 96U, 4U);   // open trapdoor
    w.set_block(6, 4, 6, 83U, 0U);   // sugar cane

    const auto mesh = mc125::render::build_chunk_mesh(w, 0, 0);
    EXPECT_GT(mesh.indices.size(), 60U);

    mc125::render::chunk_mesh tm;
    // Near quad (z = 1), then far quad (z = 10)
    tm.vertices.push_back({0.0F, 0.0F, 1.0F});
    tm.vertices.push_back({1.0F, 0.0F, 1.0F});
    tm.vertices.push_back({1.0F, 1.0F, 1.0F});
    tm.vertices.push_back({0.0F, 1.0F, 1.0F});
    tm.vertices.push_back({0.0F, 0.0F, 10.0F});
    tm.vertices.push_back({1.0F, 0.0F, 10.0F});
    tm.vertices.push_back({1.0F, 1.0F, 10.0F});
    tm.vertices.push_back({0.0F, 1.0F, 10.0F});
    tm.indices = {0U, 1U, 2U, 0U, 2U, 3U, 4U, 5U, 6U, 4U, 6U, 7U};
    mc125::render::sort_translucent_mesh_back_to_front(tm, 0.5F, 0.5F, 0.0F);
    EXPECT_EQ(tm.indices[0], 4U);  // far quad drawn first
}

TEST(ChunkMesherTest, MapsExtendedVanillaBlockTiles) {
    EXPECT_EQ(mc125::render::terrain_tile_index(54U, mc125::render::block_face::pos_z), 27U);
    EXPECT_EQ(mc125::render::terrain_tile_index(110U, mc125::render::block_face::pos_y), 78U);
    EXPECT_EQ(mc125::render::terrain_tile_index(112U, mc125::render::block_face::pos_y), 224U);
    EXPECT_EQ(mc125::render::terrain_tile_index(121U, mc125::render::block_face::pos_y), 175U);
    EXPECT_EQ(mc125::render::terrain_tile_index(124U, mc125::render::block_face::pos_z), 212U);
}

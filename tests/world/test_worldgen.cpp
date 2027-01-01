#include "mc125/world/local_world.h"
#include "mc125/world/worldgen.h"

#include <gtest/gtest.h>

#include <set>

using namespace mc125::world;

TEST(WorldgenTest, SamplesDeterministicVarietyOfBiomes) {
    std::set<std::uint8_t> seen;
    for (std::int32_t x = -1024; x <= 1024; x += 48) {
        for (std::int32_t z = -1024; z <= 1024; z += 48) {
            const auto b1 = sample_biome_id(1337, x, z);
            const auto b2 = sample_biome_id(1337, x, z);
            EXPECT_EQ(b1, b2);
            seen.insert(b1);
        }
    }
    EXPECT_GE(seen.size(), 8U);
    EXPECT_EQ(get_biome_surface_rule(14U).top_block, 110U);   // mycelium
    EXPECT_TRUE(get_biome_surface_rule(12U).snow_cover);      // ice_plains
    EXPECT_TRUE(get_biome_surface_rule(10U).freeze_water);    // frozen_ocean
    EXPECT_EQ(get_biome_surface_rule(21U).tree_meta, 3U);     // jungle
}

TEST(WorldgenTest, GeneratesDungeonVillageHouseAndPortals) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    generate_dungeon(w, 99, 6, 10, 6);
    EXPECT_EQ(w.get_block_id(6, 11, 6), 52U);  // spawner
    EXPECT_EQ(w.get_block_id(8, 11, 8), 54U);  // chest

    generate_village_house(w, 1, 4, 1);
    EXPECT_EQ(w.get_block_id(1, 4, 1), 4U);   // cobble floor
    EXPECT_EQ(w.get_block_id(1, 5, 1), 17U);  // log pillar
    EXPECT_EQ(w.get_block_id(3, 5, 5), 64U);  // door

    // Build obsidian frame with empty interior, then ignite.
    for (int i = 0; i < 4; ++i) {
        w.set_block(2 + i, 20, 2, 49U, 0U);
        w.set_block(2 + i, 24, 2, 49U, 0U);
    }
    for (int j = 1; j <= 3; ++j) {
        w.set_block(2, 20 + j, 2, 49U, 0U);
        w.set_block(5, 20 + j, 2, 49U, 0U);
    }
    EXPECT_TRUE(detect_and_activate_nether_portal(w, 3, 21, 2));
    EXPECT_EQ(w.get_block_id(3, 21, 2), 90U);
    EXPECT_EQ(w.get_block_id(4, 23, 2), 90U);

    generate_end_portal_room(w, 8, 30, 8);
    EXPECT_EQ(w.get_block_id(8, 30, 6), 120U);
    EXPECT_EQ(w.get_block_id(8, 30, 10), 120U);
    EXPECT_EQ(w.get_block_id(8, 30, 8), 0U);
}

TEST(WorldgenTest, GeneratesBiomeTreesOreVeinsAndCaves) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    EXPECT_FALSE(generate_biome_tree(w, 42, 4, 4, 4, 2U));  // desert
    EXPECT_TRUE(generate_biome_tree(w, 42, 4, 4, 4, 5U));   // taiga spruce
    EXPECT_EQ(w.get_block_id(4, 4, 4), 17U);
    EXPECT_EQ(w.get_metadata(4, 4, 4), 1U);

    EXPECT_TRUE(generate_biome_tree(w, 42, 10, 4, 10, 21U));  // jungle
    EXPECT_EQ(w.get_block_id(10, 4, 10), 17U);
    EXPECT_EQ(w.get_metadata(10, 4, 10), 3U);

    // Place a small stone cube for ore vein and cave carving.
    for (int x = 1; x <= 6; ++x) {
        for (int y = 20; y <= 26; ++y) {
            for (int z = 1; z <= 6; ++z) {
                w.set_block(x, y, z, 1U, 0U);
            }
        }
    }
    const std::size_t ore = generate_ore_vein(w, 7, 3, 23, 3, 15U, 8);
    EXPECT_GT(ore, 0U);
    const std::size_t carved = carve_cave_sphere(w, 3, 23, 3, 2);
    EXPECT_GT(carved, 0U);
    EXPECT_EQ(w.get_block_id(3, 23, 3), 0U);
}

TEST(WorldgenTest, Carves3DCaveWormRavineAndPopulatesChunkOres) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();
    for (int x = 0; x < 16; ++x) {
        for (int y = 1; y <= 40; ++y) {
            for (int z = 0; z < 16; ++z) {
                w.set_block(x, y, z, 1U, 0U);
            }
        }
    }
    const double n1 = sample_noise_3d(123, 1.5, 2.5, 3.5);
    const double n2 = sample_noise_3d(123, 1.5, 2.5, 3.5);
    EXPECT_DOUBLE_EQ(n1, n2);
    EXPECT_GE(n1, 0.0);
    EXPECT_LE(n1, 1.0);

    EXPECT_GT(generate_chunk_ores(w, 777, 0, 0), 0U);
    EXPECT_GT(carve_cave_worm(w, 777, 8, 25, 8, 12, 1), 0U);
    EXPECT_GT(carve_ravine(w, 777, 4, 35, 8, 10, 8, 1), 0U);
}

TEST(WorldgenTest, GeneratesVillageMineshaftAndStronghold) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    lw.generate_flat_chunk(1, 0);
    lw.generate_flat_chunk(-1, 0);
    lw.generate_flat_chunk(0, -1);
    lw.generate_flat_chunk(1, -1);
    lw.generate_flat_chunk(-1, -1);
    auto& w = lw.world();

    generate_village(w, 55, 0, 10, 0);
    EXPECT_EQ(w.get_block_id(0, 10, 0), 9U);   // well water
    EXPECT_EQ(w.get_block_id(5, 10, 5), 9U);   // farm water channel

    generate_mineshaft(w, 55, 0, 20, 0, 10);
    EXPECT_EQ(w.get_block_id(0, 20, -1), 85U);  // fence support
    EXPECT_EQ(w.get_block_id(9, 20, 1), 54U);   // chest

    generate_stronghold(w, 55, 0, 35, 0);
    EXPECT_EQ(w.get_block_id(-4, 36, -1), 47U);  // bookshelf
    EXPECT_EQ(w.get_block_id(11, 36, -2), 120U); // end portal frame
}

TEST(WorldgenTest, CoversAll23VanillaBiomes) {
    using namespace mc125::world;
    EXPECT_EQ(vanilla_biome_count(), 23U);
    for (std::uint8_t id = 0; id <= 22; ++id) {
        EXPECT_TRUE(is_valid_vanilla_biome_id(id));
        const auto& b = get_biome_info(id);
        EXPECT_EQ(b.id, id);
        EXPECT_FALSE(b.name.empty());
    }
    EXPECT_FALSE(is_valid_vanilla_biome_id(23));

    EXPECT_EQ(get_biome_info(8).name, "hell");
    EXPECT_FALSE(get_biome_info(8).has_rain);
    EXPECT_EQ(get_biome_surface_rule(8).top_block, 87U);

    EXPECT_EQ(get_biome_info(9).name, "sky");
    EXPECT_FALSE(get_biome_info(9).has_rain);
    EXPECT_EQ(get_biome_surface_rule(9).top_block, 121U);

    EXPECT_EQ(get_biome_info(20).name, "extreme_hills_edge");
    EXPECT_EQ(get_biome_surface_rule(20).top_block, 2U);
}

TEST(WorldgenTest, GenLayerBiomeRemainsDeterministicAndValid) {
    for (std::int32_t z = -64; z <= 64; z += 16) {
        for (std::int32_t x = -64; x <= 64; x += 16) {
            const auto b1 = sample_genlayer_biome(12345LL, x, z);
            const auto b2 = sample_genlayer_biome(12345LL, x, z);
            EXPECT_EQ(b1, b2);
            EXPECT_TRUE(is_valid_vanilla_biome_id(b1));
        }
    }
}

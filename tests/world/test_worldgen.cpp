#include "mc125/world/local_world.h"
#include "mc125/world/worldgen.h"

#include <gtest/gtest.h>

#include <set>

using namespace mc125::world;

TEST(WorldgenTest, SamplesDeterministicVarietyOfBiomes) {
    std::set<std::uint8_t> seen;
    for (std::int32_t x = -512; x <= 512; x += 64) {
        for (std::int32_t z = -512; z <= 512; z += 64) {
            const auto b1 = sample_biome_id(1337, x, z);
            const auto b2 = sample_biome_id(1337, x, z);
            EXPECT_EQ(b1, b2);
            seen.insert(b1);
        }
    }
    EXPECT_GE(seen.size(), 4U);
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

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

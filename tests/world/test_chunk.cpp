#include "mc125/world/chunk.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

namespace {

using mc125::protocol::pkt_block_change;
using mc125::protocol::pkt_map_chunk;
using mc125::protocol::pkt_pre_chunk;
using mc125::world::world_cache;

TEST(WorldStateTest, UnpacksMapChunkAndHandlesBlockChange) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});
    ASSERT_EQ(world.loaded_chunk_count(), 1U);

    // Build 1 section (4096 blocks + 3*2048 nibbles) + 256 biomes = 10496 bytes
    std::vector<std::uint8_t> inflated(10496, 0U);
    // Block (2, 3, 4) -> idx = (3<<8)|(4<<4)|2 = 834
    const std::size_t idx = (3U << 8U) | (4U << 4U) | 2U;
    inflated[idx] = 1U;  // stone
    // Metadata nibble at idx=834 (even -> low nibble)
    inflated[4096U + (idx >> 1U)] = 0x05U;
    // Biome at (2, 4) -> (4<<4)|2 = 66
    inflated[4096U + 2048U * 3U + 66U] = 4U;  // forest

    pkt_map_chunk pkt;
    pkt.x = 0;
    pkt.z = 0;
    pkt.ground_up_continuous = true;
    pkt.primary_bitmap = 0x0001U;
    pkt.add_bitmap = 0x0000U;

    ASSERT_TRUE(world.apply_map_chunk(pkt, inflated));
    EXPECT_EQ(world.get_block_id(2, 3, 4), 1U);
    EXPECT_EQ(world.get_metadata(2, 3, 4), 5U);
    EXPECT_EQ(world.find_chunk(0, 0)->get_biome(2, 4), 4U);

    // Apply single block change 0x35
    world.apply_block_change(pkt_block_change{2, 3, 4, 4, 0});  // cobblestone
    EXPECT_EQ(world.get_block_id(2, 3, 4), 4U);
    EXPECT_EQ(world.get_metadata(2, 3, 4), 0U);

    // Unload via pre_chunk mode=false
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, false});
    EXPECT_EQ(world.loaded_chunk_count(), 0U);
}

TEST(WorldStateTest, HandlesNegativeWorldCoordsAndAddBitmap) {
    world_cache world;
    std::vector<std::uint8_t> inflated(10496 + 2048, 0U);
    // Chunk (-1, -1), local (15, 0, 15) -> world (-1, 0, -1)
    const std::size_t idx = (0U << 8U) | (15U << 4U) | 15U;
    inflated[idx] = 0x20U;
    // Add nibble array starts at 4096 + 2048*3 = 10240; idx is odd -> high nibble
    inflated[10240U + (idx >> 1U)] = 0x30U;

    pkt_map_chunk pkt;
    pkt.x = -1;
    pkt.z = -1;
    pkt.ground_up_continuous = true;
    pkt.primary_bitmap = 0x0001U;
    pkt.add_bitmap = 0x0001U;

    ASSERT_TRUE(world.apply_map_chunk(pkt, inflated));
    EXPECT_EQ(world.get_block_id(-1, 0, -1), static_cast<std::uint16_t>(0x320U));
}


TEST(WorldStateTest, RelightPropagatesAndRemovesBlockLight) {
    world_cache world;
    world.apply_pre_chunk(pkt_pre_chunk{0, 0, true});

    // Place glowstone (id=89, emission 15) at (8, 10, 8)
    world.apply_block_change(pkt_block_change{8, 10, 8, 89, 0});
    world.relight_block(8, 10, 8);

    EXPECT_EQ(world.get_block_light(8, 10, 8), 15U);
    EXPECT_EQ(world.get_block_light(9, 10, 8), 14U);
    EXPECT_EQ(world.get_block_light(10, 10, 8), 13U);
    EXPECT_EQ(world.get_block_light(8, 12, 8), 13U);

    // Replace glowstone with air -> BFS removes stale block_light
    world.apply_block_change(pkt_block_change{8, 10, 8, 0, 0});
    world.relight_block(8, 10, 8);

    EXPECT_EQ(world.get_block_light(8, 10, 8), 0U);
    EXPECT_EQ(world.get_block_light(9, 10, 8), 0U);
    EXPECT_EQ(world.get_block_light(10, 10, 8), 0U);
}

}  // namespace

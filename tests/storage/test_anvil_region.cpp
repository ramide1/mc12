#include "mc125/storage/anvil_region.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace {

using namespace mc125::nbt;
using mc125::storage::anvil_region;
using mc125::storage::anvil_sector_bytes;

TEST(AnvilRegionTest, RoundTripChunkNbtAndHeaderLayout) {
    anvil_region region;
    compound_tag level;
    level["xPos"] = tag{std::int32_t{3}};
    level["zPos"] = tag{std::int32_t{-2}};
    level["Biomes"] = tag{std::vector<std::int8_t>(256, 1)};

    compound_tag root;
    root["Level"] = tag{std::move(level)};
    ASSERT_TRUE(region.set_chunk_nbt(3, 5, named_tag{"", tag{std::move(root)}}, 1700000000U));

    const auto bytes = region.serialize();
    ASSERT_TRUE(bytes.has_value());
    EXPECT_EQ(bytes->size(), 3U * anvil_sector_bytes);  // 2 header sectors + 1 chunk sector

    const auto parsed = anvil_region::parse(*bytes);
    ASSERT_TRUE(parsed.has_value());
    EXPECT_TRUE(parsed->has_chunk(3, 5));
    EXPECT_FALSE(parsed->has_chunk(0, 0));
    EXPECT_EQ(parsed->get_location(3, 5).offset_sectors, 2U);
    EXPECT_EQ(parsed->get_location(3, 5).sector_count, 1U);
    EXPECT_EQ(parsed->get_location(3, 5).timestamp, 1700000000U);

    const auto chunk = parsed->get_chunk_nbt(3, 5);
    ASSERT_TRUE(chunk.has_value());
    const auto& root_map = std::get<compound_tag>(chunk->root.value);
    const auto& lvl = std::get<compound_tag>(root_map.at("Level").value);
    EXPECT_EQ(std::get<std::int32_t>(lvl.at("xPos").value), 3);
    EXPECT_EQ(std::get<std::int32_t>(lvl.at("zPos").value), -2);
}

TEST(AnvilRegionTest, RejectsTruncatedHeader) {
    const std::vector<std::uint8_t> small(100, 0);
    EXPECT_FALSE(anvil_region::parse(small).has_value());
}

}  // namespace

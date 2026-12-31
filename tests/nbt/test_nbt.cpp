#include "mc125/nbt/compression.h"
#include "mc125/nbt/nbt.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace {

using namespace mc125::nbt;

TEST(NbtTest, AllTagTypesRoundTripAndCompression) {
    compound_tag root_map;
    root_map["b"] = tag{static_cast<std::int8_t>(-7)};
    root_map["s"] = tag{static_cast<std::int16_t>(1234)};
    root_map["i"] = tag{static_cast<std::int32_t>(19133)};
    root_map["l"] = tag{static_cast<std::int64_t>(9876543210LL)};
    root_map["f"] = tag{1.5F};
    root_map["d"] = tag{2.75};
    root_map["ba"] = tag{std::vector<std::int8_t>{1, -2, 3}};
    root_map["str"] = tag{std::string("minecraft 1.2.5")};
    root_map["ia"] = tag{std::vector<std::int32_t>{10, -20, 300000}};

    list_tag lst;
    lst.element_type = tag_type::int_val;
    lst.elements.push_back(tag{std::int32_t{42}});
    lst.elements.push_back(tag{std::int32_t{99}});
    root_map["list"] = tag{std::move(lst)};

    const named_tag doc{"Level", tag{std::move(root_map)}};
    const auto encoded = encode_nbt(doc);
    ASSERT_TRUE(encoded.has_value());

    // Gzip round-trip
    const auto gz = compress_bytes(*encoded, compression_format::gzip);
    ASSERT_TRUE(gz.has_value());
    const auto ungz = decompress_bytes(*gz, compression_format::gzip);
    ASSERT_TRUE(ungz.has_value());
    EXPECT_EQ(*ungz, *encoded);

    // Zlib round-trip
    const auto zl = compress_bytes(*encoded, compression_format::zlib);
    ASSERT_TRUE(zl.has_value());
    const auto unzl = decompress_bytes(*zl, compression_format::zlib);
    ASSERT_TRUE(unzl.has_value());
    EXPECT_EQ(*unzl, *encoded);

    // Decode & deterministic re-encode byte match
    const auto decoded = decode_nbt(*ungz);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->name, "Level");
    const auto reencoded = encode_nbt(*decoded);
    ASSERT_TRUE(reencoded.has_value());
    EXPECT_EQ(*reencoded, *encoded);

    const auto& out_map = std::get<compound_tag>(decoded->root.value);
    EXPECT_EQ(std::get<std::int32_t>(out_map.at("i").value), 19133);
    EXPECT_EQ(std::get<std::string>(out_map.at("str").value), "minecraft 1.2.5");
    EXPECT_EQ(std::get<std::vector<std::int32_t>>(out_map.at("ia").value),
              (std::vector<std::int32_t>{10, -20, 300000}));
}

TEST(NbtTest, RejectsInvalidTypeAndTruncation) {
    const std::vector<std::uint8_t> bad_type{0x7FU, 0x00U, 0x00U};
    EXPECT_FALSE(decode_nbt(bad_type).has_value());

    const std::vector<std::uint8_t> truncated_compound{
        0x0AU, 0x00U, 0x04U, 't', 'e', 's', 't'  // missing TAG_End
    };
    EXPECT_FALSE(decode_nbt(truncated_compound).has_value());
}

}  // namespace

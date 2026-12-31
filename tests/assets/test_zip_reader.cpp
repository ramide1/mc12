#include "mc125/assets/zip_reader.h"

#include <gtest/gtest.h>
#include <zlib.h>

#include <cstdint>
#include <string>
#include <vector>

namespace {

using mc125::assets::zip_reader;

void append_u16_le(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
}

void append_u32_le(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

std::vector<std::uint8_t> make_test_zip(const std::string& name, const std::string& content) {
    std::vector<std::uint8_t> out;
    const auto crc = static_cast<std::uint32_t>(::crc32(
        ::crc32(0L, Z_NULL, 0),
        reinterpret_cast<const Bytef*>(content.data()),
        static_cast<uInt>(content.size())));
    const auto size = static_cast<std::uint32_t>(content.size());

    // Local file header
    const auto lfh_offset = static_cast<std::uint32_t>(out.size());
    append_u32_le(out, 0x04034B50U);
    append_u16_le(out, 20U);
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);  // Stored
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);
    append_u32_le(out, crc);
    append_u32_le(out, size);
    append_u32_le(out, size);
    append_u16_le(out, static_cast<std::uint16_t>(name.size()));
    append_u16_le(out, 0U);
    out.insert(out.end(), name.begin(), name.end());
    out.insert(out.end(), content.begin(), content.end());

    // Central directory
    const auto cd_offset = static_cast<std::uint32_t>(out.size());
    append_u32_le(out, 0x02014B50U);
    append_u16_le(out, 20U);
    append_u16_le(out, 20U);
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);
    append_u32_le(out, crc);
    append_u32_le(out, size);
    append_u32_le(out, size);
    append_u16_le(out, static_cast<std::uint16_t>(name.size()));
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);
    append_u32_le(out, 0U);
    append_u32_le(out, lfh_offset);
    out.insert(out.end(), name.begin(), name.end());
    const auto cd_size = static_cast<std::uint32_t>(out.size() - cd_offset);

    // EOCD
    append_u32_le(out, 0x06054B50U);
    append_u16_le(out, 0U);
    append_u16_le(out, 0U);
    append_u16_le(out, 1U);
    append_u16_le(out, 1U);
    append_u32_le(out, cd_size);
    append_u32_le(out, cd_offset);
    append_u16_le(out, 0U);
    return out;
}

TEST(AssetsZipTest, ReadsStoredEntryAndVerifiesCrc) {
    const auto bytes = make_test_zip("pack.txt", "Vanilla 1.2.5 Test Pack");
    const auto zip = zip_reader::parse(bytes);
    ASSERT_TRUE(zip.has_value());
    EXPECT_TRUE(zip->has_entry("pack.txt"));
    EXPECT_FALSE(zip->has_entry("missing.png"));
    EXPECT_EQ(zip->read_text("pack.txt"), std::string("Vanilla 1.2.5 Test Pack"));
}

TEST(AssetsZipTest, RejectsInvalidArchive) {
    const std::vector<std::uint8_t> junk(32, 0x42U);
    EXPECT_FALSE(zip_reader::parse(junk).has_value());
}

}  // namespace

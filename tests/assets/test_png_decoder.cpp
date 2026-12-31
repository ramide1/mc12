#include "mc125/assets/png_decoder.h"

#include <gtest/gtest.h>
#include <zlib.h>

#include <cstdint>
#include <vector>

namespace {

using mc125::assets::decode_png_rgba8;

void append_u32_be(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

void append_chunk(std::vector<std::uint8_t>& out, const char type[4],
                  const std::vector<std::uint8_t>& data) {
    append_u32_be(out, static_cast<std::uint32_t>(data.size()));
    const std::size_t type_pos = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    const auto crc = static_cast<std::uint32_t>(::crc32(
        ::crc32(0L, Z_NULL, 0),
        out.data() + type_pos,
        static_cast<uInt>(4U + data.size())));
    append_u32_be(out, crc);
}

std::vector<std::uint8_t> make_2x2_rgba_png() {
    std::vector<std::uint8_t> out{0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};

    std::vector<std::uint8_t> ihdr;
    append_u32_be(ihdr, 2U);
    append_u32_be(ihdr, 2U);
    ihdr.insert(ihdr.end(), {8U, 6U, 0U, 0U, 0U});  // 8-bit RGBA, non-interlaced
    append_chunk(out, "IHDR", ihdr);

    // Row 0 (filter 0 None): red, green
    // Row 1 (filter 1 Sub):  blue (encoded as blue-0), white (encoded as white-blue)
    const std::vector<std::uint8_t> raw{
        0U, 255, 0, 0, 255,   0, 255, 0, 255,
        1U, 0, 0, 255, 255,   255, 255, 0, 0,
    };

    uLongf comp_len = ::compressBound(static_cast<uLong>(raw.size()));
    std::vector<std::uint8_t> comp(comp_len);
    const int res = ::compress(comp.data(), &comp_len, raw.data(), static_cast<uLong>(raw.size()));
    EXPECT_EQ(res, Z_OK);
    comp.resize(comp_len);
    append_chunk(out, "IDAT", comp);
    append_chunk(out, "IEND", {});
    return out;
}

TEST(PngDecoderTest, DecodesRgbaAndAppliesScanlineFilters) {
    const auto png = make_2x2_rgba_png();
    const auto img = decode_png_rgba8(png);
    ASSERT_TRUE(img.has_value());
    EXPECT_EQ(img->width, 2U);
    EXPECT_EQ(img->height, 2U);
    ASSERT_EQ(img->pixels.size(), 16U);

    // (0,0) red
    EXPECT_EQ(img->pixels[0], 255U);
    EXPECT_EQ(img->pixels[1], 0U);
    EXPECT_EQ(img->pixels[2], 0U);
    EXPECT_EQ(img->pixels[3], 255U);
    // (1,0) green
    EXPECT_EQ(img->pixels[4], 0U);
    EXPECT_EQ(img->pixels[5], 255U);
    // (0,1) blue
    EXPECT_EQ(img->pixels[10], 255U);
    // (1,1) white (from Sub filter: (255,255,0,0) + (0,0,255,255))
    EXPECT_EQ(img->pixels[12], 255U);
    EXPECT_EQ(img->pixels[13], 255U);
    EXPECT_EQ(img->pixels[14], 255U);
    EXPECT_EQ(img->pixels[15], 255U);
}

TEST(PngDecoderTest, RejectsInvalidSignature) {
    EXPECT_FALSE(decode_png_rgba8({1, 2, 3, 4, 5, 6, 7, 8}).has_value());
}

}  // namespace

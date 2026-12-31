#include "mc125/assets/texture_loader.h"
#include "mc125/render/renderer.h"

#include <gtest/gtest.h>
#include <zlib.h>

#include <cstdint>
#include <string>
#include <vector>

namespace {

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

void append_u32_be(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

void append_png_chunk(std::vector<std::uint8_t>& out, const char type[4],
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

std::vector<std::uint8_t> make_1x1_rgba_png(std::uint8_t r, std::uint8_t g,
                                            std::uint8_t b, std::uint8_t a) {
    std::vector<std::uint8_t> out{0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};

    std::vector<std::uint8_t> ihdr;
    append_u32_be(ihdr, 1U);
    append_u32_be(ihdr, 1U);
    ihdr.insert(ihdr.end(), {8U, 6U, 0U, 0U, 0U});
    append_png_chunk(out, "IHDR", ihdr);

    const std::vector<std::uint8_t> raw{0U, r, g, b, a};
    uLongf comp_len = ::compressBound(static_cast<uLong>(raw.size()));
    std::vector<std::uint8_t> comp(comp_len);
    EXPECT_EQ(::compress(comp.data(), &comp_len, raw.data(), static_cast<uLong>(raw.size())), Z_OK);
    comp.resize(comp_len);
    append_png_chunk(out, "IDAT", comp);
    append_png_chunk(out, "IEND", {});
    return out;
}

std::vector<std::uint8_t> make_stored_zip(const std::string& name,
                                          const std::vector<std::uint8_t>& payload) {
    const auto crc = static_cast<std::uint32_t>(::crc32(
        ::crc32(0L, Z_NULL, 0),
        payload.data(),
        static_cast<uInt>(payload.size())));
    const auto sz = static_cast<std::uint32_t>(payload.size());
    const auto name_len = static_cast<std::uint16_t>(name.size());

    std::vector<std::uint8_t> z;
    // Local file header
    append_u32_le(z, 0x04034B50U);
    append_u16_le(z, 20U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);  // stored
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u32_le(z, crc);
    append_u32_le(z, sz);
    append_u32_le(z, sz);
    append_u16_le(z, name_len);
    append_u16_le(z, 0U);
    z.insert(z.end(), name.begin(), name.end());
    z.insert(z.end(), payload.begin(), payload.end());

    // Central directory
    const auto cd_offset = static_cast<std::uint32_t>(z.size());
    append_u32_le(z, 0x02014B50U);
    append_u16_le(z, 20U);
    append_u16_le(z, 20U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);  // stored
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u32_le(z, crc);
    append_u32_le(z, sz);
    append_u32_le(z, sz);
    append_u16_le(z, name_len);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u32_le(z, 0U);
    append_u32_le(z, 0U);  // local header offset
    z.insert(z.end(), name.begin(), name.end());
    const auto cd_size = static_cast<std::uint32_t>(z.size() - cd_offset);

    // End of central directory
    append_u32_le(z, 0x06054B50U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u16_le(z, 1U);
    append_u16_le(z, 1U);
    append_u32_le(z, cd_size);
    append_u32_le(z, cd_offset);
    append_u16_le(z, 0U);
    return z;
}

TEST(TextureLoaderTest, LoadsAndDecodesTerrainPngFromZipIntoRenderer) {
    const auto png = make_1x1_rgba_png(12U, 34U, 56U, 255U);
    const auto zip_bytes = make_stored_zip("terrain.png", png);
    const auto archive = mc125::assets::zip_reader::parse(zip_bytes);
    ASSERT_TRUE(archive.has_value());

    const auto img = mc125::assets::load_terrain_atlas(*archive);
    ASSERT_TRUE(img.has_value());
    EXPECT_EQ(img->width, 1U);
    EXPECT_EQ(img->height, 1U);
    ASSERT_EQ(img->pixels.size(), 4U);
    EXPECT_EQ(img->pixels[0], 12U);
    EXPECT_EQ(img->pixels[1], 34U);
    EXPECT_EQ(img->pixels[2], 56U);
    EXPECT_EQ(img->pixels[3], 255U);

    mc125::render::renderer r;
    ASSERT_TRUE(r.init(1, 0));
    EXPECT_FALSE(r.has_terrain_texture());
    ASSERT_TRUE(r.load_terrain_from_zip(*archive));
    EXPECT_TRUE(r.has_terrain_texture());
    EXPECT_EQ(r.terrain_width(), 1U);
    EXPECT_EQ(r.terrain_height(), 1U);

    r.release_textures();
    EXPECT_FALSE(r.has_terrain_texture());
}

TEST(TextureLoaderTest, RejectsMissingOrInvalidEntries) {
    const auto bad_zip = make_stored_zip("terrain.png", {0x00U, 0x01U, 0x02U, 0x03U});
    const auto archive = mc125::assets::zip_reader::parse(bad_zip);
    ASSERT_TRUE(archive.has_value());

    EXPECT_FALSE(mc125::assets::load_png_from_zip(*archive, "missing.png").has_value());
    EXPECT_FALSE(mc125::assets::load_terrain_atlas(*archive).has_value());

    mc125::render::renderer r;
    ASSERT_TRUE(r.init(2, 1));
    EXPECT_FALSE(r.load_terrain_from_zip(*archive));

    mc125::assets::image_rgba8 bad_img;
    bad_img.width = 2U;
    bad_img.height = 2U;
    bad_img.pixels.resize(4U);  // should be 16
    EXPECT_FALSE(r.upload_terrain_texture(bad_img));
}

}  // namespace

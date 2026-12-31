#include "mc125/assets/png_decoder.h"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace mc125::assets {

namespace {

constexpr std::array<std::uint8_t, 8> png_signature{
    0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};

std::uint32_t read_u32_be(const std::uint8_t* p) noexcept {
    return (static_cast<std::uint32_t>(p[0]) << 24U) |
           (static_cast<std::uint32_t>(p[1]) << 16U) |
           (static_cast<std::uint32_t>(p[2]) << 8U) |
           static_cast<std::uint32_t>(p[3]);
}

std::uint8_t paeth_predictor(int a, int b, int c) noexcept {
    const int p = a + b - c;
    const int pa = std::abs(p - a);
    const int pb = std::abs(p - b);
    const int pc = std::abs(p - c);
    if (pa <= pb && pa <= pc) return static_cast<std::uint8_t>(a);
    if (pb <= pc) return static_cast<std::uint8_t>(b);
    return static_cast<std::uint8_t>(c);
}

std::optional<std::vector<std::uint8_t>> inflate_zlib(
    const std::vector<std::uint8_t>& src,
    std::size_t expected_size) {
    if (src.size() > std::numeric_limits<uInt>::max()) {
        return std::nullopt;
    }

    z_stream stream{};
    if (inflateInit(&stream) != Z_OK) {
        return std::nullopt;
    }

    stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(src.data()));
    stream.avail_in = static_cast<uInt>(src.size());

    std::vector<std::uint8_t> out(expected_size);
    stream.next_out = out.data();
    stream.avail_out = static_cast<uInt>(out.size());

    const int status = inflate(&stream, Z_FINISH);
    const std::size_t produced = stream.total_out;
    inflateEnd(&stream);

    if (status != Z_STREAM_END || produced != expected_size) {
        return std::nullopt;
    }
    return out;
}

}  // namespace

std::optional<image_rgba8> decode_png_rgba8(const std::vector<std::uint8_t>& png_bytes) {
    if (png_bytes.size() < 8U) {
        return std::nullopt;
    }
    if (!std::equal(png_signature.begin(), png_signature.end(), png_bytes.begin())) {
        return std::nullopt;
    }

    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint8_t bit_depth = 0;
    std::uint8_t color_type = 0;
    std::uint8_t interlace = 0;
    bool seen_ihdr = false;

    std::vector<std::uint8_t> palette;
    std::vector<std::uint8_t> trns;
    std::vector<std::uint8_t> idat;

    std::size_t pos = 8U;
    while (pos + 12U <= png_bytes.size()) {
        const std::uint32_t length = read_u32_be(&png_bytes[pos]);
        const std::uint8_t* type = &png_bytes[pos + 4U];
        const std::size_t data_pos = pos + 8U;
        if (static_cast<std::size_t>(length) > png_bytes.size() - data_pos - 4U) {
            return std::nullopt;
        }
        const std::uint8_t* data = &png_bytes[data_pos];

        if (std::equal(type, type + 4, "IHDR")) {
            if (length != 13U) return std::nullopt;
            width = read_u32_be(data);
            height = read_u32_be(data + 4U);
            bit_depth = data[8];
            color_type = data[9];
            const std::uint8_t compression = data[10];
            const std::uint8_t filter = data[11];
            interlace = data[12];
            if (width == 0U || height == 0U || width > 8192U || height > 8192U ||
                bit_depth != 8U || compression != 0U || filter != 0U || interlace != 0U) {
                return std::nullopt;
            }
            seen_ihdr = true;
        } else if (std::equal(type, type + 4, "PLTE")) {
            if (length % 3U != 0U) return std::nullopt;
            palette.assign(data, data + length);
        } else if (std::equal(type, type + 4, "tRNS")) {
            trns.assign(data, data + length);
        } else if (std::equal(type, type + 4, "IDAT")) {
            idat.insert(idat.end(), data, data + length);
        } else if (std::equal(type, type + 4, "IEND")) {
            break;
        }

        pos = data_pos + static_cast<std::size_t>(length) + 4U;
    }

    if (!seen_ihdr || idat.empty()) {
        return std::nullopt;
    }

    std::size_t bpp = 0;
    switch (color_type) {
        case 0: bpp = 1U; break;  // Gray
        case 2: bpp = 3U; break;  // RGB
        case 3: bpp = 1U; break;  // Indexed
        case 4: bpp = 2U; break;  // Gray + Alpha
        case 6: bpp = 4U; break;  // RGBA
        default: return std::nullopt;
    }
    if (color_type == 3U && palette.empty()) {
        return std::nullopt;
    }

    const std::size_t stride = static_cast<std::size_t>(width) * bpp;
    const std::size_t scanline_size = stride + 1U;
    const std::size_t expected_raw = scanline_size * static_cast<std::size_t>(height);

    const auto raw = inflate_zlib(idat, expected_raw);
    if (!raw.has_value()) {
        return std::nullopt;
    }

    std::vector<std::uint8_t> decoded(stride * static_cast<std::size_t>(height), 0U);
    for (std::uint32_t y = 0; y < height; ++y) {
        const std::uint8_t* src_row = raw->data() + static_cast<std::size_t>(y) * scanline_size;
        const std::uint8_t filter_type = src_row[0];
        const std::uint8_t* filtered = src_row + 1U;
        std::uint8_t* dst = decoded.data() + static_cast<std::size_t>(y) * stride;
        const std::uint8_t* prev = (y > 0U) ? (dst - stride) : nullptr;

        for (std::size_t x = 0; x < stride; ++x) {
            const int a = (x >= bpp) ? dst[x - bpp] : 0;
            const int b = (prev != nullptr) ? prev[x] : 0;
            const int c = (prev != nullptr && x >= bpp) ? prev[x - bpp] : 0;
            const int v = filtered[x];
            switch (filter_type) {
                case 0: dst[x] = static_cast<std::uint8_t>(v); break;
                case 1: dst[x] = static_cast<std::uint8_t>((v + a) & 0xFF); break;
                case 2: dst[x] = static_cast<std::uint8_t>((v + b) & 0xFF); break;
                case 3: dst[x] = static_cast<std::uint8_t>((v + ((a + b) >> 1)) & 0xFF); break;
                case 4: dst[x] = static_cast<std::uint8_t>((v + paeth_predictor(a, b, c)) & 0xFF); break;
                default: return std::nullopt;
            }
        }
    }

    image_rgba8 img;
    img.width = width;
    img.height = height;
    img.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);

    for (std::uint32_t y = 0; y < height; ++y) {
        const std::uint8_t* src = decoded.data() + static_cast<std::size_t>(y) * stride;
        std::uint8_t* out_px = img.pixels.data() + static_cast<std::size_t>(y) * width * 4U;
        for (std::uint32_t x = 0; x < width; ++x) {
            std::uint8_t r = 0, g = 0, b = 0, a = 255;
            switch (color_type) {
                case 0:
                    r = g = b = src[x];
                    break;
                case 2:
                    r = src[x * 3U];
                    g = src[x * 3U + 1U];
                    b = src[x * 3U + 2U];
                    break;
                case 3: {
                    const std::size_t idx = src[x];
                    if (idx * 3U + 2U >= palette.size()) return std::nullopt;
                    r = palette[idx * 3U];
                    g = palette[idx * 3U + 1U];
                    b = palette[idx * 3U + 2U];
                    a = (idx < trns.size()) ? trns[idx] : 255U;
                    break;
                }
                case 4:
                    r = g = b = src[x * 2U];
                    a = src[x * 2U + 1U];
                    break;
                case 6:
                    r = src[x * 4U];
                    g = src[x * 4U + 1U];
                    b = src[x * 4U + 2U];
                    a = src[x * 4U + 3U];
                    break;
                default:
                    return std::nullopt;
            }
            out_px[x * 4U + 0U] = r;
            out_px[x * 4U + 1U] = g;
            out_px[x * 4U + 2U] = b;
            out_px[x * 4U + 3U] = a;
        }
    }

    return img;
}

}  // namespace mc125::assets

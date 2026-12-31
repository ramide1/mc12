#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace mc125::assets {

struct image_rgba8 {
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::vector<std::uint8_t> pixels;  // width * height * 4 bytes (R, G, B, A)
};

// Clean-room minimal PNG decoder (8-bit non-interlaced, color types 0/2/3/4/6, filters 0-4).
// Uses zlib directly to decode terrain.png, items.png, and other MC 1.2.5 textures from assets.zip.
[[nodiscard]] std::optional<image_rgba8> decode_png_rgba8(
    const std::vector<std::uint8_t>& png_bytes);

}  // namespace mc125::assets

#pragma once

#include "mc125/render/chunk_mesher.h"

#include <cstdint>
#include <string_view>

namespace mc125::render {

// Clean-room 16x16 bitmap glyph atlas helper compatible with MC 1.2.5 font/default.png.
[[nodiscard]] float measure_text_width(std::string_view text, float scale = 1.0F) noexcept;

// Generates textured 2D screen-space quads (z = 0) for text using a 16x16 glyph grid.
// Strips legacy '§x' formatting codes before emitting glyph quads.
[[nodiscard]] chunk_mesh build_text_mesh(std::string_view text,
                                         float x, float y,
                                         float scale = 1.0F,
                                         std::uint8_t r = 255U,
                                         std::uint8_t g = 255U,
                                         std::uint8_t b = 255U,
                                         std::uint8_t a = 255U);

}  // namespace mc125::render

#include "mc125/render/bitmap_font.h"

#include "mc125/ui/chat.h"

namespace mc125::render {
namespace {

constexpr float k_glyph_advance = 6.0F;
constexpr float k_glyph_height = 8.0F;
constexpr float k_uv_step = 1.0F / 16.0F;

}  // namespace

float measure_text_width(std::string_view text, float scale) noexcept {
    if (scale <= 0.0F) {
        return 0.0F;
    }
    const std::string clean = ui::chat_manager::strip_formatting_codes(text);
    return static_cast<float>(clean.size()) * k_glyph_advance * scale;
}

chunk_mesh build_text_mesh(std::string_view text,
                           float x, float y,
                           float scale,
                           std::uint8_t r,
                           std::uint8_t g,
                           std::uint8_t b,
                           std::uint8_t a) {
    chunk_mesh mesh;
    if (text.empty() || scale <= 0.0F) {
        return mesh;
    }
    const std::string clean = ui::chat_manager::strip_formatting_codes(text);
    const float gw = k_glyph_advance * scale;
    const float gh = k_glyph_height * scale;
    float cursor_x = x;

    mesh.vertices.reserve(clean.size() * 4U);
    mesh.indices.reserve(clean.size() * 6U);

    for (const char ch : clean) {
        const auto code = static_cast<unsigned char>(ch);
        if (code == ' ') {
            cursor_x += gw;
            continue;
        }
        const auto col = static_cast<float>(code % 16U);
        const auto row = static_cast<float>(code / 16U);
        const float u0 = col * k_uv_step;
        const float v0 = row * k_uv_step;
        const float u1 = u0 + k_uv_step;
        const float v1 = v0 + k_uv_step;

        const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back(chunk_vertex{cursor_x,      y,      0.0F, u0, v0, 15U, 15U, 255U, r, g, b, a});
        mesh.vertices.push_back(chunk_vertex{cursor_x + gw, y,      0.0F, u1, v0, 15U, 15U, 255U, r, g, b, a});
        mesh.vertices.push_back(chunk_vertex{cursor_x + gw, y + gh, 0.0F, u1, v1, 15U, 15U, 255U, r, g, b, a});
        mesh.vertices.push_back(chunk_vertex{cursor_x,      y + gh, 0.0F, u0, v1, 15U, 15U, 255U, r, g, b, a});

        mesh.indices.push_back(base + 0U);
        mesh.indices.push_back(base + 1U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 0U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 3U);

        cursor_x += gw;
    }
    return mesh;
}

}  // namespace mc125::render

#include "mc125/render/bitmap_font.h"

#include "mc125/ui/chat.h"

#include <algorithm>

namespace mc125::render {
namespace {

constexpr float k_glyph_height = 8.0F;
constexpr float k_uv_step = 1.0F / 16.0F;

glyph_metrics& mutable_active_metrics() noexcept {
    static glyph_metrics instance{};
    return instance;
}

}  // namespace

glyph_metrics compute_glyph_metrics(const assets::image_rgba8& font_atlas) noexcept {
    glyph_metrics metrics{};
    if (font_atlas.width < 16U || font_atlas.height < 16U) {
        return metrics;
    }
    const std::size_t expected =
        static_cast<std::size_t>(font_atlas.width) *
        static_cast<std::size_t>(font_atlas.height) * 4U;
    if (font_atlas.pixels.size() < expected) {
        return metrics;
    }

    const std::uint32_t cell_w = font_atlas.width / 16U;
    const std::uint32_t cell_h = font_atlas.height / 16U;
    const float px_to_unit = 8.0F / static_cast<float>(cell_w);

    for (std::size_t glyph = 0U; glyph < 256U; ++glyph) {
        if (glyph == static_cast<std::size_t>(' ')) {
            metrics.advances[glyph] = 4.0F;
            continue;
        }
        const std::uint32_t gx = static_cast<std::uint32_t>(glyph % 16U) * cell_w;
        const std::uint32_t gy = static_cast<std::uint32_t>(glyph / 16U) * cell_h;

        std::int32_t last_col = -1;
        for (std::int32_t col = static_cast<std::int32_t>(cell_w) - 1; col >= 0; --col) {
            bool has_opaque = false;
            for (std::uint32_t row = 0U; row < cell_h; ++row) {
                const std::size_t px_idx =
                    (static_cast<std::size_t>(gy + row) * font_atlas.width +
                     static_cast<std::size_t>(gx + static_cast<std::uint32_t>(col))) * 4U;
                if (font_atlas.pixels[px_idx + 3U] > 0U) {
                    has_opaque = true;
                    break;
                }
            }
            if (has_opaque) {
                last_col = col;
                break;
            }
        }
        if (last_col < 0) {
            metrics.advances[glyph] = 4.0F;
        } else {
            const float raw = static_cast<float>(last_col + 2) * px_to_unit;
            metrics.advances[glyph] = std::clamp(raw, 2.0F, 8.0F);
        }
    }
    return metrics;
}

void set_active_glyph_metrics(const glyph_metrics& metrics) noexcept {
    mutable_active_metrics() = metrics;
}

const glyph_metrics& active_glyph_metrics() noexcept {
    return mutable_active_metrics();
}

void reset_active_glyph_metrics() noexcept {
    mutable_active_metrics() = glyph_metrics{};
}

float measure_text_width(std::string_view text, float scale) noexcept {
    if (scale <= 0.0F) {
        return 0.0F;
    }
    const std::string clean = ui::chat_manager::strip_formatting_codes(text);
    const auto& adv = active_glyph_metrics().advances;
    float total = 0.0F;
    for (const char ch : clean) {
        total += adv[static_cast<unsigned char>(ch)];
    }
    return total * scale;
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
    const auto& adv = active_glyph_metrics().advances;
    const float gh = k_glyph_height * scale;
    const float cell_draw_w = 8.0F * scale;
    float cursor_x = x;

    mesh.vertices.reserve(clean.size() * 4U);
    mesh.indices.reserve(clean.size() * 6U);

    for (const char ch : clean) {
        const auto code = static_cast<unsigned char>(ch);
        const float advance_w = adv[code] * scale;
        if (code == ' ') {
            cursor_x += advance_w;
            continue;
        }
        const auto col = static_cast<float>(code % 16U);
        const auto row = static_cast<float>(code / 16U);
        const float u0 = col * k_uv_step;
        const float v0 = row * k_uv_step;
        const float u1 = u0 + k_uv_step;
        const float v1 = v0 + k_uv_step;

        const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back(chunk_vertex{cursor_x,               y,      0.0F, u0, v0, 15U, 15U, 255U, r, g, b, a});
        mesh.vertices.push_back(chunk_vertex{cursor_x + cell_draw_w, y,      0.0F, u1, v0, 15U, 15U, 255U, r, g, b, a});
        mesh.vertices.push_back(chunk_vertex{cursor_x + cell_draw_w, y + gh, 0.0F, u1, v1, 15U, 15U, 255U, r, g, b, a});
        mesh.vertices.push_back(chunk_vertex{cursor_x,               y + gh, 0.0F, u0, v1, 15U, 15U, 255U, r, g, b, a});

        mesh.indices.push_back(base + 0U);
        mesh.indices.push_back(base + 1U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 0U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 3U);

        cursor_x += advance_w;
    }
    return mesh;
}

}  // namespace mc125::render

#include "mc125/render/ui_mesh.h"

#include "mc125/render/bitmap_font.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mc125::render {
namespace {

void append_rect(chunk_mesh& mesh, float x, float y, float w, float h,
                 std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(chunk_vertex{x,     y,     0.0F, 0.0F, 0.0F, 15U, 15U, 255U, r, g, b, a});
    mesh.vertices.push_back(chunk_vertex{x + w, y,     0.0F, 1.0F, 0.0F, 15U, 15U, 255U, r, g, b, a});
    mesh.vertices.push_back(chunk_vertex{x + w, y + h, 0.0F, 1.0F, 1.0F, 15U, 15U, 255U, r, g, b, a});
    mesh.vertices.push_back(chunk_vertex{x,     y + h, 0.0F, 0.0F, 1.0F, 15U, 15U, 255U, r, g, b, a});

    mesh.indices.push_back(base + 0U);
    mesh.indices.push_back(base + 1U);
    mesh.indices.push_back(base + 2U);
    mesh.indices.push_back(base + 0U);
    mesh.indices.push_back(base + 2U);
    mesh.indices.push_back(base + 3U);
}

void merge_mesh(chunk_mesh& dst, const chunk_mesh& src) {
    const auto base = static_cast<std::uint32_t>(dst.vertices.size());
    dst.vertices.insert(dst.vertices.end(), src.vertices.begin(), src.vertices.end());
    dst.indices.reserve(dst.indices.size() + src.indices.size());
    for (const std::uint32_t idx : src.indices) {
        dst.indices.push_back(base + idx);
    }
}

}  // namespace

ui_overlay_layers build_menu_overlay_layers(const ui::screen_manager& screens,
                                            const std::vector<ui::ui_button>& buttons,
                                            float viewport_w,
                                            float viewport_h) {
    ui_overlay_layers layers;
    if (screens.captures_cursor()) {
        return layers;
    }

    // Translucent dark backdrop (red-tinted on death screen like vanilla MC 1.2.5).
    if (screens.current() == ui::screen_kind::dead) {
        append_rect(layers.background, 0.0F, 0.0F, viewport_w, viewport_h, 110U, 20U, 20U, 140U);
    } else if (screens.current() != ui::screen_kind::title) {
        append_rect(layers.background, 0.0F, 0.0F, viewport_w, viewport_h, 16U, 16U, 16U, 160U);
    }

    if (screens.current() == ui::screen_kind::title) {
        // Clean-room title banner & angled yellow splash text matching vanilla MC 1.2.5 proportions.
        const std::string title = "MINECRAFT";
        const float tscale = 3.0F;
        const float tw = measure_text_width(title, tscale);
        const float tx = (viewport_w - tw) * 0.5F;
        const float ty = viewport_h * 0.14F;
        merge_mesh(layers.text, build_text_mesh(title, tx + 2.0F, ty + 2.0F, tscale, 38U, 38U, 38U, 255U));
        merge_mesh(layers.text, build_text_mesh(title, tx, ty, tscale, 230U, 230U, 230U, 255U));

        const std::string splash = "Clean-room C++17!";
        const float sscale = 1.15F;
        const float sw = measure_text_width(splash, sscale);
        const float anchor_x = tx + tw * 0.85F;
        const float anchor_y = ty + 20.0F;
        chunk_mesh sm = build_text_mesh(splash, -sw * 0.5F, -4.0F, sscale, 255U, 255U, 0U, 255U);
        constexpr float angle_rad = -0.34906585F;  // -20 deg
        const float ca = std::cos(angle_rad);
        const float sa = std::sin(angle_rad);
        for (auto& v : sm.vertices) {
            const float rx = v.x * ca - v.y * sa;
            const float ry = v.x * sa + v.y * ca;
            v.x = anchor_x + rx;
            v.y = anchor_y + ry;
        }
        merge_mesh(layers.text, sm);

        const std::string ver = "Minecraft 1.2.5";
        merge_mesh(layers.text, build_text_mesh(ver, 4.0F, viewport_h - 12.0F, 1.0F, 255U, 255U, 255U, 255U));
    }

    for (const auto& btn : buttons) {
        // Classic MC 1.2.5 beveled button: black outline, light top/left bevel, dark bottom/right bevel.
        append_rect(layers.background, btn.x - 1.0F, btn.y - 1.0F, btn.width + 2.0F, btn.height + 2.0F, 0U, 0U, 0U, 240U);
        append_rect(layers.background, btn.x, btn.y, btn.width, btn.height, 114U, 114U, 114U, 240U);
        append_rect(layers.background, btn.x, btn.y, btn.width, 1.0F, 175U, 175U, 175U, 240U);
        append_rect(layers.background, btn.x, btn.y, 1.0F, btn.height, 175U, 175U, 175U, 240U);
        append_rect(layers.background, btn.x, btn.y + btn.height - 1.0F, btn.width, 1.0F, 64U, 64U, 64U, 240U);
        append_rect(layers.background, btn.x + btn.width - 1.0F, btn.y, 1.0F, btn.height, 64U, 64U, 64U, 240U);

        const float text_scale = 1.0F;
        const float text_w = measure_text_width(btn.label, text_scale);
        const float tx = btn.x + (btn.width - text_w) * 0.5F;
        const float ty = btn.y + (btn.height - 8.0F) * 0.5F;
        merge_mesh(layers.text, build_text_mesh(btn.label, tx + 1.0F, ty + 1.0F, text_scale, 38U, 38U, 38U, 255U));
        merge_mesh(layers.text, build_text_mesh(btn.label, tx, ty, text_scale, 255U, 255U, 255U, 255U));
    }
    return layers;
}

ui_overlay_layers build_chat_overlay_layers(const ui::chat_manager& chat,
                                            const ui::chat_input& input,
                                            float viewport_w,
                                            float viewport_h) {
    ui_overlay_layers layers;
    const auto& hist = chat.history();
    const std::size_t visible = std::min<std::size_t>(hist.size(), 10U);
    const float line_h = 14.0F;
    const float base_y = viewport_h - 44.0F;

    if (visible > 0U) {
        const float bg_h = static_cast<float>(visible) * line_h + 4.0F;
        append_rect(layers.background, 4.0F, base_y - bg_h, std::min(viewport_w - 8.0F, 360.0F), bg_h, 0U, 0U, 0U, 110U);
        for (std::size_t i = 0; i < visible; ++i) {
            const std::string& line = hist[hist.size() - 1U - i];
            const float ly = base_y - static_cast<float>(i + 1U) * line_h;
            merge_mesh(layers.text, build_text_mesh(line, 8.0F, ly, 1.25F, 240U, 240U, 240U, 255U));
        }
    }

    if (input.is_open()) {
        append_rect(layers.background, 4.0F, viewport_h - 24.0F, viewport_w - 8.0F, 18.0F, 0U, 0U, 0U, 165U);
        const std::string prompt = input.text() + "_";
        merge_mesh(layers.text, build_text_mesh(prompt, 8.0F, viewport_h - 20.0F, 1.25F, 255U, 255U, 255U, 255U));
    }
    return layers;
}

chunk_mesh build_menu_overlay_mesh(const ui::screen_manager& screens,
                                   const std::vector<ui::ui_button>& buttons,
                                   float viewport_w,
                                   float viewport_h) {
    ui_overlay_layers layers = build_menu_overlay_layers(screens, buttons, viewport_w, viewport_h);
    merge_mesh(layers.background, layers.text);
    return layers.background;
}

chunk_mesh build_chat_overlay_mesh(const ui::chat_manager& chat,
                                   const ui::chat_input& input,
                                   float viewport_w,
                                   float viewport_h) {
    ui_overlay_layers layers = build_chat_overlay_layers(chat, input, viewport_w, viewport_h);
    merge_mesh(layers.background, layers.text);
    return layers.background;
}

void append_list_rows_overlay(ui_overlay_layers& layers,
                              const std::vector<ui::ui_list_row>& rows) {
    for (const auto& r : rows) {
        if (r.selected) {
            append_rect(layers.background, r.x - 1.0F, r.y - 1.0F, r.width + 2.0F, r.height + 2.0F, 220U, 220U, 220U, 240U);
            append_rect(layers.background, r.x, r.y, r.width, r.height, 20U, 20U, 20U, 235U);
        } else {
            append_rect(layers.background, r.x, r.y, r.width, r.height, 12U, 12U, 12U, 190U);
        }
        merge_mesh(layers.text, build_text_mesh(r.label, r.x + 6.0F, r.y + 4.0F, 1.25F, 255U, 255U, 255U, 255U));
        if (!r.sublabel.empty()) {
            const float sw = measure_text_width(r.sublabel, 1.0F);
            merge_mesh(layers.text, build_text_mesh(r.sublabel, r.x + r.width - sw - 6.0F, r.y + 6.0F, 1.0F, 170U, 170U, 170U, 255U));
        }
    }
}

void append_text_fields_overlay(ui_overlay_layers& layers,
                                const std::vector<ui::ui_text_field>& fields) {
    for (const auto& f : fields) {
        merge_mesh(layers.text, build_text_mesh(f.label, f.x, f.y - 12.0F, 1.15F, 210U, 210U, 210U, 255U));
        const std::uint8_t br = f.focused ? 240U : 150U;
        append_rect(layers.background, f.x - 1.0F, f.y - 1.0F, f.width + 2.0F, f.height + 2.0F, br, br, br, 240U);
        append_rect(layers.background, f.x, f.y, f.width, f.height, 0U, 0U, 0U, 235U);
        const std::string display = f.focused ? (f.value + "_") : f.value;
        merge_mesh(layers.text, build_text_mesh(display, f.x + 4.0F, f.y + 5.0F, 1.25F, 255U, 255U, 255U, 255U));
    }
}

}  // namespace mc125::render

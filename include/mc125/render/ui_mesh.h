#pragma once

#include "mc125/render/chunk_mesher.h"
#include "mc125/ui/chat.h"
#include "mc125/ui/screens.h"
#include "mc125/ui/ui_controller.h"

#include <vector>

namespace mc125::render {

// Separates untextured UI boxes/borders from textured glyph quads so callers can
// bind font/default.png strictly for the text layer.
struct ui_overlay_layers {
    chunk_mesh background;
    chunk_mesh text;
};

[[nodiscard]] ui_overlay_layers build_menu_overlay_layers(
    const ui::screen_manager& screens,
    const std::vector<ui::ui_button>& buttons,
    float viewport_w,
    float viewport_h);

[[nodiscard]] ui_overlay_layers build_chat_overlay_layers(
    const ui::chat_manager& chat,
    const ui::chat_input& input,
    float viewport_w,
    float viewport_h);

// Legacy merged helpers (combine background + text into a single mesh).
[[nodiscard]] chunk_mesh build_menu_overlay_mesh(const ui::screen_manager& screens,
                                                 const std::vector<ui::ui_button>& buttons,
                                                 float viewport_w,
                                                 float viewport_h);

[[nodiscard]] chunk_mesh build_chat_overlay_mesh(const ui::chat_manager& chat,
                                                 const ui::chat_input& input,
                                                 float viewport_w,
                                                 float viewport_h);

}  // namespace mc125::render

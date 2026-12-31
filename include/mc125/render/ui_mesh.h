#pragma once

#include "mc125/render/chunk_mesher.h"
#include "mc125/ui/chat.h"
#include "mc125/ui/screens.h"
#include "mc125/ui/ui_controller.h"

#include <vector>

namespace mc125::render {

// Builds screen-space quads for menu backdrops, buttons, and centered button labels.
[[nodiscard]] chunk_mesh build_menu_overlay_mesh(const ui::screen_manager& screens,
                                                 const std::vector<ui::ui_button>& buttons,
                                                 float viewport_w,
                                                 float viewport_h);

// Builds screen-space quads for rolling chat history (last 10 messages) and the
// active chat input bar when chat_input is open.
[[nodiscard]] chunk_mesh build_chat_overlay_mesh(const ui::chat_manager& chat,
                                                 const ui::chat_input& input,
                                                 float viewport_w,
                                                 float viewport_h);

}  // namespace mc125::render

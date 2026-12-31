#pragma once

#include "mc125/protocol/protocol_29.h"
#include "mc125/ui/chat.h"
#include "mc125/ui/screens.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mc125::ui {

enum class menu_action : std::uint8_t {
    none = 0,
    singleplayer = 1,
    multiplayer = 2,
    options = 3,
    resume = 4,
    quit_to_title = 5,
    respawn = 6,
    toggle_sound = 7,
    toggle_smooth_lighting = 8,
    back = 9,
};

struct ui_button {
    menu_action action{menu_action::none};
    std::string label;
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};

    [[nodiscard]] bool hit_test(float px, float py) const noexcept {
        return px >= x && px <= (x + width) && py >= y && py <= (y + height);
    }
};

// Generates centered clickable buttons for the active menu screen.
[[nodiscard]] std::vector<ui_button> layout_screen_buttons(screen_kind screen,
                                                           float viewport_w,
                                                           float viewport_h);

// Applies a menu_action directly to screen_manager.
void apply_menu_action(screen_manager& screens, menu_action action) noexcept;

// Interactive chat text input buffer backed by chat_manager sanitization rules.
class chat_input {
public:
    void open() noexcept { active_ = true; buffer_.clear(); }
    void close() noexcept { active_ = false; buffer_.clear(); }
    [[nodiscard]] bool is_open() const noexcept { return active_; }
    [[nodiscard]] const std::string& text() const noexcept { return buffer_; }

    void type_char(char ch);
    void backspace() noexcept;

    // Sanitizes, pushes to chat_manager, closes input, and returns outbound text.
    std::optional<std::string> submit(chat_manager& chat);

private:
    bool active_{false};
    std::string buffer_;
};

// Maps a screen click inside a centered 9x4 inventory grid to a slot index (0..35)
// and builds a protocol 29 window_click (0x66) packet.
[[nodiscard]] std::optional<std::int16_t> hit_test_inventory_slot(
    float click_x, float click_y,
    float grid_origin_x, float grid_origin_y,
    float slot_size = 36.0F) noexcept;

[[nodiscard]] protocol::pkt_window_click build_window_click_packet(
    std::int8_t window_id,
    std::int16_t slot,
    bool right_click,
    bool shift_held,
    std::int16_t action_number,
    std::int16_t item_id,
    std::int8_t item_count,
    std::int16_t item_damage) noexcept;

}  // namespace mc125::ui

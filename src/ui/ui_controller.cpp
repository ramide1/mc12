#include "mc125/ui/ui_controller.h"

#include <cmath>

namespace mc125::ui {

std::vector<ui_button> layout_screen_buttons(screen_kind screen,
                                             float viewport_w,
                                             float viewport_h) {
    std::vector<ui_button> buttons;
    const float bw = 200.0F;
    const float bh = 36.0F;
    const float gap = 12.0F;
    const float bx = (viewport_w - bw) * 0.5F;
    const float start_y = (viewport_h * 0.5F) - 64.0F;

    auto add = [&](menu_action action, const char* label, std::size_t row) {
        buttons.push_back(ui_button{
            action,
            label,
            bx,
            start_y + static_cast<float>(row) * (bh + gap),
            bw,
            bh});
    };

    switch (screen) {
        case screen_kind::title:
            add(menu_action::singleplayer, "Singleplayer", 0U);
            add(menu_action::multiplayer, "Multiplayer", 1U);
            add(menu_action::options, "Options", 2U);
            break;
        case screen_kind::paused:
            add(menu_action::resume, "Back to Game", 0U);
            add(menu_action::options, "Options", 1U);
            add(menu_action::quit_to_title, "Save and Quit", 2U);
            break;
        case screen_kind::options:
            add(menu_action::toggle_sound, "Sound", 0U);
            add(menu_action::toggle_smooth_lighting, "Smooth Lighting", 1U);
            add(menu_action::back, "Done", 2U);
            break;
        case screen_kind::dead:
            add(menu_action::respawn, "Respawn", 0U);
            add(menu_action::quit_to_title, "Title Screen", 1U);
            break;
        case screen_kind::world_select:
        case screen_kind::server_list:
            add(menu_action::back, "Back", 0U);
            break;
        case screen_kind::playing:
            break;
    }
    return buttons;
}

void apply_menu_action(screen_manager& screens, menu_action action) noexcept {
    switch (action) {
        case menu_action::singleplayer:
            screens.open_world_select();
            break;
        case menu_action::multiplayer:
            screens.open_server_list();
            break;
        case menu_action::options:
            screens.open_options();
            break;
        case menu_action::resume:
            screens.enter_game();
            break;
        case menu_action::quit_to_title:
            screens.return_to_title();
            break;
        case menu_action::respawn:
            screens.respawn();
            break;
        case menu_action::back:
            screens.back();
            break;
        case menu_action::none:
        case menu_action::toggle_sound:
        case menu_action::toggle_smooth_lighting:
            break;
    }
}

void chat_input::type_char(char ch) {
    if (!active_) {
        return;
    }
    const auto u = static_cast<unsigned char>(ch);
    if (u < 0x20U || u == 0x7FU) {
        return;
    }
    if (buffer_.size() < chat_manager::max_outgoing_length) {
        buffer_.push_back(ch);
    }
}

void chat_input::backspace() noexcept {
    if (active_ && !buffer_.empty()) {
        buffer_.pop_back();
    }
}

std::optional<std::string> chat_input::submit(chat_manager& chat) {
    if (!active_) {
        return std::nullopt;
    }
    const std::string sanitized = chat_manager::sanitize_outgoing(buffer_);
    close();
    if (sanitized.empty()) {
        return std::nullopt;
    }
    chat.push_message(sanitized);
    return sanitized;
}

std::optional<std::int16_t> hit_test_inventory_slot(
    float click_x, float click_y,
    float grid_origin_x, float grid_origin_y,
    float slot_size) noexcept {
    if (slot_size <= 0.0F) {
        return std::nullopt;
    }
    const float rx = click_x - grid_origin_x;
    const float ry = click_y - grid_origin_y;
    if (rx < 0.0F || ry < 0.0F) {
        return std::nullopt;
    }
    const auto col = static_cast<int>(std::floor(rx / slot_size));
    const auto row = static_cast<int>(std::floor(ry / slot_size));
    if (col < 0 || col >= 9 || row < 0 || row >= 4) {
        return std::nullopt;
    }
    // Rows 0..2 are main inventory (slots 9..35), row 3 is hotbar (slots 0..8).
    if (row == 3) {
        return static_cast<std::int16_t>(col);
    }
    return static_cast<std::int16_t>(9 + row * 9 + col);
}

protocol::pkt_window_click build_window_click_packet(
    std::int8_t window_id,
    std::int16_t slot,
    bool right_click,
    bool shift_held,
    std::int16_t action_number,
    std::int16_t item_id,
    std::int8_t item_count,
    std::int16_t item_damage) noexcept {
    protocol::pkt_window_click pkt;
    pkt.window_id = window_id;
    pkt.slot = slot;
    pkt.right_click = right_click ? std::int8_t{1} : std::int8_t{0};
    pkt.action_number = action_number;
    pkt.shift = shift_held;
    pkt.item_id = item_id;
    pkt.item_count = item_count;
    pkt.item_damage = item_damage;
    return pkt;
}

}  // namespace mc125::ui

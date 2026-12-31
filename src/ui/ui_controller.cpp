#include "mc125/ui/ui_controller.h"

#include "mc125/nbt/nbt.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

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


bool save_options_txt(const std::string& path, const game_options& opts) {
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out) return false;
    out << "music:" << opts.music << '\n';
    out << "sound:" << opts.sound << '\n';
    out << "invertYMouse:" << (opts.invert_y_mouse ? "true" : "false") << '\n';
    out << "mouseSensitivity:" << opts.mouse_sensitivity << '\n';
    out << "viewDistance:" << opts.view_distance << '\n';
    out << "fov:" << opts.fov << '\n';
    out << "ao:" << (opts.smooth_lighting ? "true" : "false") << '\n';
    out << "guiScale:" << opts.gui_scale << '\n';
    return static_cast<bool>(out);
}

bool load_options_txt(const std::string& path, game_options& opts) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        const auto pos = line.find(':');
        if (pos == std::string::npos) continue;
        const std::string key = line.substr(0, pos);
        const std::string val = line.substr(pos + 1);
        if (key == "music") opts.music = std::stof(val);
        else if (key == "sound") opts.sound = std::stof(val);
        else if (key == "invertYMouse") opts.invert_y_mouse = (val == "true");
        else if (key == "mouseSensitivity") opts.mouse_sensitivity = std::stof(val);
        else if (key == "viewDistance") opts.view_distance = std::stoi(val);
        else if (key == "fov") opts.fov = std::stof(val);
        else if (key == "ao") opts.smooth_lighting = (val == "true");
        else if (key == "guiScale") opts.gui_scale = std::stoi(val);
    }
    return true;
}

bool save_servers_dat(const std::string& path, const std::vector<server_entry>& servers) {
    nbt::list_tag list{nbt::tag_type::compound, {}};
    for (const auto& s : servers) {
        nbt::compound_tag entry;
        entry["name"] = nbt::tag{s.name};
        entry["ip"] = nbt::tag{s.ip};
        list.elements.push_back(nbt::tag{std::move(entry)});
    }
    nbt::compound_tag root;
    root["servers"] = nbt::tag{std::move(list)};
    const auto bytes = nbt::encode_nbt(nbt::named_tag{"", nbt::tag{std::move(root)}});
    if (!bytes) return false;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
    return static_cast<bool>(out);
}

bool load_servers_dat(const std::string& path, std::vector<server_entry>& servers) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
    auto decoded = nbt::decode_nbt(bytes);
    if (!decoded) return false;
    const auto* root_comp = std::get_if<nbt::compound_tag>(&decoded->root.value);
    if (!root_comp) return false;
    servers.clear();
    const auto it = root_comp->find("servers");
    if (it == root_comp->end()) return true;
    const auto* list = std::get_if<nbt::list_tag>(&it->second.value);
    if (!list) return true;
    for (const auto& elem : list->elements) {
        const auto* comp = std::get_if<nbt::compound_tag>(&elem.value);
        if (!comp) continue;
        server_entry se;
        if (const auto ni = comp->find("name"); ni != comp->end()) {
            if (const auto* s = std::get_if<std::string>(&ni->second.value)) se.name = *s;
        }
        if (const auto ii = comp->find("ip"); ii != comp->end()) {
            if (const auto* s = std::get_if<std::string>(&ii->second.value)) se.ip = *s;
        }
        if (!se.ip.empty()) servers.push_back(std::move(se));
    }
    return true;
}

std::vector<std::string> scan_world_directories(const std::string& worlds_root) {
    std::vector<std::string> names;
    std::error_code ec;
    if (!std::filesystem::exists(worlds_root, ec)) {
        return names;
    }
    for (const auto& entry : std::filesystem::directory_iterator(worlds_root, ec)) {
        if (entry.is_directory(ec)) {
            names.push_back(entry.path().filename().string());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

int container_slot_count(container_kind kind) noexcept {
    switch (kind) {
        case container_kind::inventory:  return 36;
        case container_kind::crafting:   return 10;  // 9 grid + 1 output
        case container_kind::furnace:    return 3;   // input + fuel + output
        case container_kind::chest:      return 27;
        case container_kind::enchanting: return 1;
        case container_kind::brewing:    return 4;   // 3 bottles + 1 ingredient
    }
    return 0;
}

}  // namespace mc125::ui

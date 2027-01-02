#include "mc125/ui/ui_controller.h"

#include "mc125/nbt/nbt.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace mc125::ui {
namespace {

std::string pct_label(const char* name, float v) {
    const int p = static_cast<int>(std::clamp(std::lround(v * 100.0F), 0L, 100L));
    return std::string(name) + ": " + (p == 0 ? std::string("OFF") : (std::to_string(p) + "%"));
}

std::string on_off_label(const char* name, bool v) {
    return std::string(name) + ": " + (v ? "ON" : "OFF");
}

std::string difficulty_label(int d) {
    switch (d & 3) {
        case 0: return "Difficulty: Peaceful";
        case 1: return "Difficulty: Easy";
        case 2: return "Difficulty: Normal";
        default: return "Difficulty: Hard";
    }
}

std::string view_distance_label(int vd) {
    switch (vd & 3) {
        case 0: return "Render Distance: Far";
        case 1: return "Render Distance: Normal";
        case 2: return "Render Distance: Short";
        default: return "Render Distance: Tiny";
    }
}

std::string gui_scale_label(int gs) {
    switch (gs & 3) {
        case 0: return "GUI Scale: Auto";
        case 1: return "GUI Scale: Small";
        case 2: return "GUI Scale: Normal";
        default: return "GUI Scale: Large";
    }
}

std::string performance_label(int perf) {
    switch (perf % 3) {
        case 0: return "Performance: Max FPS";
        case 1: return "Performance: Balanced";
        default: return "Performance: Power saver";
    }
}

std::string particles_label(int p) {
    switch (p % 3) {
        case 0: return "Particles: All";
        case 1: return "Particles: Decreased";
        default: return "Particles: Minimal";
    }
}

std::string fov_label(float fov) {
    const int deg = 70 + static_cast<int>(std::clamp(std::lround(fov * 40.0F), 0L, 40L));
    if (deg <= 70) return "FOV: Normal";
    if (deg >= 110) return "FOV: Quake Pro";
    return "FOV: " + std::to_string(deg);
}

std::string brightness_label(float b) {
    const int pct = static_cast<int>(std::clamp(std::lround(b * 100.0F), 0L, 100L));
    if (pct <= 0) return "Brightness: Moody";
    if (pct >= 100) return "Brightness: Bright";
    return "Brightness: +" + std::to_string(pct) + "%";
}

std::string sensitivity_label(float s) {
    const int pct = static_cast<int>(std::clamp(std::lround(s * 200.0F), 0L, 200L));
    if (pct <= 0) return "Sensitivity: *yawn*";
    if (pct >= 200) return "Sensitivity: HYPERSPEED!!!";
    return "Sensitivity: " + std::to_string(pct) + "%";
}

std::string game_mode_label(int mode) {
    switch (mode % 3) {
        case 0: return "Game Mode: Survival";
        case 1: return "Game Mode: Creative";
        default: return "Game Mode: Hardcore";
    }
}

float cycle_quarter(float v) noexcept {
    const int step = static_cast<int>(std::clamp(std::lround(v * 4.0F), 0L, 4L));
    const int next = (step + 1) % 5;
    return static_cast<float>(next) * 0.25F;
}

bool parse_float_safe(const std::string& s, float& out) noexcept {
    try {
        out = std::stof(s);
        return true;
    } catch (...) {
        return false;
    }
}

bool parse_int_safe(const std::string& s, int& out) noexcept {
    try {
        out = std::stoi(s);
        return true;
    } catch (...) {
        return false;
    }
}

}  // namespace

std::vector<ui_button> layout_screen_buttons(
    screen_kind screen,
    float viewport_w,
    float viewport_h,
    const game_options* opts,
    const create_world_config* cw) {
    const game_options def_opts{};
    const create_world_config def_cw{};
    const game_options& o = (opts != nullptr) ? *opts : def_opts;
    const create_world_config& c = (cw != nullptr) ? *cw : def_cw;

    std::vector<ui_button> buttons;
    const float bw = 200.0F;
    const float half_w = 150.0F;
    const float bh = 20.0F;
    const float gap = 4.0F;
    const float cx = viewport_w * 0.5F;
    const float bx = cx - bw * 0.5F;
    const float left_x = cx - half_w - 5.0F;
    const float right_x = cx + 5.0F;
    const float start_y = viewport_h * 0.25F + 48.0F;

    auto add_full = [&](menu_action action, std::string label, float row) {
        buttons.push_back(ui_button{action, std::move(label), bx, start_y + row * (bh + gap), bw, bh});
    };
    auto add_left = [&](menu_action action, std::string label, float row) {
        buttons.push_back(ui_button{action, std::move(label), left_x, start_y + row * (bh + gap), half_w, bh});
    };
    auto add_right = [&](menu_action action, std::string label, float row) {
        buttons.push_back(ui_button{action, std::move(label), right_x, start_y + row * (bh + gap), half_w, bh});
    };

    switch (screen) {
        case screen_kind::title:
            add_full(menu_action::singleplayer, "Singleplayer", 0.0F);
            add_full(menu_action::multiplayer, "Multiplayer", 1.0F);
            add_full(menu_action::texture_packs, "Texture Packs", 2.0F);
            buttons.push_back(ui_button{menu_action::options, "Options...", bx, start_y + 3.4F * (bh + gap), 98.0F, bh});
            buttons.push_back(ui_button{menu_action::quit_game, "Quit Game", bx + 102.0F, start_y + 3.4F * (bh + gap), 98.0F, bh});
            buttons.push_back(ui_button{menu_action::open_language, "L", bx - 24.0F, start_y + 3.4F * (bh + gap), 20.0F, bh});
            break;
        case screen_kind::paused:
            add_full(menu_action::resume, "Back to Game", 0.0F);
            buttons.push_back(ui_button{menu_action::achievements, "Achievements", bx, start_y + 1.0F * (bh + gap), 98.0F, bh});
            buttons.push_back(ui_button{menu_action::statistics, "Statistics", bx + 102.0F, start_y + 1.0F * (bh + gap), 98.0F, bh});
            add_full(menu_action::options, "Options...", 2.0F);
            add_full(menu_action::quit_to_title, "Save and Quit to Title", 3.0F);
            break;
        case screen_kind::options:
            add_left(menu_action::cycle_music, pct_label("Music", o.music), 0.0F);
            add_right(menu_action::cycle_sound, pct_label("Sound", o.sound), 0.0F);
            add_left(menu_action::toggle_invert_y, on_off_label("Invert Mouse", o.invert_y_mouse), 1.0F);
            add_right(menu_action::cycle_sensitivity, sensitivity_label(o.mouse_sensitivity), 1.0F);
            add_left(menu_action::cycle_fov, fov_label(o.fov), 2.0F);
            add_right(menu_action::cycle_difficulty, difficulty_label(o.difficulty), 2.0F);
            add_full(menu_action::open_video_settings, "Video Settings...", 3.5F);
            add_full(menu_action::open_controls, "Controls...", 4.5F);
            add_full(menu_action::open_language, "Language...", 5.5F);
            add_full(menu_action::back, "Done", 6.8F);
            break;
        case screen_kind::video_settings:
            add_left(menu_action::toggle_fancy_graphics, std::string("Graphics: ") + (o.fancy_graphics ? "Fancy" : "Fast"), 0.0F);
            add_right(menu_action::cycle_view_distance, view_distance_label(o.view_distance), 0.0F);
            add_left(menu_action::toggle_smooth_lighting, on_off_label("Smooth Lighting", o.smooth_lighting), 1.0F);
            add_right(menu_action::cycle_performance, performance_label(o.limit_framerate), 1.0F);
            add_left(menu_action::toggle_anaglyph, on_off_label("3D Anaglyph", o.anaglyph_3d), 2.0F);
            add_right(menu_action::toggle_bobbing, on_off_label("View Bobbing", o.view_bobbing), 2.0F);
            add_left(menu_action::cycle_gui_scale, gui_scale_label(o.gui_scale), 3.0F);
            add_right(menu_action::toggle_advanced_gl, on_off_label("Advanced OpenGL", o.advanced_opengl), 3.0F);
            add_left(menu_action::cycle_brightness, brightness_label(o.brightness), 4.0F);
            add_right(menu_action::toggle_clouds, on_off_label("Clouds", o.clouds), 4.0F);
            add_left(menu_action::cycle_particles, particles_label(o.particles), 5.0F);
            add_full(menu_action::back, "Done", 6.5F);
            break;
        case screen_kind::world_select:
            add_left(menu_action::play_selected_world, "Play Selected World", 5.0F);
            add_right(menu_action::create_world, "Create New World", 5.0F);
            buttons.push_back(ui_button{menu_action::rename_world, "Rename", left_x, start_y + 6.0F * (bh + gap), 72.0F, bh});
            buttons.push_back(ui_button{menu_action::delete_world, "Delete", left_x + 76.0F, start_y + 6.0F * (bh + gap), 72.0F, bh});
            buttons.push_back(ui_button{menu_action::recreate_world, "Re-Create", right_x, start_y + 6.0F * (bh + gap), 72.0F, bh});
            buttons.push_back(ui_button{menu_action::back, "Cancel", right_x + 76.0F, start_y + 6.0F * (bh + gap), 74.0F, bh});
            break;
        case screen_kind::create_world:
            add_full(menu_action::cycle_game_mode, game_mode_label(c.game_mode), 1.0F);
            add_full(menu_action::toggle_structures, on_off_label("Generate Structures", c.generate_structures), 2.0F);
            add_full(menu_action::cycle_world_type, std::string("World Type: ") + (c.world_type == 0 ? "Default" : "Superflat"), 3.0F);
            add_left(menu_action::confirm_create_world, "Create New World", 5.0F);
            add_right(menu_action::back, "Cancel", 5.0F);
            break;
        case screen_kind::server_list:
            buttons.push_back(ui_button{menu_action::join_server, "Join Server", left_x, start_y + 5.0F * (bh + gap), 98.0F, bh});
            buttons.push_back(ui_button{menu_action::direct_connect, "Direct Connect", left_x + 102.0F, start_y + 5.0F * (bh + gap), 98.0F, bh});
            buttons.push_back(ui_button{menu_action::add_server, "Add server", right_x + 54.0F, start_y + 5.0F * (bh + gap), 96.0F, bh});
            add_left(menu_action::delete_server, "Delete", 6.0F);
            buttons.push_back(ui_button{menu_action::refresh_servers, "Refresh", right_x, start_y + 6.0F * (bh + gap), 72.0F, bh});
            buttons.push_back(ui_button{menu_action::back, "Cancel", right_x + 76.0F, start_y + 6.0F * (bh + gap), 74.0F, bh});
            break;
        case screen_kind::direct_connect:
            add_left(menu_action::join_server, "Join Server", 4.0F);
            add_right(menu_action::back, "Cancel", 4.0F);
            break;
        case screen_kind::add_server:
            add_left(menu_action::back, "Done", 4.0F);
            add_right(menu_action::back, "Cancel", 4.0F);
            break;
        case screen_kind::controls:
        case screen_kind::texture_packs:
        case screen_kind::language:
        case screen_kind::achievements:
        case screen_kind::statistics:
            add_full(menu_action::back, "Done", 6.5F);
            break;
        case screen_kind::dead:
            add_full(menu_action::respawn, "Respawn", 1.0F);
            add_full(menu_action::quit_to_title, "Title Screen", 2.2F);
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
        case menu_action::texture_packs:
            screens.open_texture_packs();
            break;
        case menu_action::options:
            screens.open_options();
            break;
        case menu_action::open_video_settings:
            screens.open_video_settings();
            break;
        case menu_action::open_controls:
            screens.open_controls();
            break;
        case menu_action::open_language:
            screens.open_language();
            break;
        case menu_action::create_world:
        case menu_action::recreate_world:
            screens.open_create_world();
            break;
        case menu_action::direct_connect:
            screens.open_direct_connect();
            break;
        case menu_action::add_server:
            screens.open_add_server();
            break;
        case menu_action::achievements:
            screens.open_achievements();
            break;
        case menu_action::statistics:
            screens.open_statistics();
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
        default:
            break;
    }
}

bool apply_option_action(game_options& opts, menu_action action) noexcept {
    switch (action) {
        case menu_action::cycle_music:
            opts.music = cycle_quarter(opts.music);
            return true;
        case menu_action::cycle_sound:
            opts.sound = cycle_quarter(opts.sound);
            return true;
        case menu_action::toggle_sound:
            opts.sound = (opts.sound > 0.0F) ? 0.0F : 1.0F;
            return true;
        case menu_action::toggle_invert_y:
            opts.invert_y_mouse = !opts.invert_y_mouse;
            return true;
        case menu_action::cycle_sensitivity:
            opts.mouse_sensitivity = cycle_quarter(opts.mouse_sensitivity);
            return true;
        case menu_action::cycle_fov:
            opts.fov = cycle_quarter(opts.fov);
            return true;
        case menu_action::cycle_difficulty:
            opts.difficulty = (opts.difficulty + 1) & 3;
            return true;
        case menu_action::toggle_fancy_graphics:
            opts.fancy_graphics = !opts.fancy_graphics;
            return true;
        case menu_action::cycle_view_distance:
            opts.view_distance = (opts.view_distance + 1) & 3;
            return true;
        case menu_action::toggle_smooth_lighting:
            opts.smooth_lighting = !opts.smooth_lighting;
            return true;
        case menu_action::cycle_performance:
            opts.limit_framerate = (opts.limit_framerate + 1) % 3;
            return true;
        case menu_action::toggle_anaglyph:
            opts.anaglyph_3d = !opts.anaglyph_3d;
            return true;
        case menu_action::toggle_bobbing:
            opts.view_bobbing = !opts.view_bobbing;
            return true;
        case menu_action::cycle_gui_scale:
            opts.gui_scale = (opts.gui_scale + 1) & 3;
            return true;
        case menu_action::toggle_advanced_gl:
            opts.advanced_opengl = !opts.advanced_opengl;
            return true;
        case menu_action::cycle_brightness:
            opts.brightness = cycle_quarter(opts.brightness);
            return true;
        case menu_action::toggle_clouds:
            opts.clouds = !opts.clouds;
            return true;
        case menu_action::cycle_particles:
            opts.particles = (opts.particles + 1) % 3;
            return true;
        default:
            return false;
    }
}

bool apply_create_world_action(create_world_config& cfg, menu_action action) noexcept {
    switch (action) {
        case menu_action::cycle_game_mode:
            cfg.game_mode = (cfg.game_mode + 1) % 3;
            return true;
        case menu_action::toggle_structures:
            cfg.generate_structures = !cfg.generate_structures;
            return true;
        case menu_action::cycle_world_type:
            cfg.world_type = (cfg.world_type + 1) % 2;
            return true;
        default:
            return false;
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
    out << "fov:" << opts.fov << '\n';
    out << "gamma:" << opts.brightness << '\n';
    out << "viewDistance:" << opts.view_distance << '\n';
    out << "guiScale:" << opts.gui_scale << '\n';
    out << "particles:" << opts.particles << '\n';
    out << "bobView:" << (opts.view_bobbing ? "true" : "false") << '\n';
    out << "anaglyph3d:" << (opts.anaglyph_3d ? "true" : "false") << '\n';
    out << "advancedOpengl:" << (opts.advanced_opengl ? "true" : "false") << '\n';
    out << "fpsLimit:" << opts.limit_framerate << '\n';
    out << "difficulty:" << opts.difficulty << '\n';
    out << "fancyGraphics:" << (opts.fancy_graphics ? "true" : "false") << '\n';
    out << "ao:" << (opts.smooth_lighting ? "true" : "false") << '\n';
    out << "clouds:" << (opts.clouds ? "true" : "false") << '\n';
    out << "skin:" << opts.skin << '\n';
    out << "lastServer:" << opts.last_server << '\n';
    out << "lang:" << opts.lang << '\n';
    for (const auto& kb : opts.key_bindings) {
        out << "key_" << kb.first << ':' << kb.second << '\n';
    }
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
        if (key == "music") (void)parse_float_safe(val, opts.music);
        else if (key == "sound") (void)parse_float_safe(val, opts.sound);
        else if (key == "invertYMouse") opts.invert_y_mouse = (val == "true");
        else if (key == "mouseSensitivity") (void)parse_float_safe(val, opts.mouse_sensitivity);
        else if (key == "fov") (void)parse_float_safe(val, opts.fov);
        else if (key == "gamma") (void)parse_float_safe(val, opts.brightness);
        else if (key == "viewDistance") (void)parse_int_safe(val, opts.view_distance);
        else if (key == "guiScale") (void)parse_int_safe(val, opts.gui_scale);
        else if (key == "particles") (void)parse_int_safe(val, opts.particles);
        else if (key == "bobView") opts.view_bobbing = (val == "true");
        else if (key == "anaglyph3d") opts.anaglyph_3d = (val == "true");
        else if (key == "advancedOpengl") opts.advanced_opengl = (val == "true");
        else if (key == "fpsLimit") (void)parse_int_safe(val, opts.limit_framerate);
        else if (key == "difficulty") (void)parse_int_safe(val, opts.difficulty);
        else if (key == "fancyGraphics") opts.fancy_graphics = (val == "true");
        else if (key == "ao") opts.smooth_lighting = (val == "true");
        else if (key == "clouds") opts.clouds = (val == "true");
        else if (key == "skin" && !val.empty()) opts.skin = val;
        else if (key == "lastServer") opts.last_server = val;
        else if (key == "lang" && !val.empty()) opts.lang = val;
        else if (key.size() > 4U && key.compare(0U, 4U, "key_") == 0) {
            int code = 0;
            if (parse_int_safe(val, code)) {
                const std::string desc = key.substr(4U);
                bool updated = false;
                for (auto& kb : opts.key_bindings) {
                    if (kb.first == desc) {
                        kb.second = code;
                        updated = true;
                        break;
                    }
                }
                if (!updated) {
                    opts.key_bindings.emplace_back(desc, code);
                }
            }
        }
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
    std::vector<std::string> out;
    std::error_code ec;
    if (!std::filesystem::exists(worlds_root, ec) || !std::filesystem::is_directory(worlds_root, ec)) {
        return out;
    }
    for (const auto& entry : std::filesystem::directory_iterator(worlds_root, ec)) {
        if (entry.is_directory(ec)) {
            out.push_back(entry.path().filename().string());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string sanitize_world_folder_name(const std::string& name) {
    std::string out;
    out.reserve(name.size());
    for (const char ch : name) {
        const auto u = static_cast<unsigned char>(ch);
        if (std::isalnum(u) || ch == '_' || ch == '-' || ch == ' ') {
            out.push_back(ch);
        } else {
            out.push_back('_');
        }
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
        out.pop_back();
    }
    if (out.empty()) {
        return "New World";
    }
    return out;
}

bool create_world_directory(const std::string& worlds_root, const std::string& folder_name) {
    std::error_code ec;
    const std::string safe = sanitize_world_folder_name(folder_name);
    const std::filesystem::path dir = std::filesystem::path(worlds_root) / safe;
    std::filesystem::create_directories(dir, ec);
    return !ec && std::filesystem::is_directory(dir, ec);
}

bool delete_world_directory(const std::string& worlds_root, const std::string& folder_name) {
    std::error_code ec;
    const std::string safe = sanitize_world_folder_name(folder_name);
    const std::filesystem::path dir = std::filesystem::path(worlds_root) / safe;
    if (!std::filesystem::exists(dir, ec)) {
        return false;
    }
    (void)std::filesystem::remove_all(dir, ec);
    return !ec;
}

int container_slot_count(container_kind kind) noexcept {
    switch (kind) {
        case container_kind::inventory:  return 36;
        case container_kind::crafting:   return 10;
        case container_kind::furnace:    return 3;
        case container_kind::chest:      return 27;
        case container_kind::enchanting: return 1;
        case container_kind::brewing:    return 4;
    }
    return 0;
}


std::vector<ui_list_row> layout_list_rows(
    const std::vector<std::string>& labels,
    const std::vector<std::string>& sublabels,
    std::size_t selected_index,
    float viewport_w,
    float viewport_h,
    std::size_t max_visible) {
    std::vector<ui_list_row> out;
    const float row_w = std::min(viewport_w - 40.0F, 300.0F);
    const float row_h = 22.0F;
    const float gap = 3.0F;
    const float x = (viewport_w - row_w) * 0.5F;
    const float start_y = viewport_h * 0.24F;
    const std::size_t count = std::min(labels.size(), max_visible);
    out.reserve(count);
    for (std::size_t i = 0U; i < count; ++i) {
        const std::string sub = (i < sublabels.size()) ? sublabels[i] : std::string{};
        out.push_back(ui_list_row{
            i, labels[i], sub, x,
            start_y + static_cast<float>(i) * (row_h + gap),
            row_w, row_h, (i == selected_index)});
    }
    return out;
}

std::vector<ui_text_field> layout_text_fields(
    screen_kind screen,
    float viewport_w,
    float viewport_h,
    const create_world_config& cw,
    const std::string& server_name_input,
    const std::string& server_ip_input,
    std::size_t focused_field_id) {
    std::vector<ui_text_field> fields;
    const float fw = 200.0F;
    const float fh = 20.0F;
    const float fx = (viewport_w - fw) * 0.5F;
    const float base_y = viewport_h * 0.16F;
    if (screen == screen_kind::create_world) {
        fields.push_back(ui_text_field{0U, "World Name", cw.name, fx, base_y, fw, fh, focused_field_id == 0U});
        fields.push_back(ui_text_field{1U, "Seed for the World Generator", cw.seed, fx, base_y + 38.0F, fw, fh, focused_field_id == 1U});
    } else if (screen == screen_kind::direct_connect) {
        fields.push_back(ui_text_field{0U, "Server Address", server_ip_input, fx, base_y + 24.0F, fw, fh, focused_field_id == 0U});
    } else if (screen == screen_kind::add_server) {
        fields.push_back(ui_text_field{0U, "Server Name", server_name_input, fx, base_y, fw, fh, focused_field_id == 0U});
        fields.push_back(ui_text_field{1U, "Server Address", server_ip_input, fx, base_y + 38.0F, fw, fh, focused_field_id == 1U});
    }
    return fields;
}

std::vector<keybind_entry> default_keybinds() {
    return {
        {"Forward",     "W",      87},
        {"Left",        "A",      65},
        {"Back",        "S",      83},
        {"Right",       "D",      68},
        {"Jump",        "SPACE",  32},
        {"Sneak",       "LSHIFT", 340},
        {"Drop",        "Q",      81},
        {"Inventory",   "E",      69},
        {"Chat",        "T",      84},
        {"Player List", "TAB",    258},
    };
}

std::vector<ui_button> layout_controls_buttons(
    const std::vector<keybind_entry>& binds,
    std::optional<std::size_t> rebinding_index,
    float viewport_w,
    float viewport_h) {
    std::vector<ui_button> out;
    out.reserve(binds.size());
    const float bw = 150.0F;
    const float bh = 20.0F;
    const float gap = 5.0F;
    const float cx = viewport_w * 0.5F;
    const float start_y = viewport_h * 0.24F;
    for (std::size_t i = 0U; i < binds.size(); ++i) {
        const float col_x = ((i & 1U) == 0U) ? (cx - bw - 5.0F) : (cx + 5.0F);
        const float row_y = start_y + static_cast<float>(i / 2U) * (bh + gap);
        std::string label = binds[i].action_name + ": ";
        if (rebinding_index.has_value() && *rebinding_index == i) {
            label += "> " + binds[i].key_name + " <";
        } else {
            label += binds[i].key_name;
        }
        out.push_back(ui_button{menu_action::none, std::move(label), col_x, row_y, bw, bh});
    }
    return out;
}

}  // namespace mc125::ui

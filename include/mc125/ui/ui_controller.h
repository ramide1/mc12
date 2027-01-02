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
    texture_packs = 10,
    quit_game = 11,
    // Pause menu
    achievements = 12,
    statistics = 13,
    // World select
    play_selected_world = 14,
    create_world = 15,
    rename_world = 16,
    delete_world = 17,
    recreate_world = 18,
    // Create world
    cycle_game_mode = 19,
    toggle_structures = 20,
    cycle_world_type = 21,
    confirm_create_world = 22,
    // Multiplayer / server list
    join_server = 23,
    direct_connect = 24,
    add_server = 25,
    delete_server = 26,
    refresh_servers = 27,
    // Options
    cycle_music = 28,
    cycle_sound = 29,
    toggle_invert_y = 30,
    cycle_sensitivity = 31,
    cycle_fov = 32,
    cycle_difficulty = 33,
    open_video_settings = 34,
    open_controls = 35,
    open_language = 36,
    // Video settings
    toggle_fancy_graphics = 37,
    cycle_view_distance = 38,
    cycle_performance = 39,
    toggle_anaglyph = 40,
    toggle_bobbing = 41,
    cycle_gui_scale = 42,
    toggle_advanced_gl = 43,
    cycle_brightness = 44,
    toggle_clouds = 45,
    cycle_particles = 46,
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

// Vanilla MC 1.2.5 options.txt persistence.
struct game_options {
    float music{1.0F};
    float sound{1.0F};
    bool invert_y_mouse{false};
    float mouse_sensitivity{0.5F};
    int view_distance{1};        // 0=Far, 1=Normal, 2=Short, 3=Tiny
    float fov{0.0F};             // 0.0 -> Normal (70 deg), 1.0 -> Quake Pro (110 deg)
    bool smooth_lighting{true};  // ao
    int gui_scale{0};            // 0=Auto, 1=Small, 2=Normal, 3=Large
    bool fancy_graphics{true};
    bool view_bobbing{true};
    bool anaglyph_3d{false};
    bool advanced_opengl{false};
    int difficulty{2};           // 0=Peaceful, 1=Easy, 2=Normal, 3=Hard
    int limit_framerate{1};      // 0=Max FPS, 1=Balanced, 2=Power saver
    float brightness{0.5F};      // gamma (0.0=Moody .. 1.0=Bright)
    bool clouds{true};
    int particles{0};            // 0=All, 1=Decreased, 2=Minimal
    std::string skin{"Default"};
    std::string last_server{};
    std::string lang{"en_US"};
    std::vector<std::pair<std::string, int>> key_bindings{};
};

// Create New World configuration matching vanilla MC 1.2.5 GuiCreateWorld.
struct create_world_config {
    std::string name{"New World"};
    std::string seed{};
    int game_mode{0};            // 0=Survival, 1=Creative, 2=Hardcore
    bool generate_structures{true};
    int world_type{0};           // 0=Default, 1=Superflat
};

// Generates centered clickable buttons for the active menu screen.
// When opts/cw are provided, option and create-world buttons display live values.
[[nodiscard]] std::vector<ui_button> layout_screen_buttons(
    screen_kind screen,
    float viewport_w,
    float viewport_h,
    const game_options* opts = nullptr,
    const create_world_config* cw = nullptr);

// Applies a menu_action directly to screen_manager.
void apply_menu_action(screen_manager& screens, menu_action action) noexcept;

// Mutates game_options for option/video-setting toggle & cycle actions.
// Returns true if game_options changed.
bool apply_option_action(game_options& opts, menu_action action) noexcept;

// Mutates create_world_config for create-world toggle & cycle actions.
// Returns true if create_world_config changed.
bool apply_create_world_action(create_world_config& cfg, menu_action action) noexcept;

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

[[nodiscard]] bool save_options_txt(const std::string& path, const game_options& opts);
[[nodiscard]] bool load_options_txt(const std::string& path, game_options& opts);

// Vanilla MC 1.2.5 servers.dat NBT list entry.
struct server_entry {
    std::string name;
    std::string ip;
};

[[nodiscard]] bool save_servers_dat(const std::string& path, const std::vector<server_entry>& servers);
[[nodiscard]] bool load_servers_dat(const std::string& path, std::vector<server_entry>& servers);

// World directory management (e.g. "./saves").
[[nodiscard]] std::vector<std::string> scan_world_directories(const std::string& worlds_root);
[[nodiscard]] std::string sanitize_world_folder_name(const std::string& name);
[[nodiscard]] bool create_world_directory(const std::string& worlds_root, const std::string& folder_name);
[[nodiscard]] bool delete_world_directory(const std::string& worlds_root, const std::string& folder_name);

// Interactive container overlay kinds (matching vanilla MC 1.2.5 stations).
enum class container_kind : std::uint8_t {
    inventory = 0,
    crafting = 58,
    furnace = 61,
    chest = 54,
    enchanting = 116,
    brewing = 117,
};

[[nodiscard]] int container_slot_count(container_kind kind) noexcept;


// Scrollable slot list row (used by Select World and Multiplayer server list).
struct ui_list_row {
    std::size_t index{0U};
    std::string label;
    std::string sublabel;
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
    bool selected{false};

    [[nodiscard]] bool hit_test(float px, float py) const noexcept {
        return px >= x && px <= (x + width) && py >= y && py <= (y + height);
    }
};

[[nodiscard]] std::vector<ui_list_row> layout_list_rows(
    const std::vector<std::string>& labels,
    const std::vector<std::string>& sublabels,
    std::size_t selected_index,
    float viewport_w,
    float viewport_h,
    std::size_t max_visible = 5U);

// Editable text input field for Create World, Direct Connect, and Add Server.
struct ui_text_field {
    std::size_t id{0U};
    std::string label;
    std::string value;
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
    bool focused{false};

    [[nodiscard]] bool hit_test(float px, float py) const noexcept {
        return px >= x && px <= (x + width) && py >= y && py <= (y + height);
    }
};

[[nodiscard]] std::vector<ui_text_field> layout_text_fields(
    screen_kind screen,
    float viewport_w,
    float viewport_h,
    const create_world_config& cw,
    const std::string& server_name_input,
    const std::string& server_ip_input,
    std::size_t focused_field_id);

// Controls screen keybinding entry.
struct keybind_entry {
    std::string action_name;
    std::string key_name;
    int key_code{0};
};

[[nodiscard]] std::vector<keybind_entry> default_keybinds();
[[nodiscard]] std::vector<ui_button> layout_controls_buttons(
    const std::vector<keybind_entry>& binds,
    std::optional<std::size_t> rebinding_index,
    float viewport_w,
    float viewport_h);

}  // namespace mc125::ui

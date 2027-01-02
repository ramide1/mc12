#include "mc125/assets/zip_reader.h"
#include "mc125/client/session.h"
#include "mc125/client/tcp_client.h"
#include "mc125/input/input_state.h"
#ifdef MC125_HAVE_SDL2
#include "mc125/platform/sdl_window.h"
#else
#include "mc125/platform/glfw_window.h"
#endif
#include "mc125/registries/items.h"
#include "mc125/render/chunk_mesher.h"
#include "mc125/render/mob_models.h"
#include "mc125/render/render_backend.h"
#include "mc125/assets/texture_loader.h"
#include "mc125/render/vulkan_backend.h"
#include "mc125/render/renderer.h"
#include "mc125/render/ui_mesh.h"
#include "mc125/ui/ui_controller.h"
#include "mc125/world/block_ticks.h"
#include "mc125/world/enchant_potion.h"
#include "mc125/world/minecart.h"
#include "mc125/world/tools.h"
#include "mc125/world/weather.h"
#include "mc125/world/worldgen.h"
#include "mc125/world/worldgen.h"
#include "mc125/world/crafting.h"
#include "mc125/world/furnace.h"
#include "mc125/world/item_drops.h"
#include "mc125/world/mobs.h"
#include "mc125/audio/sound_engine.h"
#include "mc125/world/particles.h"
#include "mc125/world/player_vitals.h"
#include "mc125/world/inventory.h"
#include "mc125/world/local_world.h"
#include "mc125/world/physics.h"
#include "mc125/world/raycast.h"
#include "mc125/world/tick_clock.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {

#ifdef MC125_HAVE_SDL2
using app_window = mc125::platform::sdl_window;
#else
using app_window = mc125::platform::glfw_window;
#endif

constexpr float pi_f = 3.14159265358979323846F;

void apply_camera_input(const mc125::input::input_state& input, float dt,
                        double& x, double& y, double& z, float& yaw, float& pitch) noexcept {
    constexpr float look_speed_deg = 90.0F;
    constexpr float move_speed = 6.0F;

    yaw += input.look_yaw_delta * look_speed_deg * dt;
    pitch = std::clamp(pitch + input.look_pitch_delta * look_speed_deg * dt, -89.0F, 89.0F);

    const float yaw_rad = yaw * (pi_f / 180.0F);
    const float fx = -std::sin(yaw_rad);
    const float fz = std::cos(yaw_rad);
    const float rx = std::cos(yaw_rad);
    const float rz = std::sin(yaw_rad);

    const float speed = move_speed * (input.sprint ? 1.5F : 1.0F) * dt;
    x += static_cast<double>((fx * input.move_forward + rx * input.move_strafe) * speed);
    z += static_cast<double>((fz * input.move_forward + rz * input.move_strafe) * speed);
    if (input.jump) y += static_cast<double>(speed);
    if (input.sneak) y -= static_cast<double>(speed);
}


mc125::render::hud_state make_hud_state(const mc125::world::hotbar& hb,
                                        std::int16_t health = 20,
                                        std::int16_t food = 20) noexcept {
    mc125::render::hud_state hud;
    hud.selected_slot = hb.selected_index();
    hud.health = health;
    hud.food = food;
    for (std::size_t i = 0; i < mc125::world::hotbar::slot_count; ++i) {
        hud.slot_occupied[i] = !hb.at(i).empty();
        hud.slot_item_id[i] = hb.at(i).empty() ? static_cast<std::int16_t>(-1) : hb.at(i).item_id;
        hud.slot_count[i] = hb.at(i).empty() ? static_cast<std::uint8_t>(0) : hb.at(i).count;
    }
    return hud;
}

std::int8_t face_from_normal(std::int32_t nx, std::int32_t ny, std::int32_t nz) noexcept {
    if (ny < 0) return 0;  // -Y
    if (ny > 0) return 1;  // +Y
    if (nz < 0) return 2;  // -Z
    if (nz > 0) return 3;  // +Z
    if (nx < 0) return 4;  // -X
    if (nx > 0) return 5;  // +X
    return 1;
}

int run_ping(const std::string& host, std::uint16_t port) {
    const auto res = mc125::client::tcp_client::server_list_ping(host, port);
    if (!res) {
        std::cerr << "Ping failed for " << host << ":" << port << '\n';
        return 1;
    }
    std::cout << "MOTD: " << res->motd << '\n'
              << "Players: " << res->online_players << "/" << res->max_players << '\n';
    return 0;
}

int run_connect(const std::string& host, std::uint16_t port, const std::string& username,
                std::size_t max_packets) {
    mc125::client::client_session session;
    session.set_callbacks(mc125::client::session_callbacks{
        [](const std::string& msg) { std::cout << "Chat: " << msg << '\n'; },
        [&session](std::int32_t cx, std::int32_t cz) {
            std::cout << "MapChunk (" << cx << ", " << cz << ") loaded="
                      << session.world().loaded_chunk_count()
                      << " block(0,0,0)=" << session.world().get_block_id(0, 0, 0) << '\n';
        },
        [](const std::string& reason) { std::cout << "Server disconnect: " << reason << '\n'; },
    });

    std::string err;
    if (!session.connect_and_login(host, port, username, err)) {
        std::cerr << err << '\n';
        return 1;
    }

    const auto& p = session.player();
    std::cout << "Logged in: entity_id=" << p.entity_id
              << " level_type=" << p.level_type
              << " dimension=" << p.dimension
              << " max_players=" << static_cast<int>(p.max_players) << '\n';

    std::size_t handled = 0;
    bool server_disconnected = false;
    while (max_packets == 0U || handled < max_packets) {
        const auto status = session.poll_next_packet(err);
        if (status == mc125::client::poll_status::disconnected) {
            server_disconnected = true;
            break;
        }
        if (status == mc125::client::poll_status::error) {
            std::cerr << "Protocol error: " << err << '\n';
            return 1;
        }
        if (status == mc125::client::poll_status::unhandled_packet) {
            std::cout << err << '\n';
            break;
        }
        ++handled;
    }
    if (!server_disconnected) {
        (void)session.send_disconnect("Client finished");
        session.disconnect();
    }

    std::cout << "Session summary: time=" << session.player().world_time
              << " spawn=(" << session.player().spawn_x << ","
              << session.player().spawn_y << ","
              << session.player().spawn_z << ")"
              << " block(0,0,0)=" << session.world().get_block_id(0, 0, 0)
              << " meta=" << static_cast<int>(session.world().get_metadata(0, 0, 0))
              << '\n';
    return 0;
}

struct play_options {
    std::string assets_path;
    std::string username{"Steve"};
    std::string renderer{"auto"};
    int width{1280};
    int height{720};
    std::size_t max_frames{0};
    std::int64_t seed{0};
    std::string terrain{"procedural"};
    bool start_on_title{false};
};

std::string load_portable_username(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return "Steve";
    }
    std::string line;
    if (!std::getline(in, line)) {
        return "Steve";
    }
    const auto is_space = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    while (!line.empty() && is_space(static_cast<unsigned char>(line.front()))) {
        line.erase(line.begin());
    }
    while (!line.empty() && is_space(static_cast<unsigned char>(line.back()))) {
        line.pop_back();
    }
    return line.empty() ? std::string("Steve") : line;
}

std::optional<std::pair<std::string, std::uint16_t>> load_portable_server(
    const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return std::nullopt;
    }
    std::string line;
    if (!std::getline(in, line)) {
        return std::nullopt;
    }
    const auto is_space = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    while (!line.empty() && is_space(static_cast<unsigned char>(line.front()))) {
        line.erase(line.begin());
    }
    while (!line.empty() && is_space(static_cast<unsigned char>(line.back()))) {
        line.pop_back();
    }
    if (line.empty()) {
        return std::nullopt;
    }
    const std::size_t colon = line.rfind(':');
    if (colon == std::string::npos) {
        return std::make_pair(line, std::uint16_t{25565});
    }
    const std::string host = line.substr(0U, colon);
    const std::string port_str = line.substr(colon + 1U);
    if (host.empty()) {
        return std::nullopt;
    }
    const int parsed = std::atoi(port_str.c_str());
    const std::uint16_t port = (parsed > 0 && parsed <= 65535)
        ? static_cast<std::uint16_t>(parsed)
        : std::uint16_t{25565};
    return std::make_pair(host, port);
}

std::string find_portable_assets() {
    static constexpr const char* k_candidates[] = {
        "assets.zip",
        "assets/assets.zip",
        "minecraft.jar",
        "assets/minecraft.jar",
    };
    for (const char* candidate : k_candidates) {
        std::error_code ec;
        if (std::filesystem::exists(candidate, ec) && !ec) {
            return candidate;
        }
    }
    return {};
}

bool setup_visual_renderer(
    app_window& window,
    mc125::render::renderer& r,
    const play_options& opts,
    std::unique_ptr<mc125::render::vulkan_render_backend>* out_vk = nullptr) {
    if (!window.create(opts.width, opts.height, "MC 1.2.5 Clean-Room")) {
        std::cerr << "Failed to create GLFW/OpenGL window. "
                  << "Rebuild with -DMC125_ENABLE_GLFW=ON to enable visual mode.\n";
        return false;
    }
    const auto req_enum = (opts.renderer == "vulkan") ? mc125::render::requested_renderer::vulkan : ((opts.renderer == "opengl") ? mc125::render::requested_renderer::opengl : mc125::render::requested_renderer::auto_select);
    const auto requested_api = mc125::render::select_graphics_api(req_enum, mc125::render::vulkan_render_backend::probe_support(), true);
    if (requested_api == mc125::render::graphics_api::vulkan) {
        auto vk_backend = mc125::render::create_render_backend(mc125::render::graphics_api::vulkan);
        if (vk_backend && vk_backend->api() == mc125::render::graphics_api::vulkan &&
            vk_backend->init(0, 0)) {
            auto* vk = static_cast<mc125::render::vulkan_render_backend*>(vk_backend.get());
            std::cout << "Vulkan initialized: " << vk->device_name()
                      << " (spirv=" << (vk->has_shader_modules() ? "on" : "off")
                      << ", queue_family=" << vk->graphics_queue_family() << ")\n";
#ifdef MC125_HAVE_SDL2
            (void)out_vk;
#else
            void* surface = nullptr;
            if (window.create_vulkan_surface(vk->instance(), &surface)) {
                (void)vk->init_swapchain(surface,
                                         static_cast<std::uint32_t>(opts.width),
                                         static_cast<std::uint32_t>(opts.height));
                if (vk->has_swapchain() && !opts.assets_path.empty()) {
                    if (const auto archive = mc125::assets::zip_reader::open_file(opts.assets_path)) {
                        if (const auto atlas = mc125::assets::load_terrain_atlas(*archive)) {
                            (void)vk->upload_terrain_texture(*atlas);
                        }
                    }
                }
                if (out_vk != nullptr && vk->has_swapchain() && vk->has_pipeline()) {
                    out_vk->reset(static_cast<mc125::render::vulkan_render_backend*>(
                        vk_backend.release()));
                }
            }
#endif
        } else {
            std::cout << "Vulkan unavailable; falling back to OpenGL\n";
        }
    }

    if (!r.init(window.gl_major(), window.gl_minor())) {
        std::cerr << "Failed to initialize renderer for OpenGL "
                  << window.gl_major() << "." << window.gl_minor() << '\n';
        return false;
    }
    std::cout << "OpenGL " << window.gl_major() << "." << window.gl_minor()
              << " -> backend: " << mc125::render::backend_name(r.active_backend()) << '\n';

    if (!opts.assets_path.empty()) {
        const auto archive = mc125::assets::zip_reader::open_file(opts.assets_path);
        if (!archive) {
            std::cerr << "Warning: could not open assets archive: " << opts.assets_path << '\n';
        } else {
            if (r.load_terrain_from_zip(*archive)) {
                std::cout << "Loaded terrain.png: " << r.terrain_width()
                          << "x" << r.terrain_height() << '\n';
            } else {
                std::cerr << "Warning: terrain.png missing or invalid in " << opts.assets_path << '\n';
            }
            if (r.load_font_from_zip(*archive)) {
                std::cout << "Loaded font/default.png\n";
            }
            if (r.load_ui_background_from_zip(*archive)) {
                std::cout << "Loaded gui/background.png\n";
            }
            if (r.load_title_logo_from_zip(*archive)) {
                std::cout << "Loaded title/mclogo.png\n";
            }
            if (r.load_gui_from_zip(*archive)) {
                std::cout << "Loaded gui/gui.png\n";
            }
            if (r.load_icons_from_zip(*archive)) {
                std::cout << "Loaded gui/icons.png\n";
            }
            if (r.load_inventory_from_zip(*archive)) {
                std::cout << "Loaded gui/inventory.png\n";
            }
        }
    }
    return true;
}

int run_play(const std::string& host, std::uint16_t port, const std::string& username,
             const play_options& opts) {
    app_window window;
    mc125::render::renderer r;
    std::unique_ptr<mc125::render::vulkan_render_backend> active_vk;
    if (!setup_visual_renderer(window, r, opts, &active_vk)) {
        return 1;
    }

    using chunk_key = std::pair<std::int32_t, std::int32_t>;
    std::set<chunk_key> dirty_chunks;
    std::map<chunk_key, mc125::render::chunk_mesh> chunk_meshes;

    mc125::client::client_session session;
    session.set_callbacks(mc125::client::session_callbacks{
        [](const std::string& msg) { std::cout << "Chat: " << msg << '\n'; },
        [&dirty_chunks](std::int32_t cx, std::int32_t cz) {
            dirty_chunks.insert(chunk_key{cx, cz});
            dirty_chunks.insert(chunk_key{cx - 1, cz});
            dirty_chunks.insert(chunk_key{cx + 1, cz});
            dirty_chunks.insert(chunk_key{cx, cz - 1});
            dirty_chunks.insert(chunk_key{cx, cz + 1});
        },
        [](const std::string& reason) { std::cout << "Server disconnect: " << reason << '\n'; },
    });

    std::string err;
    if (!session.connect_and_login(host, port, username, err)) {
        std::cerr << err << '\n';
        return 1;
    }

    mc125::input::input_state input{};
    std::vector<mc125::render::chunk_mesh> frame_meshes;
    double cam_x = session.player().x;
    double cam_y = session.player().y > 0.0 ? session.player().y : static_cast<double>(session.player().spawn_y);
    double cam_z = session.player().z;
    float cam_yaw = session.player().yaw;
    float cam_pitch = session.player().pitch;
    mc125::ui::game_options game_opts;
    (void)mc125::ui::load_options_txt("options.txt", game_opts);
    mc125::ui::screen_manager mp_screens(mc125::ui::screen_kind::playing);
    bool prev_smooth_lighting_mp = game_opts.smooth_lighting;
    bool prev_pause_mp = false;
    bool mp_running = true;
    bool station_open = false;
    bool prev_toggle_crafting_mp = false;
    std::int16_t next_mp_action = 1;
    bool prev_primary = false;
    bool prev_secondary = false;
    auto last_time = std::chrono::steady_clock::now();
    std::size_t frames = 0;

    while (mp_running && !window.should_close() && (opts.max_frames == 0U || frames < opts.max_frames)) {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::clamp(
            std::chrono::duration<float>(now - last_time).count(), 0.0F, 0.1F);
        last_time = now;

        // Non-blocking drain of incoming protocol 29 packets
        for (std::size_t drained = 0; drained < 64U && session.has_pending_data(0); ++drained) {
            const auto st = session.poll_next_packet(err);
            if (st == mc125::client::poll_status::disconnected ||
                st == mc125::client::poll_status::error) {
                break;
            }
            if (st == mc125::client::poll_status::unhandled_packet) {
                break;
            }
        }

        input = mc125::input::input_state{};
        window.poll_events(input);
        const bool pause_edge_mp = input.toggle_pause && !prev_pause_mp;
        prev_pause_mp = input.toggle_pause;
        if (pause_edge_mp) {
            if (station_open) {
                station_open = false;
            } else {
                mp_screens.toggle_pause();
            }
        }
        const int mp_gui_sf = mc125::render::renderer::effective_gui_scale(
            opts.width, opts.height, game_opts.gui_scale);
        const int mp_gui_w_i = std::max(1, opts.width / mp_gui_sf);
        const int mp_gui_h_i = std::max(1, opts.height / mp_gui_sf);
        const float mp_gui_w = static_cast<float>(mp_gui_w_i);
        const float mp_gui_h = static_cast<float>(mp_gui_h_i);
        const float mp_gui_mx = input.cursor_x / static_cast<float>(mp_gui_sf);
        const float mp_gui_my = input.cursor_y / static_cast<float>(mp_gui_sf);
        if (!mp_screens.captures_cursor() && input.ui_click) {
            const auto btns = mc125::ui::layout_screen_buttons(
                mp_screens.current(), mp_gui_w, mp_gui_h, &game_opts);
            for (const auto& btn : btns) {
                if (mp_gui_mx >= btn.x && mp_gui_mx <= btn.x + btn.width &&
                    mp_gui_my >= btn.y && mp_gui_my <= btn.y + btn.height) {
                    if (mc125::ui::apply_option_action(game_opts, btn.action)) {
                        (void)mc125::ui::save_options_txt("options.txt", game_opts);
                        break;
                    }
                    if (btn.action == mc125::ui::menu_action::quit_to_title ||
                        btn.action == mc125::ui::menu_action::quit_game) {
                        mp_running = false;
                        break;
                    }
                    mc125::ui::apply_menu_action(mp_screens, btn.action);
                    break;
                }
            }
        }

        const bool mp_active = mp_screens.captures_cursor() && !station_open;
        const float sens_scale_mp = 0.5F + game_opts.mouse_sensitivity;
        const float y_sign_mp = game_opts.invert_y_mouse ? -1.0F : 1.0F;
        if (mp_active) {
            input.look_yaw_delta *= sens_scale_mp;
            input.look_pitch_delta *= sens_scale_mp * y_sign_mp;
        }
        const bool moved = mp_active &&
                           (input.move_forward != 0.0F || input.move_strafe != 0.0F ||
                            input.jump || input.sneak ||
                            input.look_yaw_delta != 0.0F || input.look_pitch_delta != 0.0F);
        if (mp_active) {
            apply_camera_input(input, dt, cam_x, cam_y, cam_z, cam_yaw, cam_pitch);
        }
        if (moved && session.is_connected()) {
            (void)session.send_position_look();
        }

        if (input.hotbar_slot >= 0 && input.hotbar_slot < static_cast<std::int8_t>(mc125::world::hotbar::slot_count)) {
            const auto prev = session.hotbar().selected_index();
            session.hotbar_mut().select(static_cast<std::size_t>(input.hotbar_slot));
            if (session.hotbar().selected_index() != prev && session.is_connected()) {
                (void)session.send_held_item_change(mc125::protocol::pkt_held_item_change{
                    static_cast<std::int16_t>(session.hotbar().selected_index())});
            }
        } else if (input.hotbar_scroll != 0) {
            const auto prev = session.hotbar().selected_index();
            session.hotbar_mut().scroll(input.hotbar_scroll);
            if (session.hotbar().selected_index() != prev && session.is_connected()) {
                (void)session.send_held_item_change(mc125::protocol::pkt_held_item_change{
                    static_cast<std::int16_t>(session.hotbar().selected_index())});
            }
        }

        const bool toggle_craft_mp = input.toggle_crafting && !prev_toggle_crafting_mp;
        prev_toggle_crafting_mp = input.toggle_crafting;
        if (toggle_craft_mp) {
            station_open = !station_open;
        }
        if (station_open && (input.ui_click || input.ui_right_click) && session.is_connected()) {
            const float grid_x = (static_cast<float>(opts.width) - 9.0F * 36.0F) * 0.5F;
            const float grid_y = (static_cast<float>(opts.height) - 4.0F * 36.0F) * 0.5F;
            if (const auto slot = mc125::ui::hit_test_inventory_slot(
                    input.cursor_x, input.cursor_y, grid_x, grid_y)) {
                std::int16_t click_id = -1;
                std::int8_t click_cnt = 0;
                std::int16_t click_dmg = 0;
                if (*slot >= 36 && *slot <= 44) {
                    const auto& st = session.hotbar().at(static_cast<std::size_t>(*slot - 36));
                    if (!st.empty()) {
                        click_id = st.item_id;
                        click_cnt = static_cast<std::int8_t>(st.count);
                        click_dmg = st.damage;
                    }
                }
                const auto pkt = mc125::ui::build_window_click_packet(
                    0, *slot, input.ui_right_click, input.shift_held,
                    next_mp_action++, click_id, click_cnt, click_dmg);
                (void)session.send_window_click(pkt);
            }
        }
        window.set_cursor_captured(mp_screens.captures_cursor() && !station_open);

        const bool break_edge = mp_active && input.primary_action && !prev_primary;
        const bool place_edge = mp_active && input.secondary_action && !prev_secondary;
        prev_primary = input.primary_action;
        prev_secondary = input.secondary_action;

        if ((break_edge || place_edge) && session.is_connected()) {
            const double yaw_r = static_cast<double>(cam_yaw) * (static_cast<double>(pi_f) / 180.0);
            const double pitch_r = static_cast<double>(cam_pitch) * (static_cast<double>(pi_f) / 180.0);
            const double cos_p = std::cos(pitch_r);
            if (const auto hit = mc125::world::raycast_blocks(
                    session.world(), cam_x, cam_y, cam_z,
                    -std::sin(yaw_r) * cos_p, std::sin(pitch_r), std::cos(yaw_r) * cos_p, 5.0)) {
                const auto face = face_from_normal(hit->nx, hit->ny, hit->nz);
                if (break_edge) {
                    (void)session.send_digging(mc125::protocol::pkt_player_digging{
                        0, hit->x, static_cast<std::uint8_t>(hit->y), hit->z, face});
                    (void)session.send_digging(mc125::protocol::pkt_player_digging{
                        2, hit->x, static_cast<std::uint8_t>(hit->y), hit->z, face});
                } else {
                    const auto& held = session.hotbar().selected();
                    const std::int16_t id = held.empty() ? static_cast<std::int16_t>(-1) : held.item_id;
                    const std::int8_t cnt = held.empty() ? static_cast<std::int8_t>(0) : static_cast<std::int8_t>(held.count);
                    const std::int16_t dmg = held.empty() ? static_cast<std::int16_t>(0) : held.damage;
                    (void)session.send_block_placement(mc125::protocol::pkt_player_block_placement{
                        hit->x, static_cast<std::uint8_t>(hit->y), hit->z, face, id, cnt, dmg});
                }
            }
        }

        if (game_opts.smooth_lighting != prev_smooth_lighting_mp) {
            prev_smooth_lighting_mp = game_opts.smooth_lighting;
            for (const auto& kv : chunk_meshes) {
                dirty_chunks.insert(kv.first);
            }
        }
        if (!dirty_chunks.empty()) {
            const mc125::render::mesh_options mopts_mp{game_opts.smooth_lighting};
            for (const auto& key : dirty_chunks) {
                if (session.world().find_chunk(key.first, key.second) != nullptr) {
                    chunk_meshes[key] = mc125::render::build_chunk_mesh(
                        session.world(), key.first, key.second, mopts_mp);
                } else {
                    chunk_meshes.erase(key);
                }
            }
            dirty_chunks.clear();
        }

        frame_meshes.clear();
        frame_meshes.reserve(chunk_meshes.size() + 1U);
        for (const auto& kv : chunk_meshes) {
            frame_meshes.push_back(kv.second);
        }
        if (session.entities().size() > 0U) {
            frame_meshes.push_back(mc125::render::build_entity_mesh(session.entities()));
            for (const auto& [eid, ent] : session.entities().all()) {
                (void)eid;
                if (ent.kind == mc125::world::entity_kind::exp_orb) {
                    frame_meshes.push_back(mc125::render::build_non_mob_entity_mesh(
                        mc125::render::non_mob_entity_kind::exp_orb,
                        static_cast<float>(ent.x()), static_cast<float>(ent.y()), static_cast<float>(ent.z())));
                } else if (ent.kind == mc125::world::entity_kind::painting) {
                    frame_meshes.push_back(mc125::render::build_non_mob_entity_mesh(
                        mc125::render::non_mob_entity_kind::painting,
                        static_cast<float>(ent.x()), static_cast<float>(ent.y()), static_cast<float>(ent.z())));
                } else if (ent.kind == mc125::world::entity_kind::object) {
                    const auto kind = (ent.mob_type == 1)
                        ? mc125::render::non_mob_entity_kind::boat
                        : (ent.mob_type == 50)
                            ? mc125::render::non_mob_entity_kind::primed_tnt
                            : (ent.mob_type == 70 || ent.mob_type == 71)
                                ? mc125::render::non_mob_entity_kind::falling_block
                                : mc125::render::non_mob_entity_kind::minecart;
                    frame_meshes.push_back(mc125::render::build_non_mob_entity_mesh(
                        kind, static_cast<float>(ent.x()), static_cast<float>(ent.y()), static_cast<float>(ent.z())));
                }
            }
        }
        {
            const auto& held = session.hotbar().selected();
            const std::int16_t held_id = held.empty() ? static_cast<std::int16_t>(-1) : held.item_id;
            const float swing_phase = prev_primary ? 0.5F : 0.0F;
            const float walk_phase = moved ? static_cast<float>(frames) * 0.2F : 0.0F;
            frame_meshes.push_back(mc125::render::build_first_person_hand_mesh(swing_phase, walk_phase, held_id));
        }

        frame_meshes.push_back(mc125::render::build_sky_celestial_mesh(session.player().world_time));
        if (game_opts.clouds) {
            frame_meshes.push_back(
                mc125::render::build_clouds_mesh(session.player().world_time, game_opts.fancy_graphics));
        }

        const float bob_y_mp = (game_opts.view_bobbing && moved)
            ? std::abs(std::sin(static_cast<float>(frames) * 0.25F)) * 0.05F
            : 0.0F;
        mc125::render::camera cam;
        cam.x = static_cast<float>(cam_x);
        cam.y = static_cast<float>(cam_y) + bob_y_mp;
        cam.z = static_cast<float>(cam_z);
        cam.yaw_deg = cam_yaw;
        cam.pitch_deg = cam_pitch;
        cam.fov_deg = 70.0F + game_opts.fov * 40.0F;

        const auto mp_hud = make_hud_state(
            session.hotbar(), session.player().health, session.player().food);
        if (active_vk && active_vk->has_swapchain() && active_vk->has_pipeline()) {
            active_vk->set_world_time(session.player().world_time);
            active_vk->set_overlay_meshes(
                {mc125::render::build_hud_mesh(opts.width, opts.height, mp_hud)});
            active_vk->render_world(opts.width, opts.height, cam, frame_meshes);
        } else {
            r.set_world_time(session.player().world_time);
            r.set_anaglyph_3d(game_opts.anaglyph_3d);
            r.set_gui_scale(game_opts.gui_scale);
            (void)r.update_lightmap_texture(session.player().world_time, 0.0F, game_opts.brightness);
            r.render_frame(opts.width, opts.height, cam, frame_meshes);
            r.render_hud(opts.width, opts.height, mp_hud);
            if (!mp_screens.captures_cursor()) {
                const auto btns = mc125::ui::layout_screen_buttons(
                    mp_screens.current(), mp_gui_w, mp_gui_h, &game_opts);
                const auto mp_menu_layers = mc125::render::build_menu_overlay_layers(
                    mp_screens, btns, mp_gui_w, mp_gui_h);
                if (!mp_menu_layers.background.indices.empty()) {
                    r.render_overlay(mp_gui_w_i, mp_gui_h_i, mp_menu_layers.background, false);
                }
                if (!mp_menu_layers.text.indices.empty()) {
                    r.render_overlay(mp_gui_w_i, mp_gui_h_i, mp_menu_layers.text, true);
                }
            }
            window.swap_buffers();
        }
        if (!window.is_focused()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        ++frames;
    }

    (void)mc125::ui::save_options_txt("options.txt", game_opts);
    session.disconnect();
    return 0;
}

struct next_session_request {
    bool switch_world{false};
    bool join_server{false};
    std::string target{};
    std::uint16_t port{25565};
    play_options opts{};
};

int run_singleplayer(const std::string& world_dir, const play_options& opts,
                     next_session_request* next_req = nullptr) {
    app_window window;
    mc125::render::renderer r;
    std::unique_ptr<mc125::render::vulkan_render_backend> active_vk;
    if (!setup_visual_renderer(window, r, opts, &active_vk)) {
        return 1;
    }

    mc125::world::local_world lw;
    if (!lw.load_level_dat(world_dir)) {
        lw.set_name("Singleplayer World");
        lw.set_seed(opts.seed);
        lw.set_spawn(8, (opts.terrain == "flat") ? 6 : 74, 8);
        (void)lw.save_level_dat(world_dir);
    }

    using chunk_key = std::pair<std::int32_t, std::int32_t>;
    std::map<chunk_key, mc125::render::chunk_mesh> chunk_meshes;
    std::set<chunk_key> dirty_chunks;
    std::set<chunk_key> dirty_save_chunks;

    for (std::int32_t cz = -1; cz <= 1; ++cz) {
        for (std::int32_t cx = -1; cx <= 1; ++cx) {
            if (!lw.load_chunk_anvil(world_dir, cx, cz)) {
                if (opts.terrain == "flat") {
                    lw.generate_flat_chunk(cx, cz);
                } else {
                    lw.generate_terrain_chunk(cx, cz);
                }
                (void)lw.save_chunk_anvil(world_dir, cx, cz);
            }
            dirty_chunks.insert(chunk_key{cx, cz});
        }
    }

    auto floor_div_16 = [](std::int32_t v) noexcept {
        return (v >= 0) ? (v >> 4) : ((v - 15) / 16);
    };
    auto mark_block_dirty = [&](std::int32_t wx, std::int32_t wz) {
        const std::int32_t cx = floor_div_16(wx);
        const std::int32_t cz = floor_div_16(wz);
        dirty_save_chunks.insert(chunk_key{cx, cz});
        dirty_chunks.insert(chunk_key{cx, cz});
        dirty_chunks.insert(chunk_key{cx - 1, cz});
        dirty_chunks.insert(chunk_key{cx + 1, cz});
        dirty_chunks.insert(chunk_key{cx, cz - 1});
        dirty_chunks.insert(chunk_key{cx, cz + 1});
    };

    std::vector<mc125::render::chunk_mesh> frame_meshes;
    auto& hotbar = lw.player_hotbar();
    if (hotbar.selected().empty()) {
        (void)hotbar.add_item(4, 64);   // cobblestone
        (void)hotbar.add_item(3, 64);   // dirt
        (void)hotbar.add_item(89, 16);  // glowstone
    }
    mc125::world::player_body player{};
    player.x = lw.has_player_pos() ? lw.player_x() : (static_cast<double>(lw.spawn_x()) + 0.5);
    player.y = lw.has_player_pos() ? lw.player_y() : static_cast<double>(lw.spawn_y());
    player.z = lw.has_player_pos() ? lw.player_z() : (static_cast<double>(lw.spawn_z()) + 0.5);
    float cam_yaw = 0.0F;
    float cam_pitch = -10.0F;
    bool prev_primary = false;
    bool prev_secondary = false;
    mc125::world::tick_clock world_clock;
    mc125::world::block_tick_scheduler tick_scheduler;
    bool prev_toggle_crafting = false;
    bool prev_craft_action = false;
    std::uint8_t station_mode = 0;  // 0=none, 2=2x2 crafting, 3=3x3 table, 4=furnace
    std::tuple<std::int32_t, std::int32_t, std::int32_t> active_furnace_pos{0, 0, 0};
    auto& furnaces = lw.furnaces();
    mc125::world::item_drop_manager item_drops;
    mc125::world::entity_tracker drop_tracker;
    mc125::world::mob_manager mobs(lw.seed());
    mc125::world::player_vitals vitals;
    mc125::world::particle_manager particles;
    mc125::world::effect_tracker effects;
    std::vector<mc125::world::minecart_entity> carts;
    mc125::world::projectile_manager projectiles;
    mc125::world::fishing_bobber active_bobber;
    bool bobber_active = false;
    int bow_draw_ticks = 0;
    mc125::rng::java_random sp_rng(lw.seed());
    std::map<std::tuple<std::int32_t, std::int32_t, std::int32_t>, mc125::world::brewing_stand_state> brewing_stands;
    std::int32_t current_dim = 0;
    int portal_cooldown = 0;
    mc125::ui::screen_manager screens(opts.start_on_title ? mc125::ui::screen_kind::title : mc125::ui::screen_kind::playing);
    mc125::ui::chat_manager chat_log;
    mc125::ui::chat_input chat_in;
    mc125::ui::game_options sp_opts;
    (void)mc125::ui::load_options_txt("options.txt", sp_opts);
    mc125::ui::create_world_config sp_create_world;
    std::vector<std::string> sp_worlds = mc125::ui::scan_world_directories("saves");
    std::size_t sp_selected_world = 0U;
    std::vector<mc125::ui::server_entry> sp_servers;
    (void)mc125::ui::load_servers_dat("servers.dat", sp_servers);
    std::size_t sp_selected_server = 0U;
    std::string sp_srv_name_in;
    std::string sp_srv_ip_in;
    std::size_t sp_focused_field = 0U;
    std::vector<mc125::ui::keybind_entry> sp_keybinds = mc125::ui::default_keybinds();
    for (auto& kb : sp_keybinds) {
        for (const auto& saved : sp_opts.key_bindings) {
            if (saved.first == kb.action_name) {
                kb.key_code = saved.second;
                if (saved.second == ' ') {
                    kb.key_name = "SPACE";
                } else if (saved.second >= 0x20 && saved.second < 0x7F) {
                    kb.key_name = std::string(1U, static_cast<char>(saved.second));
                }
                break;
            }
        }
    }
    std::optional<std::size_t> sp_rebinding_idx;
    bool sp_renaming_world = false;
    std::string sp_rename_buf;
    bool prev_smooth_lighting = sp_opts.smooth_lighting;
    mc125::audio::sound_engine sound;
    sound.set_master_volume(sp_opts.sound);
    sound.set_music_volume(sp_opts.music);
    sound.set_backend(mc125::audio::create_default_audio_backend());
    mc125::assets::image_rgba8 terrain_atlas_fx;
    bool has_terrain_atlas_fx = false;
    if (const auto asset_zip = mc125::assets::zip_reader::open_file(opts.assets_path.empty() ? find_portable_assets() : opts.assets_path); asset_zip.has_value()) {
        if (const auto tbytes = asset_zip->read_entry("terrain.png"); tbytes.has_value()) {
            if (auto timg = mc125::assets::decode_png_rgba8(*tbytes); timg.has_value()) {
                terrain_atlas_fx = std::move(*timg);
                has_terrain_atlas_fx = true;
            }
        }
        if (r.load_terrain_from_zip(*asset_zip)) {
            std::cout << "Loaded terrain.png: " << r.terrain_width()
                      << "x" << r.terrain_height() << '\n';
        } else {
            std::cerr << "Warning: terrain.png missing or invalid in assets archive\n";
        }
        auto bank = std::make_shared<mc125::audio::sound_bank>();
        if (bank->load_from_zip(*asset_zip) > 0U) {
            sound.set_sound_bank(std::move(bank));
        }
    }
    mc125::world::weather_state sp_weather;
    mc125::world::player_inventory full_inv;
    int player_xp_total = 0;
    auto compute_xp_state = [](int total_xp, int& out_level, float& out_progress) noexcept {
        int level = 0;
        int rem = std::max(total_xp, 0);
        int req = 7;
        while (rem >= req) {
            rem -= req;
            ++level;
            req = 7 + ((level * 7) >> 1);  // MC 1.2.5 xpBarCap
        }
        out_level = level;
        out_progress = static_cast<float>(rem) / static_cast<float>(req);
    };
    double prev_player_y = player.y;
    bool mining_active = false;
    std::int32_t mining_x = 0;
    std::int32_t mining_y = 0;
    std::int32_t mining_z = 0;
    float mining_elapsed_s = 0.0F;
    (void)mobs.spawn(mc125::world::mob_type::pig, player.x + 4.0, player.y, player.z + 4.0);
    (void)mobs.spawn(mc125::world::mob_type::sheep, player.x - 4.0, player.y, player.z + 3.0);
    auto schedule_block_updates = [&](std::int32_t bx, std::int32_t by, std::int32_t bz) {
        constexpr std::int32_t k_dirs[7][3] = {
            {0, 0, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}
        };
        for (const auto& d : k_dirs) {
            const auto nx = bx + d[0];
            const auto ny = by + d[1];
            const auto nz = bz + d[2];
            if (ny < 0 || ny >= 256) continue;
            const auto nid = lw.world().get_block_id(nx, ny, nz);
            if (mc125::world::is_water_block(nid)) {
                tick_scheduler.schedule(nx, ny, nz, nid, mc125::world::water_tick_delay);
            } else if (mc125::world::is_lava_block(nid)) {
                tick_scheduler.schedule(nx, ny, nz, nid, mc125::world::lava_tick_delay);
            } else if (nid == mc125::world::block_redstone_torch_off ||
                       nid == mc125::world::block_redstone_torch_on) {
                tick_scheduler.schedule(nx, ny, nz, nid, mc125::world::redstone_torch_tick_delay);
            } else if (nid == mc125::world::block_redstone_wire) {
                tick_scheduler.schedule(nx, ny, nz, nid, 1);
            } else if (nid == mc125::world::block_piston || nid == mc125::world::block_sticky_piston) {
                tick_scheduler.schedule(nx, ny, nz, nid, 2);
            }
        }
    };
    auto last_time = std::chrono::steady_clock::now();
    std::size_t frames = 0;

    while (!window.should_close() && (opts.max_frames == 0U || frames < opts.max_frames)) {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::clamp(
            std::chrono::duration<float>(now - last_time).count(), 0.0F, 0.1F);
        last_time = now;

        mc125::input::input_state input{};
        window.poll_events(input);

        if (input.toggle_pause) {
            if (chat_in.is_open()) {
                chat_in.close();
            } else {
                screens.toggle_pause();
            }
        }
        if (input.open_chat && screens.current() == mc125::ui::screen_kind::playing && !chat_in.is_open()) {
            chat_in.open();
        } else if (chat_in.is_open()) {
            for (const char ch : input.typed_chars) {
                chat_in.type_char(ch);
            }
            if (input.chat_backspace) {
                chat_in.backspace();
            }
            if (input.chat_submit) {
                (void)chat_in.submit(chat_log);
            }
        }
        if (screens.current() == mc125::ui::screen_kind::controls &&
            sp_rebinding_idx.has_value() && !input.typed_chars.empty()) {
            const char ch = input.typed_chars.front();
            const auto u = static_cast<unsigned char>(ch);
            if (u >= 0x20U && u != 0x7FU && *sp_rebinding_idx < sp_keybinds.size()) {
                auto& kb = sp_keybinds[*sp_rebinding_idx];
                const char up = static_cast<char>(std::toupper(u));
                kb.key_name = (ch == ' ') ? std::string("SPACE") : std::string(1U, up);
                kb.key_code = static_cast<int>(up);
                bool found_opt = false;
                for (auto& saved : sp_opts.key_bindings) {
                    if (saved.first == kb.action_name) {
                        saved.second = kb.key_code;
                        found_opt = true;
                        break;
                    }
                }
                if (!found_opt) {
                    sp_opts.key_bindings.emplace_back(kb.action_name, kb.key_code);
                }
                (void)mc125::ui::save_options_txt("options.txt", sp_opts);
                sp_rebinding_idx.reset();
            }
        }
        if (screens.current() == mc125::ui::screen_kind::world_select && sp_renaming_world) {
            for (const char ch : input.typed_chars) {
                const auto u = static_cast<unsigned char>(ch);
                if (u >= 0x20U && u != 0x7FU && sp_rename_buf.size() < 48U) {
                    sp_rename_buf.push_back(ch);
                }
            }
            if (input.chat_backspace && !sp_rename_buf.empty()) {
                sp_rename_buf.pop_back();
            }
            if (input.chat_submit && !sp_worlds.empty() && !sp_rename_buf.empty()) {
                const std::size_t idx = std::min(sp_selected_world, sp_worlds.size() - 1U);
                const std::string& old_name = sp_worlds[idx];
                const std::string new_name = mc125::ui::sanitize_world_folder_name(sp_rename_buf);
                if (!new_name.empty() && new_name != old_name) {
                    std::error_code ec;
                    std::filesystem::rename("saves/" + old_name, "saves/" + new_name, ec);
                    if (!ec) {
                        sp_worlds = mc125::ui::scan_world_directories("saves");
                        sp_selected_world = 0U;
                    }
                }
                sp_renaming_world = false;
                sp_rename_buf.clear();
            }
        }
        if (!screens.captures_cursor() && !chat_in.is_open() &&
            (screens.current() == mc125::ui::screen_kind::create_world ||
             screens.current() == mc125::ui::screen_kind::direct_connect ||
             screens.current() == mc125::ui::screen_kind::add_server)) {
            std::string* target_str = nullptr;
            if (screens.current() == mc125::ui::screen_kind::create_world) {
                target_str = (sp_focused_field == 0U) ? &sp_create_world.name : &sp_create_world.seed;
            } else if (screens.current() == mc125::ui::screen_kind::direct_connect) {
                target_str = &sp_srv_ip_in;
            } else {
                target_str = (sp_focused_field == 0U) ? &sp_srv_name_in : &sp_srv_ip_in;
            }
            if (target_str != nullptr) {
                for (const char ch : input.typed_chars) {
                    const auto u = static_cast<unsigned char>(ch);
                    if (u >= 0x20U && u != 0x7FU && target_str->size() < 48U) {
                        target_str->push_back(ch);
                    }
                }
                if (input.chat_backspace && !target_str->empty()) {
                    target_str->pop_back();
                }
            }
        }
        const int sp_gui_sf = mc125::render::renderer::effective_gui_scale(
            opts.width, opts.height, sp_opts.gui_scale);
        const int sp_gui_w_i = std::max(1, opts.width / sp_gui_sf);
        const int sp_gui_h_i = std::max(1, opts.height / sp_gui_sf);
        const float sp_gui_w = static_cast<float>(sp_gui_w_i);
        const float sp_gui_h = static_cast<float>(sp_gui_h_i);
        const float sp_gui_mx = input.cursor_x / static_cast<float>(sp_gui_sf);
        const float sp_gui_my = input.cursor_y / static_cast<float>(sp_gui_sf);
        if (!screens.captures_cursor() && input.ui_click) {
            const auto btns = mc125::ui::layout_screen_buttons(
                screens.current(), sp_gui_w, sp_gui_h,
                &sp_opts, &sp_create_world);
            if (screens.current() == mc125::ui::screen_kind::world_select) {
                const auto rows = mc125::ui::layout_list_rows(
                    sp_worlds, {}, sp_selected_world, sp_gui_w, sp_gui_h);
                for (const auto& row : rows) {
                    if (row.hit_test(sp_gui_mx, sp_gui_my)) {
                        sp_selected_world = row.index;
                        break;
                    }
                }
            } else if (screens.current() == mc125::ui::screen_kind::server_list) {
                std::vector<std::string> snames, sips;
                for (const auto& sv : sp_servers) { snames.push_back(sv.name); sips.push_back(sv.ip); }
                const auto rows = mc125::ui::layout_list_rows(
                    snames, sips, sp_selected_server, sp_gui_w, sp_gui_h);
                for (const auto& row : rows) {
                    if (row.hit_test(sp_gui_mx, sp_gui_my)) {
                        sp_selected_server = row.index;
                        break;
                    }
                }
            } else if (screens.current() == mc125::ui::screen_kind::create_world ||
                       screens.current() == mc125::ui::screen_kind::direct_connect ||
                       screens.current() == mc125::ui::screen_kind::add_server) {
                const auto fields = mc125::ui::layout_text_fields(
                    screens.current(), sp_gui_w, sp_gui_h,
                    sp_create_world, sp_srv_name_in, sp_srv_ip_in, sp_focused_field);
                for (const auto& f : fields) {
                    if (f.hit_test(sp_gui_mx, sp_gui_my)) {
                        sp_focused_field = f.id;
                        break;
                    }
                }
            } else if (screens.current() == mc125::ui::screen_kind::controls) {
                const auto cbtns = mc125::ui::layout_controls_buttons(
                    sp_keybinds, sp_rebinding_idx, sp_gui_w, sp_gui_h);
                for (std::size_t ci = 0U; ci < cbtns.size(); ++ci) {
                    if (cbtns[ci].hit_test(sp_gui_mx, sp_gui_my)) {
                        sp_rebinding_idx = ci;
                        break;
                    }
                }
            }
            for (const auto& btn : btns) {
                if (btn.hit_test(sp_gui_mx, sp_gui_my)) {
                    if (mc125::ui::apply_option_action(sp_opts, btn.action)) {
                        sound.set_master_volume(sp_opts.sound);
                        sound.set_music_volume(sp_opts.music);
                        (void)mc125::ui::save_options_txt("options.txt", sp_opts);
                        break;
                    }
                    if (mc125::ui::apply_create_world_action(sp_create_world, btn.action)) {
                        break;
                    }
                    if (btn.action == mc125::ui::menu_action::quit_game) {
                        (void)mc125::ui::save_options_txt("options.txt", sp_opts);
                        lw.set_player_pos(player.x, player.y, player.z);
                        (void)lw.save_level_dat(world_dir);
                        return 0;
                    }
                    if (btn.action == mc125::ui::menu_action::confirm_create_world) {
                        const std::string safe_name = mc125::ui::sanitize_world_folder_name(sp_create_world.name);
                        if (mc125::ui::create_world_directory("saves", safe_name)) {
                            (void)mc125::ui::save_options_txt("options.txt", sp_opts);
                            lw.set_player_pos(player.x, player.y, player.z);
                            (void)lw.save_level_dat(world_dir);
                            play_options new_opts = opts;
                            new_opts.start_on_title = false;
                            new_opts.terrain = (sp_create_world.world_type == 1) ? "flat" : "procedural";
                            if (!sp_create_world.seed.empty()) {
                                char* end_ptr = nullptr;
                                const long long parsed_seed = std::strtoll(sp_create_world.seed.c_str(), &end_ptr, 10);
                                if (end_ptr != sp_create_world.seed.c_str() && *end_ptr == '\0') {
                                    new_opts.seed = static_cast<std::int64_t>(parsed_seed);
                                } else {
                                    std::int32_t h = 0;
                                    for (const char ch : sp_create_world.seed) {
                                        h = static_cast<std::int32_t>(static_cast<std::uint32_t>(h) * 31U +
                                                                      static_cast<unsigned char>(ch));
                                    }
                                    new_opts.seed = static_cast<std::int64_t>(h);
                                }
                            }
                            if (next_req != nullptr) {
                                next_req->switch_world = true;
                                next_req->target = "saves/" + safe_name;
                                next_req->opts = std::move(new_opts);
                                return 0;
                            }
                            screens.enter_game();
                        }
                        break;
                    }
                    if (btn.action == mc125::ui::menu_action::play_selected_world) {
                        sp_worlds = mc125::ui::scan_world_directories("saves");
                        if (!sp_worlds.empty()) {
                            const std::string chosen = sp_worlds[std::min(sp_selected_world, sp_worlds.size() - 1U)];
                            (void)mc125::ui::save_options_txt("options.txt", sp_opts);
                            lw.set_player_pos(player.x, player.y, player.z);
                            (void)lw.save_level_dat(world_dir);
                            play_options new_opts = opts;
                            new_opts.start_on_title = false;
                            if (next_req != nullptr) {
                                next_req->switch_world = true;
                                next_req->target = "saves/" + chosen;
                                next_req->opts = std::move(new_opts);
                                return 0;
                            }
                        }
                        screens.enter_game();
                        break;
                    }
                    if (btn.action == mc125::ui::menu_action::rename_world) {
                        sp_worlds = mc125::ui::scan_world_directories("saves");
                        if (!sp_worlds.empty()) {
                            const std::size_t idx = std::min(sp_selected_world, sp_worlds.size() - 1U);
                            const std::string& old_name = sp_worlds[idx];
                            if (!sp_renaming_world) {
                                sp_renaming_world = true;
                                sp_rename_buf = old_name;
                            } else {
                                const std::string new_name = mc125::ui::sanitize_world_folder_name(sp_rename_buf);
                                if (!new_name.empty() && new_name != old_name) {
                                    std::error_code ec;
                                    std::filesystem::rename("saves/" + old_name, "saves/" + new_name, ec);
                                    if (!ec) {
                                        sp_worlds = mc125::ui::scan_world_directories("saves");
                                        sp_selected_world = 0U;
                                    }
                                }
                                sp_renaming_world = false;
                                sp_rename_buf.clear();
                            }
                        }
                        break;
                    }
                    if (screens.current() == mc125::ui::screen_kind::add_server &&
                        btn.action == mc125::ui::menu_action::back &&
                        btn.label == "Done" && !sp_srv_ip_in.empty()) {
                        const std::string sname = sp_srv_name_in.empty() ? sp_srv_ip_in : sp_srv_name_in;
                        sp_servers.push_back(mc125::ui::server_entry{sname, sp_srv_ip_in});
                        (void)mc125::ui::save_servers_dat("servers.dat", sp_servers);
                        sp_srv_name_in.clear();
                        sp_srv_ip_in.clear();
                        mc125::ui::apply_menu_action(screens, btn.action);
                        break;
                    }
                    if (btn.action == mc125::ui::menu_action::delete_world) {
                        sp_worlds = mc125::ui::scan_world_directories("saves");
                        if (!sp_worlds.empty()) {
                            const std::size_t idx = std::min(sp_selected_world, sp_worlds.size() - 1U);
                            (void)mc125::ui::delete_world_directory("saves", sp_worlds[idx]);
                            sp_worlds = mc125::ui::scan_world_directories("saves");
                            sp_selected_world = 0U;
                        }
                        break;
                    }
                    if (btn.action == mc125::ui::menu_action::refresh_servers) {
                        (void)mc125::ui::load_servers_dat("servers.dat", sp_servers);
                        sp_selected_server = 0U;
                        break;
                    }
                    if (btn.action == mc125::ui::menu_action::delete_server) {
                        if (!sp_servers.empty()) {
                            const std::size_t idx = std::min(sp_selected_server, sp_servers.size() - 1U);
                            sp_servers.erase(sp_servers.begin() + static_cast<std::ptrdiff_t>(idx));
                            (void)mc125::ui::save_servers_dat("servers.dat", sp_servers);
                            sp_selected_server = 0U;
                        }
                        break;
                    }
                    if (btn.action == mc125::ui::menu_action::join_server) {
                        std::string raw_ip;
                        if (screens.current() == mc125::ui::screen_kind::direct_connect && !sp_srv_ip_in.empty()) {
                            raw_ip = sp_srv_ip_in;
                        } else if (!sp_servers.empty()) {
                            raw_ip = sp_servers[std::min(sp_selected_server, sp_servers.size() - 1U)].ip;
                        }
                        std::optional<std::pair<std::string, std::uint16_t>> target;
                        if (!raw_ip.empty()) {
                            const std::size_t colon = raw_ip.rfind(':');
                            if (colon == std::string::npos) {
                                target = std::make_pair(raw_ip, std::uint16_t{25565});
                            } else {
                                const int pnum = std::atoi(raw_ip.substr(colon + 1U).c_str());
                                target = std::make_pair(
                                    raw_ip.substr(0U, colon),
                                    (pnum > 0 && pnum <= 65535)
                                        ? static_cast<std::uint16_t>(pnum)
                                        : std::uint16_t{25565});
                            }
                        } else {
                            target = load_portable_server("server.txt");
                        }
                        if (target.has_value()) {
                            sp_opts.last_server = raw_ip;
                            (void)mc125::ui::save_options_txt("options.txt", sp_opts);
                            lw.set_player_pos(player.x, player.y, player.z);
                            (void)lw.save_level_dat(world_dir);
                            if (next_req != nullptr) {
                                next_req->join_server = true;
                                next_req->target = target->first;
                                next_req->port = target->second;
                                next_req->opts = opts;
                                next_req->opts.start_on_title = false;
                                return 0;
                            }
                            return 0;
                        }
                        break;
                    }
                    mc125::ui::apply_menu_action(screens, btn.action);
                    break;
                }
            }
        }
        if (station_mode != 0U && (input.ui_click || input.ui_right_click)) {
            const float grid_x = (static_cast<float>(opts.width) - 9.0F * 36.0F) * 0.5F;
            const float grid_y = (static_cast<float>(opts.height) - 4.0F * 36.0F) * 0.5F;
            if (const auto slot = mc125::ui::hit_test_inventory_slot(
                    input.cursor_x, input.cursor_y, grid_x, grid_y)) {
                static std::int16_t next_click_action = 1;
                std::int16_t click_id = -1;
                std::int8_t click_cnt = 0;
                std::int16_t click_dmg = 0;
                if (*slot >= 36 && *slot <= 44) {
                    const auto& st = hotbar.at(static_cast<std::size_t>(*slot - 36));
                    if (!st.empty()) {
                        click_id = st.item_id;
                        click_cnt = static_cast<std::int8_t>(st.count);
                        click_dmg = st.damage;
                    }
                }
                (void)mc125::ui::build_window_click_packet(
                    0, *slot, input.ui_right_click, input.shift_held,
                    next_click_action++, click_id, click_cnt, click_dmg);
            }
        }
        window.set_cursor_captured(screens.captures_cursor() && !chat_in.is_open() && station_mode == 0U);

        if (input.hotbar_slot >= 0 &&
            input.hotbar_slot < static_cast<std::int8_t>(mc125::world::hotbar::slot_count)) {
            hotbar.select(static_cast<std::size_t>(input.hotbar_slot));
        } else if (input.hotbar_scroll != 0) {
            hotbar.scroll(input.hotbar_scroll);
        }

        const float sens_scale = 0.5F + sp_opts.mouse_sensitivity;
        const float y_sign = sp_opts.invert_y_mouse ? -1.0F : 1.0F;
        cam_yaw += input.look_yaw_delta * 90.0F * sens_scale * dt;
        cam_pitch = std::clamp(cam_pitch + input.look_pitch_delta * 90.0F * sens_scale * y_sign * dt, -89.0F, 89.0F);
        const float yaw_rad_f = cam_yaw * (pi_f / 180.0F);
        const float move_speed = 4.317F * dt;
        const double wish_dx = static_cast<double>(
            (-std::sin(yaw_rad_f) * input.move_forward + std::cos(yaw_rad_f) * input.move_strafe) * move_speed);
        const double wish_dz = static_cast<double>(
            (std::cos(yaw_rad_f) * input.move_forward + std::sin(yaw_rad_f) * input.move_strafe) * move_speed);
        mc125::world::step_player_physics(
            player, lw.world(), wish_dx, wish_dz, input.jump,
            static_cast<double>(dt),
            mc125::world::movement_modifiers{input.sprint, input.sneak});

        const double cam_x = player.x;
        const double cam_y = player.eye_y();
        const double cam_z = player.z;

        // Stream chunks dynamically within render_dist derived from options.txt view_distance
        const std::int32_t render_dist = [&]() noexcept -> std::int32_t {
            switch (sp_opts.view_distance) {
                case 0: return 8;   // Far
                case 1: return 6;   // Normal
                case 2: return 4;   // Short
                default: return 2;  // Tiny
            }
        }();
        const std::int32_t pcx = floor_div_16(static_cast<std::int32_t>(std::floor(player.x)));
        const std::int32_t pcz = floor_div_16(static_cast<std::int32_t>(std::floor(player.z)));
        for (std::int32_t cz = pcz - render_dist; cz <= pcz + render_dist; ++cz) {
            for (std::int32_t cx = pcx - render_dist; cx <= pcx + render_dist; ++cx) {
                if (lw.world().find_chunk(cx, cz) == nullptr) {
                    if (!lw.load_chunk_anvil(world_dir, cx, cz)) {
                        if (opts.terrain == "flat") {
                            lw.generate_flat_chunk(cx, cz);
                        } else {
                            lw.generate_terrain_chunk(cx, cz);
                        }
                        (void)lw.save_chunk_anvil(world_dir, cx, cz);
                    }
                    dirty_chunks.insert(chunk_key{cx, cz});
                    dirty_chunks.insert(chunk_key{cx - 1, cz});
                    dirty_chunks.insert(chunk_key{cx + 1, cz});
                    dirty_chunks.insert(chunk_key{cx, cz - 1});
                    dirty_chunks.insert(chunk_key{cx, cz + 1});
                }
            }
        }

        const bool break_edge = input.primary_action && !prev_primary;
        const bool place_edge = input.secondary_action && !prev_secondary;
        const bool toggle_craft_edge = input.toggle_crafting && !prev_toggle_crafting;
        const bool craft_edge = input.craft_action && !prev_craft_action;
        prev_primary = input.primary_action;
        prev_secondary = input.secondary_action;
        prev_toggle_crafting = input.toggle_crafting;
        prev_craft_action = input.craft_action;

        if (toggle_craft_edge) {
            station_mode = (station_mode == 0U) ? 2U : 0U;
            if (station_mode == 2U) {
                for (std::size_t si = 0U; si < mc125::world::hotbar::slot_count; ++si) {
                    full_inv.set_slot(mc125::world::player_inventory::main_slot_count + si, hotbar.at(si));
                }
            } else {
                for (std::size_t si = 0U; si < mc125::world::hotbar::slot_count; ++si) {
                    hotbar.set_slot(si, full_inv.at(mc125::world::player_inventory::main_slot_count + si));
                }
            }
        }
        if (station_mode == 2U && (input.ui_click || input.ui_right_click)) {
            constexpr float scale = 2.0F;
            constexpr float pw = 176.0F * scale;
            constexpr float ph = 166.0F * scale;
            const float px0 = (static_cast<float>(opts.width) - pw) * 0.5F;
            const float py0 = (static_cast<float>(opts.height) - ph) * 0.5F;
            const float lx = (input.cursor_x - px0) / scale;
            const float ly = (input.cursor_y - py0) / scale;
            bool clicked_inv = false;
            if (lx >= 7.0F && lx < 7.0F + 9.0F * 18.0F) {
                const auto col = static_cast<std::size_t>((lx - 7.0F) / 18.0F);
                if (ly >= 83.0F && ly < 83.0F + 3.0F * 18.0F) {
                    const auto row = static_cast<std::size_t>((ly - 83.0F) / 18.0F);
                    const std::size_t slot = row * 9U + col;
                    if (input.shift_held) full_inv.shift_click_slot(slot);
                    else full_inv.click_slot(slot, input.ui_right_click);
                    clicked_inv = true;
                } else if (ly >= 141.0F && ly < 141.0F + 18.0F) {
                    const std::size_t slot = mc125::world::player_inventory::main_slot_count + col;
                    if (input.shift_held) full_inv.shift_click_slot(slot);
                    else full_inv.click_slot(slot, input.ui_right_click);
                    clicked_inv = true;
                }
            } else if (lx >= 7.0F && lx < 25.0F && ly >= 7.0F && ly < 7.0F + 4.0F * 18.0F) {
                const auto a_slot = static_cast<std::size_t>((ly - 7.0F) / 18.0F);
                full_inv.click_armor_slot(a_slot);
                clicked_inv = true;
            }
            if (clicked_inv) {
                for (std::size_t si = 0U; si < mc125::world::hotbar::slot_count; ++si) {
                    hotbar.set_slot(si, full_inv.at(mc125::world::player_inventory::main_slot_count + si));
                }
            }
        }
        if (craft_edge && (station_mode == 2U || station_mode == 3U) && !hotbar.selected().empty()) {
            const int gsize = static_cast<int>(station_mode);
            mc125::world::crafting_grid grid(gsize, gsize);
            grid.set(0, 0, hotbar.selected().item_id);
            if (const auto result = mc125::world::match_crafting_recipe(grid)) {
                if (hotbar.consume_selected()) {
                    (void)hotbar.add_item(result->item_id, result->count);
                }
            }
        }

        if (!hotbar.selected().empty() && hotbar.selected().item_id == 261) {
            if (input.secondary_action) {
                ++bow_draw_ticks;
            } else if (bow_draw_ticks > 0) {
                const double yaw_r = static_cast<double>(cam_yaw) * (static_cast<double>(pi_f) / 180.0);
                const double pitch_r = static_cast<double>(cam_pitch) * (static_cast<double>(pi_f) / 180.0);
                const double cos_p = std::cos(pitch_r);
                const float spd = mc125::world::charge_bow_velocity(bow_draw_ticks);
                const auto dmg = static_cast<std::int16_t>(mc125::world::charge_bow_damage(bow_draw_ticks));
                (void)projectiles.spawn_arrow(
                    cam_x, cam_y, cam_z,
                    -std::sin(yaw_r) * cos_p * static_cast<double>(spd),
                    std::sin(pitch_r) * static_cast<double>(spd),
                    std::cos(yaw_r) * cos_p * static_cast<double>(spd),
                    dmg);
                bow_draw_ticks = 0;
            }
        } else {
            bow_draw_ticks = 0;
        }
        if (place_edge && !hotbar.selected().empty() && hotbar.selected().item_id == 346) {
            if (!bobber_active) {
                const double yaw_r = static_cast<double>(cam_yaw) * (static_cast<double>(pi_f) / 180.0);
                const double pitch_r = static_cast<double>(cam_pitch) * (static_cast<double>(pi_f) / 180.0);
                active_bobber = mc125::world::fishing_bobber{};
                active_bobber.x = cam_x - std::sin(yaw_r) * 2.0;
                active_bobber.y = cam_y + std::sin(pitch_r);
                active_bobber.z = cam_z + std::cos(yaw_r) * 2.0;
                bobber_active = true;
            } else {
                if (active_bobber.bite_ready) {
                    (void)hotbar.add_item(349, 1U);  // raw fish
                    sound.play(mc125::audio::sound_event::pickup);
                }
                bobber_active = false;
            }
        }
        if (break_edge && station_mode == 0U) {
            const double yaw_m = static_cast<double>(cam_yaw) * (static_cast<double>(pi_f) / 180.0);
            const double pitch_m = static_cast<double>(cam_pitch) * (static_cast<double>(pi_f) / 180.0);
            const double cos_pm = std::cos(pitch_m);
            const double dx_m = -std::sin(yaw_m) * cos_pm;
            const double dy_m = std::sin(pitch_m);
            const double dz_m = std::cos(yaw_m) * cos_pm;
            for (const auto& mob : mobs.all()) {
                const double vx = mob.x - cam_x;
                const double vy = (mob.y + 0.8) - cam_y;
                const double vz = mob.z - cam_z;
                const double dist = std::sqrt(vx * vx + vy * vy + vz * vz);
                if (dist > 0.1 && dist <= 3.5) {
                    const double dot = (vx * dx_m + vy * dy_m + vz * dz_m) / dist;
                    if (dot > 0.90) {
                        const auto mid = mob.entity_id;
                        const auto mtype = mob.type;
                        const double mx = mob.x;
                        const double my = mob.y;
                        const double mz = mob.z;
                        (void)mobs.apply_knockback(mid, dx_m, dz_m, 0.45);
                        const bool killed = mobs.damage(mid, 4);
                        sound.play_at(mc125::audio::sound_event::hurt,
                                      static_cast<float>(mx), static_cast<float>(my), static_cast<float>(mz));
                        if (killed) {
                            player_xp_total += mc125::world::mob_xp_drop(mtype);
                            for (const auto& drop : mc125::world::mob_loot_drops(mtype)) {
                                (void)item_drops.spawn(mx, my + 0.5, mz, drop.item_id, drop.count);
                            }
                        }
                        break;
                    }
                }
            }
        }
        if (!input.primary_action) {
            mining_active = false;
            mining_elapsed_s = 0.0F;
        }
        if (input.primary_action || place_edge) {
            const double yaw_rad = static_cast<double>(cam_yaw) * (static_cast<double>(pi_f) / 180.0);
            const double pitch_rad = static_cast<double>(cam_pitch) * (static_cast<double>(pi_f) / 180.0);
            const double cos_p = std::cos(pitch_rad);
            const double dir_x = -std::sin(yaw_rad) * cos_p;
            const double dir_y = std::sin(pitch_rad);
            const double dir_z = std::cos(yaw_rad) * cos_p;

            if (const auto hit = mc125::world::raycast_blocks(
                    lw.world(), cam_x, cam_y, cam_z, dir_x, dir_y, dir_z, 5.0)) {
                if (input.primary_action && !place_edge) {
                    const std::uint16_t target = lw.world().get_block_id(hit->x, hit->y, hit->z);
                    const std::int16_t held_id = hotbar.selected().empty() ? std::int16_t{0} : hotbar.selected().item_id;
                    const float required_s = mc125::world::mining_break_seconds(target, held_id);
                    if (required_s >= 0.0F) {
                        if (!mining_active || mining_x != hit->x || mining_y != hit->y || mining_z != hit->z) {
                            mining_active = true;
                            mining_x = hit->x;
                            mining_y = hit->y;
                            mining_z = hit->z;
                            mining_elapsed_s = 0.0F;
                        }
                        if (required_s == 0.0F && break_edge) {
                            mining_elapsed_s = required_s;
                        } else {
                            mining_elapsed_s += dt;
                        }
                        if (mining_elapsed_s >= required_s) {
                            if (target > 0U && target <= 255U &&
                                mc125::world::can_tool_harvest_block(held_id, target)) {
                                (void)item_drops.spawn(
                                    static_cast<double>(hit->x) + 0.5,
                                    static_cast<double>(hit->y) + 0.5,
                                    static_cast<double>(hit->z) + 0.5,
                                    static_cast<std::int16_t>(target), 1U);
                            }
                            if (!hotbar.selected().empty()) {
                                auto held_copy = hotbar.selected();
                                if (mc125::world::apply_tool_damage(held_copy, 1) || held_copy.damage != hotbar.selected().damage) {
                                    hotbar.set_slot(hotbar.selected_index(), held_copy);
                                }
                            }
                            if (target == 16U || target == 21U || target == 56U || target == 73U || target == 74U) {
                                player_xp_total += 2;
                            }
                            lw.world().set_block(hit->x, hit->y, hit->z, 0, 0);
                            sound.play_key_at(mc125::audio::sound_engine::block_break_key(target), static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                            particles.spawn_block_burst(static_cast<double>(hit->x) + 0.5, static_cast<double>(hit->y) + 0.5, static_cast<double>(hit->z) + 0.5);
                            lw.world().relight_block(hit->x, hit->y, hit->z);
                            schedule_block_updates(hit->x, hit->y, hit->z);
                            mark_block_dirty(hit->x, hit->z);
                            mining_active = false;
                            mining_elapsed_s = 0.0F;
                        }
                    } else {
                        mining_active = false;
                        mining_elapsed_s = 0.0F;
                    }
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == 64U ||
                           lw.world().get_block_id(hit->x, hit->y, hit->z) == 71U) {
                    const auto did = lw.world().get_block_id(hit->x, hit->y, hit->z);
                    const auto dmeta = lw.world().get_metadata(hit->x, hit->y, hit->z);
                    lw.world().set_block(hit->x, hit->y, hit->z, did, static_cast<std::uint8_t>(dmeta ^ 0x04U));
                    sound.play_at(mc125::audio::sound_event::door_toggle, static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                    mark_block_dirty(hit->x, hit->z);
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == mc125::world::block_stone_button) {
                    if (mc125::world::activate_button(lw.world(), hit->x, hit->y, hit->z, &tick_scheduler)) {
                        sound.play_at(mc125::audio::sound_event::ui_click, static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                        mark_block_dirty(hit->x, hit->z);
                    }
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == mc125::world::block_bed) {
                    lw.set_spawn(hit->x, hit->y + 1, hit->z);
                    std::int64_t wt = lw.time();
                    if (mc125::world::try_sleep_in_bed(wt, false)) {
                        lw.set_time(wt);
                    }
                    sound.play_at(mc125::audio::sound_event::ui_click, static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                } else if (!hotbar.selected().empty() && hotbar.selected().item_id == 259) {
                    if (mc125::world::try_use_flint_and_steel(lw.world(), hit->place_x, hit->place_y, hit->place_z) ||
                        mc125::world::detect_and_activate_nether_portal(lw.world(), hit->place_x, hit->place_y, hit->place_z)) {
                        sound.play_at(mc125::audio::sound_event::ui_click, static_cast<float>(hit->place_x) + 0.5F, static_cast<float>(hit->place_y) + 0.5F, static_cast<float>(hit->place_z) + 0.5F);
                        mark_block_dirty(hit->place_x, hit->place_z);
                    }
                } else if (!hotbar.selected().empty() &&
                           (hotbar.selected().item_id == 325 || hotbar.selected().item_id == 326 || hotbar.selected().item_id == 327)) {
                    const std::int16_t res_bucket = mc125::world::try_use_bucket(
                        lw.world(), hit->place_x, hit->place_y, hit->place_z, hotbar.selected().item_id);
                    if (res_bucket >= 0) {
                        hotbar.set_slot(hotbar.selected_index(), mc125::world::item_stack{res_bucket, 1U, 0});
                        schedule_block_updates(hit->place_x, hit->place_y, hit->place_z);
                        mark_block_dirty(hit->place_x, hit->place_z);
                    }
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == 84U) {
                    const auto jkey = std::make_tuple(hit->x, hit->y, hit->z);
                    auto& rp = lw.record_players()[jkey];
                    if (rp.record_item_id > 0) {
                        (void)hotbar.add_item(static_cast<std::int16_t>(rp.record_item_id), 1U);
                        rp.record_item_id = 0;
                        sound.play_at(mc125::audio::sound_event::ui_click, static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                    } else if (!hotbar.selected().empty() &&
                               mc125::registries::get_item_info(hotbar.selected().item_id).category ==
                                   mc125::registries::item_category::record) {
                        rp.record_item_id = static_cast<std::int32_t>(hotbar.selected().item_id);
                        (void)hotbar.consume_selected();
                        sound.play_at(mc125::audio::sound_event::ui_click, static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                    }
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == 116U) {
                    station_mode = (station_mode == 6U) ? 0U : 6U;
                    (void)lw.enchant_tables()[std::make_tuple(hit->x, hit->y, hit->z)];
                    const int shelves = mc125::world::count_bookshelves(lw.world(), hit->x, hit->y, hit->z);
                    (void)mc125::world::compute_enchanting_levels(sp_rng, shelves);
                    sound.play_at(mc125::audio::sound_event::ui_click, static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == 117U) {
                    station_mode = (station_mode == 7U) ? 0U : 7U;
                    (void)brewing_stands[std::make_tuple(hit->x, hit->y, hit->z)];
                    sound.play_at(mc125::audio::sound_event::ui_click, static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == 54U) {
                    const auto ckey = std::make_tuple(hit->x, hit->y, hit->z);
                    auto& cstate = lw.chests()[ckey];
                    station_mode = (station_mode == 5U) ? 0U : 5U;
                    sound.play_at(mc125::audio::sound_event::chest_open, static_cast<float>(hit->x) + 0.5F, static_cast<float>(hit->y) + 0.5F, static_cast<float>(hit->z) + 0.5F);
                    if (station_mode == 5U && !hotbar.selected().empty()) {
                        for (auto& sl : cstate.slots) {
                            if (sl.empty()) {
                                const auto sel = hotbar.selected();
                                if (hotbar.consume_selected()) {
                                    sl = {sel.item_id, 1U, sel.damage};
                                }
                                break;
                            }
                        }
                    }
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == 58U) {
                    station_mode = (station_mode == 3U) ? 0U : 3U;
                } else if (lw.world().get_block_id(hit->x, hit->y, hit->z) == 61U ||
                           lw.world().get_block_id(hit->x, hit->y, hit->z) == 62U) {
                    const auto fkey = std::make_tuple(hit->x, hit->y, hit->z);
                    auto& fstate = furnaces[fkey];
                    active_furnace_pos = fkey;
                    station_mode = 4U;
                    if (!fstate.output.empty()) {
                        (void)hotbar.add_item(fstate.output.item_id, fstate.output.count);
                        fstate.output = {};
                    } else if (!hotbar.selected().empty()) {
                        const auto sel_id = hotbar.selected().item_id;
                        if (mc125::world::match_smelting_recipe(sel_id) && fstate.input.empty()) {
                            if (hotbar.consume_selected()) {
                                fstate.input = {sel_id, 1, 0};
                            }
                        } else if (mc125::world::furnace_fuel_burn_ticks(sel_id) > 0 && fstate.fuel.empty()) {
                            if (hotbar.consume_selected()) {
                                fstate.fuel = {sel_id, 1, 0};
                            }
                        }
                    }
                } else if (!hotbar.selected().empty() && vitals.food < mc125::world::player_vitals::max_food &&
                           (hotbar.selected().item_id == 260 || hotbar.selected().item_id == 297 ||
                            hotbar.selected().item_id == 320 || hotbar.selected().item_id == 364 ||
                            hotbar.selected().item_id == 366 || hotbar.selected().item_id == 350)) {
                    const auto fid = hotbar.selected().item_id;
                    const std::int16_t pts = (fid == 320 || fid == 364) ? std::int16_t{8}
                                             : (fid == 366) ? std::int16_t{6}
                                             : (fid == 297 || fid == 350) ? std::int16_t{5}
                                                                          : std::int16_t{4};
                    if (hotbar.consume_selected()) {
                        vitals.eat_food(pts, 0.6F);
                        sound.play(mc125::audio::sound_event::eat);
                    }
                } else if (hit->place_y >= 0 && hit->place_y < 256 && !hotbar.selected().empty()) {
                    const auto place_id = static_cast<std::int8_t>(hotbar.selected().item_id);
                    if (hotbar.consume_selected()) {
                        lw.world().set_block(hit->place_x, hit->place_y, hit->place_z,
                                             static_cast<std::uint16_t>(static_cast<std::uint8_t>(place_id)), 0);
                        lw.world().relight_block(hit->place_x, hit->place_y, hit->place_z);
                        schedule_block_updates(hit->place_x, hit->place_y, hit->place_z);
                        sound.play_key_at(mc125::audio::sound_engine::block_step_key(static_cast<std::uint16_t>(static_cast<std::uint8_t>(place_id))), static_cast<float>(hit->place_x) + 0.5F, static_cast<float>(hit->place_y) + 0.5F, static_cast<float>(hit->place_z) + 0.5F);
                        mark_block_dirty(hit->place_x, hit->place_z);
                    }
                }
            }
        }

        if (sp_opts.smooth_lighting != prev_smooth_lighting) {
            prev_smooth_lighting = sp_opts.smooth_lighting;
            for (const auto& kv : chunk_meshes) {
                dirty_chunks.insert(kv.first);
            }
        }
        if (!dirty_chunks.empty()) {
            const mc125::render::mesh_options mopts{sp_opts.smooth_lighting};
            for (const auto& key : dirty_chunks) {
                if (lw.world().find_chunk(key.first, key.second) != nullptr) {
                    chunk_meshes[key] = mc125::render::build_chunk_mesh(
                        lw.world(), key.first, key.second, mopts);
                }
            }
            dirty_chunks.clear();
        }

        frame_meshes.clear();
        frame_meshes.reserve(chunk_meshes.size());
        for (const auto& kv : chunk_meshes) {
            frame_meshes.push_back(kv.second);
        }

        mc125::render::camera cam;
        const bool cam_moving = (input.move_forward != 0.0F || input.move_strafe != 0.0F);
        const float bob_y = (sp_opts.view_bobbing && player.on_ground && cam_moving)
            ? std::abs(std::sin(static_cast<float>(frames) * 0.25F)) * 0.05F
            : 0.0F;
        cam.x = static_cast<float>(cam_x);
        cam.y = static_cast<float>(cam_y) + bob_y;
        cam.z = static_cast<float>(cam_z);
        cam.yaw_deg = cam_yaw;
        cam.pitch_deg = cam_pitch;
        cam.fov_deg = 70.0F + sp_opts.fov * 40.0F;

        if (!particles.empty()) {
            frame_meshes.push_back(mc125::render::build_particle_mesh(particles));
        }
        if (!item_drops.empty() || !mobs.empty()) {
            item_drops.sync_to_tracker(drop_tracker);
            mobs.sync_to_tracker(drop_tracker);
            frame_meshes.push_back(mc125::render::build_entity_mesh(drop_tracker));
        }
        for (std::int32_t dz = -1; dz <= 1; ++dz) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                auto tmesh = mc125::render::build_chunk_translucent_mesh(lw.world(), pcx + dx, pcz + dz);
                if (!tmesh.indices.empty()) {
                    mc125::render::sort_translucent_mesh_back_to_front(
                        tmesh,
                        static_cast<float>(cam_x - static_cast<double>((pcx + dx) * 16)),
                        static_cast<float>(cam_y),
                        static_cast<float>(cam_z - static_cast<double>((pcz + dz) * 16)));
                    frame_meshes.push_back(std::move(tmesh));
                }
            }
        }
        if (auto mob_mesh = mc125::render::build_all_mobs_mesh(mobs, static_cast<float>(lw.time()) * 0.2F);
            !mob_mesh.indices.empty()) {
            frame_meshes.push_back(std::move(mob_mesh));
        }
        for (const auto& cart : carts) {
            frame_meshes.push_back(mc125::render::build_non_mob_entity_mesh(
                mc125::render::non_mob_entity_kind::minecart,
                static_cast<float>(cart.x), static_cast<float>(cart.y), static_cast<float>(cart.z)));
        }
        {
            const auto& held = hotbar.selected();
            const std::int16_t held_id = held.empty() ? static_cast<std::int16_t>(-1) : held.item_id;
            const float swing_phase = prev_primary ? 0.5F : 0.0F;
            const bool sp_moving = (input.move_forward != 0.0F || input.move_strafe != 0.0F);
            const float walk_phase = sp_moving ? static_cast<float>(frames) * 0.2F : 0.0F;
            frame_meshes.push_back(mc125::render::build_first_person_hand_mesh(swing_phase, walk_phase, held_id));
        }
        frame_meshes.push_back(mc125::render::build_sky_celestial_mesh(lw.time()));
        if (sp_opts.clouds) {
            frame_meshes.push_back(mc125::render::build_clouds_mesh(lw.time(), sp_opts.fancy_graphics));
        }
        if (auto stars = mc125::render::build_stars_mesh(lw.time()); !stars.indices.empty()) {
            frame_meshes.push_back(std::move(stars));
        }
        if (sp_weather.rain_strength > 0.01F) {
            std::uint8_t cur_biome = 1U;
            if (const auto* bcol = lw.world().find_chunk(pcx, pcz)) {
                const int blx = static_cast<int>(std::floor(cam_x)) - pcx * 16;
                const int blz = static_cast<int>(std::floor(cam_z)) - pcz * 16;
                if (blx >= 0 && blx < 16 && blz >= 0 && blz < 16) {
                    cur_biome = bcol->get_biome(blx, blz);
                }
            }
            const auto& binfo = mc125::world::get_biome_info(cur_biome);
            if (binfo.has_rain || binfo.has_snow) {
                auto wm = mc125::render::build_weather_mesh(
                    cam.x, cam.y, cam.z, lw.time(), sp_weather.rain_strength, binfo.has_snow);
                if (!wm.indices.empty()) {
                    frame_meshes.push_back(std::move(wm));
                }
            }
        }
        const bool use_vk = active_vk && active_vk->has_swapchain() && active_vk->has_pipeline();
        int xp_lvl = 0;
        float xp_prog = 0.0F;
        compute_xp_state(player_xp_total, xp_lvl, xp_prog);
        const int armor_pts = full_inv.total_armor_points();
        auto sp_hud_vk = make_hud_state(hotbar);
        sp_hud_vk.health = vitals.health;
        sp_hud_vk.food = vitals.food;
        sp_hud_vk.armor = armor_pts;
        sp_hud_vk.xp_level = xp_lvl;
        sp_hud_vk.xp_progress = xp_prog;
        sp_hud_vk.cursor_item_id = full_inv.cursor().empty() ? std::int16_t{-1} : full_inv.cursor().item_id;
        sp_hud_vk.cursor_x = input.cursor_x;
        sp_hud_vk.cursor_y = input.cursor_y;
        for (std::size_t mi = 0U; mi < 27U; ++mi) {
            sp_hud_vk.main_item_id[mi] = full_inv.at(mi).empty() ? std::int16_t{-1} : full_inv.at(mi).item_id;
        }
        for (std::size_t ai = 0U; ai < 4U; ++ai) {
            sp_hud_vk.armor_item_id[ai] = full_inv.armor_at(ai).empty() ? std::int16_t{-1} : full_inv.armor_at(ai).item_id;
        }
        sp_hud_vk.station_open = (station_mode != 0U);
        sp_hud_vk.station_grid_size = station_mode;
        if (use_vk) {
            active_vk->set_world_time(lw.time());
            active_vk->set_overlay_meshes(
                {mc125::render::build_hud_mesh(opts.width, opts.height, sp_hud_vk)});
            active_vk->render_world(opts.width, opts.height, cam, frame_meshes);
        } else {
            const std::uint16_t eye_block = lw.world().get_block_id(
                static_cast<std::int32_t>(std::floor(cam_x)),
                static_cast<std::int32_t>(std::floor(cam_y)),
                static_cast<std::int32_t>(std::floor(cam_z)));
            const bool eye_in_water = (eye_block == 8U || eye_block == 9U);
            const bool eye_in_lava = (eye_block == 10U || eye_block == 11U);
            r.set_world_time(lw.time());
            r.set_fog_state(eye_in_water, eye_in_lava, static_cast<float>(render_dist * 16));
            r.set_anaglyph_3d(sp_opts.anaglyph_3d);
            r.set_gui_scale(sp_opts.gui_scale);
            (void)r.update_lightmap_texture(lw.time(), sp_weather.rain_strength, sp_opts.brightness);
            if (has_terrain_atlas_fx && (frames % 4U) == 0U) {
                mc125::render::patch_terrain_atlas_fx(
                    terrain_atlas_fx, static_cast<std::uint32_t>(lw.time()));
                (void)r.upload_terrain_texture(terrain_atlas_fx);
            }
            r.render_frame(opts.width, opts.height, cam, frame_meshes);
        }
        auto hud_st = make_hud_state(hotbar);
        hud_st.health = vitals.health;
        hud_st.food = vitals.food;
        hud_st.armor = armor_pts;
        hud_st.xp_level = xp_lvl;
        hud_st.xp_progress = xp_prog;
        hud_st.cursor_item_id = full_inv.cursor().empty() ? std::int16_t{-1} : full_inv.cursor().item_id;
        hud_st.cursor_x = input.cursor_x;
        hud_st.cursor_y = input.cursor_y;
        for (std::size_t mi = 0U; mi < 27U; ++mi) {
            hud_st.main_item_id[mi] = full_inv.at(mi).empty() ? std::int16_t{-1} : full_inv.at(mi).item_id;
        }
        for (std::size_t ai = 0U; ai < 4U; ++ai) {
            hud_st.armor_item_id[ai] = full_inv.armor_at(ai).empty() ? std::int16_t{-1} : full_inv.armor_at(ai).item_id;
        }
        hud_st.station_open = (station_mode != 0U);
        sound.set_listener(static_cast<float>(player.x), static_cast<float>(player.y + 1.62), static_cast<float>(player.z), cam_yaw, cam_pitch);
        (void)sound.flush();
        if (!use_vk) {
            mc125::render::ui_overlay_layers menu_layers;
            std::vector<mc125::render::ui_quad_rect> menu_btn_rects;
            if (!screens.captures_cursor()) {
                const auto btns = mc125::ui::layout_screen_buttons(
                    screens.current(), sp_gui_w, sp_gui_h,
                    &sp_opts, &sp_create_world);
                auto render_btns = btns;
                if (screens.current() == mc125::ui::screen_kind::controls) {
                    const auto cbtns = mc125::ui::layout_controls_buttons(
                        sp_keybinds, sp_rebinding_idx,
                        sp_gui_w, sp_gui_h);
                    render_btns.insert(render_btns.end(), cbtns.begin(), cbtns.end());
                }
                menu_layers = mc125::render::build_menu_overlay_layers(
                    screens, render_btns, sp_gui_w, sp_gui_h);
                if (screens.current() == mc125::ui::screen_kind::world_select) {
                    const auto rows = mc125::ui::layout_list_rows(
                        sp_worlds, {}, sp_selected_world,
                        sp_gui_w, sp_gui_h);
                    mc125::render::append_list_rows_overlay(menu_layers, rows);
                    if (sp_renaming_world) {
                        const float fw = 220.0F;
                        const float fh = 20.0F;
                        mc125::ui::ui_text_field rf;
                        rf.x = (sp_gui_w - fw) * 0.5F;
                        rf.y = 40.0F;
                        rf.width = fw;
                        rf.height = fh;
                        rf.label = "New World Name";
                        rf.value = sp_rename_buf;
                        rf.focused = true;
                        mc125::render::append_text_fields_overlay(menu_layers, {rf});
                    }
                } else if (screens.current() == mc125::ui::screen_kind::server_list) {
                    std::vector<std::string> snames, sips;
                    for (const auto& sv : sp_servers) { snames.push_back(sv.name); sips.push_back(sv.ip); }
                    const auto rows = mc125::ui::layout_list_rows(
                        snames, sips, sp_selected_server,
                        sp_gui_w, sp_gui_h);
                    mc125::render::append_list_rows_overlay(menu_layers, rows);
                } else if (screens.current() == mc125::ui::screen_kind::texture_packs) {
                    const auto rows = mc125::ui::layout_list_rows(
                        {"Default"}, {"The default look of Minecraft"}, 0U,
                        sp_gui_w, sp_gui_h);
                    mc125::render::append_list_rows_overlay(menu_layers, rows);
                } else if (screens.current() == mc125::ui::screen_kind::language) {
                    const auto rows = mc125::ui::layout_list_rows(
                        {"English (US)"}, {sp_opts.lang}, 0U,
                        sp_gui_w, sp_gui_h);
                    mc125::render::append_list_rows_overlay(menu_layers, rows);
                } else if (screens.current() == mc125::ui::screen_kind::achievements) {
                    const auto rows = mc125::ui::layout_list_rows(
                        {"Taking Inventory", "Getting Wood", "Benchmarking"},
                        {"Press 'E'", "Punch a tree", "Craft a workbench"}, 0U,
                        sp_gui_w, sp_gui_h);
                    mc125::render::append_list_rows_overlay(menu_layers, rows);
                } else if (screens.current() == mc125::ui::screen_kind::statistics) {
                    const auto rows = mc125::ui::layout_list_rows(
                        {"World Time", "Player Health", "XP Level"},
                        {std::to_string(lw.time()), std::to_string(vitals.health), std::to_string(hud_st.xp_level)}, 0U,
                        sp_gui_w, sp_gui_h);
                    mc125::render::append_list_rows_overlay(menu_layers, rows);
                } else if (screens.current() == mc125::ui::screen_kind::create_world ||
                           screens.current() == mc125::ui::screen_kind::direct_connect ||
                           screens.current() == mc125::ui::screen_kind::add_server) {
                    const auto fields = mc125::ui::layout_text_fields(
                        screens.current(), sp_gui_w, sp_gui_h,
                        sp_create_world, sp_srv_name_in, sp_srv_ip_in, sp_focused_field);
                    mc125::render::append_text_fields_overlay(menu_layers, fields);
                }
                menu_btn_rects.reserve(btns.size());
                for (const auto& b : btns) {
                    const bool hov = sp_gui_mx >= b.x && sp_gui_mx <= b.x + b.width &&
                                     sp_gui_my >= b.y && sp_gui_my <= b.y + b.height;
                    menu_btn_rects.push_back(mc125::render::ui_quad_rect{b.x, b.y, b.width, b.height, hov});
                }
            }
            mc125::render::ui_overlay_layers chat_layers;
            if (chat_in.is_open() || chat_log.size() > 0U) {
                chat_layers = mc125::render::build_chat_overlay_layers(
                    chat_log, chat_in, static_cast<float>(opts.width), static_cast<float>(opts.height));
            }
            hud_st.station_grid_size = station_mode;
            if (station_mode == 4U) {
                const auto it_f = furnaces.find(active_furnace_pos);
                if (it_f != furnaces.end()) {
                    hud_st.furnace_burning = it_f->second.is_burning();
                    hud_st.furnace_progress =
                        static_cast<float>(it_f->second.cook_time) /
                        static_cast<float>(mc125::world::furnace_state::cook_duration_ticks);
                }
            }
            r.render_hud(opts.width, opts.height, hud_st);
            if (!screens.captures_cursor()) {
                if (screens.current() == mc125::ui::screen_kind::title) {
                    r.render_title_backdrop(opts.width, opts.height);
                    r.render_title_logo(opts.width, opts.height);
                }
                if (!menu_layers.background.indices.empty()) {
                    r.render_overlay(sp_gui_w_i, sp_gui_h_i, menu_layers.background, false);
                }
                if (r.has_gui_texture() && !menu_btn_rects.empty()) {
                    r.render_gui_buttons(sp_gui_w_i, sp_gui_h_i, menu_btn_rects);
                }
                if (!menu_layers.text.indices.empty()) {
                    r.render_overlay(sp_gui_w_i, sp_gui_h_i, menu_layers.text, true);
                }
            }
            if (!chat_layers.background.indices.empty()) {
                r.render_overlay(opts.width, opts.height, chat_layers.background, false);
            }
            if (!chat_layers.text.indices.empty()) {
                r.render_overlay(opts.width, opts.height, chat_layers.text, true);
            }
            window.swap_buffers();
        }
        if (!window.is_focused()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        const int ticks = world_clock.advance(static_cast<double>(dt));
        if (ticks > 0) {
            lw.advance_time(static_cast<std::int64_t>(ticks));
            std::size_t executed_ticks = 0U;
            for (int t = 0; t < ticks; ++t) {
                executed_ticks += tick_scheduler.tick(lw.world());
                const int effect_hp = effects.tick();
                if (effect_hp < 0) {
                    (void)vitals.apply_damage(static_cast<std::int16_t>(-effect_hp));
                } else if (effect_hp > 0 && vitals.health < mc125::world::player_vitals::max_health) {
                    vitals.health = static_cast<std::int16_t>(
                        std::min<int>(mc125::world::player_vitals::max_health, vitals.health + effect_hp));
                }
                for (auto& cart : carts) {
                    mc125::world::tick_minecart(cart, lw.world());
                }
                (void)projectiles.tick(lw.world(), mobs);
                if (const auto arrow_dmg = projectiles.check_player_hit(player.x, player.y, player.z); arrow_dmg > 0) {
                    const float dmg_mult = effects.damage_reduction_multiplier();
                    const auto scaled = static_cast<std::int16_t>(
                        std::max(0, static_cast<int>(std::lround(static_cast<float>(arrow_dmg) * dmg_mult))));
                    if (scaled > 0 && vitals.apply_damage(scaled)) {
                        sound.play(mc125::audio::sound_event::hurt);
                    }
                }
                if (bobber_active) {
                    active_bobber.tick(lw.world(), sp_rng);
                }
                for (auto& bkv : brewing_stands) {
                    (void)bkv.second.tick();
                }
                const auto pbx = static_cast<std::int32_t>(std::floor(player.x));
                const auto pby = static_cast<std::int32_t>(std::floor(player.y));
                const auto pbz = static_cast<std::int32_t>(std::floor(player.z));
                const auto feet_id = lw.world().get_block_id(pbx, pby, pbz);
                if (feet_id == mc125::world::block_stone_pressure_plate ||
                    feet_id == mc125::world::block_wood_pressure_plate) {
                    (void)mc125::world::step_pressure_plate_tick(lw.world(), pbx, pby, pbz, true, &tick_scheduler);
                }
                if (portal_cooldown > 0) {
                    --portal_cooldown;
                } else if (feet_id == 90U) {
                    current_dim = (current_dim == 0) ? -1 : 0;
                    const auto dcx = static_cast<std::int32_t>(std::floor(player.x / 16.0));
                    const auto dcz = static_cast<std::int32_t>(std::floor(player.z / 16.0));
                    if (current_dim == -1) {
                        lw.generate_nether_chunk(dcx, dcz);
                    } else {
                        lw.generate_terrain_chunk(dcx, dcz);
                    }
                    portal_cooldown = 80;
                    mark_block_dirty(pbx, pbz);
                } else if (feet_id == 119U) {
                    (void)lw.end_portals()[std::make_tuple(pbx, pby, pbz)];
                    current_dim = (current_dim == 1) ? 0 : 1;
                    const auto dcx = static_cast<std::int32_t>(std::floor(player.x / 16.0));
                    const auto dcz = static_cast<std::int32_t>(std::floor(player.z / 16.0));
                    if (current_dim == 1) {
                        lw.generate_end_chunk(dcx, dcz);
                    } else {
                        lw.generate_terrain_chunk(dcx, dcz);
                    }
                    portal_cooldown = 80;
                    mark_block_dirty(pbx, pbz);
                }
                item_drops.tick(lw.world());
                particles.tick();
                const float fx_exh = effects.hunger_exhaustion_per_tick();
                if (fx_exh > 0.0F) {
                    vitals.add_exhaustion(fx_exh);
                }
                if (effects.can_breathe_underwater()) {
                    vitals.air_ticks = mc125::world::player_vitals::max_air_ticks;
                }
                sp_weather.tick();
                vitals.tick();
                const auto raw_mob_dmg = mobs.tick_with_target(lw.world(), player.x, player.y, player.z);
                const std::int16_t mob_dmg = [&]() noexcept -> std::int16_t {
                    switch (sp_opts.difficulty & 3) {
                        case 0: return 0;  // Peaceful
                        case 1: return static_cast<std::int16_t>(raw_mob_dmg / 2);  // Easy
                        case 3: return static_cast<std::int16_t>((raw_mob_dmg * 3) / 2);  // Hard
                        default: return raw_mob_dmg;  // Normal
                    }
                }();
                for (const auto& exp : mobs.drain_explosions()) {
                    if (sp_opts.particles < 2) {
                        particles.spawn_block_burst(exp[0], exp[1] + 0.5, exp[2]);
                    }
                    sound.play_at(mc125::audio::sound_event::hurt,
                                  static_cast<float>(exp[0]),
                                  static_cast<float>(exp[1]),
                                  static_cast<float>(exp[2]));
                    const auto cx0 = static_cast<std::int32_t>(std::floor(exp[0]));
                    const auto cy0 = static_cast<std::int32_t>(std::floor(exp[1]));
                    const auto cz0 = static_cast<std::int32_t>(std::floor(exp[2]));
                    for (std::int32_t dy = -1; dy <= 1; ++dy) {
                        for (std::int32_t dz = -1; dz <= 1; ++dz) {
                            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                                const auto bid = lw.world().get_block_id(cx0 + dx, cy0 + dy, cz0 + dz);
                                if (bid != 0U && bid != 7U && bid != 8U && bid != 9U && bid != 10U && bid != 11U) {
                                    lw.world().set_block(cx0 + dx, cy0 + dy, cz0 + dz, 0, 0);
                                    mark_block_dirty(cx0 + dx, cz0 + dz);
                                }
                            }
                        }
                    }
                }
                for (const auto& arr : mobs.drain_arrows()) {
                    (void)projectiles.spawn_arrow(arr[0], arr[1], arr[2], arr[3], arr[4], arr[5], 2);
                }
                if ((lw.time() % 20LL) == 0LL) {
                    (void)mobs.apply_sunlight_burn(lw.world(), lw.time());
                }
                if ((lw.time() % 100LL) == 0LL) {
                    (void)mobs.despawn_far_mobs(player.x, player.y, player.z, 128.0);
                    (void)mobs.try_natural_spawn(lw.world(), player.x, player.y, player.z, lw.time());
                }
                if (mob_dmg > 0) {
                    const float dmg_mult = effects.damage_reduction_multiplier();
                    const auto scaled_dmg = static_cast<std::int16_t>(
                        std::max(0, static_cast<int>(std::lround(static_cast<float>(mob_dmg) * dmg_mult))));
                    if (scaled_dmg > 0 && vitals.apply_damage(scaled_dmg)) {
                        sound.play(mc125::audio::sound_event::hurt);
                    }
                }
                const auto fall_dmg = vitals.update_fall(player.y - prev_player_y, player.on_ground);
                prev_player_y = player.y;
                if (fall_dmg > 0) {
                    sound.play(mc125::audio::sound_event::hurt);
                }
                if (vitals.is_dead()) {
                    vitals.respawn();
                    player.x = static_cast<double>(lw.spawn_x()) + 0.5;
                    player.y = static_cast<double>(lw.spawn_y());
                    player.z = static_cast<double>(lw.spawn_z()) + 0.5;
                    prev_player_y = player.y;
                }
                if (item_drops.collect_near(player.x, player.y + 0.5, player.z, 1.5, hotbar) > 0U) {
                    sound.play(mc125::audio::sound_event::pickup);
                }
                for (auto& kv : furnaces) {
                    const bool was_burning = kv.second.is_burning();
                    kv.second.tick();
                    const bool now_burning = kv.second.is_burning();
                    if (was_burning != now_burning) {
                        const auto [fx, fy, fz] = kv.first;
                        const std::uint16_t fid = now_burning ? 62U : 61U;
                        lw.world().set_block(fx, fy, fz, fid, 0);
                        lw.world().relight_block(fx, fy, fz);
                        mark_block_dirty(fx, fz);
                    }
                }
            }
            if (executed_ticks > 0U) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    for (std::int32_t dz = -1; dz <= 1; ++dz) {
                        dirty_chunks.insert(std::make_pair(pcx + dx, pcz + dz));
                    }
                }
            }
        }
        ++frames;
    }

    for (const auto& key : dirty_save_chunks) {
        (void)lw.save_chunk_anvil(world_dir, key.first, key.second);
    }

    (void)mc125::ui::save_options_txt("options.txt", sp_opts);
    lw.set_player_pos(player.x, player.y, player.z);
    (void)lw.save_level_dat(world_dir);
    return 0;
}

play_options parse_play_options(int argc, char** argv, int start_idx) {
    play_options opts;
    for (int i = start_idx; i + 1 < argc; i += 2) {
        const std::string flag = argv[i];
        const std::string val = argv[i + 1];
        if (flag == "--assets") {
            opts.assets_path = val;
        } else if (flag == "--width") {
            opts.width = std::atoi(val.c_str());
        } else if (flag == "--height") {
            opts.height = std::atoi(val.c_str());
        } else if (flag == "--max-frames") {
            opts.max_frames = static_cast<std::size_t>(std::strtoull(val.c_str(), nullptr, 10));
        } else if (flag == "--seed") {
            opts.seed = std::strtoll(val.c_str(), nullptr, 10);
        } else if (flag == "--terrain") {
            opts.terrain = val;
        } else if (flag == "--username") {
            opts.username = val;
        } else if (flag == "--renderer") {
            opts.renderer = val;
        }
    }
    return opts;
}

}  // namespace

int main(int argc, char** argv) {
    // Portable double-click launch: start offline singleplayer in current directory.
    if (argc == 1) {
        play_options opts;
        opts.username = load_portable_username("username.txt");
        opts.assets_path = find_portable_assets();
        opts.start_on_title = true;
        std::error_code ec;
        std::filesystem::create_directories("saves/world", ec);
        std::cout << "Starting offline mode as " << opts.username
                  << " (options: options.txt, saves: saves/world)\n";
        std::string cur_world = "saves/world";
        play_options cur_opts = opts;
        for (;;) {
            next_session_request next_req;
            const int rc = run_singleplayer(cur_world, cur_opts, &next_req);
            if (next_req.switch_world) {
                cur_world = std::move(next_req.target);
                cur_opts = std::move(next_req.opts);
                continue;
            }
            if (next_req.join_server) {
                return run_play(next_req.target, next_req.port, next_req.opts.username, next_req.opts);
            }
            return rc;
        }
    }

    if (argc == 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")) {
        std::cout << "Usage:\n"
                  << "  mc125_client                                (portable offline launch; reads username.txt/options.txt)\n"
                  << "  mc125_client ping <host> <port>\n"
                  << "  mc125_client connect <host> <port> <username> [--max-packets N]\n"
                  << "  mc125_client play <host> <port> <username> [--assets <path>] [--width W] [--height H] [--max-frames N]\n"
                  << "  mc125_client singleplayer <world_dir> [--seed S] [--terrain flat|procedural] [--assets <path>] [--width W] [--height H] [--max-frames N] [--renderer opengl|vulkan|auto]\n";
        return 0;
    }

    if (argc < 3) {
        std::cerr << "Invalid arguments. Run with --help for usage.\n";
        return 2;
    }

    const std::string cmd = argv[1];
    if (cmd == "singleplayer") {
        std::string cur_world = argv[2];
        play_options cur_opts = parse_play_options(argc, argv, 3);
        for (;;) {
            next_session_request next_req;
            const int rc = run_singleplayer(cur_world, cur_opts, &next_req);
            if (next_req.switch_world) {
                cur_world = std::move(next_req.target);
                cur_opts = std::move(next_req.opts);
                continue;
            }
            if (next_req.join_server) {
                return run_play(next_req.target, next_req.port, next_req.opts.username, next_req.opts);
            }
            return rc;
        }
    }
    if (argc < 4) {
        std::cerr << "Missing host or port\n";
        return 2;
    }

    const std::string host = argv[2];
    const auto port = static_cast<std::uint16_t>(std::atoi(argv[3]));

    if (cmd == "ping") {
        return run_ping(host, port);
    }
    if (cmd == "connect" && argc >= 5) {
        std::size_t max_packets = 0;
        if (argc >= 7 && std::string(argv[5]) == "--max-packets") {
            max_packets = static_cast<std::size_t>(std::strtoull(argv[6], nullptr, 10));
        }
        return run_connect(host, port, argv[4], max_packets);
    }
    if (cmd == "play" && argc >= 5) {
        return run_play(host, port, argv[4], parse_play_options(argc, argv, 5));
    }

    std::cerr << "Invalid command or missing arguments\n";
    return 2;
}

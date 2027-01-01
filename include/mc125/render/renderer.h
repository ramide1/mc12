#pragma once

#include "mc125/assets/png_decoder.h"
#include "mc125/assets/zip_reader.h"
#include "mc125/render/chunk_mesher.h"
#include "mc125/world/entity_tracker.h"
#include "mc125/world/particles.h"
#include "mc125/world/projectiles.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace mc125::render {

enum class gl_backend : std::uint8_t {
    none = 0,
    gl_1x_fixed = 1,   // OpenGL 1.0 - 1.5 (fixed-function glBegin/glEnd)
    gl_2x_compat = 2,  // OpenGL 2.0 - 2.x (compatibility pipeline)
    gl_3x_4x_core = 3  // OpenGL 3.0 - 4.x (programmable core pipeline)
};

using mat4 = std::array<float, 16>;

struct camera {
    float x{0.0F};
    float y{70.0F};
    float z{0.0F};
    float yaw_deg{0.0F};
    float pitch_deg{0.0F};
    float fov_deg{70.0F};
    float near_plane{0.05F};
    float far_plane{256.0F};
};

struct core_shader_source {
    std::string vertex;
    std::string fragment;
};

struct sky_color {
    float r{0.47F};
    float g{0.65F};
    float b{1.0F};
};

struct fog_params {
    float r{0.47F};
    float g{0.65F};
    float b{1.0F};
    float start{48.0F};
    float end{64.0F};
    bool enabled{true};
};

// Computes distance fog and underwater/lava tint matching vanilla MC 1.2.5 behavior.
[[nodiscard]] fog_params compute_fog_params(
    sky_color sky, float render_distance_blocks,
    bool in_water = false, bool in_lava = false) noexcept;

// Computes MC 1.2.5 day/night sky RGB from world time ticks (24000 ticks = 1 day).
[[nodiscard]] sky_color compute_sky_color(std::int64_t world_time) noexcept;
// Builds a vanilla MC 1.2.5-style 16x16 dynamic lightmap (X = block light 0..15, Y = sky light 0..15).
[[nodiscard]] std::array<std::uint8_t, 16U * 16U * 4U> compute_lightmap_rgba(
    std::int64_t world_time, float rain_strength = 0.0F, float gamma = 0.5F) noexcept;
[[nodiscard]] assets::image_rgba8 build_lightmap_image(
    std::int64_t world_time, float rain_strength = 0.0F, float gamma = 0.5F);
[[nodiscard]] sky_color sample_lightmap_rgb(
    std::uint8_t block_light, std::uint8_t sky_light,
    std::int64_t world_time, float rain_strength = 0.0F, float gamma = 0.5F) noexcept;
[[nodiscard]] float compute_celestial_angle(std::int64_t world_time) noexcept;
[[nodiscard]] chunk_mesh build_sky_celestial_mesh(std::int64_t world_time);
[[nodiscard]] chunk_mesh build_sign_text_mesh(
    float x, float y, float z,
    std::uint8_t meta, bool wall_sign,
    const std::array<std::string, 4>& lines);
[[nodiscard]] chunk_mesh build_clouds_mesh(std::int64_t world_time, bool fancy = true);
[[nodiscard]] chunk_mesh build_stars_mesh(std::int64_t world_time);
// Generates vertical rain streaks or falling snow flakes around camera coords.
[[nodiscard]] chunk_mesh build_weather_mesh(
    float cam_x, float cam_y, float cam_z,
    std::int64_t world_time, float rain_strength, bool snow);

enum class texture_fx_kind : std::uint8_t {
    water_still = 0,
    lava_still = 1,
    fire = 2,
    portal = 3
};

// Generates a procedural 16x16 RGBA8 animated tile frame matching vanilla MC 1.2.5 TextureFX.
[[nodiscard]] std::array<std::uint8_t, 16U * 16U * 4U> compute_texture_fx_tile(
    texture_fx_kind kind, std::uint32_t tick) noexcept;
// Patches animated TextureFX tiles (water 205, lava 237, fire 31, portal 224) into a 16x16 terrain atlas.
void patch_terrain_atlas_fx(assets::image_rgba8& atlas, std::uint32_t tick) noexcept;

struct hud_state {
    std::size_t selected_slot{0};
    std::array<bool, 9> slot_occupied{};
    std::array<std::int16_t, 9> slot_item_id{-1, -1, -1, -1, -1, -1, -1, -1, -1};
    std::array<std::uint8_t, 9> slot_count{};
    std::int16_t health{20};
    std::int16_t food{20};
    int armor{0};                       // 0..20
    float xp_progress{0.0F};            // [0, 1]
    int xp_level{0};
    std::int16_t cursor_item_id{-1};
    float cursor_x{0.0F};
    float cursor_y{0.0F};
    std::array<std::int16_t, 27> main_item_id{
        -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1};
    std::array<std::int16_t, 4> armor_item_id{-1, -1, -1, -1};
    bool station_open{false};
    std::uint8_t station_grid_size{0};  // 2=2x2, 3=3x3, 4=furnace, 5=chest(27)
    bool furnace_burning{false};
    float furnace_progress{0.0F};       // [0, 1]
};

struct ui_quad_rect {
    float x{0.0F};
    float y{0.0F};
    float w{0.0F};
    float h{0.0F};
    bool hovered{false};
};

// Builds a 2D NDC crosshair + 9-slot hotbar overlay mesh (reuses chunk_mesh layout).
[[nodiscard]] chunk_mesh build_hud_mesh(int width, int height, const hud_state& hud,
                                        bool include_crosshair = true,
                                        bool include_hotbar_bg = true,
                                        bool include_stat_bars = true);
// Builds textured 2D NDC icon quads mapped from terrain.png for occupied hotbar block slots.
[[nodiscard]] chunk_mesh build_hud_icon_mesh(int width, int height, const hud_state& hud);
// Builds simple 3D bounding-box meshes for tracked multiplayer entities.
[[nodiscard]] chunk_mesh build_entity_mesh(const world::entity_tracker& tracker);
[[nodiscard]] chunk_mesh build_particle_mesh(const world::particle_manager& particles);
[[nodiscard]] chunk_mesh build_projectile_mesh(const world::projectile_manager& projectiles);

[[nodiscard]] gl_backend select_gl_backend(int major, int minor) noexcept;
[[nodiscard]] std::string_view backend_name(gl_backend backend) noexcept;

[[nodiscard]] mat4 make_perspective(float fov_deg, float aspect, float near_p, float far_p) noexcept;
[[nodiscard]] mat4 make_view_matrix(const camera& cam) noexcept;
[[nodiscard]] mat4 multiply_mat4(const mat4& a, const mat4& b) noexcept;

// Generates GLSL shader pair tailored to the negotiated OpenGL 3.x/4.x or GL ES 3.0 version.
[[nodiscard]] core_shader_source make_core_shader_source(
    int gl_major, int gl_minor, bool use_gles = false);

class renderer {
public:
    renderer() = default;
    ~renderer() noexcept;

    renderer(const renderer&) = delete;
    renderer& operator=(const renderer&) = delete;
    renderer(renderer&& other) noexcept;
    renderer& operator=(renderer&& other) noexcept;

    [[nodiscard]] bool init(int gl_major, int gl_minor) noexcept;
    [[nodiscard]] bool upload_terrain_texture(const assets::image_rgba8& image) noexcept;
    [[nodiscard]] bool load_terrain_from_zip(const assets::zip_reader& archive);
    [[nodiscard]] bool upload_font_texture(const assets::image_rgba8& image) noexcept;
    [[nodiscard]] bool load_font_from_zip(const assets::zip_reader& archive);
    [[nodiscard]] bool upload_ui_background_texture(const assets::image_rgba8& image) noexcept;
    [[nodiscard]] bool load_ui_background_from_zip(const assets::zip_reader& archive);
    [[nodiscard]] bool upload_title_logo_texture(const assets::image_rgba8& image) noexcept;
    [[nodiscard]] bool load_title_logo_from_zip(const assets::zip_reader& archive);
    [[nodiscard]] bool upload_gui_texture(const assets::image_rgba8& image) noexcept;
    [[nodiscard]] bool load_gui_from_zip(const assets::zip_reader& archive);
    [[nodiscard]] bool upload_icons_texture(const assets::image_rgba8& image) noexcept;
    [[nodiscard]] bool load_icons_from_zip(const assets::zip_reader& archive);
    [[nodiscard]] bool upload_inventory_texture(const assets::image_rgba8& image) noexcept;
    [[nodiscard]] bool load_inventory_from_zip(const assets::zip_reader& archive);
    void release_textures() noexcept;
    void release_resources() noexcept;

    void set_world_time(std::int64_t world_time) noexcept { world_time_ = world_time; }
    [[nodiscard]] std::int64_t world_time() const noexcept { return world_time_; }
    [[nodiscard]] sky_color cached_sky_color() const noexcept {
        std::int64_t m = world_time_ % 24000;
        if (m < 0) m += 24000;
        if (m != cached_sky_time_mod_) {
            cached_sky_time_mod_ = m;
            cached_sky_color_ = compute_sky_color(m);
        }
        return cached_sky_color_;
    }
    void render_frame(int width, int height, const camera& cam,
                      const std::vector<chunk_mesh>& meshes) noexcept;
    void render_hud(int width, int height, const hud_state& hud) noexcept;
    // Draws an untextured 2D NDC overlay mesh (menu, chat, buttons) on top of the frame.
    void render_overlay(int width, int height, const chunk_mesh& overlay,
                        bool use_font_texture = false) noexcept;
    void render_title_backdrop(int width, int height) noexcept;
    void render_title_logo(int width, int height) noexcept;
    void render_gui_buttons(int width, int height, const std::vector<ui_quad_rect>& buttons) noexcept;

    [[nodiscard]] gl_backend active_backend() const noexcept { return backend_; }
    [[nodiscard]] std::size_t last_draw_vertices() const noexcept { return last_draw_vertices_; }
    [[nodiscard]] std::size_t last_hud_vertices() const noexcept { return last_hud_vertices_; }
    [[nodiscard]] bool has_terrain_texture() const noexcept { return has_terrain_texture_; }
    [[nodiscard]] bool has_font_texture() const noexcept { return has_font_texture_; }
    [[nodiscard]] bool has_ui_background_texture() const noexcept { return has_ui_bg_texture_; }
    [[nodiscard]] bool has_title_logo_texture() const noexcept { return has_title_logo_texture_; }
    [[nodiscard]] bool has_gui_texture() const noexcept { return has_gui_texture_; }
    [[nodiscard]] bool has_icons_texture() const noexcept { return has_icons_texture_; }
    [[nodiscard]] bool has_inventory_texture() const noexcept { return has_inventory_texture_; }
    [[nodiscard]] bool has_lightmap_texture() const noexcept { return has_lightmap_texture_; }
    [[nodiscard]] bool update_lightmap_texture(
        std::int64_t world_time, float rain_strength = 0.0F, float gamma = 0.5F) noexcept;
    void set_fog_state(bool in_water, bool in_lava, float render_distance_blocks) noexcept;
    void set_anaglyph_3d(bool enabled) noexcept { anaglyph_3d_ = enabled; }
    [[nodiscard]] bool anaglyph_3d() const noexcept { return anaglyph_3d_; }
    void set_gui_scale(int scale) noexcept { gui_scale_ = (scale < 0) ? 0 : (scale > 3 ? 3 : scale); }
    [[nodiscard]] int gui_scale() const noexcept { return gui_scale_; }
    // Vanilla MC 1.2.5 ScaledResolution scale factor (0=Auto, 1=Small, 2=Normal, 3=Large).
    [[nodiscard]] static int effective_gui_scale(int width, int height, int gui_scale_setting) noexcept;
    [[nodiscard]] std::uint32_t terrain_width() const noexcept { return terrain_width_; }
    [[nodiscard]] std::uint32_t terrain_height() const noexcept { return terrain_height_; }
    [[nodiscard]] bool core_pipeline_ready() const noexcept { return core_pipeline_ready_; }

private:
    [[nodiscard]] bool init_core_pipeline() noexcept;

    gl_backend backend_{gl_backend::none};
    int gl_major_{0};
    int gl_minor_{0};
    std::size_t last_draw_vertices_{0};
    std::size_t last_hud_vertices_{0};
    std::int64_t world_time_{6000};
    mutable std::int64_t cached_sky_time_mod_{-1};
    mutable sky_color cached_sky_color_{};
    bool has_terrain_texture_{false};
    std::uint32_t terrain_width_{0};
    std::uint32_t terrain_height_{0};
    std::uint32_t terrain_tex_id_{0};
    bool has_font_texture_{false};
    std::uint32_t font_tex_id_{0};
    bool has_ui_bg_texture_{false};
    std::uint32_t ui_bg_tex_id_{0};
    bool has_title_logo_texture_{false};
    std::uint32_t title_logo_tex_id_{0};
    std::uint32_t title_logo_width_{0};
    std::uint32_t title_logo_height_{0};
    bool has_gui_texture_{false};
    std::uint32_t gui_tex_id_{0};
    bool has_icons_texture_{false};
    std::uint32_t icons_tex_id_{0};
    bool has_inventory_texture_{false};
    std::uint32_t inventory_tex_id_{0};
    bool has_lightmap_texture_{false};
    std::uint32_t lightmap_tex_id_{0};
    std::int64_t cached_lightmap_time_mod_{-1};
    int cached_lightmap_rain_bucket_{-1};
    int cached_lightmap_gamma_bucket_{-1};
    std::uint32_t core_program_id_{0};
    std::uint32_t core_vao_id_{0};
    std::uint32_t core_vbo_id_{0};
    std::uint32_t core_ebo_id_{0};
    std::int32_t u_mvp_loc_{-1};
    std::int32_t u_tex_loc_{-1};
    std::int32_t u_has_tex_loc_{-1};
    std::int32_t u_lightmap_loc_{-1};
    std::int32_t u_use_lightmap_loc_{-1};
    std::int32_t u_fog_color_loc_{-1};
    std::int32_t u_fog_start_loc_{-1};
    std::int32_t u_fog_end_loc_{-1};
    std::int32_t u_fog_enabled_loc_{-1};
    bool fog_in_water_{false};
    bool fog_in_lava_{false};
    float fog_render_distance_{64.0F};
    bool anaglyph_3d_{false};
    int gui_scale_{0};
    bool core_pipeline_ready_{false};
};

}  // namespace mc125::render

#pragma once

#include "mc125/assets/png_decoder.h"
#include "mc125/assets/zip_reader.h"
#include "mc125/render/chunk_mesher.h"

#include <array>
#include <cstdint>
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

[[nodiscard]] gl_backend select_gl_backend(int major, int minor) noexcept;
[[nodiscard]] std::string_view backend_name(gl_backend backend) noexcept;

[[nodiscard]] mat4 make_perspective(float fov_deg, float aspect, float near_p, float far_p) noexcept;
[[nodiscard]] mat4 make_view_matrix(const camera& cam) noexcept;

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
    void release_textures() noexcept;

    void render_frame(int width, int height, const camera& cam,
                      const std::vector<chunk_mesh>& meshes) noexcept;

    [[nodiscard]] gl_backend active_backend() const noexcept { return backend_; }
    [[nodiscard]] std::size_t last_draw_vertices() const noexcept { return last_draw_vertices_; }
    [[nodiscard]] bool has_terrain_texture() const noexcept { return has_terrain_texture_; }
    [[nodiscard]] std::uint32_t terrain_width() const noexcept { return terrain_width_; }
    [[nodiscard]] std::uint32_t terrain_height() const noexcept { return terrain_height_; }

private:
    gl_backend backend_{gl_backend::none};
    int gl_major_{0};
    int gl_minor_{0};
    std::size_t last_draw_vertices_{0};
    bool has_terrain_texture_{false};
    std::uint32_t terrain_width_{0};
    std::uint32_t terrain_height_{0};
    std::uint32_t terrain_tex_id_{0};
};

}  // namespace mc125::render

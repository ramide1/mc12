#include "mc125/render/renderer.h"

#include "mc125/assets/texture_loader.h"

#include <cmath>
#include <limits>
#include <utility>

#ifdef MC125_HAVE_GLFW
#include <GLFW/glfw3.h>
#endif

namespace mc125::render {

namespace {

constexpr float pi_f = 3.14159265358979323846F;

constexpr float deg_to_rad(float deg) noexcept {
    return deg * (pi_f / 180.0F);
}

mat4 mul_mat4(const mat4& a, const mat4& b) noexcept {
    mat4 r{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0F;
            for (int k = 0; k < 4; ++k) {
                sum += a[static_cast<std::size_t>(k * 4 + row)] *
                       b[static_cast<std::size_t>(col * 4 + k)];
            }
            r[static_cast<std::size_t>(col * 4 + row)] = sum;
        }
    }
    return r;
}

mat4 make_identity() noexcept {
    return mat4{
        1.0F, 0.0F, 0.0F, 0.0F,
        0.0F, 1.0F, 0.0F, 0.0F,
        0.0F, 0.0F, 1.0F, 0.0F,
        0.0F, 0.0F, 0.0F, 1.0F};
}

}  // namespace

gl_backend select_gl_backend(int major, int minor) noexcept {
    if (major < 1 || minor < 0) {
        return gl_backend::none;
    }
    if (major >= 3) {
        return gl_backend::gl_3x_4x_core;
    }
    if (major == 2) {
        return gl_backend::gl_2x_compat;
    }
    return gl_backend::gl_1x_fixed;
}

std::string_view backend_name(gl_backend backend) noexcept {
    switch (backend) {
        case gl_backend::gl_1x_fixed:   return "OpenGL 1.x Fixed-Function";
        case gl_backend::gl_2x_compat:  return "OpenGL 2.x Compatibility";
        case gl_backend::gl_3x_4x_core: return "OpenGL 3.x/4.x Core";
        case gl_backend::none:          return "None";
    }
    return "None";
}

mat4 make_perspective(float fov_deg, float aspect, float near_p, float far_p) noexcept {
    const float safe_aspect = (aspect > 0.001F) ? aspect : 1.0F;
    const float f = 1.0F / std::tan(deg_to_rad(fov_deg) * 0.5F);
    const float inv_nf = 1.0F / (near_p - far_p);
    mat4 m{};
    m[0] = f / safe_aspect;
    m[5] = f;
    m[10] = (far_p + near_p) * inv_nf;
    m[11] = -1.0F;
    m[14] = (2.0F * far_p * near_p) * inv_nf;
    return m;
}

mat4 make_view_matrix(const camera& cam) noexcept {
    const float rx = deg_to_rad(cam.pitch_deg);
    const float ry = deg_to_rad(cam.yaw_deg);

    const float cx = std::cos(rx);
    const float sx = std::sin(rx);
    const float cy = std::cos(ry);
    const float sy = std::sin(ry);

    mat4 rot_x = make_identity();
    rot_x[5] = cx;
    rot_x[6] = sx;
    rot_x[9] = -sx;
    rot_x[10] = cx;

    mat4 rot_y = make_identity();
    rot_y[0] = cy;
    rot_y[2] = -sy;
    rot_y[8] = sy;
    rot_y[10] = cy;

    mat4 trans = make_identity();
    trans[12] = -cam.x;
    trans[13] = -cam.y;
    trans[14] = -cam.z;

    return mul_mat4(mul_mat4(rot_x, rot_y), trans);
}

renderer::~renderer() noexcept {
    release_textures();
}

renderer::renderer(renderer&& other) noexcept
    : backend_(other.backend_),
      gl_major_(other.gl_major_),
      gl_minor_(other.gl_minor_),
      last_draw_vertices_(other.last_draw_vertices_),
      has_terrain_texture_(other.has_terrain_texture_),
      terrain_width_(other.terrain_width_),
      terrain_height_(other.terrain_height_),
      terrain_tex_id_(std::exchange(other.terrain_tex_id_, 0U)) {
    other.has_terrain_texture_ = false;
    other.terrain_width_ = 0U;
    other.terrain_height_ = 0U;
}

renderer& renderer::operator=(renderer&& other) noexcept {
    if (this != &other) {
        release_textures();
        backend_ = other.backend_;
        gl_major_ = other.gl_major_;
        gl_minor_ = other.gl_minor_;
        last_draw_vertices_ = other.last_draw_vertices_;
        has_terrain_texture_ = other.has_terrain_texture_;
        terrain_width_ = other.terrain_width_;
        terrain_height_ = other.terrain_height_;
        terrain_tex_id_ = std::exchange(other.terrain_tex_id_, 0U);
        other.has_terrain_texture_ = false;
        other.terrain_width_ = 0U;
        other.terrain_height_ = 0U;
    }
    return *this;
}

bool renderer::init(int gl_major, int gl_minor) noexcept {
    backend_ = select_gl_backend(gl_major, gl_minor);
    if (backend_ == gl_backend::none) {
        return false;
    }
    gl_major_ = gl_major;
    gl_minor_ = gl_minor;
    return true;
}

bool renderer::upload_terrain_texture(const assets::image_rgba8& image) noexcept {
    if (backend_ == gl_backend::none || image.width == 0U || image.height == 0U) {
        return false;
    }
    const std::size_t max_pixels = std::numeric_limits<std::size_t>::max() / 4U;
    const auto w = static_cast<std::size_t>(image.width);
    const auto h = static_cast<std::size_t>(image.height);
    if (w > max_pixels || h > max_pixels / w) {
        return false;
    }
    if (image.pixels.size() != w * h * 4U) {
        return false;
    }

#ifdef MC125_HAVE_GLFW
    auto tex_id = static_cast<GLuint>(terrain_tex_id_);
    if (tex_id == 0U) {
        glGenTextures(1, &tex_id);
        terrain_tex_id_ = static_cast<std::uint32_t>(tex_id);
    }
    if (tex_id == 0U) {
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, tex_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
                 static_cast<GLsizei>(image.width),
                 static_cast<GLsizei>(image.height),
                 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
#endif

    terrain_width_ = image.width;
    terrain_height_ = image.height;
    has_terrain_texture_ = true;
    return true;
}

bool renderer::load_terrain_from_zip(const assets::zip_reader& archive) {
    const auto atlas = assets::load_terrain_atlas(archive);
    if (!atlas.has_value()) {
        return false;
    }
    return upload_terrain_texture(*atlas);
}

void renderer::release_textures() noexcept {
#ifdef MC125_HAVE_GLFW
    if (terrain_tex_id_ != 0U) {
        const auto tex_id = static_cast<GLuint>(terrain_tex_id_);
        glDeleteTextures(1, &tex_id);
        terrain_tex_id_ = 0U;
    }
#endif
    has_terrain_texture_ = false;
    terrain_width_ = 0U;
    terrain_height_ = 0U;
}

void renderer::render_frame(int width, int height, const camera& cam,
                            const std::vector<chunk_mesh>& meshes) noexcept {
    last_draw_vertices_ = 0U;
    if (backend_ == gl_backend::none || width <= 0 || height <= 0) {
        return;
    }

    for (const auto& mesh : meshes) {
        last_draw_vertices_ += mesh.indices.size();
    }

#ifdef MC125_HAVE_GLFW
    glViewport(0, 0, width, height);
    glClearColor(0.47F, 0.65F, 1.0F, 1.0F);  // classic MC 1.2.5 sky blue
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    if (backend_ == gl_backend::gl_1x_fixed || backend_ == gl_backend::gl_2x_compat) {
        const float aspect = static_cast<float>(width) / static_cast<float>(height);
        const mat4 proj = make_perspective(cam.fov_deg, aspect, cam.near_plane, cam.far_plane);
        const mat4 view = make_view_matrix(cam);

        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(proj.data());
        glMatrixMode(GL_MODELVIEW);
        glLoadMatrixf(view.data());

        if (has_terrain_texture_ && terrain_tex_id_ != 0U) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(terrain_tex_id_));
        }

        glBegin(GL_TRIANGLES);
        for (const auto& mesh : meshes) {
            for (const std::uint32_t idx : mesh.indices) {
                const auto& v = mesh.vertices[idx];
                glColor3ub(v.shade, v.shade, v.shade);
                glTexCoord2f(v.u, v.v);
                glVertex3f(v.x, v.y, v.z);
            }
        }
        glEnd();

        if (has_terrain_texture_ && terrain_tex_id_ != 0U) {
            glDisable(GL_TEXTURE_2D);
        }
    }
#else
    (void)cam;
#endif
}

}  // namespace mc125::render

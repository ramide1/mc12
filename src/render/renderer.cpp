#include "mc125/render/renderer.h"
#include "mc125/render/bitmap_font.h"

#include "mc125/assets/texture_loader.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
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

mat4 make_identity() noexcept {
    return mat4{
        1.0F, 0.0F, 0.0F, 0.0F,
        0.0F, 1.0F, 0.0F, 0.0F,
        0.0F, 0.0F, 1.0F, 0.0F,
        0.0F, 0.0F, 0.0F, 1.0F};
}

std::string glsl_version_directive(int gl_major, int gl_minor) {
    if (gl_major > 3 || (gl_major == 3 && gl_minor >= 3)) {
        return "#version 330 core\n";
    }
    if (gl_major == 3 && gl_minor == 2) {
        return "#version 150 core\n";
    }
    if (gl_major == 3 && gl_minor == 1) {
        return "#version 140\n";
    }
    return "#version 130\n";
}

#ifdef MC125_HAVE_GLFW
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_TEXTURE1
#define GL_TEXTURE1 0x84C1
#endif
#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif
#ifndef GL_COMPILE_STATUS
#define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
#define GL_LINK_STATUS 0x8B82
#endif
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#endif
#ifndef GL_DYNAMIC_DRAW
#define GL_DYNAMIC_DRAW 0x88E8
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif

#ifndef APIENTRY
#define APIENTRY
#endif
using pfn_create_shader = GLuint (APIENTRY *)(GLenum);
using pfn_shader_source = void (APIENTRY *)(GLuint, GLsizei, const char* const*, const GLint*);
using pfn_compile_shader = void (APIENTRY *)(GLuint);
using pfn_get_shader_iv = void (APIENTRY *)(GLuint, GLenum, GLint*);
using pfn_create_program = GLuint (APIENTRY *)();
using pfn_attach_shader = void (APIENTRY *)(GLuint, GLuint);
using pfn_link_program = void (APIENTRY *)(GLuint);
using pfn_get_program_iv = void (APIENTRY *)(GLuint, GLenum, GLint*);
using pfn_delete_shader = void (APIENTRY *)(GLuint);
using pfn_delete_program = void (APIENTRY *)(GLuint);
using pfn_use_program = void (APIENTRY *)(GLuint);
using pfn_bind_attrib_loc = void (APIENTRY *)(GLuint, GLuint, const char*);
using pfn_get_uniform_loc = GLint (APIENTRY *)(GLuint, const char*);
using pfn_uniform_mat4 = void (APIENTRY *)(GLint, GLsizei, GLboolean, const GLfloat*);
using pfn_uniform_1i = void (APIENTRY *)(GLint, GLint);
using pfn_uniform_1f = void (APIENTRY *)(GLint, GLfloat);
using pfn_uniform_3f = void (APIENTRY *)(GLint, GLfloat, GLfloat, GLfloat);
using pfn_gen_vertex_arrays = void (APIENTRY *)(GLsizei, GLuint*);
using pfn_bind_vertex_array = void (APIENTRY *)(GLuint);
using pfn_delete_vertex_arrays = void (APIENTRY *)(GLsizei, const GLuint*);
using pfn_gen_buffers = void (APIENTRY *)(GLsizei, GLuint*);
using pfn_bind_buffer = void (APIENTRY *)(GLenum, GLuint);
using pfn_buffer_data = void (APIENTRY *)(GLenum, std::ptrdiff_t, const void*, GLenum);
using pfn_delete_buffers = void (APIENTRY *)(GLsizei, const GLuint*);
using pfn_enable_vertex_attrib = void (APIENTRY *)(GLuint);
using pfn_vertex_attrib_ptr = void (APIENTRY *)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
using pfn_active_texture = void (APIENTRY *)(GLenum);

struct core_gl_procs {
    pfn_create_shader create_shader{nullptr};
    pfn_shader_source shader_source{nullptr};
    pfn_compile_shader compile_shader{nullptr};
    pfn_get_shader_iv get_shader_iv{nullptr};
    pfn_create_program create_program{nullptr};
    pfn_attach_shader attach_shader{nullptr};
    pfn_link_program link_program{nullptr};
    pfn_get_program_iv get_program_iv{nullptr};
    pfn_delete_shader delete_shader{nullptr};
    pfn_delete_program delete_program{nullptr};
    pfn_use_program use_program{nullptr};
    pfn_bind_attrib_loc bind_attrib_loc{nullptr};
    pfn_get_uniform_loc get_uniform_loc{nullptr};
    pfn_uniform_mat4 uniform_mat4{nullptr};
    pfn_uniform_1i uniform_1i{nullptr};
    pfn_uniform_1f uniform_1f{nullptr};
    pfn_uniform_3f uniform_3f{nullptr};
    pfn_gen_vertex_arrays gen_vertex_arrays{nullptr};
    pfn_bind_vertex_array bind_vertex_array{nullptr};
    pfn_delete_vertex_arrays delete_vertex_arrays{nullptr};
    pfn_gen_buffers gen_buffers{nullptr};
    pfn_bind_buffer bind_buffer{nullptr};
    pfn_buffer_data buffer_data{nullptr};
    pfn_delete_buffers delete_buffers{nullptr};
    pfn_enable_vertex_attrib enable_vertex_attrib{nullptr};
    pfn_vertex_attrib_ptr vertex_attrib_ptr{nullptr};
    pfn_active_texture active_texture{nullptr};

    template <typename T>
    static T load_fn(const char* name) noexcept {
        return reinterpret_cast<T>(glfwGetProcAddress(name));
    }

    bool load_all() noexcept {
        create_shader = load_fn<pfn_create_shader>("glCreateShader");
        shader_source = load_fn<pfn_shader_source>("glShaderSource");
        compile_shader = load_fn<pfn_compile_shader>("glCompileShader");
        get_shader_iv = load_fn<pfn_get_shader_iv>("glGetShaderiv");
        create_program = load_fn<pfn_create_program>("glCreateProgram");
        attach_shader = load_fn<pfn_attach_shader>("glAttachShader");
        link_program = load_fn<pfn_link_program>("glLinkProgram");
        get_program_iv = load_fn<pfn_get_program_iv>("glGetProgramiv");
        delete_shader = load_fn<pfn_delete_shader>("glDeleteShader");
        delete_program = load_fn<pfn_delete_program>("glDeleteProgram");
        use_program = load_fn<pfn_use_program>("glUseProgram");
        bind_attrib_loc = load_fn<pfn_bind_attrib_loc>("glBindAttribLocation");
        get_uniform_loc = load_fn<pfn_get_uniform_loc>("glGetUniformLocation");
        uniform_mat4 = load_fn<pfn_uniform_mat4>("glUniformMatrix4fv");
        uniform_1i = load_fn<pfn_uniform_1i>("glUniform1i");
        uniform_1f = load_fn<pfn_uniform_1f>("glUniform1f");
        uniform_3f = load_fn<pfn_uniform_3f>("glUniform3f");
        gen_vertex_arrays = load_fn<pfn_gen_vertex_arrays>("glGenVertexArrays");
        bind_vertex_array = load_fn<pfn_bind_vertex_array>("glBindVertexArray");
        delete_vertex_arrays = load_fn<pfn_delete_vertex_arrays>("glDeleteVertexArrays");
        gen_buffers = load_fn<pfn_gen_buffers>("glGenBuffers");
        bind_buffer = load_fn<pfn_bind_buffer>("glBindBuffer");
        buffer_data = load_fn<pfn_buffer_data>("glBufferData");
        delete_buffers = load_fn<pfn_delete_buffers>("glDeleteBuffers");
        enable_vertex_attrib = load_fn<pfn_enable_vertex_attrib>("glEnableVertexAttribArray");
        vertex_attrib_ptr = load_fn<pfn_vertex_attrib_ptr>("glVertexAttribPointer");
        active_texture = load_fn<pfn_active_texture>("glActiveTexture");

        return create_shader && shader_source && compile_shader && get_shader_iv &&
               create_program && attach_shader && link_program && get_program_iv &&
               delete_shader && delete_program && use_program && bind_attrib_loc &&
               get_uniform_loc && uniform_mat4 && uniform_1i && gen_vertex_arrays &&
               bind_vertex_array && delete_vertex_arrays && gen_buffers && bind_buffer &&
               buffer_data && delete_buffers && enable_vertex_attrib && vertex_attrib_ptr &&
               active_texture;
    }
};

core_gl_procs& get_core_procs() noexcept {
    static core_gl_procs procs{};
    return procs;
}

GLuint compile_shader(core_gl_procs& gl, GLenum type, const char* src) noexcept {
    const GLuint sh = gl.create_shader(type);
    if (sh == 0U) {
        return 0U;
    }
    gl.shader_source(sh, 1, &src, nullptr);
    gl.compile_shader(sh);
    GLint ok = 0;
    gl.get_shader_iv(sh, GL_COMPILE_STATUS, &ok);
    if (ok == 0) {
        gl.delete_shader(sh);
        return 0U;
    }
    return sh;
}
#endif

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

mat4 multiply_mat4(const mat4& a, const mat4& b) noexcept {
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

    return multiply_mat4(multiply_mat4(rot_x, rot_y), trans);
}

core_shader_source make_core_shader_source(int gl_major, int gl_minor, bool use_gles) {
    const std::string vs_header = use_gles
        ? std::string("#version 300 es\nprecision highp float;\n")
        : glsl_version_directive(gl_major, gl_minor);
    const std::string fs_header = use_gles
        ? std::string("#version 300 es\nprecision mediump float;\n")
        : vs_header;
    core_shader_source src;
    src.vertex = vs_header +
        "in vec3 a_pos;\n"
        "in vec2 a_uv;\n"
        "in float a_shade;\n"
        "in vec4 a_color;\n"
        "in vec2 a_light;\n"
        "uniform mat4 u_mvp;\n"
        "out vec2 v_uv;\n"
        "out float v_shade;\n"
        "out vec4 v_color;\n"
        "out vec2 v_light;\n"
        "out float v_fog_dist;\n"
        "void main() {\n"
        "    v_uv = a_uv;\n"
        "    v_shade = a_shade;\n"
        "    v_color = a_color;\n"
        "    v_light = clamp(a_light / 15.0, 0.0, 1.0);\n"
        "    vec4 clip = u_mvp * vec4(a_pos, 1.0);\n"
        "    v_fog_dist = abs(clip.w);\n"
        "    gl_Position = clip;\n"
        "}\n";
    src.fragment = fs_header +
        "in vec2 v_uv;\n"
        "in float v_shade;\n"
        "in vec4 v_color;\n"
        "in vec2 v_light;\n"
        "in float v_fog_dist;\n"
        "uniform sampler2D u_tex;\n"
        "uniform int u_has_tex;\n"
        "uniform sampler2D u_lightmap;\n"
        "uniform int u_use_lightmap;\n"
        "uniform vec3 u_fog_color;\n"
        "uniform float u_fog_start;\n"
        "uniform float u_fog_end;\n"
        "uniform int u_fog_enabled;\n"
        "out vec4 o_color;\n"
        "void main() {\n"
        "    vec4 base = (u_has_tex != 0) ? texture(u_tex, v_uv) : vec4(1.0);\n"
        "    if (u_has_tex != 0 && base.a < 0.1) discard;\n"
        "    vec3 lit = base.rgb * v_shade * v_color.rgb;\n"
        "    if (u_use_lightmap != 0) {\n"
        "        float static_lf = 0.05 + 0.95 * max(v_light.x, v_light.y);\n"
        "        vec2 lm_uv = clamp((v_light * 15.0 + 0.5) / 16.0, 0.0, 1.0);\n"
        "        vec3 lm = texture(u_lightmap, lm_uv).rgb;\n"
        "        lit = base.rgb * v_color.rgb * (v_shade / max(static_lf, 0.05)) * lm;\n"
        "    }\n"
        "    if (u_fog_enabled != 0 && u_fog_end > u_fog_start) {\n"
        "        float f = clamp((v_fog_dist - u_fog_start) / (u_fog_end - u_fog_start), 0.0, 1.0);\n"
        "        lit = mix(lit, u_fog_color, f);\n"
        "    }\n"
        "    o_color = vec4(lit, base.a * v_color.a);\n"
        "}\n";
    return src;
}

renderer::~renderer() noexcept {
    release_resources();
}

renderer::renderer(renderer&& other) noexcept
    : backend_(other.backend_),
      gl_major_(other.gl_major_),
      gl_minor_(other.gl_minor_),
      last_draw_vertices_(other.last_draw_vertices_),
      has_terrain_texture_(other.has_terrain_texture_),
      terrain_width_(other.terrain_width_),
      terrain_height_(other.terrain_height_),
      terrain_tex_id_(std::exchange(other.terrain_tex_id_, 0U)),
      has_font_texture_(std::exchange(other.has_font_texture_, false)),
      font_tex_id_(std::exchange(other.font_tex_id_, 0U)),
      has_ui_bg_texture_(std::exchange(other.has_ui_bg_texture_, false)),
      ui_bg_tex_id_(std::exchange(other.ui_bg_tex_id_, 0U)),
      has_title_logo_texture_(std::exchange(other.has_title_logo_texture_, false)),
      title_logo_tex_id_(std::exchange(other.title_logo_tex_id_, 0U)),
      title_logo_width_(std::exchange(other.title_logo_width_, 0U)),
      title_logo_height_(std::exchange(other.title_logo_height_, 0U)),
      has_gui_texture_(std::exchange(other.has_gui_texture_, false)),
      gui_tex_id_(std::exchange(other.gui_tex_id_, 0U)),
      has_icons_texture_(std::exchange(other.has_icons_texture_, false)),
      icons_tex_id_(std::exchange(other.icons_tex_id_, 0U)),
      has_inventory_texture_(std::exchange(other.has_inventory_texture_, false)),
      inventory_tex_id_(std::exchange(other.inventory_tex_id_, 0U)),
      has_lightmap_texture_(std::exchange(other.has_lightmap_texture_, false)),
      lightmap_tex_id_(std::exchange(other.lightmap_tex_id_, 0U)),
      cached_lightmap_time_mod_(std::exchange(other.cached_lightmap_time_mod_, -1)),
      cached_lightmap_rain_bucket_(std::exchange(other.cached_lightmap_rain_bucket_, -1)),
      cached_lightmap_gamma_bucket_(std::exchange(other.cached_lightmap_gamma_bucket_, -1)),
      core_program_id_(std::exchange(other.core_program_id_, 0U)),
      core_vao_id_(std::exchange(other.core_vao_id_, 0U)),
      core_vbo_id_(std::exchange(other.core_vbo_id_, 0U)),
      core_ebo_id_(std::exchange(other.core_ebo_id_, 0U)),
      u_mvp_loc_(std::exchange(other.u_mvp_loc_, -1)),
      u_tex_loc_(std::exchange(other.u_tex_loc_, -1)),
      u_has_tex_loc_(std::exchange(other.u_has_tex_loc_, -1)),
      u_lightmap_loc_(std::exchange(other.u_lightmap_loc_, -1)),
      u_use_lightmap_loc_(std::exchange(other.u_use_lightmap_loc_, -1)),
      u_fog_color_loc_(std::exchange(other.u_fog_color_loc_, -1)),
      u_fog_start_loc_(std::exchange(other.u_fog_start_loc_, -1)),
      u_fog_end_loc_(std::exchange(other.u_fog_end_loc_, -1)),
      u_fog_enabled_loc_(std::exchange(other.u_fog_enabled_loc_, -1)),
      fog_in_water_(other.fog_in_water_),
      fog_in_lava_(other.fog_in_lava_),
      fog_render_distance_(other.fog_render_distance_),
      core_pipeline_ready_(std::exchange(other.core_pipeline_ready_, false)) {
    other.has_terrain_texture_ = false;
    other.terrain_width_ = 0U;
    other.terrain_height_ = 0U;
}

renderer& renderer::operator=(renderer&& other) noexcept {
    if (this != &other) {
        release_resources();
        backend_ = other.backend_;
        gl_major_ = other.gl_major_;
        gl_minor_ = other.gl_minor_;
        last_draw_vertices_ = other.last_draw_vertices_;
        has_terrain_texture_ = other.has_terrain_texture_;
        terrain_width_ = other.terrain_width_;
        terrain_height_ = other.terrain_height_;
        terrain_tex_id_ = std::exchange(other.terrain_tex_id_, 0U);
        has_font_texture_ = std::exchange(other.has_font_texture_, false);
        font_tex_id_ = std::exchange(other.font_tex_id_, 0U);
        has_ui_bg_texture_ = std::exchange(other.has_ui_bg_texture_, false);
        ui_bg_tex_id_ = std::exchange(other.ui_bg_tex_id_, 0U);
        has_title_logo_texture_ = std::exchange(other.has_title_logo_texture_, false);
        title_logo_tex_id_ = std::exchange(other.title_logo_tex_id_, 0U);
        title_logo_width_ = std::exchange(other.title_logo_width_, 0U);
        title_logo_height_ = std::exchange(other.title_logo_height_, 0U);
        has_gui_texture_ = std::exchange(other.has_gui_texture_, false);
        gui_tex_id_ = std::exchange(other.gui_tex_id_, 0U);
        has_icons_texture_ = std::exchange(other.has_icons_texture_, false);
        icons_tex_id_ = std::exchange(other.icons_tex_id_, 0U);
        has_inventory_texture_ = std::exchange(other.has_inventory_texture_, false);
        inventory_tex_id_ = std::exchange(other.inventory_tex_id_, 0U);
        has_lightmap_texture_ = std::exchange(other.has_lightmap_texture_, false);
        lightmap_tex_id_ = std::exchange(other.lightmap_tex_id_, 0U);
        cached_lightmap_time_mod_ = std::exchange(other.cached_lightmap_time_mod_, -1);
        cached_lightmap_rain_bucket_ = std::exchange(other.cached_lightmap_rain_bucket_, -1);
        cached_lightmap_gamma_bucket_ = std::exchange(other.cached_lightmap_gamma_bucket_, -1);
        core_program_id_ = std::exchange(other.core_program_id_, 0U);
        core_vao_id_ = std::exchange(other.core_vao_id_, 0U);
        core_vbo_id_ = std::exchange(other.core_vbo_id_, 0U);
        core_ebo_id_ = std::exchange(other.core_ebo_id_, 0U);
        u_mvp_loc_ = std::exchange(other.u_mvp_loc_, -1);
        u_tex_loc_ = std::exchange(other.u_tex_loc_, -1);
        u_has_tex_loc_ = std::exchange(other.u_has_tex_loc_, -1);
        u_lightmap_loc_ = std::exchange(other.u_lightmap_loc_, -1);
        u_use_lightmap_loc_ = std::exchange(other.u_use_lightmap_loc_, -1);
        u_fog_color_loc_ = std::exchange(other.u_fog_color_loc_, -1);
        u_fog_start_loc_ = std::exchange(other.u_fog_start_loc_, -1);
        u_fog_end_loc_ = std::exchange(other.u_fog_end_loc_, -1);
        u_fog_enabled_loc_ = std::exchange(other.u_fog_enabled_loc_, -1);
        fog_in_water_ = other.fog_in_water_;
        fog_in_lava_ = other.fog_in_lava_;
        fog_render_distance_ = other.fog_render_distance_;
        core_pipeline_ready_ = std::exchange(other.core_pipeline_ready_, false);
        other.has_terrain_texture_ = false;
        other.terrain_width_ = 0U;
        other.terrain_height_ = 0U;
    }
    return *this;
}

bool renderer::init_core_pipeline() noexcept {
#ifdef MC125_HAVE_GLFW
    auto& gl = get_core_procs();
    if (!gl.load_all()) {
        return false;
    }

    core_shader_source src;
    try {
#ifdef MC125_USE_GLES
        constexpr bool k_use_gles = true;
#else
        constexpr bool k_use_gles = false;
#endif
        src = make_core_shader_source(gl_major_, gl_minor_, k_use_gles);
    } catch (...) {
        return false;
    }

    const GLuint vs = compile_shader(gl, GL_VERTEX_SHADER, src.vertex.c_str());
    const GLuint fs = compile_shader(gl, GL_FRAGMENT_SHADER, src.fragment.c_str());
    if (vs == 0U || fs == 0U) {
        if (vs != 0U) gl.delete_shader(vs);
        if (fs != 0U) gl.delete_shader(fs);
        return false;
    }

    const GLuint prog = gl.create_program();
    if (prog == 0U) {
        gl.delete_shader(vs);
        gl.delete_shader(fs);
        return false;
    }
    gl.attach_shader(prog, vs);
    gl.attach_shader(prog, fs);
    gl.bind_attrib_loc(prog, 0U, "a_pos");
    gl.bind_attrib_loc(prog, 1U, "a_uv");
    gl.bind_attrib_loc(prog, 2U, "a_shade");
    gl.bind_attrib_loc(prog, 3U, "a_color");
    gl.bind_attrib_loc(prog, 4U, "a_light");
    gl.link_program(prog);
    gl.delete_shader(vs);
    gl.delete_shader(fs);

    GLint linked = 0;
    gl.get_program_iv(prog, GL_LINK_STATUS, &linked);
    if (linked == 0) {
        gl.delete_program(prog);
        return false;
    }

    GLuint vao = 0U;
    GLuint vbo = 0U;
    GLuint ebo = 0U;
    gl.gen_vertex_arrays(1, &vao);
    gl.gen_buffers(1, &vbo);
    gl.gen_buffers(1, &ebo);
    if (vao == 0U || vbo == 0U || ebo == 0U) {
        if (vao != 0U) gl.delete_vertex_arrays(1, &vao);
        if (vbo != 0U) gl.delete_buffers(1, &vbo);
        if (ebo != 0U) gl.delete_buffers(1, &ebo);
        gl.delete_program(prog);
        return false;
    }

    gl.bind_vertex_array(vao);
    gl.bind_buffer(GL_ARRAY_BUFFER, vbo);
    gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, ebo);

    constexpr auto stride = static_cast<GLsizei>(sizeof(chunk_vertex));
    gl.enable_vertex_attrib(0U);
    gl.vertex_attrib_ptr(0U, 3, GL_FLOAT, GL_FALSE, stride,
                         reinterpret_cast<const void*>(offsetof(chunk_vertex, x)));
    gl.enable_vertex_attrib(1U);
    gl.vertex_attrib_ptr(1U, 2, GL_FLOAT, GL_FALSE, stride,
                         reinterpret_cast<const void*>(offsetof(chunk_vertex, u)));
    gl.enable_vertex_attrib(2U);
    gl.vertex_attrib_ptr(2U, 1, GL_UNSIGNED_BYTE, GL_TRUE, stride,
                         reinterpret_cast<const void*>(offsetof(chunk_vertex, shade)));
    gl.enable_vertex_attrib(3U);
    gl.vertex_attrib_ptr(3U, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride,
                         reinterpret_cast<const void*>(offsetof(chunk_vertex, r)));
    gl.enable_vertex_attrib(4U);
    gl.vertex_attrib_ptr(4U, 2, GL_UNSIGNED_BYTE, GL_FALSE, stride,
                         reinterpret_cast<const void*>(offsetof(chunk_vertex, block_light)));
    gl.bind_vertex_array(0U);

    core_program_id_ = static_cast<std::uint32_t>(prog);
    core_vao_id_ = static_cast<std::uint32_t>(vao);
    core_vbo_id_ = static_cast<std::uint32_t>(vbo);
    core_ebo_id_ = static_cast<std::uint32_t>(ebo);
    u_mvp_loc_ = gl.get_uniform_loc(prog, "u_mvp");
    u_tex_loc_ = gl.get_uniform_loc(prog, "u_tex");
    u_has_tex_loc_ = gl.get_uniform_loc(prog, "u_has_tex");
    u_lightmap_loc_ = gl.get_uniform_loc(prog, "u_lightmap");
    u_use_lightmap_loc_ = gl.get_uniform_loc(prog, "u_use_lightmap");
    u_fog_color_loc_ = gl.get_uniform_loc(prog, "u_fog_color");
    u_fog_start_loc_ = gl.get_uniform_loc(prog, "u_fog_start");
    u_fog_end_loc_ = gl.get_uniform_loc(prog, "u_fog_end");
    u_fog_enabled_loc_ = gl.get_uniform_loc(prog, "u_fog_enabled");
    core_pipeline_ready_ = true;
    return true;
#else
    return false;
#endif
}

bool renderer::init(int gl_major, int gl_minor) noexcept {
    release_resources();
    backend_ = select_gl_backend(gl_major, gl_minor);
    if (backend_ == gl_backend::none) {
        return false;
    }
    gl_major_ = gl_major;
    gl_minor_ = gl_minor;
    if (backend_ == gl_backend::gl_3x_4x_core) {
        (void)init_core_pipeline();
    }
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
    if (glfwGetCurrentContext() != nullptr) {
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
    }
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


bool renderer::upload_font_texture(const assets::image_rgba8& image) noexcept {
    if (image.width == 0U || image.height == 0U || image.pixels.empty()) {
        return false;
    }
    const std::size_t expected =
        static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4U;
    if (image.pixels.size() < expected) {
        return false;
    }
#ifdef MC125_HAVE_GLFW
    if (glfwGetCurrentContext() != nullptr) {
        auto tex_id = static_cast<GLuint>(font_tex_id_);
        if (tex_id == 0U) {
            glGenTextures(1, &tex_id);
            font_tex_id_ = static_cast<std::uint32_t>(tex_id);
        }
        if (tex_id == 0U) {
            return false;
        }
        glBindTexture(GL_TEXTURE_2D, tex_id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
                     static_cast<GLsizei>(image.width),
                     static_cast<GLsizei>(image.height),
                     0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
    }
#endif
    set_active_glyph_metrics(compute_glyph_metrics(image));
    has_font_texture_ = true;
    return true;
}

bool renderer::load_font_from_zip(const assets::zip_reader& archive) {
    const auto atlas = assets::load_font_atlas(archive);
    if (!atlas.has_value()) {
        return false;
    }
    return upload_font_texture(*atlas);
}


bool renderer::upload_ui_background_texture(const assets::image_rgba8& image) noexcept {
    if (image.width == 0U || image.height == 0U || image.pixels.empty()) {
        return false;
    }
    const std::size_t expected =
        static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4U;
    if (image.pixels.size() < expected) {
        return false;
    }
#ifdef MC125_HAVE_GLFW
    if (glfwGetCurrentContext() != nullptr) {
        auto tex_id = static_cast<GLuint>(ui_bg_tex_id_);
        if (tex_id == 0U) {
            glGenTextures(1, &tex_id);
            ui_bg_tex_id_ = static_cast<std::uint32_t>(tex_id);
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
    }
#endif
    has_ui_bg_texture_ = true;
    return true;
}

bool renderer::load_ui_background_from_zip(const assets::zip_reader& archive) {
    const auto img = assets::load_dirt_background(archive);
    if (!img.has_value()) {
        return false;
    }
    return upload_ui_background_texture(*img);
}

bool renderer::upload_title_logo_texture(const assets::image_rgba8& image) noexcept {
    if (image.width == 0U || image.height == 0U || image.pixels.empty()) {
        return false;
    }
    const std::size_t expected =
        static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4U;
    if (image.pixels.size() < expected) {
        return false;
    }
#ifdef MC125_HAVE_GLFW
    if (glfwGetCurrentContext() != nullptr) {
        auto tex_id = static_cast<GLuint>(title_logo_tex_id_);
        if (tex_id == 0U) {
            glGenTextures(1, &tex_id);
            title_logo_tex_id_ = static_cast<std::uint32_t>(tex_id);
        }
        if (tex_id == 0U) {
            return false;
        }
        glBindTexture(GL_TEXTURE_2D, tex_id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
                     static_cast<GLsizei>(image.width),
                     static_cast<GLsizei>(image.height),
                     0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
    }
#endif
    title_logo_width_ = image.width;
    title_logo_height_ = image.height;
    has_title_logo_texture_ = true;
    return true;
}

bool renderer::load_title_logo_from_zip(const assets::zip_reader& archive) {
    const auto img = assets::load_title_logo(archive);
    if (!img.has_value()) {
        return false;
    }
    return upload_title_logo_texture(*img);
}

namespace {
bool upload_rgba_texture_2d(std::uint32_t& tex_id_ref, const assets::image_rgba8& image,
                            bool clamp_to_edge) noexcept {
    if (image.width == 0U || image.height == 0U || image.pixels.empty()) {
        return false;
    }
    const std::size_t expected =
        static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4U;
    if (image.pixels.size() < expected) {
        return false;
    }
#ifdef MC125_HAVE_GLFW
    if (glfwGetCurrentContext() != nullptr) {
        auto tex_id = static_cast<GLuint>(tex_id_ref);
        if (tex_id == 0U) {
            glGenTextures(1, &tex_id);
            tex_id_ref = static_cast<std::uint32_t>(tex_id);
        }
        if (tex_id == 0U) {
            return false;
        }
        const GLint wrap = clamp_to_edge ? GL_CLAMP_TO_EDGE : GL_REPEAT;
        glBindTexture(GL_TEXTURE_2D, tex_id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
                     static_cast<GLsizei>(image.width),
                     static_cast<GLsizei>(image.height),
                     0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
    }
#else
    (void)tex_id_ref;
    (void)clamp_to_edge;
#endif
    return true;
}
}  // namespace

bool renderer::upload_gui_texture(const assets::image_rgba8& image) noexcept {
    if (!upload_rgba_texture_2d(gui_tex_id_, image, true)) {
        return false;
    }
    has_gui_texture_ = true;
    return true;
}

bool renderer::load_gui_from_zip(const assets::zip_reader& archive) {
    const auto img = assets::load_gui_atlas(archive);
    if (!img.has_value()) {
        return false;
    }
    return upload_gui_texture(*img);
}

bool renderer::upload_icons_texture(const assets::image_rgba8& image) noexcept {
    if (!upload_rgba_texture_2d(icons_tex_id_, image, true)) {
        return false;
    }
    has_icons_texture_ = true;
    return true;
}

bool renderer::load_icons_from_zip(const assets::zip_reader& archive) {
    const auto img = assets::load_icons_atlas(archive);
    if (!img.has_value()) {
        return false;
    }
    return upload_icons_texture(*img);
}

bool renderer::upload_inventory_texture(const assets::image_rgba8& image) noexcept {
    if (!upload_rgba_texture_2d(inventory_tex_id_, image, true)) {
        return false;
    }
    has_inventory_texture_ = true;
    return true;
}

bool renderer::load_inventory_from_zip(const assets::zip_reader& archive) {
    const auto img = assets::load_inventory_gui(archive);
    if (!img.has_value()) {
        return false;
    }
    return upload_inventory_texture(*img);
}

bool renderer::update_lightmap_texture(
    std::int64_t world_time, float rain_strength, float gamma) noexcept {
    std::int64_t mod = world_time % 24000LL;
    if (mod < 0) mod += 24000LL;
    const int rain_bucket = static_cast<int>(std::clamp(std::lround(rain_strength * 20.0F), 0L, 20L));
    const int gamma_bucket = static_cast<int>(std::clamp(std::lround(gamma * 20.0F), 0L, 20L));
    if (has_lightmap_texture_ && mod == cached_lightmap_time_mod_ &&
        rain_bucket == cached_lightmap_rain_bucket_ &&
        gamma_bucket == cached_lightmap_gamma_bucket_) {
        return true;
    }
    const assets::image_rgba8 img = build_lightmap_image(mod, rain_strength, gamma);
    if (!upload_rgba_texture_2d(lightmap_tex_id_, img, true)) {
        return false;
    }
    has_lightmap_texture_ = true;
    cached_lightmap_time_mod_ = mod;
    cached_lightmap_rain_bucket_ = rain_bucket;
    cached_lightmap_gamma_bucket_ = gamma_bucket;
    return true;
}

void renderer::release_textures() noexcept {
#ifdef MC125_HAVE_GLFW
    if (terrain_tex_id_ != 0U) {
        if (glfwGetCurrentContext() != nullptr) {
            const auto tex_id = static_cast<GLuint>(terrain_tex_id_);
            glDeleteTextures(1, &tex_id);
        }
        terrain_tex_id_ = 0U;
    }
#endif
#ifdef MC125_HAVE_GLFW
    if (font_tex_id_ != 0U) {
        if (glfwGetCurrentContext() != nullptr) {
            const auto ftex_id = static_cast<GLuint>(font_tex_id_);
            glDeleteTextures(1, &ftex_id);
        }
        font_tex_id_ = 0U;
    }
#endif
#ifdef MC125_HAVE_GLFW
    if (ui_bg_tex_id_ != 0U) {
        if (glfwGetCurrentContext() != nullptr) {
            const auto id = static_cast<GLuint>(ui_bg_tex_id_);
            glDeleteTextures(1, &id);
        }
        ui_bg_tex_id_ = 0U;
    }
    if (title_logo_tex_id_ != 0U) {
        if (glfwGetCurrentContext() != nullptr) {
            const auto id = static_cast<GLuint>(title_logo_tex_id_);
            glDeleteTextures(1, &id);
        }
        title_logo_tex_id_ = 0U;
    }
    if (gui_tex_id_ != 0U) {
        if (glfwGetCurrentContext() != nullptr) {
            const auto id = static_cast<GLuint>(gui_tex_id_);
            glDeleteTextures(1, &id);
        }
        gui_tex_id_ = 0U;
    }
    if (icons_tex_id_ != 0U) {
        if (glfwGetCurrentContext() != nullptr) {
            const auto id = static_cast<GLuint>(icons_tex_id_);
            glDeleteTextures(1, &id);
        }
        icons_tex_id_ = 0U;
    }
    if (inventory_tex_id_ != 0U) {
        if (glfwGetCurrentContext() != nullptr) {
            const auto id = static_cast<GLuint>(inventory_tex_id_);
            glDeleteTextures(1, &id);
        }
        inventory_tex_id_ = 0U;
    }
    if (lightmap_tex_id_ != 0U) {
        if (glfwGetCurrentContext() != nullptr) {
            const auto id = static_cast<GLuint>(lightmap_tex_id_);
            glDeleteTextures(1, &id);
        }
        lightmap_tex_id_ = 0U;
    }
#endif
    has_lightmap_texture_ = false;
    cached_lightmap_time_mod_ = -1;
    cached_lightmap_rain_bucket_ = -1;
    cached_lightmap_gamma_bucket_ = -1;
    has_gui_texture_ = false;
    has_icons_texture_ = false;
    has_inventory_texture_ = false;
    has_ui_bg_texture_ = false;
    has_title_logo_texture_ = false;
    title_logo_width_ = 0U;
    title_logo_height_ = 0U;
    has_font_texture_ = false;
    has_terrain_texture_ = false;
    terrain_width_ = 0U;
    terrain_height_ = 0U;
}

void renderer::release_resources() noexcept {
    release_textures();
#ifdef MC125_HAVE_GLFW
    auto& gl = get_core_procs();
    if (core_vao_id_ != 0U && gl.delete_vertex_arrays) {
        const auto vao = static_cast<GLuint>(core_vao_id_);
        gl.delete_vertex_arrays(1, &vao);
        core_vao_id_ = 0U;
    }
    if (core_vbo_id_ != 0U && gl.delete_buffers) {
        const auto vbo = static_cast<GLuint>(core_vbo_id_);
        gl.delete_buffers(1, &vbo);
        core_vbo_id_ = 0U;
    }
    if (core_ebo_id_ != 0U && gl.delete_buffers) {
        const auto ebo = static_cast<GLuint>(core_ebo_id_);
        gl.delete_buffers(1, &ebo);
        core_ebo_id_ = 0U;
    }
    if (core_program_id_ != 0U && gl.delete_program) {
        gl.delete_program(static_cast<GLuint>(core_program_id_));
        core_program_id_ = 0U;
    }
#endif
    u_mvp_loc_ = -1;
    u_tex_loc_ = -1;
    u_has_tex_loc_ = -1;
    u_lightmap_loc_ = -1;
    u_use_lightmap_loc_ = -1;
    u_fog_color_loc_ = -1;
    u_fog_start_loc_ = -1;
    u_fog_end_loc_ = -1;
    u_fog_enabled_loc_ = -1;
    core_pipeline_ready_ = false;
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
    const sky_color sky = cached_sky_color();
    const fog_params fog = compute_fog_params(sky, fog_render_distance_, fog_in_water_, fog_in_lava_);
    glClearColor(fog.r, fog.g, fog.b, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const mat4 proj = make_perspective(cam.fov_deg, aspect, cam.near_plane, cam.far_plane);
    const mat4 view = make_view_matrix(cam);

    if (backend_ == gl_backend::gl_3x_4x_core && core_pipeline_ready_) {
        auto& gl = get_core_procs();
        const mat4 mvp = multiply_mat4(proj, view);
        gl.use_program(static_cast<GLuint>(core_program_id_));
        if (u_mvp_loc_ >= 0) {
            gl.uniform_mat4(u_mvp_loc_, 1, GL_FALSE, mvp.data());
        }
        const bool bind_tex = has_terrain_texture_ && terrain_tex_id_ != 0U;
        if (u_has_tex_loc_ >= 0) {
            gl.uniform_1i(u_has_tex_loc_, bind_tex ? 1 : 0);
        }
        if (bind_tex) {
            gl.active_texture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(terrain_tex_id_));
            if (u_tex_loc_ >= 0) {
                gl.uniform_1i(u_tex_loc_, 0);
            }
        }
        const bool bind_lm = has_lightmap_texture_ && lightmap_tex_id_ != 0U;
        if (bind_lm) {
            gl.active_texture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(lightmap_tex_id_));
            if (u_lightmap_loc_ >= 0) {
                gl.uniform_1i(u_lightmap_loc_, 1);
            }
            gl.active_texture(GL_TEXTURE0);
        }
        if (u_use_lightmap_loc_ >= 0) {
            gl.uniform_1i(u_use_lightmap_loc_, bind_lm ? 1 : 0);
        }
        if (u_fog_enabled_loc_ >= 0) {
            gl.uniform_1i(u_fog_enabled_loc_, fog.enabled ? 1 : 0);
        }
        if (u_fog_color_loc_ >= 0 && gl.uniform_3f) {
            gl.uniform_3f(u_fog_color_loc_, fog.r, fog.g, fog.b);
        }
        if (u_fog_start_loc_ >= 0 && gl.uniform_1f) {
            gl.uniform_1f(u_fog_start_loc_, fog.start);
        }
        if (u_fog_end_loc_ >= 0 && gl.uniform_1f) {
            gl.uniform_1f(u_fog_end_loc_, fog.end);
        }

        auto draw_all_meshes = [&]() {
            gl.bind_vertex_array(static_cast<GLuint>(core_vao_id_));
            for (const auto& mesh : meshes) {
                if (mesh.vertices.empty() || mesh.indices.empty()) {
                    continue;
                }
                gl.bind_buffer(GL_ARRAY_BUFFER, static_cast<GLuint>(core_vbo_id_));
                gl.buffer_data(
                    GL_ARRAY_BUFFER,
                    static_cast<std::ptrdiff_t>(mesh.vertices.size() * sizeof(chunk_vertex)),
                    mesh.vertices.data(),
                    GL_DYNAMIC_DRAW);
                gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLuint>(core_ebo_id_));
                gl.buffer_data(
                    GL_ELEMENT_ARRAY_BUFFER,
                    static_cast<std::ptrdiff_t>(mesh.indices.size() * sizeof(std::uint32_t)),
                    mesh.indices.data(),
                    GL_DYNAMIC_DRAW);
                glDrawElements(GL_TRIANGLES,
                               static_cast<GLsizei>(mesh.indices.size()),
                               GL_UNSIGNED_INT,
                               nullptr);
            }
            gl.bind_vertex_array(0U);
        };
        if (anaglyph_3d_) {
            const float yaw_rad = cam.yaw_deg * (pi_f / 180.0F);
            const float rx = std::cos(yaw_rad) * 0.06F;
            const float rz = std::sin(yaw_rad) * 0.06F;
            camera cam_pass = cam;
            cam_pass.x = cam.x - rx;
            cam_pass.z = cam.z - rz;
            const mat4 mvp_l = multiply_mat4(proj, make_view_matrix(cam_pass));
            if (u_mvp_loc_ >= 0) gl.uniform_mat4(u_mvp_loc_, 1, GL_FALSE, mvp_l.data());
            glColorMask(GL_TRUE, GL_FALSE, GL_FALSE, GL_TRUE);
            draw_all_meshes();
            glClear(GL_DEPTH_BUFFER_BIT);
            cam_pass.x = cam.x + rx;
            cam_pass.z = cam.z + rz;
            const mat4 mvp_r = multiply_mat4(proj, make_view_matrix(cam_pass));
            if (u_mvp_loc_ >= 0) gl.uniform_mat4(u_mvp_loc_, 1, GL_FALSE, mvp_r.data());
            glColorMask(GL_FALSE, GL_TRUE, GL_TRUE, GL_TRUE);
            draw_all_meshes();
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        } else {
            draw_all_meshes();
        }
        gl.use_program(0U);
        return;
    }

    if (backend_ == gl_backend::gl_1x_fixed || backend_ == gl_backend::gl_2x_compat) {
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

float compute_celestial_angle(std::int64_t world_time) noexcept {
    std::int64_t day_time = world_time % 24000LL;
    if (day_time < 0) day_time += 24000LL;
    const float f = (static_cast<float>(day_time) + 0.5F) / 24000.0F - 0.25F;
    return f < 0.0F ? f + 1.0F : (f > 1.0F ? f - 1.0F : f);
}


chunk_mesh build_sky_celestial_mesh(std::int64_t world_time) {
    chunk_mesh out;
    const float angle = compute_celestial_angle(world_time) * 2.0F * pi_f;
    constexpr float radius = 100.0F;
    constexpr float sun_half = 12.0F;
    constexpr float moon_half = 9.0F;

    auto push_celestial = [&](float a, float half_size, std::uint8_t shade,
                              float u0, float v0, float u1, float v1) {
        const float cx = 0.0F;
        const float cy = std::cos(a) * radius;
        const float cz = std::sin(a) * radius;
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.push_back(chunk_vertex{cx - half_size, cy, cz - half_size, u0, v0, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{cx + half_size, cy, cz - half_size, u1, v0, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{cx + half_size, cy, cz + half_size, u1, v1, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{cx - half_size, cy, cz + half_size, u0, v1, 0, 15, shade});
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    };

    // MC 1.2.5 moon_phases.png is a 4x2 grid of 8 lunar phases
    const std::int64_t day = (world_time >= 0) ? (world_time / 24000LL) : ((world_time - 23999LL) / 24000LL);
    const int phase = static_cast<int>(((day % 8LL) + 8LL) % 8LL);
    const float mu0 = static_cast<float>(phase % 4) * 0.25F;
    const float mv0 = static_cast<float>(phase / 4) * 0.5F;

    push_celestial(angle, sun_half, 255U, 0.0F, 0.0F, 1.0F, 1.0F);
    push_celestial(angle + pi_f, moon_half, 200U, mu0, mv0, mu0 + 0.25F, mv0 + 0.5F);
    return out;
}



chunk_mesh build_sign_text_mesh(
    float x, float y, float z,
    std::uint8_t meta, bool wall_sign,
    const std::array<std::string, 4>& lines) {
    chunk_mesh out;
    float yaw_rad = 0.0F;
    float ox = x + 0.5F;
    float oy = y + (wall_sign ? 0.62F : 0.92F);
    float oz = z + 0.5F;
    if (wall_sign) {
        switch (meta) {
            case 2U: yaw_rad = pi_f; oz = z + 0.92F; break;       // facing -Z
            case 3U: yaw_rad = 0.0F; oz = z + 0.08F; break;       // facing +Z
            case 4U: yaw_rad = -pi_f * 0.5F; ox = x + 0.92F; break; // facing -X
            case 5U: yaw_rad = pi_f * 0.5F; ox = x + 0.08F; break;  // facing +X
            default: yaw_rad = 0.0F; oz = z + 0.08F; break;
        }
    } else {
        yaw_rad = static_cast<float>(meta & 0x0FU) * (2.0F * pi_f / 16.0F);
    }
    const float cos_y = std::cos(yaw_rad);
    const float sin_y = std::sin(yaw_rad);
    const float nx = sin_y * 0.05F;
    const float nz = cos_y * 0.05F;
    constexpr float k_scale = 0.012F;

    for (std::size_t row = 0U; row < lines.size(); ++row) {
        if (lines[row].empty()) continue;
        const auto line_mesh = build_text_mesh(lines[row], 0.0F, 0.0F, 1.0F, 0U, 0U, 0U, 255U);
        const float line_w = measure_text_width(lines[row], 1.0F);
        const float y_off = (1.5F - static_cast<float>(row)) * 0.115F;
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        for (const auto& v : line_mesh.vertices) {
            const float lx = (v.x - line_w * 0.5F) * k_scale;
            const float ly = y_off - v.y * k_scale;
            out.vertices.push_back(chunk_vertex{
                ox + lx * cos_y + nx,
                oy + ly,
                oz - lx * sin_y + nz,
                v.u, v.v, 0U, 15U, 255U, v.r, v.g, v.b, v.a});
        }
        for (const auto idx : line_mesh.indices) {
            out.indices.push_back(base + idx);
        }
    }
    return out;
}

chunk_mesh build_clouds_mesh(std::int64_t world_time, bool fancy) {
    chunk_mesh out;
    const float drift = static_cast<float>(world_time % 24000LL) * 0.03F;
    constexpr float y0 = 128.0F;
    constexpr float y1 = 132.0F;
    constexpr float tile = 12.0F;

    auto push_quad = [&](float ax, float ay, float az,
                         float bx, float by, float bz,
                         float cx, float cy, float cz,
                         float dx, float dy, float dz,
                         std::uint8_t shade) {
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.push_back(chunk_vertex{ax, ay, az, 0.0F, 0.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{bx, by, bz, 1.0F, 0.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{cx, cy, cz, 1.0F, 1.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{dx, dy, dz, 0.0F, 1.0F, 0, 15, shade});
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    };

    for (int gz = -2; gz <= 2; ++gz) {
        for (int gx = -2; gx <= 2; ++gx) {
            if (((gx * 3 + gz * 5) & 1) != 0) continue;
            const float x0 = static_cast<float>(gx) * tile * 2.0F + drift;
            const float x1 = x0 + tile;
            const float z0 = static_cast<float>(gz) * tile * 2.0F;
            const float z1 = z0 + tile;
            if (fancy) {
                // Fancy: 3D extruded clouds (top, bottom, N/S, W/E)
                push_quad(x0, y1, z1, x1, y1, z1, x1, y1, z0, x0, y1, z0, 255U);
                push_quad(x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1, 178U);
                push_quad(x1, y0, z0, x0, y0, z0, x0, y1, z0, x1, y1, z0, 230U);
                push_quad(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1, 230U);
                push_quad(x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0, 204U);
                push_quad(x1, y0, z1, x1, y0, z0, x1, y1, z0, x1, y1, z1, 204U);
            } else {
                // Fast: single flat 2D cloud layer at y=128
                push_quad(x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1, 255U);
            }
        }
    }
    return out;
}

std::array<std::uint8_t, 16U * 16U * 4U> compute_texture_fx_tile(
    texture_fx_kind kind, std::uint32_t tick) noexcept {
    std::array<std::uint8_t, 16U * 16U * 4U> out{};
    const float phase = static_cast<float>(tick) * 0.18F;
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            const float fx = static_cast<float>(x) / 16.0F;
            const float fy = static_cast<float>(y) / 16.0F;
            const float wave = 0.5F + 0.5F * std::sin((fx * 2.0F + fy) * 3.1415926F + phase);
            const std::size_t idx = static_cast<std::size_t>((y * 16 + x) * 4);
            switch (kind) {
                case texture_fx_kind::water_still:
                    out[idx + 0U] = static_cast<std::uint8_t>(38.0F + 24.0F * wave);
                    out[idx + 1U] = static_cast<std::uint8_t>(92.0F + 48.0F * wave);
                    out[idx + 2U] = static_cast<std::uint8_t>(210.0F + 40.0F * wave);
                    out[idx + 3U] = 190U;
                    break;
                case texture_fx_kind::lava_still:
                    out[idx + 0U] = static_cast<std::uint8_t>(215.0F + 40.0F * wave);
                    out[idx + 1U] = static_cast<std::uint8_t>(70.0F + 115.0F * wave);
                    out[idx + 2U] = static_cast<std::uint8_t>(12.0F + 25.0F * wave);
                    out[idx + 3U] = 255U;
                    break;
                case texture_fx_kind::fire: {
                    const float heat = std::clamp((1.0F - fy) * 1.15F + 0.25F * wave, 0.0F, 1.0F);
                    out[idx + 0U] = 255U;
                    out[idx + 1U] = static_cast<std::uint8_t>(220.0F * heat);
                    out[idx + 2U] = static_cast<std::uint8_t>(40.0F * heat * heat);
                    out[idx + 3U] = (heat > 0.28F) ? 255U : 0U;
                    break;
                }
                case texture_fx_kind::portal: {
                    const float swirl = 0.5F + 0.5F * std::sin((fx - fy) * 12.566F + phase * 1.4F);
                    out[idx + 0U] = static_cast<std::uint8_t>(95.0F + 90.0F * swirl);
                    out[idx + 1U] = static_cast<std::uint8_t>(20.0F + 40.0F * swirl);
                    out[idx + 2U] = static_cast<std::uint8_t>(170.0F + 80.0F * swirl);
                    out[idx + 3U] = 210U;
                    break;
                }
            }
        }
    }
    return out;
}

void patch_terrain_atlas_fx(assets::image_rgba8& atlas, std::uint32_t tick) noexcept {
    if (atlas.width < 256U || atlas.height < 256U ||
        atlas.pixels.size() < static_cast<std::size_t>(atlas.width) * atlas.height * 4U) {
        return;
    }
    auto blit_tile = [&](std::uint32_t tile_idx, texture_fx_kind kind) noexcept {
        const auto tile = compute_texture_fx_tile(kind, tick);
        const std::uint32_t tx = (tile_idx % 16U) * 16U;
        const std::uint32_t ty = (tile_idx / 16U) * 16U;
        for (std::uint32_t y = 0U; y < 16U; ++y) {
            for (std::uint32_t x = 0U; x < 16U; ++x) {
                const std::size_t src = static_cast<std::size_t>((y * 16U + x) * 4U);
                const std::size_t dst = static_cast<std::size_t>(((ty + y) * atlas.width + (tx + x)) * 4U);
                atlas.pixels[dst + 0U] = tile[src + 0U];
                atlas.pixels[dst + 1U] = tile[src + 1U];
                atlas.pixels[dst + 2U] = tile[src + 2U];
                atlas.pixels[dst + 3U] = tile[src + 3U];
            }
        }
    };
    blit_tile(205U, texture_fx_kind::water_still);
    blit_tile(237U, texture_fx_kind::lava_still);
    blit_tile(31U, texture_fx_kind::fire);
    blit_tile(224U, texture_fx_kind::portal);
}

chunk_mesh build_stars_mesh(std::int64_t world_time) {
    chunk_mesh out;
    const float angle = compute_celestial_angle(world_time);
    // Visible during night arc (roughly 0.25..0.75).
    if (angle < 0.25F || angle > 0.75F) {
        return out;
    }
    std::uint32_t state = 10842U;
    auto next_f = [&]() {
        state = state * 1664525U + 1013904223U;
        return static_cast<float>(state & 0xFFFFU) / 65535.0F;
    };
    constexpr float dist = 100.0F;
    for (int i = 0; i < 64; ++i) {
        const float dx = next_f() * 2.0F - 1.0F;
        const float dy = next_f();
        const float dz = next_f() * 2.0F - 1.0F;
        const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (len < 0.01F || len > 1.0F) continue;
        const float sx = (dx / len) * dist;
        const float sy = (dy / len) * dist;
        const float sz = (dz / len) * dist;
        constexpr float hs = 0.35F;
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.push_back(chunk_vertex{sx - hs, sy, sz - hs, 0.0F, 0.0F, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{sx + hs, sy, sz - hs, 1.0F, 0.0F, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{sx + hs, sy, sz + hs, 1.0F, 1.0F, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{sx - hs, sy, sz + hs, 0.0F, 1.0F, 0, 15, 255});
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    }
    return out;
}

chunk_mesh build_weather_mesh(
    float cam_x, float cam_y, float cam_z,
    std::int64_t world_time, float rain_strength, bool snow) {
    chunk_mesh out;
    if (rain_strength <= 0.01F) {
        return out;
    }
    const float speed = snow ? 0.12F : 0.65F;
    const float fall_offset = std::fmod(static_cast<float>(world_time) * speed, 16.0F);
    const std::uint8_t cr = snow ? 245U : 140U;
    const std::uint8_t cg = snow ? 248U : 175U;
    const std::uint8_t cb = 255U;
    const std::uint8_t ca = static_cast<std::uint8_t>(
        std::clamp(std::lround((snow ? 220.0F : 170.0F) * rain_strength), 0L, 255L));
    const float hw = snow ? 0.08F : 0.025F;
    const float hh = snow ? 0.08F : 0.45F;

    std::uint32_t state = 0x51F2A3U;
    auto next_f = [&]() noexcept -> float {
        state = state * 1664525U + 1013904223U;
        return static_cast<float>(state & 0xFFFFU) / 65535.0F;
    };

    const int count = static_cast<int>(std::clamp(std::lround(120.0F * rain_strength), 1L, 120L));
    out.vertices.reserve(static_cast<std::size_t>(count) * 4U);
    out.indices.reserve(static_cast<std::size_t>(count) * 6U);
    for (int i = 0; i < count; ++i) {
        const float px = cam_x + (next_f() * 2.0F - 1.0F) * 12.0F;
        const float pz = cam_z + (next_f() * 2.0F - 1.0F) * 12.0F;
        const float base_y = next_f() * 16.0F;
        const float py = (cam_y - 6.0F) + std::fmod(base_y + (16.0F - fall_offset), 16.0F);
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.push_back(chunk_vertex{px - hw, py - hh, pz, 0.0F, 0.0F, 0U, 15U, 255U, cr, cg, cb, ca});
        out.vertices.push_back(chunk_vertex{px + hw, py - hh, pz, 1.0F, 0.0F, 0U, 15U, 255U, cr, cg, cb, ca});
        out.vertices.push_back(chunk_vertex{px + hw, py + hh, pz, 1.0F, 1.0F, 0U, 15U, 255U, cr, cg, cb, ca});
        out.vertices.push_back(chunk_vertex{px - hw, py + hh, pz, 0.0F, 1.0F, 0U, 15U, 255U, cr, cg, cb, ca});
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    }
    return out;
}

sky_color compute_sky_color(std::int64_t world_time) noexcept {
    const std::int64_t mod = ((world_time % 24000) + 24000) % 24000;
    const float angle = (static_cast<float>(mod) / 24000.0F) * 2.0F * pi_f;
    // Peak brightness around noon (6000 ticks), darkest around midnight (18000 ticks).
    const float daylight = std::clamp(std::sin(angle) * 0.5F + 0.5F, 0.0F, 1.0F);
    const float factor = 0.08F + 0.92F * daylight;
    return sky_color{0.47F * factor, 0.65F * factor, 1.0F * factor};
}

fog_params compute_fog_params(sky_color sky, float render_distance_blocks,
                              bool in_water, bool in_lava) noexcept {
    if (in_lava) {
        return fog_params{0.60F, 0.10F, 0.00F, 0.25F, 2.0F, true};
    }
    if (in_water) {
        return fog_params{0.02F, 0.02F, 0.20F, 0.5F, 14.0F, true};
    }
    const float end = std::max(render_distance_blocks, 16.0F);
    const float start = end * 0.75F;
    return fog_params{sky.r, sky.g, sky.b, start, end, true};
}

void renderer::set_fog_state(bool in_water, bool in_lava, float render_distance_blocks) noexcept {
    fog_in_water_ = in_water;
    fog_in_lava_ = in_lava;
    fog_render_distance_ = std::max(render_distance_blocks, 16.0F);
}

int renderer::effective_gui_scale(int width, int height, int gui_scale_setting) noexcept {
    int sf = 1;
    const int max_scale = (gui_scale_setting <= 0) ? 1000 : std::min(gui_scale_setting, 3);
    while (sf < max_scale && width / (sf + 1) >= 320 && height / (sf + 1) >= 240) {
        ++sf;
    }
    return sf;
}

std::array<std::uint8_t, 16U * 16U * 4U> compute_lightmap_rgba(
    std::int64_t world_time, float rain_strength, float gamma) noexcept {
    std::array<std::uint8_t, 16U * 16U * 4U> out{};
    const std::int64_t mod = ((world_time % 24000LL) + 24000LL) % 24000LL;
    const float angle = (static_cast<float>(mod) / 24000.0F) * 2.0F * pi_f;
    const float daylight = std::clamp(std::sin(angle) * 0.5F + 0.5F, 0.0F, 1.0F);
    const float rain_att = 1.0F - std::clamp(rain_strength, 0.0F, 1.0F) * 0.35F;
    const float sky_brightness = (0.20F + 0.80F * daylight) * rain_att;
    const float gamma_clamped = std::clamp(gamma, 0.0F, 1.0F);

    auto lift = [gamma_clamped](float v) noexcept {
        const float c = std::clamp(v, 0.0F, 1.0F);
        const float iv = 1.0F - c;
        const float curve = 1.0F - iv * iv * iv * iv;
        return std::clamp((1.0F - gamma_clamped) * c + gamma_clamped * curve, 0.0F, 1.0F);
    };

    for (std::size_t sky_i = 0U; sky_i < 16U; ++sky_i) {
        const float sky_f = static_cast<float>(sky_i) / 15.0F;
        // Cool moonlight tint at night, neutral daylight at noon.
        const float sr = sky_f * sky_brightness * (0.78F + 0.22F * daylight);
        const float sg = sky_f * sky_brightness * (0.85F + 0.15F * daylight);
        const float sb = sky_f * sky_brightness;
        for (std::size_t blk_i = 0U; blk_i < 16U; ++blk_i) {
            const float blk_f = static_cast<float>(blk_i) / 15.0F;
            const float blk_pow = blk_f * blk_f * 0.6F + blk_f * 0.4F;
            // Warm torch/lava/glowstone ramp.
            const float br = blk_pow * 1.00F;
            const float bg = blk_pow * (0.70F + 0.20F * blk_f);
            const float bb = blk_pow * (0.35F + 0.35F * blk_f * blk_f);

            const float r = lift(std::max(sr, br) * 0.96F + 0.04F);
            const float g = lift(std::max(sg, bg) * 0.96F + 0.04F);
            const float b = lift(std::max(sb, bb) * 0.96F + 0.04F);

            const std::size_t idx = (sky_i * 16U + blk_i) * 4U;
            out[idx + 0U] = static_cast<std::uint8_t>(std::clamp(std::lround(r * 255.0F), 0L, 255L));
            out[idx + 1U] = static_cast<std::uint8_t>(std::clamp(std::lround(g * 255.0F), 0L, 255L));
            out[idx + 2U] = static_cast<std::uint8_t>(std::clamp(std::lround(b * 255.0F), 0L, 255L));
            out[idx + 3U] = 255U;
        }
    }
    return out;
}

assets::image_rgba8 build_lightmap_image(
    std::int64_t world_time, float rain_strength, float gamma) {
    const auto rgba = compute_lightmap_rgba(world_time, rain_strength, gamma);
    assets::image_rgba8 img;
    img.width = 16U;
    img.height = 16U;
    img.pixels.assign(rgba.begin(), rgba.end());
    return img;
}

sky_color sample_lightmap_rgb(std::uint8_t block_light, std::uint8_t sky_light,
                              std::int64_t world_time, float rain_strength, float gamma) noexcept {
    const auto rgba = compute_lightmap_rgba(world_time, rain_strength, gamma);
    const std::size_t bx = std::min<std::size_t>(block_light, 15U);
    const std::size_t sy = std::min<std::size_t>(sky_light, 15U);
    const std::size_t idx = (sy * 16U + bx) * 4U;
    return sky_color{
        static_cast<float>(rgba[idx + 0U]) / 255.0F,
        static_cast<float>(rgba[idx + 1U]) / 255.0F,
        static_cast<float>(rgba[idx + 2U]) / 255.0F};
}

chunk_mesh build_hud_mesh(int width, int height, const hud_state& hud,
                          bool include_crosshair, bool include_hotbar_bg,
                          bool include_stat_bars) {
    chunk_mesh out;
    if (width <= 0 || height <= 0) {
        return out;
    }

    const float fw = static_cast<float>(width);
    const float fh = static_cast<float>(height);
    auto to_ndc_x = [fw](float px) noexcept { return (px / fw) * 2.0F - 1.0F; };
    auto to_ndc_y = [fh](float py) noexcept { return (py / fh) * 2.0F - 1.0F; };

    auto push_quad = [&](float x0, float y0, float x1, float y1, std::uint8_t shade) {
        const std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());
        const float nx0 = to_ndc_x(x0);
        const float ny0 = to_ndc_y(y0);
        const float nx1 = to_ndc_x(x1);
        const float ny1 = to_ndc_y(y1);
        out.vertices.push_back(chunk_vertex{nx0, ny0, 0.0F, 0.0F, 0.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{nx1, ny0, 0.0F, 0.0F, 0.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{nx1, ny1, 0.0F, 0.0F, 0.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{nx0, ny1, 0.0F, 0.0F, 0.0F, 0, 15, shade});
        out.indices.push_back(base);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    };

    // Center crosshair
    if (include_crosshair) {
        const float cx = fw * 0.5F;
        const float cy = fh * 0.5F;
        push_quad(cx - 9.0F, cy - 1.0F, cx + 9.0F, cy + 1.0F, 245);
        push_quad(cx - 1.0F, cy - 9.0F, cx + 1.0F, cy + 9.0F, 245);
    }

    // Bottom 9-slot hotbar
    constexpr float slot_size = 36.0F;
    constexpr float pad = 4.0F;
    constexpr float total_w = 9.0F * slot_size + 10.0F * pad;
    const float bar_x0 = (fw - total_w) * 0.5F;
    const float bar_y0 = 16.0F;
    const float bar_y1 = bar_y0 + slot_size + 2.0F * pad;
    if (include_hotbar_bg) {
        push_quad(bar_x0, bar_y0, bar_x0 + total_w, bar_y1, 40);
    }

    // Health (left) and food (right) bars above hotbar (10 segments each, 20 max).
    const float stat_y0 = bar_y1 + 6.0F;
    const float stat_y1 = stat_y0 + 8.0F;
    constexpr float seg_w = 12.0F;
    constexpr float seg_gap = 2.0F;
    const int full_hp = std::clamp(static_cast<int>(hud.health) / 2, 0, 10);
    const int full_food = std::clamp(static_cast<int>(hud.food) / 2, 0, 10);
    if (include_stat_bars) {
        for (int i = 0; i < 10; ++i) {
            const float hx0 = bar_x0 + static_cast<float>(i) * (seg_w + seg_gap);
            push_quad(hx0, stat_y0, hx0 + seg_w, stat_y1, (i < full_hp) ? 235 : 64);
            const float fx1 = (bar_x0 + total_w) - static_cast<float>(i) * (seg_w + seg_gap);
            push_quad(fx1 - seg_w, stat_y0, fx1, stat_y1, (i < full_food) ? 200 : 64);
        }
    }

    const std::size_t sel = hud.selected_slot % 9U;
    for (std::size_t i = 0; i < 9U; ++i) {
        const float sx0 = bar_x0 + pad + static_cast<float>(i) * (slot_size + pad);
        const float sy0 = bar_y0 + pad;
        if (include_hotbar_bg) {
            if (i == sel) {
                push_quad(sx0 - 2.0F, sy0 - 2.0F, sx0 + slot_size + 2.0F, sy0 + slot_size + 2.0F, 255);
            }
            push_quad(sx0, sy0, sx0 + slot_size, sy0 + slot_size, 96);
        }
        if (hud.slot_occupied[i]) {
            push_quad(sx0 + 8.0F, sy0 + 8.0F, sx0 + slot_size - 8.0F, sy0 + slot_size - 8.0F, 220);
            const std::uint8_t cnt = hud.slot_count[i];
            if (cnt > 1U) {
                static constexpr std::array<std::uint8_t, 50> k_font_3x5{{
                    0b111,0b101,0b101,0b101,0b111, // 0
                    0b010,0b110,0b010,0b010,0b111, // 1
                    0b111,0b001,0b111,0b100,0b111, // 2
                    0b111,0b001,0b111,0b001,0b111, // 3
                    0b101,0b101,0b111,0b001,0b001, // 4
                    0b111,0b100,0b111,0b001,0b111, // 5
                    0b111,0b100,0b111,0b101,0b111, // 6
                    0b111,0b001,0b010,0b010,0b010, // 7
                    0b111,0b101,0b111,0b101,0b111, // 8
                    0b111,0b101,0b111,0b001,0b111, // 9
                }};
                constexpr float px = 2.0F;
                const std::string text = std::to_string(static_cast<unsigned>(cnt));
                float dx = sx0 + slot_size - 2.0F - static_cast<float>(text.size()) * (4.0F * px);
                const float dy = sy0 + 2.0F;
                for (const char ch : text) {
                    const auto digit = static_cast<std::size_t>(ch - '0');
                    for (std::size_t row = 0; row < 5U; ++row) {
                        const std::uint8_t bits = k_font_3x5[digit * 5U + row];
                        const float ry0 = dy + static_cast<float>(4U - row) * px;
                        for (std::size_t col = 0; col < 3U; ++col) {
                            if ((bits & (1U << (2U - col))) != 0U) {
                                const float rx0 = dx + static_cast<float>(col) * px;
                                push_quad(rx0, ry0, rx0 + px, ry0 + px, 255);
                            }
                        }
                    }
                    dx += 4.0F * px;
                }
            }
        }
    }

    if (hud.station_open) {
        const float scx = fw * 0.5F;
        const float scy = fh * 0.5F + 20.0F;
        constexpr float cell = 34.0F;
        constexpr float spad = 12.0F;
        if (hud.station_grid_size == 2U || hud.station_grid_size == 3U) {
            const float n = static_cast<float>(hud.station_grid_size);
            const float grid_w = n * cell;
            const float panel_w = grid_w + cell + spad * 4.0F;
            const float panel_h = grid_w + spad * 2.0F;
            const float px0 = scx - panel_w * 0.5F;
            const float py0 = scy - panel_h * 0.5F;
            push_quad(px0, py0, px0 + panel_w, py0 + panel_h, 52);
            for (std::uint8_t r = 0; r < hud.station_grid_size; ++r) {
                for (std::uint8_t c = 0; c < hud.station_grid_size; ++c) {
                    const float gx0 = px0 + spad + static_cast<float>(c) * cell;
                    const float gy0 = py0 + spad + static_cast<float>(r) * cell;
                    push_quad(gx0 + 2.0F, gy0 + 2.0F, gx0 + cell - 2.0F, gy0 + cell - 2.0F, 96);
                }
            }
            const float ox0 = px0 + spad * 3.0F + grid_w;
            const float oy0 = scy - cell * 0.5F;
            push_quad(ox0 + 2.0F, oy0 + 2.0F, ox0 + cell - 2.0F, oy0 + cell - 2.0F, 170);
        } else if (hud.station_grid_size == 4U) {
            constexpr float panel_w = 180.0F;
            constexpr float panel_h = 132.0F;
            const float px0 = scx - panel_w * 0.5F;
            const float py0 = scy - panel_h * 0.5F;
            push_quad(px0, py0, px0 + panel_w, py0 + panel_h, 52);
            // Input slot (top-left), fuel slot (bottom-left), output slot (right).
            push_quad(px0 + 20.0F, py0 + 78.0F, px0 + 52.0F, py0 + 110.0F, 110);
            push_quad(px0 + 20.0F, py0 + 20.0F, px0 + 52.0F, py0 + 52.0F,
                      hud.furnace_burning ? 235 : 96);
            push_quad(px0 + 128.0F, py0 + 49.0F, px0 + 160.0F, py0 + 81.0F, 170);
            // Cook progress bar.
            const float bar_w = 48.0F;
            const float bx0 = px0 + 66.0F;
            const float by0 = py0 + 60.0F;
            push_quad(bx0, by0, bx0 + bar_w, by0 + 10.0F, 80);
            const float fill = std::clamp(hud.furnace_progress, 0.0F, 1.0F);
            if (fill > 0.0F) {
                push_quad(bx0, by0, bx0 + bar_w * fill, by0 + 10.0F, 245);
            }
        } else if (hud.station_grid_size == 5U) {
            constexpr float panel_w = 9.0F * cell + spad * 2.0F;
            constexpr float panel_h = 3.0F * cell + spad * 2.0F;
            const float px0 = scx - panel_w * 0.5F;
            const float py0 = scy - panel_h * 0.5F;
            push_quad(px0, py0, px0 + panel_w, py0 + panel_h, 52);
            for (int row = 0; row < 3; ++row) {
                for (int col = 0; col < 9; ++col) {
                    const float gx0 = px0 + spad + static_cast<float>(col) * cell;
                    const float gy0 = py0 + spad + static_cast<float>(row) * cell;
                    push_quad(gx0 + 2.0F, gy0 + 2.0F, gx0 + cell - 2.0F, gy0 + cell - 2.0F, 96);
                }
            }
        }
    }
    return out;
}

chunk_mesh build_hud_icon_mesh(int width, int height, const hud_state& hud) {
    chunk_mesh out;
    if (width <= 0 || height <= 0) {
        return out;
    }
    const float fw = static_cast<float>(width);
    const float fh = static_cast<float>(height);
    auto to_ndc_x = [fw](float px) noexcept { return (px / fw) * 2.0F - 1.0F; };
    auto to_ndc_y = [fh](float py) noexcept { return (py / fh) * 2.0F - 1.0F; };

    constexpr float slot_size = 36.0F;
    constexpr float pad = 4.0F;
    constexpr float total_w = 9.0F * slot_size + 10.0F * pad;
    const float bar_x0 = (fw - total_w) * 0.5F;
    const float bar_y0 = 16.0F;
    constexpr float tile_step = 1.0F / 16.0F;

    for (std::size_t i = 0; i < 9U; ++i) {
        const std::int16_t id = hud.slot_item_id[i];
        if (!hud.slot_occupied[i] || id <= 0 || id > 255) {
            continue;
        }
        const std::uint8_t tile = terrain_tile_index(static_cast<std::uint16_t>(id), block_face::pos_z);
        const float u0 = static_cast<float>(tile % 16U) * tile_step;
        const float v0 = static_cast<float>(tile / 16U) * tile_step;
        const float u1 = u0 + tile_step;
        const float v1 = v0 + tile_step;
        const float sx0 = bar_x0 + pad + static_cast<float>(i) * (slot_size + pad) + 6.0F;
        const float sy0 = bar_y0 + pad + 6.0F;
        const float sx1 = sx0 + (slot_size - 12.0F);
        const float sy1 = sy0 + (slot_size - 12.0F);
        const std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.push_back(chunk_vertex{to_ndc_x(sx0), to_ndc_y(sy0), 0.0F, u0, v1, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{to_ndc_x(sx1), to_ndc_y(sy0), 0.0F, u1, v1, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{to_ndc_x(sx1), to_ndc_y(sy1), 0.0F, u1, v0, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{to_ndc_x(sx0), to_ndc_y(sy1), 0.0F, u0, v0, 0, 15, 255});
        out.indices.push_back(base);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    }

    auto push_item_quad = [&](std::int16_t item_id, float sx0, float sy0, float sz) {
        if (item_id <= 0 || item_id > 255) return;
        const std::uint8_t tile = terrain_tile_index(static_cast<std::uint16_t>(item_id), block_face::pos_z);
        const float u0 = static_cast<float>(tile % 16U) * tile_step;
        const float v0 = static_cast<float>(tile / 16U) * tile_step;
        const float u1 = u0 + tile_step;
        const float v1 = v0 + tile_step;
        const float sx1 = sx0 + sz;
        const float sy1 = sy0 + sz;
        const std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.push_back(chunk_vertex{to_ndc_x(sx0), to_ndc_y(sy0), 0.0F, u0, v1, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{to_ndc_x(sx1), to_ndc_y(sy0), 0.0F, u1, v1, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{to_ndc_x(sx1), to_ndc_y(sy1), 0.0F, u1, v0, 0, 15, 255});
        out.vertices.push_back(chunk_vertex{to_ndc_x(sx0), to_ndc_y(sy1), 0.0F, u0, v0, 0, 15, 255});
        out.indices.push_back(base);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    };

    if (hud.station_open && hud.station_grid_size == 2U) {
        constexpr float scale = 2.0F;
        constexpr float pw = 176.0F * scale;
        constexpr float ph = 166.0F * scale;
        const float px0 = (fw - pw) * 0.5F;
        const float py0 = (fh - ph) * 0.5F;
        for (std::size_t row = 0U; row < 3U; ++row) {
            for (std::size_t col = 0U; col < 9U; ++col) {
                const std::int16_t mid = hud.main_item_id[row * 9U + col];
                const float lx = (7.0F + static_cast<float>(col) * 18.0F + 2.0F) * scale;
                const float ly_top = (83.0F + static_cast<float>(row) * 18.0F + 2.0F) * scale;
                const float sy0 = py0 + ph - ly_top - (14.0F * scale);
                push_item_quad(mid, px0 + lx, sy0, 14.0F * scale);
            }
        }
        for (std::size_t a = 0U; a < 4U; ++a) {
            const float lx = (7.0F + 2.0F) * scale;
            const float ly_top = (7.0F + static_cast<float>(a) * 18.0F + 2.0F) * scale;
            const float sy0 = py0 + ph - ly_top - (14.0F * scale);
            push_item_quad(hud.armor_item_id[a], px0 + lx, sy0, 14.0F * scale);
        }
        if (hud.cursor_item_id > 0) {
            const float cx = hud.cursor_x - 14.0F;
            const float cy = (fh - hud.cursor_y) - 14.0F;
            push_item_quad(hud.cursor_item_id, cx, cy, 28.0F);
        }
    }
    return out;
}


chunk_mesh build_particle_mesh(const world::particle_manager& particles) {
    chunk_mesh out;
    constexpr float hs = 0.08F;
    for (const auto& p : particles.all()) {
        const float x = static_cast<float>(p.x);
        const float y = static_cast<float>(p.y);
        const float z = static_cast<float>(p.z);
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        const std::uint8_t shade = (p.kind == world::particle_kind::flame) ? 255U
                                   : (p.kind == world::particle_kind::smoke) ? 140U
                                                                             : 200U;
        out.vertices.push_back(chunk_vertex{x - hs, y - hs, z, 0.0F, 0.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{x + hs, y - hs, z, 1.0F, 0.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{x + hs, y + hs, z, 1.0F, 1.0F, 0, 15, shade});
        out.vertices.push_back(chunk_vertex{x - hs, y + hs, z, 0.0F, 1.0F, 0, 15, shade});
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    }
    return out;
}

chunk_mesh build_projectile_mesh(const world::projectile_manager& projectiles) {
    chunk_mesh out;
    constexpr float hs = 0.06F;
    for (const auto& p : projectiles.all()) {
        const float x = static_cast<float>(p.x);
        const float y = static_cast<float>(p.y);
        const float z = static_cast<float>(p.z);
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.push_back(chunk_vertex{x - hs, y - hs, z - hs, 0.0F, 0.0F, 0, 15, 220});
        out.vertices.push_back(chunk_vertex{x + hs, y - hs, z - hs, 1.0F, 0.0F, 0, 15, 220});
        out.vertices.push_back(chunk_vertex{x + hs, y + hs, z + hs, 1.0F, 1.0F, 0, 15, 220});
        out.vertices.push_back(chunk_vertex{x - hs, y + hs, z + hs, 0.0F, 1.0F, 0, 15, 220});
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 1U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 0U);
        out.indices.push_back(base + 2U);
        out.indices.push_back(base + 3U);
    }
    return out;
}

chunk_mesh build_entity_mesh(const world::entity_tracker& tracker) {
    chunk_mesh out;
    auto push_box = [&](float cx, float y0, float cz, float hw, float h, std::uint8_t shade) {
        const float x0 = cx - hw, x1 = cx + hw;
        const float z0 = cz - hw, z1 = cz + hw;
        const float y1 = y0 + h;
        auto quad = [&](float ax, float ay, float az, float bx, float by, float bz,
                        float cx_, float cy, float cz_, float dx, float dy, float dz) {
            const std::uint32_t base = static_cast<std::uint32_t>(out.vertices.size());
            out.vertices.push_back(chunk_vertex{ax, ay, az, 0.0F, 0.0F, 0, 15, shade});
            out.vertices.push_back(chunk_vertex{bx, by, bz, 0.0F, 0.0F, 0, 15, shade});
            out.vertices.push_back(chunk_vertex{cx_, cy, cz_, 0.0F, 0.0F, 0, 15, shade});
            out.vertices.push_back(chunk_vertex{dx, dy, dz, 0.0F, 0.0F, 0, 15, shade});
            out.indices.push_back(base);
            out.indices.push_back(base + 1U);
            out.indices.push_back(base + 2U);
            out.indices.push_back(base);
            out.indices.push_back(base + 2U);
            out.indices.push_back(base + 3U);
        };
        quad(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1);  // +Z
        quad(x1, y0, z0, x0, y0, z0, x0, y1, z0, x1, y1, z0);  // -Z
        quad(x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0);  // -X
        quad(x1, y0, z1, x1, y0, z0, x1, y1, z0, x1, y1, z1);  // +X
        quad(x0, y1, z1, x1, y1, z1, x1, y1, z0, x0, y1, z0);  // +Y
        quad(x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1);  // -Y
    };

    for (const auto& kv : tracker.all()) {
        const auto& e = kv.second;
        const float ex = static_cast<float>(e.x());
        const float ey = static_cast<float>(e.y());
        const float ez = static_cast<float>(e.z());
        if (e.kind == world::entity_kind::player) {
            push_box(ex, ey, ez, 0.30F, 1.80F, 240);
        } else if (e.kind == world::entity_kind::mob) {
            push_box(ex, ey, ez, 0.35F, 1.40F, 190);
        } else {
            push_box(ex, ey, ez, 0.15F, 0.30F, 255);
        }
    }
    return out;
}

void renderer::render_hud(int width, int height, const hud_state& hud) noexcept {
    last_hud_vertices_ = 0U;
    if (backend_ == gl_backend::none || width <= 0 || height <= 0) {
        return;
    }
    const bool use_gui_tex = has_gui_texture_ && gui_tex_id_ != 0U;
    const bool use_icons_tex = has_icons_texture_ && icons_tex_id_ != 0U;
    const bool use_inv_tex = has_inventory_texture_ && inventory_tex_id_ != 0U &&
                             hud.station_open && hud.station_grid_size == 2U;
    const chunk_mesh mesh = build_hud_mesh(width, height, hud, !use_icons_tex, !use_gui_tex, !use_icons_tex);
    chunk_mesh inv_panel;
    const chunk_mesh icons = (has_terrain_texture_ && terrain_tex_id_ != 0U)
                                 ? build_hud_icon_mesh(width, height, hud)
                                 : chunk_mesh{};
    chunk_mesh gui_hotbar;
    chunk_mesh icons_crosshair;
    if (use_gui_tex || use_icons_tex) {
        const float fw = static_cast<float>(width);
        const float fh = static_cast<float>(height);
        auto to_ndc_x = [fw](float px) noexcept { return (px / fw) * 2.0F - 1.0F; };
        auto to_ndc_y = [fh](float py) noexcept { return (py / fh) * 2.0F - 1.0F; };
        auto push_uv_quad = [&](chunk_mesh& dst, float x0, float y0, float x1, float y1,
                                float u0, float v0, float u1, float v1) {
            const auto base = static_cast<std::uint32_t>(dst.vertices.size());
            const float nx0 = to_ndc_x(x0);
            const float ny0 = to_ndc_y(y0);
            const float nx1 = to_ndc_x(x1);
            const float ny1 = to_ndc_y(y1);
            // NDC y increases upward; PNG v increases downward.
            dst.vertices.push_back(chunk_vertex{nx0, ny0, 0.0F, u0, v1, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
            dst.vertices.push_back(chunk_vertex{nx1, ny0, 0.0F, u1, v1, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
            dst.vertices.push_back(chunk_vertex{nx1, ny1, 0.0F, u1, v0, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
            dst.vertices.push_back(chunk_vertex{nx0, ny1, 0.0F, u0, v0, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
            dst.indices.push_back(base + 0U);
            dst.indices.push_back(base + 1U);
            dst.indices.push_back(base + 2U);
            dst.indices.push_back(base + 0U);
            dst.indices.push_back(base + 2U);
            dst.indices.push_back(base + 3U);
        };
        if (use_gui_tex) {
            constexpr float slot_size = 36.0F;
            constexpr float pad = 4.0F;
            constexpr float total_w = 9.0F * slot_size + 10.0F * pad;
            const float bar_x0 = (fw - total_w) * 0.5F;
            const float bar_y0 = 16.0F;
            const float bar_y1 = bar_y0 + slot_size + 2.0F * pad;
            // gui.png hotbar background: (0,0)-(182,22) on 256x256
            push_uv_quad(gui_hotbar, bar_x0, bar_y0, bar_x0 + total_w, bar_y1,
                         0.0F, 0.0F, 182.0F / 256.0F, 22.0F / 256.0F);
            // gui.png selection highlight: (0,22)-(24,46) on 256x256
            const std::size_t sel = hud.selected_slot % 9U;
            const float sx0 = bar_x0 + pad + static_cast<float>(sel) * (slot_size + pad) - 2.0F;
            const float sy0 = bar_y0 + pad - 2.0F;
            push_uv_quad(gui_hotbar, sx0, sy0, sx0 + slot_size + 4.0F, sy0 + slot_size + 4.0F,
                         0.0F, 22.0F / 256.0F, 24.0F / 256.0F, 46.0F / 256.0F);
        }
        if (use_icons_tex) {
            const float cx = fw * 0.5F;
            const float cy = fh * 0.5F;
            constexpr float hs = 15.0F;
            // icons.png crosshair: (0,0)-(15,15) on 256x256
            push_uv_quad(icons_crosshair, cx - hs, cy - hs, cx + hs, cy + hs,
                         0.0F, 0.0F, 15.0F / 256.0F, 15.0F / 256.0F);

            // XP bar above hotbar + Hearts/Armor (left) & Food drumsticks (right) from gui/icons.png.
            constexpr float slot_size = 36.0F;
            constexpr float pad = 4.0F;
            constexpr float total_w = 9.0F * slot_size + 10.0F * pad;
            const float bar_x0 = (fw - total_w) * 0.5F;
            const float xp_y0 = 16.0F + slot_size + 2.0F * pad + 3.0F;
            constexpr float xp_h = 8.0F;
            // XP bar empty: (0,64)-(182,69)
            push_uv_quad(icons_crosshair, bar_x0, xp_y0, bar_x0 + total_w, xp_y0 + xp_h,
                         0.0F, 64.0F / 256.0F, 182.0F / 256.0F, 69.0F / 256.0F);
            const float xp_fill = std::clamp(hud.xp_progress, 0.0F, 1.0F);
            if (xp_fill > 0.0F) {
                // XP bar full: (0,69)-(182*xp_fill,74)
                push_uv_quad(icons_crosshair, bar_x0, xp_y0, bar_x0 + total_w * xp_fill, xp_y0 + xp_h,
                             0.0F, 69.0F / 256.0F, (182.0F * xp_fill) / 256.0F, 74.0F / 256.0F);
            }
            const float stat_y0 = xp_y0 + xp_h + 6.0F;
            constexpr float icon_sz = 18.0F;
            constexpr float icon_step = 16.0F;
            const int hp = std::clamp(static_cast<int>(hud.health), 0, 20);
            const int food = std::clamp(static_cast<int>(hud.food), 0, 20);
            for (int i = 0; i < 10; ++i) {
                const float hx0 = bar_x0 + static_cast<float>(i) * icon_step;
                // Heart empty container: (16,0)-(25,9)
                push_uv_quad(icons_crosshair, hx0, stat_y0, hx0 + icon_sz, stat_y0 + icon_sz,
                             16.0F / 256.0F, 0.0F, 25.0F / 256.0F, 9.0F / 256.0F);
                if (i * 2 + 1 < hp) {
                    // Heart full: (52,0)-(61,9)
                    push_uv_quad(icons_crosshair, hx0, stat_y0, hx0 + icon_sz, stat_y0 + icon_sz,
                                 52.0F / 256.0F, 0.0F, 61.0F / 256.0F, 9.0F / 256.0F);
                } else if (i * 2 < hp) {
                    // Heart half: (61,0)-(70,9)
                    push_uv_quad(icons_crosshair, hx0, stat_y0, hx0 + icon_sz, stat_y0 + icon_sz,
                                 61.0F / 256.0F, 0.0F, 70.0F / 256.0F, 9.0F / 256.0F);
                }

                const float fx1 = (bar_x0 + total_w) - static_cast<float>(i) * icon_step;
                const float fx0 = fx1 - icon_sz;
                // Food empty container: (16,27)-(25,36)
                push_uv_quad(icons_crosshair, fx0, stat_y0, fx1, stat_y0 + icon_sz,
                             16.0F / 256.0F, 27.0F / 256.0F, 25.0F / 256.0F, 36.0F / 256.0F);
                if (i * 2 + 1 < food) {
                    // Food full: (52,27)-(61,36)
                    push_uv_quad(icons_crosshair, fx0, stat_y0, fx1, stat_y0 + icon_sz,
                                 52.0F / 256.0F, 27.0F / 256.0F, 61.0F / 256.0F, 36.0F / 256.0F);
                } else if (i * 2 < food) {
                    // Food half: (61,27)-(70,36)
                    push_uv_quad(icons_crosshair, fx0, stat_y0, fx1, stat_y0 + icon_sz,
                                 61.0F / 256.0F, 27.0F / 256.0F, 70.0F / 256.0F, 36.0F / 256.0F);
                }
            }
            const int armor = std::clamp(hud.armor, 0, 20);
            if (armor > 0) {
                const float armor_y0 = stat_y0 + icon_sz + 2.0F;
                for (int i = 0; i < 10; ++i) {
                    const float ax0 = bar_x0 + static_cast<float>(i) * icon_step;
                    // Armor empty: (16,9)-(25,18)
                    push_uv_quad(icons_crosshair, ax0, armor_y0, ax0 + icon_sz, armor_y0 + icon_sz,
                                 16.0F / 256.0F, 9.0F / 256.0F, 25.0F / 256.0F, 18.0F / 256.0F);
                    if (i * 2 + 1 < armor) {
                        // Armor full: (34,9)-(43,18)
                        push_uv_quad(icons_crosshair, ax0, armor_y0, ax0 + icon_sz, armor_y0 + icon_sz,
                                     34.0F / 256.0F, 9.0F / 256.0F, 43.0F / 256.0F, 18.0F / 256.0F);
                    } else if (i * 2 < armor) {
                        // Armor half: (25,9)-(34,18)
                        push_uv_quad(icons_crosshair, ax0, armor_y0, ax0 + icon_sz, armor_y0 + icon_sz,
                                     25.0F / 256.0F, 9.0F / 256.0F, 34.0F / 256.0F, 18.0F / 256.0F);
                    }
                }
            }
        }
    }
    if (use_inv_tex) {
        const float fw = static_cast<float>(width);
        const float fh = static_cast<float>(height);
        auto to_ndc_x = [fw](float px) noexcept { return (px / fw) * 2.0F - 1.0F; };
        auto to_ndc_y = [fh](float py) noexcept { return (py / fh) * 2.0F - 1.0F; };
        constexpr float panel_w = 176.0F * 2.0F;
        constexpr float panel_h = 166.0F * 2.0F;
        const float nx0 = to_ndc_x((fw - panel_w) * 0.5F);
        const float ny0 = to_ndc_y((fh - panel_h) * 0.5F);
        const float nx1 = to_ndc_x((fw + panel_w) * 0.5F);
        const float ny1 = to_ndc_y((fh + panel_h) * 0.5F);
        constexpr float u1 = 176.0F / 256.0F;
        constexpr float v1 = 166.0F / 256.0F;
        inv_panel.vertices.push_back(chunk_vertex{nx0, ny0, 0.0F, 0.0F, v1,   15U, 15U, 255U, 255U, 255U, 255U, 255U});
        inv_panel.vertices.push_back(chunk_vertex{nx1, ny0, 0.0F, u1,   v1,   15U, 15U, 255U, 255U, 255U, 255U, 255U});
        inv_panel.vertices.push_back(chunk_vertex{nx1, ny1, 0.0F, u1,   0.0F, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
        inv_panel.vertices.push_back(chunk_vertex{nx0, ny1, 0.0F, 0.0F, 0.0F, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
        inv_panel.indices = {0U, 1U, 2U, 0U, 2U, 3U};
    }
    last_hud_vertices_ = mesh.indices.size() + icons.indices.size() +
                         gui_hotbar.indices.size() + icons_crosshair.indices.size() +
                         inv_panel.indices.size();
#ifdef MC125_HAVE_GLFW
    if (mesh.vertices.empty() || mesh.indices.empty()) {
        return;
    }
    glDisable(GL_DEPTH_TEST);
    if (backend_ == gl_backend::gl_3x_4x_core && core_pipeline_ready_) {
        auto& gl = get_core_procs();
        const mat4 identity = make_identity();
        gl.use_program(static_cast<GLuint>(core_program_id_));
        if (u_mvp_loc_ >= 0) {
            gl.uniform_mat4(u_mvp_loc_, 1, GL_FALSE, identity.data());
        }
        if (u_use_lightmap_loc_ >= 0) gl.uniform_1i(u_use_lightmap_loc_, 0);
        if (u_fog_enabled_loc_ >= 0) gl.uniform_1i(u_fog_enabled_loc_, 0);
        gl.bind_vertex_array(static_cast<GLuint>(core_vao_id_));
        auto draw_batch = [&](const chunk_mesh& batch, std::uint32_t tex_id) {
            if (batch.vertices.empty() || batch.indices.empty()) return;
            const bool textured = (tex_id != 0U);
            if (u_has_tex_loc_ >= 0) {
                gl.uniform_1i(u_has_tex_loc_, textured ? 1 : 0);
            }
            if (textured) {
                gl.active_texture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex_id));
                if (u_tex_loc_ >= 0) gl.uniform_1i(u_tex_loc_, 0);
            }
            gl.bind_buffer(GL_ARRAY_BUFFER, static_cast<GLuint>(core_vbo_id_));
            gl.buffer_data(GL_ARRAY_BUFFER,
                           static_cast<std::ptrdiff_t>(batch.vertices.size() * sizeof(chunk_vertex)),
                           batch.vertices.data(), GL_DYNAMIC_DRAW);
            gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLuint>(core_ebo_id_));
            gl.buffer_data(GL_ELEMENT_ARRAY_BUFFER,
                           static_cast<std::ptrdiff_t>(batch.indices.size() * sizeof(std::uint32_t)),
                           batch.indices.data(), GL_DYNAMIC_DRAW);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(batch.indices.size()), GL_UNSIGNED_INT, nullptr);
        };
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        draw_batch(inv_panel, use_inv_tex ? inventory_tex_id_ : 0U);
        draw_batch(gui_hotbar, use_gui_tex ? gui_tex_id_ : 0U);
        draw_batch(mesh, 0U);
        draw_batch(icons_crosshair, use_icons_tex ? icons_tex_id_ : 0U);
        draw_batch(icons, terrain_tex_id_);
        glDisable(GL_BLEND);
        gl.bind_vertex_array(0U);
        gl.use_program(0U);
    } else if (backend_ == gl_backend::gl_1x_fixed || backend_ == gl_backend::gl_2x_compat) {
        const mat4 identity = make_identity();
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(identity.data());
        glMatrixMode(GL_MODELVIEW);
        glLoadMatrixf(identity.data());
        glDisable(GL_TEXTURE_2D);
        glBegin(GL_TRIANGLES);
        for (const std::uint32_t idx : mesh.indices) {
            const auto& v = mesh.vertices[idx];
            glColor3ub(v.shade, v.shade, v.shade);
            glVertex3f(v.x, v.y, v.z);
        }
        glEnd();
        if (!icons.indices.empty()) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(terrain_tex_id_));
            glBegin(GL_TRIANGLES);
            for (const std::uint32_t idx : icons.indices) {
                const auto& v = icons.vertices[idx];
                glColor3ub(v.shade, v.shade, v.shade);
                glTexCoord2f(v.u, v.v);
                glVertex3f(v.x, v.y, v.z);
            }
            glEnd();
            glDisable(GL_TEXTURE_2D);
        }
    }
    glEnable(GL_DEPTH_TEST);
#else
    (void)mesh;
    (void)icons;
#endif
}

void renderer::render_overlay(int width, int height, const chunk_mesh& overlay, bool use_font_texture) noexcept {
#ifndef MC125_HAVE_GLFW
    (void)use_font_texture;
#endif
    if (backend_ == gl_backend::none || width <= 0 || height <= 0) {
        return;
    }
    if (overlay.vertices.empty() || overlay.indices.empty()) {
        return;
    }
    last_hud_vertices_ += overlay.indices.size();
#ifdef MC125_HAVE_GLFW
    if (glfwGetCurrentContext() == nullptr) {
        return;
    }
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    mat4 ortho{};
    ortho[0] = 2.0F / w;
    ortho[5] = -2.0F / h;
    ortho[10] = -1.0F;
    ortho[12] = -1.0F;
    ortho[13] = 1.0F;
    ortho[15] = 1.0F;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (backend_ == gl_backend::gl_3x_4x_core && core_pipeline_ready_) {
        auto& gl = get_core_procs();
        gl.use_program(static_cast<GLuint>(core_program_id_));
        if (u_mvp_loc_ >= 0) {
            gl.uniform_mat4(u_mvp_loc_, 1, GL_FALSE, ortho.data());
        }
        const bool bind_font = use_font_texture && has_font_texture_ && font_tex_id_ != 0U;
        if (bind_font) {
            gl.active_texture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(font_tex_id_));
            if (u_tex_loc_ >= 0) {
                gl.uniform_1i(u_tex_loc_, 0);
            }
        }
        if (u_has_tex_loc_ >= 0) {
            gl.uniform_1i(u_has_tex_loc_, bind_font ? 1 : 0);
        }
        if (u_use_lightmap_loc_ >= 0) gl.uniform_1i(u_use_lightmap_loc_, 0);
        if (u_fog_enabled_loc_ >= 0) gl.uniform_1i(u_fog_enabled_loc_, 0);
        gl.bind_vertex_array(static_cast<GLuint>(core_vao_id_));
        gl.bind_buffer(GL_ARRAY_BUFFER, static_cast<GLuint>(core_vbo_id_));
        gl.buffer_data(GL_ARRAY_BUFFER,
                       static_cast<std::ptrdiff_t>(overlay.vertices.size() * sizeof(chunk_vertex)),
                       overlay.vertices.data(), GL_DYNAMIC_DRAW);
        gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLuint>(core_ebo_id_));
        gl.buffer_data(GL_ELEMENT_ARRAY_BUFFER,
                       static_cast<std::ptrdiff_t>(overlay.indices.size() * sizeof(std::uint32_t)),
                       overlay.indices.data(), GL_DYNAMIC_DRAW);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(overlay.indices.size()), GL_UNSIGNED_INT, nullptr);
        gl.bind_vertex_array(0U);
        gl.use_program(0U);
    } else if (backend_ == gl_backend::gl_1x_fixed || backend_ == gl_backend::gl_2x_compat) {
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(ortho.data());
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glDisable(GL_TEXTURE_2D);
        glBegin(GL_TRIANGLES);
        for (const std::uint32_t idx : overlay.indices) {
            const auto& v = overlay.vertices[idx];
            glColor4ub(v.r, v.g, v.b, v.a);
            glVertex3f(v.x, v.y, v.z);
        }
        glEnd();
    }
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
#endif
}


void renderer::render_title_backdrop(int width, int height) noexcept {
    if (backend_ == gl_backend::none || width <= 0 || height <= 0) {
        return;
    }
#ifdef MC125_HAVE_GLFW
    if (glfwGetCurrentContext() == nullptr) {
        return;
    }
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    const float u_rep = w / 64.0F;
    const float v_rep = h / 64.0F;
    const bool bind_bg = has_ui_bg_texture_ && ui_bg_tex_id_ != 0U;
    chunk_mesh quad;
    quad.vertices.push_back(chunk_vertex{0.0F, 0.0F, 0.0F, 0.0F,  0.0F,  15U, 15U, 255U, 72U, 72U, 72U, 255U});
    quad.vertices.push_back(chunk_vertex{w,    0.0F, 0.0F, u_rep, 0.0F,  15U, 15U, 255U, 72U, 72U, 72U, 255U});
    quad.vertices.push_back(chunk_vertex{w,    h,    0.0F, u_rep, v_rep, 15U, 15U, 255U, 72U, 72U, 72U, 255U});
    quad.vertices.push_back(chunk_vertex{0.0F, h,    0.0F, 0.0F,  v_rep, 15U, 15U, 255U, 72U, 72U, 72U, 255U});
    quad.indices = {0U, 1U, 2U, 0U, 2U, 3U};
    if (backend_ == gl_backend::gl_3x_4x_core && core_pipeline_ready_) {
        auto& gl = get_core_procs();
        mat4 ortho{};
        ortho[0] = 2.0F / w;
        ortho[5] = -2.0F / h;
        ortho[10] = -1.0F;
        ortho[12] = -1.0F;
        ortho[13] = 1.0F;
        ortho[15] = 1.0F;
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        gl.use_program(static_cast<GLuint>(core_program_id_));
        if (u_mvp_loc_ >= 0) gl.uniform_mat4(u_mvp_loc_, 1, GL_FALSE, ortho.data());
        if (bind_bg) {
            gl.active_texture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(ui_bg_tex_id_));
            if (u_tex_loc_ >= 0) gl.uniform_1i(u_tex_loc_, 0);
        }
        if (u_has_tex_loc_ >= 0) gl.uniform_1i(u_has_tex_loc_, bind_bg ? 1 : 0);
        if (u_use_lightmap_loc_ >= 0) gl.uniform_1i(u_use_lightmap_loc_, 0);
        if (u_fog_enabled_loc_ >= 0) gl.uniform_1i(u_fog_enabled_loc_, 0);
        gl.bind_vertex_array(static_cast<GLuint>(core_vao_id_));
        gl.bind_buffer(GL_ARRAY_BUFFER, static_cast<GLuint>(core_vbo_id_));
        gl.buffer_data(GL_ARRAY_BUFFER, static_cast<std::ptrdiff_t>(quad.vertices.size() * sizeof(chunk_vertex)), quad.vertices.data(), GL_DYNAMIC_DRAW);
        gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLuint>(core_ebo_id_));
        gl.buffer_data(GL_ELEMENT_ARRAY_BUFFER, static_cast<std::ptrdiff_t>(quad.indices.size() * sizeof(std::uint32_t)), quad.indices.data(), GL_DYNAMIC_DRAW);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(quad.indices.size()), GL_UNSIGNED_INT, nullptr);
        gl.bind_vertex_array(0U);
        gl.use_program(0U);
        glEnable(GL_DEPTH_TEST);
    }
#endif
}

void renderer::render_title_logo(int width, int height) noexcept {
    if (backend_ == gl_backend::none || !has_title_logo_texture_ || width <= 0 || height <= 0) {
        return;
    }
#ifdef MC125_HAVE_GLFW
    if (glfwGetCurrentContext() == nullptr || title_logo_tex_id_ == 0U) {
        return;
    }
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    const float logo_w = std::min(w * 0.6F, 548.0F);
    const float logo_h = logo_w * 0.25F;
    const float x0 = (w - logo_w) * 0.5F;
    const float y0 = h * 0.08F;
    chunk_mesh quad;
    quad.vertices.push_back(chunk_vertex{x0,          y0,          0.0F, 0.0F, 0.0F, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
    quad.vertices.push_back(chunk_vertex{x0 + logo_w, y0,          0.0F, 1.0F, 0.0F, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
    quad.vertices.push_back(chunk_vertex{x0 + logo_w, y0 + logo_h, 0.0F, 1.0F, 1.0F, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
    quad.vertices.push_back(chunk_vertex{x0,          y0 + logo_h, 0.0F, 0.0F, 1.0F, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
    quad.indices = {0U, 1U, 2U, 0U, 2U, 3U};
    if (backend_ == gl_backend::gl_3x_4x_core && core_pipeline_ready_) {
        auto& gl = get_core_procs();
        mat4 ortho{};
        ortho[0] = 2.0F / w;
        ortho[5] = -2.0F / h;
        ortho[10] = -1.0F;
        ortho[12] = -1.0F;
        ortho[13] = 1.0F;
        ortho[15] = 1.0F;
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        gl.use_program(static_cast<GLuint>(core_program_id_));
        if (u_mvp_loc_ >= 0) gl.uniform_mat4(u_mvp_loc_, 1, GL_FALSE, ortho.data());
        gl.active_texture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(title_logo_tex_id_));
        if (u_tex_loc_ >= 0) gl.uniform_1i(u_tex_loc_, 0);
        if (u_has_tex_loc_ >= 0) gl.uniform_1i(u_has_tex_loc_, 1);
        if (u_use_lightmap_loc_ >= 0) gl.uniform_1i(u_use_lightmap_loc_, 0);
        if (u_fog_enabled_loc_ >= 0) gl.uniform_1i(u_fog_enabled_loc_, 0);
        gl.bind_vertex_array(static_cast<GLuint>(core_vao_id_));
        gl.bind_buffer(GL_ARRAY_BUFFER, static_cast<GLuint>(core_vbo_id_));
        gl.buffer_data(GL_ARRAY_BUFFER, static_cast<std::ptrdiff_t>(quad.vertices.size() * sizeof(chunk_vertex)), quad.vertices.data(), GL_DYNAMIC_DRAW);
        gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLuint>(core_ebo_id_));
        gl.buffer_data(GL_ELEMENT_ARRAY_BUFFER, static_cast<std::ptrdiff_t>(quad.indices.size() * sizeof(std::uint32_t)), quad.indices.data(), GL_DYNAMIC_DRAW);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(quad.indices.size()), GL_UNSIGNED_INT, nullptr);
        gl.bind_vertex_array(0U);
        gl.use_program(0U);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }
#endif
}

void renderer::render_gui_buttons(int width, int height,
                                  const std::vector<ui_quad_rect>& buttons) noexcept {
    if (backend_ == gl_backend::none || !has_gui_texture_ || width <= 0 || height <= 0 ||
        buttons.empty()) {
        return;
    }
#ifdef MC125_HAVE_GLFW
    if (glfwGetCurrentContext() == nullptr || gui_tex_id_ == 0U) {
        return;
    }
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    chunk_mesh batch;
    auto push_uv = [&](float x0, float y0, float x1, float y1,
                       float u0, float v0, float u1, float v1) {
        const auto base = static_cast<std::uint32_t>(batch.vertices.size());
        batch.vertices.push_back(chunk_vertex{x0, y0, 0.0F, u0, v0, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
        batch.vertices.push_back(chunk_vertex{x1, y0, 0.0F, u1, v0, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
        batch.vertices.push_back(chunk_vertex{x1, y1, 0.0F, u1, v1, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
        batch.vertices.push_back(chunk_vertex{x0, y1, 0.0F, u0, v1, 15U, 15U, 255U, 255U, 255U, 255U, 255U});
        batch.indices.push_back(base + 0U);
        batch.indices.push_back(base + 1U);
        batch.indices.push_back(base + 2U);
        batch.indices.push_back(base + 0U);
        batch.indices.push_back(base + 2U);
        batch.indices.push_back(base + 3U);
    };
    for (const auto& b : buttons) {
        const float v0 = b.hovered ? (86.0F / 256.0F) : (66.0F / 256.0F);
        const float v1 = b.hovered ? (106.0F / 256.0F) : (86.0F / 256.0F);
        const float half_w = b.w * 0.5F;
        const float slice_px = std::min(half_w, 100.0F);
        // Left half of vanilla button slice + right half of vanilla button slice.
        push_uv(b.x, b.y, b.x + half_w, b.y + b.h,
                0.0F, v0, slice_px / 256.0F, v1);
        push_uv(b.x + half_w, b.y, b.x + b.w, b.y + b.h,
                (200.0F - slice_px) / 256.0F, v0, 200.0F / 256.0F, v1);
    }
    if (backend_ == gl_backend::gl_3x_4x_core && core_pipeline_ready_) {
        auto& gl = get_core_procs();
        mat4 ortho{};
        ortho[0] = 2.0F / w;
        ortho[5] = -2.0F / h;
        ortho[10] = -1.0F;
        ortho[12] = -1.0F;
        ortho[13] = 1.0F;
        ortho[15] = 1.0F;
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        gl.use_program(static_cast<GLuint>(core_program_id_));
        if (u_mvp_loc_ >= 0) gl.uniform_mat4(u_mvp_loc_, 1, GL_FALSE, ortho.data());
        gl.active_texture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(gui_tex_id_));
        if (u_tex_loc_ >= 0) gl.uniform_1i(u_tex_loc_, 0);
        if (u_has_tex_loc_ >= 0) gl.uniform_1i(u_has_tex_loc_, 1);
        if (u_use_lightmap_loc_ >= 0) gl.uniform_1i(u_use_lightmap_loc_, 0);
        if (u_fog_enabled_loc_ >= 0) gl.uniform_1i(u_fog_enabled_loc_, 0);
        gl.bind_vertex_array(static_cast<GLuint>(core_vao_id_));
        gl.bind_buffer(GL_ARRAY_BUFFER, static_cast<GLuint>(core_vbo_id_));
        gl.buffer_data(GL_ARRAY_BUFFER,
                       static_cast<std::ptrdiff_t>(batch.vertices.size() * sizeof(chunk_vertex)),
                       batch.vertices.data(), GL_DYNAMIC_DRAW);
        gl.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLuint>(core_ebo_id_));
        gl.buffer_data(GL_ELEMENT_ARRAY_BUFFER,
                       static_cast<std::ptrdiff_t>(batch.indices.size() * sizeof(std::uint32_t)),
                       batch.indices.data(), GL_DYNAMIC_DRAW);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(batch.indices.size()), GL_UNSIGNED_INT, nullptr);
        gl.bind_vertex_array(0U);
        gl.use_program(0U);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }
#endif
}

}  // namespace mc125::render

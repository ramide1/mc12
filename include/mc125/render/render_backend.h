#pragma once

#include "mc125/render/renderer.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace mc125::render {

// Selected graphics API for mc125_client. OpenGL remains the default backend;
// Vulkan 1.2+ is optional (-DMC125_ENABLE_VULKAN=ON) with clean fallback to OpenGL.
enum class graphics_api : std::uint8_t {
    opengl,
    vulkan,
    headless,
};

enum class requested_renderer : std::uint8_t {
    opengl,
    vulkan,
    auto_select,
};

[[nodiscard]] inline std::optional<requested_renderer> parse_requested_renderer(
    std::string_view name) noexcept {
    if (name == "opengl" || name == "gl") {
        return requested_renderer::opengl;
    }
    if (name == "vulkan" || name == "vk") {
        return requested_renderer::vulkan;
    }
    if (name == "auto") {
        return requested_renderer::auto_select;
    }
    return std::nullopt;
}

[[nodiscard]] constexpr bool is_vulkan_compiled() noexcept {
#ifdef MC125_HAVE_VULKAN
    return true;
#else
    return false;
#endif
}

// Resolves the concrete graphics_api given user preference and Vulkan availability.
// Always falls back cleanly to OpenGL when Vulkan is unavailable or uncompiled.
[[nodiscard]] constexpr graphics_api select_graphics_api(
    requested_renderer requested,
    bool vulkan_compiled = is_vulkan_compiled(),
    bool vulkan_supported = false) noexcept {
    if ((requested == requested_renderer::vulkan ||
         requested == requested_renderer::auto_select) &&
        vulkan_compiled && vulkan_supported) {
        return graphics_api::vulkan;
    }
    return graphics_api::opengl;
}

// Minimal backend abstraction decoupling chunk/UI/frame submission from OpenGL/Vulkan.
class render_backend {
public:
    virtual ~render_backend() = default;

    [[nodiscard]] virtual graphics_api api() const noexcept = 0;
    virtual bool init(int gl_major, int gl_minor) noexcept = 0;
    virtual void set_world_time(std::int64_t world_time) noexcept = 0;
    virtual void render_world(int width, int height, const camera& cam,
                              const std::vector<chunk_mesh>& meshes) = 0;
    [[nodiscard]] virtual std::size_t last_draw_vertices() const noexcept = 0;
    virtual void shutdown() noexcept = 0;
};

// Default OpenGL / headless-safe adapter wrapping the existing renderer implementation.
class opengl_render_backend final : public render_backend {
public:
    opengl_render_backend() = default;

    [[nodiscard]] graphics_api api() const noexcept override {
        return renderer_.active_backend() == gl_backend::none ? graphics_api::headless
                                                       : graphics_api::opengl;
    }

    bool init(int gl_major, int gl_minor) noexcept override {
        return renderer_.init(gl_major, gl_minor);
    }

    void set_world_time(std::int64_t world_time) noexcept override {
        renderer_.set_world_time(world_time);
    }

    void render_world(int width, int height, const camera& cam,
                      const std::vector<chunk_mesh>& meshes) override {
        renderer_.render_frame(width, height, cam, meshes);
    }

    [[nodiscard]] std::size_t last_draw_vertices() const noexcept override {
        return renderer_.last_draw_vertices();
    }

    void shutdown() noexcept override {
        renderer_.release_resources();
    }

    [[nodiscard]] renderer& raw() noexcept { return renderer_; }
    [[nodiscard]] const renderer& raw() const noexcept { return renderer_; }

private:
    renderer renderer_;
};

[[nodiscard]] inline std::unique_ptr<render_backend> create_render_backend(
    graphics_api api) {
    (void)api;
    // Vulkan backend implementation attaches here when MC125_ENABLE_VULKAN=ON (Phase 2+).
    return std::make_unique<opengl_render_backend>();
}

}  // namespace mc125::render

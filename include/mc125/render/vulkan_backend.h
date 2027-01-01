#pragma once

#include "mc125/render/render_backend.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mc125::render {

// Optional Vulkan 1.2+ render backend (SPEC-vulkan-backend.md Phase 2 foundation).
// When MC125_HAVE_VULKAN is not defined, compiles cleanly as a stub returning false
// so select_graphics_api / create_render_backend fall back to OpenGL seamlessly.
class vulkan_render_backend final : public render_backend {
public:
    vulkan_render_backend() = default;
    ~vulkan_render_backend() override;

    vulkan_render_backend(const vulkan_render_backend&) = delete;
    vulkan_render_backend& operator=(const vulkan_render_backend&) = delete;

    [[nodiscard]] graphics_api api() const noexcept override { return graphics_api::vulkan; }
    bool init(int gl_major, int gl_minor) noexcept override;
    void set_world_time(std::int64_t world_time) noexcept override;
    void render_world(int width, int height, const camera& cam,
                      const std::vector<chunk_mesh>& meshes) override;
    [[nodiscard]] std::size_t last_draw_vertices() const noexcept override {
        return last_draw_vertices_;
    }
    void shutdown() noexcept override;

    [[nodiscard]] bool is_supported() const noexcept { return supported_; }
    [[nodiscard]] const std::string& device_name() const noexcept { return device_name_; }

    // Probes whether the host can create a Vulkan 1.2 instance with at least one GPU.
    [[nodiscard]] static bool probe_support() noexcept;

private:
    void* instance_{nullptr};
    void* physical_device_{nullptr};
    bool supported_{false};
    std::int64_t world_time_{6000};
    std::size_t last_draw_vertices_{0};
    std::string device_name_;
};

}  // namespace mc125::render

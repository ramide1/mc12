#pragma once

#include "mc125/render/render_backend.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mc125::render {

// Optional Vulkan 1.2+ render backend (SPEC-vulkan-backend.md).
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

    // Creates VkSwapchainKHR, image views, render pass, framebuffers, and graphics pipeline
    // for an externally created VkSurfaceKHR handle (passed as void* to keep header Vulkan-free).
    bool init_swapchain(void* vk_surface_handle, std::uint32_t width, std::uint32_t height) noexcept;
    void destroy_swapchain() noexcept;

    [[nodiscard]] bool is_supported() const noexcept { return supported_; }
#ifdef MC125_HAVE_VULKAN
    [[nodiscard]] bool has_device() const noexcept { return device_ != nullptr; }
    [[nodiscard]] bool has_shader_modules() const noexcept {
        return vert_shader_ != nullptr && frag_shader_ != nullptr;
    }
    [[nodiscard]] bool has_swapchain() const noexcept { return swapchain_ != nullptr; }
    [[nodiscard]] bool has_pipeline() const noexcept { return pipeline_ != nullptr; }
    [[nodiscard]] std::uint32_t graphics_queue_family() const noexcept {
        return graphics_queue_family_;
    }
#else
    [[nodiscard]] bool has_device() const noexcept { return false; }
    [[nodiscard]] bool has_shader_modules() const noexcept { return false; }
    [[nodiscard]] bool has_swapchain() const noexcept { return false; }
    [[nodiscard]] bool has_pipeline() const noexcept { return false; }
    [[nodiscard]] std::uint32_t graphics_queue_family() const noexcept { return 0U; }
#endif
    [[nodiscard]] const std::string& device_name() const noexcept { return device_name_; }

    // Probes whether the host can create a Vulkan 1.2 instance with at least one GPU.
    [[nodiscard]] static bool probe_support() noexcept;

private:
#ifdef MC125_HAVE_VULKAN
    void* instance_{nullptr};
    void* physical_device_{nullptr};
    void* device_{nullptr};
    void* graphics_queue_{nullptr};
    std::uint32_t graphics_queue_family_{0U};
    void* vert_shader_{nullptr};
    void* frag_shader_{nullptr};
    void* swapchain_{nullptr};
    void* render_pass_{nullptr};
    void* pipeline_layout_{nullptr};
    void* pipeline_{nullptr};
    std::vector<void*> swapchain_image_views_;
    std::vector<void*> framebuffers_;
    std::uint32_t swapchain_width_{0U};
    std::uint32_t swapchain_height_{0U};
    std::uint32_t swapchain_format_{0U};
#endif
    bool supported_{false};
    std::int64_t world_time_{6000};
    std::size_t last_draw_vertices_{0};
    std::string device_name_;
};

}  // namespace mc125::render

#pragma once

#include "mc125/assets/png_decoder.h"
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
    // Sets 2D NDC overlay meshes (HUD/menu) drawn on top of the 3D pass with depth test disabled.
    void set_overlay_meshes(std::vector<chunk_mesh> overlays);
    [[nodiscard]] std::size_t last_draw_vertices() const noexcept override {
        return last_draw_vertices_;
    }
    void shutdown() noexcept override;

    // Creates VkSwapchainKHR, image views, render pass, framebuffers, graphics pipeline,
    // command pool/buffers, sync primitives, and dynamic geometry buffers for an externally
    // created VkSurfaceKHR handle (passed as void* to keep this header Vulkan-free).
    bool init_swapchain(void* vk_surface_handle, std::uint32_t width, std::uint32_t height) noexcept;
    bool recreate_swapchain(std::uint32_t width, std::uint32_t height) noexcept;
    void destroy_swapchain() noexcept;

    // Uploads terrain.png RGBA8 atlas into a Vulkan sampled image with NEAREST filtering.
    bool upload_terrain_texture(const assets::image_rgba8& image) noexcept;
    void destroy_terrain_texture() noexcept;

    [[nodiscard]] bool is_supported() const noexcept { return supported_; }
#ifdef MC125_HAVE_VULKAN
    [[nodiscard]] void* instance() const noexcept { return instance_; }
    [[nodiscard]] bool has_device() const noexcept { return device_ != nullptr; }
    [[nodiscard]] bool has_shader_modules() const noexcept {
        return vert_shader_ != nullptr && frag_shader_ != nullptr;
    }
    [[nodiscard]] bool has_swapchain() const noexcept { return swapchain_ != nullptr; }
    [[nodiscard]] bool has_pipeline() const noexcept { return pipeline_ != nullptr; }
    [[nodiscard]] bool has_command_buffers() const noexcept { return !command_buffers_.empty(); }
    [[nodiscard]] bool has_geometry_buffers() const noexcept {
        return vertex_buffer_ != nullptr && index_buffer_ != nullptr;
    }
    [[nodiscard]] bool has_terrain_texture() const noexcept { return has_terrain_texture_; }
    [[nodiscard]] bool has_depth_buffer() const noexcept { return depth_view_ != nullptr; }
    [[nodiscard]] std::uint32_t graphics_queue_family() const noexcept {
        return graphics_queue_family_;
    }
#else
    [[nodiscard]] void* instance() const noexcept { return nullptr; }
    [[nodiscard]] bool has_device() const noexcept { return false; }
    [[nodiscard]] bool has_shader_modules() const noexcept { return false; }
    [[nodiscard]] bool has_swapchain() const noexcept { return false; }
    [[nodiscard]] bool has_pipeline() const noexcept { return false; }
    [[nodiscard]] bool has_command_buffers() const noexcept { return false; }
    [[nodiscard]] bool has_geometry_buffers() const noexcept { return false; }
    [[nodiscard]] bool has_terrain_texture() const noexcept { return false; }
    [[nodiscard]] bool has_depth_buffer() const noexcept { return false; }
    [[nodiscard]] std::uint32_t graphics_queue_family() const noexcept { return 0U; }
#endif
    [[nodiscard]] const std::string& device_name() const noexcept { return device_name_; }

    // Probes whether the host can create a Vulkan 1.2 instance with at least one GPU.
    [[nodiscard]] static bool probe_support() noexcept;

private:
#ifdef MC125_HAVE_VULKAN
    bool ensure_geometry_buffers(std::size_t vertex_bytes, std::size_t index_bytes) noexcept;
    void destroy_geometry_buffers() noexcept;

    void* instance_{nullptr};
    void* physical_device_{nullptr};
    void* device_{nullptr};
    void* graphics_queue_{nullptr};
    std::uint32_t graphics_queue_family_{0U};
    void* vert_shader_{nullptr};
    void* frag_shader_{nullptr};
    void* surface_{nullptr};
    void* swapchain_{nullptr};
    assets::image_rgba8 cached_terrain_image_{};
    void* depth_image_{nullptr};
    void* depth_memory_{nullptr};
    void* depth_view_{nullptr};
    void* render_pass_{nullptr};
    void* descriptor_set_layout_{nullptr};
    void* descriptor_pool_{nullptr};
    void* descriptor_set_{nullptr};
    void* terrain_image_{nullptr};
    void* terrain_memory_{nullptr};
    void* terrain_view_{nullptr};
    void* terrain_sampler_{nullptr};
    void* pipeline_layout_{nullptr};
    void* pipeline_{nullptr};
    void* overlay_pipeline_{nullptr};
    void* command_pool_{nullptr};
    void* image_available_sem_{nullptr};
    void* render_finished_sem_{nullptr};
    void* in_flight_fence_{nullptr};
    void* vertex_buffer_{nullptr};
    void* vertex_memory_{nullptr};
    std::size_t vertex_capacity_bytes_{0U};
    void* index_buffer_{nullptr};
    void* index_memory_{nullptr};
    std::size_t index_capacity_bytes_{0U};
    std::vector<void*> swapchain_image_views_;
    std::vector<void*> framebuffers_;
    std::vector<void*> command_buffers_;
    std::uint32_t swapchain_width_{0U};
    std::uint32_t swapchain_height_{0U};
    std::uint32_t swapchain_format_{0U};
#endif
    bool supported_{false};
    bool has_terrain_texture_{false};
    std::int64_t world_time_{6000};
    std::size_t last_draw_vertices_{0};
    std::vector<chunk_mesh> overlay_meshes_;
    std::string device_name_;
};

}  // namespace mc125::render

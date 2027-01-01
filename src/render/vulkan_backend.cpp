#include "mc125/render/vulkan_backend.h"

#ifdef MC125_HAVE_VULKAN
#include <vulkan/vulkan.h>
#endif

namespace mc125::render {

vulkan_render_backend::~vulkan_render_backend() {
    shutdown();
}

bool vulkan_render_backend::probe_support() noexcept {
#ifdef MC125_HAVE_VULKAN
    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "mc125_client";
    app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    app.pEngineName = "mc125_render";
    app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    app.apiVersion = VK_API_VERSION_1_2;

    VkInstanceCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo = &app;

    VkInstance inst = VK_NULL_HANDLE;
    if (vkCreateInstance(&ci, nullptr, &inst) != VK_SUCCESS || inst == VK_NULL_HANDLE) {
        return false;
    }

    std::uint32_t gpu_count = 0U;
    const VkResult res = vkEnumeratePhysicalDevices(inst, &gpu_count, nullptr);
    vkDestroyInstance(inst, nullptr);
    return res == VK_SUCCESS && gpu_count > 0U;
#else
    return false;
#endif
}

bool vulkan_render_backend::init(int gl_major, int gl_minor) noexcept {
    (void)gl_major;
    (void)gl_minor;
#ifdef MC125_HAVE_VULKAN
    shutdown();

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "mc125_client";
    app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    app.pEngineName = "mc125_render";
    app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    app.apiVersion = VK_API_VERSION_1_2;

    VkInstanceCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo = &app;

    VkInstance inst = VK_NULL_HANDLE;
    if (vkCreateInstance(&ci, nullptr, &inst) != VK_SUCCESS || inst == VK_NULL_HANDLE) {
        return false;
    }

    std::uint32_t gpu_count = 0U;
    if (vkEnumeratePhysicalDevices(inst, &gpu_count, nullptr) != VK_SUCCESS || gpu_count == 0U) {
        vkDestroyInstance(inst, nullptr);
        return false;
    }

    std::vector<VkPhysicalDevice> gpus(gpu_count);
    if (vkEnumeratePhysicalDevices(inst, &gpu_count, gpus.data()) != VK_SUCCESS) {
        vkDestroyInstance(inst, nullptr);
        return false;
    }

    VkPhysicalDevice chosen = gpus[0];
    VkPhysicalDeviceProperties chosen_props{};
    vkGetPhysicalDeviceProperties(chosen, &chosen_props);
    for (const auto gpu : gpus) {
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(gpu, &props);
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            chosen = gpu;
            chosen_props = props;
            break;
        }
    }

    instance_ = inst;
    physical_device_ = chosen;
    supported_ = true;
    try {
        device_name_ = chosen_props.deviceName;
    } catch (...) {
        device_name_.clear();
    }
    return true;
#else
    return false;
#endif
}

void vulkan_render_backend::set_world_time(std::int64_t world_time) noexcept {
    world_time_ = world_time;
}

void vulkan_render_backend::render_world(int width, int height, const camera& cam,
                                         const std::vector<chunk_mesh>& meshes) {
    (void)cam;
    last_draw_vertices_ = 0U;
    if (!supported_ || width <= 0 || height <= 0) {
        return;
    }
    for (const auto& m : meshes) {
        last_draw_vertices_ += m.indices.size();
    }
}

void vulkan_render_backend::shutdown() noexcept {
#ifdef MC125_HAVE_VULKAN
    if (instance_ != nullptr) {
        vkDestroyInstance(static_cast<VkInstance>(instance_), nullptr);
        instance_ = nullptr;
    }
#endif
    physical_device_ = nullptr;
    supported_ = false;
    last_draw_vertices_ = 0U;
    device_name_.clear();
}

}  // namespace mc125::render

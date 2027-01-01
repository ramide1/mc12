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

    std::uint32_t qf_count = 0U;
    vkGetPhysicalDeviceQueueFamilyProperties(chosen, &qf_count, nullptr);
    std::vector<VkQueueFamilyProperties> qfs(qf_count);
    vkGetPhysicalDeviceQueueFamilyProperties(chosen, &qf_count, qfs.data());
    std::uint32_t gfx_family = 0U;
    bool found_gfx = false;
    for (std::uint32_t i = 0U; i < qf_count; ++i) {
        if ((qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0U) {
            gfx_family = i;
            found_gfx = true;
            break;
        }
    }
    if (!found_gfx) {
        vkDestroyInstance(inst, nullptr);
        return false;
    }

    const float queue_priority = 1.0F;
    VkDeviceQueueCreateInfo qci{};
    qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = gfx_family;
    qci.queueCount = 1U;
    qci.pQueuePriorities = &queue_priority;

    VkDeviceCreateInfo dci{};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1U;
    dci.pQueueCreateInfos = &qci;

    VkDevice dev = VK_NULL_HANDLE;
    if (vkCreateDevice(chosen, &dci, nullptr, &dev) != VK_SUCCESS || dev == VK_NULL_HANDLE) {
        vkDestroyInstance(inst, nullptr);
        return false;
    }

    VkQueue gfx_queue = VK_NULL_HANDLE;
    vkGetDeviceQueue(dev, gfx_family, 0U, &gfx_queue);

    instance_ = inst;
    physical_device_ = chosen;
    device_ = dev;
    graphics_queue_ = gfx_queue;
    graphics_queue_family_ = gfx_family;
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
    if (device_ != nullptr) {
        vkDestroyDevice(static_cast<VkDevice>(device_), nullptr);
        device_ = nullptr;
    }
    if (instance_ != nullptr) {
        vkDestroyInstance(static_cast<VkInstance>(instance_), nullptr);
        instance_ = nullptr;
    }
    graphics_queue_ = nullptr;
    graphics_queue_family_ = 0U;
    physical_device_ = nullptr;
#endif
    supported_ = false;
    last_draw_vertices_ = 0U;
    device_name_.clear();
}

std::unique_ptr<render_backend> create_render_backend(graphics_api api) {
#ifdef MC125_HAVE_VULKAN
    if (api == graphics_api::vulkan) {
        return std::make_unique<vulkan_render_backend>();
    }
#else
    (void)api;
#endif
    return std::make_unique<opengl_render_backend>();
}

}  // namespace mc125::render

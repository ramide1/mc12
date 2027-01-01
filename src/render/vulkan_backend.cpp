#include "mc125/render/vulkan_backend.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#ifdef MC125_HAVE_VULKAN
#include <vulkan/vulkan.h>
#endif

#ifdef MC125_HAVE_VULKAN_SPIRV
#include "world_frag_spv.h"
#include "world_vert_spv.h"
#endif

namespace mc125::render {

namespace {

#ifdef MC125_HAVE_VULKAN
#if defined(MC125_HAVE_VULKAN_SPIRV)
VkShaderModule create_shader_module(VkDevice dev,
                                    const std::uint32_t* code,
                                    std::size_t size_bytes) noexcept {
    VkShaderModuleCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    ci.codeSize = size_bytes;
    ci.pCode = code;
    VkShaderModule mod = VK_NULL_HANDLE;
    if (vkCreateShaderModule(dev, &ci, nullptr, &mod) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }
    return mod;
}
#endif

std::uint32_t find_memory_type(VkPhysicalDevice gpu,
                               std::uint32_t type_filter,
                               VkMemoryPropertyFlags properties) noexcept {
    VkPhysicalDeviceMemoryProperties mem_props{};
    vkGetPhysicalDeviceMemoryProperties(gpu, &mem_props);
    for (std::uint32_t i = 0U; i < mem_props.memoryTypeCount; ++i) {
        if ((type_filter & (1U << i)) != 0U &&
            (mem_props.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }
    return UINT32_MAX;
}

bool create_host_buffer(VkPhysicalDevice gpu,
                        VkDevice dev,
                        std::size_t size_bytes,
                        VkBufferUsageFlags usage,
                        VkBuffer& out_buf,
                        VkDeviceMemory& out_mem) noexcept {
    VkBufferCreateInfo bci{};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = static_cast<VkDeviceSize>(size_bytes);
    bci.usage = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkBuffer buf = VK_NULL_HANDLE;
    if (vkCreateBuffer(dev, &bci, nullptr, &buf) != VK_SUCCESS || buf == VK_NULL_HANDLE) {
        return false;
    }

    VkMemoryRequirements req{};
    vkGetBufferMemoryRequirements(dev, buf, &req);
    const std::uint32_t mem_idx = find_memory_type(
        gpu, req.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (mem_idx == UINT32_MAX) {
        vkDestroyBuffer(dev, buf, nullptr);
        return false;
    }

    VkMemoryAllocateInfo mai{};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = mem_idx;

    VkDeviceMemory mem = VK_NULL_HANDLE;
    if (vkAllocateMemory(dev, &mai, nullptr, &mem) != VK_SUCCESS || mem == VK_NULL_HANDLE) {
        vkDestroyBuffer(dev, buf, nullptr);
        return false;
    }
    if (vkBindBufferMemory(dev, buf, mem, 0U) != VK_SUCCESS) {
        vkFreeMemory(dev, mem, nullptr);
        vkDestroyBuffer(dev, buf, nullptr);
        return false;
    }
    out_buf = buf;
    out_mem = mem;
    return true;
}

std::array<float, 16> build_mvp_matrix(const camera& cam, float aspect) noexcept {
    constexpr float k_deg_to_rad = 3.14159265358979323846F / 180.0F;
    const float f = 1.0F / std::tan(cam.fov_deg * 0.5F * k_deg_to_rad);
    const float znear = cam.near_plane;
    const float zfar = cam.far_plane;

    std::array<float, 16> proj{};
    proj[0] = f / std::max(aspect, 0.01F);
    proj[5] = -f;  // Vulkan clip Y points downward
    proj[10] = zfar / (znear - zfar);
    proj[11] = -1.0F;
    proj[14] = (zfar * znear) / (znear - zfar);

    const float yaw = cam.yaw_deg * k_deg_to_rad;
    const float pitch = cam.pitch_deg * k_deg_to_rad;
    const float fx = -std::sin(yaw) * std::cos(pitch);
    const float fy = -std::sin(pitch);
    const float fz = std::cos(yaw) * std::cos(pitch);

    const float flen = std::sqrt(fx * fx + fy * fy + fz * fz);
    const float zx = (flen > 1e-6F) ? (-fx / flen) : 0.0F;
    const float zy = (flen > 1e-6F) ? (-fy / flen) : 0.0F;
    const float zz = (flen > 1e-6F) ? (-fz / flen) : 1.0F;

    float rx = zz;
    float ry = 0.0F;
    float rz = -zx;
    const float rlen = std::sqrt(rx * rx + ry * ry + rz * rz);
    if (rlen > 1e-6F) {
        rx /= rlen;
        rz /= rlen;
    } else {
        rx = 1.0F;
        rz = 0.0F;
    }

    const float ux = zy * rz - zz * ry;
    const float uy = zz * rx - zx * rz;
    const float uz = zx * ry - zy * rx;

    const float ex = static_cast<float>(cam.x);
    const float ey = static_cast<float>(cam.y);
    const float ez = static_cast<float>(cam.z);

    std::array<float, 16> view{};
    view[0] = rx;  view[4] = ry;  view[8] = rz;   view[12] = -(rx * ex + ry * ey + rz * ez);
    view[1] = ux;  view[5] = uy;  view[9] = uz;   view[13] = -(ux * ex + uy * ey + uz * ez);
    view[2] = zx;  view[6] = zy;  view[10] = zz;  view[14] = -(zx * ex + zy * ey + zz * ez);
    view[15] = 1.0F;

    std::array<float, 16> out{};
    for (std::size_t col = 0; col < 4U; ++col) {
        for (std::size_t row = 0; row < 4U; ++row) {
            float sum = 0.0F;
            for (std::size_t k = 0; k < 4U; ++k) {
                sum += proj[k * 4U + row] * view[col * 4U + k];
            }
            out[col * 4U + row] = sum;
        }
    }
    return out;
}


VkFormat find_depth_format(VkPhysicalDevice gpu) noexcept {
    constexpr std::array<VkFormat, 3> candidates{{
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_D24_UNORM_S8_UINT,
        VK_FORMAT_D16_UNORM,
    }};
    for (const VkFormat fmt : candidates) {
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(gpu, fmt, &props);
        if ((props.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0U) {
            return fmt;
        }
    }
    return VK_FORMAT_UNDEFINED;
}

bool device_supports_extension(VkPhysicalDevice gpu, const char* ext_name) noexcept {
    std::uint32_t count = 0U;
    if (vkEnumerateDeviceExtensionProperties(gpu, nullptr, &count, nullptr) != VK_SUCCESS) {
        return false;
    }
    std::vector<VkExtensionProperties> props(count);
    vkEnumerateDeviceExtensionProperties(gpu, nullptr, &count, props.data());
    for (const auto& p : props) {
        if (std::strcmp(p.extensionName, ext_name) == 0) {
            return true;
        }
    }
    return false;
}
#endif

}  // namespace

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

    std::vector<const char*> dev_exts;
    if (device_supports_extension(chosen, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
        dev_exts.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }

    VkDeviceCreateInfo dci{};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1U;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = static_cast<std::uint32_t>(dev_exts.size());
    dci.ppEnabledExtensionNames = dev_exts.empty() ? nullptr : dev_exts.data();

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

#ifdef MC125_HAVE_VULKAN_SPIRV
    vert_shader_ = create_shader_module(
        dev, spirv::k_world_vert_spv, spirv::k_world_vert_spv_size);
    frag_shader_ = create_shader_module(
        dev, spirv::k_world_frag_spv, spirv::k_world_frag_spv_size);
#endif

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

#ifdef MC125_HAVE_VULKAN
bool vulkan_render_backend::ensure_geometry_buffers(std::size_t vertex_bytes,
                                                    std::size_t index_bytes) noexcept {
    if (physical_device_ == nullptr || device_ == nullptr) {
        return false;
    }
    const auto gpu = static_cast<VkPhysicalDevice>(physical_device_);
    const auto dev = static_cast<VkDevice>(device_);

    if (vertex_bytes > vertex_capacity_bytes_) {
        if (vertex_buffer_ != nullptr) {
            vkDestroyBuffer(dev, static_cast<VkBuffer>(vertex_buffer_), nullptr);
            vertex_buffer_ = nullptr;
        }
        if (vertex_memory_ != nullptr) {
            vkFreeMemory(dev, static_cast<VkDeviceMemory>(vertex_memory_), nullptr);
            vertex_memory_ = nullptr;
        }
        const std::size_t alloc_size = std::max<std::size_t>(vertex_bytes, 64U * 1024U);
        VkBuffer buf = VK_NULL_HANDLE;
        VkDeviceMemory mem = VK_NULL_HANDLE;
        if (!create_host_buffer(gpu, dev, alloc_size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, buf, mem)) {
            vertex_capacity_bytes_ = 0U;
            return false;
        }
        vertex_buffer_ = buf;
        vertex_memory_ = mem;
        vertex_capacity_bytes_ = alloc_size;
    }

    if (index_bytes > index_capacity_bytes_) {
        if (index_buffer_ != nullptr) {
            vkDestroyBuffer(dev, static_cast<VkBuffer>(index_buffer_), nullptr);
            index_buffer_ = nullptr;
        }
        if (index_memory_ != nullptr) {
            vkFreeMemory(dev, static_cast<VkDeviceMemory>(index_memory_), nullptr);
            index_memory_ = nullptr;
        }
        const std::size_t alloc_size = std::max<std::size_t>(index_bytes, 32U * 1024U);
        VkBuffer buf = VK_NULL_HANDLE;
        VkDeviceMemory mem = VK_NULL_HANDLE;
        if (!create_host_buffer(gpu, dev, alloc_size, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, buf, mem)) {
            index_capacity_bytes_ = 0U;
            return false;
        }
        index_buffer_ = buf;
        index_memory_ = mem;
        index_capacity_bytes_ = alloc_size;
    }
    return true;
}

void vulkan_render_backend::destroy_geometry_buffers() noexcept {
    if (device_ == nullptr) {
        return;
    }
    const auto dev = static_cast<VkDevice>(device_);
    if (vertex_buffer_ != nullptr) {
        vkDestroyBuffer(dev, static_cast<VkBuffer>(vertex_buffer_), nullptr);
        vertex_buffer_ = nullptr;
    }
    if (vertex_memory_ != nullptr) {
        vkFreeMemory(dev, static_cast<VkDeviceMemory>(vertex_memory_), nullptr);
        vertex_memory_ = nullptr;
    }
    vertex_capacity_bytes_ = 0U;
    if (index_buffer_ != nullptr) {
        vkDestroyBuffer(dev, static_cast<VkBuffer>(index_buffer_), nullptr);
        index_buffer_ = nullptr;
    }
    if (index_memory_ != nullptr) {
        vkFreeMemory(dev, static_cast<VkDeviceMemory>(index_memory_), nullptr);
        index_memory_ = nullptr;
    }
    index_capacity_bytes_ = 0U;
}
#endif

bool vulkan_render_backend::init_swapchain(void* vk_surface_handle,
                                           std::uint32_t width,
                                           std::uint32_t height) noexcept {
#ifdef MC125_HAVE_VULKAN
    if (device_ == nullptr || physical_device_ == nullptr || vk_surface_handle == nullptr ||
        width == 0U || height == 0U) {
        return false;
    }
    destroy_swapchain();

    const auto gpu = static_cast<VkPhysicalDevice>(physical_device_);
    const auto dev = static_cast<VkDevice>(device_);
    const auto surface = reinterpret_cast<VkSurfaceKHR>(vk_surface_handle);

    VkSurfaceCapabilitiesKHR caps{};
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps) != VK_SUCCESS) {
        return false;
    }

    std::uint32_t format_count = 0U;
    vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &format_count, nullptr);
    if (format_count == 0U) {
        return false;
    }
    std::vector<VkSurfaceFormatKHR> formats(format_count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &format_count, formats.data());

    VkSurfaceFormatKHR chosen_fmt = formats[0];
    for (const auto& f : formats) {
        if (f.format == VK_FORMAT_B8G8R8A8_UNORM &&
            f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosen_fmt = f;
            break;
        }
    }

    VkExtent2D extent{};
    if (caps.currentExtent.width != UINT32_MAX) {
        extent = caps.currentExtent;
    } else {
        extent.width = std::clamp(width, caps.minImageExtent.width, caps.maxImageExtent.width);
        extent.height = std::clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }

    std::uint32_t image_count = caps.minImageCount + 1U;
    if (caps.maxImageCount > 0U && image_count > caps.maxImageCount) {
        image_count = caps.maxImageCount;
    }

    VkSwapchainCreateInfoKHR sci{};
    sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    sci.surface = surface;
    sci.minImageCount = image_count;
    sci.imageFormat = chosen_fmt.format;
    sci.imageColorSpace = chosen_fmt.colorSpace;
    sci.imageExtent = extent;
    sci.imageArrayLayers = 1U;
    sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    sci.preTransform = caps.currentTransform;
    sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    sci.clipped = VK_TRUE;

    VkSwapchainKHR sc = VK_NULL_HANDLE;
    if (vkCreateSwapchainKHR(dev, &sci, nullptr, &sc) != VK_SUCCESS || sc == VK_NULL_HANDLE) {
        return false;
    }
    surface_ = vk_surface_handle;
    swapchain_ = sc;
    swapchain_width_ = extent.width;
    swapchain_height_ = extent.height;
    swapchain_format_ = static_cast<std::uint32_t>(chosen_fmt.format);

    std::uint32_t sc_img_count = 0U;
    vkGetSwapchainImagesKHR(dev, sc, &sc_img_count, nullptr);
    std::vector<VkImage> images(sc_img_count);
    vkGetSwapchainImagesKHR(dev, sc, &sc_img_count, images.data());

    for (const auto img : images) {
        VkImageViewCreateInfo ivci{};
        ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ivci.image = img;
        ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ivci.format = chosen_fmt.format;
        ivci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        ivci.subresourceRange.levelCount = 1U;
        ivci.subresourceRange.layerCount = 1U;
        VkImageView view = VK_NULL_HANDLE;
        if (vkCreateImageView(dev, &ivci, nullptr, &view) != VK_SUCCESS) {
            destroy_swapchain();
            return false;
        }
        swapchain_image_views_.push_back(view);
    }

    const VkFormat depth_fmt = find_depth_format(gpu);
    if (depth_fmt == VK_FORMAT_UNDEFINED) {
        destroy_swapchain();
        return false;
    }
    VkImageCreateInfo dici{};
    dici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    dici.imageType = VK_IMAGE_TYPE_2D;
    dici.extent = {extent.width, extent.height, 1U};
    dici.mipLevels = 1U;
    dici.arrayLayers = 1U;
    dici.format = depth_fmt;
    dici.tiling = VK_IMAGE_TILING_OPTIMAL;
    dici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    dici.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    dici.samples = VK_SAMPLE_COUNT_1_BIT;
    dici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkImage d_img = VK_NULL_HANDLE;
    if (vkCreateImage(dev, &dici, nullptr, &d_img) != VK_SUCCESS) {
        destroy_swapchain();
        return false;
    }
    VkMemoryRequirements dreq{};
    vkGetImageMemoryRequirements(dev, d_img, &dreq);
    const std::uint32_t dmem_idx =
        find_memory_type(gpu, dreq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VkMemoryAllocateInfo dmai{};
    dmai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    dmai.allocationSize = dreq.size;
    dmai.memoryTypeIndex = (dmem_idx == UINT32_MAX) ? 0U : dmem_idx;
    VkDeviceMemory d_mem = VK_NULL_HANDLE;
    if (vkAllocateMemory(dev, &dmai, nullptr, &d_mem) != VK_SUCCESS ||
        vkBindImageMemory(dev, d_img, d_mem, 0U) != VK_SUCCESS) {
        if (d_mem != VK_NULL_HANDLE) vkFreeMemory(dev, d_mem, nullptr);
        vkDestroyImage(dev, d_img, nullptr);
        destroy_swapchain();
        return false;
    }
    VkImageViewCreateInfo divci{};
    divci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    divci.image = d_img;
    divci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    divci.format = depth_fmt;
    divci.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0U, 1U, 0U, 1U};
    VkImageView d_view = VK_NULL_HANDLE;
    if (vkCreateImageView(dev, &divci, nullptr, &d_view) != VK_SUCCESS) {
        vkFreeMemory(dev, d_mem, nullptr);
        vkDestroyImage(dev, d_img, nullptr);
        destroy_swapchain();
        return false;
    }
    depth_image_ = d_img;
    depth_memory_ = d_mem;
    depth_view_ = d_view;

    VkAttachmentDescription color_att{};
    color_att.format = chosen_fmt.format;
    color_att.samples = VK_SAMPLE_COUNT_1_BIT;
    color_att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color_att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color_att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color_att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color_att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    color_att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentDescription depth_att{};
    depth_att.format = depth_fmt;
    depth_att.samples = VK_SAMPLE_COUNT_1_BIT;
    depth_att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depth_att.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depth_att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depth_att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depth_att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depth_att.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    std::array<VkAttachmentDescription, 2> rp_atts{{color_att, depth_att}};
    VkAttachmentReference color_ref{0U, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depth_ref{1U, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1U;
    subpass.pColorAttachments = &color_ref;
    subpass.pDepthStencilAttachment = &depth_ref;

    VkRenderPassCreateInfo rpci{};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = static_cast<std::uint32_t>(rp_atts.size());
    rpci.pAttachments = rp_atts.data();
    rpci.subpassCount = 1U;
    rpci.pSubpasses = &subpass;

    VkRenderPass rp = VK_NULL_HANDLE;
    if (vkCreateRenderPass(dev, &rpci, nullptr, &rp) != VK_SUCCESS) {
        destroy_swapchain();
        return false;
    }
    render_pass_ = rp;

    for (void* view_ptr : swapchain_image_views_) {
        std::array<VkImageView, 2> fb_atts{{static_cast<VkImageView>(view_ptr), d_view}};
        VkFramebufferCreateInfo fbci{};
        fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbci.renderPass = rp;
        fbci.attachmentCount = static_cast<std::uint32_t>(fb_atts.size());
        fbci.pAttachments = fb_atts.data();
        fbci.width = extent.width;
        fbci.height = extent.height;
        fbci.layers = 1U;
        VkFramebuffer fb = VK_NULL_HANDLE;
        if (vkCreateFramebuffer(dev, &fbci, nullptr, &fb) != VK_SUCCESS) {
            destroy_swapchain();
            return false;
        }
        framebuffers_.push_back(fb);
    }

    if (vert_shader_ != nullptr && frag_shader_ != nullptr) {
        VkDescriptorSetLayoutBinding sampler_binding{};
        sampler_binding.binding = 0U;
        sampler_binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        sampler_binding.descriptorCount = 1U;
        sampler_binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

        VkDescriptorSetLayoutCreateInfo dslci{};
        dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dslci.bindingCount = 1U;
        dslci.pBindings = &sampler_binding;

        VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
        if (vkCreateDescriptorSetLayout(dev, &dslci, nullptr, &dsl) != VK_SUCCESS) {
            destroy_swapchain();
            return false;
        }
        descriptor_set_layout_ = dsl;

        VkPushConstantRange pcr{};
        pcr.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pcr.offset = 0U;
        pcr.size = 68U;  // mat4 mvp (64) + int has_tex (4)

        VkPipelineLayoutCreateInfo plci{};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        plci.setLayoutCount = 1U;
        plci.pSetLayouts = &dsl;
        plci.pushConstantRangeCount = 1U;
        plci.pPushConstantRanges = &pcr;

        VkPipelineLayout pl = VK_NULL_HANDLE;
        if (vkCreatePipelineLayout(dev, &plci, nullptr, &pl) != VK_SUCCESS) {
            destroy_swapchain();
            return false;
        }
        pipeline_layout_ = pl;

        std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = static_cast<VkShaderModule>(vert_shader_);
        stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = static_cast<VkShaderModule>(frag_shader_);
        stages[1].pName = "main";

        VkVertexInputBindingDescription binding{};
        binding.binding = 0U;
        binding.stride = static_cast<std::uint32_t>(sizeof(chunk_vertex));
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        std::array<VkVertexInputAttributeDescription, 4> attrs{};
        attrs[0] = {0U, 0U, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(chunk_vertex, x))};
        attrs[1] = {1U, 0U, VK_FORMAT_R32G32_SFLOAT, static_cast<std::uint32_t>(offsetof(chunk_vertex, u))};
        attrs[2] = {2U, 0U, VK_FORMAT_R8_UNORM, static_cast<std::uint32_t>(offsetof(chunk_vertex, shade))};
        attrs[3] = {3U, 0U, VK_FORMAT_R8G8B8A8_UNORM, static_cast<std::uint32_t>(offsetof(chunk_vertex, r))};

        VkPipelineVertexInputStateCreateInfo vis{};
        vis.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vis.vertexBindingDescriptionCount = 1U;
        vis.pVertexBindingDescriptions = &binding;
        vis.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attrs.size());
        vis.pVertexAttributeDescriptions = attrs.data();

        VkPipelineInputAssemblyStateCreateInfo ias{};
        ias.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        ias.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkViewport vp{};
        vp.width = static_cast<float>(extent.width);
        vp.height = static_cast<float>(extent.height);
        vp.maxDepth = 1.0F;
        VkRect2D scissor{{0, 0}, extent};

        VkPipelineViewportStateCreateInfo vps{};
        vps.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        vps.viewportCount = 1U;
        vps.pViewports = &vp;
        vps.scissorCount = 1U;
        vps.pScissors = &scissor;

        VkPipelineRasterizationStateCreateInfo rs{};
        rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_BACK_BIT;
        rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rs.lineWidth = 1.0F;

        VkPipelineMultisampleStateCreateInfo ms{};
        ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState cba{};
        cba.blendEnable = VK_TRUE;
        cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cba.colorBlendOp = VK_BLEND_OP_ADD;
        cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        cba.alphaBlendOp = VK_BLEND_OP_ADD;
        cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                             VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo cbs{};
        cbs.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        cbs.attachmentCount = 1U;
        cbs.pAttachments = &cba;

        VkGraphicsPipelineCreateInfo gpci{};
        gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        gpci.stageCount = static_cast<std::uint32_t>(stages.size());
        gpci.pStages = stages.data();
        gpci.pVertexInputState = &vis;
        gpci.pInputAssemblyState = &ias;
        gpci.pViewportState = &vps;
        gpci.pRasterizationState = &rs;
        VkPipelineDepthStencilStateCreateInfo ds{};
        ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        ds.depthTestEnable = VK_TRUE;
        ds.depthWriteEnable = VK_TRUE;
        ds.depthCompareOp = VK_COMPARE_OP_LESS;

        gpci.pMultisampleState = &ms;
        gpci.pDepthStencilState = &ds;
        gpci.pColorBlendState = &cbs;
        gpci.layout = pl;
        gpci.renderPass = rp;
        gpci.subpass = 0U;

        VkPipeline pipe = VK_NULL_HANDLE;
        if (vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1U, &gpci, nullptr, &pipe) == VK_SUCCESS) {
            pipeline_ = pipe;
        }
        rs.cullMode = VK_CULL_MODE_NONE;
        ds.depthTestEnable = VK_FALSE;
        ds.depthWriteEnable = VK_FALSE;
        VkPipeline ov_pipe = VK_NULL_HANDLE;
        if (vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1U, &gpci, nullptr, &ov_pipe) == VK_SUCCESS) {
            overlay_pipeline_ = ov_pipe;
        }
    }

    VkCommandPoolCreateInfo cpci{};
    cpci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpci.queueFamilyIndex = graphics_queue_family_;
    VkCommandPool cp = VK_NULL_HANDLE;
    if (vkCreateCommandPool(dev, &cpci, nullptr, &cp) != VK_SUCCESS) {
        destroy_swapchain();
        return false;
    }
    command_pool_ = cp;

    std::vector<VkCommandBuffer> cbs_raw(framebuffers_.size());
    VkCommandBufferAllocateInfo cbai{};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = cp;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = static_cast<std::uint32_t>(cbs_raw.size());
    if (vkAllocateCommandBuffers(dev, &cbai, cbs_raw.data()) != VK_SUCCESS) {
        destroy_swapchain();
        return false;
    }
    command_buffers_.reserve(cbs_raw.size());
    for (VkCommandBuffer cb : cbs_raw) {
        command_buffers_.push_back(cb);
    }

    VkSemaphoreCreateInfo semci{};
    semci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkSemaphore sem_a = VK_NULL_HANDLE;
    VkSemaphore sem_r = VK_NULL_HANDLE;
    if (vkCreateSemaphore(dev, &semci, nullptr, &sem_a) != VK_SUCCESS ||
        vkCreateSemaphore(dev, &semci, nullptr, &sem_r) != VK_SUCCESS) {
        if (sem_a != VK_NULL_HANDLE) vkDestroySemaphore(dev, sem_a, nullptr);
        if (sem_r != VK_NULL_HANDLE) vkDestroySemaphore(dev, sem_r, nullptr);
        destroy_swapchain();
        return false;
    }
    image_available_sem_ = sem_a;
    render_finished_sem_ = sem_r;

    VkFenceCreateInfo fci{};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    VkFence fence = VK_NULL_HANDLE;
    if (vkCreateFence(dev, &fci, nullptr, &fence) != VK_SUCCESS) {
        destroy_swapchain();
        return false;
    }
    in_flight_fence_ = fence;
    return true;
#else
    (void)vk_surface_handle;
    (void)width;
    (void)height;
    return false;
#endif
}

bool vulkan_render_backend::recreate_swapchain(std::uint32_t width,
                                               std::uint32_t height) noexcept {
#ifdef MC125_HAVE_VULKAN
    if (device_ == nullptr || surface_ == nullptr || width == 0U || height == 0U) {
        return false;
    }
    void* saved_surface = surface_;
    const assets::image_rgba8 saved_atlas = cached_terrain_image_;
    if (!init_swapchain(saved_surface, width, height)) {
        return false;
    }
    if (saved_atlas.width > 0U && saved_atlas.height > 0U && !saved_atlas.pixels.empty()) {
        (void)upload_terrain_texture(saved_atlas);
    }
    return true;
#else
    (void)width;
    (void)height;
    return false;
#endif
}

void vulkan_render_backend::destroy_swapchain() noexcept {
#ifdef MC125_HAVE_VULKAN
    if (device_ == nullptr) {
        return;
    }
    const auto dev = static_cast<VkDevice>(device_);
    (void)vkDeviceWaitIdle(dev);
    destroy_terrain_texture();
    destroy_geometry_buffers();
    if (in_flight_fence_ != nullptr) {
        vkDestroyFence(dev, static_cast<VkFence>(in_flight_fence_), nullptr);
        in_flight_fence_ = nullptr;
    }
    if (render_finished_sem_ != nullptr) {
        vkDestroySemaphore(dev, static_cast<VkSemaphore>(render_finished_sem_), nullptr);
        render_finished_sem_ = nullptr;
    }
    if (image_available_sem_ != nullptr) {
        vkDestroySemaphore(dev, static_cast<VkSemaphore>(image_available_sem_), nullptr);
        image_available_sem_ = nullptr;
    }
    command_buffers_.clear();
    if (command_pool_ != nullptr) {
        vkDestroyCommandPool(dev, static_cast<VkCommandPool>(command_pool_), nullptr);
        command_pool_ = nullptr;
    }
    if (overlay_pipeline_ != nullptr) {
        vkDestroyPipeline(dev, static_cast<VkPipeline>(overlay_pipeline_), nullptr);
        overlay_pipeline_ = nullptr;
    }
    if (pipeline_ != nullptr) {
        vkDestroyPipeline(dev, static_cast<VkPipeline>(pipeline_), nullptr);
        pipeline_ = nullptr;
    }
    if (pipeline_layout_ != nullptr) {
        vkDestroyPipelineLayout(dev, static_cast<VkPipelineLayout>(pipeline_layout_), nullptr);
        pipeline_layout_ = nullptr;
    }
    if (descriptor_set_layout_ != nullptr) {
        vkDestroyDescriptorSetLayout(dev, static_cast<VkDescriptorSetLayout>(descriptor_set_layout_), nullptr);
        descriptor_set_layout_ = nullptr;
    }
    for (void* fb_ptr : framebuffers_) {
        vkDestroyFramebuffer(dev, static_cast<VkFramebuffer>(fb_ptr), nullptr);
    }
    framebuffers_.clear();
    if (render_pass_ != nullptr) {
        vkDestroyRenderPass(dev, static_cast<VkRenderPass>(render_pass_), nullptr);
        render_pass_ = nullptr;
    }
    if (depth_view_ != nullptr) {
        vkDestroyImageView(dev, static_cast<VkImageView>(depth_view_), nullptr);
        depth_view_ = nullptr;
    }
    if (depth_image_ != nullptr) {
        vkDestroyImage(dev, static_cast<VkImage>(depth_image_), nullptr);
        depth_image_ = nullptr;
    }
    if (depth_memory_ != nullptr) {
        vkFreeMemory(dev, static_cast<VkDeviceMemory>(depth_memory_), nullptr);
        depth_memory_ = nullptr;
    }
    for (void* view_ptr : swapchain_image_views_) {
        vkDestroyImageView(dev, static_cast<VkImageView>(view_ptr), nullptr);
    }
    swapchain_image_views_.clear();
    if (swapchain_ != nullptr) {
        vkDestroySwapchainKHR(dev, static_cast<VkSwapchainKHR>(swapchain_), nullptr);
        swapchain_ = nullptr;
    }
    swapchain_width_ = 0U;
    swapchain_height_ = 0U;
    swapchain_format_ = 0U;
#endif
}


bool vulkan_render_backend::upload_terrain_texture(const assets::image_rgba8& image) noexcept {
#ifdef MC125_HAVE_VULKAN
    if (device_ == nullptr || physical_device_ == nullptr || command_pool_ == nullptr ||
        graphics_queue_ == nullptr || descriptor_set_layout_ == nullptr ||
        image.width == 0U || image.height == 0U || image.pixels.empty()) {
        return false;
    }
    const std::size_t expected_bytes =
        static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4U;
    if (image.pixels.size() < expected_bytes) {
        return false;
    }
    destroy_terrain_texture();

    const auto gpu = static_cast<VkPhysicalDevice>(physical_device_);
    const auto dev = static_cast<VkDevice>(device_);
    const auto pool = static_cast<VkCommandPool>(command_pool_);
    const auto queue = static_cast<VkQueue>(graphics_queue_);

    VkBuffer staging_buf = VK_NULL_HANDLE;
    VkDeviceMemory staging_mem = VK_NULL_HANDLE;
    if (!create_host_buffer(gpu, dev, expected_bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                            staging_buf, staging_mem)) {
        return false;
    }
    void* mapped = nullptr;
    if (vkMapMemory(dev, staging_mem, 0U, static_cast<VkDeviceSize>(expected_bytes), 0U, &mapped) != VK_SUCCESS) {
        vkFreeMemory(dev, staging_mem, nullptr);
        vkDestroyBuffer(dev, staging_buf, nullptr);
        return false;
    }
    std::memcpy(mapped, image.pixels.data(), expected_bytes);
    vkUnmapMemory(dev, staging_mem);

    VkImageCreateInfo ici{};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.extent = {image.width, image.height, 1U};
    ici.mipLevels = 1U;
    ici.arrayLayers = 1U;
    ici.format = VK_FORMAT_R8G8B8A8_UNORM;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkImage img = VK_NULL_HANDLE;
    if (vkCreateImage(dev, &ici, nullptr, &img) != VK_SUCCESS) {
        vkFreeMemory(dev, staging_mem, nullptr);
        vkDestroyBuffer(dev, staging_buf, nullptr);
        return false;
    }
    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(dev, img, &req);
    const std::uint32_t mem_idx =
        find_memory_type(gpu, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VkMemoryAllocateInfo mai{};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = (mem_idx == UINT32_MAX) ? 0U : mem_idx;
    VkDeviceMemory img_mem = VK_NULL_HANDLE;
    if (vkAllocateMemory(dev, &mai, nullptr, &img_mem) != VK_SUCCESS ||
        vkBindImageMemory(dev, img, img_mem, 0U) != VK_SUCCESS) {
        if (img_mem != VK_NULL_HANDLE) vkFreeMemory(dev, img_mem, nullptr);
        vkDestroyImage(dev, img, nullptr);
        vkFreeMemory(dev, staging_mem, nullptr);
        vkDestroyBuffer(dev, staging_buf, nullptr);
        return false;
    }

    VkCommandBufferAllocateInfo cbai{};
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandPool = pool;
    cbai.commandBufferCount = 1U;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(dev, &cbai, &cmd) == VK_SUCCESS) {
        VkCommandBufferBeginInfo bi{};
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        (void)vkBeginCommandBuffer(cmd, &bi);

        VkImageMemoryBarrier to_dst{};
        to_dst.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        to_dst.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        to_dst.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        to_dst.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        to_dst.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        to_dst.image = img;
        to_dst.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0U, 1U, 0U, 1U};
        to_dst.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, 0U, 0U, nullptr, 0U, nullptr, 1U, &to_dst);

        VkBufferImageCopy region{};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0U, 0U, 1U};
        region.imageExtent = {image.width, image.height, 1U};
        vkCmdCopyBufferToImage(cmd, staging_buf, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1U, &region);

        VkImageMemoryBarrier to_read{};
        to_read.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        to_read.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        to_read.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        to_read.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        to_read.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        to_read.image = img;
        to_read.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0U, 1U, 0U, 1U};
        to_read.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        to_read.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0U, 0U, nullptr, 0U, nullptr, 1U, &to_read);

        (void)vkEndCommandBuffer(cmd);
        VkSubmitInfo si{};
        si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        si.commandBufferCount = 1U;
        si.pCommandBuffers = &cmd;
        (void)vkQueueSubmit(queue, 1U, &si, VK_NULL_HANDLE);
        (void)vkQueueWaitIdle(queue);
        vkFreeCommandBuffers(dev, pool, 1U, &cmd);
    }

    vkFreeMemory(dev, staging_mem, nullptr);
    vkDestroyBuffer(dev, staging_buf, nullptr);

    VkImageViewCreateInfo ivci{};
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = img;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = VK_FORMAT_R8G8B8A8_UNORM;
    ivci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0U, 1U, 0U, 1U};
    VkImageView view = VK_NULL_HANDLE;
    if (vkCreateImageView(dev, &ivci, nullptr, &view) != VK_SUCCESS) {
        vkFreeMemory(dev, img_mem, nullptr);
        vkDestroyImage(dev, img, nullptr);
        return false;
    }

    VkSamplerCreateInfo sci{};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = VK_FILTER_NEAREST;
    sci.minFilter = VK_FILTER_NEAREST;
    sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    VkSampler sampler = VK_NULL_HANDLE;
    if (vkCreateSampler(dev, &sci, nullptr, &sampler) != VK_SUCCESS) {
        vkDestroyImageView(dev, view, nullptr);
        vkFreeMemory(dev, img_mem, nullptr);
        vkDestroyImage(dev, img, nullptr);
        return false;
    }

    VkDescriptorPoolSize dps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1U};
    VkDescriptorPoolCreateInfo dpci{};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.poolSizeCount = 1U;
    dpci.pPoolSizes = &dps;
    dpci.maxSets = 1U;
    VkDescriptorPool dp = VK_NULL_HANDLE;
    if (vkCreateDescriptorPool(dev, &dpci, nullptr, &dp) != VK_SUCCESS) {
        vkDestroySampler(dev, sampler, nullptr);
        vkDestroyImageView(dev, view, nullptr);
        vkFreeMemory(dev, img_mem, nullptr);
        vkDestroyImage(dev, img, nullptr);
        return false;
    }

    const auto dsl = static_cast<VkDescriptorSetLayout>(descriptor_set_layout_);
    VkDescriptorSetAllocateInfo dsai{};
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = dp;
    dsai.descriptorSetCount = 1U;
    dsai.pSetLayouts = &dsl;
    VkDescriptorSet ds = VK_NULL_HANDLE;
    if (vkAllocateDescriptorSets(dev, &dsai, &ds) != VK_SUCCESS) {
        vkDestroyDescriptorPool(dev, dp, nullptr);
        vkDestroySampler(dev, sampler, nullptr);
        vkDestroyImageView(dev, view, nullptr);
        vkFreeMemory(dev, img_mem, nullptr);
        vkDestroyImage(dev, img, nullptr);
        return false;
    }

    VkDescriptorImageInfo dii{sampler, view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet wds{};
    wds.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    wds.dstSet = ds;
    wds.dstBinding = 0U;
    wds.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    wds.descriptorCount = 1U;
    wds.pImageInfo = &dii;
    vkUpdateDescriptorSets(dev, 1U, &wds, 0U, nullptr);

    terrain_image_ = img;
    terrain_memory_ = img_mem;
    terrain_view_ = view;
    terrain_sampler_ = sampler;
    descriptor_pool_ = dp;
    descriptor_set_ = ds;
    cached_terrain_image_ = image;
    has_terrain_texture_ = true;
    return true;
#else
    (void)image;
    return false;
#endif
}

void vulkan_render_backend::destroy_terrain_texture() noexcept {
#ifdef MC125_HAVE_VULKAN
    if (device_ == nullptr) {
        return;
    }
    const auto dev = static_cast<VkDevice>(device_);
    if (descriptor_pool_ != nullptr) {
        vkDestroyDescriptorPool(dev, static_cast<VkDescriptorPool>(descriptor_pool_), nullptr);
        descriptor_pool_ = nullptr;
        descriptor_set_ = nullptr;
    }
    if (terrain_sampler_ != nullptr) {
        vkDestroySampler(dev, static_cast<VkSampler>(terrain_sampler_), nullptr);
        terrain_sampler_ = nullptr;
    }
    if (terrain_view_ != nullptr) {
        vkDestroyImageView(dev, static_cast<VkImageView>(terrain_view_), nullptr);
        terrain_view_ = nullptr;
    }
    if (terrain_image_ != nullptr) {
        vkDestroyImage(dev, static_cast<VkImage>(terrain_image_), nullptr);
        terrain_image_ = nullptr;
    }
    if (terrain_memory_ != nullptr) {
        vkFreeMemory(dev, static_cast<VkDeviceMemory>(terrain_memory_), nullptr);
        terrain_memory_ = nullptr;
    }
#endif
    has_terrain_texture_ = false;
}

void vulkan_render_backend::set_world_time(std::int64_t world_time) noexcept {
    world_time_ = world_time;
}

void vulkan_render_backend::set_overlay_meshes(std::vector<chunk_mesh> overlays) {
    overlay_meshes_ = std::move(overlays);
}

void vulkan_render_backend::render_world(int width, int height, const camera& cam,
                                         const std::vector<chunk_mesh>& meshes) {
    last_draw_vertices_ = 0U;
    if (!supported_ || width <= 0 || height <= 0) {
        return;
    }
    std::size_t world_verts = 0U;
    std::size_t world_indices = 0U;
    for (const auto& m : meshes) {
        world_verts += m.vertices.size();
        world_indices += m.indices.size();
    }
    std::size_t ov_verts = 0U;
    std::size_t ov_indices = 0U;
    for (const auto& m : overlay_meshes_) {
        ov_verts += m.vertices.size();
        ov_indices += m.indices.size();
    }
    const std::size_t total_verts = world_verts + ov_verts;
    const std::size_t total_indices = world_indices + ov_indices;
    last_draw_vertices_ = total_indices;

#ifdef MC125_HAVE_VULKAN
    if (swapchain_ == nullptr || pipeline_ == nullptr || pipeline_layout_ == nullptr ||
        render_pass_ == nullptr || command_buffers_.empty() || graphics_queue_ == nullptr ||
        in_flight_fence_ == nullptr || image_available_sem_ == nullptr ||
        render_finished_sem_ == nullptr) {
        (void)cam;
        return;
    }

    const auto dev = static_cast<VkDevice>(device_);
    const auto sc = static_cast<VkSwapchainKHR>(swapchain_);
    const auto fence = static_cast<VkFence>(in_flight_fence_);
    const auto sem_acq = static_cast<VkSemaphore>(image_available_sem_);
    const auto sem_done = static_cast<VkSemaphore>(render_finished_sem_);

    (void)vkWaitForFences(dev, 1U, &fence, VK_TRUE, UINT64_MAX);
    std::uint32_t img_index = 0U;
    const VkResult acq_res =
        vkAcquireNextImageKHR(dev, sc, UINT64_MAX, sem_acq, VK_NULL_HANDLE, &img_index);
    if (acq_res == VK_ERROR_OUT_OF_DATE_KHR) {
        (void)recreate_swapchain(static_cast<std::uint32_t>(width),
                                 static_cast<std::uint32_t>(height));
        return;
    }
    if (acq_res != VK_SUCCESS && acq_res != VK_SUBOPTIMAL_KHR) {
        return;
    }
    (void)vkResetFences(dev, 1U, &fence);

    const std::size_t v_bytes = total_verts * sizeof(chunk_vertex);
    const std::size_t i_bytes = total_indices * sizeof(std::uint32_t);
    bool have_draw_geo = false;
    if (total_verts > 0U && total_indices > 0U && ensure_geometry_buffers(v_bytes, i_bytes)) {
        std::vector<chunk_vertex> merged_v;
        std::vector<std::uint32_t> merged_i;
        merged_v.reserve(total_verts);
        merged_i.reserve(total_indices);
        for (const auto& m : meshes) {
            const auto base = static_cast<std::uint32_t>(merged_v.size());
            merged_v.insert(merged_v.end(), m.vertices.begin(), m.vertices.end());
            for (const std::uint32_t idx : m.indices) {
                merged_i.push_back(base + idx);
            }
        }
        for (const auto& m : overlay_meshes_) {
            const auto base = static_cast<std::uint32_t>(merged_v.size());
            merged_v.insert(merged_v.end(), m.vertices.begin(), m.vertices.end());
            for (const std::uint32_t idx : m.indices) {
                merged_i.push_back(base + idx);
            }
        }
        void* mapped = nullptr;
        if (vkMapMemory(dev, static_cast<VkDeviceMemory>(vertex_memory_), 0U,
                        static_cast<VkDeviceSize>(v_bytes), 0U, &mapped) == VK_SUCCESS) {
            std::memcpy(mapped, merged_v.data(), v_bytes);
            vkUnmapMemory(dev, static_cast<VkDeviceMemory>(vertex_memory_));
        }
        if (vkMapMemory(dev, static_cast<VkDeviceMemory>(index_memory_), 0U,
                        static_cast<VkDeviceSize>(i_bytes), 0U, &mapped) == VK_SUCCESS) {
            std::memcpy(mapped, merged_i.data(), i_bytes);
            vkUnmapMemory(dev, static_cast<VkDeviceMemory>(index_memory_));
            have_draw_geo = true;
        }
    }

    const auto cb = static_cast<VkCommandBuffer>(command_buffers_[img_index]);
    (void)vkResetCommandBuffer(cb, 0U);
    VkCommandBufferBeginInfo cbbi{};
    cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    if (vkBeginCommandBuffer(cb, &cbbi) != VK_SUCCESS) {
        return;
    }

    const float sky_mul = (world_time_ % 24000 >= 13000 && world_time_ % 24000 <= 23000) ? 0.08F : 1.0F;
    std::array<VkClearValue, 2> clears{};
    clears[0].color = {{0.49F * sky_mul, 0.67F * sky_mul, 1.0F * sky_mul, 1.0F}};
    clears[1].depthStencil = {1.0F, 0U};

    VkRenderPassBeginInfo rpbi{};
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = static_cast<VkRenderPass>(render_pass_);
    rpbi.framebuffer = static_cast<VkFramebuffer>(framebuffers_[img_index]);
    rpbi.renderArea = {{0, 0}, {swapchain_width_, swapchain_height_}};
    rpbi.clearValueCount = static_cast<std::uint32_t>(clears.size());
    rpbi.pClearValues = clears.data();

    vkCmdBeginRenderPass(cb, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
    if (have_draw_geo) {
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, static_cast<VkPipeline>(pipeline_));
        const bool bind_tex = has_terrain_texture_ && descriptor_set_ != nullptr;
        if (bind_tex) {
            const auto ds = static_cast<VkDescriptorSet>(descriptor_set_);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    static_cast<VkPipelineLayout>(pipeline_layout_),
                                    0U, 1U, &ds, 0U, nullptr);
        }
        struct push_data {
            std::array<float, 16> mvp;
            std::int32_t has_tex;
        } pc{build_mvp_matrix(cam, static_cast<float>(swapchain_width_) / static_cast<float>(swapchain_height_)),
             bind_tex ? 1 : 0};
        vkCmdPushConstants(cb, static_cast<VkPipelineLayout>(pipeline_layout_),
                           VK_SHADER_STAGE_VERTEX_BIT, 0U, sizeof(pc), &pc);
        const VkBuffer vbuf = static_cast<VkBuffer>(vertex_buffer_);
        const VkDeviceSize offset = 0U;
        vkCmdBindVertexBuffers(cb, 0U, 1U, &vbuf, &offset);
        vkCmdBindIndexBuffer(cb, static_cast<VkBuffer>(index_buffer_), 0U, VK_INDEX_TYPE_UINT32);
        if (world_indices > 0U) {
            vkCmdDrawIndexed(cb, static_cast<std::uint32_t>(world_indices), 1U, 0U, 0, 0U);
        }
        if (ov_indices > 0U && overlay_pipeline_ != nullptr) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS,
                              static_cast<VkPipeline>(overlay_pipeline_));
            const std::array<float, 16> ident{{
                1.0F, 0.0F, 0.0F, 0.0F,
                0.0F, 1.0F, 0.0F, 0.0F,
                0.0F, 0.0F, 1.0F, 0.0F,
                0.0F, 0.0F, 0.0F, 1.0F}};
            struct push_data ov_pc{ident, 0};
            vkCmdPushConstants(cb, static_cast<VkPipelineLayout>(pipeline_layout_),
                               VK_SHADER_STAGE_VERTEX_BIT, 0U, sizeof(ov_pc), &ov_pc);
            vkCmdDrawIndexed(cb, static_cast<std::uint32_t>(ov_indices), 1U,
                             static_cast<std::uint32_t>(world_indices), 0, 0U);
        }
    }
    vkCmdEndRenderPass(cb);
    (void)vkEndCommandBuffer(cb);

    const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.waitSemaphoreCount = 1U;
    si.pWaitSemaphores = &sem_acq;
    si.pWaitDstStageMask = &wait_stage;
    si.commandBufferCount = 1U;
    si.pCommandBuffers = &cb;
    si.signalSemaphoreCount = 1U;
    si.pSignalSemaphores = &sem_done;
    if (vkQueueSubmit(static_cast<VkQueue>(graphics_queue_), 1U, &si, fence) == VK_SUCCESS) {
        VkPresentInfoKHR pi{};
        pi.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        pi.waitSemaphoreCount = 1U;
        pi.pWaitSemaphores = &sem_done;
        pi.swapchainCount = 1U;
        pi.pSwapchains = &sc;
        pi.pImageIndices = &img_index;
        const VkResult pres_res =
            vkQueuePresentKHR(static_cast<VkQueue>(graphics_queue_), &pi);
        if (pres_res == VK_ERROR_OUT_OF_DATE_KHR || pres_res == VK_SUBOPTIMAL_KHR ||
            acq_res == VK_SUBOPTIMAL_KHR) {
            (void)recreate_swapchain(static_cast<std::uint32_t>(width),
                                     static_cast<std::uint32_t>(height));
        }
    }
#else
    (void)cam;
    (void)total_verts;
    (void)world_indices;
    (void)ov_indices;
#endif
}

void vulkan_render_backend::shutdown() noexcept {
#ifdef MC125_HAVE_VULKAN
    destroy_swapchain();
    if (device_ != nullptr) {
        const auto dev = static_cast<VkDevice>(device_);
        if (vert_shader_ != nullptr) {
            vkDestroyShaderModule(dev, static_cast<VkShaderModule>(vert_shader_), nullptr);
            vert_shader_ = nullptr;
        }
        if (frag_shader_ != nullptr) {
            vkDestroyShaderModule(dev, static_cast<VkShaderModule>(frag_shader_), nullptr);
            frag_shader_ = nullptr;
        }
        vkDestroyDevice(dev, nullptr);
        device_ = nullptr;
    }
    if (instance_ != nullptr) {
        vkDestroyInstance(static_cast<VkInstance>(instance_), nullptr);
        instance_ = nullptr;
    }
    cached_terrain_image_ = {};
    surface_ = nullptr;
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

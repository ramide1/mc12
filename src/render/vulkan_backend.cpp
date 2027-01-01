#include "mc125/render/vulkan_backend.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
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

#if defined(MC125_HAVE_VULKAN) && defined(MC125_HAVE_VULKAN_SPIRV)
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

    VkAttachmentDescription color_att{};
    color_att.format = chosen_fmt.format;
    color_att.samples = VK_SAMPLE_COUNT_1_BIT;
    color_att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color_att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color_att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color_att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color_att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    color_att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference color_ref{};
    color_ref.attachment = 0U;
    color_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1U;
    subpass.pColorAttachments = &color_ref;

    VkRenderPassCreateInfo rpci{};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = 1U;
    rpci.pAttachments = &color_att;
    rpci.subpassCount = 1U;
    rpci.pSubpasses = &subpass;

    VkRenderPass rp = VK_NULL_HANDLE;
    if (vkCreateRenderPass(dev, &rpci, nullptr, &rp) != VK_SUCCESS) {
        destroy_swapchain();
        return false;
    }
    render_pass_ = rp;

    for (void* view_ptr : swapchain_image_views_) {
        const auto view = static_cast<VkImageView>(view_ptr);
        VkFramebufferCreateInfo fbci{};
        fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbci.renderPass = rp;
        fbci.attachmentCount = 1U;
        fbci.pAttachments = &view;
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
        VkPushConstantRange pcr{};
        pcr.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pcr.offset = 0U;
        pcr.size = 68U;  // mat4 mvp (64) + int has_tex (4)

        VkPipelineLayoutCreateInfo plci{};
        plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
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
        gpci.pMultisampleState = &ms;
        gpci.pColorBlendState = &cbs;
        gpci.layout = pl;
        gpci.renderPass = rp;
        gpci.subpass = 0U;

        VkPipeline pipe = VK_NULL_HANDLE;
        if (vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1U, &gpci, nullptr, &pipe) == VK_SUCCESS) {
            pipeline_ = pipe;
        }
    }
    return true;
#else
    (void)vk_surface_handle;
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
    if (pipeline_ != nullptr) {
        vkDestroyPipeline(dev, static_cast<VkPipeline>(pipeline_), nullptr);
        pipeline_ = nullptr;
    }
    if (pipeline_layout_ != nullptr) {
        vkDestroyPipelineLayout(dev, static_cast<VkPipelineLayout>(pipeline_layout_), nullptr);
        pipeline_layout_ = nullptr;
    }
    for (void* fb_ptr : framebuffers_) {
        vkDestroyFramebuffer(dev, static_cast<VkFramebuffer>(fb_ptr), nullptr);
    }
    framebuffers_.clear();
    if (render_pass_ != nullptr) {
        vkDestroyRenderPass(dev, static_cast<VkRenderPass>(render_pass_), nullptr);
        render_pass_ = nullptr;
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

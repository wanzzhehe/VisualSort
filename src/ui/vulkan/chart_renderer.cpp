// Off-screen Vulkan chart renderer implementation.
//
// Loads vulkan-1.dll dynamically with VK_NO_PROTOTYPES so the executable keeps
// working (via the GDI+ fallback in ChartPanel) on systems without Vulkan.
#include "ui/vulkan/chart_renderer.h"

#if defined(VISUALSORT_HAS_VULKAN) && VISUALSORT_HAS_VULKAN
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <cstdint>
#include <cstring>

#include "ui/vulkan/chart_shaders.h"

namespace vs::ui {

namespace {

constexpr VkDeviceSize kInstanceStride = 16 * sizeof(float);  // 4 x vec4
constexpr std::uint32_t kMaxInstancesPerBatch = 1u << 20;

struct ChartInstanceGpu {
    float rect[4];
    float radii[4];   // radiusTop, radiusBottom, capHeight, shape
    float color[4];
    float capColor[4];
};
static_assert(sizeof(ChartInstanceGpu) == kInstanceStride, "instance layout must match the shader");

int FindMemoryType(const VkPhysicalDeviceMemoryProperties& memoryProperties, std::uint32_t typeBits,
                   VkMemoryPropertyFlags required) {
    for (std::uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i) {
        if ((typeBits & (1u << i)) != 0 &&
            (memoryProperties.memoryTypes[i].propertyFlags & required) == required) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool IsVulkanDisabledByEnvironment() {
    wchar_t value[16] = {};
    const DWORD length = GetEnvironmentVariableW(L"VISUALSORT_VULKAN", value, 16);
    if (length == 0 || length >= 16) return false;
    return value[0] == L'0' || value[0] == L'f' || value[0] == L'F';
}

}  // namespace

struct VulkanChartRenderer::Impl {
    // ---- Dynamic loader ----------------------------------------------------
    HMODULE module_ = nullptr;
    PFN_vkGetInstanceProcAddr getInstanceProcAddr_ = nullptr;

#define VS_VK_INSTANCE_FUNCS(X)                        \
    X(PFN_vkDestroyInstance, vkDestroyInstance)        \
    X(PFN_vkEnumeratePhysicalDevices, vkEnumeratePhysicalDevices) \
    X(PFN_vkGetPhysicalDeviceProperties, vkGetPhysicalDeviceProperties) \
    X(PFN_vkGetPhysicalDeviceQueueFamilyProperties, vkGetPhysicalDeviceQueueFamilyProperties) \
    X(PFN_vkGetPhysicalDeviceFormatProperties, vkGetPhysicalDeviceFormatProperties) \
    X(PFN_vkGetPhysicalDeviceMemoryProperties, vkGetPhysicalDeviceMemoryProperties) \
    X(PFN_vkGetDeviceProcAddr, vkGetDeviceProcAddr)    \
    X(PFN_vkCreateDevice, vkCreateDevice)              \
    X(PFN_vkCreateInstance, vkCreateInstance)

#define VS_VK_DEVICE_FUNCS(X)                          \
    X(PFN_vkDestroyDevice, vkDestroyDevice)            \
    X(PFN_vkGetDeviceQueue, vkGetDeviceQueue)          \
    X(PFN_vkDeviceWaitIdle, vkDeviceWaitIdle)          \
    X(PFN_vkQueueSubmit, vkQueueSubmit)                \
    X(PFN_vkQueueWaitIdle, vkQueueWaitIdle)            \
    X(PFN_vkCreateCommandPool, vkCreateCommandPool)    \
    X(PFN_vkDestroyCommandPool, vkDestroyCommandPool)  \
    X(PFN_vkAllocateCommandBuffers, vkAllocateCommandBuffers) \
    X(PFN_vkResetCommandBuffer, vkResetCommandBuffer)  \
    X(PFN_vkBeginCommandBuffer, vkBeginCommandBuffer)  \
    X(PFN_vkEndCommandBuffer, vkEndCommandBuffer)      \
    X(PFN_vkCmdPipelineBarrier, vkCmdPipelineBarrier)  \
    X(PFN_vkCmdBeginRenderPass, vkCmdBeginRenderPass)  \
    X(PFN_vkCmdEndRenderPass, vkCmdEndRenderPass)      \
    X(PFN_vkCmdBindPipeline, vkCmdBindPipeline)        \
    X(PFN_vkCmdBindVertexBuffers, vkCmdBindVertexBuffers) \
    X(PFN_vkCmdPushConstants, vkCmdPushConstants)      \
    X(PFN_vkCmdSetViewport, vkCmdSetViewport)          \
    X(PFN_vkCmdSetScissor, vkCmdSetScissor)            \
    X(PFN_vkCmdDraw, vkCmdDraw)                        \
    X(PFN_vkCmdCopyImageToBuffer, vkCmdCopyImageToBuffer) \
    X(PFN_vkCreateBuffer, vkCreateBuffer)              \
    X(PFN_vkDestroyBuffer, vkDestroyBuffer)            \
    X(PFN_vkGetBufferMemoryRequirements, vkGetBufferMemoryRequirements) \
    X(PFN_vkAllocateMemory, vkAllocateMemory)          \
    X(PFN_vkFreeMemory, vkFreeMemory)                  \
    X(PFN_vkBindBufferMemory, vkBindBufferMemory)      \
    X(PFN_vkMapMemory, vkMapMemory)                    \
    X(PFN_vkUnmapMemory, vkUnmapMemory)                \
    X(PFN_vkCreateImage, vkCreateImage)                \
    X(PFN_vkDestroyImage, vkDestroyImage)              \
    X(PFN_vkGetImageMemoryRequirements, vkGetImageMemoryRequirements) \
    X(PFN_vkBindImageMemory, vkBindImageMemory)        \
    X(PFN_vkCreateImageView, vkCreateImageView)        \
    X(PFN_vkDestroyImageView, vkDestroyImageView)      \
    X(PFN_vkCreateRenderPass, vkCreateRenderPass)      \
    X(PFN_vkDestroyRenderPass, vkDestroyRenderPass)    \
    X(PFN_vkCreateFramebuffer, vkCreateFramebuffer)    \
    X(PFN_vkDestroyFramebuffer, vkDestroyFramebuffer)  \
    X(PFN_vkCreateShaderModule, vkCreateShaderModule)  \
    X(PFN_vkDestroyShaderModule, vkDestroyShaderModule) \
    X(PFN_vkCreatePipelineLayout, vkCreatePipelineLayout) \
    X(PFN_vkDestroyPipelineLayout, vkDestroyPipelineLayout) \
    X(PFN_vkCreateGraphicsPipelines, vkCreateGraphicsPipelines) \
    X(PFN_vkDestroyPipeline, vkDestroyPipeline)

#define VS_DECLARE_FN(type, name) type name = nullptr;
    VS_VK_INSTANCE_FUNCS(VS_DECLARE_FN)
    VS_VK_DEVICE_FUNCS(VS_DECLARE_FN)
#undef VS_DECLARE_FN

    // ---- Vulkan objects ----------------------------------------------------
    VkInstance instance_ = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties memoryProperties_{};
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    VkCommandPool commandPool_ = VK_NULL_HANDLE;
    VkCommandBuffer commandBuffer_ = VK_NULL_HANDLE;
    VkRenderPass renderPass_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;

    // Static instance vertex buffer (persistently mapped, grows on demand).
    VkBuffer instanceBuffer_ = VK_NULL_HANDLE;
    VkDeviceMemory instanceMemory_ = VK_NULL_HANDLE;
    ChartInstanceGpu* instanceMapped_ = nullptr;
    std::uint32_t instanceCapacity_ = 0;

    // Off-screen target resources, recreated when the panel size changes.
    int targetWidth_ = 0;
    int targetHeight_ = 0;
    VkImage image_ = VK_NULL_HANDLE;
    VkDeviceMemory imageMemory_ = VK_NULL_HANDLE;
    VkImageView imageView_ = VK_NULL_HANDLE;
    VkFramebuffer framebuffer_ = VK_NULL_HANDLE;
    VkBuffer stagingBuffer_ = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory_ = VK_NULL_HANDLE;
    void* stagingMapped_ = nullptr;
    HDC dibDc_ = nullptr;
    HBITMAP dibBitmap_ = nullptr;
    HGDIOBJ dibOldBitmap_ = nullptr;
    void* dibBits_ = nullptr;

    char adapterName_[256] = {};

    ~Impl() { Shutdown(); }

    bool LoadInstanceFunctions() {
        auto loadInstanceFn = [this](const char* name) -> PFN_vkVoidFunction {
            return getInstanceProcAddr_(instance_, name);
        };
#define VS_LOAD_INSTANCE(type, name)                                  \
    name = reinterpret_cast<type>(loadInstanceFn(#name));             \
    if (!name) return false;
        VS_VK_INSTANCE_FUNCS(VS_LOAD_INSTANCE)
#undef VS_LOAD_INSTANCE
        return true;
    }

    bool CreateInstance() {
        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.pApplicationName = "VisualSort";
        app.applicationVersion = VK_MAKE_VERSION(1, 1, 0);
        app.pEngineName = "VisualSort";
        app.engineVersion = VK_MAKE_VERSION(1, 1, 0);
        app.apiVersion = VK_API_VERSION_1_0;

        VkInstanceCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        info.pApplicationInfo = &app;
        return vkCreateInstance(&info, nullptr, &instance_) == VK_SUCCESS;
    }

    bool PickPhysicalDevice() {
        std::uint32_t count = 0;
        if (vkEnumeratePhysicalDevices(instance_, &count, nullptr) != VK_SUCCESS || count == 0) {
            return false;
        }
        std::vector<VkPhysicalDevice> devices(count);
        if (vkEnumeratePhysicalDevices(instance_, &count, devices.data()) != VK_SUCCESS) return false;

        VkPhysicalDevice chosen = VK_NULL_HANDLE;
        int chosenScore = -1;
        std::uint32_t chosenFamily = 0;
        for (VkPhysicalDevice device : devices) {
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(device, &properties);
            VkFormatProperties formatProperties{};
            vkGetPhysicalDeviceFormatProperties(device, VK_FORMAT_B8G8R8A8_UNORM, &formatProperties);
            if ((formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT) == 0) {
                continue;
            }
            std::uint32_t familyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(device, &familyCount, nullptr);
            if (familyCount == 0) continue;
            std::vector<VkQueueFamilyProperties> families(familyCount);
            vkGetPhysicalDeviceQueueFamilyProperties(device, &familyCount, families.data());
            int graphicsFamily = -1;
            for (std::uint32_t i = 0; i < familyCount; ++i) {
                if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0) {
                    graphicsFamily = static_cast<int>(i);
                    break;
                }
            }
            if (graphicsFamily < 0) continue;

            int score = 1;
            switch (properties.deviceType) {
                case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: score = 4; break;
                case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: score = 3; break;
                case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: score = 2; break;
                default: break;
            }
            // Prefer device-local memory for the render target; all real GPUs
            // expose it, but keep the check explicit.
            const VkPhysicalDeviceMemoryProperties memoryProperties = [&] {
                VkPhysicalDeviceMemoryProperties mp{};
                vkGetPhysicalDeviceMemoryProperties(device, &mp);
                return mp;
            }();
            bool hasDeviceLocal = false;
            for (std::uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i) {
                if ((memoryProperties.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0) {
                    hasDeviceLocal = true;
                    break;
                }
            }
            if (!hasDeviceLocal) score -= 2;

            if (score > chosenScore) {
                chosenScore = score;
                chosen = device;
                chosenFamily = static_cast<std::uint32_t>(graphicsFamily);
                std::memcpy(adapterName_, properties.deviceName, sizeof(adapterName_) - 1);
                adapterName_[sizeof(adapterName_) - 1] = '\0';
            }
        }
        if (!chosen) return false;
        physicalDevice_ = chosen;
        graphicsFamily_ = chosenFamily;
        vkGetPhysicalDeviceMemoryProperties(physicalDevice_, &memoryProperties_);
        return true;
    }

    std::uint32_t graphicsFamily_ = 0;

    bool CreateDevice() {
        const float priority = 1.0f;
        VkDeviceQueueCreateInfo queueInfo{};
        queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueInfo.queueFamilyIndex = graphicsFamily_;
        queueInfo.queueCount = 1;
        queueInfo.pQueuePriorities = &priority;

        VkDeviceCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        info.queueCreateInfoCount = 1;
        info.pQueueCreateInfos = &queueInfo;
        if (vkCreateDevice(physicalDevice_, &info, nullptr, &device_) != VK_SUCCESS) return false;
        // Device-level entry points become available once the device exists.
        vkGetDeviceQueue = reinterpret_cast<PFN_vkGetDeviceQueue>(
            vkGetDeviceProcAddr(device_, "vkGetDeviceQueue"));
        if (!vkGetDeviceQueue) return false;
        vkGetDeviceQueue(device_, graphicsFamily_, 0, &queue_);
        return queue_ != VK_NULL_HANDLE;
    }

    bool CreateCommandsAndPipeline() {
        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolInfo.queueFamilyIndex = graphicsFamily_;
        if (vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_) != VK_SUCCESS) return false;

        VkCommandBufferAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool = commandPool_;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = 1;
        if (vkAllocateCommandBuffers(device_, &allocInfo, &commandBuffer_) != VK_SUCCESS) return false;

        VkAttachmentDescription attachment{};
        attachment.format = VK_FORMAT_B8G8R8A8_UNORM;
        attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachment.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkAttachmentReference colorRef{};
        colorRef.attachment = 0;
        colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &colorRef;

        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo passInfo{};
        passInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        passInfo.attachmentCount = 1;
        passInfo.pAttachments = &attachment;
        passInfo.subpassCount = 1;
        passInfo.pSubpasses = &subpass;
        passInfo.dependencyCount = 1;
        passInfo.pDependencies = &dependency;
        if (vkCreateRenderPass(device_, &passInfo, nullptr, &renderPass_) != VK_SUCCESS) return false;

        auto createModule = [this](const std::uint32_t* code, std::size_t wordCount,
                                   VkShaderModule& module) {
            VkShaderModuleCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            info.codeSize = wordCount * sizeof(std::uint32_t);
            info.pCode = code;
            return vkCreateShaderModule(device_, &info, nullptr, &module) == VK_SUCCESS;
        };
        VkShaderModule vertModule = VK_NULL_HANDLE;
        VkShaderModule fragModule = VK_NULL_HANDLE;
        const bool modulesOk =
            createModule(kChartVertexSpirv, sizeof(kChartVertexSpirv) / sizeof(kChartVertexSpirv[0]),
                         vertModule) &&
            createModule(kChartFragmentSpirv,
                         sizeof(kChartFragmentSpirv) / sizeof(kChartFragmentSpirv[0]), fragModule);
        if (!modulesOk) {
            if (vertModule) vkDestroyShaderModule(device_, vertModule, nullptr);
            if (fragModule) vkDestroyShaderModule(device_, fragModule, nullptr);
            return false;
        }

        VkPushConstantRange pushRange{};
        pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pushRange.offset = 0;
        pushRange.size = 2 * sizeof(float);

        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layoutInfo.pushConstantRangeCount = 1;
        layoutInfo.pPushConstantRanges = &pushRange;
        const bool layoutOk =
            vkCreatePipelineLayout(device_, &layoutInfo, nullptr, &pipelineLayout_) == VK_SUCCESS;
        if (!layoutOk) {
            vkDestroyShaderModule(device_, vertModule, nullptr);
            vkDestroyShaderModule(device_, fragModule, nullptr);
            return false;
        }

        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertModule;
        stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragModule;
        stages[1].pName = "main";

        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = static_cast<std::uint32_t>(kInstanceStride);
        binding.inputRate = VK_VERTEX_INPUT_RATE_INSTANCE;

        VkVertexInputAttributeDescription attributes[4]{};
        for (std::uint32_t i = 0; i < 4; ++i) {
            attributes[i].location = i;
            attributes[i].binding = 0;
            attributes[i].format = VK_FORMAT_R32G32B32A32_SFLOAT;
            attributes[i].offset = i * 16;
        }

        VkPipelineVertexInputStateCreateInfo vertexInput{};
        vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = 4;
        vertexInput.pVertexAttributeDescriptions = attributes;

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
        inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.scissorCount = 1;

        VkPipelineRasterizationStateCreateInfo raster{};
        raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisample{};
        multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.blendEnable = VK_TRUE;
        blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo colorBlend{};
        colorBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlend.attachmentCount = 1;
        colorBlend.pAttachments = &blendAttachment;

        const VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamicState{};
        dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicState.dynamicStateCount = 2;
        dynamicState.pDynamicStates = dynamicStates;

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = stages;
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &raster;
        pipelineInfo.pMultisampleState = &multisample;
        pipelineInfo.pColorBlendState = &colorBlend;
        pipelineInfo.pDynamicState = &dynamicState;
        pipelineInfo.layout = pipelineLayout_;
        pipelineInfo.renderPass = renderPass_;
        pipelineInfo.subpass = 0;
        pipelineInfo.basePipelineIndex = -1;
        const VkResult result = vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr,
                                                          &pipeline_);
        vkDestroyShaderModule(device_, vertModule, nullptr);
        vkDestroyShaderModule(device_, fragModule, nullptr);
        return result == VK_SUCCESS;
    }

    bool CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties,
                      VkBuffer& buffer, VkDeviceMemory& memory) {
        VkBufferCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        info.size = size;
        info.usage = usage;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vkCreateBuffer(device_, &info, nullptr, &buffer) != VK_SUCCESS) return false;
        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(device_, buffer, &requirements);
        const int type = FindMemoryType(memoryProperties_, requirements.memoryTypeBits, properties);
        if (type < 0) {
            vkDestroyBuffer(device_, buffer, nullptr);
            buffer = VK_NULL_HANDLE;
            return false;
        }
        VkMemoryAllocateInfo alloc{};
        alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        alloc.allocationSize = requirements.size;
        alloc.memoryTypeIndex = static_cast<std::uint32_t>(type);
        if (vkAllocateMemory(device_, &alloc, nullptr, &memory) != VK_SUCCESS) {
            vkDestroyBuffer(device_, buffer, nullptr);
            buffer = VK_NULL_HANDLE;
            return false;
        }
        if (vkBindBufferMemory(device_, buffer, memory, 0) != VK_SUCCESS) {
            vkFreeMemory(device_, memory, nullptr);
            vkDestroyBuffer(device_, buffer, nullptr);
            buffer = VK_NULL_HANDLE;
            memory = VK_NULL_HANDLE;
            return false;
        }
        return true;
    }

    void ReleaseInstanceBuffer() {
        if (instanceMapped_ && instanceMemory_) {
            vkUnmapMemory(device_, instanceMemory_);
            instanceMapped_ = nullptr;
        }
        if (instanceBuffer_) {
            vkDestroyBuffer(device_, instanceBuffer_, nullptr);
            instanceBuffer_ = VK_NULL_HANDLE;
        }
        if (instanceMemory_) {
            vkFreeMemory(device_, instanceMemory_, nullptr);
            instanceMemory_ = VK_NULL_HANDLE;
        }
        instanceCapacity_ = 0;
    }

    bool EnsureInstanceBuffer(std::uint32_t count) {
        if (count == 0) return true;
        if (count <= instanceCapacity_ && instanceMapped_) return true;
        std::uint32_t capacity = instanceCapacity_ == 0 ? 1024 : instanceCapacity_;
        while (capacity < count) capacity *= 2;
        ReleaseInstanceBuffer();
        if (!CreateBuffer(static_cast<VkDeviceSize>(capacity) * kInstanceStride,
                          VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          instanceBuffer_, instanceMemory_)) {
            return false;
        }
        if (vkMapMemory(device_, instanceMemory_, 0, VK_WHOLE_SIZE, 0,
                        reinterpret_cast<void**>(&instanceMapped_)) != VK_SUCCESS) {
            instanceMapped_ = nullptr;
            ReleaseInstanceBuffer();
            return false;
        }
        instanceCapacity_ = capacity;
        return true;
    }

    void ReleaseTarget() {
        if (dibDc_) {
            if (dibOldBitmap_) SelectObject(dibDc_, dibOldBitmap_);
            if (dibBitmap_) DeleteObject(dibBitmap_);
            DeleteDC(dibDc_);
        }
        dibDc_ = nullptr;
        dibBitmap_ = nullptr;
        dibOldBitmap_ = nullptr;
        dibBits_ = nullptr;

        if (stagingMapped_ && stagingMemory_) {
            vkUnmapMemory(device_, stagingMemory_);
            stagingMapped_ = nullptr;
        }
        if (stagingBuffer_) {
            vkDestroyBuffer(device_, stagingBuffer_, nullptr);
            stagingBuffer_ = VK_NULL_HANDLE;
        }
        if (stagingMemory_) {
            vkFreeMemory(device_, stagingMemory_, nullptr);
            stagingMemory_ = VK_NULL_HANDLE;
        }
        if (framebuffer_) {
            vkDestroyFramebuffer(device_, framebuffer_, nullptr);
            framebuffer_ = VK_NULL_HANDLE;
        }
        if (imageView_) {
            vkDestroyImageView(device_, imageView_, nullptr);
            imageView_ = VK_NULL_HANDLE;
        }
        if (image_) {
            vkDestroyImage(device_, image_, nullptr);
            image_ = VK_NULL_HANDLE;
        }
        if (imageMemory_) {
            vkFreeMemory(device_, imageMemory_, nullptr);
            imageMemory_ = VK_NULL_HANDLE;
        }
        targetWidth_ = 0;
        targetHeight_ = 0;
    }

    bool EnsureTarget(int width, int height) {
        if (width <= 0 || height <= 0) return false;
        if (targetWidth_ == width && targetHeight_ == height && image_ && dibDc_) return true;
        ReleaseTarget();

        VkImageCreateInfo imageInfo{};
        imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imageInfo.imageType = VK_IMAGE_TYPE_2D;
        imageInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
        imageInfo.extent = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), 1};
        imageInfo.mipLevels = 1;
        imageInfo.arrayLayers = 1;
        imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imageInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (vkCreateImage(device_, &imageInfo, nullptr, &image_) != VK_SUCCESS) return false;

        VkMemoryRequirements imageRequirements{};
        vkGetImageMemoryRequirements(device_, image_, &imageRequirements);
        int imageType = FindMemoryType(memoryProperties_, imageRequirements.memoryTypeBits,
                                       VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (imageType < 0) {
            imageType = FindMemoryType(memoryProperties_, imageRequirements.memoryTypeBits, 0);
        }
        if (imageType < 0) {
            ReleaseTarget();
            return false;
        }
        VkMemoryAllocateInfo imageAlloc{};
        imageAlloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        imageAlloc.allocationSize = imageRequirements.size;
        imageAlloc.memoryTypeIndex = static_cast<std::uint32_t>(imageType);
        if (vkAllocateMemory(device_, &imageAlloc, nullptr, &imageMemory_) != VK_SUCCESS ||
            vkBindImageMemory(device_, image_, imageMemory_, 0) != VK_SUCCESS) {
            ReleaseTarget();
            return false;
        }

        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = image_;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = VK_FORMAT_B8G8R8A8_UNORM;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.layerCount = 1;
        if (vkCreateImageView(device_, &viewInfo, nullptr, &imageView_) != VK_SUCCESS) {
            ReleaseTarget();
            return false;
        }

        VkFramebufferCreateInfo fbInfo{};
        fbInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbInfo.renderPass = renderPass_;
        fbInfo.attachmentCount = 1;
        fbInfo.pAttachments = &imageView_;
        fbInfo.width = static_cast<std::uint32_t>(width);
        fbInfo.height = static_cast<std::uint32_t>(height);
        fbInfo.layers = 1;
        if (vkCreateFramebuffer(device_, &fbInfo, nullptr, &framebuffer_) != VK_SUCCESS) {
            ReleaseTarget();
            return false;
        }

        if (!CreateBuffer(static_cast<VkDeviceSize>(width) * static_cast<VkDeviceSize>(height) * 4,
                          VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          stagingBuffer_, stagingMemory_)) {
            ReleaseTarget();
            return false;
        }
        if (vkMapMemory(device_, stagingMemory_, 0, VK_WHOLE_SIZE, 0, &stagingMapped_) != VK_SUCCESS) {
            stagingMapped_ = nullptr;
            ReleaseTarget();
            return false;
        }

        BITMAPINFO bitmapInfo{};
        bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo.bmiHeader.biWidth = width;
        bitmapInfo.bmiHeader.biHeight = -height;  // top-down, matches the Vulkan framebuffer rows
        bitmapInfo.bmiHeader.biPlanes = 1;
        bitmapInfo.bmiHeader.biBitCount = 32;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;
        HDC screen = GetDC(nullptr);
        dibDc_ = CreateCompatibleDC(screen);
        if (screen) ReleaseDC(nullptr, screen);
        if (!dibDc_) {
            ReleaseTarget();
            return false;
        }
        dibBitmap_ = CreateDIBSection(dibDc_, &bitmapInfo, DIB_RGB_COLORS, &dibBits_, nullptr, 0);
        if (!dibBitmap_ || !dibBits_) {
            ReleaseTarget();
            return false;
        }
        dibOldBitmap_ = SelectObject(dibDc_, dibBitmap_);

        targetWidth_ = width;
        targetHeight_ = height;
        return true;
    }

    bool Init() {
        if (!IsVulkanDisabledByEnvironment()) {
            module_ = LoadLibraryW(L"vulkan-1.dll");
            if (module_) {
                getInstanceProcAddr_ = reinterpret_cast<PFN_vkGetInstanceProcAddr>(
                    reinterpret_cast<void*>(GetProcAddress(module_, "vkGetInstanceProcAddr")));
            }
        }
        if (!module_ || !getInstanceProcAddr_) return false;
        // vkCreateInstance is a global entry point resolved without an
        // instance handle; all other instance functions need the instance.
        vkCreateInstance = reinterpret_cast<PFN_vkCreateInstance>(
            getInstanceProcAddr_(VK_NULL_HANDLE, "vkCreateInstance"));
        if (!vkCreateInstance) return false;
        if (!CreateInstance()) return false;
        if (!LoadInstanceFunctions()) return false;
        if (!PickPhysicalDevice()) return false;
        if (!CreateDevice()) return false;
        if (!LoadDeviceFunctions()) return false;
        if (!CreateCommandsAndPipeline()) return false;
        return true;
    }

    // Device-level entry points need a device handle, so they are resolved in
    // a second pass after CreateDevice().
    bool LoadDeviceFunctions() {
        auto loadDeviceFn = [this](const char* name) -> PFN_vkVoidFunction {
            return vkGetDeviceProcAddr(device_, name);
        };
#define VS_LOAD_DEVICE(type, name)                                    \
    name = reinterpret_cast<type>(loadDeviceFn(#name));               \
    if (!name) return false;
        VS_VK_DEVICE_FUNCS(VS_LOAD_DEVICE)
#undef VS_LOAD_DEVICE
        return true;
    }

    bool Render(const std::vector<ChartPrimitive>& primitives, int width, int height, HDC targetDc,
                int destX, int destY) {
        if (!EnsureTarget(width, height)) return false;
        const std::uint32_t count = static_cast<std::uint32_t>(primitives.size());
        if (count > kMaxInstancesPerBatch) return false;
        if (!EnsureInstanceBuffer(count)) return false;

        for (std::uint32_t i = 0; i < count; ++i) {
            const ChartPrimitive& p = primitives[i];
            ChartInstanceGpu& gpu = instanceMapped_[i];
            gpu.rect[0] = p.x;
            gpu.rect[1] = p.y;
            gpu.rect[2] = p.width;
            gpu.rect[3] = p.height;
            gpu.radii[0] = p.radiusTop;
            gpu.radii[1] = p.radiusBottom;
            gpu.radii[2] = p.capHeight;
            gpu.radii[3] = static_cast<float>(static_cast<std::uint32_t>(p.shape));
            for (int c = 0; c < 4; ++c) {
                gpu.color[c] = p.color[c];
                gpu.capColor[c] = p.capColor[c];
            }
        }

        if (vkResetCommandBuffer(commandBuffer_, 0) != VK_SUCCESS) return false;
        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        if (vkBeginCommandBuffer(commandBuffer_, &beginInfo) != VK_SUCCESS) return false;

        VkImageMemoryBarrier toColor{};
        toColor.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toColor.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        toColor.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        toColor.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        toColor.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toColor.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toColor.image = image_;
        toColor.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        toColor.subresourceRange.levelCount = 1;
        toColor.subresourceRange.layerCount = 1;
        vkCmdPipelineBarrier(commandBuffer_, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                             VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 0, nullptr, 0, nullptr, 1,
                             &toColor);

        VkClearValue clearValue{};
        clearValue.color.float32[0] = 0.0f;
        clearValue.color.float32[1] = 0.0f;
        clearValue.color.float32[2] = 0.0f;
        clearValue.color.float32[3] = 0.0f;
        VkRenderPassBeginInfo passBegin{};
        passBegin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        passBegin.renderPass = renderPass_;
        passBegin.framebuffer = framebuffer_;
        passBegin.renderArea.extent = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)};
        passBegin.clearValueCount = 1;
        passBegin.pClearValues = &clearValue;
        vkCmdBeginRenderPass(commandBuffer_, &passBegin, VK_SUBPASS_CONTENTS_INLINE);

        VkViewport viewport{};
        viewport.width = static_cast<float>(width);
        viewport.height = static_cast<float>(height);
        viewport.maxDepth = 1.0f;
        vkCmdSetViewport(commandBuffer_, 0, 1, &viewport);
        VkRect2D scissor{};
        scissor.extent = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)};
        vkCmdSetScissor(commandBuffer_, 0, 1, &scissor);

        vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
        const float pushData[2] = {static_cast<float>(width), static_cast<float>(height)};
        vkCmdPushConstants(commandBuffer_, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0,
                           sizeof(pushData), pushData);
        const VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(commandBuffer_, 0, 1, &instanceBuffer_, &offset);
        if (count > 0) vkCmdDraw(commandBuffer_, 4, count, 0, 0);
        vkCmdEndRenderPass(commandBuffer_);

        VkImageMemoryBarrier toTransfer{};
        toTransfer.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toTransfer.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        toTransfer.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.image = image_;
        toTransfer.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        toTransfer.subresourceRange.levelCount = 1;
        toTransfer.subresourceRange.layerCount = 1;
        vkCmdPipelineBarrier(commandBuffer_, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toTransfer);

        VkBufferImageCopy region{};
        region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.imageSubresource.layerCount = 1;
        region.imageExtent = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), 1};
        vkCmdCopyImageToBuffer(commandBuffer_, image_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, stagingBuffer_,
                               1, &region);

        if (vkEndCommandBuffer(commandBuffer_) != VK_SUCCESS) return false;

        VkSubmitInfo submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &commandBuffer_;
        if (vkQueueSubmit(queue_, 1, &submit, VK_NULL_HANDLE) != VK_SUCCESS) return false;
        if (vkQueueWaitIdle(queue_) != VK_SUCCESS) return false;

        if (stagingMapped_ && dibBits_) {
            const std::size_t byteCount =
                static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
            std::memcpy(dibBits_, stagingMapped_, byteCount);
        }

        BLENDFUNCTION blend{};
        blend.BlendOp = AC_SRC_OVER;
        blend.SourceConstantAlpha = 255;
        blend.AlphaFormat = AC_SRC_ALPHA;
        if (!AlphaBlend(targetDc, destX, destY, width, height, dibDc_, 0, 0, width, height, blend)) {
            return false;
        }
        return true;
    }

    void Shutdown() {
        if (device_) {
            if (vkDeviceWaitIdle) vkDeviceWaitIdle(device_);
            ReleaseTarget();
            ReleaseInstanceBuffer();
            if (pipeline_) vkDestroyPipeline(device_, pipeline_, nullptr);
            if (pipelineLayout_) vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
            if (renderPass_) vkDestroyRenderPass(device_, renderPass_, nullptr);
            if (commandPool_) vkDestroyCommandPool(device_, commandPool_, nullptr);
            if (vkDestroyDevice) vkDestroyDevice(device_, nullptr);
        }
        pipeline_ = VK_NULL_HANDLE;
        pipelineLayout_ = VK_NULL_HANDLE;
        renderPass_ = VK_NULL_HANDLE;
        commandPool_ = VK_NULL_HANDLE;
        commandBuffer_ = VK_NULL_HANDLE;
        device_ = VK_NULL_HANDLE;
        queue_ = VK_NULL_HANDLE;
        if (instance_) vkDestroyInstance(instance_, nullptr);
        instance_ = VK_NULL_HANDLE;
        physicalDevice_ = VK_NULL_HANDLE;
        if (module_) FreeLibrary(module_);
        module_ = nullptr;
        getInstanceProcAddr_ = nullptr;
    }
};

VulkanChartRenderer::VulkanChartRenderer() = default;
VulkanChartRenderer::~VulkanChartRenderer() = default;

bool VulkanChartRenderer::Initialize() {
    if (initialized_) return available_;
    initialized_ = true;
    impl_ = std::make_unique<Impl>();
    available_ = impl_->Init();
    if (!available_) {
        impl_.reset();
        failed_ = true;
        return false;
    }
    adapterName_ = impl_->adapterName_;
    return true;
}

bool VulkanChartRenderer::Available() const {
    return available_ && impl_ != nullptr;
}

bool VulkanChartRenderer::Render(const std::vector<ChartPrimitive>& primitives, int width, int height,
                                 HDC targetDc, int destX, int destY) {
    if (!Available() || !targetDc) return false;
    if (!impl_->Render(primitives, width, height, targetDc, destX, destY)) {
        available_ = false;
        failed_ = true;
        return false;
    }
    return true;
}

}  // namespace vs::ui

#else  // !VISUALSORT_HAS_VULKAN

namespace vs::ui {

// Stub backend when the Vulkan headers were not available at build time; the
// chart panel falls back to the GDI+ primitives renderer.
struct VulkanChartRenderer::Impl {};

VulkanChartRenderer::VulkanChartRenderer() = default;
VulkanChartRenderer::~VulkanChartRenderer() = default;

bool VulkanChartRenderer::Initialize() {
    initialized_ = true;
    available_ = false;
    failed_ = true;
    return false;
}

bool VulkanChartRenderer::Available() const {
    return false;
}

bool VulkanChartRenderer::Render(const std::vector<ChartPrimitive>&, int, int, HDC, int, int) {
    return false;
}

}  // namespace vs::ui

#endif  // VISUALSORT_HAS_VULKAN

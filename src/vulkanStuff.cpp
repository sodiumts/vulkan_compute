#include "vulkanStuff.hpp"

void VulkanStuff::createCommandPool() {
    vk::CommandPoolCreateInfo poolInfo{.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer, .queueFamilyIndex = queueIndex};
    commandPool = vk::raii::CommandPool(device, poolInfo);
}

void VulkanStuff::createShadersStorageBuffers() {
    std::vector<float> nums;
    nums.resize(100);
    for (auto &num: nums) {
        num = 1;
    }

    vk::DeviceSize bufferSize = sizeof(float) * 100;

    vk::raii::Buffer stagingBuffer({});
    vk::raii::DeviceMemory stagingBufferMemory({});
    createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent, stagingBuffer, stagingBufferMemory);

    void *dataStaging = stagingBufferMemory.mapMemory(0, bufferSize);
    std::memcpy(dataStaging, nums.data(), (size_t) bufferSize);
    stagingBufferMemory.unmapMemory();


    shaderInputBuffer = nullptr;
    shaderInputMemory = nullptr;

    createBuffer(bufferSize, vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal, shaderInputBuffer, shaderInputMemory);

    copyBuffer(stagingBuffer, shaderInputBuffer, bufferSize);

    shaderOutputBuffer = nullptr;
    shaderOutputMemory = nullptr;

    createBuffer(bufferSize, vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferSrc | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal, shaderOutputBuffer, shaderOutputMemory);
    float zero = 0.0f;
    void* outMap = stagingBufferMemory.mapMemory(0, bufferSize);
    std::memcpy(outMap, &zero, bufferSize);
    stagingBufferMemory.unmapMemory();
    copyBuffer(stagingBuffer, shaderOutputBuffer, bufferSize);
}
    
void VulkanStuff::createComputeDescriptorSetLayout() {
    std::array layoutBindings{
        vk::DescriptorSetLayoutBinding(0, vk::DescriptorType::eStorageBuffer, 1, vk::ShaderStageFlagBits::eCompute, nullptr),
        vk::DescriptorSetLayoutBinding(1, vk::DescriptorType::eStorageBuffer, 1, vk::ShaderStageFlagBits::eCompute, nullptr)
    };

    vk::DescriptorSetLayoutCreateInfo layoutInfo{.bindingCount = static_cast<uint32_t>(layoutBindings.size()), .pBindings = layoutBindings.data()};
    computeDescriptorSetLayout = vk::raii::DescriptorSetLayout(device, layoutInfo);
}

void VulkanStuff::createPipeline() {
    vk::raii::ShaderModule shaderModule = createShaderModule(Utils::readFile("shaders/comp.spv"));

    vk::PipelineShaderStageCreateInfo computeShaderStageInfo{.stage = vk::ShaderStageFlagBits::eCompute, .module = shaderModule, .pName = "main"};

    vk::PipelineLayoutCreateInfo pipelineLayoutInfo{.setLayoutCount = 1, .pSetLayouts = &*computeDescriptorSetLayout};
    computePipelineLayout = vk::raii::PipelineLayout(device, pipelineLayoutInfo);
    vk::ComputePipelineCreateInfo pipelineInfo{.stage = computeShaderStageInfo, .layout = computePipelineLayout};
    computePipeline = vk::raii::Pipeline(device, nullptr, pipelineInfo);
}

void VulkanStuff::createLogicalDevice() {
    std::vector<vk::QueueFamilyProperties> queueFamilyProperties = physicalDevice.getQueueFamilyProperties();
    queueIndex= findQueueFamilies(physicalDevice);
    float queuePriority = 0.5f;
    vk::DeviceQueueCreateInfo deviceQueueCreateInfo {.queueFamilyIndex = queueIndex, .queueCount=1, .pQueuePriorities = &queuePriority};

    vk::StructureChain<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features, vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain = {
        {},
        {.dynamicRendering = true},
        {.extendedDynamicState = true}
    };
    
    vk::DeviceCreateInfo deviceCreateInfo {
        .pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &deviceQueueCreateInfo,
        .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
        .ppEnabledExtensionNames = deviceExtensions.data()
    };

    device = vk::raii::Device(physicalDevice, deviceCreateInfo);

    computeQueue = vk::raii::Queue(device, queueIndex, 0);
}
    
uint32_t VulkanStuff::findQueueFamilies(vk::raii::PhysicalDevice physicalDevice) {
    std::vector<vk::QueueFamilyProperties> familyProperties = physicalDevice.getQueueFamilyProperties();

    auto graphicsQueueFamilyProperty = 
        std::find_if(familyProperties.begin(), familyProperties.end(), [](const vk::QueueFamilyProperties& qfp) { return qfp.queueFlags & vk::QueueFlagBits::eCompute; });

    return static_cast<uint32_t>(std::distance(familyProperties.begin(), graphicsQueueFamilyProperty));
}

void VulkanStuff::pickPhysicalDevice() {
    std::vector<vk::raii::PhysicalDevice> devices = instance.enumeratePhysicalDevices();
    const auto devIter = std::ranges::find_if(
        devices,
        [&](auto const &device) {
            // check if the device supports the Vulkan 1.4 API version
            bool supportsVulkan1_3 = device.getProperties().apiVersion >= VK_API_VERSION_1_4;

            // check if any of the queue families support graphics operations
            auto queueFamilies = device.getQueueFamilyProperties();
            bool supportsGraphics =
                std::ranges::any_of(queueFamilies, [](auto const &qfp) { return !!(qfp.queueFlags & vk::QueueFlagBits::eCompute); });

            // check if all required device extensions are available
            auto availableDeviceExtensions = device.enumerateDeviceExtensionProperties();
            bool supportsAllRequiredExtensions =
                std::ranges::all_of(deviceExtensions,
                                    [&availableDeviceExtensions](auto const &requiredDeviceExtension) {
                                    return std::ranges::any_of(availableDeviceExtensions,
                                                               [requiredDeviceExtension](auto const &availableDeviceExtension) { return strcmp(availableDeviceExtension.extensionName, requiredDeviceExtension) == 0; });
                                    });

            auto features                 = device.template getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features, vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>();
            bool supportsRequiredFeatures = features.template get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
                features.template get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;

            return supportsVulkan1_3 && supportsGraphics && supportsAllRequiredExtensions && supportsRequiredFeatures;
        });
    if (devIter != devices.end()) {
        physicalDevice = *devIter;
    }
    else {
        throw std::runtime_error("failed to find a suitable GPU!");
    }
}

void VulkanStuff::initVulkanInstance() {
    constexpr vk::ApplicationInfo appInfo {
        .pApplicationName = "vulkan_compute",
        .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
        .pEngineName = "Nothing",
        .engineVersion = VK_MAKE_VERSION(1, 0, 0),
        .apiVersion = vk::ApiVersion14
    };

    std::vector<const char*> requiredLayers;
    if (enableValidationLayers) {
        requiredLayers.assign(validationLayers.begin(), validationLayers.end());
    }

    auto layerProperties = context.enumerateInstanceLayerProperties();
    if (std::ranges::any_of(requiredLayers, [&layerProperties](const auto& requiredLayer) {
        return std::ranges::none_of(layerProperties, 
                                    [requiredLayer](const auto& layerProperty) {
                                        return strcmp(layerProperty.layerName, requiredLayer) == 0;
                                    });
        
    })) {
        throw std::runtime_error("One or more layers are not supported"); 
    }

    vk::InstanceCreateInfo createInfo {
        .pApplicationInfo = &appInfo,
        .enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
        .ppEnabledLayerNames = requiredLayers.data(),
        .enabledExtensionCount = 0,
        .ppEnabledExtensionNames = nullptr
    };

    auto extensions = context.enumerateInstanceExtensionProperties();
    
    std::cout << "Available extensions: \n";
    for (const auto& ext: extensions) {
        std::cout << "\t" << ext.extensionName << "\n";
    }

    instance = vk::raii::Instance(context, createInfo);
}


const vk::raii::ShaderModule VulkanStuff::createShaderModule(const std::vector<char>& code) {
    vk::ShaderModuleCreateInfo createInfo{.codeSize = code.size() * sizeof(char), .pCode = reinterpret_cast<const uint32_t *>(code.data())};
    vk::raii::ShaderModule shaderModule{device, createInfo};

    return shaderModule;
}


void VulkanStuff::createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties, vk::raii::Buffer &buffer, vk::raii::DeviceMemory &bufferMemory) const {
    vk::BufferCreateInfo bufferInfo{};
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = vk::SharingMode::eExclusive;
    buffer = vk::raii::Buffer(device, bufferInfo);
    vk::MemoryRequirements memRequirements = buffer.getMemoryRequirements();
    vk::MemoryAllocateInfo allocInfo{};
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties);
    bufferMemory = vk::raii::DeviceMemory(device, allocInfo);
    buffer.bindMemory(bufferMemory, 0);
}

void VulkanStuff::createComputeDescriptorSets() {
    std::vector<vk::DescriptorSetLayout> layouts(1, computeDescriptorSetLayout);
    vk::DescriptorSetAllocateInfo allocInfo {.descriptorPool = *descriptorPool, .descriptorSetCount = 1, .pSetLayouts = layouts.data()};
    computeDescriptorSets.clear();
    computeDescriptorSets = device.allocateDescriptorSets(allocInfo);

    vk::DescriptorBufferInfo storageBufferCurrent(shaderInputBuffer, 0, sizeof(float) * 100);
    vk::DescriptorBufferInfo storageBufferOut(shaderOutputBuffer, 0, sizeof(float) * 100); 
    std::array descriptorWrites{
        vk::WriteDescriptorSet {.dstSet = *computeDescriptorSets[0], .dstBinding = 0, .dstArrayElement = 0, .descriptorCount = 1, .descriptorType = vk::DescriptorType::eStorageBuffer, .pImageInfo = nullptr, .pBufferInfo = &storageBufferCurrent},
        vk::WriteDescriptorSet {.dstSet = *computeDescriptorSets[0], .dstBinding = 1, .dstArrayElement = 0, .descriptorCount = 1, .descriptorType = vk::DescriptorType::eStorageBuffer, .pImageInfo = nullptr, .pBufferInfo = &storageBufferOut}
    };
    device.updateDescriptorSets(descriptorWrites, {});
}

void VulkanStuff::createCommandBuffers() {
    computeCommandBuffers.clear();
    vk::CommandBufferAllocateInfo allocInfo {
        .commandPool = *commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1
    };
    computeCommandBuffers = vk::raii::CommandBuffers(device, allocInfo);
}


uint32_t VulkanStuff::findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const {
    vk::PhysicalDeviceMemoryProperties memProperties = physicalDevice.getMemoryProperties();

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
    {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
        {
            return i;
        }
    }

    throw std::runtime_error("failed to find suitable memory type!");
}


void VulkanStuff::createDescriptorPool() {
    std::array poolSize{
        vk::DescriptorPoolSize(vk::DescriptorType::eStorageBuffer, 2)};
    vk::DescriptorPoolCreateInfo poolInfo{};
    poolInfo.flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet;
    poolInfo.maxSets = 1;
    poolInfo.poolSizeCount = poolSize.size();
    poolInfo.pPoolSizes = poolSize.data();
    descriptorPool = vk::raii::DescriptorPool(device, poolInfo);
}

vk::raii::CommandBuffer VulkanStuff::beginSingleTimeCommands() const {
    vk::CommandBufferAllocateInfo allocInfo{};
    allocInfo.commandPool = *commandPool;
    allocInfo.level = vk::CommandBufferLevel::ePrimary;
    allocInfo.commandBufferCount = 1;
    vk::raii::CommandBuffer commandBuffer = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

    vk::CommandBufferBeginInfo beginInfo{.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit};
    commandBuffer.begin(beginInfo);

    return commandBuffer;
}

void VulkanStuff::endSingleTimeCommands(const vk::raii::CommandBuffer &commandBuffer) const {
    commandBuffer.end();

    vk::SubmitInfo submitInfo{};
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &*commandBuffer;
    computeQueue.submit(submitInfo, nullptr);
    computeQueue.waitIdle();
}


void VulkanStuff::copyBuffer(const vk::raii::Buffer &srcBuffer, const vk::raii::Buffer &dstBuffer, vk::DeviceSize size) const {
    vk::raii::CommandBuffer commandCopyBuffer = beginSingleTimeCommands();
    commandCopyBuffer.copyBuffer(srcBuffer, dstBuffer, vk::BufferCopy(0, 0, size));
    endSingleTimeCommands(commandCopyBuffer);
}


void VulkanStuff::run() {
    int counter = 10;
    for (int i = 1; i <= 5; i++) {
        runOnce(i);
    }
}

void VulkanStuff::runOnce(int i) {
    std::vector<float> nums;
    nums.resize(100);
    for (auto &num: nums) {
        num = i;
    }

    const vk::DeviceSize bufferSize = sizeof(float) * 100;

    // input
    vk::raii::Buffer stagingBuffer({});
    vk::raii::DeviceMemory stagingBufferMemory({});
    createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent, stagingBuffer, stagingBufferMemory);

    void *dataStaging = stagingBufferMemory.mapMemory(0, bufferSize);
    std::memcpy(dataStaging, nums.data(), (size_t) bufferSize);
    stagingBufferMemory.unmapMemory();

    copyBuffer(stagingBuffer, shaderInputBuffer, bufferSize);

    // output buffer
    vk::raii::Buffer readBackStaging({});
    vk::raii::DeviceMemory readBackStagingMemory({});
    createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent, readBackStaging, readBackStagingMemory);
    vk::raii::CommandBuffer cmd = beginSingleTimeCommands();
    auto cmdHandle = *cmd;
    cmd.bindPipeline(vk::PipelineBindPoint::eCompute, *computePipeline);
    cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *computePipelineLayout, 0, {*computeDescriptorSets[0]}, {});


    cmd.dispatch(100, 1, 1);
    vk::BufferMemoryBarrier barrier{
        .srcAccessMask = vk::AccessFlagBits::eShaderWrite,
        .dstAccessMask = vk::AccessFlagBits::eTransferRead,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .buffer = *shaderInputBuffer, // device local storage buffer
        .offset = 0,
        .size = bufferSize
    };

    cmd.pipelineBarrier(
        vk::PipelineStageFlagBits::eComputeShader, // src stage
        vk::PipelineStageFlagBits::eTransfer,      // dst stage
        vk::DependencyFlags(),
        nullptr,
        barrier,
        nullptr
    );

    vk::BufferCopy copyRegion{0,0,bufferSize};
    cmd.copyBuffer(*shaderOutputBuffer, *readBackStaging, copyRegion);
    endSingleTimeCommands(cmd);

    void* mapped = readBackStagingMemory.mapMemory(0, bufferSize);
    float* resultFloats = reinterpret_cast<float*>(mapped);
    std::cout << "result[" << 0 << "] = " << resultFloats[0] << "\n";
    readBackStagingMemory.unmapMemory();

}

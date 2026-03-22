#pragma once

#include <vector>
#include <vulkan/vulkan_core.h>
#include <vulkan/vulkan_raii.hpp>
#include <vulkan/vulkan.hpp>
#include <iostream>

#include "utils.hpp"


#ifdef NDEBUG
constexpr bool enableValidationLayers = false;
#else
constexpr bool enableValidationLayers = true;
#endif

const std::vector<const char *> validationLayers = {
    "VK_LAYER_KHRONOS_validation"
};

class VulkanStuff {
public:
    VulkanStuff() {
        initVulkanInstance();
        pickPhysicalDevice();
        createLogicalDevice();
        createComputeDescriptorSetLayout();
        createPipeline();
        createCommandPool();
        createShadersStorageBuffers();
        createDescriptorPool();
        createComputeDescriptorSets();
        createCommandBuffers();
    }
    
    void run();
    void runOnce(int i); 
private:
    void initVulkanInstance();
    void createLogicalDevice();
    void createCommandPool();

    void createComputeDescriptorSetLayout();
    void createShadersStorageBuffers();
    void createPipeline();

    [[nodiscard]] const vk::raii::ShaderModule createShaderModule(const std::vector<char>& code); 

    void createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties, vk::raii::Buffer &buffer, vk::raii::DeviceMemory &bufferMemory) const;

    void createComputeDescriptorSets(); 
    void createCommandBuffers(); 	
    [[nodiscard]] uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const;	

    void createDescriptorPool();

    [[nodiscard]] vk::raii::CommandBuffer beginSingleTimeCommands() const;

	void endSingleTimeCommands(const vk::raii::CommandBuffer &commandBuffer) const;
    
    void copyBuffer(const vk::raii::Buffer &srcBuffer, const vk::raii::Buffer &dstBuffer, vk::DeviceSize size) const;
    
    void pickPhysicalDevice();
    uint32_t findQueueFamilies(vk::raii::PhysicalDevice physicalDevice);


    std::vector<const char*> deviceExtensions = { };
    
    vk::raii::Context context;
    vk::raii::Instance instance = nullptr;
    vk::raii::PhysicalDevice physicalDevice = nullptr;
    vk::raii::Device device = nullptr;
    vk::raii::Queue computeQueue = nullptr;

    vk::raii::DescriptorSetLayout computeDescriptorSetLayout = nullptr;
    vk::raii::PipelineLayout computePipelineLayout = nullptr;
    vk::raii::Pipeline computePipeline = nullptr;
    vk::raii::DescriptorPool descriptorPool = nullptr;
    std::vector<vk::raii::DescriptorSet> computeDescriptorSets;

    uint32_t queueIndex = ~0;
    vk::raii::Buffer shaderInputBuffer = nullptr;
    vk::raii::DeviceMemory shaderInputMemory = nullptr;
     
    vk::raii::Buffer shaderOutputBuffer = nullptr;
    vk::raii::DeviceMemory shaderOutputMemory = nullptr;


    vk::raii::CommandPool commandPool = nullptr;
	std::vector<vk::raii::CommandBuffer> commandBuffers;
	std::vector<vk::raii::CommandBuffer> computeCommandBuffers;
};

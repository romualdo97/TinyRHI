#pragma once

#include "../VulkanThirdParty.h"

// Unreal doesn't have this, instead they use GetProcAddress to load all the "base" functions
#define ENUM_VK_ENTRYPOINTS_EXPORTED(EnumMacro) \
    EnumMacro(PFN_vkGetInstanceProcAddr, vkGetInstanceProcAddr) \

// List all base Vulkan entry points used by Unreal that need to be loaded manually
// is interesting how Unreal Loads these using DLL::LoadLibrary instead of vkGetInstanceProcAddr
// the basic idea here is that base functions doesn't require a vkInstance
#define ENUM_VK_ENTRYPOINTS_BASE(EnumMacro) \
    EnumMacro(PFN_vkCreateInstance, vkCreateInstance) \
    EnumMacro(PFN_vkGetInstanceProcAddr, vkGetInstanceProcAddr) \
    EnumMacro(PFN_vkGetDeviceProcAddr, vkGetDeviceProcAddr) \
    EnumMacro(PFN_vkEnumerateInstanceExtensionProperties, vkEnumerateInstanceExtensionProperties) \
    EnumMacro(PFN_vkEnumerateInstanceLayerProperties, vkEnumerateInstanceLayerProperties)

// List all instance Vulkan entry points used by Unreal that need to be loaded manually
#define ENUM_VK_ENTRYPOINTS_INSTANCE(EnumMacro) \
    EnumMacro(PFN_vkDestroyInstance, vkDestroyInstance) \
    EnumMacro(PFN_vkEnumeratePhysicalDevices, vkEnumeratePhysicalDevices) \
    EnumMacro(PFN_vkGetPhysicalDeviceFeatures, vkGetPhysicalDeviceFeatures) \
    EnumMacro(PFN_vkGetPhysicalDeviceProperties, vkGetPhysicalDeviceProperties) \
    EnumMacro(PFN_vkGetPhysicalDeviceQueueFamilyProperties, vkGetPhysicalDeviceQueueFamilyProperties) \
    EnumMacro(PFN_vkGetPhysicalDeviceMemoryProperties, vkGetPhysicalDeviceMemoryProperties) \
    EnumMacro(PFN_vkGetPhysicalDeviceProperties2, vkGetPhysicalDeviceProperties2) \
    EnumMacro(PFN_vkGetPhysicalDeviceFeatures2, vkGetPhysicalDeviceFeatures2) \
    EnumMacro(PFN_vkCreateDevice, vkCreateDevice) \
    EnumMacro(PFN_vkDestroyDevice, vkDestroyDevice) \
    EnumMacro(PFN_vkEnumerateDeviceExtensionProperties, vkEnumerateDeviceExtensionProperties) \
    EnumMacro(PFN_vkGetDeviceQueue, vkGetDeviceQueue) \
    EnumMacro(PFN_vkQueueSubmit, vkQueueSubmit) \
    EnumMacro(PFN_vkQueueWaitIdle, vkQueueWaitIdle) \
    EnumMacro(PFN_vkDeviceWaitIdle, vkDeviceWaitIdle) \
    EnumMacro(PFN_vkAllocateMemory, vkAllocateMemory) \
    EnumMacro(PFN_vkFreeMemory, vkFreeMemory) \
    EnumMacro(PFN_vkMapMemory, vkMapMemory) \
    EnumMacro(PFN_vkUnmapMemory, vkUnmapMemory) \
    EnumMacro(PFN_vkFlushMappedMemoryRanges, vkFlushMappedMemoryRanges) \
    EnumMacro(PFN_vkInvalidateMappedMemoryRanges, vkInvalidateMappedMemoryRanges) \
    EnumMacro(PFN_vkGetDeviceMemoryCommitment, vkGetDeviceMemoryCommitment) \
    EnumMacro(PFN_vkBindBufferMemory, vkBindBufferMemory) \
    EnumMacro(PFN_vkBindImageMemory, vkBindImageMemory) \
    EnumMacro(PFN_vkCreateSwapchainKHR, vkCreateSwapchainKHR) \
    EnumMacro(PFN_vkDestroySwapchainKHR, vkDestroySwapchainKHR) \
    EnumMacro(PFN_vkGetSwapchainImagesKHR, vkGetSwapchainImagesKHR) \
    EnumMacro(PFN_vkAcquireNextImageKHR, vkAcquireNextImageKHR) \
    EnumMacro(PFN_vkQueuePresentKHR, vkQueuePresentKHR) \
    EnumMacro(PFN_vkCreateCommandPool, vkCreateCommandPool) \
    EnumMacro(PFN_vkDestroyCommandPool, vkDestroyCommandPool) \
    EnumMacro(PFN_vkResetCommandPool, vkResetCommandPool) \
    EnumMacro(PFN_vkTrimCommandPool, vkTrimCommandPool) \
    EnumMacro(PFN_vkAllocateCommandBuffers, vkAllocateCommandBuffers) \
    EnumMacro(PFN_vkFreeCommandBuffers, vkFreeCommandBuffers) \
    EnumMacro(PFN_vkBeginCommandBuffer, vkBeginCommandBuffer) \
    EnumMacro(PFN_vkEndCommandBuffer, vkEndCommandBuffer) \
    EnumMacro(PFN_vkResetCommandBuffer, vkResetCommandBuffer) \
	EnumMacro(PFN_vkCmdClearColorImage, vkCmdClearColorImage) \
    EnumMacro(PFN_vkCmdPipelineBarrier, vkCmdPipelineBarrier) \
    EnumMacro(PFN_vkCreateFence, vkCreateFence) \
    EnumMacro(PFN_vkDestroyFence, vkDestroyFence) \
    EnumMacro(PFN_vkResetFences, vkResetFences) \
    EnumMacro(PFN_vkGetFenceStatus, vkGetFenceStatus) \
    EnumMacro(PFN_vkWaitForFences, vkWaitForFences) \
    EnumMacro(PFN_vkCreateSemaphore, vkCreateSemaphore) \
    EnumMacro(PFN_vkDestroySemaphore, vkDestroySemaphore) \
    EnumMacro(PFN_vkCreateEvent, vkCreateEvent) \
    EnumMacro(PFN_vkDestroyEvent, vkDestroyEvent) \
    EnumMacro(PFN_vkGetEventStatus, vkGetEventStatus) \
    EnumMacro(PFN_vkSetEvent, vkSetEvent) \
    EnumMacro(PFN_vkResetEvent, vkResetEvent) \
    EnumMacro(PFN_vkCreateShaderModule, vkCreateShaderModule) \
    EnumMacro(PFN_vkDestroyShaderModule, vkDestroyShaderModule) \
    EnumMacro(PFN_vkCreateGraphicsPipelines, vkCreateGraphicsPipelines) \
    EnumMacro(PFN_vkDestroyPipeline, vkDestroyPipeline) \
    EnumMacro(PFN_vkCreatePipelineLayout, vkCreatePipelineLayout) \
    EnumMacro(PFN_vkDestroyPipelineLayout, vkDestroyPipelineLayout) \
    EnumMacro(PFN_vkCreateSampler, vkCreateSampler) \
    EnumMacro(PFN_vkDestroySampler, vkDestroySampler) \
    EnumMacro(PFN_vkCreateDescriptorSetLayout, vkCreateDescriptorSetLayout) \
    EnumMacro(PFN_vkDestroyDescriptorSetLayout, vkDestroyDescriptorSetLayout) \
    EnumMacro(PFN_vkCreateDescriptorPool, vkCreateDescriptorPool) \
    EnumMacro(PFN_vkDestroyDescriptorPool, vkDestroyDescriptorPool) \
    EnumMacro(PFN_vkResetDescriptorPool, vkResetDescriptorPool) \
    EnumMacro(PFN_vkAllocateDescriptorSets, vkAllocateDescriptorSets) \
    EnumMacro(PFN_vkFreeDescriptorSets, vkFreeDescriptorSets) \
    EnumMacro(PFN_vkUpdateDescriptorSets, vkUpdateDescriptorSets) \
    EnumMacro(PFN_vkCreateFramebuffer, vkCreateFramebuffer) \
    EnumMacro(PFN_vkDestroyFramebuffer, vkDestroyFramebuffer) \
    EnumMacro(PFN_vkCreateRenderPass, vkCreateRenderPass) \
    EnumMacro(PFN_vkDestroyRenderPass, vkDestroyRenderPass) \
    EnumMacro(PFN_vkCmdBeginRenderPass, vkCmdBeginRenderPass) \
    EnumMacro(PFN_vkCmdEndRenderPass, vkCmdEndRenderPass) \
    EnumMacro(PFN_vkCmdNextSubpass, vkCmdNextSubpass) \
    EnumMacro(PFN_vkCmdBindPipeline, vkCmdBindPipeline) \
    EnumMacro(PFN_vkCmdSetViewport, vkCmdSetViewport) \
    EnumMacro(PFN_vkCmdSetScissor, vkCmdSetScissor) \
    EnumMacro(PFN_vkCmdBindDescriptorSets, vkCmdBindDescriptorSets) \
    EnumMacro(PFN_vkCmdBindIndexBuffer, vkCmdBindIndexBuffer) \
    EnumMacro(PFN_vkCmdBindVertexBuffers, vkCmdBindVertexBuffers) \
    EnumMacro(PFN_vkCmdDraw, vkCmdDraw) \
    EnumMacro(PFN_vkCmdDrawIndexed, vkCmdDrawIndexed) \
    EnumMacro(PFN_vkCmdCopyBuffer, vkCmdCopyBuffer) \
    EnumMacro(PFN_vkCmdCopyImage, vkCmdCopyImage) \
    EnumMacro(PFN_vkCmdBlitImage, vkCmdBlitImage) \
    EnumMacro(PFN_vkCmdCopyBufferToImage, vkCmdCopyBufferToImage) \
    EnumMacro(PFN_vkCmdCopyImageToBuffer, vkCmdCopyImageToBuffer) \
    EnumMacro(PFN_vkCmdUpdateBuffer, vkCmdUpdateBuffer) \
    EnumMacro(PFN_vkGetBufferMemoryRequirements, vkGetBufferMemoryRequirements) \
	EnumMacro(PFN_vkGetImageMemoryRequirements, vkGetImageMemoryRequirements) \
    EnumMacro(PFN_vkCreateBuffer, vkCreateBuffer) \
    EnumMacro(PFN_vkDestroyBuffer, vkDestroyBuffer) \
    EnumMacro(PFN_vkCreateBufferView, vkCreateBufferView) \
    EnumMacro(PFN_vkDestroyBufferView, vkDestroyBufferView) \
    EnumMacro(PFN_vkCreateImage, vkCreateImage) \
    EnumMacro(PFN_vkDestroyImage, vkDestroyImage) \
    EnumMacro(PFN_vkCreateImageView, vkCreateImageView) \
    EnumMacro(PFN_vkDestroyImageView, vkDestroyImageView)

// List all surface Vulkan entry points used by Unreal that need to be loaded manually
#define ENUM_VK_ENTRYPOINTS_SURFACE_INSTANCE(EnumMacro) \
    EnumMacro(PFN_vkDestroySurfaceKHR, vkDestroySurfaceKHR) \
    EnumMacro(PFN_vkGetPhysicalDeviceSurfaceSupportKHR, vkGetPhysicalDeviceSurfaceSupportKHR) \
    EnumMacro(PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR, vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
    EnumMacro(PFN_vkGetPhysicalDeviceSurfaceFormatsKHR, vkGetPhysicalDeviceSurfaceFormatsKHR) \
    EnumMacro(PFN_vkGetPhysicalDeviceSurfacePresentModesKHR, vkGetPhysicalDeviceSurfacePresentModesKHR)

// Platform specific
#define ENUM_VK_ENTRYPOINTS_PLATFORM_INSTANCE(EnumMacro)	\
    EnumMacro(PFN_vkCreateWin32SurfaceKHR, vkCreateWin32SurfaceKHR)

#define ENUM_VK_ENTRYPOINTS_ALL(EnumMacro) \
    ENUM_VK_ENTRYPOINTS_BASE(EnumMacro) \
    ENUM_VK_ENTRYPOINTS_INSTANCE(EnumMacro) \
    ENUM_VK_ENTRYPOINTS_SURFACE_INSTANCE(EnumMacro) \
    ENUM_VK_ENTRYPOINTS_PLATFORM_INSTANCE(EnumMacro)

// Declare all Vulkan functions
#define DECLARE_VK_ENTRYPOINTS(Type, Func) extern Type Func;
namespace VulkanDynamicAPI
{
    ENUM_VK_ENTRYPOINTS_ALL(DECLARE_VK_ENTRYPOINTS);
}
// using namespace VulkanDynamicAPI;
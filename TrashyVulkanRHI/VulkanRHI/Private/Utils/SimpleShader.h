#pragma once

#include "../VulkanDevice.h"
#include "../VulkanCommandBuffer.h"
#include "HostTimer.h"
#include "Logs.h"
#include <fstream>

struct FSimpleShader // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleShader(FVulkanDevice* InDevice, const char* InFileName)
        : Device(InDevice)
        , FileName(InFileName)
        , ShaderModule(VK_NULL_HANDLE)
    {
        FScopedTimer Timer{ __FUNCTION__, InFileName };

        constexpr uint64_t MaxFilePathSize = 256;
        char ShadersDir[MaxFilePathSize] = "Assets/Shaders/";
        if (strcat_s(ShadersDir, MaxFilePathSize, InFileName) != 0)
        {
            RHI_LOG_ERROR("Failed to deduct file path for shader %s", InFileName)
            assert(false);
        }

        std::ifstream ShaderFile(ShadersDir, std::ios::ate | std::ios::binary);
        if (!ShaderFile.is_open())
        {
            RHI_LOG_ERROR("Failed to open shader file %s\n", FileName)
            assert(false);
        }

        // The advantage of starting to read at the end of the file is that we can use the read position to determine the size of the file and allocate a buffer:
        const auto FileSize = ShaderFile.tellg();
        BinaryCode = std::vector<char>(FileSize);

        // After that, we can seek back to the beginning of the file and read all of the bytes at once:
        ShaderFile.seekg(0);
        ShaderFile.read(BinaryCode.data(), FileSize);

        // And finally close the file and return the bytes:
        ShaderFile.close();

        // Create the shader module
        CreateShaderModule();
    }

    ~FSimpleShader()
    {
        VulkanRHI::vkDestroyShaderModule(Device->GetInstanceHandle(), ShaderModule, nullptr);
        ShaderModule = VK_NULL_HANDLE;
    }

    VkShaderModule GetShaderModule() const { return ShaderModule; }

private:
    void CreateShaderModule()
    {
        // The one catch is that the size of the bytecode is specified in bytes, but the bytecode pointer is a uint32_t pointer rather
        // than a char pointer. Therefore we will need to cast the pointer with reinterpret_cast as shown below.
        // When you perform a cast like this, you also need to ensure that the data satisfies the alignment requirements
        // of uint32_t. Lucky for us, the data is stored in an std::vector where the default allocator already ensures
        // that the data satisfies the worst case alignment requirements.
        VkShaderModuleCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        createInfo.codeSize = BinaryCode.size();
        createInfo.pCode = reinterpret_cast<const uint32_t*>(BinaryCode.data());
        
        if (VulkanRHI::vkCreateShaderModule(Device->GetInstanceHandle(), &createInfo, nullptr, &ShaderModule) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create shader module %s", FileName)
            assert(false);
        }
    }
    
private:
    FVulkanDevice* Device;
    const char* FileName;
    std::vector<char> BinaryCode;
    VkShaderModule ShaderModule;
};
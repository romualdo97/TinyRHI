#pragma once

#include "../VulkanDevice.h"
#include "../VulkanCommandBuffer.h"
#include "HostTimer.h"
#include "Logs.h"
#include <fstream>

#include "SimpleResource.h"
#include "SimpleDescriptorSetsManager.h"
#include "SimplePipeline.h"
#include "SimpleImage.h"
#include "../VulkanViewport.h"

/** Just an utility class to handle Acquire : Present experiments */
struct FSimpleFrameManager // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleFrameManager(FVulkanDevice* InDevice, void* WindowHandle, VkFormat InFormat, const char* InDebugName = nullptr)
        : Device(InDevice)
        , Viewport(new FVulkanViewport{ InDevice, WindowHandle, 640, 480, false, InFormat })
        , DescriptorSetsManager(new FSimpleDescriptorSetsManager{ InDevice })
        , Pipeline(new FSimplePipeline{ Device, DescriptorSetsManager, Viewport->GetSwapchainImageFormat() })
        , BackgroundMVPBuffer(new FSimpleResource{ InDevice })
        , BackgroundImage(nullptr)
        , InstancesMVPBuffer(new FSimpleResource{ InDevice })
        , QuadMesh(nullptr)
        , DebugName(InDebugName)
    {
        QuadMesh = new FSimpleMesh{ Device };
        QuadMesh->SetVertices(
            /*InVertices:*/ { 
                /*Vertex:*/{
                    /*Position:*/{ -0.5f, -0.5f },
                    /*Color:*/{ 1.0f, 0.0f, 0.0f },
                    /*TextureCoord:*/ { 0.0, 0.0 }
                },
                /*Vertex:*/{
                    /*Position:*/{ 0.5f, -0.5f },
                    /*Color:*/{ 0.0f, 1.0f, 1.0f },
                    /*TextureCoord:*/ { 1.0, 0.0 }
                },
                /*Vertex:*/{
                    /*Position:*/{ 0.5f, 0.5f },
                    /*Color:*/{ 0.0f, 1.0f, 1.0f },
                    /*TextureCoord:*/ { 1.0, 1.0 }
                },
                /*Vertex:*/{
                    /*Position:*/{ -0.5f, 0.5f },
                    /*Color:*/{ 0.0f, 0.0f, 1.0f },
                    /*TextureCoord:*/ { 0.0, 1.0 }
                }
            })
            .SetIndices({ /* Triangle0: */ 0, 1, 2, /*Triangle1:*/ 2, 3, 0 })
            .Create(); // TODO: Multi-thread support

        // Fancy and stupid, just sending more info than required (3 matrices) for playground purposes
        FSimpleMatrix BackgroundMVP[3]{};
        BackgroundMVP[2].SetScale2D(2, 2);

        // Create the Model View Projection buffer
        BackgroundMVPBuffer->SetDesiredAllocationSize(sizeof(BackgroundMVP))
            .SetUsage(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
            .SetUsedByQueues({ Device->GetGraphicsQueue() })
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
            .Create();

        BackgroundMVPBuffer->PutData(BackgroundMVP, std::size(BackgroundMVP));
        DescriptorSetsManager->UpdateBindingForBackgroundMVP(BackgroundMVPBuffer);

        BackgroundImage = new FSimpleImage{ Device, "galaxy.jpg" };
        DescriptorSetsManager->UpdateBindingForBackgroundImage(BackgroundImage);

        // The position of each instance
        FSimpleMatrix InstancesTransform[2]{};

        InstancesTransform[0].SetPosition2D(0.25 - 1, 0)
            .SetScale2D(0.5, 0.5);

        InstancesTransform[1].SetPosition2D(0.5, 0.5);

        InstancesMVPBuffer->SetDesiredAllocationSize(sizeof(InstancesTransform))
            .SetUsage(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
            .SetUsedByQueues({ Device->GetGraphicsQueue() })
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
            .Create();

        InstancesMVPBuffer->PutData(InstancesTransform, std::size(InstancesTransform));
        DescriptorSetsManager->UpdateBindingForInstanceTransforms<FSimpleMatrix, 2>(InstancesMVPBuffer);
    }

    ~FSimpleFrameManager()
    {
        delete Viewport;
        Viewport = nullptr;
        
        delete DescriptorSetsManager;
        DescriptorSetsManager = nullptr;

        delete BackgroundMVPBuffer;
        BackgroundMVPBuffer = nullptr;

        delete BackgroundImage;
        BackgroundImage = nullptr;

        delete InstancesMVPBuffer;
        InstancesMVPBuffer = nullptr;
        
        delete QuadMesh;
        QuadMesh = nullptr;

        delete Pipeline;
        Pipeline = nullptr;
    }

    void TickFrame() const
    {
        FScopedTimer Timer{ __FUNCTION__, DebugName };
        
        VulkanRHI::FSemaphore* ImageAcquiredSemaphore;
        const VkFramebuffer FrameBuffer = Viewport->AcquireCurrentFrameBuffer(Pipeline->GetRenderPass(), ImageAcquiredSemaphore);
        if (FrameBuffer == VK_NULL_HANDLE)
        {
            RHI_LOG_ERROR("Filed to acquire swap chain image")
            return;
        }

        const FVulkanCommandBufferManager* CommandBufferManager = Device->GetCommandBufferManager();
        FVulkanCmdBuffer* ActiveCommandBuffer = CommandBufferManager->GetCommandBuffer();
        const VkCommandBuffer CommandBufferHandle = ActiveCommandBuffer->GetHandle();

        // Command execution waits for ImageAcquiredSemaphore to be signaled
        ActiveCommandBuffer->AddWaitSemaphore(VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ImageAcquiredSemaphore);

        // Begin command recording
        CommandBufferManager->Init();

        // Begin render pass
        VkClearValue ClearColorValue{ VkClearColorValue{ { 0.0f, 0.65f, 1.0f  } } };
        const VkRenderPassBeginInfo RenderPassBeginInfo
        {
            VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            nullptr,
            Pipeline->GetRenderPass(),
            FrameBuffer,
            VkRect2D
            {
                VkOffset2D{ 0, 0, },
                VkExtent2D{ Viewport->GetSizeX(), Viewport->GetSizeY() }
            },
            1, &ClearColorValue
        };
        VulkanRHI::vkCmdBeginRenderPass(CommandBufferHandle, &RenderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);

        // Bind cmd buffer to the graphics pipeline
        VulkanRHI::vkCmdBindPipeline(CommandBufferHandle, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipeline->GetHandle());

        // Bind DescriptorSets into the pipeline
        VulkanRHI::vkCmdBindDescriptorSets(CommandBufferHandle, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipeline->GetLayout(), 0, 1, &DescriptorSetsManager->GetDescriptorSets(), 0, nullptr);

        // Set viewport dynamically
        const VkViewport VulkanViewport
        {
            0, 0,
            static_cast<float>(Viewport->GetSizeX()),
            static_cast<float>(Viewport->GetSizeY()),
            0, 1
        };
        VulkanRHI::vkCmdSetViewport(CommandBufferHandle, 0, 1, &VulkanViewport);

        // Set scissor dynamically        
        const VkRect2D ScissorRect
        {
            VkOffset2D{ 0, 0 },
            VkExtent2D{ Viewport->GetSizeX(), Viewport->GetSizeY() }
        };
        VulkanRHI::vkCmdSetScissor(CommandBufferHandle, 0, 1, &ScissorRect);

        // Bind vertex buffer
        constexpr VkDeviceSize Offset = 0;
        VulkanRHI::vkCmdBindVertexBuffers(CommandBufferHandle, 0, 1, &QuadMesh->GetBuffer(), &Offset);

        // Bind index buffer
        VulkanRHI::vkCmdBindIndexBuffer(CommandBufferHandle, QuadMesh->GetBuffer(), QuadMesh->GetVertexBufferSize(), VK_INDEX_TYPE_UINT16);

        // Draw a triangle!!!
        VulkanRHI::vkCmdDrawIndexed(CommandBufferHandle, 6, 3, 0, 0, 0);
        // TrashyVulkanRHI::vkCmdDraw(CommandBufferHandle, 3, 1, 0, 0);

        // End render pass
        VulkanRHI::vkCmdEndRenderPass(CommandBufferHandle);

        // End command recording and present the rendered frame
        Viewport->Present(ActiveCommandBuffer, Device->GetGraphicsQueue(), Device->GetPresentQueue(), false);
    }

    FVulkanDevice* Device;
    FVulkanViewport* Viewport;
    FSimpleDescriptorSetsManager* DescriptorSetsManager;
    FSimplePipeline* Pipeline;
    FSimpleResource* BackgroundMVPBuffer;
    FSimpleImage* BackgroundImage;
    FSimpleResource* InstancesMVPBuffer;
    FSimpleMesh* QuadMesh;
    const char* DebugName;
};

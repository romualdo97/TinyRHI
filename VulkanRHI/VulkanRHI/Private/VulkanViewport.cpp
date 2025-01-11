#include "VulkanViewport.h"

#include "VulkanCommandBuffer.h"
#include "VulkanDevice.h"
#include "VulkanSwapChain.h"
#include "../VulkanDynamicRHI.h"
#include "Utils/Logs.h"

VkImageView CreateImageView(VkDevice Device, const VkImage& Image, VkFormat Format)
{
    constexpr VkImageSubresourceRange ImageSubresourceRange
    {
        VK_IMAGE_ASPECT_COLOR_BIT,
        0, 1,
        0, 1
    };

    const VkImageViewCreateInfo ImageViewCreateInfo
    {
        VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        nullptr,
        0,
        Image,
        VK_IMAGE_VIEW_TYPE_2D,
        Format,
        { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY , VK_COMPONENT_SWIZZLE_IDENTITY  },
        ImageSubresourceRange
    };

    VkImageView ImageView;
    if (VulkanRHI::vkCreateImageView(Device, &ImageViewCreateInfo, nullptr, &ImageView) != VK_SUCCESS)
    {
        RHI_LOG_ERROR("Failed to create image view")
        assert(false);
        return VK_NULL_HANDLE;
    }

    return ImageView;
}

/** Handle frame buffers for all swapchain images */
class FSimpleViewportFrameBuffers // NOLINT(cppcoreguidelines-special-member-functions)
{
private:
    FSimpleViewportFrameBuffers(FVulkanViewport* InViewport, VkRenderPass InRenderPass)
        : Viewport(InViewport)
    {
        FScopedTimer Timer{ __FUNCTION__, "Creating Viewport Frame Buffer" };

        // Create image views
        for (const VkImageView& ImageView : Viewport->TextureViews)
        {
            VkFramebufferCreateInfo FrameBufferCreateInfo
            {
                VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
                nullptr,
                0,
                InRenderPass,
                1, &ImageView,
                Viewport->SizeX,
                Viewport->SizeY,
                1
            };
        
            VkFramebuffer Framebuffer;
            if (VulkanRHI::vkCreateFramebuffer(Viewport->Device->GetInstanceHandle(), &FrameBufferCreateInfo, nullptr, &Framebuffer) != VK_SUCCESS)
            {
                RHI_LOG_ERROR("Failed to create framebuffer")
                assert(false);
                return;
            }
        
            FrameBuffers.push_back(Framebuffer);            
        }
    }
    
    ~FSimpleViewportFrameBuffers()
    {
        for (const auto& FrameBuffer : FrameBuffers)
        {
            VulkanRHI::vkDestroyFramebuffer(Viewport->Device->GetInstanceHandle(), FrameBuffer, nullptr);
        }
    }

private:
    FVulkanViewport* Viewport;
    std::vector<VkFramebuffer> FrameBuffers;
    friend class FVulkanViewport;
};

VkFramebuffer FVulkanViewport::AcquireCurrentFrameBuffer(VkRenderPass InRenderPass, VulkanRHI::FSemaphore*& OutAcquireImageSemaphore)
{
    OutAcquireImageSemaphore = nullptr;

    if (!FrameBuffers)
    {
        FrameBuffers = new FSimpleViewportFrameBuffers{ this, InRenderPass };
    }

    if (TryAcquiringImageIndex())
    {
        OutAcquireImageSemaphore = AcquiredSemaphore;
        return FrameBuffers->FrameBuffers[AcquiredImageIndex];
    }

    return VK_NULL_HANDLE;    
}

FVulkanViewport::FVulkanViewport(
    FVulkanDevice* InDevice,
    void* InWindowHandle,
    uint32_t InSizeX,
    uint32_t InSizeY,
    bool bInIsFullscreen,
    VkFormat InPreferredPixelFormat)
    : FDeviceChild(InDevice)
    , FrameBuffers(nullptr)
    , SizeX(InSizeX)
    , SizeY(InSizeY)
    , bIsFullscreen(bInIsFullscreen)
    , PixelFormat(InPreferredPixelFormat)
    , AcquiredImageIndex(-1)
    , SwapChain(nullptr)
    , WindowHandle(InWindowHandle)
    , PresentCount(0)
    , bRenderOffscreen(false)
    , LockToVsync(1)
    , AcquiredSemaphore(nullptr)
{
    // check(IsInGameThread()); // In unreal this object is instanced from GT
    FVulkanDynamicRHI::Get().Viewports.push_back(this);

    // Make sure device Instance is created
    FVulkanDynamicRHI::Get().InitInstance();

    CreateSwapchain(nullptr);

    if (SupportsStandardSwapchain())
    {
        // Unreal allocates more than NUM_BUFFERS here because "Sometimes the minRequiredBuffers is major than NUM_BUFFERS", they allocate NUM_BUFFERS*2
        for (uint8_t Index = 0; Index < NUM_BUFFERS; ++Index)
        {
            RenderingDoneSemaphores.push_back(new VulkanRHI::FSemaphore(*Device));
            RenderingDoneSemaphores[Index]->AddRef();
        }
    }
}

FVulkanViewport::~FVulkanViewport()
{
    if (SupportsStandardSwapchain())
    {
        for (VulkanRHI::FSemaphore* Semaphore : RenderingDoneSemaphores)
        {
            Semaphore->Release();

            // TODO: Consider when multi-thread
            // FIXME: race condition on TransitionAndLayoutManager, could this be called from RT while RHIT is active?
            // Device->NotifyDeletedImage(BackBufferImages[Index], true);
            // BackBufferImages[Index] = VK_NULL_HANDLE;
        }

        BackBufferImages.clear();

        for (const VkImageView& ImageView : TextureViews)
        {
            VulkanRHI::vkDestroyImageView(Device->GetInstanceHandle(), ImageView, nullptr);
        }
        TextureViews.clear();

        delete FrameBuffers;
        FrameBuffers = nullptr;
        
        SwapChain->Destroy(nullptr);
        delete SwapChain;
        SwapChain = nullptr;
    }

    // Remove this viewport from DynamicRHI
    const FVulkanViewport* ViewportToRemove = this;
    const auto it = std::find(
        FVulkanDynamicRHI::Get().Viewports.begin(),
        FVulkanDynamicRHI::Get().Viewports.end(), 
            ViewportToRemove);
    if (it != FVulkanDynamicRHI::Get().Viewports.end())
    { 
        FVulkanDynamicRHI::Get().Viewports.erase(it); 
    }
}

bool FVulkanViewport::Present(FVulkanCmdBuffer* CmdBuffer, FVulkanQueue* Queue, FVulkanQueue* PresentQueue, bool bLockToVsync)
{
    // FPlatformAtomics::AtomicStore(&LockToVsync, bLockToVsync ? 1 : 0); // TODO: Multi-thread
    // bool bFailedToDelayAcquireBackbuffer = false;

    // Transition back buffer to presentable and submit that command
    // check(CmdBuffer->IsOutsideRenderPass());

    CmdBuffer->End(); // End recording commands
    assert(Device->GetCommandBufferManager()->GetCommandBuffer() == CmdBuffer); // Present() is submitting something else than the active command buffer
    if (SupportsStandardSwapchain())
    {
        // Submit the recorded commands
        VulkanRHI::FSemaphore* SignalSemaphore = AcquiredImageIndex >= 0 ? RenderingDoneSemaphores[AcquiredImageIndex] : nullptr;
        VkSemaphore SignalSemaphoreHandle = SignalSemaphore->GetHandle();
        Device->GetCommandBufferManager()->SubmitCommandBuffer(1, &SignalSemaphoreHandle);
        
        if (SwapChain->Present(Device->GetGraphicsQueue(), Device->GetPresentQueue(), SignalSemaphore) != FVulkanSwapChain::EStatus::Healthy)
        {
            // If present fail, lets try to recreate
            RecreateSwapchain(WindowHandle);
            // Device->WaitUntilIdle();
            return false;
        }
    }

    AcquiredImageIndex = -1;
    ++PresentCount;

    // TODO: Handle multiple frames in flight
    // Block the thread as we have only a single cmd buffer, and will start recording render commands
    // using this same buffer, note that unreal here uses a secondary cmd buffer named UploadBuffer
    Device->WaitUntilIdle();
    Device->GetCommandBufferManager()->RefreshFenceStatus(nullptr);

    return true;
}

void FVulkanViewport::CreateSwapchain(FVulkanSwapChainRecreateInfo* RecreateInfo)
{
    if (SupportsStandardSwapchain())
    {
        uint32_t DesiredNumBackBuffers = NUM_BUFFERS;

        std::vector<VkImage> Images;
        SwapChain = new FVulkanSwapChain(
            FVulkanDynamicRHI::Get().Instance, *Device, WindowHandle,
            PixelFormat, SizeX, SizeY, bIsFullscreen,
            &DesiredNumBackBuffers,
            Images,
            LockToVsync,
            RecreateInfo
        );

        if (Images.size() < NUM_BUFFERS)
        {
            RHI_LOG_ERROR("We wanted at least %i images, actual Num: %i", NUM_BUFFERS, static_cast<uint32_t>(Images.size()))
            assert(false);
        }

        BackBufferImages = std::move(Images);

        const FVulkanCommandBufferManager* CommandBufferManager = Device->GetCommandBufferManager();
        const FVulkanCmdBuffer* CommandBuffer = CommandBufferManager->GetCommandBuffer();
        
        CommandBufferManager->RefreshFenceStatus(nullptr); // Done to handle re-create

        CommandBufferManager->Init(); // cmd begin recording commands into buffer
        
        for (const VkImage& Image : BackBufferImages)
        {
            // Create image views
            TextureViews.push_back(CreateImageView(Device->GetInstanceHandle(), Image, PixelFormat));
            
            // Cmd: Transition image layout from undefined to transfer dst
            constexpr VkImageSubresourceRange ImageSubresourceRange
            {
                VK_IMAGE_ASPECT_COLOR_BIT,
                0, 1,
                0, 1
            };
        
            const VkImageMemoryBarrier BarrierFromPresentToClear
            {
                VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                nullptr,
                VK_ACCESS_MEMORY_READ_BIT,
                VK_ACCESS_MEMORY_WRITE_BIT,
                VK_IMAGE_LAYOUT_UNDEFINED,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                Device->GetPresentQueue()->GetFamilyIndex(),
                Device->GetPresentQueue()->GetFamilyIndex(),
                Image,
                ImageSubresourceRange        
            };
            VulkanRHI::vkCmdPipelineBarrier(
                CommandBuffer->GetHandle(),
                VK_PIPELINE_STAGE_TRANSFER_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT,
                0,
                0,
                nullptr,
                0,
                nullptr,
                1,
                &BarrierFromPresentToClear);
                
            // Cmd: Clear color
            VkClearColorValue ClearColorValue = { { 1.0f, 0.67f, 0.5f, 0.0f } };
            VulkanRHI::vkCmdClearColorImage(CommandBuffer->GetHandle(), Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &ClearColorValue, 1, &ImageSubresourceRange);
        
            // Cmd: Transition image layout from transfer dst to presentation
            const VkImageMemoryBarrier BarrierFromClearToPresent
            {
                VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                nullptr,
                VK_ACCESS_MEMORY_WRITE_BIT,
                VK_ACCESS_MEMORY_READ_BIT,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                Device->GetPresentQueue()->GetFamilyIndex(),
                Device->GetPresentQueue()->GetFamilyIndex(),
                Image,
                ImageSubresourceRange        
            };
            VulkanRHI::vkCmdPipelineBarrier(
                CommandBuffer->GetHandle(),
                VK_PIPELINE_STAGE_TRANSFER_BIT,
                VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                0,
                0,
                nullptr,
                0,
                nullptr,
                1,
                &BarrierFromClearToPresent);
        }

        CommandBufferManager->SubmitCommandBuffer();

        // TODO: Handle multiple frames in flight
        // Block the thread as we have only a single cmd buffer, and will start recording render commands
        // using this same buffer, note that unreal here uses a secondary cmd buffer named UploadBuffer
        Device->WaitUntilIdle();
        CommandBufferManager->RefreshFenceStatus(nullptr);
    }
}

void FVulkanViewport::DestroySwapchain(FVulkanSwapChainRecreateInfo* RecreateInfo)
{
    // Submit all command buffers here
    // Device->SubmitCommandsAndFlushGPU();
    Device->WaitUntilIdle();

    // Unreal does extra stuff with frame buffers TODO: Study

    // Simple framebuffer experiment, delete
    delete FrameBuffers;
    FrameBuffers = nullptr;

    if (SupportsStandardSwapchain())
    {
        BackBufferImages.clear();

        for (const VkImageView& ImageView : TextureViews)
        {
            VulkanRHI::vkDestroyImageView(Device->GetInstanceHandle(), ImageView, nullptr);
        }
        TextureViews.clear();

        // Every time a swapchain is re-created we release resource
        Device->GetDeferredDeletionQueue().ReleaseResources(true);

        SwapChain->Destroy(RecreateInfo);
        delete SwapChain;
        SwapChain = nullptr;

        Device->GetDeferredDeletionQueue().ReleaseResources(true);
    }
    
    AcquiredImageIndex = -1;
}

bool FVulkanViewport::TryAcquiringImageIndex()
{
    if (SwapChain)
    {
        const int32_t FoundIndex = SwapChain->AcquireImageIndex(&AcquiredSemaphore);
        if (FoundIndex >= 0)
        {
            AcquiredImageIndex = FoundIndex;
            return true;
        }
    }
    return false;
}

void FVulkanViewport::RecreateSwapchain(void* NewNativeWindow)
{
    // Unreal has a RecreateSwapchain() which blocks the following critical section and a RecreateSwapchainFromRT() which checks
    // check(IsRenderingThread()), we ignore both of them for now
    /** narrow-scoped section that locks access to back buffer during its recreation*/
    // FCriticalSection RecreatingSwapchain; // Class field
    // FScopeLock LockSwapchain(&RecreatingSwapchain); // TODO: Handle when multi-thread

    FVulkanSwapChainRecreateInfo RecreateInfo = { VK_NULL_HANDLE, VK_NULL_HANDLE};
    DestroySwapchain(&RecreateInfo);
    WindowHandle = NewNativeWindow;
    CreateSwapchain(&RecreateInfo);
    assert(RecreateInfo.Surface == VK_NULL_HANDLE);
    assert(RecreateInfo.SwapChain == VK_NULL_HANDLE);
}

void FVulkanViewport::Resize(uint32_t InSizeX, uint32_t InSizeY, bool bInIsFullscreen, VkFormat InPreferredPixelFormat)
{
    SizeX = InSizeX;
    SizeY = InSizeY;
    bIsFullscreen = bInIsFullscreen;
    PixelFormat = InPreferredPixelFormat;

    RecreateSwapchain(WindowHandle);
}

bool FVulkanViewport::SupportsStandardSwapchain() const
{
    return !bRenderOffscreen; // && !FVulkanDynamicRHI::Get().bIsStandaloneStereoDevice;
}

FVulkanViewport* FVulkanDynamicRHI::RHICreateViewport(
    void* WindowHandle, uint32_t SizeX, uint32_t SizeY,
    bool bIsFullscreen, VkFormat PreferredPixelFormat)
{
    // check(IsInGameThread());
    return new FVulkanViewport{ Device, WindowHandle, SizeX, SizeY, bIsFullscreen, PreferredPixelFormat };
}

void FVulkanDynamicRHI::RHIResizeViewport(FVulkanViewport* Viewport, uint32_t SizeX, uint32_t SizeY, bool bIsFullscreen)
{
    // check(IsInGameThread());

    Viewport = Viewports[0];
    assert(Viewport);
    if (Viewport->GetSizeX() != SizeX || Viewport->GetSizeY() != SizeY)
    {
        // TODO: Don't hardcore the preferred format, make sure that render pass is recreated to this format
        Viewport->Resize(SizeX, SizeY, bIsFullscreen, VK_FORMAT_R8G8B8A8_SRGB);
    }
}
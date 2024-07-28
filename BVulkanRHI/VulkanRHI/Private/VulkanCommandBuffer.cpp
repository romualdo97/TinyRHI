#include "VulkanCommandBuffer.h"
#include "VulkanDevice.h"
#include <cassert>
#include <iostream>

FVulkanCmdBuffer::FVulkanCmdBuffer(FVulkanDevice* InDevice, FVulkanCommandBufferPool* InCommandBufferPool, bool bInIsUploadOnly)
    : State(EState::NotAllocated)
    , Device(InDevice)
    , CommandBufferHandle(VK_NULL_HANDLE)
    , CommandBufferPool(InCommandBufferPool)
    , Fence(nullptr)
{
    {
        // FScopeLock ScopeLock(CommandBufferPool->GetCS()); // TODO: When multi-thread, protect access to the Pool, as multiple threads allocating from same pool is undefined behavior 
        AllocMemory();
    }

    // TODO: This fence allows host to wait for CommandBuffer completion
    Fence = Device->GetFenceManager().AllocateFence();
}

FVulkanCmdBuffer::~FVulkanCmdBuffer()
{
    VulkanRHI::FFenceManager& FenceManager = Device->GetFenceManager();
    if (State == EState::Submitted)
    {
        // Wait 33ms
        constexpr uint64_t WaitForCmdBufferInNanoSeconds = 33LL * 1000LL * 1000LL;
        FenceManager.WaitAndReleaseFence(Fence, WaitForCmdBufferInNanoSeconds);
    }
    else
    {
        // Just free the fence, CmdBuffer was not submitted
        FenceManager.ReleaseFence(Fence);
    }
    
    if (IsAllocated())
    {
        FreeMemory();
    }
}

void FVulkanCmdBuffer::AllocMemory()
{
    // Assumes we are inside a lock for the pool
    assert(State == EState::NotAllocated);

    const VkCommandBufferAllocateInfo AllocateBufferInfo
    {
        VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        nullptr,
        CommandBufferPool->GetHandle(),
        VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        1        
    };
    VulkanRHI::vkAllocateCommandBuffers(Device->GetInstanceHandle(), &AllocateBufferInfo, &CommandBufferHandle);

    State = EState::ReadyForBegin;
}

void FVulkanCmdBuffer::FreeMemory()
{
    assert(State != EState::NotAllocated);
    assert(CommandBufferHandle != VK_NULL_HANDLE);

    VulkanRHI::vkFreeCommandBuffers(Device->GetInstanceHandle(), CommandBufferPool->GetHandle(), 1, &CommandBufferHandle);
    CommandBufferHandle = VK_NULL_HANDLE;
    
    State = EState::NotAllocated;
}

void FVulkanCmdBuffer::Begin()
{
    {
        // FScopeLock ScopeLock(CommandBufferPool->GetCS()); TODO: Handle reset multi-threaded access when necessary
        if (State == EState::NeedReset)
        {
            // VK_COMMAND_BUFFER_RESET_RELEASE_RESOURCES_BIT specifies that most or all memory resources currently
            // owned by the command buffer should be returned to the parent command pool. If this flag is not set,
            // then the command buffer may hold onto memory resources and reuse them when recording commands.
            // commandBuffer is moved to the initial state.
            VulkanRHI::vkResetCommandBuffer(CommandBufferHandle, VK_COMMAND_BUFFER_RESET_RELEASE_RESOURCES_BIT);
        }
        else
        {
            if (State != EState::ReadyForBegin)
            {
                std::cerr << "Can't Begin as we're NOT ready! CmdBuffer 0x" << std::hex << CommandBufferHandle << std::dec << " State=" << static_cast<uint32_t>(State) << std::endl;
            }
            assert(State == EState::ReadyForBegin);
        }
        State = EState::IsInsideBegin;
    }

    // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkCommandBufferUsageFlagBits.html
    VkCommandBufferBeginInfo BeginInfo
    {
        VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        nullptr,
        0,
        nullptr
    };
    
    // Specifies that each recording of the command buffer will only be submitted once,
    // and the command buffer will be reset and recorded again between each submission.
    BeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    VulkanRHI::vkBeginCommandBuffer(CommandBufferHandle, &BeginInfo);
}

void FVulkanCmdBuffer::End()
{
    assert(IsOutsideRenderPass());
    VulkanRHI::vkEndCommandBuffer(CommandBufferHandle);
    State = EState::HasEnded;
}

void FVulkanCmdBuffer::MarkSemaphoresAsSubmitted()
{
    WaitFlags.clear();
    // Move to pending delete list
    SubmittedWaitSemaphores = WaitSemaphores;
    WaitSemaphores.clear();
}

void FVulkanCmdBuffer::AddWaitSemaphore(VkPipelineStageFlags InWaitFlags, const std::vector<VulkanRHI::FSemaphore*>& InWaitSemaphores)
{
    // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkPipelineStageFlagBits.html
    // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkSubmitInfo.html
    for (VulkanRHI::FSemaphore* Semaphore : InWaitSemaphores)
    {
        WaitFlags.push_back(InWaitFlags);
        Semaphore->AddRef();

        // Check that semaphore is not already added
        const uint64_t OccurrencesCount = std::count(WaitSemaphores.begin(), WaitSemaphores.end(), Semaphore); 
        assert(OccurrencesCount == 0);

        WaitSemaphores.push_back(Semaphore);
    }
}

void FVulkanCmdBuffer::AddWaitSemaphore(VkPipelineStageFlags InWaitFlags, VulkanRHI::FSemaphore* InWaitSemaphores)
{
    AddWaitSemaphore(InWaitFlags, std::vector<VulkanRHI::FSemaphore*>{ InWaitSemaphores });
}

void FVulkanCmdBuffer::RefreshFenceStatus()
{
    if (State == EState::Submitted)
    {
        VulkanRHI::FFenceManager* FenceManager = Fence->GetOwner();
        if (FenceManager->IsFenceSignaled(Fence))
        {
            for (VulkanRHI::FSemaphore* Semaphore : SubmittedWaitSemaphores)
            {
                Semaphore->Release();
            }
            SubmittedWaitSemaphores.clear();

            FenceManager->ResetFence(Fence);

            // Change state at the end to be safe
            State = EState::NeedReset;
        }
    }
    else
    {
        assert(!Fence->IsSignaled());
    }
}

FVulkanCommandBufferPool::FVulkanCommandBufferPool(FVulkanDevice* InDevice, FVulkanCommandBufferManager& InMgr)
    : Handle(VK_NULL_HANDLE)
    , Device(InDevice)
    , Mgr(InMgr)
{}

FVulkanCommandBufferPool::~FVulkanCommandBufferPool()
{
    for (const FVulkanCmdBuffer* Cmd : CmdBuffers)
    {
        delete Cmd;
    }

    for (const FVulkanCmdBuffer* Cmd : FreeCmdBuffers)
    {
        delete Cmd;
    }

    VulkanRHI::vkDestroyCommandPool(Device->GetInstanceHandle(), Handle, nullptr);
    Handle = VK_NULL_HANDLE;
}

void FVulkanCommandBufferPool::RefreshFenceStatus(const FVulkanCmdBuffer* SkipCmdBuffer) const
{
    // FScopeLock ScopeLock(&CS); TODO: Multi-thread
    for (FVulkanCmdBuffer* CmdBuffer : CmdBuffers)
    {
        if (CmdBuffer != SkipCmdBuffer)
        {
            CmdBuffer->RefreshFenceStatus();
        }
    }
}

FVulkanCmdBuffer* FVulkanCommandBufferPool::Create(bool bIsUploadOnly)
{
    // Assumes we are inside a lock for the pool TODO: Consider when handling multi-thread
    while (!FreeCmdBuffers.empty())
    {
        FVulkanCmdBuffer* CmdBuffer = FreeCmdBuffers[FreeCmdBuffers.size() - 1];

        // TODO: Study what is an "upload only" buffer and uncomment this, ignore for now and return first free available
        // if (CmdBuffer->bIsUploadOnly == bIsUploadOnly)
        // {}

        // Move CmdBuffer from the Free to NotFree list
        FreeCmdBuffers.pop_back();
        CmdBuffer->AllocMemory();
        CmdBuffers.push_back(CmdBuffer);
        return CmdBuffer;
    }

    auto* CmdBuffer = new FVulkanCmdBuffer{ Device, this, bIsUploadOnly };
    CmdBuffers.push_back(CmdBuffer);
    assert(CmdBuffer != nullptr);
    return CmdBuffer;
}

void FVulkanCommandBufferPool::Create(uint32_t QueueFamilyIndex)
{
    // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkCommandPoolCreateFlagBits.html
    // https://github.com/KhronosGroup/Vulkan-Guide/blob/main/chapters/protected.adoc
    // https://registry.khronos.org/vulkan/specs/1.3-extensions/html/vkspec.html#memory-protected-memory
    const VkCommandPoolCreateInfo CreateInfo
    {
        VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        nullptr,
        VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        QueueFamilyIndex
    };
    VulkanRHI::vkCreateCommandPool(Device->GetInstanceHandle(), &CreateInfo, nullptr, &Handle);
}

FVulkanCommandBufferManager::FVulkanCommandBufferManager(FVulkanDevice* InDevice, FVulkanQueue* InQueue)
    : Device(InDevice)
    , Pool(InDevice, *this)
    , Queue(InQueue)
    , CommandBuffer(nullptr)
{
    assert(Device);

    // Create the backing VkCommandPool object
    Pool.Create(InQueue->GetFamilyIndex());

    // Alloc a command buffer
    CommandBuffer = Pool.Create(false);
}

void FVulkanCommandBufferManager::Init() const
{
    CommandBuffer->Begin();
}

void FVulkanCommandBufferManager::WaitForCmdBuffer(FVulkanCmdBuffer* CmdBuffer, uint64_t TimeInSecondsToWait) const
{
    // FScopeLock ScopeLock(&Pool.CS); TODO: Multi-thread
    assert(CmdBuffer->IsSubmitted());
    const bool bSuccess = Device->GetFenceManager().WaitForFence(CmdBuffer->Fence, TimeInSecondsToWait * 1000000000);
    assert(bSuccess);
    CmdBuffer->RefreshFenceStatus(); 
}

FVulkanCmdBuffer* FVulkanCommandBufferManager::GetCommandBuffer() const
{
    return CommandBuffer;
}

void FVulkanCommandBufferManager::SubmitCommandBuffer(uint32_t NumSignalSemaphores /*= 0*/, VkSemaphore* SignalSemaphores /*= nullptr*/) const
{
    if (!CommandBuffer->IsSubmitted() && CommandBuffer->HasBegun())
    {
        CommandBuffer->End();
    }

    Queue->Submit(CommandBuffer, NumSignalSemaphores, SignalSemaphores);
}

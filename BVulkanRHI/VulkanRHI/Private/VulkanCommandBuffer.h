#pragma once
#include "VulkanCommandsDirect.h"
#include "VulkanQueue.h"

namespace VulkanRHI
{
    class FSemaphore;
    class FFence;
}

class FVulkanDevice;

class FVulkanCmdBuffer  // NOLINT(cppcoreguidelines-special-member-functions)
{
    friend class FVulkanCommandBufferManager;
    friend class FVulkanCommandBufferPool;
    friend class FVulkanQueue;

protected:
    FVulkanCmdBuffer(FVulkanDevice* InDevice, FVulkanCommandBufferPool* InCommandBufferPool, bool bInIsUploadOnly);
    ~FVulkanCmdBuffer();

public:
    void AllocMemory();
    void FreeMemory();

    void Begin(); // Begin recording
    void End(); // End recording
    
    void MarkSemaphoresAsSubmitted(); // Mark waited semaphores as ready per destruction
    void AddWaitSemaphore(VkPipelineStageFlags InWaitFlags, const std::vector<VulkanRHI::FSemaphore*>& InWaitSemaphores); // Waits passed semaphores at given pipeline stage
    void AddWaitSemaphore(VkPipelineStageFlags InWaitFlags, VulkanRHI::FSemaphore* InWaitSemaphores); // Waits passed semaphore at given pipeline stage

    void RefreshFenceStatus(); // Refresh fence status and mark semaphores for destruction if fence was already signaled
    
    FVulkanCommandBufferPool* GetOwner() const { return CommandBufferPool; }
    FVulkanDevice* GetDevice() const { return Device; }
    VkCommandBuffer GetHandle() const { return CommandBufferHandle; }

    bool IsInsideRenderPass() const { return State == EState::IsInsideRenderPass; }
    bool IsOutsideRenderPass() const { return State == EState::IsInsideBegin; }
    bool HasBegun() const { return State == EState::IsInsideBegin || State == EState::IsInsideRenderPass; }
    bool HasEnded() const { return State == EState::HasEnded; }
    bool IsSubmitted() const { return State == EState::Submitted; }
    bool IsAllocated() const { return State != EState::NotAllocated; }

private:
    enum class EState : uint8_t
    {
        ReadyForBegin, // Ready for begin recording commands
        IsInsideBegin, // Is recording commands
        IsInsideRenderPass,
        HasEnded, // Has ended recording commands
        Submitted, // Command buffer was submitted into a queue
        NotAllocated, // Command buffer not yet allocated
        NeedReset
    };

    EState State;
    FVulkanDevice* Device;
    VkCommandBuffer CommandBufferHandle;
    FVulkanCommandBufferPool* CommandBufferPool;

    std::vector<VkPipelineStageFlags> WaitFlags;
    std::vector<VulkanRHI::FSemaphore*> WaitSemaphores;
    std::vector<VulkanRHI::FSemaphore*> SubmittedWaitSemaphores; // Delete pending list

    // Do not cache this pointer as it might change depending on VULKAN_REUSE_FENCES
    VulkanRHI::FFence* Fence;
};

class FVulkanCommandBufferPool  // NOLINT(cppcoreguidelines-special-member-functions)
{
    friend class FVulkanCommandBufferManager;

public:
    FVulkanCommandBufferPool(FVulkanDevice* InDevice, FVulkanCommandBufferManager& InMgr);
    ~FVulkanCommandBufferPool();
    
    void RefreshFenceStatus(const FVulkanCmdBuffer* SkipCmdBuffer = nullptr) const;

    VkCommandPool GetHandle() const { return Handle; } 

private:
    FVulkanCmdBuffer* Create(bool bIsUploadOnly); // Creates a cmd buffer
    void Create(uint32_t QueueFamilyIndex); // Creates the actual cmd pool
    
private:
    VkCommandPool Handle;

    std::vector<FVulkanCmdBuffer*> CmdBuffers;
    std::vector<FVulkanCmdBuffer*> FreeCmdBuffers;

    // FCriticalSection CS; // TODO: Handle when supporting multi-thread
    FVulkanDevice* Device;

    FVulkanCommandBufferManager& Mgr;
};

/**
 * Manages the graphics buffer
 */
class FVulkanCommandBufferManager // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FVulkanCommandBufferManager(FVulkanDevice* InDevice, FVulkanQueue* InQueue);
    ~FVulkanCommandBufferManager() = default;

    void Init() const;
    
    void WaitForCmdBuffer(FVulkanCmdBuffer* CmdBuffer, uint64_t TimeInSecondsToWait = 10) const;

    // TODO: Mimic unreal here, they have an Upload and Active Commands buffer
    FVulkanCmdBuffer* GetCommandBuffer() const;
    void SubmitCommandBuffer(uint32_t NumSignalSemaphores = 0, VkSemaphore* SignalSemaphores = nullptr) const;

    void RefreshFenceStatus(const FVulkanCmdBuffer* SkipCmdBuffer) const { Pool.RefreshFenceStatus(SkipCmdBuffer); }
    VkCommandPool GetHandle() const { return Pool.GetHandle(); }

private:
    FVulkanDevice* Device;
    FVulkanCommandBufferPool Pool;
    FVulkanQueue* Queue;

    // TODO: Mimic unreal here, they have an Upload and Active Commands buffer
    FVulkanCmdBuffer* CommandBuffer;
};

#pragma once
#include "VulkanCommandsDirect.h"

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
    void Begin();
    void End();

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

    FVulkanDevice* Device;
    VkCommandBuffer CommandBufferHandle;
    FVulkanCommandBufferPool* CommandBufferPool;
    EState State;
};

class FVulkanCommandBufferPool  // NOLINT(cppcoreguidelines-special-member-functions)
{
    friend class FVulkanCommandBufferManager;

public:
    FVulkanCommandBufferPool(FVulkanDevice* InDevice, FVulkanCommandBufferManager& InMgr);
    ~FVulkanCommandBufferPool();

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

class FVulkanCommandBufferManager
{
    
};

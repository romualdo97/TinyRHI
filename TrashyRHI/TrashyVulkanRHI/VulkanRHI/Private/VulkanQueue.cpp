#include "VulkanQueue.h"
#include "VulkanCommandsDirect.h"
#include "VulkanDevice.h"
#include "VulkanCommandBuffer.h"
#include "VulkanMemory.h"
#include <cassert>

FVulkanQueue::FVulkanQueue(FVulkanDevice* InDevice, uint32_t InFamilyIndex)
    : Queue(VK_NULL_HANDLE)
    , FamilyIndex(InFamilyIndex)
    , QueueIndex(0)
    , Device(InDevice)
{
    VulkanRHI::vkGetDeviceQueue(InDevice->GetInstanceHandle(), FamilyIndex, QueueIndex, &Queue);
}

FVulkanQueue::~FVulkanQueue()
{
    assert(Device);
}

void FVulkanQueue::Submit(FVulkanCmdBuffer* CmdBuffer, uint32_t NumSignalSemaphores, VkSemaphore* SignalSemaphores) const
{
    assert(CmdBuffer->HasEnded());

    const VulkanRHI::FFence* Fence = CmdBuffer->Fence;
    assert(!Fence->IsSignaled());

    const VkCommandBuffer CmdBuffers[] = { CmdBuffer->GetHandle() };

    VkSubmitInfo SubmitInfo
    {
        VK_STRUCTURE_TYPE_SUBMIT_INFO,
        nullptr,
        0, nullptr,
        CmdBuffer->WaitFlags.data(),
        1, CmdBuffers,
        NumSignalSemaphores, SignalSemaphores
    };

    std::vector<VkSemaphore> Semaphores;
    for (const VulkanRHI::FSemaphore* Semaphore : CmdBuffer->WaitSemaphores)
    {
        Semaphores.push_back(Semaphore->GetHandle());
    }
    SubmitInfo.waitSemaphoreCount = static_cast<uint32_t>(Semaphores.size());
    SubmitInfo.pWaitSemaphores = Semaphores.data();
    SubmitInfo.pWaitDstStageMask = CmdBuffer->WaitFlags.data();
    
    VulkanRHI::vkQueueSubmit(Queue, 1, &SubmitInfo, Fence->GetHandle());
    
    CmdBuffer->State = FVulkanCmdBuffer::EState::Submitted;
    CmdBuffer->MarkSemaphoresAsSubmitted();
    // CmdBuffer->SubmittedFenceCounter = CmdBuffer->FenceSignaledCounter;

    CmdBuffer->GetOwner()->RefreshFenceStatus(CmdBuffer);
}

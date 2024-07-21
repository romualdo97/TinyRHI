#include "VulkanMemory.h"
#include "VulkanDevice.h"
#include <cassert>
#include <iostream>

namespace VulkanRHI
{
    FFence::FFence(FVulkanDevice* InDevice, FFenceManager* InOwner, bool bCreateSignaled)
    : State(bCreateSignaled ? EState::Signaled : EState::NotReady)
    , Handle(VK_NULL_HANDLE)
    , Owner(InOwner)
    {
        VkFenceCreateInfo CreateInfo
        {
            VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            nullptr,
            0
        };

        if (bCreateSignaled)
        {
            CreateInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;    
        }

        VulkanRHI::vkCreateFence(InDevice->GetInstanceHandle(), &CreateInfo, nullptr, &Handle);
    }

    FFence::~FFence()
    {
        // FFenceManager delete this handle before getting into this destructor
        assert(Handle == VK_NULL_HANDLE);
    }

    FFenceManager::FFenceManager()
        : Device(nullptr)
    {
    }

    bool FFenceManager::IsFenceSignaled(FFence* Fence)
    {
        if (Fence->IsSignaled())
        {
            return true;
        }

        return CheckFenceState(Fence);
    }

    FFenceManager::~FFenceManager()
    {
        assert(UsedFences.empty());
    }

    void FFenceManager::Init(FVulkanDevice* InDevice)
    {
        Device = InDevice;
    }

    void FFenceManager::Deinit() const
    {
        // FScopeLock Lock(&FenceLock); // TODO: Multi-thread support
        // ensureMsgf(UsedFences.Num() == 0, TEXT("No all fences are done!"));
        if (!UsedFences.empty())
        {
            std::cerr << "No all fences are done" << std::endl;        
        }

        for (FFence* Fence : FreeFences)
        {
            DestroyFence(Fence);
        }
    }

    FFence* FFenceManager::AllocateFence(bool bCreateSignaled)
    {
        if (!FreeFences.empty())
        {
            FFence* Fence = *(FreeFences.end() - 1);
            FreeFences.pop_back();
            UsedFences.push_back(Fence);

            if (bCreateSignaled)
            {
                Fence->State = FFence::EState::Signaled;
            }

            return Fence;
        }

        auto* Fence = new FFence(Device, this, bCreateSignaled);
        UsedFences.push_back(Fence);
        return Fence;
    }

    bool FFenceManager::WaitForFence(FFence* Fence, uint64_t TimeInNanoseconds)
    {
        // Check if fence is contained in the UsedFences array
        const uint64_t OccurrencesCount = std::count(UsedFences.begin(), UsedFences.end(), Fence); 
        assert(OccurrencesCount == 1);

        // We can only wait for fence if is in NotReady state (Just constructed or reset)
        // otherwise AllocateFence would be buggy as it might return a Free "Signaled" fence (when bCreateSignaled == true)
        // that in reality is in the unsignaled state (in the device)
        assert(Fence->State == FFence::EState::NotReady);

        const VkResult Result = VulkanRHI::vkWaitForFences(Device->GetInstanceHandle(), 1, &Fence->Handle, VK_TRUE, TimeInNanoseconds);
        switch (Result) // NOLINT(clang-diagnostic-switch-enum)
        {
        case VK_SUCCESS:
            Fence->State = FFence::EState::Signaled;
            return true;
        case VK_TIMEOUT:
            break;
        default:
            std::cerr << "Error while waiting fence" << std::endl; 
            assert(false);
            break;
        }

        return false;
    }

    void FFenceManager::ResetFence(FFence* Fence) const
    {
        if (Fence->State != FFence::EState::NotReady)
        {
            VulkanRHI::vkResetFences(Device->GetInstanceHandle(), 1, &Fence->Handle);
            Fence->State = FFence::EState::NotReady;
        }
    }

    void FFenceManager::ReleaseFence(FFence*& Fence)
    {
        // FScopeLock Lock(&FenceLock); // TODO: Multi-thread

        // Assert that fence is currently in used list
        const auto& FoundIterator = std::find(UsedFences.begin(), UsedFences.end(), Fence); 
        assert(FoundIterator != UsedFences.end());

        // Assert that fence is not currently in free list
        const uint64_t OccurrencesCount = std::count(FreeFences.begin(), FreeFences.end(), Fence); 
        assert(OccurrencesCount == 0);

        ResetFence(Fence);
        UsedFences.erase(FoundIterator);
        FreeFences.push_back(Fence);
        Fence = nullptr;

        // #if VULKAN_REUSE_FENCES
        // FreeFences.Add(Fence);
        // #else
        // DestroyFence(Fence);
        // #endif
    }

    void FFenceManager::WaitAndReleaseFence(FFence*& Fence, uint64_t TimeInNanoseconds)
    {
        // FScopeLock Lock(&FenceLock); // TODO: Multi-thread

        // Note that a signaled FFence might be a signaled or unsignaled VkFence, see FFenceManager::AllocateFence,
        // this could occur when (1) You Alloc a new signaled fence using the function FFenceManager::AllocateFence
        // which grabs the FFence from the Free list (2) The grabbed FFence was reset before being in the free list, this means that the
        // inner VkFence is unsignaled (3) FFenceManager::AllocateFence returns a signaled FFence whose backing VkFence is unsignaled
        // this is not an issue because FFenceManager::WaitAndReleaseFence considers this, and skips any waiting, also you cannot pass
        // signaled FFence's to the function FFenceManager::WaitForFence 
        if (!Fence->IsSignaled())
        {
            WaitForFence(Fence, TimeInNanoseconds);
        }

        ReleaseFence(Fence);
    }

    bool FFenceManager::CheckFenceState(FFence* Fence)
    {
        // Check if fence is contained in the UsedFences array
        const uint64_t OccurrencesCount = std::count(UsedFences.begin(), UsedFences.end(), Fence); 
        assert(OccurrencesCount == 1);

        // This function is only relevant for not ready fences
        assert(Fence->State == FFence::EState::NotReady);

        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/vkGetFenceStatus.html
        const VkResult Result = VulkanRHI::vkGetFenceStatus(Device->GetInstanceHandle(), Fence->GetHandle());
        switch (Result) // NOLINT(clang-diagnostic-switch-enum)
        {
        case VK_SUCCESS:
            Fence->State = FFence::EState::Signaled;
            return true;
        case VK_NOT_READY:
            break;
        default:
            std::cerr << "Error while fetching fence status" << std::endl; 
            assert(false);
            break;
        }
        
        return false;
    }

    void FFenceManager::DestroyFence(FFence* Fence) const
    {
        // Does not need to go in the deferred deletion queue
        VulkanRHI::vkDestroyFence(Device->GetInstanceHandle(), Fence->GetHandle(), nullptr);
        Fence->Handle = VK_NULL_HANDLE;
        delete Fence;
    }

    FSemaphore::FSemaphore(FVulkanDevice& InDevice)
        : Device(InDevice)
        , SemaphoreHandle(VK_NULL_HANDLE)
        , bExternallyOwned(false)
    {
        // Create semaphore
        constexpr VkSemaphoreCreateInfo CreateInfo
        {
            VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
            nullptr,
            0
        };
        VulkanRHI::vkCreateSemaphore(Device.GetInstanceHandle(), &CreateInfo, nullptr, &SemaphoreHandle); 
    }

    FSemaphore::FSemaphore(FVulkanDevice& InDevice, const VkSemaphore& InExternalSemaphore)
        : Device(InDevice)
        , SemaphoreHandle(InExternalSemaphore)
        , bExternallyOwned(true)
    {}

    FSemaphore::~FSemaphore()
    {
        assert(SemaphoreHandle != VK_NULL_HANDLE);
        if (!bExternallyOwned)
        {
            Device.GetDeferredDeletionQueue().EnqueueResource(FDeferredDeletionQueue2::EType::Semaphore, SemaphoreHandle);
        }
        SemaphoreHandle = VK_NULL_HANDLE;
    }

}

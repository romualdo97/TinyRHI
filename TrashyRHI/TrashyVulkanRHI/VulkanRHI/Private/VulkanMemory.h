#pragma once
#include "VulkanCommandsDirect.h"
#include <assert.h>
#include <atomic>

namespace VulkanRHI
{
    class FFenceManager;

    /**
     * Custom thread-safe reference counter
     */
    class FRefCount // NOLINT(cppcoreguidelines-special-member-functions)
    {
    public:
        FRefCount() = default;
        virtual ~FRefCount() { assert(NumRefs == 0); }

        uint32_t AddRef()
        {
            const uint32_t NewValue = ++NumRefs; // Performs an InterlockedIncrement
            assert(NewValue > 0);
            return NewValue;
        }

        uint32_t Release()
        {
            const uint32_t NewValue = --NumRefs;
            if (NewValue == 0)
            {
                delete this;
            }
            return NewValue;
        }

        uint32_t GetRefCount() const { return NumRefs.load(); }

    private:
        std::atomic<uint32_t> NumRefs;
    };

    /**
     * A child of the FDevice, this is mostly for managers
     */
    class FDeviceChild
    {
    public:
        FDeviceChild(FVulkanDevice* InDevice)
            : Device(InDevice)
        {}

        FVulkanDevice* GetParent() const
        {
            // Has to have one if we are asking for it...
            assert(Device);
            return Device;
        }

    protected:
        FVulkanDevice* const Device;
    };
    
    /**
     * Creates a VkFence and tracks it's state
     */
    class FFence // NOLINT(cppcoreguidelines-special-member-functions)
    {
        public:
            FFence(FVulkanDevice* InDevice, FFenceManager* InOwner, bool bCreateSignaled);

            VkFence GetHandle() const { return Handle; }
            bool IsSignaled() const { return State == EState::Signaled; }
            FFenceManager* GetOwner() const { return Owner; }
        
        protected:
            // Only owner can delete!
            ~FFence();
            friend class VulkanRHI::FFenceManager;

        protected:
            enum class EState
            {
                // Initial state
                NotReady,

                // After GPU processed it
                Signaled,
            };

            EState State;
            VkFence Handle;
            FFenceManager* Owner;
    };

    /**
     * Handles creation/destruction and re-use of fences
     */
    class FFenceManager // NOLINT(cppcoreguidelines-special-member-functions)
    {
    public:
        FFenceManager();
        ~FFenceManager();

        void Init(FVulkanDevice* InDevice);
        void Deinit() const;

        // Creates or re-use a new fence
        FFence* AllocateFence(bool bCreateSignaled = false);

        // Check if fence is signaled
        bool IsFenceSignaled(FFence* Fence);

        // Returns false if it timed out
        bool WaitForFence(FFence* Fence, uint64_t TimeInNanoseconds);

        // Reset the fence to unsignaled state
        void ResetFence(FFence* Fence) const;

        // Sets it to nullptr
        void ReleaseFence(FFence*& Fence);

        // Sets it to nullptr
        void WaitAndReleaseFence(FFence*& Fence, uint64_t TimeInNanoseconds);
    
    private:
        // FCriticalSection FenceLock; // TODO: Handle when supporting multi-thread
        FVulkanDevice* Device;
        std::vector<FFence*> FreeFences;
        std::vector<FFence*> UsedFences;

        // Returns true if signaled
        bool CheckFenceState(FFence* Fence);

        void DestroyFence(FFence* Fence) const;
    };

    /**
     * Handles a VkSemaphore life-cycle by ref-counting
     */
    class FSemaphore : public FRefCount // NOLINT(cppcoreguidelines-special-member-functions)
    {
    public:
        FSemaphore(FVulkanDevice& InDevice);
        FSemaphore(FVulkanDevice& InDevice, const VkSemaphore& InExternalSemaphore);
        ~FSemaphore() override;

        VkSemaphore GetHandle() const { return SemaphoreHandle; }

        bool IsExternallyOwned() const { return bExternallyOwned; }
        
    private:
        FVulkanDevice& Device;
        VkSemaphore SemaphoreHandle;
        bool bExternallyOwned;
    };
}


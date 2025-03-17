#pragma once

#include "VulkanDevice.h"
#include "../VulkanCommon.h"

#include <array>
#include <map>


/**
 * Holds information for the creation of multiple VkDescriptorSetLayout objects (Note the "s" in the name of this class),
 * the actual instance handles of the created VkDescriptorSetLayout objects will be own by FVulkanDescriptorSetsLayout.
 *
 * Creation information held by this object is mostly the different descriptor bindings that each VkDescriptorSetLayout will have,
 * and each set object contained represents a single set of descriptors that will be used by a given stage of a given pipeline,
 * this means that unreal creates a single VkDescriptorSet per each stage of a pipeline
 * TODO: How does unreal share resources between stages? maybe by making multiple descriptors from different stages to point to the same underlying resource?
 */
class FVulkanDescriptorSetsLayoutInfo
{
    /**
     * Creation info for a single VkDescriptorSetLayout object (The different bindings in the layout
     * and a hash identifying the object)
     */
    struct FSetLayout
    {
        std::vector<VkDescriptorSetLayoutBinding> LayoutBindings;
        uint32_t Hash;

        inline void GenerateHash()
        {
            // TODO: Generate the hash
            // Hash = FCrc::MemCrc32(LayoutBindings.data(), sizeof(VkDescriptorSetLayoutBinding) * LayoutBindings.size());
            Hash = ~0;
        }

        inline bool operator == (const FSetLayout& In) const
        {
            if (In.Hash != Hash)
            {
                return false;
            }

            const size_t NumBindings = LayoutBindings.size();
            if (In.LayoutBindings.size() != NumBindings)
            {
                return false;
            }

            if (NumBindings != 0 &&
                memcmp(In.LayoutBindings.data(), LayoutBindings.data(), NumBindings * sizeof(VkDescriptorSetLayoutBinding)) != 0)
            {
                return false;
            }

            return true;
        }

        inline bool operator != (const FSetLayout& In) const
        {
            return !(*this == In);
        }
    };

    /**
     * How many descriptors of a given type are in each stage of the pipeline
     */
    struct FStageInfo
    {
        /**
         * The index of this array maps to VkDescriptorSetLayoutBinding::binding, the value is the descriptor type,
         * this means that Unreal keeps these binding numbers sequential starting from zero,
         * instead of something like binding=3 represents resource A, binding 7 represents resource B
         */
        std::vector<VkDescriptorType>   Types;

        /**
         * Size of the uniform buffer containing packed globals
         * If present (not zero), it will always be at binding 0 of the stage
         */
        uint32_t						PackedGlobalsSize = 0;

        /**
         * Total uniform buffers bound in this stage
         */
        uint32_t						NumBoundUniformBuffers = 0;

        /**
         * Total image buffers bound in this stage
         */
        uint16_t						NumImageInfos = 0;

        /**
        * Total buffers bound in this stage
        */
        uint16_t						NumBufferInfos = 0;

        // uint16_t						NumAccelerationStructures = 0; Ray tracing related, ignoring for now

        inline bool IsEmpty() const
        {
            if ((!Types.empty()) || (PackedGlobalsSize != 0) || (NumBoundUniformBuffers != 0))
            {
                return false;
            }

            return true;
        }

        inline bool operator==(const FStageInfo& In) const
        {
            if (PackedGlobalsSize != In.PackedGlobalsSize ||
                NumBoundUniformBuffers != In.NumBoundUniformBuffers ||
                NumBufferInfos != In.NumBufferInfos ||
                NumImageInfos != In.NumImageInfos ||
                // NumAccelerationStructures != In.NumAccelerationStructures ||
                Types.size() != In.Types.size() ||
                memcmp(Types.data(), In.Types.data(), sizeof(VkDescriptorType) * Types.size()) != 0)
            {
                return false;
            }

            return true;
        }
    };

    /**
     * Get descriptor counter per stage
     * 
     * @return An array containing counters per each descriptor type per each stage, the index represents the stage, see ShaderStage::EStage
     */
    const std::array<FStageInfo, ShaderStage::MaxNumStages>& GetStageInfos() const { return StageInfos; }

protected:
    /*
     * Total descriptor binding types across all the SetLayout's 
     */
    std::map<VkDescriptorType, uint32_t> LayoutTypes;

    /**
     * The different VkDescriptorSetLayout's creation info,
     * 
     * Unreal interpret the indices of this array to be stages in a given type of pipeline e.g.:
     * - For Graphics pipeline:     Set0 -> Vertex, Set1 -> Pixel, Set2 -> Geometry, Set3 -> Mesh, Set4 -> Task
     * - For Compute pipeline:      Set0 -> Compute
     * - For Ray Tracing pipeline:  Set0 -> RayGen, Set1 -> RayMiss, Set2 -> RayHitGroup, Set3 -> RayCallable
     */
    std::vector<FSetLayout> SetLayouts;

    /**
     * How many descriptors of a given type are in each stage of a pipeline
     */
    std::array<FStageInfo, ShaderStage::MaxNumStages> StageInfos;
    
    /**
     * A hash representing this object
     */
    uint32_t Hash = 0;

    /**
     * A hash representing the different type of descriptor bindings contained in this object
     */
    uint32_t TypesUsageID = ~0;

    /**
     * Will the contained VkDescriptorSet objects be attached to a graphic, compute or ray tracing pipeline?
     */
    VkPipelineBindPoint BindPoint = VK_PIPELINE_BIND_POINT_MAX_ENUM;
};

/**
 * Contains the actual Vulkan's VkDescriptorSetLayout objects used later to create a VkPipeline or a VkDescriptorSet 
 */
class FVulkanDescriptorSetsLayout : public FVulkanDescriptorSetsLayoutInfo
{
public:
    FVulkanDescriptorSetsLayout(FVulkanDevice* InDevice);
    ~FVulkanDescriptorSetsLayout();

private:
    FVulkanDevice* Device;
    std::vector<VkDescriptorSetLayout> LayoutHandles;
    std::vector<uint32_t> LayoutHandleIds;
    VkDescriptorSetAllocateInfo DescriptorSetAllocateInfo;
};

/**
 * A pool of descriptors
 */
class FVulkanDescriptorPool
{
private:
    FVulkanDevice* Device;

    uint32_t MaxDescriptorSets;
    uint32_t NumAllocatedDescriptorSets;
    uint32_t PeakAllocatedDescriptorSets;

    // Tracks number of allocated types, to ensure that we are not exceeding our allocated limit
    const FVulkanDescriptorSetsLayout& Layout;
    VkDescriptorPool DescriptorPool;
};

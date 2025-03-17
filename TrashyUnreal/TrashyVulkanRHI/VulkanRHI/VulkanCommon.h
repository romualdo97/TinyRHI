#pragma once

#include <cstdint>

namespace ShaderStage
{
    // There should be one value for each value in EShaderFrequency.
    // These values are meant to be used as indices in contexts where values for different bind points can overlap (Graphics/Compute/RayTracing)
    // like shader arrays in pipeline states or UB binding indices for Graphics (Vertex==0, Pixel==1) that can overlap with Compute (Compute==0). see FVulkanDescriptorSetsLayoutInfo::SetLayouts for an example
    // IMPORTANT: Adjusting these require a full shader rebuild (ie modify the GUID in VulkanCommon.usf) TODO: Understand this piece about about VulkanCommon.usf
    enum EStage : int8_t
    {
        Vertex = 0,
        Pixel = 1,
        Geometry = 2,
        Mesh = 3,
        Task = 4,

        NumGraphicsStages = 5,

        RayGen = 0,
        RayMiss = 1,
        RayHitGroup = 2,
        RayCallable = 3,

        NumRayTracingStages = 4,

        Compute = 0,

        NumComputeStages = 1,

        MaxNumStages = 6, // work with even count to simplify bindless alignment requirements

        Invalid = -1,
    };
}
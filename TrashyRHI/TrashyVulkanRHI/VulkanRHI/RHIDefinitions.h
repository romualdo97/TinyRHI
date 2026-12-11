#pragma once
#include <cstdint>

enum class EGpuVendorId : uint32_t
{
    Unknown		= 0xffffffff,
    NotQueried	= 0,

    Amd			= 0x1002,
    ImgTec		= 0x1010,
    Nvidia		= 0x10DE, 
    Arm			= 0x13B5, 
    Broadcom	= 0x14E4,
    Qualcomm	= 0x5143,
    Intel		= 0x8086,
    Apple		= 0x106B,
    Vivante		= 0x7a05,
    VeriSilicon	= 0x1EB1,
    SamsungAMD  = 0x144D,
    Microsoft   = 0x1414,

    Kazan		= 0x10003,	// VkVendorId
    Codeplay	= 0x10004,	// VkVendorId
    Mesa		= 0x10005,	// VkVendorId
};

inline EGpuVendorId RHIConvertToGpuVendorId(uint32_t VendorId)
{
    switch (static_cast<EGpuVendorId>(VendorId)) // NOLINT(clang-diagnostic-switch-enum)
    {
    case EGpuVendorId::NotQueried:
        return EGpuVendorId::NotQueried;

    case EGpuVendorId::Amd:
    case EGpuVendorId::Mesa:
    case EGpuVendorId::ImgTec:
    case EGpuVendorId::Nvidia:
    case EGpuVendorId::Arm:
    case EGpuVendorId::Broadcom:
    case EGpuVendorId::Qualcomm:
    case EGpuVendorId::Intel:
    case EGpuVendorId::SamsungAMD:
    case EGpuVendorId::Microsoft:
        return static_cast<EGpuVendorId>(VendorId);

    // Fun fact: Unreal treats these like Unknown
    // case EGpuVendorId::Apple:
    // case EGpuVendorId::Vivante:
    // case EGpuVendorId::VeriSilicon:
    // case EGpuVendorId::Kazan:
    // case EGpuVendorId::Codeplay:
    // case EGpuVendorId::Unknown:
    //     return static_cast<EGpuVendorId>(VendorId);

    default:
        break;
    }

    return EGpuVendorId::Unknown;
}

inline const char* ToString(EGpuVendorId VendorId)
{
    switch(VendorId) // NOLINT(clang-diagnostic-switch-enum)
    {
    case EGpuVendorId::NotQueried: return "NotQueried"; 
    case EGpuVendorId::Amd: return "Amd"; 
    case EGpuVendorId::ImgTec: return "ImgTec"; 
    case EGpuVendorId::Nvidia: return "Nvidia"; 
    case EGpuVendorId::Arm: return "Arm"; 
    case EGpuVendorId::Broadcom: return "Broadcom"; 
    case EGpuVendorId::Qualcomm: return "Qualcomm"; 
    case EGpuVendorId::Intel: return "Intel"; 
    case EGpuVendorId::Apple: return "Apple"; 
    case EGpuVendorId::Vivante: return "Vivante"; 
    case EGpuVendorId::VeriSilicon: return "VeriSilicon"; 
    case EGpuVendorId::SamsungAMD: return "SamsungAMD"; 
    case EGpuVendorId::Microsoft: return "Microsoft"; 
    case EGpuVendorId::Kazan: return "Kazan"; 
    case EGpuVendorId::Codeplay: return "Codeplay"; 
    case EGpuVendorId::Mesa: return "Mesa"; 
    default: break;
    }

    return "Unknown";
}

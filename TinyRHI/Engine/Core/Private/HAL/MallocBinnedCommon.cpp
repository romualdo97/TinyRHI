#include "HAL/MallocBinnedCommon.h"

uint32_t FMallocBinnedCommonBase::OsAllocationGranularity = 0;
uint32_t FMallocBinnedCommonBase::BinnedTlsSlot = FPlatformTLS::InvalidTlsSlot;

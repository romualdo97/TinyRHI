#include "Windows/WindowsPlatformMisc.h"
#include "HAL/TinyUnrealMemory.h"
#include "Windows/MinWindows.h"
#include <cstdint>


namespace
{
	void QueryCpuInformation(
	    FProcessorGroupDesc& OutGroupDesc,
	    uint32_t& OutNumaNodeCount,
	    uint32_t& OutCoreCount,
	    uint32_t& OutLogicalProcessorCount,
	    bool bForceSingleNumaNode = false)
	{
		// TODO: Implement 
	    // --- Step 1: Optionally restrict the query to the NUMA node the current thread is ideal on ---
	    // This is useful on multi-socket machines where we may want to report only the local socket's
	    // CPUs (e.g. for a game that doesn't span NUMA domains).
	    GROUP_AFFINITY FilterGroupAffinity = {};

	    if (bForceSingleNumaNode)
	    {
	        PROCESSOR_NUMBER ProcessorNumber = {};
	        USHORT NodeNumber = 0;

	        // Find which logical processor the current thread prefers...
	        GetThreadIdealProcessorEx(GetCurrentThread(), &ProcessorNumber);
	        // ...then find which NUMA node that processor belongs to...
	        GetNumaProcessorNodeEx(&ProcessorNumber, &NodeNumber);
	        // ...and get the group + mask of all processors in that NUMA node.
	        GetNumaNodeProcessorMaskEx(NodeNumber, &FilterGroupAffinity);
	    }

	    // --- Step 2: Enumerate all logical processor relations via GetLogicalProcessorInformationEx ---
	    // Windows uses a two-call pattern:
	    //   1st call: pass nullptr buffer to query the required buffer size (fails with ERROR_INSUFFICIENT_BUFFER)
	    //   2nd call: allocate that many bytes and call again to actually retrieve the data.
	    OutNumaNodeCount = OutCoreCount = OutLogicalProcessorCount = 0;
	    uint8_t* BufferPtr = nullptr;
	    DWORD BufferBytes = 0;

	    if (false == GetLogicalProcessorInformationEx(RelationAll, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX) BufferPtr, &BufferBytes))
	    {
	        if (GetLastError() == ERROR_INSUFFICIENT_BUFFER)
	        {
	            BufferPtr = reinterpret_cast<uint8*>(FMemory::Malloc(BufferBytes));

	            if (GetLogicalProcessorInformationEx(RelationAll, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX) BufferPtr, &BufferBytes))
	            {
	                uint8* InfoPtr = BufferPtr;

	                // The returned buffer is a packed array of SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX
	                // structs of varying sizes. We walk it by advancing InfoPtr by each struct's Size field.
	                while (InfoPtr < BufferPtr + BufferBytes)
	                {
	                    PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX ProcessorInfo = (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX) InfoPtr;

	                    if (nullptr == ProcessorInfo)
	                    {
	                        break;
	                    }

	                    // --- RelationProcessorCore: one entry per physical core ---
	                    // ActiveProcessorMask tells us which logical processors (SMT/HT threads) belong
	                    // to this core. Counting bits gives the logical-per-core ratio (e.g. 2 for HT).
	                    if (ProcessorInfo->Relationship == RelationProcessorCore)
	                    {
	                        if (bForceSingleNumaNode)
	                        {
	                            // Only count this core if it has at least one logical processor
	                            // that belongs to our target NUMA node's group/mask.
	                            for (int GroupIdx = 0; GroupIdx < ProcessorInfo->Processor.GroupCount; ++GroupIdx)
	                            {
	                                if (FilterGroupAffinity.Group == ProcessorInfo->Processor.GroupMask[GroupIdx].Group)
	                                {
	                                    KAFFINITY Intersection = FilterGroupAffinity.Mask & ProcessorInfo->Processor.GroupMask[GroupIdx].Mask;

	                                    if (Intersection > 0)
	                                    {
	                                        OutCoreCount++;
	                                        OutLogicalProcessorCount += FMath::CountBits(Intersection);
	                                    }
	                                }
	                            }
	                        }
	                        else
	                        {
	                            // No NUMA filter: count the full core and all its logical processors.
	                            OutCoreCount++;

	                            for (int GroupIdx = 0; GroupIdx < ProcessorInfo->Processor.GroupCount; ++GroupIdx)
	                            {
	                                OutLogicalProcessorCount += FMath::CountBits(ProcessorInfo->Processor.GroupMask[GroupIdx].Mask);
	                            }
	                        }
	                    }

	                    // --- RelationNumaNode: one entry per NUMA node ---
	                    // Simply incrementing gives us the total NUMA node count.
	                    if (ProcessorInfo->Relationship == RelationNumaNode)
	                    {
	                        OutNumaNodeCount++;
	                    }

	                    // --- RelationGroup: describes the OS processor-group topology ---
	                    // On systems with >64 logical CPUs Windows splits them into "processor groups".
	                    // We record each group's active processor mask so callers can use it for
	                    // SetThreadAffinityMask / CreateThread group affinity calls.
	                    if (ProcessorInfo->Relationship == RelationGroup)
	                    {
	                        OutGroupDesc.NumProcessorGroups = FMath::Min<uint16>(FProcessorGroupDesc::MaxNumProcessorGroups, ProcessorInfo->Group.ActiveGroupCount);
	                        for(int32 GroupIndex = 0; GroupIndex < OutGroupDesc.NumProcessorGroups; GroupIndex++)
	                        {
	                            OutGroupDesc.ThreadAffinities[GroupIndex] = ProcessorInfo->Group.GroupInfo[GroupIndex].ActiveProcessorMask;
	                        }
	                    }

	                    // Advance to the next struct in the packed array.
	                    InfoPtr += ProcessorInfo->Size;
	                }
	            }

	            FMemory::Free(BufferPtr);
	        }
	    }
	}
	
	FProcessorGroupDesc NumberOfProcessorGroupsInternal()
	{
		FProcessorGroupDesc GroupDesc;
		uint32_t NumaNodeCount = 0;
		uint32_t NumCores = 0;
		uint32_t LogicalProcessorCount = 0;
		QueryCpuInformation(GroupDesc, NumaNodeCount, NumCores, LogicalProcessorCount);
		return GroupDesc;
	}
}

const FProcessorGroupDesc& FWindowsPlatformMisc::GetProcessorGroupDesc()
{
	static FProcessorGroupDesc GroupDesc(NumberOfProcessorGroupsInternal());
	return GroupDesc;
}

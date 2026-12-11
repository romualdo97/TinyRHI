#pragma once

/**
* The list of enumerated thread priorities we support
*/
enum EThreadPriority : uint8_t // romu: uint8 is missing from unreal here
{
	TPri_Normal,
	TPri_AboveNormal,
	TPri_BelowNormal,
	TPri_Highest,
	TPri_Lowest,
	TPri_SlightlyBelowNormal,
	TPri_TimeCritical,
	TPri_Num,
};

enum class EThreadCreateFlags : uint8_t // romu: in unreal this is int8
{
	None = 0,
	SMTExclusive = (1 << 0),
};

class FGenericPlatformAffinity
{
public:
	static uint64_t GetNoAffinityMask()
	{
		return 0xFFFFFFFFFFFFFFFF;
	}
};
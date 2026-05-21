#pragma once

/**
* The list of enumerated thread priorities we support
*/
enum EThreadPriority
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

class FGenericPlatformAffinity
{
public:
	static uint64_t GetNoAffinityMask()
	{
		return 0xFFFFFFFFFFFFFFFF;
	}
};
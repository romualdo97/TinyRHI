#pragma once
#include "Utf8String.h"

struct FCommandLine
{
    MODULE_API static void InitializeFromWin32Main(int32_t ArgCount, char** Args);
    MODULE_API static void Set(const FUtf8String& InCmdLine);
    MODULE_API static bool IsInitialized();
    MODULE_API static const FUtf8String& Get();

private:
	/** Flag to check if the commandline has been initialized or not. */
	static bool bIsInitialized;
	/** The full command line arguments as single an UTF-8 string */
	static FUtf8String CmdLine;
};

#pragma once
#include "Utf8String.h"

struct FCommandLine
{
    MODULE_API static void InitializeFromMain(int32_t ArgCount, char** Args);
    MODULE_API static void Set(const FUtf8String& InCmdLine);
    MODULE_API static const FUtf8String& Get();

private:
    static FUtf8String CmdLine;
};

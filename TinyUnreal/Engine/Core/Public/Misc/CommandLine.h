#pragma once
#include "Utf8String.h"

struct FCommandLine
{
    static void InitializeFromMain(int32_t ArgCount, char** Args);
    static void Set(const FUtf8String& InCmdLine);
    static const FUtf8String& Get();

private:
    static FUtf8String CmdLine;
};

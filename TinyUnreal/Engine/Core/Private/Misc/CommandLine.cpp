#include "Misc/CommandLine.h"

FUtf8String FCommandLine::CmdLine{""};

void FCommandLine::InitializeFromMain(int32_t ArgCount, char** Args)
{
    // Start from index1 to remove the exe name
    std::string CommandLine;
    for (int Index = 1; Index < ArgCount; ++Index)
    {
        CommandLine.append(Args[Index]);
        CommandLine.append(" ");
    }

    // Assume that console arg is an UTF8 encoded string
    Set(FUtf8String{CommandLine.c_str()});
}

void FCommandLine::Set(const FUtf8String& InCmdLine)
{
    CmdLine = InCmdLine;
}

const FUtf8String& FCommandLine::Get()
{
    return CmdLine;
}

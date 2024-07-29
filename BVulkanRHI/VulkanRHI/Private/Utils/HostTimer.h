#pragma once

#include "Logs.h"
#include <chrono>

class FScopedTimer // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FScopedTimer(const char* InFunctionName, const char* InDebugName = nullptr)
        : FunctionName(InFunctionName)
        , DebugName(InDebugName)
    {
        RHI_LOG("[%s] %s started\n", __FUNCTION__, DebugName);
        StartTime = std::chrono::high_resolution_clock::now();
    }

    ~FScopedTimer()
    {
        const std::chrono::time_point<std::chrono::high_resolution_clock> EndTime = std::chrono::high_resolution_clock::now();
        const std::chrono::microseconds Duration = std::chrono::duration_cast<std::chrono::microseconds>(EndTime - StartTime);
        RHI_LOG("[%s] %s ended after %llu microseconds\n", __FUNCTION__, DebugName, Duration.count());
        FunctionName = nullptr;
        DebugName = nullptr;
    }
private:
        
    const char* FunctionName;
    const char* DebugName;
    std::chrono::time_point<std::chrono::high_resolution_clock> StartTime;
};

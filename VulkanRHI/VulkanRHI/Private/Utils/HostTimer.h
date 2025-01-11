#pragma once

#include "Logs.h"
#include <chrono>

class FScopedTimer // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FScopedTimer(const char* InFunctionName, const char* InDebugName = nullptr)
        : FunctionName(InFunctionName)
        , DebugTagName(InDebugName)
    {
        if (DebugTagName)
        {
            RHI_LOG("[%s] (tag:%s) started\n", FunctionName, DebugTagName)
        }
        else
        {
            RHI_LOG("[%s] started\n", FunctionName)
        }
        
        StartTime = std::chrono::high_resolution_clock::now();
    }

    ~FScopedTimer()
    {
        const std::chrono::time_point<std::chrono::high_resolution_clock> EndTime = std::chrono::high_resolution_clock::now();
        const std::chrono::microseconds Duration = std::chrono::duration_cast<std::chrono::microseconds>(EndTime - StartTime);

        if (DebugTagName)
        {
            RHI_LOG("[%s] (tag:%s) ended after %llu microseconds\n", FunctionName, DebugTagName, Duration.count())            
        }
        else
        {
            RHI_LOG("[%s] ended after %llu microseconds\n", FunctionName, Duration.count())            
        }
        
        FunctionName = nullptr;
        DebugTagName = nullptr;
    }
private:    
    const char* FunctionName;
    const char* DebugTagName;
    std::chrono::time_point<std::chrono::high_resolution_clock> StartTime;
};

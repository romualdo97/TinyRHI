#pragma once

#include <iostream>
#include <chrono>

class FScopedTimer // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FScopedTimer(const char* InFunctionName, const char* InExtraTag = nullptr)
        : FunctionName(InFunctionName)
        , ExtraTag(InExtraTag)
    {
        // std::cout << "[" << FunctionName;
        // if (ExtraTag != nullptr)
        // {
        //     std::cout << "@" << ExtraTag;
        // }
        // std::cout << "] Started >>>>>>" << std::endl;
            
        StartTime = std::chrono::high_resolution_clock::now();
    }

    ~FScopedTimer()
    {
        const std::chrono::time_point<std::chrono::high_resolution_clock> EndTime = std::chrono::high_resolution_clock::now();
        const std::chrono::microseconds Duration = std::chrono::duration_cast<std::chrono::microseconds>(EndTime - StartTime);

        std::cout << "[" << FunctionName;
        if (ExtraTag != nullptr)
        {
            std::cout << "@" << ExtraTag;
        }
        std::cout << "] Ended after " << Duration.count() << " microseconds <<<<<<" << std::endl;

        FunctionName = nullptr;
        ExtraTag = nullptr;
    }
private:
        
    const char* FunctionName;
    const char* ExtraTag;
    std::chrono::time_point<std::chrono::high_resolution_clock> StartTime;
};
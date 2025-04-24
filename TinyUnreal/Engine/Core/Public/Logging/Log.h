#pragma once
#include <cstdio>
#include <cstdint>
#include <unordered_map>
#include "Utf8String.h"

/** Identifies a log category */
using FLogCategoryId = uint32_t;

/** How verbose the logs for a given category */
enum class ELogVerbosity : uint8_t
{
    NoLogging = 0,
    Error,
    Log,
    Verbose,
    Num
};

/** Converts the LogVerbosity to string */
FUtf8String LexToString(const ELogVerbosity Verbosity);
ELogVerbosity StringToLex(const FUtf8String& Verbosity);

/** Log category entry */
struct FLogCategory
{
    FUtf8String Name;
    FLogCategoryId Id{ 0 };
    ELogVerbosity Verbosity{ ELogVerbosity::Log };
};

/** Tracks the verbosity of each category */
struct FLogger
{
    static void Initialize();
    static FLogCategoryId GetCategory(const FUtf8String& CategoryName);
    static const char* GetCategoryName(FLogCategoryId);
    static bool CanPrint(const FLogCategoryId CategoryId, const ELogVerbosity Verbosity);


private:
    static bool bIsEnabled;
    static std::unordered_map<FLogCategoryId, FLogCategory> LogCategories;
};

#if ENABLE_TINY_LOGGING
#define TINY_LOG(CategoryId, Verbosity, Format, ...)                        \
    if (FLogger::CanPrint(CategoryId, Verbosity))                           \
    {                                                                       \
        const char* CategoryName = FLogger::GetCategoryName(CategoryId);    \
        if (Verbosity == ELogVerbosity::Error)                              \
        {                                                                   \
            fprintf(stderr, "[");                                           \
            fprintf(stderr, CategoryName);                                  \
            fprintf(stderr, "] ");                                          \
            fprintf(stderr, Format, ##__VA_ARGS__);                         \
        }                                                                   \
        else                                                                \
        {                                                                   \
            printf("[");                                                    \
            printf(CategoryName);                                           \
            printf("] ");                                                   \
            printf(Format, ##__VA_ARGS__);                                  \
        }                                                                   \
    }
#else // ENABLE_TINY_LOGGING
#define TINY_LOG(...)
#endif // ENABLE_TINY_LOGGING

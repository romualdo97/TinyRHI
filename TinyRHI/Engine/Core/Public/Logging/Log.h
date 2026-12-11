#pragma once
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <unordered_map>
#include "Platform.h"
#include "Utf8String.h"

/** Identifies a log category */
using FLogCategoryId = uint32_t;

/** How verbose the logs for a given category */
enum class ELogVerbosity : uint8_t
{
    NoLogging = 0,
	Fatal,
    Error,
	Warning,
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
    MODULE_API static void Initialize();
    MODULE_API static FLogCategoryId GetCategory(const FUtf8String& CategoryName);
    MODULE_API static const char* GetCategoryName(FLogCategoryId);
    MODULE_API static bool CanPrint(const FLogCategoryId CategoryId, const ELogVerbosity Verbosity);

private:
    static bool bIsEnabled;
    static std::unordered_map<FLogCategoryId, FLogCategory> LogCategories;
};

#if ENABLE_TINY_LOGGING
#define TINY_LOG(CategoryId, Verbosity, Format, ...)                        									\
    if (FLogger::CanPrint(CategoryId, Verbosity))                           									\
    {                                                                       									\
        const char* CategoryName = FLogger::GetCategoryName(CategoryId);    									\
        auto Output = Verbosity == ELogVerbosity::Error || Verbosity == ELogVerbosity::Fatal ? stderr : stdout; \
        fprintf(Output, "[");                                               									\
        fprintf(Output, "%s", CategoryName);                                      									\
        fprintf(Output, "] ");                                              									\
        fprintf(Output, Format, ##__VA_ARGS__);                             									\
        fprintf(Output, "\n");                                              									\
        if (Verbosity == ELogVerbosity::Fatal)																	\
		{																										\
			assert(false);																						\
		}																										\
    }
#else // ENABLE_TINY_LOGGING
#define TINY_LOG(CategoryId, Verbosity, Format) assert(Verbosity != ELogVerbosity::Fatal)
#endif // ENABLE_TINY_LOGGING

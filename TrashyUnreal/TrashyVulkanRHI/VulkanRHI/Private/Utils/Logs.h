#pragma once

#define ENABLE_RHI_LOGS 1

#include <string.h>
#if ENABLE_RHI_LOGS
#include <cstdio>
#endif

struct FLogSettings
{
    FLogSettings();
    bool bIsLogEnabled = false;
};
extern const FLogSettings GInternalLogSettings;

#if ENABLE_RHI_LOGS
#define RHI_LOG(Format, ...) \
if (GInternalLogSettings.bIsLogEnabled) { printf(Format, ##__VA_ARGS__); }
#define RHI_LOG_ERROR(Format, ...) \
if (GInternalLogSettings.bIsLogEnabled) { fprintf(stderr, Format, ##__VA_ARGS__); }
#else
#define RHI_LOG(...)
#define RHI_LOG_ERROR(Format, ...)
#endif

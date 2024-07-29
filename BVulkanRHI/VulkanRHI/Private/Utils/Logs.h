#pragma once

#include <cstdio>

#define ENABLE_RHI_LOGS 0

#if ENABLE_RHI_LOGS
#define RHI_LOG(Format, ...) \
printf(Format, ##__VA_ARGS__)
#define RHI_LOG_ERROR(Format, ...) \
fprintf(stderr, Format, ##__VA_ARGS__)
#else
#define RHI_LOG(...)
#define RHI_LOG_ERROR(Format, ...)
#endif

#pragma once

#if PLATFORM_WINDOWS
// romu: Unreal also checks WINDOWS_USE_FEATURE_PLATFORMMISC_CLASS
#include "Windows/WindowsPlatformMisc.h"
typedef FWindowsPlatformMisc FPlatformMisc;
#endif
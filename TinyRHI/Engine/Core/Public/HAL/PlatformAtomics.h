#pragma once

#ifdef PLATFORM_WINDOWS
#include "Windows/WindowsPlatformAtomics.h"
typedef FWindowsPlatformAtomics FPlatformAtomics;
#endif
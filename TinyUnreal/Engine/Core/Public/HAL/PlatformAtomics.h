#pragma once

#ifdef BUILD_WINDOWS
#include "Windows/WindowsPlatformAtomics.h"
typedef FWindowsPlatformAtomics FPlatformAtomics;
#endif
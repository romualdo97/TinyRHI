#pragma once
#include "Platform.h"

class FUtf8String;

struct FParse
{
    MODULE_API static bool Value(const FUtf8String& Cmd, const FUtf8String& Match);
    MODULE_API static bool Value(const FUtf8String& Cmd, const FUtf8String& Match, FUtf8String& OutValue);
};

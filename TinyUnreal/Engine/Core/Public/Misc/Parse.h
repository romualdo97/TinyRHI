#pragma once

class FUtf8String;

struct FParse
{
    static bool Value(const FUtf8String& Cmd, const FUtf8String& Match, bool& OutValue);
    static bool Value(const FUtf8String& Cmd, const FUtf8String& Match, FUtf8String& OutValue);
};

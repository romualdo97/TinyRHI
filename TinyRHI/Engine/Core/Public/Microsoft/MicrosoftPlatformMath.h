#pragma once
#ifdef PLATFORM_WINDOWS
#include "GenericPlatform/GenericPlatformMath.h"
#include "Windows/MinWindows.h"
#include <cstdint>

struct FMicrosoftPlatformMathBase : FGenericPlatformMath
{
    static uint8_t CountLeadingZeros8(uint8_t Value)
    {
        unsigned long BitIndex;

        // If Value 255 = 0b0000'0000'1111'1111
        // 1- Left shift 1 bit by multiplying by 2 (0b0000'0001'1111'1110)
        // 2- Set the first bit by adding 1 (0b0000'0001'1111'1111) <- this is mostly to handle the case where Value is 0
        unsigned long BitMask = uint32_t(Value) * 2 + 1;

        // Returns a value between 0 and 31 where LSB (0) and MSB (31)
        // indicating the first bit set (value 1) after scanning from MSB to LSB
        // The following intrinsic uses an x86 instruction (bsr) that uses hardware specialized for this
        // https://www.felixcloutier.com/x86/bsr
        // https://learn.microsoft.com/en-us/cpp/intrinsics/bitscanreverse-bitscanreverse64?view=msvc-170
        _BitScanReverse(&BitIndex, BitMask);

        // When Value == 0b000, BitMask is 0b1, BitIndex is 0, returned value is 8 - 0
        // When Value == 0b001, BitMask is 0b11, BitIndex is 1, returned valued is 8 - 1
        // When Value == 0b010, BitMask is 0b101, BitIndex is 2, returned value is 8 - 2
        // When Value == 0b100, BitMask is 0b1001, BitIndex is 3, returned value is 8 - 3
        // etc...
        return uint8_t(8 - BitIndex);
    }

    static uint32_t CountLeadingZeros(uint32_t Value)
    {
        // return 32 if value is zero
        unsigned long BitIndex;
        _BitScanReverse64(&BitIndex, uint64_t(Value) * 2 + 1);
        return 32 - BitIndex;
    }

    static uint64_t CountLeadingZeros64(uint64_t Value)
    {
        // Unreal code had this godbolt, they were exploring different ways to do this
        //https://godbolt.org/z/Ejh5G4vPK
        unsigned long BitIndex;

        // Returns a value between 0 and 63 where LSB (0) and MSB (63)
        // indicating the first bit set (value 1) after scanning from MSB to LSB
    	// returns 0 if returned source operand (Value) is zero, bsr sets the ZF when the source operand is zero
        if (!_BitScanReverse64(&BitIndex, Value)) BitIndex = -1;

        // Two's complement multiplication https://pages.cs.wisc.edu/%7Emarkhill/cs354/Fall2008/beyond354/int.mult.html
        // When Value == 0, BitIndex is -1 which is multiplied by -1, resulting in 1, returned value is 63 + 1
        // When Value == 1, BitIndex is 0, returned valued is 63 - 0
        // When Value == 2, BitIndex is 1, returned value is 63 - 1
        // etc...
        return 63 - BitIndex;
    }

    static uint64_t CeilLogTwo64(uint64_t Arg)
    {
        // if Arg is 0, change it to 1 so that we return 0
        Arg = Arg ? Arg : 1;

        // If Arg is 0b000, CLZ is 64 and return 64 - 64 == 0
        // If Arg is 0b001, Arg - 1 is 0b001, CLZ is 63 and return 64 - 63 == 1
        // If Arg is 0b100, Arg - 1 is 0b011, CLZ is 62 and return 64 - 62 == 2
        // If Arg is 0b101, Arg - 1 is 0b100, CLZ is 61 and return 64 - 61 == 3
        return 64 - CountLeadingZeros64(Arg - 1);
    }

    static uint64_t RoundUpToPowerOfTwo64(uint64_t Arg)
    {
        return uint64_t(1) << CeilLogTwo64(Arg);
    }
};

typedef FMicrosoftPlatformMathBase FWindowsPlatformMath;
// typedef FWindowsPlatformMath FPlatformMath; // TinyUnreal moved to HAL for better intellisense
#endif

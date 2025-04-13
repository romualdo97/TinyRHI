#include "Utf8String.h"

namespace
{
    enum class ENumOfUtf8Bytes : uint8_t
    {
        One, Two, Three, Four, Invalid
    };

    [[nodiscard]] ENumOfUtf8Bytes NumOfBytesForUtf8Sequence(const unsigned char& Utf8Char)
    {
        // https://unicode.org/mail-arch/unicode-ml/y2003-m02/att-0467/01-The_Algorithm_to_Valide_an_UTF-8_String
        if (Utf8Char <= 0x7f) // 0b0111'1111
        {
            return ENumOfUtf8Bytes::One;
        }
        else if (Utf8Char <= 0xbf) // 0b1011'1111
        {
            return ENumOfUtf8Bytes::Invalid; // Not a leading UTF8 byte, possibly something went wrong reading previous sequences
        }
        else if (Utf8Char <= 0xdf) // 0b1101'1111
        {
            return ENumOfUtf8Bytes::Two;
        }
        else if (Utf8Char <= 0xef) // 0b1110'1111
        {
            return ENumOfUtf8Bytes::Three;
        }
        else if (Utf8Char <= 0xf7) // 0b1111'0111
        {
            return ENumOfUtf8Bytes::Four;
        }

        // Unicode 3.1 ruled out the five and six octets UTF-8 sequence as illegal although
        // previous standard / specification such as Unicode 3.0 and RFC 2279 allow the
        // five and six octets UTF-8 sequence. Therefore, we need to make sure those value are not in the UTF-8
        return ENumOfUtf8Bytes::Invalid;
    }

    [[nodiscard]] char32_t NextCodepointFromUtf8Sequence(const unsigned char*& Utf8Sequence)
    {
        if (*Utf8Sequence == 0)
        {
            return 0;
        }

        ENumOfUtf8Bytes NumOfBytes = NumOfBytesForUtf8Sequence(*Utf8Sequence);
        if (NumOfBytes == ENumOfUtf8Bytes::Invalid)
        {
            return 0; // End processing
        }

        unsigned char FirstByte = *Utf8Sequence;
        if (NumOfBytes == ENumOfUtf8Bytes::One)
        {
            ++Utf8Sequence; // Point to the start of the next UTF8 sequence
            return FirstByte;
        }

        unsigned char SecondByte = *(++Utf8Sequence);
        if (SecondByte == 0)
        {
            return 0;
        }

        if (NumOfBytes == ENumOfUtf8Bytes::Two)
        {
            ++Utf8Sequence; // Point to the start of the next UTF8 sequence
            return
                ((FirstByte      & 0b0001'1111) << 6)       |
                 (SecondByte     & 0b0011'1111);
        }

        unsigned char ThirdByte = *(++Utf8Sequence);
        if (ThirdByte == 0)
        {
            return 0;
        }

        if (NumOfBytes == ENumOfUtf8Bytes::Three)
        {
            ++Utf8Sequence; // Point to the start of the next UTF8 sequence
            return
                ((FirstByte      & 0b0000'1111) << 12)      |
                ((SecondByte     & 0b0011'1111) << 6)       |
                 (ThirdByte      & 0b0011'1111);
        }

        unsigned char FourthByte = *(++Utf8Sequence);
        if (FourthByte == 0)
        {
            return 0;
        }

        ++Utf8Sequence; // Point to the start of the next UTF8 sequence
        return
            ((FirstByte         & 0b0000'0111) << 18)   |
            ((SecondByte        & 0b0011'1111) << 12)   |
            ((ThirdByte         & 0b0011'1111) << 6)    |
             (FourthByte        & 0b0011'1111);
    }
}

FUtf8String::FUtf8String(const char* Str)
    : Data(Str)
{}

int32_t FUtf8String::Len() const
{
    return static_cast<int32_t>(Data.size());
}

int32_t FUtf8String::CodePointsLen() const
{
    if (Len() == 0)
    {
        return 0;
    }

    int32_t TotalCodePoints = 0;
    const unsigned char* Utf8Str = GetRawData();
    while (NextCodepointFromUtf8Sequence(Utf8Str))
    {
        ++TotalCodePoints;
    }
    return TotalCodePoints;
}

bool FUtf8String::IsMultiByte() const
{
    const unsigned char* Utf8Str = GetRawData();
    while (*Utf8Str != 0)
    {
        char32_t UnicodeCodePoint = NextCodepointFromUtf8Sequence(Utf8Str);
        if (UnicodeCodePoint >= 0x1'0000)
        {
            return true;
        }
    }

    return false;
}

const char* FUtf8String::operator*() const
{
    return Data.c_str();
}

std::u32string FUtf8String::ToUTF32() const
{
    // UTF32: https://en.wikipedia.org/wiki/UTF-32
    // UTF8: https://en.wikipedia.org/wiki/UTF-8
    // How to: https://stackoverflow.com/questions/73758747/looking-for-the-description-of-the-algorithm-to-convert-utf8-to-utf16
    // How to: https://stackoverflow.com/questions/148403/utf8-to-from-wide-char-conversion-in-stl/148766#148766
    // Each 32-bit value in UTF-32 represents one Unicode code point and is exactly equal to that code point's numerical value.

    // The first 128 code points (ASCII) need 1 byte. The next 1,920 code points need two bytes to encode, which
    // covers the remainder of almost all Latin-script alphabets, and also IPA extensions, Greek, Cyrillic,
    // Coptic, Armenian, Hebrew, Arabic, Syriac, Thaana and N'Ko alphabets, as well as Combining Diacritical
    // Marks. Three bytes are needed for the remaining 61,440 codepoints of the Basic Multilingual Plane (BMP),

    std::u32string Utf32Output;
    if (Len() == 0)
    {
        return Utf32Output;
    }

    const unsigned char* Utf8Str = GetRawData();
    while (*Utf8Str != 0)
    {
        char32_t UnicodeCodePoint = NextCodepointFromUtf8Sequence(Utf8Str);
        Utf32Output.push_back(UnicodeCodePoint);
    }

    return Utf32Output;
}

std::u16string FUtf8String::ToUTF16() const
{
    // UTF8: https://en.wikipedia.org/wiki/UTF-8
    // UTF16: https://en.wikipedia.org/wiki/UTF-16

    std::u16string Utf16Output;
    if (Len() == 0)
    {
        return Utf16Output;
    }

    // https://stackoverflow.com/questions/73758747/looking-for-the-description-of-the-algorithm-to-convert-utf8-to-utf16
    const unsigned char* Utf8Str = GetRawData();
    while (*Utf8Str != 0)
    {
        char32_t UnicodeCodePoint = NextCodepointFromUtf8Sequence(Utf8Str);
        if (UnicodeCodePoint < 0x1'0000) // 0b0001'0000'0000'0000'0000
        {
            Utf16Output.push_back(UnicodeCodePoint);
        }
        else
        {
            UnicodeCodePoint -= 0x1'0000;
            char16_t HighSurrogate = 0xd800 + ((UnicodeCodePoint >> 10) & 0x3FF);
            char16_t LowSurrogate = 0xdc00 + (UnicodeCodePoint & 0x3FF);
            Utf16Output.push_back(HighSurrogate);
            Utf16Output.push_back(LowSurrogate);
        }
    }

    return Utf16Output;
}

std::wstring FUtf8String::ToWideUTF16() const
{
    std::wstring WideUtf16Output;
    if (Len() == 0)
    {
        return WideUtf16Output;
    }

    std::u16string Utf16String = ToUTF16();
    WideUtf16Output.reserve(Utf16String.size());
    for (const char16_t& Char : Utf16String)
    {
        WideUtf16Output.push_back(Char);
    }
    return WideUtf16Output;
}

const unsigned char* FUtf8String::GetRawData() const
{
    return reinterpret_cast<const unsigned char*>(Data.c_str());
}

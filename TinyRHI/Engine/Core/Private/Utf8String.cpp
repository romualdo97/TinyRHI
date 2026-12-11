#include "Utf8String.h"

namespace
{
    enum class EUtf8SequenceSize : uint8_t
    {
        One, Two, Three, Four, Invalid
    };

    [[nodiscard]] EUtf8SequenceSize SizeOfUtf8Sequence(const unsigned char& Utf8Char)
    {
        // https://unicode.org/mail-arch/unicode-ml/y2003-m02/att-0467/01-The_Algorithm_to_Valide_an_UTF-8_String
        if (Utf8Char <= 0x7f) // 0b0111'1111
        {
            return EUtf8SequenceSize::One;
        }
        else if (Utf8Char <= 0xbf) // 0b1011'1111
        {
            return EUtf8SequenceSize::Invalid; // Not a leading UTF8 byte, possibly something went wrong reading previous sequences
        }
        else if (Utf8Char <= 0xdf) // 0b1101'1111
        {
            return EUtf8SequenceSize::Two;
        }
        else if (Utf8Char <= 0xef) // 0b1110'1111
        {
            return EUtf8SequenceSize::Three;
        }
        else if (Utf8Char <= 0xf7) // 0b1111'0111
        {
            return EUtf8SequenceSize::Four;
        }

        // Unicode 3.1 ruled out the five and six octets UTF-8 sequence as illegal although
        // previous standard / specification such as Unicode 3.0 and RFC 2279 allow the
        // five and six octets UTF-8 sequence. Therefore, we need to make sure those value are not in the UTF-8
        return EUtf8SequenceSize::Invalid;
    }

    [[nodiscard]] char32_t NextCodepointFromUtf8Sequence(const unsigned char*& Utf8Sequence)
    {
        if (*Utf8Sequence == 0)
        {
            return 0;
        }

        EUtf8SequenceSize NumOfBytes = SizeOfUtf8Sequence(*Utf8Sequence);
        if (NumOfBytes == EUtf8SequenceSize::Invalid)
        {
            return 0; // End processing
        }

        unsigned char FirstByte = *Utf8Sequence;
        if (NumOfBytes == EUtf8SequenceSize::One)
        {
            ++Utf8Sequence; // Point to the start of the next UTF8 sequence
            return FirstByte;
        }

        unsigned char SecondByte = *(++Utf8Sequence);
        if (SecondByte == 0)
        {
            return 0;
        }

        if (NumOfBytes == EUtf8SequenceSize::Two)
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

        if (NumOfBytes == EUtf8SequenceSize::Three)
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

    [[nodiscard]] char32_t NextCodepointFromUtf16Sequence(const char16_t*& Utf16Sequence)
    {
        if (*Utf16Sequence == 0)
        {
            return 0;
        }

        // Is leading element of a surrogate pair?
        char16_t FirstByte = *(Utf16Sequence);
        if (FirstByte >= 0xD800 && FirstByte <= 0xDBFF)
        {
            char16_t SecondByte = *(++Utf16Sequence);
            ++Utf16Sequence; // Point to the start of the next UTF16 sequence

            return 0x1'0000 +
                ((FirstByte & 0x3FF) << 10 |
                 (SecondByte & 0x3FF));
        }

        ++Utf16Sequence; // Point to the start of the next UTF16 sequence
        return FirstByte;
    }

    [[nodiscard]] std::string Utf32ToUtf8(const char32_t Utf32Char)
    {
        std::string Utf8Character;
        if (Utf32Char <= 0x7F) // 0b0111'1111
        {
            // 1 Byte
            Utf8Character.push_back(static_cast<char>(Utf32Char));
            return Utf8Character;
        }
        else if (Utf32Char <= 0x7FF) // 0b0111'1111'1111
        {
            // 2 bytes
            // 0b110x’xxxx , 0b10xx’xxxx
            unsigned char Byte1 = 0b1100'0000 | static_cast<unsigned char>(Utf32Char >> 6)  & 0b0001'1111;
            unsigned char Byte2 = 0b1000'0000 | static_cast<unsigned char>(Utf32Char)       & 0b0011'1111;
            Utf8Character.push_back(static_cast<char>(Byte1));
            Utf8Character.push_back(static_cast<char>(Byte2));
            return Utf8Character;
        }
        else if (Utf32Char <= 0xFFFF) // 0b1111'1111'1111'1111
        {
            // 3 bytes
            // 0b1110’xxxx , 0b10xx’xxxx , 0b10xx’xxxx
            unsigned char Byte1 = 0b1110'0000 | static_cast<unsigned char>(Utf32Char >> 12) & 0b0000'1111;
            unsigned char Byte2 = 0b1000'0000 | static_cast<unsigned char>(Utf32Char >> 6)  & 0b0011'1111;
            unsigned char Byte3 = 0b1000'0000 | static_cast<unsigned char>(Utf32Char)       & 0b0011'1111;
            Utf8Character.push_back(static_cast<char>(Byte1));
            Utf8Character.push_back(static_cast<char>(Byte2));
            Utf8Character.push_back(static_cast<char>(Byte3));
            return Utf8Character;
        }
        else if (Utf32Char <= 0x10FFFF) // 0b0001'0000'1111'1111'1111'1111
        {
            // 4 bytes
            // 0b1111’0xxx , 0b10xx’xxxx , 0b10xx’xxxx , 0b10xx’xxxx
            unsigned char Byte1 = 0b1111'0000 | static_cast<unsigned char>(Utf32Char >> 18) & 0b0000'0111;
            unsigned char Byte2 = 0b1000'0000 | static_cast<unsigned char>(Utf32Char >> 12) & 0b0011'1111;
            unsigned char Byte3 = 0b1000'0000 | static_cast<unsigned char>(Utf32Char >> 6)  & 0b0011'1111;
            unsigned char Byte4 = 0b1000'0000 | static_cast<unsigned char>(Utf32Char)       & 0b0011'1111;
            Utf8Character.push_back(static_cast<char>(Byte1));
            Utf8Character.push_back(static_cast<char>(Byte2));
            Utf8Character.push_back(static_cast<char>(Byte3));
            Utf8Character.push_back(static_cast<char>(Byte4));
            return Utf8Character;
        }

        return Utf8Character;
    }
}

#define ASSERT_WCHAR_SIZE() static_assert(sizeof(wchar_t) == 1 || sizeof(wchar_t) == 2 || sizeof(wchar_t) == 4, "Unexpected wchar_t size")

FUtf8String FUtf8String::FromWide(const wchar_t* Str)
{
    ASSERT_WCHAR_SIZE();
    if constexpr (sizeof(wchar_t) == 4)
    {
        return FromUtf32(reinterpret_cast<const char32_t*>(Str));
    }
    else if constexpr (sizeof(wchar_t) == 2)
    {
        return FromUtf16(reinterpret_cast<const char16_t*>(Str));
    }
    else if constexpr (sizeof(wchar_t) == 1)
    {
        return FUtf8String{reinterpret_cast<const char*>(Str)};
    }
}

FUtf8String FUtf8String::FromUtf32(const char32_t* Utf32Str)
{
    std::string Utf8Str;
    while (*Utf32Str != 0)
    {
        std::string Utf8Char = Utf32ToUtf8(*Utf32Str);
        ++Utf32Str;
        Utf8Str += Utf8Char;
    }
    return FUtf8String{Utf8Str.c_str()};
}

FUtf8String FUtf8String::FromUtf16(const char16_t* Utf16Str)
{
    std::string Utf8Str;
    while (*Utf16Str != 0)
    {
        char32_t Utf32Char = NextCodepointFromUtf16Sequence(Utf16Str);
        std::string Utf8Char = Utf32ToUtf8(Utf32Char);
        Utf8Str += Utf8Char;
    }
    return FUtf8String{Utf8Str.c_str()};
}

FUtf8String::FUtf8String(std::string&& Str)
    : Data(std::move(Str))
{}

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

const std::string& FUtf8String::GetString() const
{
    return Data;
}

std::u32string FUtf8String::ToUtf32() const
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

std::u16string FUtf8String::ToUtf16() const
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
            char16_t HighSurrogate = 0xd800 + ((UnicodeCodePoint >> 10) & 0x3FF); // 0x3FF == 0b0011'1111'1111
            char16_t LowSurrogate = 0xdc00 + (UnicodeCodePoint & 0x3FF);
            Utf16Output.push_back(HighSurrogate);
            Utf16Output.push_back(LowSurrogate);
        }
    }

    return Utf16Output;
}

std::wstring FUtf8String::ToWide() const
{
    ASSERT_WCHAR_SIZE();
    std::wstring WideOutput;
    if (Len() == 0)
    {
        return WideOutput;
    }

    if constexpr (sizeof(wchar_t) == 4)
    {
        std::u32string Utf32String = ToUtf32();
        WideOutput.reserve(Utf32String.size());
        for (const char32_t& Char : Utf32String)
        {
            WideOutput.push_back(Char);
        }
        return WideOutput;
    }
    else if constexpr (sizeof(wchar_t) == 2)
    {
        std::u16string Utf16String = ToUtf16();
        WideOutput.reserve(Utf16String.size());
        for (const char16_t& Char : Utf16String)
        {
            WideOutput.push_back(Char);
        }
        return WideOutput;
    }
    else if constexpr (sizeof(wchar_t) == 1)
    {
        WideOutput.reserve(Data.size());
        for (const char& Char : Data)
        {
            WideOutput.push_back(Char);
        }
        return WideOutput;
    }
}

std::vector<FUtf8String> FUtf8String::Split(const FUtf8String& Delimiter) const
{
    std::vector<FUtf8String> Tokens;
    size_t Last = 0, Next = 0;
    while ((Next = Data.find(Delimiter.Data, Last)) != std::string::npos)
    {
        Tokens.emplace_back(Data.substr(Last, Next - Last));
        Last = Next + 1;
    }

    Tokens.emplace_back(Data.substr(Last));
    return Tokens;
}

const unsigned char* FUtf8String::GetRawData() const
{
    return reinterpret_cast<const unsigned char*>(Data.c_str());
}

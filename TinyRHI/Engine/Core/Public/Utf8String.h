#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "Platform.h"

/**
 * UTF-8 encoded string
 */
class FUtf8String
{
public:
    /** Create a UTF8 string from a UTF8, UTF16 or UTF32 string depending on if size of wchar_t is 1, 2 or 4 bytes respectively */
    MODULE_API static FUtf8String FromWide(const wchar_t* Str);

    /** Create a UTF8 string from a UTF32 string */
    MODULE_API static FUtf8String FromUtf32(const char32_t* Str);

    /** Create a UTF8 string from a UTF16 string */
    MODULE_API static FUtf8String FromUtf16(const char16_t* Str);

    /** Default constructor */
    MODULE_API FUtf8String() = default;

    /** construct from a cpp string, assumed to be UTF-8 */
    MODULE_API explicit FUtf8String(std::string&& Str);

    /** Construct a UTF-8 string */
    MODULE_API explicit FUtf8String(const char* Str);

    /** Num of characters in the string (no Unicode codepoints) */
    [[nodiscard]] MODULE_API int32_t Len() const;

    /** Num of Unicode codepoints */
    [[nodiscard]] MODULE_API int32_t CodePointsLen() const;

    /** If true, then this string contains codepoints outside the ASCII range i.e. [0, 127] which require multiple byts to be encoded */
    [[nodiscard]] MODULE_API bool IsMultiByte() const;

    /** Null terminated UTF8 string */
    [[nodiscard]] MODULE_API const char* operator*() const;

    /** Inner string that contains the UTF8 characters */
    [[nodiscard]] MODULE_API const std::string& GetString() const;

    /** Converts to a string of UTF32 or USC4, where each element is equivalent to a Unicode codepoint */
    [[nodiscard]] MODULE_API std::u32string ToUtf32() const;

    /** Converts to a string of UTF16 */
    [[nodiscard]] MODULE_API std::u16string ToUtf16() const;

    /**
     * Returns the UTF16 representation of this string if the platform size of wchar_t is 2,
     * Returns the UTF32 representation of this string if the platform size of wchar_t is 4,
     * this is mostly intended for usage in some APIs that require it like Win32,
     * but it's not safe in a cross-platform environment as the size can be different,
     * e.g. 2 bytes in Win, 4 bytes in Unix, so avoid as much as possible unless you know what you're doing.
     */
	[[nodiscard]] MODULE_API std::wstring ToWide() const;

    /** Split the string by a delimiter */
    [[nodiscard]] MODULE_API std::vector<FUtf8String> Split(const FUtf8String& Delimiter) const;

private:
    /** The data as an unsigned char for bitwise manipulation */
    [[nodiscard]] const unsigned char* GetRawData() const;

private:
    std::string Data;
};

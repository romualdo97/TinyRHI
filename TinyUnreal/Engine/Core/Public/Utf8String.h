#pragma once
#include <cstdint>
#include <string>

/**
* UTF-8 encoded string
*/
class FUtf8String
{
public:
    /** Construct a UTF-8 string */
    explicit FUtf8String(const char* Str);

    /** Num of characters in the string (no Unicode codepoints) */
    [[nodiscard]] int32_t Len() const;

    /** Num of Unicode codepoints */
    [[nodiscard]] int32_t CodePointsLen() const;

    /** If true, then this string contains codepoints outside the ASCII range i.e. [0, 127] */
    [[nodiscard]] bool IsMultiByte() const;

    /** Null terminated UTF8 string */
    [[nodiscard]] const char* operator*() const;

    /** Converts to a string of UTF32 or USC4, where each element is equivalent to a Unicode codepoint */
    [[nodiscard]] std::u32string ToUTF32() const;

    /** Converts to a string of UTF16 */
    [[nodiscard]] std::u16string ToUTF16() const;

    /**
     * Returns the UTF16 representation of this string in a wchar_t,
     * this is mostly intended for usage in some APIs that require it like Win32,
     * but it's not safe in a cross-platform environment as the size can be different,
     * e.g. 2 bytes in Win, 4 bytes in Unix, so avoid as much as possible unless you know what you're doing.
     */
    [[nodiscard]] std::wstring ToWideUTF16() const;

private:
    /** The data as an unsigned char for bitwise manipulation */
    [[nodiscard]] const unsigned char* GetRawData() const;

private:
    std::string Data;
};

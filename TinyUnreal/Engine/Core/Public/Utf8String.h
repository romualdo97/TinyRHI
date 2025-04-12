#pragma once
 #include <cstdint>
 #include <string>

/**
 * UTF-8 encoded string that can easily be converted to UTF-16
 */
 class FString
 {
    /** Construct a UTF-8 string */
     explicit FString(const char* Str);

     /** Num of characters in the string (no Unicode codepoints) */
     [[nodiscard]] int32_t Len() const;

     /** Null terminated string */
     [[nodiscard]] const char* operator*() const;

     // [[nodiscard]] const char* operator*() const;

 private:
     std::string Data;
 };

#include <string>
#include "Misc/Parse.h"
#include "Utf8String.h"

bool FParse::Value(const FUtf8String& Cmd, const FUtf8String& Match, bool& OutValue)
{
    const std::string& CmdString = Cmd.GetString();
    const std::string& MatchString = Match.GetString();
    std::size_t Found = CmdString.find(MatchString);
    OutValue = Found != std::string::npos;
    return OutValue;
}

bool FParse::Value(const FUtf8String& Cmd, const FUtf8String& Match, FUtf8String& OutValue)
{
    const std::string& CmdString = Cmd.GetString();
    const std::string& MatchString = Match.GetString();
    std::size_t Found = CmdString.find(MatchString);
    if (Found == std::string::npos)
    {
        return false;
    }

    // Allows -ArgName or -ArgName=
    std::size_t StartValueIndex = Found + MatchString.size();
    const bool bStartMarkFound =
        CmdString[StartValueIndex] == '=' ||
        (++StartValueIndex < CmdString.size() && CmdString[StartValueIndex] == '=');
    if (!bStartMarkFound)
    {
        return false;
    }

    ++StartValueIndex;
    if (StartValueIndex >= CmdString.size())
    {
        return false;
    }

    const bool bAllowsWhitespace = CmdString[StartValueIndex] == '"';
    if (bAllowsWhitespace)
    {
        ++StartValueIndex;
    }

    std::size_t EndValueIndex = 0;
    for (std::size_t CharacterIndex = StartValueIndex;
        CharacterIndex < CmdString.length();
        ++CharacterIndex)
    {
        if (CmdString[CharacterIndex] == '"' || (!bAllowsWhitespace && CmdString[CharacterIndex] == 0x20))
        {
            break;
        }

        EndValueIndex = CharacterIndex;
    }

    OutValue = FUtf8String{ CmdString.substr(StartValueIndex, (EndValueIndex - StartValueIndex) + 1).c_str() };
    return true;
}

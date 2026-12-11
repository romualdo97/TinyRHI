#include "Logs.h"

#include <vector>
#include <windows.h>

FLogSettings::FLogSettings()
{
    // TODO: Make portable and move to a FArguments class
    char* CmdArgs = GetCommandLineA();

    std::vector<const char*> Tokens;
    
    const char* Token = strtok_s(CmdArgs, " ", &CmdArgs);
    Tokens.push_back(Token);
    while (Token)
    {
        Token = strtok_s(nullptr, " ", &CmdArgs);
        if (Token)
        {
            Tokens.push_back(Token);            
        }
    }

    for (const char* CurrToken : Tokens)
    {
        if (_strcmpi(CurrToken, "-Log") == 0)
        {
            bIsLogEnabled = true;
            break;
        }
    }
}

const FLogSettings GInternalLogSettings{};

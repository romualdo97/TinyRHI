#include <Utf8String.h>
#include <Logging/Log.h>
#include <Logging/Log.h>
#include <Misc/CommandLine.h>
#include <Misc/Parse.h>

#include "CoreGlobals.h"
#include "GenericPlatform/GenericApplication.h"
#include "GenericPlatform/GenericWindow.h"
#include "GenericPlatform/GenericWindowDefinition.h"
#include "HAL/PlatformApplicationMisc.h"

std::shared_ptr<FGenericWindowDefinition> MakeDefaultDefinition()
{
    return std::make_shared<FGenericWindowDefinition>(
        FGenericWindowDefinition
        {
            .XDesiredPositionOnScreen = 20,
            .YDesiredPositionOnScreen = 0,
            .WidthDesiredOnScreen = 480,
            .HeightDesiredOnScreen = 800,

            .HasOSWindowBorder = true,
            .HasCloseButton = true,
            .SupportsMinimize = true,
            .SupportsMaximize = true,

            .Title = FUtf8String{"Hello unicode ∃y ∀x ¬(x ≺ y)! 😀😍🤪"}
        });
}

int main(int32_t ArgCount, char** Args)
{
    {
        // -HelloWorld -Another=Example -Why=\"Not this\"
        FCommandLine::InitializeFromMain(ArgCount, Args);

        bool bHasHelloWorld = false;
        FParse::Value(FCommandLine::Get(), FUtf8String{"-HelloWorld"}, bHasHelloWorld);

        FUtf8String Another{""};
        FParse::Value(FCommandLine::Get(), FUtf8String{"-Another"}, Another);

        FUtf8String Why{""};
        FParse::Value(FCommandLine::Get(), FUtf8String{"-Why"}, Why);
    }

    {
        FLogger::Initialize();

        FLogCategoryId HelloWindowLog = FLogger::GetCategory(FUtf8String("HelloWindow"));
        TINY_LOG(HelloWindowLog, ELogVerbosity::Error, "Hello Error!\n");
        TINY_LOG(HelloWindowLog, ELogVerbosity::Log, "Hello Log\n");
        TINY_LOG(HelloWindowLog, ELogVerbosity::Verbose, "Hello Verbose\n");
    }

    {
        FUtf8String Utf16ToUtf8 = FUtf8String::FromUtf16(u"Hello World! ñ 😀😍🤪");
        std::u32string Utf32String = Utf16ToUtf8.ToUtf32();
    }

    {
        FUtf8String MyString{"😀😍🤪!"};
        std::u32string Utf32String = MyString.ToUtf32();
        std::u16string Utf16String = MyString.ToUtf16();
        std::wstring WideString = MyString.ToWide();
        bool bIsMultiByte = MyString.IsMultiByte();
        int32_t TotalBytes = MyString.Len();
        int32_t CodePointsLen = MyString.CodePointsLen();
    }

    std::shared_ptr<FGenericApplication> Application = FPlatformApplicationMisc::CreateApplication();
    std::shared_ptr<FGenericWindow> Window = Application->MakeWindow();
    Application->InitializeWindow(
        Window, // Window
        MakeDefaultDefinition(), // InDefinition
        nullptr, // InParent
        true); // bShowImmediately

    while (!IsEngineExitRequested())
    {
        FPlatformApplicationMisc::PumpMessages(true);
    }

    return 0;
}

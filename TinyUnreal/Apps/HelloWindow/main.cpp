#include <thread>
#include <Utf8String.h>
#include <Logging/Log.h>
#include <Logging/Log.h>
#include <Misc/CommandLine.h>
#include <Misc/Parse.h>

#include "CoreGlobals.h"
#include "GenericPlatform/GenericApplication.h"
#include "GenericPlatform/GenericWindow.h"
#include "GenericPlatform/GenericWindowDefinition.h"
#include "HAL/PlatformTLS.h"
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
    // Command line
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

    // Logger
    {
        FLogger::Initialize();

        FLogCategoryId HelloWindowLog = FLogger::GetCategory(FUtf8String("HelloWindow"));
        TINY_LOG(HelloWindowLog, ELogVerbosity::Error, "Hello Error!\n");
        TINY_LOG(HelloWindowLog, ELogVerbosity::Log, "Hello Log\n");
        TINY_LOG(HelloWindowLog, ELogVerbosity::Verbose, "Hello Verbose\n");
    }

    // Thread local storage
    {
        FLogCategoryId HelloWindowLog = FLogger::GetCategory(FUtf8String("HelloWindow"));
        TINY_LOG(
            HelloWindowLog,
            ELogVerbosity::Log,
            "ThreadId (%d) | std::thread_id (%llu)\n",
            FPlatformTLS::GetCurrentThreadId(),
            std::hash<std::thread::id>{}(std::this_thread::get_id()));

        uint32_t TlsIndex = FPlatformTLS::AllocTlsSlot();
        FPlatformTLS::SetTlsValue(TlsIndex, (void*)4);
        TINY_LOG(
            HelloWindowLog,
            ELogVerbosity::Log,
            "TLS Index (%d) at Thread Id (%d) has value (%p)\n",
            TlsIndex,
            FPlatformTLS::GetCurrentThreadId(),
            FPlatformTLS::GetTlsValue(TlsIndex));

        std::thread Thread([TlsIndex, HelloWindowLog]()
        {
            TINY_LOG(
                HelloWindowLog,
                ELogVerbosity::Log,
                "Another ThreadId (%d) | std::thread_id (%llu)\n",
                FPlatformTLS::GetCurrentThreadId(),
                std::hash<std::thread::id>{}(std::this_thread::get_id()));

            FPlatformTLS::SetTlsValue(TlsIndex, (void*)7);
            TINY_LOG(
                HelloWindowLog,
                ELogVerbosity::Log,
                "TLS Index (%d) at Thread Id (%d) has value (%p)\n",
                TlsIndex,
                FPlatformTLS::GetCurrentThreadId(),
                FPlatformTLS::GetTlsValue(TlsIndex));
        });
        Thread.join();
        FPlatformTLS::FreeTlsSlot(TlsIndex);
    }

    // UTF16 to UTF32
    {
        FUtf8String Utf16ToUtf8 = FUtf8String::FromUtf16(u"Hello World! ñ 😀😍🤪");
        std::u32string Utf32String = Utf16ToUtf8.ToUtf32();
    }

    // UTF8 to UTF32, UTF16 and wchar_t
    {
        FUtf8String MyString{"😀😍🤪!"};
        std::u32string Utf32String = MyString.ToUtf32();
        std::u16string Utf16String = MyString.ToUtf16();
        std::wstring WideString = MyString.ToWide();
        bool bIsMultiByte = MyString.IsMultiByte();
        int32_t TotalBytes = MyString.Len();
        int32_t CodePointsLen = MyString.CodePointsLen();
    }

    // Basic window
    {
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
    }

    return 0;
}

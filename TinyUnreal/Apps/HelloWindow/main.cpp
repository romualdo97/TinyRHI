#include <thread>
#include "CoreGlobals.h"
#include "Utf8String.h"
#include "GenericPlatform/GenericApplication.h"
#include "GenericPlatform/GenericWindow.h"
#include "GenericPlatform/GenericWindowDefinition.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Templates/MemoryOps.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTLS.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Logging/Log.h"
#include "Templates/AlignmentTemplates.h"
#include "Templates/AndOrNot.h"

namespace
{
    FLogCategoryId LogHelloWindow = FLogger::GetCategory(FUtf8String("HelloWindow"));
}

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

struct TrueType
{
	constexpr static bool Value = true;
};

struct FalseType
{
	constexpr static bool Value = false;
};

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

        TINY_LOG(LogHelloWindow, ELogVerbosity::Error, "Hello Error!");
        TINY_LOG(LogHelloWindow, ELogVerbosity::Log, "Hello Log");
        TINY_LOG(LogHelloWindow, ELogVerbosity::Verbose, "Hello Verbose");
    }

	{
    	int Result = TNot<TOr<FalseType, TrueType, FalseType>>::Value;
    	TINY_LOG(LogHelloWindow, ELogVerbosity::Log, "Result[%d]", Result);
	}

	{
    	FPlatformMemoryConstants Constants = FPlatformMemory::GetConstants();
    	TINY_LOG(LogHelloWindow, ELogVerbosity::Log, "Constants");
	}

    // Thread local storage
    {
        TINY_LOG(
            LogHelloWindow,
            ELogVerbosity::Log,
            "ThreadId (%d) | std::thread_id (%llu)",
            FPlatformTLS::GetCurrentThreadId(),
            std::hash<std::thread::id>{}(std::this_thread::get_id()));

        uint32_t TlsIndex = FPlatformTLS::AllocTlsSlot();
        FPlatformTLS::SetTlsValue(TlsIndex, (void*)4);
        TINY_LOG(
            LogHelloWindow,
            ELogVerbosity::Log,
            "TLS Index (%d) at Thread Id (%d) has value (%p)",
            TlsIndex,
            FPlatformTLS::GetCurrentThreadId(),
            FPlatformTLS::GetTlsValue(TlsIndex));

        std::thread Thread([TlsIndex]()
        {
            TINY_LOG(
                LogHelloWindow,
                ELogVerbosity::Log,
                "Another ThreadId (%d) | std::thread_id (%llu)",
                FPlatformTLS::GetCurrentThreadId(),
                std::hash<std::thread::id>{}(std::this_thread::get_id()));

            FPlatformTLS::SetTlsValue(TlsIndex, (void*)7);
            TINY_LOG(
                LogHelloWindow,
                ELogVerbosity::Log,
                "TLS Index (%d) at Thread Id (%d) has value (%p)",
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

	// Alignment
    {
    	int32_t Value = 0;
    	uint64_t AlignmentRequired = 4;
	    int32_t Alignment = Align(Value, AlignmentRequired);
    	TINY_LOG(
			LogHelloWindow,
			ELogVerbosity::Log,
			"Value: %d, Alignment: %d",
			Value,
			Alignment);
    }

	// Default construct
	{
    	constexpr size_t BufferSize = 24;
    	void* Buffer = malloc(BufferSize);

    	DefaultConstructItems<char>(Buffer, BufferSize);

    	struct FMyStruct
    	{
    		char A = 1;
    		char B = 2;
    		char C = 4;
    		char D = 8;
    	};
    	DefaultConstructItems<FMyStruct>(Buffer, BufferSize / sizeof(FMyStruct));

    	free(Buffer);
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

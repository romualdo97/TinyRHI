#include "GenericPlatform/GenericPlatformProcess.h"

#include "CoreLogs.h"
#include "Misc/CommandLine.h"
#include "Misc/EventPool.h"
#include "Misc/LazySingleton.h"
#include "Misc/Parse.h"

#ifndef DEFAULT_THREADING_SUPPORT
	// romu: Unreal calls this DEFAULT_NO_THREADING, renamed to avoid "negated logic" when used
	// By default we assume the platform supports multithreading
	#define DEFAULT_THREADING_SUPPORT 1
#endif

// ========================================
// Threads
// ========================================

FRunnableThread* FGenericPlatformProcess::CreateRunnableThread()
{
	// Not implemented cross-platform. Each platform may or may not choose to implement this.
	return nullptr;
}

void FGenericPlatformProcess::SetThreadAffinityMask(uint64_t AffinityMask)
{
	// Not implemented cross-platform. Each platform may or may not choose to implement this.
}

void FGenericPlatformProcess::SetThreadPriority(EThreadPriority NewPriority)
{
	// Not implemented cross-platform. Each platform may or may not choose to implement this.
}

void FGenericPlatformProcess::SetThreadName(const FUtf8String& ThreadName)
{
	// Not implemented cross-platform. Each platform may or may not choose to implement this.
}

// ========================================
// Events
// ========================================

FEvent* FGenericPlatformProcess::CreateSynchEvent(bool bIsManualReset)
{
	TINY_LOG(
		LogHAL,
		ELogVerbosity::Fatal,
		"FGenericPlatformProcess::CreateSynchEvent not implemented on this platform");
	return nullptr;
}

FEvent* FGenericPlatformProcess::GetSynchEventFromPool(bool bIsManualReset)
{
	return bIsManualReset ?
		TLazySingleton<TEventPool<EEventMode::ManualReset>>::Get().GetEventFromPool() :
		TLazySingleton<TEventPool<EEventMode::AutoReset>>::Get().GetEventFromPool();
}

void FGenericPlatformProcess::FlushPoolSyncEvents()
{
	TLazySingleton<TEventPool<EEventMode::ManualReset>>::Get().EmptyPool();
	TLazySingleton<TEventPool<EEventMode::AutoReset>>::Get().EmptyPool();
}

void FGenericPlatformProcess::ReturnSynchEventToPool(FEvent* Event)
{
	if (!Event)
	{
		return;
	}

	if (Event->IsManualReset())
	{
		TLazySingleton<TEventPool<EEventMode::ManualReset>>::Get().ReturnToPool(Event);
	}
	else
	{
		TLazySingleton<TEventPool<EEventMode::AutoReset>>::Get().ReturnToPool(Event);
	}
}

bool FGenericPlatformProcess::SupportsMultithreading()
{
	if (!FCommandLine::IsInitialized())
	{
		// If we don't know yet -- return the default setting
		return DEFAULT_THREADING_SUPPORT;
	}

	#if DEFAULT_THREADING_SUPPORT
	static bool bSupportsMultithreading = !FParse::Value(FCommandLine::Get(), FUtf8String{"-NoThreading"});
	#else
	static bool bSupportsMultithreading = FParse::Value(FCommandLine::Get(), FUtf8String{"-Threading"});
	#endif
	
	return bSupportsMultithreading;
}

#include "GenericPlatform/GenericPlatformProcess.h"

#include "CoreLogs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#ifndef DEFAULT_THREADING_SUPPORT
	// romu: Unreal calls this DEFAULT_NO_THREADING, renamed to avoid "negated logic" when used
	// By default we assume the platform supports multithreading
	#define DEFAULT_THREADING_SUPPORT 1
#endif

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
	// TODO
	TINY_LOG(
		LogHAL,
		ELogVerbosity::Fatal,
		"FGenericPlatformProcess::GetSynchEventFromPool not implemented on this platform");
	return nullptr;
}

void FGenericPlatformProcess::FlushPoolSyncEvents()
{
	// TODO
	TINY_LOG(
		LogHAL,
		ELogVerbosity::Fatal,
		"FGenericPlatformProcess::FlushPoolSyncEvents not implemented on this platform");
}

void FGenericPlatformProcess::ReturnSynchEventToPool(FEvent* Event)
{
	// TODO
	TINY_LOG(
		LogHAL,
		ELogVerbosity::Fatal,
		"FGenericPlatformProcess::ReturnSynchEventToPool not implemented on this platform");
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

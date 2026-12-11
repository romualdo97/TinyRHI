#include "Windows/WindowsPlatformTLS.h"
#include "Windows/MinWindows.h"

// Windows allows between min 64 indices and no more than 1088, Unreal editor created their own TLS implementation here
// because it hit the max limit, but it's only used in editor
// https://learn.microsoft.com/en-us/windows/win32/procthread/using-thread-local-storage
// https://learn.microsoft.com/en-us/windows/win32/procthread/thread-local-storage

uint32_t FWindowsPlatformTLS::GetCurrentThreadId()
{
    return ::GetCurrentThreadId();
}

uint32_t FWindowsPlatformTLS::AllocTlsSlot()
{
    return ::TlsAlloc();
}

void FWindowsPlatformTLS::SetTlsValue(uint32_t SlotIndex, void* Value)
{
    ::TlsSetValue(SlotIndex, Value);
}

void* FWindowsPlatformTLS::GetTlsValue(uint32_t SlotIndex)
{
    return ::TlsGetValue(SlotIndex);
}

void FWindowsPlatformTLS::FreeTlsSlot(uint32_t SlotIndex)
{
    ::TlsFree(SlotIndex);
}

#include "CoreLogs.h"

FLogCategoryId LogHAL = FLogger::GetCategory(FUtf8String{"LogHAL"});
FLogCategoryId LogCore = FLogger::GetCategory(FUtf8String{"LogCore"});
FLogCategoryId LogMemory = FLogger::GetCategory(FUtf8String{"LogMemory"});
FLogCategoryId LogWindows = FLogger::GetCategory(FUtf8String{"LogWindows"});
FLogCategoryId LogLockFreeList = FLogger::GetCategory(FUtf8String{"LogLockFreeList"});
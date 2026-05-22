#include "CoreLogs.h"

FLogCategoryId LogHAL = FLogger::GetCategory(FUtf8String{"HAL"});
FLogCategoryId LogCore = FLogger::GetCategory(FUtf8String{"Core"});
FLogCategoryId LogMemory = FLogger::GetCategory(FUtf8String{"Memory"});
FLogCategoryId LogWindows = FLogger::GetCategory(FUtf8String{"Windows"});
# Command Line Args

## -Log
Enables logging

## -LogCmds
Control verbosity of a log category, e.g.

```
-LogCmds="LogCategoryA LogVerbosityA, LogCategoryB LogVerbosityB"
```

### Configurable log verbosity are

- NoLogging
- Warning
- Log
- Verbose

The default verbosity of any LogCategory is `Log` (the verbosity when no explicit cmd arg for the given category is provided).

### Existing log categories are:

#### Core
- LogWindows
- LogMemory
- LogCore
- LogHAL
#### ApplicationCore
- LogApplicationCore

## -NoThreading
Disables threading, the app will be single threaded, equivalent to `-nothreading` in Unreal

## -Threading
Force platform to enable threading, useful if by default the active platform does not support threading,
equivalent to `-threading` in Unreal.

# Compile definitions per target

## Core / TLazySingleton
```
DISABLE_LAZY_SINGLETON_DESTRUCTION
```

Won't auto destroy the singleton object when the concrete `TLazySingleton<T>` wrapper is destroyed
#pragma once

// WIN32_LEAN_AND_MEAN excludes rarely-used services from windows headers.
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif

// The below excludes some other unused services from the windows headers -- see windows.h for details.
#ifndef NOGDICAPMASKS
    #define NOGDICAPMASKS // CC_*, LC_*, PC_*, CP_*, TC_*, RC_*
#endif
//#define NOVIRTUALKEYCODES // VK_*
//#define NOWINMESSAGES // WM_*, EM_*, LB_*, CB_*
//#define NOWINSTYLES // WS_*, CS_*, ES_*, LBS_*, SBS_*, CBS_*
//#define NOSYSMETRICS // SM_*
//#define NOMENUS // MF_*
//#define NOICONS // IDI_*
//#define NOKEYSTATES // MK_*
//#define NOSYSCOMMANDS // SC_*
//#define NORASTEROPS // Binary and Tertiary raster ops
//#define NOSHOWWINDOW // SW_*

#ifndef OEMRESOURCE
    #define OEMRESOURCE // OEM Resource values
#endif

#ifndef NOATOM
    #define NOATOM // Atom Manager routines
#endif

//#define NOCLIPBOARD // Clipboard routines
//#define NOCOLOR // Screen colors
//#define NOCTLMGR // Control and Dialog routines
//#define NODRAWTEXT // DrawText() and DT_*
//#define NOGDI // All GDI #defines and routines

#ifndef NOKERNEL
    #define NOKERNEL // All KERNEL #defines and routines
#endif

//#define NOUSER // All USER #defines and routines
//#define NONLS // All NLS #defines and routines
//#define NOMB // MB_* and MessageBox()

#ifndef NOMEMMGR
    #define NOMEMMGR // GMEM_*, LMEM_*, GHND, LHND, associated routines
#endif

#ifndef NOMETAFILE
    #define NOMETAFILE // typedef METAFILEPICT
#endif

#ifndef NOMINMAX
    #define NOMINMAX // Macros min(a,b) and max(a,b)
#endif

//#define NOMSG // typedef MSG and associated routines

#ifndef NOOPENFILE
    #define NOOPENFILE // OpenFile(), OemToAnsi, AnsiToOem, and OF_*
#endif

#ifndef NOSCROLL
    #define NOSCROLL // SB_* and scrolling routines
#endif

#ifndef NOSERVICE
    #define NOSERVICE // All Service Controller routines, SERVICE_ equates, etc.
#endif

#ifndef NOSOUND
    #define NOSOUND // Sound driver routines
#endif

//#define NOTEXTMETRIC // typedef TEXTMETRIC and associated routines
//#define NOWH // SetWindowsHook and WH_*
//#define NOWINOFFSETS // GWL_*, GCL_*, associated routines

#ifndef NOCOMM
    #define NOCOMM // COMM driver routines
#endif

#ifndef NOKANJI
    #define NOKANJI // Kanji support stuff.
#endif

#ifndef NOHELP
    #define NOHELP // Help engine interface.
#endif

#ifndef NOPROFILER
    #define NOPROFILER // Profiler interface.
#endif

#ifndef NODEFERWINDOWPOS
    #define NODEFERWINDOWPOS // DeferWindowPos routines
#endif

#ifndef NOMCX
    #define NOMCX // Modem Configuration Extensions
#endif

#ifndef NOCRYPT
    #define NOCRYPT
#endif

#ifndef NOTAPE
    #define NOTAPE
#endif

#ifndef NOIMAGE
    #define NOIMAGE
#endif

#ifndef NOPROXYSTUB
    #define NOPROXYSTUB
#endif

#ifndef NORPC
    #define NORPC
#endif

// Finally now we can include windows.h
#include <Windows.h>
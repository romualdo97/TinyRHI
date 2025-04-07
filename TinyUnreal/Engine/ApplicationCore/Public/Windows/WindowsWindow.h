#include "Platform.h"

/**
 * A platform specific implementation of FNativeWindow.
 * Native Windows provide platform-specific backing for and are always owned by an SWindow.
 */
class FWindowsWindow
{
public:
    /** Win32 requirement: see CreateWindowEx and RegisterClassEx. */
    static MODULE_API const char AppWindowClass[];
};

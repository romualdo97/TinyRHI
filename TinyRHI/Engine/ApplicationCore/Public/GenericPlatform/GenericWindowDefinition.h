#pragma once

#include <Utf8String.h>

/** Configures a window */
struct FGenericWindowDefinition
{
    /** The initially desired horizontal screen position */
    float XDesiredPositionOnScreen{ 0 };
    /** The initially desired vertical screen position */
    float YDesiredPositionOnScreen{ 0 };

    /** The initially desired width */
    float WidthDesiredOnScreen{ 640 };
    /** The initially desired height */
    float HeightDesiredOnScreen{ 480 };

    /** True if the window is using the os window border instead of a slate created one */
    bool HasOSWindowBorder{ true };
    /** True if this window displays an enabled close button on the toolbar area */
    bool HasCloseButton{ true };
    /** True if this window displays an enabled minimize button on the toolbar area */
    bool SupportsMinimize{ true };
    /** True if this window displays an enabled maximize button on the toolbar area */
    bool SupportsMaximize{ true };

    /** the title of the window, full discussion of string vs wstring at https://stackoverflow.com/questions/402283/stdwstring-vs-stdstring */
    FUtf8String Title{"Untitled 🤪"};
};

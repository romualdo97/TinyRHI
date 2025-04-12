#pragma once

#include <string>

/** Configures a window */
struct FGenericWindowDefinition
{
    /** The initially desired horizontal screen position */
    float XDesiredPositionOnScreen;
    /** The initially desired vertical screen position */
    float YDesiredPositionOnScreen;

    /** The initially desired width */
    float WidthDesiredOnScreen;
    /** The initially desired height */
    float HeightDesiredOnScreen;

    /** True if the window is using the os window border instead of a slate created one */
    bool HasOSWindowBorder;
    /** True if this window displays an enabled close button on the toolbar area */
    bool HasCloseButton;
    /** True if this window displays an enabled minimize button on the toolbar area */
    bool SupportsMinimize;
    /** True if this window displays an enabled maximize button on the toolbar area */
    bool SupportsMaximize;

    /** the title of the window, full discussion of string vs wstring at https://stackoverflow.com/questions/402283/stdwstring-vs-stdstring */
    std::string Title;
};

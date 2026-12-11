#pragma once

#include <cstdint>
#include "windows.h"

/**
 * Modes that an FGenericWindow can be in
 */
enum class EWindowMode : uint32_t
{
    /** The window is in true fullscreen mode */
    Fullscreen,
    /** The window has no border and takes up the entire area of the screen */
    WindowedFullscreen,
    /** The window has a border and may not take up the entire screen area */
    Windowed,

    /** The total number of supported window modes */
    NumWindowModes
};

class FGenericApp
{
public:
    static bool HasRequestedExit();
    static bool IsMinimized();
    static void RequestExit();
    static void PumpMessages(); // Unreal does this in GenericApplication

    static void SetWindowSizeChangedCallback(void(*Callback)(int32_t, int32_t, bool));
};

/** Handles creating of a windows, it should be a base class from which specific platform implements, for now it only handles Windows */
class FGenericWindow // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FGenericWindow();
    ~FGenericWindow();
    void Initialize();
    void Destroy();
    void Show();
    void* GetOSWindowHandle() const { return HWnd; }
private:
    HWND HWnd;
};

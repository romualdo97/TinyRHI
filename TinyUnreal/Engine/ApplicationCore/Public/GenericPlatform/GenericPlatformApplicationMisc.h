#pragma once

#include <memory>
#include <Platform.h>

class FGenericApplication;

/**
 * Each operating system has their own abstraction around the concept of an "Application",
 * e.g. Win32 Windowed Application, Android Activities, Etc... this static struct provides hook points (a common interface)
 * for each platform to create and handle their system specific code.
 */
struct FGenericPlatformApplicationMisc
{
    /**
     * Creates an application instance.
     */
    static MODULE_API std::shared_ptr<FGenericApplication> CreateApplication();

    /**
     * Request application to minimize (goto background).
     */
    static MODULE_API void RequestMinimize();

    /**
     *	Pumps Windows messages, this is specific to Windows operating system.
     *	@param bFromMainLoop if true, this is from the main loop, otherwise we are spinning waiting for the render thread
     */
    static MODULE_API void PumpMessages(bool bFromMainLoop);
};

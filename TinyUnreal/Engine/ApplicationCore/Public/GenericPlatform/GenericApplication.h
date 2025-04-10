#pragma once

#include <memory>
#include "GenericWindow.h"
#include "Platform.h"

struct FGenericWindowDefinition;

/**
 * Generic platform application interface, each platform (i.e. Android, Windows, Linux, iOS)
 * should extend from this class to register the application into the underlying operating system and handle other
 * platform specific abstractions.
 */
class FGenericApplication
{
public:
    MODULE_API virtual ~FGenericApplication() = default;

    virtual void PumpMessages(const float TimeDelta) { }

    virtual void Tick(const float TimeDelta) { }

    virtual std::shared_ptr<FGenericWindow> MakeWindow() { return std::make_shared<FGenericWindow>(); }

    virtual void InitializeWindow(
        const std::shared_ptr<FGenericWindow>& Window,
        const std::shared_ptr<FGenericWindowDefinition>& InDefinition,
        const std::shared_ptr<FGenericWindow>& InParent,
        const bool bShowImmediately)
    { }
};

#pragma once
#include <memory>

struct FGenericWindowDefinition;

class FGenericWindow
{
public:
    virtual ~FGenericWindow() = default;

    /** Gets the OS Window handle in the form of a void pointer for other API's */
    [[nodiscard]] virtual void* GetOSWindowHandle() const {  return nullptr; };

    /** Native windows should implement this function by asking the OS to destroy OS-specific resource associated with the window (e.g. Win32 window handle) */
    virtual void Destroy() {}

    /** Native window should implement this function by performing the equivalent of the Win32 minimize-to-taskbar operation */
    virtual void Minimize() {}

    /** Native window should implement this function by performing the equivalent of the Win32 maximize operation */
    virtual void Maximize() {}

    /** return the definition describing properties of the window */
    [[nodiscard]] virtual const std::shared_ptr<FGenericWindowDefinition>& GetDefinition() const { return Definition; }

protected:
    std::shared_ptr<FGenericWindowDefinition> Definition;
};

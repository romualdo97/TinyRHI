#pragma once

class FGenericWindow
{
public:
    virtual ~FGenericWindow() = default;

    [[nodiscard]] virtual void* GetOSWindowHandle() const;
};

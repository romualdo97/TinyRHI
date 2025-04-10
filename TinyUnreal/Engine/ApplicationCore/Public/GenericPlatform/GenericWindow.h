#pragma once
#include <memory>

struct FGenericWindowDefinition;

class FGenericWindow
{
public:
    virtual ~FGenericWindow() = default;

    [[nodiscard]] virtual void* GetOSWindowHandle() const;

protected:
    std::shared_ptr<FGenericWindowDefinition> Definition;
};

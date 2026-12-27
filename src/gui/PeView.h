#pragma once

#include "common/Types.h"

#include <optional>

namespace emu {
class MemoryManager;
class ModuleManager;
struct Module;
}

namespace gui {

class PeView {
public:
    PeView(const emu::MemoryManager& memory, const emu::ModuleManager& modules);
    void setModule(const emu::Module* module);

    // Returns a guest address only when the user clicks a link.
    std::optional<emu::ptr_t> draw(bool* open = nullptr);

private:
    const emu::Module* drawModuleSelector();

    const emu::MemoryManager& memory_;
    const emu::ModuleManager& modules_;
    emu::ptr_t selectedBase_ = 0;
};

}

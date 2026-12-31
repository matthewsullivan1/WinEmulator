#pragma once

#include <array>
#include <cstdint>

#include "common/Types.h"
#include "imgui.h" // IWYU pragma: keep
#include "imgui_memory_editor.h"
#include "memory/MemoryConst.h"
#include "memory/MemoryManager.h"

namespace gui {

class MemoryView {
public:
    explicit MemoryView(emu::MemoryManager& manager);

    void draw(bool* open = nullptr);
    void goToAddress(emu::ptr_t address);

private:
    emu::MemoryManager& manager_;

    MemoryEditor editor_;
    emu::ptr_t currentAddress_ = 0;

    std::array<uint8_t, emu::PAGE_SIZE> buffer_{};
};

}

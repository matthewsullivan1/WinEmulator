#pragma once

#include "memory/MemoryManager.h"
#include "imgui.h"
#include "imgui_memory_editor.h"

#include <array>
#include <cstdint>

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

#include "MemoryView.h"

#include <cstdint>

#include "common/Types.h"
#include "common/Diagnostics.h"
#include "imgui.h"
#include "memory/MemoryConst.h"
#include "memory/MemoryManager.h"
#include "memory/MemoryTypes.h"

namespace gui {

MemoryView::MemoryView(emu::MemoryManager& manager) : manager_(manager) {
    editor_.ReadOnly = true;
}

void MemoryView::draw(bool* open) {

    const auto canReadPage = [this](emu::ptr_t base) {
        return manager_.readObject<std::uint8_t>(base).has_value();
    };

    if (ImGui::Begin("Guest Memory", open)) {
        const auto initialPage = emu::alignDown(currentAddress_, emu::PAGE_SIZE);
        const bool canGoBack = initialPage >= emu::PAGE_SIZE && canReadPage(initialPage - emu::PAGE_SIZE);

        ImGui::BeginDisabled(!canGoBack);

        if (ImGui::Button("Previous Page")) {
            currentAddress_ = initialPage - emu::PAGE_SIZE;
        }

        ImGui::EndDisabled();

        ImGui::SameLine();

        const bool canGoForward = initialPage < emu::MAX_USER_ADDRESS_EXCLUSIVE - emu::PAGE_SIZE &&
                                  canReadPage(initialPage + emu::PAGE_SIZE);

        ImGui::BeginDisabled(!canGoForward);

        if (ImGui::Button("Next Page")) {
            currentAddress_ = initialPage + emu::PAGE_SIZE;
        }

        ImGui::EndDisabled();

        const auto pageBase = emu::alignDown(currentAddress_, emu::PAGE_SIZE);
        auto status = manager_.read(
            pageBase,
            buffer_.data(),
            buffer_.size()
        );

        if (status) {
            if (pageBase != initialPage) {
                // Paging clears the previous jump without taking keyboard focus.
                editor_.HighlightMin = editor_.HighlightMax = 0;
                ImGui::SetNextWindowScroll(ImVec2(-1.0f, 0.0f));
            }
            editor_.DrawContents(
                buffer_.data(),
                buffer_.size(),
                pageBase
            );
        }
        else {
            ImGui::TextColored(
                ImVec4(1, 0.4f, 0.4f, 1),
                "Memory unavailable (%s)", emu::describe(status.error())
            );
        }
    }

    ImGui::End();
}

void MemoryView::goToAddress(emu::ptr_t address) {
    currentAddress_ = address;
    // The editor takes a byte offset within the current page buffer.
    const auto offset = address % emu::PAGE_SIZE;
    editor_.GotoAddrAndHighlight(offset, offset + 1);
}

}

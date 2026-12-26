#include "MemoryView.h"

namespace gui {

MemoryView::MemoryView(emu::MemoryManager& manager) : manager_(manager) {
    editor_.ReadOnly = true;
}

void MemoryView::draw() {

    const auto canReadPage = [this](emu::ptr_t base) {
    std::uint8_t byte;

    return manager_.read(base, &byte, 1) == emu::MemoryStatus::Success;
    };

    auto pageBase = emu::alignDown(
        currentAddress_,
        emu::PAGE_SIZE
    );

    if (ImGui::Begin("Guest Memory")) {

        const bool canGoBack = pageBase >= emu::PAGE_SIZE && canReadPage(pageBase - emu::PAGE_SIZE);

        ImGui::BeginDisabled(!canGoBack);

        if (ImGui::Button("Previous Page")) {
            goToAddress(pageBase - emu::PAGE_SIZE);
        }

        ImGui::EndDisabled();

        const bool canGoForward = pageBase < emu::MAX_USER_ADDRESS_EXCLUSIVE - emu::PAGE_SIZE && canReadPage(pageBase + emu::PAGE_SIZE);

        ImGui::BeginDisabled(!canGoForward);

        if (ImGui::Button("Next Page")) {
            goToAddress(pageBase + emu::PAGE_SIZE);
        }

        ImGui::EndDisabled();

        ImGui::SameLine();

        auto status = manager_.read(
            pageBase,
            buffer_.data(),
            buffer_.size()
        );

        if (status == emu::MemoryStatus::Success) {
            editor_.DrawContents(
                buffer_.data(),
                buffer_.size(),
                pageBase
            );
        }
        else {
            ImGui::TextColored(
                ImVec4(1, 0.4f, 0.4f, 1),
                "Memory unavailable"
            );
        }
    }

    ImGui::End();
}

void MemoryView::goToAddress(emu::ptr_t address) {
    currentAddress_ = address;
}

}

#include "PeView.h"

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <optional>
#include <type_traits>

#include "common/Types.h"
#include "common/Diagnostics.h"
#include "imgui.h"
#include "memory/MemoryManager.h"
#include "memory/MemoryTypes.h"
#include "pe/MappedPe.h"
#include "runtime/Module.h"
#include "runtime/ModuleManager.h"
#include "windows/PeStructs.h"

namespace gui {
namespace {

bool canInspect(const emu::Module* module) {
    return module && (module->state == emu::ModuleState::Mapped ||
                      module->state == emu::ModuleState::Loaded);
}

constexpr auto tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                            ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit |
                            ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_NoKeepColumnsVisible;

// All offsets in the tables are relative to the actual load address.
struct ModuleDetails {
    const emu::Module& module;
    const emu::MappedPeHeaders& headers;
    std::optional<emu::ptr_t> jump;

    void addressLink(std::size_t rva, const char* tooltip = "Show in Guest Memory") {
        if (rva >= module.sizeOfImage) {
            ImGui::TextDisabled("Outside image");
            return;
        }

        const auto address = module.baseAddress + rva;
        char label[24];
        std::snprintf(label, sizeof(label), "0x%016llX", static_cast<unsigned long long>(address));
        if (ImGui::TextLink(label))
            jump = address;
        ImGui::SetItemTooltip("%s", tooltip);
    }

    template <typename T>
    void drawField(const char* name, std::size_t rva, T value) {
        using U = std::make_unsigned_t<T>;
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(name);
        ImGui::TableNextColumn();
        ImGui::Text("0x%04zX", rva);
        ImGui::TableNextColumn();
        addressLink(rva);
        ImGui::TableNextColumn();
        ImGui::Text("%zu", sizeof(T));
        ImGui::TableNextColumn();
        ImGui::Text("0x%0*llX", static_cast<int>(sizeof(T) * 2),
                    static_cast<unsigned long long>(static_cast<U>(value)));
    }

    template <typename Func>
    void drawStructure(const char* title, Func drawFields) {
        if (!ImGui::CollapsingHeader(title))
            return;
        ImGui::PushID(title);
        if (ImGui::BeginTable("Fields", 5, tableFlags)) {
            ImGui::TableSetupColumn("Field");
            ImGui::TableSetupColumn("Field RVA");
            ImGui::TableSetupColumn("Guest VA");
            ImGui::TableSetupColumn("Bytes");
            ImGui::TableSetupColumn("Value");
            ImGui::TableHeadersRow();
            drawFields();
            ImGui::EndTable();
        }
        ImGui::PopID();
    }

    void draw(const emu::MemoryManager& memory);
    void drawHeaders();
    void drawDirectories();
    void drawSections(const emu::MemoryManager& memory);
};

void ModuleDetails::draw(const emu::MemoryManager& memory) {
    ImGui::TextUnformatted("Mapped base");
    ImGui::SameLine();
    addressLink(0);
    const auto entry = headers.nt.OptionalHeader.AddressOfEntryPoint;
    if (entry != 0) {
        ImGui::TextUnformatted("Entry point");
        ImGui::SameLine();
        addressLink(entry);
    }

    drawHeaders();
    drawDirectories();
    drawSections(memory);
}

void ModuleDetails::drawHeaders() {
    const auto& dos = headers.dos;
    const auto& nt = headers.nt;
    const auto ntRva = static_cast<std::size_t>(dos.e_lfanew);

    // Derive the displayed name, byte position and value from the same member.
#define PE_FIELD(object, member) \
    drawField(#member, rva + offsetof(std::remove_cvref_t<decltype(object)>, member), object.member)

    drawStructure("DOS header", [&] {
        constexpr std::size_t rva = 0;
        PE_FIELD(dos, e_magic);
        PE_FIELD(dos, e_cblp);
        PE_FIELD(dos, e_cp);
        PE_FIELD(dos, e_crlc);
        PE_FIELD(dos, e_cparhdr);
        PE_FIELD(dos, e_minalloc);
        PE_FIELD(dos, e_maxalloc);
        PE_FIELD(dos, e_ss);
        PE_FIELD(dos, e_sp);
        PE_FIELD(dos, e_csum);
        PE_FIELD(dos, e_ip);
        PE_FIELD(dos, e_cs);
        PE_FIELD(dos, e_lfarlc);
        PE_FIELD(dos, e_ovno);
        PE_FIELD(dos, e_oemid);
        PE_FIELD(dos, e_oeminfo);
        PE_FIELD(dos, e_lfanew);
    });

    drawStructure("NT signature and COFF file header", [&] {
        drawField("Signature", ntRva, nt.Signature);
        const auto& file = nt.FileHeader;
        const auto rva = ntRva + offsetof(win::IMAGE_NT_HEADERS, FileHeader);
        PE_FIELD(file, Machine);
        PE_FIELD(file, NumberOfSections);
        PE_FIELD(file, TimeDateStamp);
        PE_FIELD(file, PointerToSymbolTable);
        PE_FIELD(file, NumberOfSymbols);
        PE_FIELD(file, SizeOfOptionalHeader);
        PE_FIELD(file, Characteristics);
    });

    drawStructure("Optional header (PE32+)", [&] {
        const auto& opt = nt.OptionalHeader;
        const auto rva = ntRva + offsetof(win::IMAGE_NT_HEADERS, OptionalHeader);
        PE_FIELD(opt, Magic);
        PE_FIELD(opt, MajorLinkerVersion);
        PE_FIELD(opt, MinorLinkerVersion);
        PE_FIELD(opt, SizeOfCode);
        PE_FIELD(opt, SizeOfInitializedData);
        PE_FIELD(opt, SizeOfUninitializedData);
        PE_FIELD(opt, AddressOfEntryPoint);
        PE_FIELD(opt, BaseOfCode);
        PE_FIELD(opt, ImageBase);
        PE_FIELD(opt, SectionAlignment);
        PE_FIELD(opt, FileAlignment);
        PE_FIELD(opt, MajorOperatingSystemVersion);
        PE_FIELD(opt, MinorOperatingSystemVersion);
        PE_FIELD(opt, MajorImageVersion);
        PE_FIELD(opt, MinorImageVersion);
        PE_FIELD(opt, MajorSubsystemVersion);
        PE_FIELD(opt, MinorSubsystemVersion);
        PE_FIELD(opt, Win32VersionValue);
        PE_FIELD(opt, SizeOfImage);
        PE_FIELD(opt, SizeOfHeaders);
        PE_FIELD(opt, CheckSum);
        PE_FIELD(opt, Subsystem);
        PE_FIELD(opt, DllCharacteristics);
        PE_FIELD(opt, SizeOfStackReserve);
        PE_FIELD(opt, SizeOfStackCommit);
        PE_FIELD(opt, SizeOfHeapReserve);
        PE_FIELD(opt, SizeOfHeapCommit);
        PE_FIELD(opt, LoaderFlags);
        PE_FIELD(opt, NumberOfRvaAndSizes);
    });
#undef PE_FIELD
}

void ModuleDetails::drawDirectories() {
    if (!ImGui::CollapsingHeader("Data directories"))
        return;

    static constexpr const char* names[] = {
        "Export", "Import", "Resources", "Exception", "Certificate", "Base relocations",
        "Debug", "Architecture", "Global pointer", "TLS", "Load config", "Bound import",
        "IAT", "Delay import", "CLR", "Reserved"
    };
    static_assert(std::size(names) == win::IMAGE_NUMBEROF_DIRECTORY_ENTRIES);

    const auto& opt = headers.nt.OptionalHeader;
    if (ImGui::BeginTable("Directories", 5, tableFlags)) {
        ImGui::TableSetupColumn("Directory");
        ImGui::TableSetupColumn("RVA / file offset");
        ImGui::TableSetupColumn("Guest VA");
        ImGui::TableSetupColumn("Size");
        ImGui::TableSetupColumn("Entry VA");
        ImGui::TableHeadersRow();
        const auto entriesRva = static_cast<std::size_t>(headers.dos.e_lfanew)
                              + offsetof(win::IMAGE_NT_HEADERS, OptionalHeader)
                              + offsetof(win::IMAGE_OPTIONAL_HEADER, DataDirectory);
        for (std::size_t i = 0; i < opt.NumberOfRvaAndSizes; ++i) {
            const auto& dir = opt.DataDirectory[i];
            ImGui::TableNextRow();
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(names[i]);
            ImGui::TableNextColumn();
            ImGui::Text("0x%08X", dir.VirtualAddress);
            ImGui::TableNextColumn();
            if (dir.VirtualAddress == 0)
                ImGui::TextDisabled("-");
            else if (i == win::IMAGE_DIRECTORY_ENTRY_SECURITY)
                ImGui::TextDisabled("File only");
            else
                addressLink(dir.VirtualAddress);
            ImGui::TableNextColumn();
            ImGui::Text("0x%X", dir.Size);
            ImGui::TableNextColumn();
            addressLink(entriesRva + i * sizeof(dir), "Show this directory entry in Guest Memory");
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}

void ModuleDetails::drawSections(const emu::MemoryManager& memory) {
    if (!ImGui::CollapsingHeader("Sections", ImGuiTreeNodeFlags_DefaultOpen))
        return;

    if (ImGui::BeginTable("Section layout", 7, tableFlags)) {
        ImGui::TableSetupColumn("Section");
        ImGui::TableSetupColumn("RVA");
        ImGui::TableSetupColumn("Guest VA");
        ImGui::TableSetupColumn("Virtual size");
        ImGui::TableSetupColumn("Raw size");
        ImGui::TableSetupColumn("Flags");
        ImGui::TableSetupColumn("Header VA");
        ImGui::TableHeadersRow();

        ImGuiListClipper clipper;
        clipper.Begin(headers.nt.FileHeader.NumberOfSections);
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                const auto rva = headers.sectionTableRva + i * sizeof(win::IMAGE_SECTION_HEADER);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                auto result = memory.readObject<win::IMAGE_SECTION_HEADER>(module.baseAddress + rva);
                if (!result) {
                    ImGui::TextDisabled("Unreadable");
                    ImGui::SetItemTooltip("Section header at RVA 0x%zX (%s)", rva, emu::describe(result.error()));
                    continue;
                }

                const auto& section = *result;
                // A PE section name can fill all eight bytes with no terminator.
                ImGui::Text("%.*s", static_cast<int>(sizeof(section.Name)),
                            reinterpret_cast<const char*>(section.Name));
                ImGui::TableNextColumn();
                ImGui::Text("0x%08X", section.VirtualAddress);
                ImGui::TableNextColumn();
                ImGui::PushID(i);
                addressLink(section.VirtualAddress);
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::Text("0x%X", section.Misc.VirtualSize);
                ImGui::TableNextColumn();
                ImGui::Text("0x%X", section.SizeOfRawData);
                ImGui::TableNextColumn();
                ImGui::Text("0x%08X", section.Characteristics);
                ImGui::TableNextColumn();
                addressLink(rva, "Show this section header in Guest Memory");
            }
        }
        ImGui::EndTable();
    }
}

} // namespace

PeView::PeView(const emu::MemoryManager& memory, const emu::ModuleManager& modules)
    : memory_(memory), modules_(modules) {}

void PeView::setModule(const emu::Module* module) {
    selectedBase_ = module ? module->baseAddress : 0;
}

const emu::Module* PeView::drawModuleSelector() {
    const auto& modules = modules_.loadOrder();
    const emu::Module* selected = nullptr;
    for (const auto* module : modules) {
        if (!canInspect(module))
            continue;
        if (!selected || module->baseAddress == selectedBase_)
            selected = module;
    }

    if (!selected) {
        ImGui::TextDisabled("No mapped or loaded modules.");
        return nullptr;
    }

    if (ImGui::BeginCombo("Module", selected->name.c_str())) {
        for (const auto* module : modules) {
            if (!canInspect(module))
                continue;
            const bool current = module == selected;
            if (ImGui::Selectable(module->name.c_str(), current))
                selected = module;
            if (current)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    setModule(selected);
    return selected;
}

std::optional<emu::ptr_t> PeView::draw(bool* open) {
    std::optional<emu::ptr_t> jump;
    if (ImGui::Begin("PE View", open, ImGuiWindowFlags_HorizontalScrollbar)) {
        if (const auto* module = drawModuleSelector()) {
            const auto headers = emu::readMappedPeHeaders(memory_, *module);
            if (headers) {
                ModuleDetails details{*module, *headers, {}};
                details.draw(memory_);
                jump = details.jump;
            } else {
                ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", emu::describe(headers.error()).c_str());
            }
        }
    }
    ImGui::End();
    return jump;
}

}

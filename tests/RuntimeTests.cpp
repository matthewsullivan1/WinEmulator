#include <array>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

#include "common/Diagnostics.h"
#include "memory/MemoryConst.h"
#include "pe/MappedPe.h"
#include "runtime/RuntimeBootstrap.h"
#include "windows/ApiSetStructs.h"
#include "windows/LoaderStructs.h"
#include "windows/NtTypes.h"
#include "windows/PeStructs.h"
#include "windows/ProcessStructs.h"
#include "windows/ThreadStructs.h"

namespace {
using namespace emu;
namespace fs = std::filesystem;

// Keep the checks active in Release builds too.
#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << __FILE__ << '(' << __LINE__ << ") failed " #condition "\n"; \
        return false; \
    } \
} while (false)

bool memoryTests() {
    GuestMemory guest;
    MemoryManager memory(guest);
    constexpr auto rw = PageProtection::ReadWrite;
    auto empty = memory.reserve(0, 0, RegionType::Private, rw);
    CHECK(!empty && empty.error() == MemoryError::InvalidSize);
    auto base = memory.allocate(0, 2 * PAGE_SIZE, rw, RegionType::Private);
    CHECK(base);
    auto collision = memory.reserve(*base, PAGE_SIZE, RegionType::Private, rw);
    CHECK(!collision && collision.error() == MemoryError::AlreadyReserved);
    const auto boundary = *base + PAGE_SIZE;
    CHECK(memory.writeObject<uint32_t>(boundary - 2, 12345));
    CHECK(memory.commit(*base, PAGE_SIZE, rw));
    CHECK(memory.readObject<uint32_t>(boundary - 2) == 12345);
    auto old = memory.protect(boundary, PAGE_SIZE, PageProtection::ReadOnly);
    CHECK(old && *old == rw);
    auto denied = memory.writeObject<uint32_t>(boundary - 2, 0);
    CHECK(!denied && denied.error() == MemoryError::AccessViolation);
    CHECK(memory.readObject<uint32_t>(boundary - 2) == 12345);
    CHECK(memory.write(*base, "abc", 4));
    CHECK(memory.readString(*base, 4) == "abc");
    auto truncated = memory.readString(*base, 3);
    CHECK(!truncated && truncated.error() == MemoryError::InvalidSize);
    CHECK(memory.decommit(boundary, PAGE_SIZE));
    CHECK(memory.decommit(boundary, PAGE_SIZE));
    auto protection = memory.protect(*base, 2 * PAGE_SIZE, PageProtection::ReadOnly);
    CHECK(!protection && protection.error() == MemoryError::NotCommitted);
    CHECK(memory.writeObject<uint8_t>(*base, 1));
    auto unreadable = memory.readString(boundary, 1);
    CHECK(!unreadable && unreadable.error() == MemoryError::InvalidAddress);
    CHECK(memory.commit(*base, PAGE_SIZE * 2, rw));
    CHECK(memory.readObject<uint8_t>(*base) == 1);
    auto mixed = memory.query(*base);
    CHECK(mixed && mixed->regionSize == PAGE_SIZE * 2);
    CHECK(memory.release(*base));
    auto free = memory.query(*base);
    CHECK(free && free->state == MemoryState::Free);
    auto invalid = memory.query(MAX_USER_ADDRESS_EXCLUSIVE);
    CHECK(!invalid && invalid.error() == MemoryError::InvalidAddress);

    Process process(1);
    auto peb = process.initializePeb();
    CHECK(!peb && std::get<ProcessStatus>(peb.error()) == ProcessStatus::MissingMainModule);
    auto thread = process.createThread({});
    CHECK(!thread && thread.error().status == ThreadStatus::InvalidProcessState);
    return true;
}

// A small PE with no imports lets bootstrap run without a Windows installation.
// Tests write only under the CTest build directory and never execute the image.
bool writeImage(const fs::path& path, uint32_t entry, uint64_t stack, bool schema = false) {
    win::IMAGE_DOS_HEADER dos{};
    dos.e_magic = win::IMAGE_DOS_SIGNATURE;
    dos.e_lfanew = sizeof(dos);
    win::IMAGE_NT_HEADERS nt{};
    nt.Signature = win::IMAGE_NT_SIGNATURE;
    nt.FileHeader.Machine = win::IMAGE_FILE_MACHINE_AMD64;
    nt.FileHeader.NumberOfSections = 1;
    nt.FileHeader.SizeOfOptionalHeader = sizeof(nt.OptionalHeader);
    nt.FileHeader.Characteristics = win::IMAGE_FILE_EXECUTABLE_IMAGE;
    auto& opt = nt.OptionalHeader;
    opt.Magic = win::IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    opt.ImageBase = 0x140000000;
    opt.SectionAlignment = PAGE_SIZE;
    opt.FileAlignment = 512;
    opt.SizeOfHeaders = 512;
    opt.SizeOfImage = 2 * PAGE_SIZE;
    opt.AddressOfEntryPoint = entry;
    opt.SizeOfStackReserve = stack;
    opt.SizeOfStackCommit = PAGE_SIZE;
    win::IMAGE_SECTION_HEADER section{};
    section.VirtualAddress = PAGE_SIZE;
    section.Misc.VirtualSize = PAGE_SIZE;
    section.Characteristics = win::IMAGE_SCN_MEM_EXECUTE | win::IMAGE_SCN_MEM_READ;
    section.PointerToRawData = 512;
    section.SizeOfRawData = 512;
    std::array<char, 512> bytes{};
    if (schema) {
        std::memcpy(section.Name, ".apiset", 8);
        win::API_SET_NAMESPACE header{};
        header.Version = 6;
        header.Size = sizeof(header);
        std::memcpy(bytes.data(), &header, sizeof(header));
    }

    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&dos), sizeof(dos));
    out.write(reinterpret_cast<const char*>(&nt), sizeof(nt));
    out.write(reinterpret_cast<const char*>(&section), sizeof(section));
    out.seekp(512);
    out.write(bytes.data(), bytes.size());
    out.close();
    return out.good();
}

bool verifyProcess(Process& process) {
    const auto* image = process.modules().mainModule();
    auto* thread = process.primaryThread();
    CHECK(process.state() == ProcessState::Ready && image && thread);
    CHECK(thread->state() == ThreadState::Ready && thread->threadId() == 1);
    const auto& ctx = thread->context();
    CHECK(ctx.rip == image->entryPoint && ctx.gsBase == thread->tebAddress());
    CHECK(ctx.rsp == thread->stackBase() - 40 && ctx.rsp >= thread->stackLimit());
    auto& memory = process.memory();
    CHECK(memory.readObject<ptr_t>(ctx.rsp) == 0);
    auto region = memory.query(ctx.gsBase);
    CHECK(region && region->state == MemoryState::Committed && region->regionSize == 2 * PAGE_SIZE);
    CHECK(region->protection == PageProtection::ReadWrite);
    auto teb = memory.readObject<win::TEB>(ctx.gsBase);
    CHECK(teb && teb->NtTib.Self == ctx.gsBase);
    CHECK(teb->NtTib.StackBase == thread->stackBase() && teb->NtTib.StackLimit == thread->stackLimit());
    CHECK(teb->DeallocationStack == thread->stackReservationBase());
    CHECK(teb->ClientId.UniqueProcess == process.processId() && teb->ClientId.UniqueThread == thread->threadId());
    CHECK(teb->RealClientId.UniqueProcess == process.processId() && teb->RealClientId.UniqueThread == thread->threadId());
    CHECK(teb->ProcessEnvironmentBlock == process.pebAddress());
    CHECK(teb->StaticUnicodeString.Buffer == ctx.gsBase + offsetof(win::TEB, StaticUnicodeBuffer));
    CHECK(teb->StaticUnicodeString.Length == 0 && teb->StaticUnicodeString.MaximumLength == sizeof(teb->StaticUnicodeBuffer));
    CHECK(teb->LastErrorValue == 0 && teb->LastStatusValue == 0);
    CHECK(teb->ThreadLocalStoragePointer == 0 && teb->TlsSlots[63] == 0 && teb->TlsExpansionSlots == 0);

    // Also read fixed GS offsets independently of the C++ field names.
    CHECK(memory.readObject<ptr_t>(ctx.gsBase + 0x30) == ctx.gsBase);
    CHECK(memory.readObject<ptr_t>(ctx.gsBase + 0x60) == process.pebAddress());
    CHECK(memory.readObject<uint8_t>(ctx.gsBase + 0x1837) == 0);

    auto peb = memory.readObject<win::PEB>(teb->ProcessEnvironmentBlock);
    CHECK(peb && peb->ImageBaseAddress == image->baseAddress);
    auto ldr = memory.readObject<win::PEB_LDR_DATA>(peb->Ldr);
    CHECK(ldr && ldr->Length == sizeof(win::PEB_LDR_DATA));
    auto entry = memory.readObject<win::LDR_DATA_TABLE_ENTRY>(image->ldrEntryAddress);
    CHECK(entry && entry->DllBase == image->baseAddress && entry->EntryPoint == image->entryPoint);
    CHECK(readMappedPeHeaders(memory, *image));

    auto verifyList = [&](size_t headOffset, size_t nodeOffset) {
        const auto headAddress = peb->Ldr + headOffset;
        auto head = memory.readObject<win::LIST_ENTRY>(headAddress);
        CHECK(head);
        auto previous = headAddress;
        auto current = head->Flink;
        for (auto* module : process.modules().loadOrder()) {
            CHECK(module->state == ModuleState::Loaded);
            CHECK(current == module->ldrEntryAddress + nodeOffset);
            auto link = memory.readObject<win::LIST_ENTRY>(current);
            CHECK(link && link->Blink == previous);
            previous = current;
            current = link->Flink;
        }
        CHECK(current == headAddress && previous == head->Blink);
        return true;
    };
    CHECK(verifyList(offsetof(win::PEB_LDR_DATA, InLoadOrderModuleList),
                     offsetof(win::LDR_DATA_TABLE_ENTRY, InLoadOrderLinks)));
    CHECK(verifyList(offsetof(win::PEB_LDR_DATA, InMemoryOrderModuleList),
                     offsetof(win::LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks)));
    CHECK(verifyList(offsetof(win::PEB_LDR_DATA, InInitializationOrderModuleList),
                     offsetof(win::LDR_DATA_TABLE_ENTRY, InInitializationOrderLinks)));
    return true;
}

bool bootstrapTests() {
    const fs::path root = "test-guest";
    const auto system = root / "windows/system32";
    fs::create_directories(system);
    GuestEnvironment env;
    const auto schema = system / "apisetschema.dll";
    std::ofstream(schema, std::ios::binary).close();
    auto emptySchema = env.initialize(root);
    CHECK(!emptySchema && describe(emptySchema.error()) == "LoadSchema -> EmptyFile");
    CHECK(writeImage(schema, PAGE_SIZE, 0x10000));
    auto setup = env.initialize(root);
    CHECK(!setup && setup.error().stage == EnvironmentStage::LoadSchema);
    CHECK(describe(setup.error()).find("MissingSection") != std::string::npos);
    CHECK(writeImage(schema, PAGE_SIZE, 0x10000, true));
    CHECK(env.initialize(root));
    CHECK(writeImage(root / "valid.exe", PAGE_SIZE, 0x10000));
    CHECK(writeImage(system / "conflict.dll", PAGE_SIZE, 0x10000));
    CHECK(writeImage(root / "zero.exe", 0, 0x10000));
    CHECK(writeImage(root / "header.exe", 128, 0x10000));
    CHECK(writeImage(root / "stack.exe", PAGE_SIZE, UINT64_MAX));
    std::ofstream(root / "empty.exe", std::ios::binary).close();

    auto checkFailure = [&](std::u16string_view path, BootstrapStage stage, std::string_view reason) {
        Process p(1000);
        Loader loader(p, env);
        RuntimeBootstrap runtime(p, loader);
        auto result = runtime.initialize(path);
        CHECK(!result && result.error().stage == stage);
        CHECK(describe(result.error()).find(reason) != std::string::npos);
        CHECK(p.state() == ProcessState::Failed && !p.primaryThread());
        auto retry = runtime.initialize(u"C:\\valid.exe");
        CHECK(!retry && retry.error().stage == BootstrapStage::ValidateState);
        CHECK(p.state() == ProcessState::Failed);
        return true;
    };
    CHECK(checkFailure(u"C:\\absent.exe", BootstrapStage::LoadExecutable, "FileNotFound"));
    CHECK(checkFailure(u"C:\\empty.exe", BootstrapStage::LoadExecutable, "EmptyFile"));
    CHECK(checkFailure(u"C:\\zero.exe", BootstrapStage::ValidateImage, "InvalidEntryPoint"));
    CHECK(checkFailure(u"C:\\header.exe", BootstrapStage::ValidateImage, "NonExecutableEntryPoint"));
    CHECK(checkFailure(u"C:\\stack.exe", BootstrapStage::CreatePrimaryThread, "AddressOverflow"));

    Process p(1000);
    Loader loader(p, env);
    RuntimeBootstrap runtime(p, loader);
    CHECK(runtime.initialize(u"C:\\valid.exe"));
    CHECK(verifyProcess(p));
    auto* primary = p.primaryThread();
    const auto peb = p.pebAddress();
    auto repeated = runtime.initialize(u"C:\\valid.exe");
    CHECK(!repeated && repeated.error().stage == BootstrapStage::ValidateState);
    CHECK(std::get<BootstrapStatus>(repeated.error().cause) == BootstrapStatus::InvalidProcessState);
    CHECK(primary == p.primaryThread() && peb == p.pebAddress() && verifyProcess(p));

    // Two threads share a PEB but have independent TEBs, including the final byte on page two.
    auto second = p.createThread({primary->context().rip, 0, ALLOCATION_GRANULARITY, PAGE_SIZE});
    CHECK(second);
    const auto base = (*second)->context().gsBase;
    CHECK(base != primary->tebAddress());
    CHECK(p.memory().writeObject<uint8_t>(base + 0x1837, 0x5A));
    auto teb = p.memory().readObject<win::TEB>(base);
    CHECK(teb && teb->NtTib.Self == base && teb->ProcessEnvironmentBlock == peb);
    CHECK(teb->ClientId.UniqueThread == 2 && teb->EffectiveContainerId.Data4[7] == 0x5A);
    CHECK(p.memory().readObject<uint8_t>(primary->tebAddress() + 0x1837) == 0);

    auto missing = loader.loadModule("absent.dll");
    CHECK(!missing && missing.error().cause && std::get<FileSystemError>(*missing.error().cause) == FileSystemError::FileNotFound);
    CHECK(missing.error().module == "absent.dll");
    // The second image shares the preferred base and has no relocations.
    auto conflict = loader.loadModule("conflict.dll");
    CHECK(!conflict && conflict.error().status == LoaderStatus::ImageRelocationFailed);
    auto* failed = p.modules().findModule("conflict.dll");
    CHECK(failed && failed->state == ModuleState::Failed && !failed->baseAddress);
    auto again = loader.loadModule("conflict.dll");
    CHECK(!again && again.error().status == LoaderStatus::InvalidModuleContext);
    auto badBase = loader.getExportContext(1);
    CHECK(!badBase && badBase.error().cause && std::get<MemoryError>(*badBase.error().cause) == MemoryError::InvalidAddress);
    return true;
}

bool guestTests(const fs::path& root) {
    GuestEnvironment env;
    auto setup = env.initialize(root);
    if (!setup) std::cerr << describe(setup.error()) << '\n';
    CHECK(setup);
    for (auto contract : {"api-ms-win-core-file-l1-1-0.dll", "api-ms-win-core-synch-l1-2-0.dll",
                          "api-ms-win-core-heap-l1-1-0.dll", "api-ms-win-core-processthreads-l1-1-0.dll",
                          "api-ms-win-core-libraryloader-l1-2-0.dll"})
        CHECK(env.apiSets().resolve(contract, "test.exe"));
    auto missing = env.apiSets().resolve("api-ms-win-this-contract-does-not-exist-l1-1-0.dll", "test.exe");
    CHECK(!missing && missing.error() == ApiSetStatus::ContractNotFound);
    Process p(1000);
    Loader loader(p, env);
    RuntimeBootstrap runtime(p, loader);
    auto result = runtime.initialize(u"C:\\prog.exe");
    if (!result) std::cerr << describe(result.error()) << '\n';
    CHECK(result && p.modules().loadOrder().size() > 1);
    auto* kernel = p.modules().findModule("kernel32.dll");
    CHECK(kernel);
    auto address = loader.resolveProcAddress(kernel->baseAddress, "GetLastError");
    CHECK(address && *address != 0);
    auto forward = loader.resolveForwarder("KERNEL32.GetLastError", kernel->baseAddress);
    CHECK(forward && *forward == *address);
    auto invalid = loader.resolveForwarder("KERNEL32.#1invalid", kernel->baseAddress);
    CHECK(!invalid && invalid.error().status == LoaderStatus::InvalidForwarder);

    Process inspection(1001);
    Loader inspector(inspection, env);
    auto mapped = inspector.loadExecutable(u"C:\\prog.exe", LoadMode::MapOnly);
    CHECK(mapped && (*mapped)->state == ModuleState::Mapped && inspection.modules().loadOrder().size() == 1);

    Process dll(1002);
    Loader dllLoader(dll, env);
    RuntimeBootstrap dllRuntime(dll, dllLoader);
    auto rejected = dllRuntime.initialize(u"C:\\Windows\\System32\\apisetschema.dll");
    CHECK(!rejected && dll.state() == ProcessState::Failed && !dll.primaryThread());
    CHECK(verifyProcess(p));
    return true;
}
}

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    const std::string_view suite(argv[1]);
    if (suite == "memory") return memoryTests() ? 0 : 1;
    if (suite == "bootstrap") return bootstrapTests() ? 0 : 1;
    if (suite == "guest" && argc == 3) {
        if (!fs::exists(fs::path(argv[2]) / "windows/system32/apisetschema.dll")) return 77;
        return guestTests(argv[2]) ? 0 : 1;
    }
    return 1;
}

// Loader.cpp

#include "Loader.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <charconv>
#include <filesystem>
#include <string>
#include <utility>
#include <utf8.h>

#include "LoaderTypes.h"
#include "common/Types.h"
#include "memory/MemoryConst.h"
#include "memory/MemoryTypes.h"
#include "pe/PEFile.h"
#include "runtime/Module.h"
#include "windows/PeStructs.h"
#include "windows/WinTypes.h"

using win::IMAGE_DOS_HEADER;
using win::IMAGE_NT_HEADERS;

using win::IMAGE_DATA_DIRECTORY;
using win::IMAGE_BASE_RELOCATION;

using win::IMAGE_IMPORT_DESCRIPTOR;
using win::IMAGE_THUNK_DATA64;
using win::IMAGE_SNAP_BY_ORDINAL64;
using win::IMAGE_ORDINAL64;

using win::IMAGE_EXPORT_DIRECTORY;
using win::IMAGE_DIRECTORY_ENTRY_EXPORT;

using win::WORD;
using win::DWORD;

namespace emu {

LoaderResult<> Loader::loadImage(const PEFile& pe, Module& module, LoadMode mode) {
	module.state = ModuleState::Loading;
	auto result = mapImage(pe, module);
	if (result) result = relocateImage(pe, module);
	if (result && mode == LoadMode::Full) result = resolveImageImports(pe, module);
	if (result) result = setSectionProtections(pe, module);

	if (!result) {
		module.state = ModuleState::Failed;
		if (result.error().module.empty()) result.error().module = module.name;
		if (module.baseAddress) {
			(void)process_.memory().release(module.baseAddress);
			module.baseAddress = 0;
		}
		return result;
	}

	module.state = mode == LoadMode::MapOnly ? ModuleState::Mapped : ModuleState::Loaded;
	return {};
}

LoaderResult<> Loader::mapImage(const PEFile& pe, Module& module) {
	const auto nt = pe.ntHeaders();
	const auto& opt = nt.OptionalHeader;
	if (opt.SectionAlignment != PAGE_SIZE)
		return std::unexpected(LoaderError{LoaderStatus::UnsupportedSectionAlignment});

	auto& memory = process_.memory();
	auto base = memory.reserve(opt.ImageBase, opt.SizeOfImage, RegionType::Image, PageProtection::ReadWrite);
	if (!base && base.error() == MemoryError::AlreadyReserved)
		base = memory.reserve(0, opt.SizeOfImage, RegionType::Image, PageProtection::ReadWrite);
	if (!base) return std::unexpected(LoaderError{LoaderStatus::ImageReservationFailed, base.error()});

	// loadImage owns cleanup from this point, including failures during mapping.
	module.baseAddress = *base;
	auto result = memory.commit(*base, opt.SizeOfHeaders, PageProtection::ReadWrite);
	if (!result) return std::unexpected(LoaderError{LoaderStatus::ImageHeaderCommitFailed, result.error()});
	result = memory.write(*base, pe.data().data(), opt.SizeOfHeaders);
	if (!result) return std::unexpected(LoaderError{LoaderStatus::ImageHeaderMapFailed, result.error()});

	for (size_t i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
		auto section = pe.sectionHeader(i);
		if (!section) return std::unexpected(LoaderError{LoaderStatus::SectionReadFailed, section.error()});

		const auto dst = *base + section->VirtualAddress;
		const auto size = std::max(section->Misc.VirtualSize, section->SizeOfRawData);
		result = memory.commit(dst, size, PageProtection::ReadWrite);
		if (!result) return std::unexpected(LoaderError{LoaderStatus::ImageSectionCommitFailed, result.error()});

		if (section->SizeOfRawData) {
			auto data = pe.data().subspan(section->PointerToRawData, section->SizeOfRawData);
			result = memory.write(dst, data.data(), data.size());
			if (!result) return std::unexpected(LoaderError{LoaderStatus::ImageSectionMapFailed, result.error()});
		}
	}

	module.entryPoint = opt.AddressOfEntryPoint ? *base + opt.AddressOfEntryPoint : 0;
	module.sizeOfImage = opt.SizeOfImage;
	module.stackCommitSize = opt.SizeOfStackCommit;
	module.stackReserveSize = opt.SizeOfStackReserve;
	return {};
}

LoaderResult<> Loader::relocateImage(const PEFile& pe, Module& module) {
	const auto nt = pe.ntHeaders();
	const auto& opt = nt.OptionalHeader;
	if (module.baseAddress == opt.ImageBase) return {};

	if ((nt.FileHeader.Characteristics & win::IMAGE_FILE_RELOCS_STRIPPED) ||
		opt.NumberOfRvaAndSizes <= win::IMAGE_DIRECTORY_ENTRY_BASERELOC)
		return std::unexpected(LoaderError{LoaderStatus::ImageRelocationFailed});

	const auto dir = opt.DataDirectory[win::IMAGE_DIRECTORY_ENTRY_BASERELOC];
	if (!dir.VirtualAddress || !dir.Size)
		return std::unexpected(LoaderError{LoaderStatus::ImageRelocationFailed});

	const auto malformed = std::unexpected(LoaderError{LoaderStatus::MalformedBaseRelocationDirectory});
	if (!validImageRange(dir.VirtualAddress, dir.Size, module.sizeOfImage)) return malformed;

	auto& memory = process_.memory();
	const auto delta = module.baseAddress - opt.ImageBase;
	const auto start = module.baseAddress + dir.VirtualAddress;
	for (size_t offset = 0; offset < dir.Size; ) {
		const auto remaining = dir.Size - offset;
		if (remaining < sizeof(IMAGE_BASE_RELOCATION)) return malformed;
		auto block = memory.readObject<IMAGE_BASE_RELOCATION>(start + offset);
		if (!block) return std::unexpected(LoaderError{LoaderStatus::ImageRelocationFailed, block.error()});
		if (block->SizeOfBlock < sizeof(*block) || block->SizeOfBlock > remaining ||
			(block->SizeOfBlock - sizeof(*block)) % sizeof(WORD) != 0) return malformed;

		for (size_t pos = sizeof(*block); pos < block->SizeOfBlock; pos += sizeof(WORD)) {
			auto entry = memory.readObject<WORD>(start + offset + pos);
			if (!entry) return std::unexpected(LoaderError{LoaderStatus::ImageRelocationFailed, entry.error()});
			const auto type = *entry >> 12;
			if (type == win::IMAGE_REL_BASED_ABSOLUTE) continue;
			if (type != win::IMAGE_REL_BASED_DIR64)
				return std::unexpected(LoaderError{LoaderStatus::UnsupportedRelocationType});

			const auto rva = uint64_t(block->VirtualAddress) + (*entry & 0x0FFF);
			if (!validImageRange(rva, sizeof(uint64_t), module.sizeOfImage)) return malformed;
			const auto address = module.baseAddress + rva;
			auto value = memory.readObject<uint64_t>(address);
			if (!value) return std::unexpected(LoaderError{LoaderStatus::ImageRelocationFailed, value.error()});
			auto written = memory.writeObject(address, *value + delta);
			if (!written) return std::unexpected(LoaderError{LoaderStatus::ImageRelocationFailed, written.error()});
		}
		offset += block->SizeOfBlock;
	}
	return {};
}

LoaderResult<> Loader::resolveImageImports(const PEFile& pe, Module& currentModule) {
	const auto opt = pe.ntHeaders().OptionalHeader;
	if (opt.NumberOfRvaAndSizes <= win::IMAGE_DIRECTORY_ENTRY_IMPORT) return {};
	const auto dir = opt.DataDirectory[win::IMAGE_DIRECTORY_ENTRY_IMPORT];
	if (!dir.VirtualAddress) return {};
	if (!validImageRange(dir.VirtualAddress, dir.Size, currentModule.sizeOfImage))
		return std::unexpected(LoaderError{LoaderStatus::ImportDescriptorError});

	auto& memory = process_.memory();
	const auto base = currentModule.baseAddress;
	const auto end = base + dir.VirtualAddress + dir.Size;
	for (auto pos = base + dir.VirtualAddress; pos + sizeof(IMAGE_IMPORT_DESCRIPTOR) <= end;
		 pos += sizeof(IMAGE_IMPORT_DESCRIPTOR)) {
		auto desc = memory.readObject<IMAGE_IMPORT_DESCRIPTOR>(pos);
		if (!desc) return std::unexpected(LoaderError{LoaderStatus::ImportDescriptorError, desc.error()});
		if (!desc->Name) return {};

		auto name = memory.readString(base + desc->Name, 260);
		if (!name) return std::unexpected(LoaderError{LoaderStatus::ImportDescriptorError, name.error()});
		if (name->starts_with("ext-ms-") || name->starts_with("api-ms-")) {
			auto host = environment_.apiSets().resolve(*name, currentModule.name);
			if (!host) return std::unexpected(LoaderError{LoaderStatus::ApiSetResolutionFailed, host.error(), *name});
			*name = std::move(*host);
		}

		auto dependency = loadModule(*name);
		if (!dependency) return std::unexpected(std::move(dependency.error()));
		auto& deps = currentModule.dependencies;
		if (*dependency != &currentModule && std::find(deps.begin(), deps.end(), *dependency) == deps.end())
			deps.push_back(*dependency);

		const auto hmodule = (*dependency)->baseAddress;
		auto lookup = base + (desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk);
		auto iat = base + desc->FirstThunk;
		for (;; lookup += sizeof(IMAGE_THUNK_DATA64), iat += sizeof(IMAGE_THUNK_DATA64)) {
			auto thunk = memory.readObject<IMAGE_THUNK_DATA64>(lookup);
			if (!thunk) return std::unexpected(LoaderError{LoaderStatus::ImportThunkReadFailed, thunk.error()});
			if (!thunk->u1.AddressOfData) break;

			LoaderResult<ptr_t> address;
			std::string symbol;
			if (IMAGE_SNAP_BY_ORDINAL64(thunk->u1.Ordinal)) {
				const auto ordinal = static_cast<WORD>(IMAGE_ORDINAL64(thunk->u1.Ordinal));
				address = resolveProcAddress(hmodule, ordinal);
				if (!address) symbol = "#" + std::to_string(ordinal);
			} else {
				auto function = memory.readString(base + thunk->u1.AddressOfData + sizeof(WORD), 260);
				if (!function) return std::unexpected(LoaderError{LoaderStatus::ImportNameReadFailed, function.error()});
				address = resolveProcAddress(hmodule, *function);
				if (!address) symbol = std::move(*function);
			}
			if (!address) {
				auto& error = address.error();
				if (error.module.empty()) error.module = *name;
				if (error.symbol.empty()) error.symbol = std::move(symbol);
				return std::unexpected(std::move(error));
			}
			auto written = memory.writeObject(iat, *address);
			if (!written) return std::unexpected(LoaderError{LoaderStatus::IatWriteFailed, written.error()});
		}
	}
	return std::unexpected(LoaderError{LoaderStatus::ImportDescriptorError});
}

LoaderResult<Module*> Loader::loadExecutable(std::u16string_view guestPath, LoadMode mode) {
	auto path = environment_.filesystem().resolvePath(guestPath);
	if (!path) {
		// Only format paths accepted by the guest's ASCII path policy.
		std::string requested;
		if (std::all_of(guestPath.begin(), guestPath.end(), [](char16_t c) { return c >= 32 && c <= 126; }))
			requested = utf8::utf16to8(std::u16string(guestPath));
		return std::unexpected(LoaderError{LoaderStatus::FailedToLocateImage, path.error(), std::move(requested)});
	}

	const auto filename = guestPath.substr(guestPath.find_last_of(u'\\') + 1);
	auto name = utf8::utf16to8(std::u16string(filename));
	auto pe = PEFile::open(path->hostPath);
	if (!pe) return std::unexpected(LoaderError{LoaderStatus::InvalidImage, pe.error(), name});
	const auto flags = pe->ntHeaders().FileHeader.Characteristics;
	if (mode == LoadMode::Full && (!(flags & win::IMAGE_FILE_EXECUTABLE_IMAGE) || (flags & win::IMAGE_FILE_DLL)))
		return std::unexpected(LoaderError{LoaderStatus::InvalidImage, {}, name});

	if (process_.modules().mainModule() || process_.modules().findModule(name))
		return std::unexpected(LoaderError{LoaderStatus::InvalidImageContext, {}, name});

	auto* exe = process_.modules().addModule(name);
	exe->type = ImageType::Executable;
	exe->path = std::move(*path);
	auto result = loadImage(*pe, *exe, mode);
	if (!result) return std::unexpected(std::move(result.error()));
	process_.modules().setMainModule(exe);
	return exe;
}

LoaderResult<Module*> Loader::loadModule(const std::string& name) {
	if (auto* module = process_.modules().findModule(name)) {
		// Circular imports may reference an image while its imports are being resolved.
		if (module->state == ModuleState::Failed || module->state == ModuleState::Mapped || !module->baseAddress)
			return std::unexpected(LoaderError{LoaderStatus::InvalidModuleContext, {}, name});
		return module;
	}

	auto path = findImagePath(name);
	if (!path) return std::unexpected(LoaderError{LoaderStatus::FailedToLocateImage, path.error(), name});
	auto pe = PEFile::open(path->hostPath);
	if (!pe) return std::unexpected(LoaderError{LoaderStatus::InvalidImage, pe.error(), name});

	auto* module = process_.modules().addModule(name);
	module->type = ImageType::DLL;
	module->path = std::move(*path);
	auto result = loadImage(*pe, *module, LoadMode::Full);
	if (!result) return std::unexpected(std::move(result.error()));
	return module;
}

std::expected<ResolvedPath, FileSystemError> Loader::findImagePath(const std::string& name) {

	if (name.empty() || name.find_first_of("/\\") != std::string::npos || !utf8::is_valid(name.begin(), name.end())) {
		return std::unexpected(FileSystemError::InvalidPath);
	}

	std::u16string guestPath = environment_.systemDirectory() + u"\\" + utf8::utf8to16(name);

	auto resolved = environment_.filesystem().resolvePath(guestPath);

	if (!resolved) {
		return std::unexpected(resolved.error());
	}

	std::error_code ec;

	if (!std::filesystem::is_regular_file(resolved->hostPath, ec)) {
		if (ec == std::errc::permission_denied) return std::unexpected(FileSystemError::AccessDenied);
		return std::unexpected(ec ? FileSystemError::Other : FileSystemError::FileNotFound);
	}

	return resolved;

}

LoaderResult<IMAGE_DATA_DIRECTORY> Loader::getExportContext(ptr_t base) {
	if (!base) return std::unexpected(LoaderError{LoaderStatus::InvalidImage});
	auto& memory = process_.memory();
	auto dos = memory.readObject<IMAGE_DOS_HEADER>(base);
	if (!dos) return std::unexpected(LoaderError{LoaderStatus::ExportDirectoryReadFailed, dos.error()});
	if (dos->e_magic != win::IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0)
		return std::unexpected(LoaderError{LoaderStatus::InvalidImage, PEError::InvalidDOSHeader});
	auto nt = memory.readObject<IMAGE_NT_HEADERS>(base + dos->e_lfanew);
	if (!nt) return std::unexpected(LoaderError{LoaderStatus::ExportDirectoryReadFailed, nt.error()});
	if (nt->Signature != win::IMAGE_NT_SIGNATURE)
		return std::unexpected(LoaderError{LoaderStatus::InvalidImage, PEError::InvalidNTHeader});

	const auto& opt = nt->OptionalHeader;
	const auto data = opt.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
	if (opt.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXPORT || !data.VirtualAddress)
		return std::unexpected(LoaderError{LoaderStatus::ExportNotFound});
	if (data.Size < sizeof(IMAGE_EXPORT_DIRECTORY) || !validImageRange(data.VirtualAddress, data.Size, opt.SizeOfImage))
		return std::unexpected(LoaderError{LoaderStatus::ExportDirectoryReadFailed});
	return data;
}

LoaderResult<ptr_t> Loader::resolveProcAddress(ptr_t base, const std::string& name, size_t depth) {
	if (name.empty()) return std::unexpected(LoaderError{LoaderStatus::InvalidArgument});
	auto data = getExportContext(base);
	if (!data) return std::unexpected(std::move(data.error()));

	auto& memory = process_.memory();
	auto exports = memory.readObject<IMAGE_EXPORT_DIRECTORY>(base + data->VirtualAddress);
	if (!exports) return std::unexpected(LoaderError{LoaderStatus::ExportDirectoryReadFailed, exports.error()});
	for (DWORD i = 0; i < exports->NumberOfNames; ++i) {
		auto rva = memory.readObject<DWORD>(base + exports->AddressOfNames + sizeof(DWORD) * i);
		if (!rva) return std::unexpected(LoaderError{LoaderStatus::ExportTableReadFailed, rva.error()});
		auto function = memory.readString(base + *rva, 260);
		if (!function) return std::unexpected(LoaderError{LoaderStatus::ExportTableReadFailed, function.error()});
		if (*function != name) continue;

		auto index = memory.readObject<WORD>(base + exports->AddressOfNameOrdinals + sizeof(WORD) * i);
		if (!index) return std::unexpected(LoaderError{LoaderStatus::ExportTableReadFailed, index.error()});
		return resolveExportIndex(base, *data, *exports, *index, depth);
	}
	return std::unexpected(LoaderError{LoaderStatus::ExportNotFound});
}

LoaderResult<ptr_t> Loader::resolveProcAddress(ptr_t base, WORD ordinal, size_t depth) {
	auto data = getExportContext(base);
	if (!data) return std::unexpected(std::move(data.error()));
	auto exports = process_.memory().readObject<IMAGE_EXPORT_DIRECTORY>(base + data->VirtualAddress);
	if (!exports) return std::unexpected(LoaderError{LoaderStatus::ExportDirectoryReadFailed, exports.error()});
	if (ordinal < exports->Base) return std::unexpected(LoaderError{LoaderStatus::ExportNotFound});
	return resolveExportIndex(base, *data, *exports, ordinal - exports->Base, depth);
}

LoaderResult<ptr_t> Loader::resolveExportIndex(ptr_t base, const IMAGE_DATA_DIRECTORY& data,
	const IMAGE_EXPORT_DIRECTORY& exports, DWORD index, size_t depth) {
	if (index >= exports.NumberOfFunctions) return std::unexpected(LoaderError{LoaderStatus::ExportNotFound});
	auto rva = process_.memory().readObject<DWORD>(base + exports.AddressOfFunctions + sizeof(DWORD) * index);
	if (!rva) return std::unexpected(LoaderError{LoaderStatus::ExportTableReadFailed, rva.error()});
	return resolveExportRva(base, *rva, data.VirtualAddress, data.Size, depth);
}

LoaderResult<ptr_t> Loader::resolveExportRva(ptr_t base, DWORD rva, DWORD exportRva, DWORD exportSize, size_t depth) {
	if (!rva) return std::unexpected(LoaderError{LoaderStatus::ExportNotFound});
	// Exports inside the directory are forwarder strings.
	if (rva >= exportRva && rva - exportRva < exportSize) {
		auto forwarder = process_.memory().readString(base + rva, 260);
		if (!forwarder) return std::unexpected(LoaderError{LoaderStatus::ForwarderReadFailed, forwarder.error()});
		return resolveForwarder(*forwarder, base, depth + 1);
	}
	return base + rva;
}

LoaderResult<ptr_t> Loader::resolveForwarder(const std::string& forwarder, ptr_t parentModuleBase, size_t depth) {
	constexpr size_t MAX_FORWARD_DEPTH = 32;
	if (depth > MAX_FORWARD_DEPTH)
		return std::unexpected(LoaderError{LoaderStatus::ForwarderDepthExceeded, {}, {}, forwarder});

	const auto dot = forwarder.find('.');
	if (dot == std::string::npos || dot == 0 || dot == forwarder.size() - 1)
		return std::unexpected(LoaderError{LoaderStatus::InvalidForwarder, {}, {}, forwarder});

	auto moduleName = forwarder.substr(0, dot) + ".dll";
	const auto symbol = forwarder.substr(dot + 1);
	if (moduleName.starts_with("api-ms-") || moduleName.starts_with("ext-ms-")) {
		auto* parent = process_.modules().findModuleByBase(parentModuleBase);
		if (!parent) return std::unexpected(LoaderError{LoaderStatus::InvalidModuleContext});
		auto host = environment_.apiSets().resolve(moduleName, parent->name);
		if (!host) return std::unexpected(LoaderError{LoaderStatus::ApiSetResolutionFailed, host.error(), moduleName, symbol});
		moduleName = std::move(*host);
	}

	WORD ordinal{};
	if (symbol.starts_with("#")) {
		const char* end = symbol.data() + symbol.size();
		auto parsed = std::from_chars(symbol.data() + 1, end, ordinal);
		if (parsed.ec != std::errc{} || parsed.ptr != end)
			return std::unexpected(LoaderError{LoaderStatus::InvalidForwarder, {}, moduleName, symbol});
	}
	auto host = loadModule(moduleName);
	if (!host) return std::unexpected(std::move(host.error()));
	const auto base = (*host)->baseAddress;
	auto result = symbol.starts_with("#") ? resolveProcAddress(base, ordinal, depth)
	                                      : resolveProcAddress(base, symbol, depth);
	if (!result && result.error().module.empty()) {
		result.error().module = moduleName;
		result.error().symbol = symbol;
	}
	return result;
}

LoaderResult<> Loader::setSectionProtections(const PEFile& pe, Module& module) {
	for (size_t i = 0; i < pe.sections(); ++i) {
		auto section = pe.sectionHeader(i);
		if (!section) return std::unexpected(LoaderError{LoaderStatus::SectionReadFailed, section.error()});
		const auto size = std::max(section->Misc.VirtualSize, section->SizeOfRawData);
		if (!size) continue;
		auto result = process_.memory().protect(module.baseAddress + section->VirtualAddress,
			size, decodeProtection(section->Characteristics));
		if (!result) return std::unexpected(LoaderError{LoaderStatus::SectionProtectionUpdateFailed, result.error()});
	}
	return {};
}

PageProtection Loader::decodeProtection(uint32_t characteristics) {
	const bool executable = (characteristics & win::IMAGE_SCN_MEM_EXECUTE) != 0;
	const bool readable = (characteristics & win::IMAGE_SCN_MEM_READ) != 0;
	const bool writable = (characteristics & win::IMAGE_SCN_MEM_WRITE) != 0;

	if (executable) {
		if (writable) return PageProtection::ExecuteReadWrite;
		return readable ? PageProtection::ExecuteRead : PageProtection::Execute;
	}
	if (writable) return PageProtection::ReadWrite;
	return readable ? PageProtection::ReadOnly : PageProtection::NoAccess;
}

} // namespace emu

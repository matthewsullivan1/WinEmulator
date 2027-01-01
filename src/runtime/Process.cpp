// Process.cpp

#include "Process.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <assert.h>

#include "Module.h"
#include "Thread.h"
#include "ThreadTypes.h"
#include "common/Types.h"
#include "memory/MemoryTypes.h"
#include "windows/LoaderStructs.h"
#include "windows/NtTypes.h"
#include "windows/ProcessStructs.h"
#include "ProcessTypes.h"
#include "memory/MemoryError.h"

using win::PEB;
using win::PEB_LDR_DATA;
using win::LDR_DATA_TABLE_ENTRY;
using win::LIST_ENTRY;
using win::UNICODE_STRING;
using win::CURDIR;
using win::RTL_USER_PROCESS_PARAMETERS;
using win::RTL_DRIVE_LETTER_CURDIR;
using win::RTL_DRIVE_LETTER_CURDIR;
using win::STRING;

namespace emu {

	namespace {
		std::expected<UNICODE_STRING, ProcessError> writeUnicodeString(
			MemoryManager& memory, const std::u16string& text) {
			if (text.size() >= std::numeric_limits<uint16_t>::max() / sizeof(char16_t))
				return std::unexpected(ProcessStatus::ModuleNameTooLong);

			UNICODE_STRING result{};
			result.Length = static_cast<uint16_t>(text.size() * sizeof(char16_t));
			result.MaximumLength = static_cast<uint16_t>(result.Length + sizeof(char16_t));
			auto buffer = memory.allocate(0, result.MaximumLength, PageProtection::ReadWrite, RegionType::Private);
			if (!buffer) return std::unexpected(buffer.error());
			auto written = memory.write(*buffer, text.c_str(), result.MaximumLength);
			if (!written) return std::unexpected(written.error());
			result.Buffer = *buffer;
			return result;
		};

		std::expected<UNICODE_STRING, ProcessError> writeUnicodeStringAt(
				MemoryManager& memory,
				ptr_t address,
				const std::u16string& text
			) {

			if (text.size() >=
				std::numeric_limits<win::WORD>::max() / sizeof(char16_t)) {
				return std::unexpected(ProcessStatus::InvalidParameters);
			}

			UNICODE_STRING result{};

			result.Length = static_cast<win::WORD>(
				text.size() * sizeof(char16_t)
				);

			result.MaximumLength = static_cast<win::WORD>(
				result.Length + sizeof(char16_t)
				);

			result.Buffer = address;

			auto written = memory.write(
				address,
				text.c_str(),
				result.MaximumLength
			);

			if (!written)
				return std::unexpected(written.error());

			return result;
		}

		auto stringStorageSize = [](std::u16string_view text) {
			return (text.size() + 1) * sizeof(char16_t);
		};

		auto alignedStringStorageSize = [](std::u16string_view text) {
			return alignUp(
				stringStorageSize(text),
				sizeof(win::PVOID)
			);
		};
	}

	std::expected<void, ProcessError> Process::initializePeb(const ProcessCreateInfo& info) {

		if (pebAddress_ != 0) return std::unexpected(ProcessStatus::InvalidProcessState);

		auto* image = moduleManager_.mainModule();

		if (!image) return std::unexpected(ProcessStatus::MissingMainModule);

		auto allocate = [&](size_t size) {
			return memoryManager_.allocate(0, size, PageProtection::ReadWrite, RegionType::Private);
		};

		auto pebAddress = allocate(sizeof(PEB));
		if (!pebAddress) return std::unexpected(pebAddress.error());

		auto ldrAddress = allocate(sizeof(PEB_LDR_DATA));
		if (!ldrAddress) return std::unexpected(ldrAddress.error());

		PEB peb{};
		peb.ImageBaseAddress = image->baseAddress;
		peb.Ldr = *ldrAddress;

		PEB_LDR_DATA ldr{};
		ldr.Length = sizeof(PEB_LDR_DATA);

		for (auto* module : moduleManager_.loadOrder()) {
			auto entryAddress = allocate(sizeof(LDR_DATA_TABLE_ENTRY));
			if (!entryAddress) return std::unexpected(entryAddress.error());

			const auto& path = module->path.guestPath;
			auto fullName = writeUnicodeString(memoryManager_, path);
			if (!fullName) return std::unexpected(fullName.error());

			auto baseName = writeUnicodeString(memoryManager_, path.substr(path.find_last_of(u'\\') + 1));
			if (!baseName) return std::unexpected(baseName.error());

			LDR_DATA_TABLE_ENTRY entry{};
			entry.DllBase = module->baseAddress;
			entry.EntryPoint = module->entryPoint;
			entry.SizeOfImage = static_cast<uint32_t>(module->sizeOfImage);
			entry.FullDllName = *fullName;
			entry.BaseDllName = *baseName;

			auto written = memoryManager_.writeObject(*entryAddress, entry);
			if (!written) return std::unexpected(written.error());

			module->ldrEntryAddress = *entryAddress;
		}

		auto params = createProcessParameters(info);
		if (!params) return std::unexpected(params.error());
		
		peb.ProcessParameters = *params;

		auto written = memoryManager_.writeObject(*ldrAddress, ldr);
		if (!written) return std::unexpected(written.error());

		written = memoryManager_.writeObject(*pebAddress, peb);
		if (!written) return std::unexpected(written.error());

		pebAddress_ = *pebAddress;

		return {};
	}

	std::expected<void, ProcessError> Process::linkModulesList() {
		if (!pebAddress_) return std::unexpected(ProcessStatus::InvalidProcessState);
		auto peb = memoryManager_.readObject<PEB>(pebAddress_);
		if (!peb) return std::unexpected(peb.error());

		auto linkList = [&](size_t headOffset, size_t nodeOffset) -> MemoryResult<> {

			uint64_t headAddress = peb->Ldr + headOffset;

			LIST_ENTRY head{};
			size_t count = modules().loadOrder().size();

			// empty circular list
			if (count == 0) {
				head.Flink = headAddress;
				head.Blink = headAddress;
			}
			else {
				auto nodeAddress = [&](size_t i) -> uint64_t {
					return modules().loadOrder()[i]->ldrEntryAddress + nodeOffset;
				};

				head.Flink = nodeAddress(0);
				head.Blink = nodeAddress(count - 1);

				for (size_t i = 0; i < count; ++i) {

					LIST_ENTRY node{};

					node.Blink = (i == 0)
						? headAddress
						: nodeAddress(i - 1);

					node.Flink = (i == count - 1)
						? headAddress
						: nodeAddress(i + 1);

					auto result = memoryManager_.writeObject(nodeAddress(i), node);
					if (!result) return result;
				}
			}

			return memoryManager_.writeObject(headAddress, head);
		};

		auto status = linkList(
			offsetof(PEB_LDR_DATA, InLoadOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InLoadOrderLinks)
		);
		if (!status) return std::unexpected(status.error());

		status = linkList(
			offsetof(PEB_LDR_DATA, InMemoryOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks)
		);
		if (!status) return std::unexpected(status.error());

		status = linkList(
			offsetof(PEB_LDR_DATA, InInitializationOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InInitializationOrderLinks)
		);
		if (!status) return std::unexpected(status.error());

		return {};
	}

	std::expected<Thread*, ThreadError> Process::createThread(const ThreadCreateInfo& info) {

		if (pebAddress_ == 0) {
			return std::unexpected(ThreadError{
				.status = ThreadStatus::InvalidProcessState
				});
		}

		auto thread = std::make_unique<Thread>(memoryManager_);

		auto status = thread->initializeStack(info.stackReserveSize, info.stackCommitSize);
		if (!status) return std::unexpected(status.error());

		status = thread->initializeTeb(pebAddress(), processId(), nextThread_);
		if (!status) return std::unexpected(status.error());

		status = thread->initializeContext(info.entryPoint, info.returnAddress);
		if (!status) return std::unexpected(status.error());

		++nextThread_;
		Thread* result = thread.get();

		threads_.push_back(std::move(thread));

		if (primaryThread_ == nullptr) {
			primaryThread_ = result;
		}

		return result;

	}

	std::expected<ptr_t, ProcessError> Process::createProcessParameters(const ProcessCreateInfo& processInfo) {

		RTL_USER_PROCESS_PARAMETERS params{};

		// 8 byte alignment
		constexpr size_t alignment = sizeof(win::PVOID);

		auto headerSize = alignUp(sizeof(params), alignment);
		auto exePathSize = alignedStringStorageSize(processInfo.executablePath);
		auto commandLineSize = alignedStringStorageSize(processInfo.commandLine);
		auto curDirSize = alignedStringStorageSize(processInfo.currentDirectory);

		if (!headerSize)
			return std::unexpected(headerSize.error());

		if (!exePathSize)
			return std::unexpected(exePathSize.error());

		if (!commandLineSize)
			return std::unexpected(commandLineSize.error());

		if (!curDirSize)
			return std::unexpected(curDirSize.error());

		size_t totalSize = *headerSize + *exePathSize + *commandLineSize + *curDirSize;

		auto paramsBase = memoryManager_.allocate(0, totalSize, PageProtection::ReadWrite, RegionType::Private);

		if (!paramsBase) {
			return std::unexpected(paramsBase.error());
		}

		// Build structs to write
		ptr_t cursor = *paramsBase + *headerSize;

		auto curDir = writeUnicodeStringAt(
			memoryManager_,
			cursor,
			processInfo.currentDirectory
		);

		if (!curDir) {
			return std::unexpected(curDir.error());
		}

		params.CurrentDirectory.DosPath = *curDir;

		cursor += *curDirSize;

		auto commandLine = writeUnicodeStringAt(
			memoryManager_,
			cursor,
			processInfo.commandLine
		);

		if (!commandLine) {
			return std::unexpected(commandLine.error());
		}

		params.CommandLine = *commandLine;

		cursor += *commandLineSize;

		auto exePath = writeUnicodeStringAt(
			memoryManager_,
			cursor,
			processInfo.executablePath
		);

		if (!exePath) {
			return std::unexpected(exePath.error());
		}

		params.ImagePathName = *exePath;

		cursor += *exePathSize;

		assert(cursor == *paramsBase + totalSize);

		params.Length = static_cast<win::ULONG>(totalSize);
		params.MaximumLength = static_cast<win::ULONG>(totalSize);
		params.Flags = 0x01; // RTL_USER_PROC_PARAMS_NORMALIZED

		







	
	
		
	}

}

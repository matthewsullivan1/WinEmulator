// Process.cpp

#include "Process.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <iostream>
#include <memory>
#include <string>
#include <utf8.h>

#include "Module.h"
#include "Thread.h"
#include "ThreadTypes.h"
#include "common/Types.h"
#include "memory/MemoryTypes.h"
#include "windows/NtStructs.h"
#include "windows/WinStructs.h"
#include "windows/WinTypes.h"

using win::TEB;
using win::PEB;
using win::PEB_LDR_DATA;
using win::LDR_DATA_TABLE_ENTRY;
using win::LIST_ENTRY;
using win::UNICODE_STRING;

namespace emu {


	MemoryStatus Process::initializePeb() {

		ptr_t pebAddress;
		ptr_t ldrAddress;

		PEB peb{};
		PEB_LDR_DATA ldr{};

		MemoryStatus status = memoryManager_.allocate(0, sizeof(PEB), PageProtection::ReadWrite, RegionType::Private, &pebAddress);

		if (status != MemoryStatus::Success) {
			return status;
		}

		status = memoryManager_.allocate(0, sizeof(ldr), PageProtection::ReadWrite, RegionType::Private, &ldrAddress);

		if (status != MemoryStatus::Success) {
			return status;
		}

		pebAddress_ = pebAddress;
		peb.ImageBaseAddress = moduleManager_.mainModule()->baseAddress;
		peb.Ldr = ldrAddress;

		ldr.Length = sizeof(PEB_LDR_DATA);

		for (auto& module : moduleManager_.loadOrder()) {

			uint64_t entryAddress;
			LDR_DATA_TABLE_ENTRY entry{};

			MemoryStatus status = memoryManager_.allocate(
				0,
				sizeof(LDR_DATA_TABLE_ENTRY),
				PageProtection::ReadWrite,
				RegionType::Private,
				&entryAddress
			);

			if (status != MemoryStatus::Success) {
				return status;
			}


			entry.DllBase = module->baseAddress;
			entry.EntryPoint = module->entryPoint;
			entry.SizeOfImage = module->sizeOfImage;

			const std::u16string& modulePath = module->path.guestPath;
			std::u16string moduleName = modulePath.substr(modulePath.find_last_of(u'\\') + 1);

			UNICODE_STRING FullDllName;
			UNICODE_STRING BaseDllName;

			FullDllName.Length = static_cast<uint16_t>(sizeof(win::WCHAR) * modulePath.size());
			BaseDllName.Length = static_cast<uint16_t>(sizeof(win::WCHAR) * moduleName.size());

			FullDllName.MaximumLength = static_cast<uint16_t>(sizeof(win::WCHAR) * (modulePath.size() + 1));
			BaseDllName.MaximumLength = static_cast<uint16_t>(sizeof(win::WCHAR) * (moduleName.size() + 1));

			uint64_t pathBuf, nameBuf;

			status = memoryManager_.allocate(0, static_cast<size_t>(FullDllName.MaximumLength), PageProtection::ReadWrite, RegionType::Private, &pathBuf);
			if (status != MemoryStatus::Success) { return status; }

			status = memoryManager_.allocate(0, static_cast<size_t>(BaseDllName.MaximumLength), PageProtection::ReadWrite, RegionType::Private, &nameBuf);
			if (status != MemoryStatus::Success) { return status; }

			FullDllName.Buffer = pathBuf;
			BaseDllName.Buffer = nameBuf;

			status = memoryManager_.write(pathBuf, modulePath.c_str(), FullDllName.MaximumLength);
			if (status != MemoryStatus::Success) { return status; }

			status = memoryManager_.write(nameBuf, moduleName.c_str(), BaseDllName.MaximumLength);
			if (status != MemoryStatus::Success) { return status; }

			entry.FullDllName = FullDllName;
			entry.BaseDllName = BaseDllName;

			status = memoryManager_.write(entryAddress, &entry, sizeof(entry));
			if (status != MemoryStatus::Success) { return status; }

			std::cout << "FullDllName:\t" << utf8::utf16to8(modulePath)
			          << "\nBaseDllName:\t" << utf8::utf16to8(moduleName)
			          << "\nVirtualAddress:\t" << entryAddress << "\n\n";

			module->ldrEntryAddress = entryAddress;

		}

		status = memoryManager_.write(pebAddress, &peb, sizeof(PEB));
		if (status != MemoryStatus::Success) { return status; }

		status = memoryManager_.write(ldrAddress, &ldr, sizeof(PEB_LDR_DATA));
		if (status != MemoryStatus::Success) return status;

		return MemoryStatus::Success;

	}

	MemoryStatus Process::linkModulesList() {

		PEB peb{};
		PEB_LDR_DATA ldr{};
		MemoryStatus status;

		status = memoryManager_.read(pebAddress_, &peb, sizeof(PEB));
		if (status != MemoryStatus::Success) { return status; }

		status = memoryManager_.read(peb.Ldr, &ldr, sizeof(PEB_LDR_DATA));
		if (status != MemoryStatus::Success) { return status; }

		auto linkList = [&](size_t headOffset, size_t nodeOffset) -> MemoryStatus {

			uint64_t headAddress = peb.Ldr + headOffset;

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

					MemoryStatus result = memoryManager_.write(nodeAddress(i), &node, sizeof(node));
					if (result != MemoryStatus::Success) return result;
				}
			}

			return memoryManager_.write(headAddress, &head, sizeof(head));
			};

		status = linkList(
			offsetof(PEB_LDR_DATA, InLoadOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InLoadOrderLinks)
		);
		if (status != MemoryStatus::Success) return status;

		status = linkList(
			offsetof(PEB_LDR_DATA, InMemoryOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks)
		);
		if (status != MemoryStatus::Success) return status;

		status = linkList(
			offsetof(PEB_LDR_DATA, InInitializationOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InInitializationOrderLinks)
		);
		if (status != MemoryStatus::Success) return status;

		// Debug verification
		//_GUEST_PEB peb{};
		//_GUEST_PEB_LDR_DATA ldr{};

		memoryManager_.read(pebAddress_, &peb, sizeof(peb));
		memoryManager_.read(peb.Ldr, &ldr, sizeof(ldr));

		auto verifyList = [&](const char* listName,
			size_t headOffset,
			size_t nodeOffset) {

				uint64_t headAddress = peb.Ldr + headOffset;

				LIST_ENTRY head{};
				memoryManager_.read(headAddress, &head, sizeof(head));

				std::cout << "\n" << listName << "\n";
				std::cout << "Head: 0x" << std::hex << headAddress
					<< " Flink: 0x" << head.Flink
					<< " Blink: 0x" << head.Blink << "\n";

				uint64_t current = head.Flink;
				uint64_t previous = headAddress;
				size_t count = 0;
				bool valid = true;

				while (current != headAddress && count < modules().loadOrder().size()) {

					LIST_ENTRY node{};
					MemoryStatus status = memoryManager_.read(current, &node, sizeof(node));

					if (status != MemoryStatus::Success) {
						valid = false;
						break;
					}

					// Recover the containing LDR_DATA_TABLE_ENTRY address.
					uint64_t entryAddress = current - nodeOffset;

					LDR_DATA_TABLE_ENTRY entry{};
					status = memoryManager_.read(entryAddress, &entry, sizeof(entry));

					if (status != MemoryStatus::Success) {
						valid = false;
						break;
					}

					if (node.Blink != previous) {
						valid = false;
						std::cout << "  ERROR: Incorrect Blink\n";
					}

					std::cout << "  [" << std::dec << count << "]"
						<< " DllBase: 0x" << std::hex << entry.DllBase
						<< " Node: 0x" << current
						<< " Flink: 0x" << node.Flink
						<< " Blink: 0x" << node.Blink << "\n";

					previous = current;
					current = node.Flink;
					++count;
				}

				if (current != headAddress) {
					valid = false;
					std::cout << "  ERROR: List did not return to head\n";
				}

				if (head.Blink != previous) {
					valid = false;
					std::cout << "  ERROR: Head Blink does not match last node\n";
				}

				if (count != modules().loadOrder().size()) {
					valid = false;
					std::cout << "  ERROR: Unexpected module count\n";
				}

				std::cout << (valid ? "  PASS\n" : "  FAIL\n");
			};

		verifyList(
			"InLoadOrderModuleList",
			offsetof(PEB_LDR_DATA, InLoadOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InLoadOrderLinks)
		);

		verifyList(
			"InMemoryOrderModuleList",
			offsetof(PEB_LDR_DATA, InMemoryOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks)
		);

		verifyList(
			"InInitializationOrderModuleList",
			offsetof(PEB_LDR_DATA, InInitializationOrderModuleList),
			offsetof(LDR_DATA_TABLE_ENTRY, InInitializationOrderLinks)
		);

		std::cout << std::dec;

		return MemoryStatus::Success;
	}


	std::expected<Thread*, ThreadError> Process::createThread(const ThreadCreateInfo& info) {

		if (pebAddress_ == 0) {
			return std::unexpected(ThreadError{
				.status = ThreadStatus::InvalidProcessState
				});
		}

		auto thread = std::make_unique<Thread>(memoryManager_);
		
		MemoryStatus status = thread->initializeStack(info.stackReserveSize, info.stackCommitSize);

		if (status != MemoryStatus::Success) {
			return std::unexpected(ThreadError{
				.status = ThreadStatus::StackInitializationFailed,
				.memoryStatus = status
				});
		}

		const uint32_t threadId = nextThread_++;

		status = thread->initializeTeb(pebAddress(), processId(), threadId);

		if (status != MemoryStatus::Success) {
			return std::unexpected(ThreadError{
				.status = ThreadStatus::TebInitializationFailed,
				.memoryStatus = status
				});
		}

		status = thread->initializeContext(info.entryPoint, info.returnAddress);

		if (status != MemoryStatus::Success) {
			return std::unexpected(ThreadError{
				.status = ThreadStatus::ContextInitializationFailed,
				.memoryStatus = status
				});
		}

		Thread* result = thread.get();
		
		threads_.push_back(std::move(thread));

		if (primaryThread_ == nullptr) {
			primaryThread_ = result;
		}

		return result;

	}
}
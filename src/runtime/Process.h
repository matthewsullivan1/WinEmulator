// Process.h
#pragma once

#include <expected>
#include <memory>
#include <vector>

#include "Thread.h"
#include "ThreadTypes.h"
#include "common/Types.h"
#include "memory/GuestMemory.h"
#include "memory/MemoryManager.h"
#include "memory/MemoryTypes.h"
#include "ModuleManager.h"
#include "BootstrapTypes.h"
#include "ProcessTypes.h"

namespace emu {

	class Process {
	public:
		explicit Process(std::uint32_t processId) : memoryManager_(memory_), processId_(processId) {}

		MemoryManager& memory() {
			return memoryManager_;
		}

		ModuleManager& modules() {
			return moduleManager_;
		}

		const ModuleManager& modules() const {
			return moduleManager_;
		}

		ptr_t pebAddress() { return pebAddress_; }

		[[nodiscard]] std::expected<void, ProcessError> initializePeb(const ProcessCreateInfo& info);
		[[nodiscard]] std::expected<void, ProcessError> linkModulesList();

		[[nodiscard]] std::expected<Thread*, ThreadError> createThread(const ThreadCreateInfo& info);
		Thread* primaryThread() { return primaryThread_; }
		const Thread* primaryThread() const { return primaryThread_; }

		uint32_t processId() const { return processId_; }

		ProcessState state() const noexcept { return processState_; }

		void setState(ProcessState state) noexcept { processState_ = state; }

	private:
		GuestMemory memory_;
		MemoryManager memoryManager_;
		ModuleManager moduleManager_;

		std::vector<std::unique_ptr<Thread>> threads_;
		Thread* primaryThread_ = nullptr; 

		ptr_t pebAddress_ = 0;

		std::uint32_t processId_;
		std::uint32_t nextThread_ = 1;

		ProcessState processState_ = ProcessState::Created;

		std::expected<ptr_t, ProcessError> createProcessParameters(const ProcessCreateInfo& processInfo);
	};
}

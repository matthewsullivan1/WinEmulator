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
#include "runtime/ModuleManager.h"

namespace emu {

	class Process {
	public:
		Process() : memoryManager_(memory_) {}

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

		MemoryStatus initializePeb();
		MemoryStatus linkModulesList();

		std::expected<Thread*, ThreadError> createThread(const ThreadCreateInfo& info);
		Thread* primaryThread();
		const Thread* primaryThread() const;

	private:
		GuestMemory memory_;
		MemoryManager memoryManager_;
		ModuleManager moduleManager_;

		std::vector<std::unique_ptr<Thread>> threads_;
		Thread* primaryThread_ = nullptr; 

		ptr_t pebAddress_ = 0;
	};
}

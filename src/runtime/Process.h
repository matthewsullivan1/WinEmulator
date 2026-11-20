// Process.h
#pragma once

#include "memory/MemoryManager.h"
#include "runtime/ModuleManager.h"
#include "memory/GuestMemory.h"
#include "common/Types.h"
#include "Thread.h"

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

		MemoryStatus initializePeb();
		MemoryStatus initializeTeb();
		MemoryStatus linkModulesList();

	private:
		GuestMemory memory_;
		MemoryManager memoryManager_;
		ModuleManager moduleManager_;

		ptr_t pebAddress_ = 0;
	};
}

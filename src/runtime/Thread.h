#pragma once

#include "memory/MemoryManager.h"
#include "common/Types.h"

namespace emu {

	class Thread {

		explicit Thread(MemoryManager& memory) : memory_(memory) {};

	public:
		MemoryStatus initializeTeb();

	private:
		MemoryManager memory_;
		emu::ptr_t tebAddress_ = 0;



	};

}
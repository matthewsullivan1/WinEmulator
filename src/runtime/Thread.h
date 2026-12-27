#pragma once

#include "memory/MemoryManager.h"
#include "common/Types.h"

namespace emu {

	class Thread {



	public:
		explicit Thread(MemoryManager& memory) : memory_(memory) {};
		MemoryStatus initializeTeb();

	private:
		MemoryManager& memory_;
		emu::ptr_t tebAddress_ = 0;



	};

}
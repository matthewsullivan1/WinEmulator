#pragma once

#include "memory/MemoryManager.h"
#include "common/Types.h"
#include "windows/WinTypes.h"
#include "CpuContext.h"

namespace emu {

	class Thread {



	public:
		explicit Thread(MemoryManager& memory) : memory_(memory) {};
		MemoryStatus initializeTeb();

	private:
		MemoryManager& memory_;

		emu::ptr_t tebAddress_ = 0;

		ptr_t stackBase_ = 0;
		ptr_t stackLimit_ = 0;
		ptr_t stackReservation_ = 0;

        win::DWORD lastError_ = 0;

        CpuContext context_{};

		std::uint32_t threadId_ = 0;



	};



}
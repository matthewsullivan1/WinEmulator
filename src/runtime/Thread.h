#pragma once

#include <cstddef>
#include <expected>
#include <cstdint>

#include "CpuContext.h"
#include "common/Types.h"
#include "memory/MemoryManager.h"
#include "memory/MemoryTypes.h"
#include "ThreadTypes.h"

namespace emu {

	class Thread {



	public:
		explicit Thread(MemoryManager& manager) : manager_(manager) {}
		~Thread();

		[[nodiscard]] std::expected<void, ThreadError> initializeStack(size_t reserveSize, size_t commitSize);

		[[nodiscard]] std::expected<void, ThreadError> initializeTeb(ptr_t pebAddress, uint32_t processId, uint32_t threadId);

		[[nodiscard]] std::expected<void, ThreadError> initializeContext(ptr_t entryPoint, ptr_t returnAddress);

		CpuContext& context() { return context_; }
		const CpuContext& context() const { return context_; }

		ptr_t tebAddress() { return tebAddress_; }
		ptr_t stackLimit() { return stackLimit_; }
		ptr_t stackBase() const { return stackBase_; }
		ptr_t stackReservationBase() const { return stackReservationBase_; }
		std::uint32_t threadId() const { return threadId_; }

		Thread(const Thread&) = delete;
		Thread& operator=(const Thread&) = delete;

		ThreadState state() const noexcept { return threadState_; }

		void setState(ThreadState state) noexcept { threadState_ = state; }

	private:
		MemoryManager& manager_;

		emu::ptr_t tebAddress_ = 0;

		// Default reservation and limit is from main executable
		ptr_t stackBase_ = 0; // High end of stack, exclusive
		ptr_t stackLimit_ = 0; // Low boundary of committed stack space
		ptr_t stackReservationBase_ = 0; // lowest address belonging to the entire reservation

        CpuContext context_{};

		std::uint32_t threadId_ = 0;
		ThreadState threadState_ = ThreadState::Created;
		uint32_t exitCode_ = 0;



	};
}

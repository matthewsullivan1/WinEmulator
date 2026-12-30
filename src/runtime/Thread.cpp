#include "Thread.h"

#include <cstddef>
#include <cstdint>

#include "common/Types.h"
#include "memory/MemoryConst.h"
#include "memory/MemoryTypes.h"
#include "windows/WinStructs.h"

using win::TEB;

using emu::ptr_t;

namespace emu {


	// Stack parameters supplied by the thread caller
	MemoryStatus Thread::initializeStack(size_t reserveSize, size_t commitSize) {
		
		// Note that windows has more size normalization rules to implement later
		if (commitSize == 0 || commitSize > reserveSize) {
			return MemoryStatus::InvalidSize;
		}

		// Explicitly align sizes up here
		auto alignedReserveOpt = alignUp(reserveSize, ALLOCATION_GRANULARITY);
		if (!alignedReserveOpt) return MemoryStatus::AddressOverflow;
		ptr_t alignedReserve = *alignedReserveOpt;

		auto alignedCommitOpt = alignUp(commitSize, PAGE_SIZE);
		if (!alignedCommitOpt) return MemoryStatus::AddressOverflow;
		ptr_t alignedCommit = *alignedCommitOpt;

		ptr_t reserveBase;
		MemoryStatus status = manager_.reserve(
			0, 
			alignedReserve,
			RegionType::Private, 
			PageProtection::NoAccess, 
			&reserveBase);

		if (status != MemoryStatus::Success) return status;

		ptr_t stackBase = reserveBase + alignedReserve;					// Upper address of stack 
		ptr_t stackLimit = stackBase - alignedCommit;					// Lower address of committed region

		status = manager_.commit(stackLimit, alignedCommit, PageProtection::ReadWrite);

		if (status != MemoryStatus::Success) {
			manager_.release(reserveBase);
			return status;
		}

		stackReservationBase_ = reserveBase;
		stackLimit_ = stackLimit;
		stackBase_ = stackBase;

		return MemoryStatus::Success;
	}

	MemoryStatus Thread::initializeTeb(ptr_t pebAddress, uint32_t processId, uint32_t threadId) {
		
		// PEB and stack must be initialized, TEB must not be
		// Should handle this differently - need more descriptive error that doesnt represent a memory failure
		if (tebAddress_ != 0 || stackBase_ == 0 || stackLimit_ == 0 || stackReservationBase_ == 0 || pebAddress == 0) {
			return MemoryStatus::InvalidAddress;
		}

		TEB teb{};

		teb.ProcessId = processId;
		teb.ThreadId = threadId; // Thread already stores this as a member
		teb.StackBase = stackBase_;
		teb.StackLimit = stackLimit_;
		teb.PebAddress = pebAddress;

		ptr_t tebAddress;
		MemoryStatus status = manager_.allocate(
			0,
			sizeof(TEB),
			PageProtection::ReadWrite,
			RegionType::Private,
			&tebAddress
		);

		if (status != MemoryStatus::Success) return status;

		teb.TebAddress = tebAddress;

		status = manager_.writeObject(tebAddress, teb);
		
		if (status != MemoryStatus::Success) {

			manager_.release(tebAddress);
			return status;
		}

		tebAddress_ = tebAddress;
		threadId_ = threadId;

		return status;
	}

	MemoryStatus Thread::initializeContext(ptr_t entryPoint, ptr_t returnAddress) {
		
		// Need more descriptive statuses here
		if (stackBase_ == 0 || stackLimit_ == 0 || stackReservationBase_ == 0) {
			return MemoryStatus::InvalidAddress;
		}

		if (tebAddress_ == 0) {
			return MemoryStatus::InvalidAddress;
		}

		constexpr size_t shadowSpace = 0x20;
		constexpr size_t returnAddressSize = sizeof(ptr_t);
		constexpr size_t frameSize = shadowSpace + returnAddressSize;

		if (stackBase_ - stackLimit_ < frameSize) {
			return MemoryStatus::InvalidSize;
		}

		const ptr_t initialRsp = stackBase_ - frameSize;

		MemoryStatus status = manager_.writeObject(
			initialRsp,
			returnAddress
		);

		if (status != MemoryStatus::Success) return status;

		context_.gsBase = tebAddress_;
		context_.rip = entryPoint;
		context_.rsp = initialRsp;

		return MemoryStatus::Success;

	}

	Thread::~Thread() {
		if (tebAddress_ != 0) {
			manager_.release(tebAddress_);
		}

		if (stackReservationBase_ != 0) {
			manager_.release(stackReservationBase_);
		}
	}
}
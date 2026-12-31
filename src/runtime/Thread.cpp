#include "Thread.h"

#include <cstddef>
#include <cstdint>

#include "common/Types.h"
#include "memory/MemoryConst.h"
#include "memory/MemoryTypes.h"
#include "windows/ThreadStructs.h"

using win::TEB;

using emu::ptr_t;

namespace emu {

	// Stack parameters supplied by the thread caller
	std::expected<void, ThreadError> Thread::initializeStack(size_t reserveSize, size_t commitSize) {

		// Note that windows has more size normalization rules to implement later
		if (stackReservationBase_ != 0) {
			return std::unexpected(ThreadError{ThreadStatus::InvalidThreadState});
		}
		if (commitSize == 0 || commitSize > reserveSize) {
			return std::unexpected(ThreadError{ThreadStatus::InvalidStackSize});
		}

		// Explicitly align sizes up here
		auto alignedReserveOpt = alignUp(reserveSize, ALLOCATION_GRANULARITY);
		if (!alignedReserveOpt) return std::unexpected(ThreadError{ThreadStatus::StackInitializationFailed, alignedReserveOpt.error()});
		ptr_t alignedReserve = *alignedReserveOpt;

		auto alignedCommitOpt = alignUp(commitSize, PAGE_SIZE);
		if (!alignedCommitOpt) return std::unexpected(ThreadError{ThreadStatus::StackInitializationFailed, alignedCommitOpt.error()});
		ptr_t alignedCommit = *alignedCommitOpt;

		auto reserve = manager_.reserve(
			0,
			alignedReserve,
			RegionType::Private,
			PageProtection::NoAccess);

		if (!reserve) return std::unexpected(ThreadError{ThreadStatus::StackInitializationFailed, reserve.error()});
		const ptr_t reserveBase = *reserve;

		ptr_t stackBase = reserveBase + alignedReserve;					// Upper address of stack
		ptr_t stackLimit = stackBase - alignedCommit;					// Lower address of committed region

		auto status = manager_.commit(stackLimit, alignedCommit, PageProtection::ReadWrite);

		if (!status) {
			(void)manager_.release(reserveBase);
			return std::unexpected(ThreadError{ThreadStatus::StackInitializationFailed, status.error()});
		}

		stackReservationBase_ = reserveBase;
		stackLimit_ = stackLimit;
		stackBase_ = stackBase;

		return {};
	}

	std::expected<void, ThreadError> Thread::initializeTeb(ptr_t pebAddress, uint32_t processId, uint32_t threadId) {

		// PEB and stack must be initialized, TEB must not be
		if (tebAddress_ != 0 || stackBase_ == 0 || stackLimit_ == 0 || stackReservationBase_ == 0 || pebAddress == 0) {
			return std::unexpected(ThreadError{ThreadStatus::InvalidThreadState});
		}

		TEB teb{};

		teb.NtTib.StackBase = stackBase_;
		teb.NtTib.StackLimit = stackLimit_;
		teb.DeallocationStack = stackReservationBase_;
		teb.ClientId.UniqueProcess = processId;
		teb.ClientId.UniqueThread = threadId;
		teb.RealClientId = teb.ClientId;
		teb.ProcessEnvironmentBlock = pebAddress;

		auto allocation = manager_.allocate(
			0,
			sizeof(TEB),
			PageProtection::ReadWrite,
			RegionType::Private
		);

		if (!allocation) return std::unexpected(ThreadError{ThreadStatus::TebInitializationFailed, allocation.error()});
		const auto tebAddress = *allocation;

		teb.NtTib.Self = tebAddress;
		teb.StaticUnicodeString.Buffer = tebAddress + offsetof(TEB, StaticUnicodeBuffer);
		teb.StaticUnicodeString.MaximumLength = static_cast<win::WORD>(sizeof(teb.StaticUnicodeBuffer));

		auto status = manager_.writeObject(tebAddress, teb);

		if (!status) {
			(void)manager_.release(tebAddress);
			return std::unexpected(ThreadError{ThreadStatus::TebInitializationFailed, status.error()});
		}

		tebAddress_ = tebAddress;
		threadId_ = threadId;

		return {};
	}

	std::expected<void, ThreadError> Thread::initializeContext(ptr_t entryPoint, ptr_t returnAddress) {

		if (stackBase_ == 0 || stackLimit_ == 0 || stackReservationBase_ == 0) {
			return std::unexpected(ThreadError{ThreadStatus::InvalidThreadState});
		}

		if (tebAddress_ == 0) {
			return std::unexpected(ThreadError{ThreadStatus::InvalidThreadState});
		}

		constexpr size_t shadowSpace = 0x20;
		constexpr size_t returnAddressSize = sizeof(ptr_t);
		constexpr size_t frameSize = shadowSpace + returnAddressSize;

		if (stackBase_ - stackLimit_ < frameSize) {
			return std::unexpected(ThreadError{ThreadStatus::InvalidStackSize});
		}

		const ptr_t initialRsp = stackBase_ - frameSize;

		auto status = manager_.writeObject(
			initialRsp,
			returnAddress
		);

		if (!status) return std::unexpected(ThreadError{ThreadStatus::ContextInitializationFailed, status.error()});

		context_.gsBase = tebAddress_;
		context_.rip = entryPoint;
		context_.rsp = initialRsp;

		return {};

	}

	Thread::~Thread() {
		if (tebAddress_ != 0) {
			(void)manager_.release(tebAddress_);
		}

		if (stackReservationBase_ != 0) {
			(void)manager_.release(stackReservationBase_);
		}
	}
}

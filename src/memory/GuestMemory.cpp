// GuestMemory.cpp 
#include "GuestMemory.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "MemoryConst.h"
#include "MemoryTypes.h"
#include "common/Types.h"

namespace emu {

	MemoryResult<> GuestMemory::mapPage(ptr_t pageBase, PageProtection protection) {

		if (pageBase % PAGE_SIZE != 0) {
			return std::unexpected(MemoryError::MisalignedAddress);
		}

		if (pages_.contains(pageBase)) {
			return std::unexpected(MemoryError::AddressMapped);
		}

		pages_.emplace(pageBase, Page{
			.data = {},
			.protection = protection
			});

		return {};
	}

	MemoryResult<> GuestMemory::unmapPage(ptr_t pageBase) {
		if (pageBase % PAGE_SIZE != 0) {
			return std::unexpected(MemoryError::MisalignedAddress);
		}

		if (!(pages_.contains(pageBase))) {
			return std::unexpected(MemoryError::InvalidAddress);
		}

		pages_.erase(pageBase);

		return {};
	}

	MemoryResult<> GuestMemory::protectPage(ptr_t pageBase, PageProtection protection) {
		if (pageBase % PAGE_SIZE != 0) {
			return std::unexpected(MemoryError::MisalignedAddress);
		}

		if (!(pages_.contains(pageBase))) {
			return std::unexpected(MemoryError::InvalidAddress);
		}

		pages_.at(pageBase).protection = protection;

		return {};
	}

	MemoryResult<> GuestMemory::read(ptr_t address, void* dst, size_t size) const {
		if (!dst) {
			return std::unexpected(MemoryError::InvalidAddress);
		}

		auto status = validateRange(address, size, AccessType::Read);
		if (!status) {
			return status;
		}

		auto* out = static_cast<uint8_t*>(dst);

		size_t remaining = size;
		ptr_t currentAddr = address;

		while (remaining > 0) {
			ptr_t pageBase = alignDown(currentAddr, PAGE_SIZE);
			size_t offset = currentAddr - pageBase;

			const Page& page = pages_.at(pageBase);
			size_t bytesToCopy = std::min(remaining, PAGE_SIZE - offset);

			std::memcpy(out, page.data.data() + offset, bytesToCopy);

			out += bytesToCopy;
			currentAddr += bytesToCopy;
			remaining -= bytesToCopy;
		}

		return {};
	}

	MemoryResult<> GuestMemory::write(ptr_t address, const void* src, size_t size) {
		if (!src) {
			return std::unexpected(MemoryError::InvalidAddress);
		}

		auto status = validateRange(address, size, AccessType::Write);
		if (!status) {
			return status;
		}

		const auto* in = static_cast<const uint8_t*>(src);

		size_t remaining = size;
		ptr_t currentAddr = address;



		while (remaining > 0) {
			ptr_t pageBase = alignDown(currentAddr, PAGE_SIZE);
			size_t offset = currentAddr - pageBase;

			Page& page = pages_.at(pageBase);
			size_t bytesToCopy = std::min(remaining, PAGE_SIZE - offset);

			std::memcpy(page.data.data() + offset, in, bytesToCopy);

			in += bytesToCopy;
			currentAddr += bytesToCopy;
			remaining -= bytesToCopy;
		}

		return {};
	}

	MemoryResult<> GuestMemory::validateRange(ptr_t address, size_t size, AccessType access) const {
		if (size == 0) {
			return {};
		}

		if (size > UINT64_MAX - address) {
			return std::unexpected(MemoryError::AddressOverflow);
		}

		ptr_t currentAddr = address;
		size_t remaining = size;

		while (remaining > 0) {
			ptr_t pageBase = alignDown(currentAddr, PAGE_SIZE);
			size_t offset = currentAddr - pageBase;

			auto it = pages_.find(pageBase);

			if (it == pages_.end()) {
				return std::unexpected(MemoryError::InvalidAddress);
			}

			switch (access) {
			case AccessType::Read:
				if (!canRead(it->second.protection))
					return std::unexpected(MemoryError::AccessViolation);
				break;

			case AccessType::Write:
				if (!canWrite(it->second.protection))
					return std::unexpected(MemoryError::AccessViolation);
				break;

			case AccessType::Execute:
				if (!canExecute(it->second.protection))
					return std::unexpected(MemoryError::AccessViolation);
				break;
			}

			size_t chunk = std::min(remaining, PAGE_SIZE - offset);

			currentAddr += chunk;
			remaining -= chunk;
		}

		return {};
	}

	const Page* GuestMemory::findPage(ptr_t address) const {
		ptr_t pageBase = alignDown(address, PAGE_SIZE);

		auto it = pages_.find(pageBase);

		if (it == pages_.end()) {
			return nullptr;
		}

		return &it->second;
	}

};

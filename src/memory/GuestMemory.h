// GuestMemory.h
#pragma once
#include <cstddef>
#include <unordered_map>

#include "MemoryTypes.h"
#include "common/Types.h"

namespace emu {
	class GuestMemory {
	public:
		[[nodiscard]] MemoryResult<> mapPage(ptr_t pageBase, PageProtection protection);
		[[nodiscard]] MemoryResult<> unmapPage(ptr_t pageBase);
		[[nodiscard]] MemoryResult<> protectPage(ptr_t address, PageProtection protection);

		[[nodiscard]] MemoryResult<> read(ptr_t address, void* dst, size_t size) const;
		[[nodiscard]] MemoryResult<> write(ptr_t address, const void* src, size_t size);

		const Page* findPage(ptr_t address) const;

	private:
		[[nodiscard]] MemoryResult<> validateRange(ptr_t address, size_t size, AccessType access) const;
		std::unordered_map<ptr_t, Page> pages_;
	};
};

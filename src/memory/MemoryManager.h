// MemoryManager.h
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <type_traits>

#include "GuestMemory.h"
#include "MemoryTypes.h"
#include "common/Types.h"

namespace emu {
	class MemoryManager {
	public:
		explicit MemoryManager(GuestMemory& memory) : memory_(memory) {}

		[[nodiscard]] MemoryResult<ptr_t> reserve(
			ptr_t preferredAddress,
			size_t size,
			RegionType type,
			PageProtection protection);

		[[nodiscard]] MemoryResult<> commit(
			ptr_t address,
			size_t size,
			PageProtection protection);

		[[nodiscard]] MemoryResult<> decommit(
			ptr_t address,
			size_t size);

		[[nodiscard]] MemoryResult<> release(
			ptr_t address);

		[[nodiscard]] MemoryResult<ptr_t> allocate(
			ptr_t preferredAddress,
			size_t size,
			PageProtection protection,
			RegionType type);

		[[nodiscard]] MemoryResult<MemoryInfo> query(ptr_t address) const;

		[[nodiscard]] MemoryResult<> read(
			ptr_t address,
			void* dst,
			size_t size) const;

		[[nodiscard]] MemoryResult<> write(
			ptr_t address,
			const void* src,
			size_t size);

		[[nodiscard]] MemoryResult<PageProtection> protect(
			ptr_t address,
			size_t size,
			PageProtection newProtect);

		[[nodiscard]] MemoryResult<std::string> readString(
			ptr_t address,
			size_t maxLen
		) const;

		template <typename T>
		[[nodiscard]] MemoryResult<T> readObject(ptr_t address) const {
			static_assert(std::is_trivially_copyable_v<T>);
			T object{};
			auto result = read(address, &object, sizeof(T));
			if (!result) return std::unexpected(result.error());
			return object;
		}

		template <typename T>
		[[nodiscard]] MemoryResult<> writeObject(ptr_t address, const T& object) {
			static_assert(std::is_trivially_copyable_v<T>);
			return write(address, &object, sizeof(T));
		}

	private:
		const MemoryRegion* findRegion(ptr_t address) const;
		[[nodiscard]] MemoryResult<ptr_t> findFreeAddress(size_t size) const;

		GuestMemory& memory_;
		std::map<ptr_t, MemoryRegion> regions_;
	};
};
// Reservation : 64KiB address aligned (0x10000), of any size
// Any operation should operate under the bounds of one reservation 
// Commit	   : Page align requested address down, page align size up, create (base + size) / PAGE_SIZE pages 
// Allocate    : Combines reserve + commit

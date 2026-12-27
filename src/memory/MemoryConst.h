#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include "common/Types.h"


namespace emu {

    inline constexpr std::size_t PAGE_SIZE = 0x1000;
    inline constexpr uint64_t ALLOCATION_GRANULARITY = 0x10000;
    inline constexpr ptr_t DYNAMIC_BASE = 0x10000;
    inline constexpr ptr_t MAX_USER_ADDRESS_EXCLUSIVE = 0x0000800000000000;

    enum class RegionType {
        Private,
        Image,
        Mapped
    };

    enum class MemoryState {
        Free,
        Reserved,
        Committed
    };

    enum class AccessType {
        Read,
        Write,
        Execute
    };

    enum class MemoryStatus {
        Success,

        InvalidSize,
        InvalidAddress,
        AddressOverflow,
        MisalignedAddress,
        NoFreeAddress,

        AddressMapped,
        AlreadyReserved,
        AlreadyCommitted,

        NotMapped,
        NotReserved,
        NotCommitted,

        RangeCrossesRegion,

        ProtectionViolation,
        AccessViolation,
        RegionNotFound,
        InvalidRelease
    };


    constexpr ptr_t alignDown(ptr_t value, ptr_t alignment) {
        return value & ~(alignment - 1);
    }

    inline std::optional<ptr_t> alignUp(ptr_t value, uint64_t alignment) {
        if (alignment == 0) {
            return std::nullopt;
        }

        if (value > UINT64_MAX - (alignment - 1)) {
            return std::nullopt;
        }

        return (value + alignment - 1) & ~(alignment - 1);
    }

    enum class PageProtection {
        NoAccess = 0x01,
        ReadOnly = 0x02,
        ReadWrite = 0x04,
        WriteCopy = 0x08,
        Execute = 0x10,
        ExecuteRead = 0x20,
        ExecuteReadWrite = 0x40,
        ExecuteWriteCopy = 0x80
    };

    constexpr bool canRead(PageProtection protection) noexcept {
        auto base = static_cast<PageProtection>(static_cast<uint32_t>(protection) & 0xFF);

        switch (base) {
        case PageProtection::ReadOnly:
        case PageProtection::ReadWrite:
        case PageProtection::WriteCopy:
        case PageProtection::ExecuteRead:
        case PageProtection::ExecuteReadWrite:
        case PageProtection::ExecuteWriteCopy:
            return true;

        default:
            return false;
        }
    }

    constexpr bool canWrite(PageProtection protection) noexcept {
        auto base = static_cast<PageProtection>(static_cast<uint32_t>(protection) & 0xFF);

        switch (base) {
        case PageProtection::ReadWrite:
        case PageProtection::WriteCopy:
        case PageProtection::ExecuteReadWrite:
        case PageProtection::ExecuteWriteCopy:
            return true;

        default:
            return false;
        }
    }

    constexpr bool canExecute(PageProtection protection) noexcept {
        auto base = static_cast<PageProtection>(static_cast<uint32_t>(protection) & 0xFF);

        switch (base) {
        case PageProtection::Execute:
        case PageProtection::ExecuteRead:
        case PageProtection::ExecuteReadWrite:
        case PageProtection::ExecuteWriteCopy:
            return true;

        default:
            return false;
        }
    }
};
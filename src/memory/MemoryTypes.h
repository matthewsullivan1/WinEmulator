#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "MemoryConst.h"
#include "common/Types.h"

namespace emu {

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

    enum class MemoryFaultReason {
        Unmapped,
        ProtectionViolation,
        GuardPage,
        InvalidAddress
    };

    enum class PageProtection : uint32_t {
        NoAccess = 0x01,
        ReadOnly = 0x02,
        ReadWrite = 0x04,
        WriteCopy = 0x08,

        Execute = 0x10,
        ExecuteRead = 0x20,
        ExecuteReadWrite = 0x40,
        ExecuteWriteCopy = 0x80,

        Guard = 0x100,
        NoCache = 0x200,
        WriteCombine = 0x400
    };

    struct Page {
        std::array<uint8_t, PAGE_SIZE> data{};
        PageProtection protection = PageProtection::NoAccess;
    };

    struct PageChunk {
        ptr_t pageBase;
        size_t offset;
        size_t size;
    };

    struct MemoryRegion {
        ptr_t base = 0;
        size_t size = 0;
        RegionType type = RegionType::Private;
        PageProtection allocationProtection = PageProtection::NoAccess;
    };

    struct MemoryInfo {
        ptr_t baseAddress = 0;
        ptr_t allocationBase = 0;
        size_t regionSize = 0;

        MemoryState state = MemoryState::Free;
        PageProtection protection = PageProtection::NoAccess;
        PageProtection allocationProtection = PageProtection::NoAccess;
        RegionType type = RegionType::Private;
    };

    struct MemoryResult {
        MemoryStatus status;
        size_t bytesTransferred = 0;

        bool succeeded() const {
            return status == MemoryStatus::Success;
        }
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



    // In the future have memory reads return expected<T, MemoryFault>
    struct MemoryFault {
        ptr_t address;
        AccessType access;
        MemoryFaultReason reason;
    };

}

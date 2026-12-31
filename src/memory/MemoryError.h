#pragma once

#include <expected>

namespace emu {

    enum class MemoryError {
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

    template<class T = void>
    using MemoryResult = std::expected<T, MemoryError>;
}

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include "common/Types.h"


namespace emu {

    constexpr std::size_t PAGE_SIZE = 0x1000;
    constexpr uint64_t ALLOCATION_GRANULARITY = 0x10000;
    constexpr ptr_t DYNAMIC_BASE = 0x10000;
    constexpr ptr_t MAX_USER_ADDRESS_EXCLUSIVE = 0x0000800000000000;

    constexpr ptr_t alignDown(ptr_t value, ptr_t alignment) {
        return value & ~(alignment - 1);
    }

    constexpr std::optional<ptr_t> alignUp(ptr_t value, uint64_t alignment) {
        if (alignment == 0) {
            return std::nullopt;
        }

        if (value > UINT64_MAX - (alignment - 1)) {
            return std::nullopt;
        }

        return (value + alignment - 1) & ~(alignment - 1);
    }




};
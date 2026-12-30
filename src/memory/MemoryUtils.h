#pragma once

#include <cstddef>

#include "MemoryConst.h"
#include "MemoryTypes.h"
#include "common/Types.h"

namespace emu {

    inline PageChunk getPageChunk(ptr_t address, size_t remaining) {
        ptr_t pageBase = alignDown(address, PAGE_SIZE);
        size_t offset = address & (PAGE_SIZE - 1);

        return {
            .pageBase = pageBase,
            .offset = offset,
            .size = (((remaining) < (PAGE_SIZE - offset)) ? (remaining) : (PAGE_SIZE - offset))
        };
    }
}
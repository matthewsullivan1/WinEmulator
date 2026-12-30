#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "common/Types.h"
#include "memory/MemoryTypes.h"

namespace emu {

    enum class ThreadStatus {
        InvalidProcessState,
        InvalidImage,
        StackInitializationFailed,
        TebInitializationFailed,
        ContextInitializationFailed
    };

    struct ThreadCreateInfo {
        ptr_t entryPoint;
        ptr_t returnAddress;

        size_t stackReserveSize;
        size_t stackCommitSize;

        uint32_t threadId;
    };

    struct ThreadError {
        ThreadStatus status;
        std::optional<MemoryStatus> memoryStatus;
    };


}
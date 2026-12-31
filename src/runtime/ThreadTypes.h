#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "common/Types.h"
#include "memory/MemoryTypes.h"

namespace emu {

    enum class ThreadState {
        Created,
        Ready,
        Running,
        Suspended,
        Waiting,
        Terminated
    };

    enum class ThreadStatus {
        InvalidProcessState,
        InvalidThreadState,
        InvalidStackSize,
        StackInitializationFailed,
        TebInitializationFailed,
        ContextInitializationFailed
    };

    struct ThreadCreateInfo {
        ptr_t entryPoint;
        ptr_t returnAddress;

        size_t stackReserveSize;
        size_t stackCommitSize;
    };

    struct ThreadError {
        ThreadStatus status;
        std::optional<MemoryError> cause;
    };


}

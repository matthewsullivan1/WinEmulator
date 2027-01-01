// BootstrapTypes.h

#pragma once

#include <variant>

#include "memory/MemoryTypes.h"
#include "ThreadTypes.h"
#include "loader/LoaderTypes.h"
#include "ProcessTypes.h"

namespace emu {

    enum class BootstrapStatus {
        InvalidProcessState,
        MissingMainModule,
        InvalidEntryPoint,
        NonExecutableEntryPoint
    };

    enum class BootstrapStage {
        ValidateState,
        LoadExecutable,
        ValidateImage,
        InitializePeb,
        LinkModules,
        CreatePrimaryThread
    };

    using BootstrapCause = std::variant<
        BootstrapStatus,
        LoaderError,
        ProcessError,
        MemoryError,
        ThreadError
    >;

    struct BootstrapError {
        BootstrapStage stage;
        BootstrapCause cause;
    };
}

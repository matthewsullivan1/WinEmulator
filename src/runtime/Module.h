#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

#include "common/Types.h"
#include "environment/FileSystemTypes.h"

namespace emu {

    enum class ModuleState {
        Loading,
        Mapped, 
        Loaded,
        Failed
    };

    enum class ModuleInitState {
        Uninitialized, 
        Initializing,
        Initialized,
        Failed
    };

    enum class ImageType {
        Executable,
        DLL
    };

    // Eventually need to add reference counts here
    struct Module {
        std::string name;
        ResolvedPath path;

        ptr_t baseAddress = 0;
        ptr_t entryPoint = 0;
        size_t sizeOfImage = 0;
        ptr_t ldrEntryAddress = 0;
        uint64_t stackReserveSize = 0;
        uint64_t stackCommitSize = 0;

        ImageType type = ImageType::DLL;
        ModuleState state = ModuleState::Loading;
        ModuleInitState initState = ModuleInitState::Uninitialized;

        std::vector<Module*> dependencies;
    };
}; 
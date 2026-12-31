#pragma once

#include <string>

namespace emu {
    enum class MemoryError;
    struct MappedPeError;
    struct EnvironmentError;
    struct BootstrapError;
    struct LoaderError;

    const char* describe(MemoryError error);
    std::string describe(const MappedPeError& error);
    std::string describe(const EnvironmentError& error);
    std::string describe(const BootstrapError& error);
    std::string describe(const LoaderError& error);
}

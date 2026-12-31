#pragma once

#include "windows/PeStructs.h"
#include "memory/MemoryTypes.h"
#include "pe/PeTypes.h"
#include <variant>

#include <cstddef>
#include <expected>

namespace emu {

class MemoryManager;
struct Module;

// A snapshot of the headers in guest memory. PEFile describes the on-disk file.
struct MappedPeHeaders {
    win::IMAGE_DOS_HEADER dos{};
    win::IMAGE_NT_HEADERS nt{};
    std::size_t sectionTableRva = 0;
};

struct MappedPeError {
    const char* context;
    std::variant<PEError, MemoryError> cause;
};

std::expected<MappedPeHeaders, MappedPeError> readMappedPeHeaders(
    const MemoryManager& memory, const Module& module);

}

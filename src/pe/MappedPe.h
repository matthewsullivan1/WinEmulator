#pragma once

#include "windows/PeStructs.h"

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

std::expected<MappedPeHeaders, const char*> readMappedPeHeaders(
    const MemoryManager& memory, const Module& module);

}

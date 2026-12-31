#include "MappedPe.h"

#include <cstddef>
#include <expected>

#include "memory/MemoryConst.h"
#include "memory/MemoryManager.h"
#include "memory/MemoryTypes.h"
#include "runtime/Module.h"
#include "windows/PeStructs.h"
#include "windows/WinTypes.h"

namespace emu {

std::expected<MappedPeHeaders, MappedPeError> readMappedPeHeaders(
    const MemoryManager& memory, const Module& module)
{
    const auto base = module.baseAddress;
    const auto size = module.sizeOfImage;
    if (base >= MAX_USER_ADDRESS_EXCLUSIVE || size > MAX_USER_ADDRESS_EXCLUSIVE - base)
        return std::unexpected(MappedPeError{"The module extends outside guest memory.", MemoryError::InvalidAddress});

    MappedPeHeaders headers;
    auto& dos = headers.dos;
    auto& nt = headers.nt;
    if (size < sizeof(dos)) return std::unexpected(MappedPeError{"Truncated DOS header.", PEError::InvalidDOSHeader});
    auto readDos = memory.readObject<win::IMAGE_DOS_HEADER>(base);
    if (!readDos) return std::unexpected(MappedPeError{"Cannot read the DOS header.", readDos.error()});
    dos = *readDos;
    if (dos.e_magic != win::IMAGE_DOS_SIGNATURE)
        return std::unexpected(MappedPeError{"Invalid DOS signature.", PEError::InvalidDOSHeader});
    if (dos.e_lfanew < static_cast<win::LONG>(sizeof(dos)))
        return std::unexpected(MappedPeError{"Invalid NT header offset (e_lfanew).", PEError::InvalidNTHeader});

    const auto ntRva = static_cast<std::size_t>(dos.e_lfanew);
    if (ntRva > size || sizeof(nt) > size - ntRva)
        return std::unexpected(MappedPeError{"The NT headers extend beyond the mapped image.", PEError::InvalidNTHeader});
    auto readNt = memory.readObject<win::IMAGE_NT_HEADERS>(base + ntRva);
    if (!readNt) return std::unexpected(MappedPeError{"Cannot read the NT headers.", readNt.error()});
    nt = *readNt;
    if (nt.Signature != win::IMAGE_NT_SIGNATURE)
        return std::unexpected(MappedPeError{"Invalid PE signature.", PEError::InvalidNTHeader});

    const auto& file = nt.FileHeader;
    const auto& opt = nt.OptionalHeader;
    if (file.Machine != win::IMAGE_FILE_MACHINE_AMD64 ||
        file.SizeOfOptionalHeader < sizeof(opt) || opt.Magic != win::IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        return std::unexpected(MappedPeError{"Expected an AMD64 PE32+ optional header.", PEError::InvalidOptionalHeader});
    if (opt.NumberOfRvaAndSizes > win::IMAGE_NUMBEROF_DIRECTORY_ENTRIES)
        return std::unexpected(MappedPeError{"Invalid number of data directories.", PEError::InvalidOptionalHeader});

    // The optional header may have trailing bytes beyond the fields we know.
    headers.sectionTableRva = ntRva + offsetof(win::IMAGE_NT_HEADERS, OptionalHeader)
                            + file.SizeOfOptionalHeader;
    if (opt.SizeOfHeaders > size || headers.sectionTableRva > opt.SizeOfHeaders ||
        file.NumberOfSections == 0 ||
        file.NumberOfSections > (opt.SizeOfHeaders - headers.sectionTableRva) / sizeof(win::IMAGE_SECTION_HEADER))
        return std::unexpected(MappedPeError{"Invalid section table range in the mapped headers.", PEError::InvalidSectionTable});

    return headers;
}

}

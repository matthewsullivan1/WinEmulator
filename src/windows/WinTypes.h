#pragma once

#include <cstdint>

// Fixed-width Windows x64 guest types. Addresses are guest values, never host pointers.
namespace win {
    using BYTE = std::uint8_t;
    using WORD = std::uint16_t;
    using DWORD = std::uint32_t;
    using LONG = std::int32_t;
    using ULONG = std::uint32_t;
    using WCHAR = char16_t;
    using HANDLE = std::uint64_t;
    using PVOID = std::uint64_t;
    using ULONGLONG = std::uint64_t;

    static_assert(sizeof(BYTE) == 1);
    static_assert(sizeof(WORD) == 2);
    static_assert(sizeof(DWORD) == 4);
    static_assert(sizeof(LONG) == 4);
    static_assert(sizeof(ULONG) == 4);
    static_assert(sizeof(WCHAR) == 2);
    static_assert(sizeof(HANDLE) == 8);
    static_assert(sizeof(PVOID) == 8);
    static_assert(sizeof(ULONGLONG) == 8);
} // namespace win

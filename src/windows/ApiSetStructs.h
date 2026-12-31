#pragma once

#include <cstddef>
#include <type_traits>

#include "windows/WinTypes.h"

namespace win {

    // Version 6 API-set namespace. Offsets are relative to the namespace base.
    struct API_SET_NAMESPACE {
        ULONG Version;
        ULONG Size;
        ULONG Flags;
        ULONG Count;
        ULONG EntryOffset;
        ULONG HashOffset;
        ULONG HashFactor;
    };

    struct API_SET_NAMESPACE_ENTRY {
        ULONG Flags;
        ULONG NameOffset;
        ULONG NameLength;
        ULONG HashedLength;
        ULONG ValueOffset;
        ULONG ValueCount;
    };

    struct API_SET_HASH_ENTRY {
        ULONG Hash;
        ULONG Index;
    };

    struct API_SET_VALUE_ENTRY {
        ULONG Flags;
        ULONG NameOffset;
        ULONG NameLength;
        ULONG ValueOffset;
        ULONG ValueLength;
    };

    static_assert(sizeof(API_SET_NAMESPACE) == 0x1C);
    static_assert(offsetof(API_SET_NAMESPACE, EntryOffset) == 0x10);
    static_assert(sizeof(API_SET_NAMESPACE_ENTRY) == 0x18);
    static_assert(offsetof(API_SET_NAMESPACE_ENTRY, ValueOffset) == 0x10);
    static_assert(sizeof(API_SET_HASH_ENTRY) == 0x08);
    static_assert(sizeof(API_SET_VALUE_ENTRY) == 0x14);
    static_assert(offsetof(API_SET_VALUE_ENTRY, ValueOffset) == 0x0C);
    static_assert(std::is_standard_layout_v<API_SET_NAMESPACE> && std::is_trivially_copyable_v<API_SET_NAMESPACE>);

} // namespace win

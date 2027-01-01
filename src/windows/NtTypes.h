#pragma once

#include <cstddef>
#include <type_traits>

#include "windows/WinTypes.h"

namespace win {

    struct LIST_ENTRY {
        PVOID Flink;
        PVOID Blink;
    };

    struct UNICODE_STRING {
        WORD Length;
        WORD MaximumLength;
        DWORD Padding;
        PVOID Buffer;
    };

    struct STRING {
        WORD Length;
        WORD MaximumLength;
        DWORD Padding;
        PVOID Buffer;
    };

    struct CLIENT_ID {
        HANDLE UniqueProcess;
        HANDLE UniqueThread;
    };

    struct GUID {
        ULONG Data1;
        WORD Data2;
        WORD Data3;
        BYTE Data4[8];
    };

    struct PROCESSOR_NUMBER {
        WORD Group;
        BYTE Number;
        BYTE Reserved;
    };

    struct RTL_BALANCED_NODE {
        struct CHILD_LINKS {
            PVOID Left;
            PVOID Right;
        };
        union {
            PVOID Children[2];
            CHILD_LINKS Links;
        };
        // The low bits of the parent pointer encode the node color or balance.
        ULONGLONG ParentValue;
        static constexpr ULONGLONG Red = 0x1;
        static constexpr ULONGLONG Balance = 0x3;
    };

    static_assert(sizeof(LIST_ENTRY) == 0x10 && offsetof(LIST_ENTRY, Blink) == 0x08);
    static_assert(sizeof(UNICODE_STRING) == 0x10 && offsetof(UNICODE_STRING, Buffer) == 0x08);
    static_assert(sizeof(CLIENT_ID) == 0x10 && offsetof(CLIENT_ID, UniqueThread) == 0x08);
    static_assert(sizeof(GUID) == 0x10 && offsetof(GUID, Data4) == 0x08);
    static_assert(sizeof(PROCESSOR_NUMBER) == 4);
    static_assert(sizeof(RTL_BALANCED_NODE) == 0x18 && offsetof(RTL_BALANCED_NODE, ParentValue) == 0x10);
    static_assert(std::is_standard_layout_v<UNICODE_STRING> && std::is_trivially_copyable_v<UNICODE_STRING>);
    static_assert(std::is_standard_layout_v<LIST_ENTRY> && std::is_trivially_copyable_v<LIST_ENTRY>);
    static_assert(sizeof(STRING) == 0x10);
    static_assert(offsetof(STRING, Buffer) == 0x08);

} // namespace win

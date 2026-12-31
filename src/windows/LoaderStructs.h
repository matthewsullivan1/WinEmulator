#pragma once

#include <cstddef>
#include <type_traits>

#include "windows/NtTypes.h"

// Windows 10 x64 guest layout from ntdll.dll 10.0.19041.3636.
// Microsoft ntdll.pdb A372A05A-DCAA-11CA-41FD-4A931AB93BB3, DBI age 1.
namespace win {

    struct PEB_LDR_DATA {
        ULONG Length;                                   // 0x000
        BYTE Initialized;                               // 0x004
        HANDLE SsHandle;                                // 0x008
        LIST_ENTRY InLoadOrderModuleList;               // 0x010
        LIST_ENTRY InMemoryOrderModuleList;             // 0x020
        LIST_ENTRY InInitializationOrderModuleList;     // 0x030
        PVOID EntryInProgress;                          // 0x040
        BYTE ShutdownInProgress;                        // 0x048
        HANDLE ShutdownThreadId;                        // 0x050
    };

    static_assert(std::is_standard_layout_v<PEB_LDR_DATA> && std::is_trivially_copyable_v<PEB_LDR_DATA>);
    static_assert(alignof(PEB_LDR_DATA) == 8);
    static_assert(sizeof(PEB_LDR_DATA) == 0x58);
    static_assert(offsetof(PEB_LDR_DATA, InLoadOrderModuleList) == 0x010);
    static_assert(offsetof(PEB_LDR_DATA, InMemoryOrderModuleList) == 0x020);
    static_assert(offsetof(PEB_LDR_DATA, InInitializationOrderModuleList) == 0x030);
    static_assert(offsetof(PEB_LDR_DATA, EntryInProgress) == 0x040);

    enum class LDR_DLL_LOAD_REASON : LONG {
        LoadReasonStaticDependency = 0,
        LoadReasonStaticForwarderDependency = 1,
        LoadReasonDynamicForwarderDependency = 2,
        LoadReasonDelayloadDependency = 3,
        LoadReasonDynamicLoad = 4,
        LoadReasonAsImageLoad = 5,
        LoadReasonAsDataLoad = 6,
        LoadReasonEnclavePrimary = 7,
        LoadReasonEnclaveDependency = 8,
        LoadReasonUnknown = -1,
    };

    struct LDR_DATA_TABLE_ENTRY {
        LIST_ENTRY InLoadOrderLinks;                    // 0x000
        LIST_ENTRY InMemoryOrderLinks;                  // 0x010
        LIST_ENTRY InInitializationOrderLinks;          // 0x020
        PVOID DllBase;                                  // 0x030
        PVOID EntryPoint;                               // 0x038
        ULONG SizeOfImage;                              // 0x040
        UNICODE_STRING FullDllName;                     // 0x048
        UNICODE_STRING BaseDllName;                     // 0x058

        union {
            ULONG Flags;                                // 0x068
            BYTE FlagGroup[4];
        };
        WORD ObsoleteLoadCount;                         // 0x06C
        WORD TlsIndex;                                  // 0x06E
        LIST_ENTRY HashLinks;                           // 0x070
        ULONG TimeDateStamp;                            // 0x080
        PVOID EntryPointActivationContext;              // 0x088
        PVOID Lock;                                     // 0x090
        PVOID DdagNode;                                 // 0x098
        LIST_ENTRY NodeModuleLink;                      // 0x0A0
        PVOID LoadContext;                              // 0x0B0
        PVOID ParentDllBase;                            // 0x0B8
        PVOID SwitchBackContext;                        // 0x0C0

        RTL_BALANCED_NODE BaseAddressIndexNode;         // 0x0C8
        RTL_BALANCED_NODE MappingInfoIndexNode;         // 0x0E0
        ULONGLONG OriginalBase;                         // 0x0F8
        std::int64_t LoadTime;                          // 0x100
        ULONG BaseNameHashValue;                        // 0x108
        LDR_DLL_LOAD_REASON LoadReason;                 // 0x10C
        ULONG ImplicitPathOptions;                      // 0x110
        ULONG ReferenceCount;                           // 0x114
        ULONG DependentLoadFlags;                       // 0x118
        BYTE SigningLevel;                              // 0x11C

        // Masks keep flag positions independent of the host compiler's bit-field layout.
        enum ModuleFlag : ULONG {
            PackagedBinary = 0x00000001,
            MarkedForRemoval = 0x00000002,
            ImageDll = 0x00000004,
            LoadNotificationsSent = 0x00000008,
            TelemetryEntryProcessed = 0x00000010,
            ProcessStaticImport = 0x00000020,
            InLegacyLists = 0x00000040,
            InIndexes = 0x00000080,
            ShimDll = 0x00000100,
            InExceptionTable = 0x00000200,
            ReservedFlags1 = 0x00000C00,
            LoadInProgress = 0x00001000,
            LoadConfigProcessed = 0x00002000,
            EntryProcessed = 0x00004000,
            ProtectDelayLoad = 0x00008000,
            ReservedFlags3 = 0x00030000,
            DontCallForThreads = 0x00040000,
            ProcessAttachCalled = 0x00080000,
            ProcessAttachFailed = 0x00100000,
            CorDeferredValidate = 0x00200000,
            CorImage = 0x00400000,
            DontRelocate = 0x00800000,
            CorILOnly = 0x01000000,
            ChpeImage = 0x02000000,
            ReservedFlags5 = 0x0C000000,
            Redirected = 0x10000000,
            ReservedFlags6 = 0x60000000,
            CompatDatabaseProcessed = 0x80000000,
        };
    };

    static_assert(std::is_standard_layout_v<LDR_DATA_TABLE_ENTRY> && std::is_trivially_copyable_v<LDR_DATA_TABLE_ENTRY>);
    static_assert(alignof(LDR_DATA_TABLE_ENTRY) == 8);
    static_assert(sizeof(LDR_DATA_TABLE_ENTRY) == 0x120);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, InLoadOrderLinks) == 0x000);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks) == 0x010);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, InInitializationOrderLinks) == 0x020);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, DllBase) == 0x030);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, EntryPoint) == 0x038);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, SizeOfImage) == 0x040);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, FullDllName) == 0x048);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, BaseDllName) == 0x058);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, Flags) == 0x068);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, TlsIndex) == 0x06E);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, BaseAddressIndexNode) == 0x0C8);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, LoadReason) == 0x10C);
    static_assert(offsetof(LDR_DATA_TABLE_ENTRY, SigningLevel) == 0x11C);

} // namespace win

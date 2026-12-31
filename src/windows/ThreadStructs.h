#pragma once

#include <cstddef>
#include <type_traits>

#include "windows/NtTypes.h"

// Windows 10 x64 guest layout from ntdll.dll 10.0.19041.3636.
// Microsoft ntdll.pdb A372A05A-DCAA-11CA-41FD-4A931AB93BB3, DBI age 1.
namespace win {

    struct NT_TIB {
        PVOID ExceptionList;
        PVOID StackBase;
        PVOID StackLimit;
        PVOID SubSystemTib;
        union {
            PVOID FiberData;
            ULONG Version;
        };
        PVOID ArbitraryUserPointer;
        PVOID Self;
    };

    static_assert(sizeof(NT_TIB) == 0x38);
    static_assert(offsetof(NT_TIB, StackBase) == 0x08);
    static_assert(offsetof(NT_TIB, StackLimit) == 0x10);
    static_assert(offsetof(NT_TIB, Self) == 0x30);

    struct ACTIVATION_CONTEXT_STACK {
        PVOID ActiveFrame;
        LIST_ENTRY FrameListCache;
        ULONG Flags;
        ULONG NextCookieSequenceNumber;
        ULONG StackId;
    };

    static_assert(sizeof(ACTIVATION_CONTEXT_STACK) == 0x28);
    static_assert(offsetof(ACTIVATION_CONTEXT_STACK, FrameListCache) == 0x08);

    struct GDI_TEB_BATCH {
        ULONG OffsetAndFlags;
        ULONGLONG HDC;
        ULONG Buffer[310];

        static constexpr ULONG OffsetMask = 0x7FFFFFFF;
        static constexpr ULONG HasRenderingCommand = 0x80000000;
    };

    static_assert(sizeof(GDI_TEB_BATCH) == 0x4E8);
    static_assert(offsetof(GDI_TEB_BATCH, Buffer) == 0x10);

    struct IDEAL_PROCESSOR_BYTES {
        BYTE ReservedPad0;
        BYTE ReservedPad1;
        BYTE ReservedPad2;
        BYTE IdealProcessor;
    };

    static_assert(sizeof(IDEAL_PROCESSOR_BYTES) == 4);

    struct TEB {
        NT_TIB NtTib;                                   // 0x000
        PVOID EnvironmentPointer;                       // 0x038
        CLIENT_ID ClientId;                             // 0x040
        HANDLE ActiveRpcHandle;                         // 0x050
        PVOID ThreadLocalStoragePointer;                // 0x058
        PVOID ProcessEnvironmentBlock;                  // 0x060
        ULONG LastErrorValue;                           // 0x068
        ULONG CountOfOwnedCriticalSections;             // 0x06C
        PVOID CsrClientThread;                          // 0x070
        PVOID Win32ThreadInfo;                          // 0x078

        ULONG User32Reserved[26];                       // 0x080
        ULONG UserReserved[5];                          // 0x0E8
        PVOID WOW32Reserved;                            // 0x100
        ULONG CurrentLocale;                            // 0x108
        ULONG FpSoftwareStatusRegister;                 // 0x10C
        PVOID ReservedForDebuggerInstrumentation[16];   // 0x110
        PVOID SystemReserved1[30];                      // 0x190

        char PlaceholderCompatibilityMode;              // 0x280
        BYTE PlaceholderHydrationAlwaysExplicit;        // 0x281
        char PlaceholderReserved[10];                   // 0x282
        ULONG ProxiedProcessId;                         // 0x28C

        ACTIVATION_CONTEXT_STACK ActivationStack;       // 0x290 (_ActivationStack)
        BYTE WorkingOnBehalfTicket[8];                  // 0x2B8
        LONG ExceptionCode;                             // 0x2C0
        BYTE Padding0[4];                               // 0x2C4
        PVOID ActivationContextStackPointer;            // 0x2C8
        ULONGLONG InstrumentationCallbackSp;            // 0x2D0
        ULONGLONG InstrumentationCallbackPreviousPc;    // 0x2D8
        ULONGLONG InstrumentationCallbackPreviousSp;    // 0x2E0
        ULONG TxFsContext;                              // 0x2E8
        BYTE InstrumentationCallbackDisabled;           // 0x2EC
        BYTE UnalignedLoadStoreExceptions;              // 0x2ED
        BYTE Padding1[2];                               // 0x2EE

        GDI_TEB_BATCH GdiTebBatch;                      // 0x2F0
        CLIENT_ID RealClientId;                         // 0x7D8
        HANDLE GdiCachedProcessHandle;                  // 0x7E8
        ULONG GdiClientPID;                             // 0x7F0
        ULONG GdiClientTID;                             // 0x7F4
        PVOID GdiThreadLocalInfo;                       // 0x7F8
        ULONGLONG Win32ClientInfo[62];                  // 0x800

        PVOID glDispatchTable[233];                     // 0x9F0
        ULONGLONG glReserved1[29];                      // 0x1138
        PVOID glReserved2;                              // 0x1220
        PVOID glSectionInfo;                            // 0x1228
        PVOID glSection;                                // 0x1230
        PVOID glTable;                                  // 0x1238
        PVOID glCurrentRC;                              // 0x1240
        PVOID glContext;                                // 0x1248

        ULONG LastStatusValue;                          // 0x1250
        BYTE Padding2[4];                               // 0x1254
        UNICODE_STRING StaticUnicodeString;             // 0x1258
        WCHAR StaticUnicodeBuffer[261];                 // 0x1268
        BYTE Padding3[6];                               // 0x1472

        PVOID DeallocationStack;                        // 0x1478
        PVOID TlsSlots[64];                             // 0x1480
        LIST_ENTRY TlsLinks;                            // 0x1680
        PVOID Vdm;                                      // 0x1690
        PVOID ReservedForNtRpc;                         // 0x1698
        PVOID DbgSsReserved[2];                         // 0x16A0
        ULONG HardErrorMode;                            // 0x16B0
        BYTE Padding4[4];                               // 0x16B4
        PVOID Instrumentation[11];                      // 0x16B8

        GUID ActivityId;                                // 0x1710
        PVOID SubProcessTag;                            // 0x1720
        PVOID PerflibData;                              // 0x1728
        PVOID EtwTraceData;                             // 0x1730
        PVOID WinSockData;                              // 0x1738

        ULONG GdiBatchCount;                            // 0x1740
        union {
            PROCESSOR_NUMBER CurrentIdealProcessor;      // 0x1744
            ULONG IdealProcessorValue;
            IDEAL_PROCESSOR_BYTES IdealProcessorBytes;
        };
        ULONG GuaranteedStackBytes;                     // 0x1748
        BYTE Padding5[4];                               // 0x174C
        PVOID ReservedForPerf;                          // 0x1750
        PVOID ReservedForOle;                           // 0x1758
        ULONG WaitingOnLoaderLock;                      // 0x1760
        BYTE Padding6[4];                               // 0x1764
        PVOID SavedPriorityState;                       // 0x1768
        ULONGLONG ReservedForCodeCoverage;              // 0x1770
        PVOID ThreadPoolData;                           // 0x1778

        PVOID TlsExpansionSlots;                        // 0x1780
        PVOID DeallocationBStore;                       // 0x1788
        PVOID BStoreLimit;                              // 0x1790
        ULONG MuiGeneration;                            // 0x1798
        ULONG IsImpersonating;                          // 0x179C
        PVOID NlsCache;                                 // 0x17A0
        PVOID pShimData;                                // 0x17A8
        ULONG HeapData;                                 // 0x17B0
        BYTE Padding7[4];                               // 0x17B4

        HANDLE CurrentTransactionHandle;                // 0x17B8
        PVOID ActiveFrame;                              // 0x17C0
        PVOID FlsData;                                  // 0x17C8
        PVOID PreferredLanguages;                       // 0x17D0
        PVOID UserPrefLanguages;                        // 0x17D8
        PVOID MergedPrefLanguages;                      // 0x17E0
        ULONG MuiImpersonation;                         // 0x17E8

        WORD CrossTebFlags;                             // 0x17EC
        WORD SameTebFlags;                              // 0x17EE

        PVOID TxnScopeEnterCallback;                    // 0x17F0
        PVOID TxnScopeExitCallback;                     // 0x17F8
        PVOID TxnScopeContext;                          // 0x1800
        ULONG LockCount;                                // 0x1808
        LONG WowTebOffset;                              // 0x180C
        PVOID ResourceRetValue;                         // 0x1810
        PVOID ReservedForWdf;                           // 0x1818
        ULONGLONG ReservedForCrt;                       // 0x1820
        GUID EffectiveContainerId;                      // 0x1828

        // Masks keep flag positions independent of the host compiler's bit-field layout.
        enum CrossTebFlag : WORD {
            SpareCrossTebBits = 0xFFFF,
        };
        enum SameTebFlag : WORD {
            SafeThunkCall = 0x0001,
            InDebugPrint = 0x0002,
            HasFiberData = 0x0004,
            SkipThreadAttach = 0x0008,
            WerInShipAssertCode = 0x0010,
            RanProcessInit = 0x0020,
            ClonedThread = 0x0040,
            SuppressDebugMsg = 0x0080,
            DisableUserStackWalk = 0x0100,
            RtlExceptionAttached = 0x0200,
            InitialThread = 0x0400,
            SessionAware = 0x0800,
            LoadOwner = 0x1000,
            LoaderWorker = 0x2000,
            SkipLoaderInit = 0x4000,
            SpareSameTebBits = 0x8000,
        };
    };

    static_assert(std::is_standard_layout_v<TEB> && std::is_trivially_copyable_v<TEB>);
    static_assert(alignof(TEB) == 8);
    static_assert(sizeof(TEB) == 0x1838);
    static_assert(offsetof(TEB, NtTib) == 0x000);
    static_assert(offsetof(TEB, ClientId) == 0x040);
    static_assert(offsetof(TEB, ThreadLocalStoragePointer) == 0x058);
    static_assert(offsetof(TEB, ProcessEnvironmentBlock) == 0x060);
    static_assert(offsetof(TEB, LastErrorValue) == 0x068);
    static_assert(offsetof(TEB, WOW32Reserved) == 0x100);
    static_assert(offsetof(TEB, ActivationStack) == 0x290);
    static_assert(offsetof(TEB, GdiTebBatch) == 0x2F0);
    static_assert(offsetof(TEB, RealClientId) == 0x7D8);
    static_assert(offsetof(TEB, Win32ClientInfo) == 0x800);
    static_assert(offsetof(TEB, glDispatchTable) == 0x9F0);
    static_assert(offsetof(TEB, LastStatusValue) == 0x1250);
    static_assert(offsetof(TEB, StaticUnicodeString) == 0x1258);
    static_assert(offsetof(TEB, StaticUnicodeBuffer) == 0x1268);
    static_assert(offsetof(TEB, DeallocationStack) == 0x1478);
    static_assert(offsetof(TEB, TlsSlots) == 0x1480);
    static_assert(offsetof(TEB, TlsLinks) == 0x1680);
    static_assert(offsetof(TEB, ActivityId) == 0x1710);
    static_assert(offsetof(TEB, CurrentIdealProcessor) == 0x1744);
    static_assert(offsetof(TEB, TlsExpansionSlots) == 0x1780);
    static_assert(offsetof(TEB, FlsData) == 0x17C8);
    static_assert(offsetof(TEB, CrossTebFlags) == 0x17EC);
    static_assert(offsetof(TEB, SameTebFlags) == 0x17EE);
    static_assert(offsetof(TEB, WowTebOffset) == 0x180C);
    static_assert(offsetof(TEB, EffectiveContainerId) == 0x1828);

} // namespace win

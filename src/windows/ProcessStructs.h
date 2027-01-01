#pragma once

#include <cstddef>
#include <type_traits>

#include "windows/NtTypes.h"

// Windows 10 x64 guest layout from ntdll.dll 10.0.19041.3636.
// Microsoft ntdll.pdb A372A05A-DCAA-11CA-41FD-4A931AB93BB3, DBI age 1.
namespace win {

    struct CURDIR {
        UNICODE_STRING DosPath;
        HANDLE Handle;              // open handle to directory to prevent deletion while in use by process
    };

    static_assert(sizeof(CURDIR) == 0x18);
    static_assert(offsetof(CURDIR, Handle) == 0x10);

    struct RTL_DRIVE_LETTER_CURDIR {
        WORD Flags;
        WORD Length;
        ULONG TimeStamp;
        STRING DosPath;
    };

    static_assert(sizeof(RTL_DRIVE_LETTER_CURDIR) == 0x18);
    static_assert(offsetof(RTL_DRIVE_LETTER_CURDIR, DosPath) == 0x08);

    struct RTL_USER_PROCESS_PARAMETERS {
        ULONG MaximumLength;                            // 0x000        Total capacity allocated for parameter block, including the strings that follow the struct
        ULONG Length;                                   // 0x004        Length of parameter block - struct + strings - note that max length includes extra space following the params
        ULONG Flags;                                    // 0x008
        ULONG DebugFlags;                               // 0x00C

        HANDLE ConsoleHandle;                           // 0x010
        ULONG ConsoleFlags;                             // 0x018
        HANDLE StandardInput;                           // 0x020
        HANDLE StandardOutput;                          // 0x028
        HANDLE StandardError;                           // 0x030

        CURDIR CurrentDirectory;                        // 0x038
        UNICODE_STRING DllPath;                         // 0x050
        UNICODE_STRING ImagePathName;                   // 0x060
        UNICODE_STRING CommandLine;                     // 0x070
        PVOID Environment;                              // 0x080

        ULONG StartingX;                                // 0x088
        ULONG StartingY;                                // 0x08C
        ULONG CountX;                                   // 0x090
        ULONG CountY;                                   // 0x094
        ULONG CountCharsX;                              // 0x098
        ULONG CountCharsY;                              // 0x09C
        ULONG FillAttribute;                            // 0x0A0
        ULONG WindowFlags;                              // 0x0A4
        ULONG ShowWindowFlags;                          // 0x0A8

        UNICODE_STRING WindowTitle;                     // 0x0B0
        UNICODE_STRING DesktopInfo;                     // 0x0C0
        UNICODE_STRING ShellInfo;                       // 0x0D0
        UNICODE_STRING RuntimeData;                     // 0x0E0

        RTL_DRIVE_LETTER_CURDIR CurrentDirectores[32];  // 0x0F0

        ULONGLONG EnvironmentSize;                      // 0x3F0
        ULONGLONG EnvironmentVersion;                   // 0x3F8
        PVOID PackageDependencyData;                    // 0x400
        ULONG ProcessGroupId;                           // 0x408
        ULONG LoaderThreads;                            // 0x40C
        UNICODE_STRING RedirectionDllName;              // 0x410
        UNICODE_STRING HeapPartitionName;               // 0x420

        PVOID DefaultThreadpoolCpuSetMasks;             // 0x430
        ULONG DefaultThreadpoolCpuSetMaskCount;         // 0x438
        ULONG DefaultThreadpoolThreadMaximum;           // 0x43C
    }; // RTL_USER_PROCESS_PARAMETERS

    static_assert(sizeof(RTL_USER_PROCESS_PARAMETERS) == 0x440);
    static_assert(alignof(RTL_USER_PROCESS_PARAMETERS) == 8);
    static_assert(std::is_standard_layout_v<RTL_USER_PROCESS_PARAMETERS>);
    static_assert(std::is_trivially_copyable_v<RTL_USER_PROCESS_PARAMETERS>);

    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, StandardInput) == 0x020);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, CurrentDirectory) == 0x038);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, DllPath) == 0x050);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, ImagePathName) == 0x060);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, CommandLine) == 0x070);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, Environment) == 0x080);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, WindowTitle) == 0x0B0);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, CurrentDirectores) == 0x0F0);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, EnvironmentSize) == 0x3F0);
    static_assert(offsetof(RTL_USER_PROCESS_PARAMETERS, DefaultThreadpoolThreadMaximum) == 0x43C);


    struct PEB {
        BYTE InheritedAddressSpace;                     // 0x000
        BYTE ReadImageFileExecOptions;                  // 0x001
        BYTE BeingDebugged;                             // 0x002
        BYTE BitField;                                  // 0x003
        BYTE Padding0[4];                               // 0x004
        HANDLE Mutant;                                  // 0x008
        PVOID ImageBaseAddress;                         // 0x010
        PVOID Ldr;                                      // 0x018
        PVOID ProcessParameters;                        // 0x020
        PVOID SubSystemData;                            // 0x028
        PVOID ProcessHeap;                              // 0x030
        PVOID FastPebLock;                              // 0x038
        PVOID AtlThunkSListPtr;                         // 0x040
        PVOID IFEOKey;                                  // 0x048

        ULONG CrossProcessFlags;                        // 0x050
        BYTE Padding1[4];                               // 0x054
        union {
            PVOID KernelCallbackTable;                  // 0x058
            PVOID UserSharedInfoPtr;
        };
        ULONG SystemReserved;                           // 0x060
        ULONG AtlThunkSListPtr32;                       // 0x064
        PVOID ApiSetMap;                                // 0x068

        ULONG TlsExpansionCounter;                      // 0x070
        BYTE Padding2[4];                               // 0x074
        PVOID TlsBitmap;                                // 0x078
        ULONG TlsBitmapBits[2];                         // 0x080
        PVOID ReadOnlySharedMemoryBase;                 // 0x088
        PVOID SharedData;                               // 0x090
        PVOID ReadOnlyStaticServerData;                 // 0x098
        PVOID AnsiCodePageData;                         // 0x0A0
        PVOID OemCodePageData;                          // 0x0A8
        PVOID UnicodeCaseTableData;                     // 0x0B0

        ULONG NumberOfProcessors;                       // 0x0B8
        ULONG NtGlobalFlag;                             // 0x0BC
        std::int64_t CriticalSectionTimeout;            // 0x0C0
        ULONGLONG HeapSegmentReserve;                   // 0x0C8
        ULONGLONG HeapSegmentCommit;                    // 0x0D0
        ULONGLONG HeapDeCommitTotalFreeThreshold;       // 0x0D8
        ULONGLONG HeapDeCommitFreeBlockThreshold;       // 0x0E0
        ULONG NumberOfHeaps;                            // 0x0E8
        ULONG MaximumNumberOfHeaps;                     // 0x0EC
        PVOID ProcessHeaps;                             // 0x0F0

        PVOID GdiSharedHandleTable;                     // 0x0F8
        PVOID ProcessStarterHelper;                     // 0x100
        ULONG GdiDCAttributeList;                       // 0x108
        BYTE Padding3[4];                               // 0x10C
        PVOID LoaderLock;                               // 0x110

        ULONG OSMajorVersion;                           // 0x118
        ULONG OSMinorVersion;                           // 0x11C
        WORD OSBuildNumber;                             // 0x120
        WORD OSCSDVersion;                              // 0x122
        ULONG OSPlatformId;                             // 0x124
        ULONG ImageSubsystem;                           // 0x128
        ULONG ImageSubsystemMajorVersion;               // 0x12C
        ULONG ImageSubsystemMinorVersion;               // 0x130
        BYTE Padding4[4];                               // 0x134
        ULONGLONG ActiveProcessAffinityMask;            // 0x138
        ULONG GdiHandleBuffer[60];                      // 0x140

        PVOID PostProcessInitRoutine;                   // 0x230
        PVOID TlsExpansionBitmap;                       // 0x238
        ULONG TlsExpansionBitmapBits[32];               // 0x240
        ULONG SessionId;                                // 0x2C0
        BYTE Padding5[4];                               // 0x2C4

        ULONGLONG AppCompatFlags;                       // 0x2C8
        ULONGLONG AppCompatFlagsUser;                   // 0x2D0
        PVOID pShimData;                                // 0x2D8
        PVOID AppCompatInfo;                            // 0x2E0
        UNICODE_STRING CSDVersion;                      // 0x2E8
        PVOID ActivationContextData;                    // 0x2F8
        PVOID ProcessAssemblyStorageMap;                // 0x300
        PVOID SystemDefaultActivationContextData;       // 0x308
        PVOID SystemAssemblyStorageMap;                 // 0x310
        ULONGLONG MinimumStackCommit;                   // 0x318

        PVOID SparePointers[4];                         // 0x320
        ULONG SpareUlongs[5];                           // 0x340
        PVOID WerRegistrationData;                      // 0x358
        PVOID WerShipAssertPtr;                         // 0x360
        PVOID pUnused;                                  // 0x368
        PVOID pImageHeaderHash;                         // 0x370

        ULONG TracingFlags;                             // 0x378
        BYTE Padding6[4];                               // 0x37C
        ULONGLONG CsrServerReadOnlySharedMemoryBase;    // 0x380
        ULONGLONG TppWorkerpListLock;                   // 0x388
        LIST_ENTRY TppWorkerpList;                      // 0x390
        PVOID WaitOnAddressHashTable[128];              // 0x3A0

        PVOID TelemetryCoverageHeader;                  // 0x7A0
        ULONG CloudFileFlags;                           // 0x7A8
        ULONG CloudFileDiagFlags;                       // 0x7AC
        char PlaceholderCompatibilityMode;              // 0x7B0
        char PlaceholderCompatibilityModeReserved[7];   // 0x7B1
        PVOID LeapSecondData;                           // 0x7B8
        ULONG LeapSecondFlags;                          // 0x7C0
        ULONG NtGlobalFlag2;                            // 0x7C4

        // Masks keep flag positions independent of the host compiler's bit-field layout.
        enum ImageFlag : BYTE {
            ImageUsesLargePages = 0x01,
            IsProtectedProcess = 0x02,
            IsImageDynamicallyRelocated = 0x04,
            SkipPatchingUser32Forwarders = 0x08,
            IsPackagedProcess = 0x10,
            IsAppContainer = 0x20,
            IsProtectedProcessLight = 0x40,
            IsLongPathAwareProcess = 0x80,
        };
        enum CrossProcessFlag : ULONG {
            ProcessInJob = 0x00000001,
            ProcessInitializing = 0x00000002,
            ProcessUsingVEH = 0x00000004,
            ProcessUsingVCH = 0x00000008,
            ProcessUsingFTH = 0x00000010,
            ProcessPreviouslyThrottled = 0x00000020,
            ProcessCurrentlyThrottled = 0x00000040,
            ProcessImagesHotPatched = 0x00000080,
            ReservedBits0 = 0xFFFFFF00,
        };
        enum TracingFlag : ULONG {
            HeapTracingEnabled = 0x00000001,
            CritSecTracingEnabled = 0x00000002,
            LibLoaderTracingEnabled = 0x00000004,
            SpareTracingBits = 0xFFFFFFF8,
        };
        enum LeapSecondFlag : ULONG {
            SixtySecondEnabled = 0x00000001,
            Reserved = 0xFFFFFFFE,
        };
    }; // PEB



    static_assert(std::is_standard_layout_v<PEB> && std::is_trivially_copyable_v<PEB>);
    static_assert(alignof(PEB) == 8);
    static_assert(sizeof(PEB) == 0x7C8);
    static_assert(offsetof(PEB, BeingDebugged) == 0x002);
    static_assert(offsetof(PEB, ImageBaseAddress) == 0x010);
    static_assert(offsetof(PEB, Ldr) == 0x018);
    static_assert(offsetof(PEB, ProcessParameters) == 0x020);
    static_assert(offsetof(PEB, ProcessHeap) == 0x030);
    static_assert(offsetof(PEB, ApiSetMap) == 0x068);
    static_assert(offsetof(PEB, TlsBitmap) == 0x078);
    static_assert(offsetof(PEB, NumberOfProcessors) == 0x0B8);
    static_assert(offsetof(PEB, LoaderLock) == 0x110);
    static_assert(offsetof(PEB, OSMajorVersion) == 0x118);
    static_assert(offsetof(PEB, PostProcessInitRoutine) == 0x230);
    static_assert(offsetof(PEB, SessionId) == 0x2C0);
    static_assert(offsetof(PEB, WaitOnAddressHashTable) == 0x3A0);
    static_assert(offsetof(PEB, NtGlobalFlag2) == 0x7C4);

} // namespace win

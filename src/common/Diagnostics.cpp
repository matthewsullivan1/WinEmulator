#include "Diagnostics.h"

#include <variant>

#include "environment/GuestEnvironment.h"
#include "pe/MappedPe.h"
#include "runtime/BootstrapTypes.h"

namespace emu {

const char* describe(MemoryError value) {
    switch (value) {
    case MemoryError::InvalidSize: return "InvalidSize";
    case MemoryError::InvalidAddress: return "InvalidAddress";
    case MemoryError::AddressOverflow: return "AddressOverflow";
    case MemoryError::MisalignedAddress: return "MisalignedAddress";
    case MemoryError::NoFreeAddress: return "NoFreeAddress";
    case MemoryError::AddressMapped: return "AddressMapped";
    case MemoryError::AlreadyReserved: return "AlreadyReserved";
    case MemoryError::AlreadyCommitted: return "AlreadyCommitted";
    case MemoryError::NotMapped: return "NotMapped";
    case MemoryError::NotReserved: return "NotReserved";
    case MemoryError::NotCommitted: return "NotCommitted";
    case MemoryError::RangeCrossesRegion: return "RangeCrossesRegion";
    case MemoryError::ProtectionViolation: return "ProtectionViolation";
    case MemoryError::AccessViolation: return "AccessViolation";
    case MemoryError::RegionNotFound: return "RegionNotFound";
    case MemoryError::InvalidRelease: return "InvalidRelease";
    }
    return "Unknown MemoryError";
}

const char* describe(FileSystemError value) {
    switch (value) {
    case FileSystemError::FileNotFound: return "FileNotFound";
    case FileSystemError::PathNotFound: return "PathNotFound";
    case FileSystemError::AccessDenied: return "AccessDenied";
    case FileSystemError::FileSystemNotInitialized: return "FileSystemNotInitialized";
    case FileSystemError::InvalidPath: return "InvalidPath";
    case FileSystemError::UnsupportedPath: return "UnsupportedPath";
    case FileSystemError::Other: return "Other";
    }
    return "Unknown FileSystemError";
}

const char* describe(EnvironmentStage value) {
    switch (value) {
    case EnvironmentStage::OpenRoot: return "OpenRoot";
    case EnvironmentStage::LocateSchema: return "LocateSchema";
    case EnvironmentStage::LoadSchema: return "LoadSchema";
    }
    return "Unknown EnvironmentStage";
}

const char* describe(PEError value) {
    switch (value) {
    case PEError::FileNotFound: return "FileNotFound";
    case PEError::FileOpenFailed: return "FileOpenFailed";
    case PEError::FileReadFailed: return "FileReadFailed";
    case PEError::EmptyFile: return "EmptyFile";
    case PEError::InvalidDOSHeader: return "InvalidDOSHeader";
    case PEError::InvalidNTHeader: return "InvalidNTHeader";
    case PEError::InvalidOptionalHeader: return "InvalidOptionalHeader";
    case PEError::InvalidSectionTable: return "InvalidSectionTable";
    case PEError::UnsupportedArchitecture: return "UnsupportedArchitecture";
    }
    return "Unknown PEError";
}

const char* describe(ApiSetStatus value) {
    switch (value) {
    case ApiSetStatus::NotInitialized: return "NotInitialized";
    case ApiSetStatus::MissingSection: return "MissingSection";
    case ApiSetStatus::InvalidSchema: return "InvalidSchema";
    case ApiSetStatus::UnsupportedVersion: return "UnsupportedVersion";
    case ApiSetStatus::InvalidContract: return "InvalidContract";
    case ApiSetStatus::ContractNotFound: return "ContractNotFound";
    case ApiSetStatus::HostNotFound: return "HostNotFound";
    }
    return "Unknown ApiSetStatus";
}

const char* describe(LoaderStatus value) {
    switch (value) {
    case LoaderStatus::InvalidImage: return "InvalidImage";
    case LoaderStatus::InvalidImageContext: return "InvalidImageContext";
    case LoaderStatus::ImageReservationFailed: return "ImageReservationFailed";
    case LoaderStatus::ImageHeaderMapFailed: return "ImageHeaderMapFailed";
    case LoaderStatus::ImageSectionMapFailed: return "ImageSectionMapFailed";
    case LoaderStatus::UnsupportedSectionAlignment: return "UnsupportedSectionAlignment";
    case LoaderStatus::ImageHeaderCommitFailed: return "ImageHeaderCommitFailed";
    case LoaderStatus::ImageSectionCommitFailed: return "ImageSectionCommitFailed";
    case LoaderStatus::ImageRelocationFailed: return "ImageRelocationFailed";
    case LoaderStatus::MalformedBaseRelocationDirectory: return "MalformedBaseRelocationDirectory";
    case LoaderStatus::UnsupportedRelocationType: return "UnsupportedRelocationType";
    case LoaderStatus::ImportDescriptorError: return "ImportDescriptorError";
    case LoaderStatus::FailedToLocateImage: return "FailedToLocateImage";
    case LoaderStatus::ApiSetResolutionFailed: return "ApiSetResolutionFailed";
    case LoaderStatus::ExportNotFound: return "ExportNotFound";
    case LoaderStatus::InvalidModuleContext: return "InvalidModuleContext";
    case LoaderStatus::ImportThunkReadFailed: return "ImportThunkReadFailed";
    case LoaderStatus::ImportNameReadFailed: return "ImportNameReadFailed";
    case LoaderStatus::IatWriteFailed: return "IatWriteFailed";
    case LoaderStatus::ExportDirectoryReadFailed: return "ExportDirectoryReadFailed";
    case LoaderStatus::ExportTableReadFailed: return "ExportTableReadFailed";
    case LoaderStatus::ForwarderReadFailed: return "ForwarderReadFailed";
    case LoaderStatus::InvalidArgument: return "InvalidArgument";
    case LoaderStatus::ForwarderDepthExceeded: return "ForwarderDepthExceeded";
    case LoaderStatus::InvalidForwarder: return "InvalidForwarder";
    case LoaderStatus::SectionProtectionUpdateFailed: return "SectionProtectionUpdateFailed";
    case LoaderStatus::SectionReadFailed: return "SectionReadFailed";
    }
    return "Unknown LoaderStatus";
}

const char* describe(ThreadStatus value) {
    switch (value) {
    case ThreadStatus::InvalidProcessState: return "InvalidProcessState";
    case ThreadStatus::InvalidThreadState: return "InvalidThreadState";
    case ThreadStatus::InvalidStackSize: return "InvalidStackSize";
    case ThreadStatus::StackInitializationFailed: return "StackInitializationFailed";
    case ThreadStatus::TebInitializationFailed: return "TebInitializationFailed";
    case ThreadStatus::ContextInitializationFailed: return "ContextInitializationFailed";
    }
    return "Unknown ThreadStatus";
}

const char* describe(ProcessStatus value) {
    switch (value) {
    case ProcessStatus::MissingMainModule: return "MissingMainModule";
    case ProcessStatus::InvalidProcessState: return "InvalidProcessState";
    case ProcessStatus::ModuleNameTooLong: return "ModuleNameTooLong";
    }
    return "Unknown ProcessStatus";
}

const char* describe(BootstrapStage value) {
    switch (value) {
    case BootstrapStage::ValidateState: return "ValidateState";
    case BootstrapStage::LoadExecutable: return "LoadExecutable";
    case BootstrapStage::ValidateImage: return "ValidateImage";
    case BootstrapStage::InitializePeb: return "InitializePeb";
    case BootstrapStage::LinkModules: return "LinkModules";
    case BootstrapStage::CreatePrimaryThread: return "CreatePrimaryThread";
    }
    return "Unknown BootstrapStage";
}

const char* describe(BootstrapStatus value) {
    switch (value) {
    case BootstrapStatus::InvalidProcessState: return "InvalidProcessState";
    case BootstrapStatus::MissingMainModule: return "MissingMainModule";
    case BootstrapStatus::InvalidEntryPoint: return "InvalidEntryPoint";
    case BootstrapStatus::NonExecutableEntryPoint: return "NonExecutableEntryPoint";
    }
    return "Unknown BootstrapStatus";
}

std::string describe(const ThreadError& error) {
    std::string message = describe(error.status);
    if (error.cause) message += std::string(" -> ") + describe(*error.cause);
    return message;
}

template<class... Causes>
std::string describe(const std::variant<Causes...>& cause) {
    return std::visit([](const auto& value) -> std::string {
        return describe(value);
    }, cause);
}

std::string describe(const LoaderError& error) {
    std::string message = describe(error.status);
    if (!error.module.empty()) message += " " + error.module;
    if (!error.symbol.empty()) message += "!" + error.symbol;
    if (error.cause) message += " -> " + describe(*error.cause);
    return message;
}

std::string describe(const EnvironmentError& error) {
    return std::string(describe(error.stage)) + " -> " + describe(error.cause);
}

std::string describe(const BootstrapError& error) {
    return std::string(describe(error.stage)) + " -> " + describe(error.cause);
}

std::string describe(const MappedPeError& error) {
    return std::string(error.context) + " " + describe(error.cause);
}

} // namespace emu

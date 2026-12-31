#pragma once

#include <expected>
#include <optional>
#include <string>
#include <variant>

#include "ApiSetResolver.h"
#include "environment/FileSystemTypes.h"
#include "memory/MemoryTypes.h"
#include "pe/PeTypes.h"

namespace emu {
    enum class LoaderStatus {
        InvalidImage,
        InvalidImageContext,
        ImageReservationFailed,
        ImageHeaderMapFailed,
        ImageSectionMapFailed,
        UnsupportedSectionAlignment,
        ImageHeaderCommitFailed,
        ImageSectionCommitFailed,
        ImageRelocationFailed,
        MalformedBaseRelocationDirectory,
        UnsupportedRelocationType,
        ImportDescriptorError,
        FailedToLocateImage,
        ApiSetResolutionFailed,
        ExportNotFound,
        InvalidModuleContext,
        ImportThunkReadFailed,
        ImportNameReadFailed,
        IatWriteFailed,
        ExportDirectoryReadFailed,
        ExportTableReadFailed,
        ForwarderReadFailed,
        InvalidArgument,
        ForwarderDepthExceeded,
        InvalidForwarder,
        SectionProtectionUpdateFailed,
        SectionReadFailed
    };

    struct LoaderError {
        LoaderStatus status;
        // Loader validation failures have no lower-level cause.
        std::optional<std::variant<FileSystemError, PEError, ApiSetStatus, MemoryError>> cause;
        std::string module;
        std::string symbol;
    };

    template<class T = void>
    using LoaderResult = std::expected<T, LoaderError>;
}

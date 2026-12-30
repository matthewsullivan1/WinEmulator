#include "RuntimeBootstrap.h"

#include <filesystem>

#include "Process.h"
#include "loader/Loader.h"
#include "RuntimeTypes.h"
#include "loader/LoaderTypes.h"
#include "Module.h"
#include "Thread.h"
#include "ThreadTypes.h"
#include "memory/MemoryTypes.h"

namespace emu {

    RuntimeBootstrap::RuntimeBootstrap(Process& process, Loader& loader) : process_(process), loader_(loader) { }


    std::expected<void, BootstrapError> RuntimeBootstrap::initialize(std::u16string_view executablePath){
        

        // Load executable and dependencies
        LoaderStatus loadStatus = loader_.loadExecutable(executablePath, emu::LoadMode::Full);

        if (loadStatus != LoaderStatus::Success) {
            return std::unexpected(BootstrapError::LoadExecutableFailed);
        }

        Module* image = process_.modules().mainModule();

        if (!image) {
            return std::unexpected(BootstrapError::MainModuleError);
        }

        MemoryStatus memStatus = process_.initializePeb();

        if (memStatus != MemoryStatus::Success) {
            return std::unexpected(BootstrapError::PebInitError);
        }

        memStatus = process_.linkModulesList();

        if (memStatus != MemoryStatus::Success) {
            return std::unexpected(BootstrapError::PebInitError);
        }

        const ThreadCreateInfo info{
            .entryPoint = image->entryPoint,
            .returnAddress = 0,
            .stackReserveSize = image->stackReserveSize,
            .stackCommitSize = image->stackCommitSize
        };

        auto threadOpt = process_.createThread(info);

        if (!threadOpt) {
            return std::unexpected(BootstrapError::ThreadCreateError);
        }

        //Thread* thread = *threadOpt;

        // Mark process ready

        return {};
	}
}
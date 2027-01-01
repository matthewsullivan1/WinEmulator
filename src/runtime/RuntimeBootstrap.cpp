#include "RuntimeBootstrap.h"

#include <cassert>
#include <utility>

#include "Process.h"
#include "loader/Loader.h"
#include "BootstrapTypes.h"
#include "loader/LoaderTypes.h"
#include "Module.h"
#include "Thread.h"
#include "ThreadTypes.h"
#include "memory/MemoryTypes.h"
#include "ProcessTypes.h"

namespace emu {

    RuntimeBootstrap::RuntimeBootstrap(Process& process, Loader& loader) : process_(process), loader_(loader) { }

    std::expected<void, BootstrapError> RuntimeBootstrap::initialize(std::u16string_view executablePath, const ProcessCreateInfo& processInfo) {

        if (process_.state() != ProcessState::Created) {
            return std::unexpected(BootstrapError{
                .stage = BootstrapStage::ValidateState,
                .cause = BootstrapStatus::InvalidProcessState
            });
        }

        process_.setState(ProcessState::Initializing);

        auto fail = [&](BootstrapStage stage, BootstrapCause cause) {
            process_.setState(ProcessState::Failed);

            return std::unexpected(BootstrapError{
                .stage = stage,
                .cause = std::move(cause)
            });
        };

        auto loaded = loader_.loadExecutable(processInfo.executablePath, LoadMode::Full);
        if (!loaded) return fail(BootstrapStage::LoadExecutable, std::move(loaded.error()));

        const Module* image = *loaded;
        if (!image || image != process_.modules().mainModule())
            return fail(BootstrapStage::ValidateImage, BootstrapStatus::MissingMainModule);

        if (!image->entryPoint || image->entryPoint < image->baseAddress ||
            image->entryPoint - image->baseAddress >= image->sizeOfImage)
            return fail(BootstrapStage::ValidateImage, BootstrapStatus::InvalidEntryPoint);

        auto page = process_.memory().query(image->entryPoint);
        if (!page) return fail(BootstrapStage::ValidateImage, page.error());
        if (page->state != MemoryState::Committed || page->allocationBase != image->baseAddress ||
            !canExecute(page->protection))
            return fail(BootstrapStage::ValidateImage, BootstrapStatus::NonExecutableEntryPoint);

        auto peb = process_.initializePeb(processInfo);
        if (!peb) return fail(BootstrapStage::InitializePeb, peb.error());

        auto linked = process_.linkModulesList();
        if (!linked) return fail(BootstrapStage::LinkModules, linked.error());

        const ThreadCreateInfo threadInfo{
            .entryPoint = image->entryPoint,
            .returnAddress = 0,
            .stackReserveSize = image->stackReserveSize,
            .stackCommitSize = image->stackCommitSize
        };

        auto created = process_.createThread(threadInfo);
        if (!created) return fail(BootstrapStage::CreatePrimaryThread, created.error());

        Thread* thread = *created;
        assert(thread == process_.primaryThread());

        thread->setState(ThreadState::Ready);

        process_.setState(ProcessState::Ready);

        return {};
    }
}

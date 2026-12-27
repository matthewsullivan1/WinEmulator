#include "imgui.h"

#if !defined(NDEBUG) && defined(__APPLE__)
#include <sys/sysctl.h>
#include <unistd.h>
#elif !defined(NDEBUG) && defined(_WIN32)
#include <windows.h>
#endif

void gui::imguiDebugBreak(const char* location) {
    // Check when the break is requested so a debugger can attach or detach at runtime.
#if !defined(NDEBUG) && defined(__APPLE__)
    int query[] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    kinfo_proc process{};
    size_t size = sizeof(process);
    if (sysctl(query, 4, &process, &size, nullptr, 0) == 0 &&
        size == sizeof(process) && (process.kp_proc.p_flag & P_TRACED)) {
        __builtin_debugtrap();
        return;
    }
#elif !defined(NDEBUG) && defined(_WIN32)
    if (IsDebuggerPresent()) {
        DebugBreak();
        return;
    }
#endif

    ImGui::DebugLog("Skipped breakpoint in %s. Run a Debug build under a debugger to stop here.\n", location);
}

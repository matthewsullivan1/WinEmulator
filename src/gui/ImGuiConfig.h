#pragma once

namespace gui {
    void imguiDebugBreak(const char* location);
}

// The demo's Item Picker requests a break even when ConfigDebugIsDebuggerPresent is false.
#define IM_DEBUG_BREAK() ::gui::imguiDebugBreak(__func__)

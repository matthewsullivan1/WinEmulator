// ProcessTypes.h

#pragma once

#include <string>
#include <vector>

#include "memory/MemoryTypes.h"

namespace emu {

	struct ProcessCreateInfo {
		std::u16string executablePath;
		std::u16string commandLine;
		std::u16string currentDirectory;
		std::vector<std::u16string> environment;
	};


	enum class ProcessStatus {
		MissingMainModule,
		InvalidProcessState,
		ModuleNameTooLong,
		InvalidParameters
	};

	

	enum class ProcessState {
		Created,
		Initializing,
		Ready,
		Running,
		Terminated,
		Failed
	};

	using ProcessError = std::variant<ProcessStatus, MemoryError>;
}
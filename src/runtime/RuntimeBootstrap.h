#pragma once

#include <filesystem>
#include <expected>

#include "Process.h"
#include "loader/Loader.h"
#include "RuntimeTypes.h"

namespace emu {


	class RuntimeBootstrap {
	

	public:

		RuntimeBootstrap(Process& process, Loader& loader);

		std::expected<void, BootstrapError> initialize(std::u16string_view executablePath);


	private:
		Process& process_;
		Loader& loader_;
	};
}
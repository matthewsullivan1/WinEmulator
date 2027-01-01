#pragma once

#include <string_view>
#include <expected>

#include "Process.h"
#include "loader/Loader.h"
#include "BootstrapTypes.h"
#include "ProcessTypes.h"

namespace emu {

	class RuntimeBootstrap {

	public:

		RuntimeBootstrap(Process& process, Loader& loader);

		[[nodiscard]] std::expected<void, BootstrapError> initialize(std::u16string_view executablePath, const ProcessCreateInfo& processInfo);

	private:
		Process& process_;
		Loader& loader_;
	};
}

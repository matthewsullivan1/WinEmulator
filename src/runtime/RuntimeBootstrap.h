#pragma once

#include <filesystem>

#include "Process.h"
#include "loader/Loader.h"

namespace emu {


	class RuntimeBootstrap {
	

	public:

		RuntimeBootstrap(Process& process, Loader& loader) : process_(process), loader_(loader);

		void initialize(std::filesystem::path& executable);


	private:
		Process& process_;
		Loader& loader_;
	};
}
#include "RuntimeBootstrap.h"

#include <filesystem>

#include "Process.h"
#include "loader/Loader.h"

namespace emu {

    RuntimeBootstrap::RuntimeBootstrap(Process& process, Loader& loader) : process_(process), loader_(loader) {






    }


	void RuntimeBootstrap::initialize(std::filesystem::path& executable) {

        // Load executable and dependencies



        // Initialize process environment

        // Build loader structures

        // Initialize process parameters


        // Create primary thread

        // Initialize stack

        // Initialize TEB

        // Initialize CPU context

        // Mark process ready
	}
}

#include <filesystem>

#include "GuestEnvironment.h"

namespace emu {

	bool GuestEnvironment::initialize(const std::filesystem::path& windowsDirectory) {
		
		if (!std::filesystem::exists(windowsDirectory) {
			return false;
		}

		windowsDirectory_ = windowsDirectory;
		return true;
	}
}
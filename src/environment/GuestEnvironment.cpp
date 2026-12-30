
#include <filesystem>

#include "GuestEnvironment.h"
#include "GuestFileSystem.h"

namespace emu {

	bool GuestEnvironment::initialize(const std::filesystem::path& rootDirectory) {

		if (!filesystem_.initialize(rootDirectory)) {
			return false;
		}

		auto schemaPath = filesystem_.resolvePath(
			systemDirectory_ + u"\\apisetschema.dll"
		);

		if (!schemaPath) {
			return false;
		}

		if (!apiSets_.initialize(schemaPath->hostPath)) {
			return false;
		}

		return true;
	}
}
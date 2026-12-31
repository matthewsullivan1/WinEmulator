#include "GuestEnvironment.h"

#include <utility>

namespace emu {

	std::expected<void, EnvironmentError> GuestEnvironment::initialize(const std::filesystem::path& rootDirectory) {
		GuestFileSystem filesystem;
		auto root = filesystem.initialize(rootDirectory);
		if (!root) return std::unexpected(EnvironmentError{EnvironmentStage::OpenRoot, root.error()});

		auto schema = filesystem.resolvePath(systemDirectory_ + u"\\apisetschema.dll");
		if (!schema) return std::unexpected(EnvironmentError{EnvironmentStage::LocateSchema, schema.error()});

		auto loaded = apiSets_.initialize(schema->hostPath);
		if (!loaded) return std::unexpected(EnvironmentError{EnvironmentStage::LoadSchema, loaded.error()});

		filesystem_ = std::move(filesystem);
		return {};
	}
}

// GuestEnvironment.h
#pragma once 

#include <string>
#include <expected>
#include <variant>

#include "loader/ApiSetResolver.h"
#include "GuestFileSystem.h"


/*
- Establish guest file system
- Establish windows/ and system32/ locations
- initialize API set resolver 
- Provide access to these for other emu components

- Host FS root: guest\
- Guest system drive: C:
- Guest FS root: C:\
- Guest windows directory: C:\Windows
- Guest system directory: C:\Windows\System32
- Guest OS version: Win 10 22H2 x64

*/

namespace emu {

	enum class EnvironmentStage { OpenRoot, LocateSchema, LoadSchema };

	struct EnvironmentError {
		EnvironmentStage stage;
		std::variant<FileSystemError, ApiSetError> cause;
	};

	class GuestEnvironment {

	public:

		[[nodiscard]] std::expected<void, EnvironmentError> initialize(const std::filesystem::path& rootDirectory);

		const GuestFileSystem& filesystem() const { return filesystem_;  }

		const ApiSetResolver& apiSets() const { return apiSets_; }

		const std::u16string& systemDirectory() const { return systemDirectory_; }

		const std::u16string& windowsDirectory() const { return windowsDirectory_; }

	private:

		GuestFileSystem filesystem_;
		ApiSetResolver apiSets_;

		// Note that guest paths are not std::filesystem::path
		std::u16string windowsDirectory_ = u"C:\\Windows";
		std::u16string systemDirectory_ = u"C:\\Windows\\System32";

	
	};
}

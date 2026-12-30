// FileSystemTypes.h
#pragma once

#include <string>
#include <filesystem>

namespace emu {

	struct ResolvedPath {
		std::u16string guestPath;
		std::filesystem::path hostPath;
	};


	enum class FileSystemError {
		FileNotFound,
		PathNotFound,
		AccessDenied,
		FileSystemNotInitialized,
		InvalidPath, 
		UnsupportedPath,
		Other

	};
}
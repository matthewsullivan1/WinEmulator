// GuestFileSystem.h
#pragma once

#include <filesystem>
#include <expected>
#include <string>
#include <string_view>

#include "FileSystemTypes.h"


/*

Translation between C:\Windows\System32\kernel32.dll -> guest/windows/system32/kernel32.dll



*/

namespace emu {


	class GuestFileSystem {

	public:
		[[nodiscard]] std::expected<void, FileSystemError> initialize(const std::filesystem::path& rootDirectory);

		[[nodiscard]] std::expected<ResolvedPath, FileSystemError> resolvePath(std::u16string_view guestPath) const;

	private:

		static bool isValidComponent(std::u16string_view component);

		static std::u16string normalizeComponent(std::u16string_view component);

		std::filesystem::path rootDirectory_; // Host directory that backs the guest's C:\ drive -> guest/
	};
}

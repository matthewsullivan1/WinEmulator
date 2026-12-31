#include <filesystem>
#include <expected>
#include <ranges>

#include "GuestFileSystem.h"


namespace emu {

	namespace {
		FileSystemError pathError(std::error_code ec) {
			if (ec == std::errc::no_such_file_or_directory) return FileSystemError::FileNotFound;
			if (ec == std::errc::permission_denied) return FileSystemError::AccessDenied;
			if (ec == std::errc::not_a_directory) return FileSystemError::PathNotFound;
			return FileSystemError::Other;
		}
	}

	std::expected<void, FileSystemError> GuestFileSystem::initialize(const std::filesystem::path& rootDirectory) {

		std::error_code ec;

		auto root = std::filesystem::canonical(rootDirectory, ec);

		if (ec) return std::unexpected(pathError(ec));
		if (!std::filesystem::is_directory(root, ec)) {
			return std::unexpected(ec ? pathError(ec) : FileSystemError::PathNotFound);
		}

		rootDirectory_ = std::move(root);

		return {};
	}


	/*
	Identify guest drive
	Extract path components
	Normalize and validate
	Resolve host components
	
	*/
	std::expected<ResolvedPath, FileSystemError>
		GuestFileSystem::resolvePath(std::u16string_view guestPath) const {

		

		if (rootDirectory_.empty()) {
			return std::unexpected(FileSystemError::FileSystemNotInitialized);
		}

		if (guestPath.size() < 3) {
			return std::unexpected(FileSystemError::InvalidPath);
		}

		if (guestPath[1] != u':' || guestPath[2] != u'\\') {
			return std::unexpected(FileSystemError::InvalidPath);
		}

		if (guestPath[0] != u'C' && guestPath[0] != u'c') {
			return std::unexpected(FileSystemError::InvalidPath);
		}

		std::filesystem::path hostPath = rootDirectory_;

		std::u16string_view relativePath = guestPath;
		relativePath.remove_prefix(3);

		for (auto part : relativePath | std::views::split(u'\\')) {

			std::u16string_view component(part);

			if (!isValidComponent(component)) {
				return std::unexpected(FileSystemError::InvalidPath);
			}

			hostPath /= normalizeComponent(component);

		}

		std::error_code ec;

		auto resolved = std::filesystem::canonical(hostPath, ec);

		if (ec) return std::unexpected(pathError(ec));

		// Canonicalization may follow a link outside the guest drive.
		const auto relative = resolved.lexically_relative(rootDirectory_);
		if (relative.empty() || *relative.begin() == "..")
			return std::unexpected(FileSystemError::AccessDenied);

		return ResolvedPath{
			.guestPath = std::u16string(guestPath),
			.hostPath = std::move(resolved)
		};
	}

	bool GuestFileSystem::isValidComponent(std::u16string_view component) {
	
		if (component.empty() || component.size() > 255) {
			return false;
		}

		if (component == u"." || component == u"..") {
			return false;
		}

		if (component.back() == u'.' ||
			component.back() == u' ') {
			return false;
		}

		constexpr std::u16string_view invalidChars =
			u"<>:\"/\\|?*";

		for (char16_t ch : component) {

			// Restrict to printable ASCII for now.
			if (ch < 32 || ch > 126) {
				return false;
			}

			if (invalidChars.find(ch) !=
				std::u16string_view::npos) {
				return false;
			}
		}

		// Check reserved Windows device names.
		auto stem = component.substr(0, component.find(u'.'));

		while (!stem.empty() && stem.back() == u' ') {
			stem.remove_suffix(1);
		}

		if (stem.size() == 3 || stem.size() == 4) {

			auto name = normalizeComponent(stem);

			if (name == u"con" || name == u"prn" ||
				name == u"aux" || name == u"nul") {
				return false;
			}

			if (name.size() == 4 &&
				(name.starts_with(u"com") ||
					name.starts_with(u"lpt")) &&
				name[3] >= u'1' && name[3] <= u'9') {
				return false;
			}
		}

		return true;
	}

	std::u16string GuestFileSystem::normalizeComponent(std::u16string_view component) {

		std::u16string normalized(component);

		for (char16_t& ch : normalized) {
			if (ch >= u'A' && ch <= u'Z') {
				ch += u'a' - u'A';
			}
		}

		return normalized;
	}


}

#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <span>
#include <vector>

#include "PeTypes.h"
#include "windows/PeStructs.h"

class PEFile {
public:
	// Returns constructed PEFile only on successful validation
	[[nodiscard]] static std::expected<PEFile, PEError> open(const std::filesystem::path& path);

	// Accessors
	win::IMAGE_DOS_HEADER dosHeader() const;
	win::IMAGE_NT_HEADERS ntHeaders() const;
	[[nodiscard]] std::expected<win::IMAGE_SECTION_HEADER, PEError> sectionHeader(size_t index) const;
	uint16_t sections() const { return numberOfSections_; }
	std::span<const std::uint8_t> data() const;

private:
	PEFile() = default;

	std::vector<uint8_t> data_;
	std::filesystem::path path_;

	size_t ntOffset_;
	size_t sectionTableOffset_; 
	uint16_t numberOfSections_;
	
	template<typename T> std::expected<T, PEError> view(std::size_t offset, PEError error) const;
	std::expected<void, PEError> parseHeaders();
	std::expected<void, PEError> validateDosHeader();
	std::expected<void, PEError> validateNtHeaders();
	std::expected<void, PEError> validateSections();

};

#pragma once

#include <cstdint>
#include <filesystem>
#include <expected>
#include <variant>
#include "pe/PeTypes.h"
#include <string>
#include <vector>


namespace emu {

	enum class ApiSetStatus {
		NotInitialized,
		MissingSection,
		InvalidSchema,
		UnsupportedVersion,
		InvalidContract,
		ContractNotFound,
		HostNotFound
	};

	using ApiSetError = std::variant<ApiSetStatus, PEError>;

	class ApiSetResolver {

	public:
		[[nodiscard]] std::expected<void, ApiSetError> initialize(const std::filesystem::path& schemaPath);

		[[nodiscard]] std::expected<std::string, ApiSetStatus> resolve(const std::string& contract, const std::string& importingModule) const;

	private:
		// raw data of apisetschema.dll .apiset section
		std::vector<uint8_t> apiset_;

	};
}

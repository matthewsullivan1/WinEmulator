#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>


namespace emu {

	class ApiSetResolver {

	public:
		bool initialize(const std::filesystem::path& schemaPath);

		std::optional<std::string> resolve(const std::string& contract, const std::string& importingModule) const;

	private:


		struct HostMapping {
			std::string importingModule;
			std::string hostDll;
		};

		// raw data of apisetschema.dll .apiset section
		std::vector<uint8_t> apiset_;

	};
}
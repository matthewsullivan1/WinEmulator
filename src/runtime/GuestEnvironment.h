// GuestEnvironment.h
#pragma once 

#include <filesystem>

#include "loader/ApiSetResolver.h"

namespace emu {

	class GuestEnvironment {

	public:

		bool initialize(const std::filesystem::path& rootDirectory);

		const std::filesystem::path& systemDirectory() const { return systemDirectory_; }

		const ApiSetResolver& apiSets() const { return apiSets_; }


	private:

		std::filesystem::path windowsDirectory_;
		std::filesystem::path systemDirectory_;

		ApiSetResolver apiSets_;

	};
}
// RuntimeTypes.h

#pragma once

enum class BootstrapError {
	LoadExecutableFailed,
	MainModuleError,
	PebInitError,
	ThreadCreateError,
	Other
};
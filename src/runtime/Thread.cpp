#include "Thread.h"
#include "windows/WinStructs.h"
#include "common/Types.h"

using win::TEB;

using win::WORD;
using win::DWORD;

using emu::ptr_t;

namespace emu {

	MemoryStatus Thread::initializeTeb() {

		ptr_t tebAddress;
		MemoryStatus status = memory_.allocate(0, sizeof(TEB), PageProtection::ReadWrite, RegionType::Private, &tebAddress);

		if (status != MemoryStatus::Success) { return status; }

		tebAddress_ = tebAddress;

		return status;
	}




}
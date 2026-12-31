#include "MemoryManager.h"

#include <cstddef>
#include <cstdint>
#include <string>

#include "MemoryConst.h"
#include "MemoryTypes.h"
#include "common/Types.h"

namespace emu {
    MemoryResult<ptr_t> MemoryManager::reserve(ptr_t preferredAddress, size_t size, RegionType type, PageProtection protection) {

        if (size == 0) {
            return std::unexpected(MemoryError::InvalidSize);
        }

        auto alignedSizeOpt = alignUp(size, PAGE_SIZE);
        if (!alignedSizeOpt) {
            return std::unexpected(alignedSizeOpt.error());
        }

        size = *alignedSizeOpt;
        ptr_t address;

        if (preferredAddress == 0) {

            auto addressOpt = findFreeAddress(size);

            if (!addressOpt) {
                return std::unexpected(addressOpt.error());
            }

            address = *addressOpt;
        }
        else {

            if ((preferredAddress % ALLOCATION_GRANULARITY) != 0) {
                return std::unexpected(MemoryError::MisalignedAddress);
            }

            address = preferredAddress;
        }

        if (address >= MAX_USER_ADDRESS_EXCLUSIVE || size > MAX_USER_ADDRESS_EXCLUSIVE - address) {
            return std::unexpected(MemoryError::InvalidAddress);
        }

        ptr_t end = address + size;

        for (const auto& [_, region] : regions_) {

            ptr_t regionEnd = region.base + region.size;

            if (address < regionEnd && region.base < end) {
                return std::unexpected(MemoryError::AlreadyReserved);
            }
        }

        regions_.emplace(
            address,
            MemoryRegion{
                .base = address,
                .size = size,
                .type = type,
                .allocationProtection = protection
            }
        );
        return address;
    }

    MemoryResult<> MemoryManager::commit(ptr_t address, size_t size, PageProtection protection) {

        if (size == 0) {
            return {};
        }

        if (size > UINT64_MAX - address) {
            return std::unexpected(MemoryError::AddressOverflow);
        }

        ptr_t requestedEnd = address + size;
        const MemoryRegion* region = findRegion(address);

        if (!region) {
            return std::unexpected(MemoryError::NotReserved);
        }

        ptr_t regionEnd = region->size + region->base;

        if (requestedEnd > regionEnd) {
            return std::unexpected(MemoryError::RangeCrossesRegion);
        }

        ptr_t commitBase = alignDown(address, PAGE_SIZE);
        auto commitEndOpt = alignUp(requestedEnd, PAGE_SIZE);

        if (!commitEndOpt) {
            return std::unexpected(commitEndOpt.error());
        }

        ptr_t commitEnd = *commitEndOpt;

        for (ptr_t page = commitBase; page < commitEnd; page += PAGE_SIZE) {

            // Page is already committed 
            if (memory_.findPage(page)) {
                continue;
            }

            auto status = memory_.mapPage(page, protection);

            if (!status) {
                return status;
            }
        }

        return {};
    }

    MemoryResult<> MemoryManager::decommit(ptr_t address, size_t size) {

        if (size == 0) {
            return {};
        }

        if (size > UINT64_MAX - address) {
            return std::unexpected(MemoryError::AddressOverflow);
        }

        ptr_t requestedEnd = address + size;
        const MemoryRegion* region = findRegion(address);

        if (!region) {
            return std::unexpected(MemoryError::NotReserved);
        }

        ptr_t regionEnd = region->size + region->base;

        if (requestedEnd > regionEnd) {
            return std::unexpected(MemoryError::RangeCrossesRegion);
        }

        ptr_t decommitBase = alignDown(address, PAGE_SIZE);
        auto decommitEndOpt = alignUp(requestedEnd, PAGE_SIZE);
        if (!decommitEndOpt) {
            return std::unexpected(decommitEndOpt.error());
        }

        ptr_t decommitEnd = *decommitEndOpt;

        for (ptr_t page = decommitBase; page < decommitEnd; page += PAGE_SIZE) {

            // Pages in the region that are reserved but not committed
            if (!memory_.findPage(page)) {
                continue;
            }

            auto status = memory_.unmapPage(page);

            if (!status) {
                return status;
            }
        }

        return {};
    }

    MemoryResult<> MemoryManager::release(ptr_t address) {
        auto it = regions_.find(address);

        if (it == regions_.end()) {
            return std::unexpected(MemoryError::InvalidRelease);
        }

        const MemoryRegion& region = it->second;
        ptr_t regionEnd = region.base + region.size;

        for (ptr_t page = region.base; page < regionEnd; page += PAGE_SIZE) {
            if (memory_.findPage(page)) {
                auto status = memory_.unmapPage(page);

                if (!status) {
                    return status;
                }
            }
        }

        regions_.erase(it);

        return {};
    }

    MemoryResult<ptr_t> MemoryManager::allocate(ptr_t preferredAddress, size_t size, PageProtection protection, RegionType type) {

        auto base = reserve(preferredAddress, size, type, protection);
        if (!base) return std::unexpected(base.error());

        if (auto result = commit(*base, size, protection); !result) {
            (void)release(*base);
            return std::unexpected(result.error());
        }
        return base;
    }

    const MemoryRegion* MemoryManager::findRegion(ptr_t address) const {
        if (regions_.empty()) {
            return nullptr;
        }

        auto it = regions_.upper_bound(address);

        if (it == regions_.begin()) {
            return nullptr;
        }

        --it;

        const MemoryRegion& region = it->second;
        ptr_t regionEnd = region.base + region.size;

        if (address >= region.base && address < regionEnd) {
            return &region;
        }

        return nullptr;
    }

    MemoryResult<MemoryInfo> MemoryManager::query(ptr_t address) const {

        MemoryInfo info{};

        ptr_t pageBase = alignDown(address, PAGE_SIZE);
        if (pageBase >= MAX_USER_ADDRESS_EXCLUSIVE) {
            return std::unexpected(MemoryError::InvalidAddress);
        }

        const MemoryRegion* region = findRegion(address);

        // region is free, just need to validate the upper address bound
        if (!region) {

            auto next = regions_.lower_bound(pageBase);

            ptr_t freeEnd = next != regions_.end()
                ? next->second.base
                : MAX_USER_ADDRESS_EXCLUSIVE;

            info.baseAddress = pageBase;
            info.regionSize = freeEnd - pageBase;
            info.state = MemoryState::Free;

            return info;
        }

        info.baseAddress = pageBase;
        info.allocationBase = region->base;
        info.allocationProtection = region->allocationProtection;
        info.type = region->type;

        const Page* page = memory_.findPage(pageBase);

        info.state = page
            ? MemoryState::Committed
            : MemoryState::Reserved;

        info.protection = page
            ? page->protection
            : PageProtection::NoAccess;

        ptr_t regionEnd = region->base + region->size;
        ptr_t current = pageBase;

        while (current < regionEnd) {
            const Page* nextPage = memory_.findPage(current);

            MemoryState nextState = nextPage
                ? MemoryState::Committed
                : MemoryState::Reserved;

            PageProtection nextProtection = nextPage
                ? nextPage->protection
                : PageProtection::NoAccess;

            if (nextState != info.state || nextProtection != info.protection) {
                break;
            }

            current += PAGE_SIZE;
        }

        info.regionSize = current - pageBase;

        return info;
    }


    MemoryResult<ptr_t> MemoryManager::findFreeAddress(size_t size) const {

        auto candidateOpt = alignUp(DYNAMIC_BASE, ALLOCATION_GRANULARITY);

        if (!candidateOpt) {
            return std::unexpected(candidateOpt.error());
        }

        ptr_t candidate = *candidateOpt;

        for (const auto& [base, region] : regions_) {

            if (candidate >= MAX_USER_ADDRESS_EXCLUSIVE || size > MAX_USER_ADDRESS_EXCLUSIVE - candidate) {
                return std::unexpected(MemoryError::NoFreeAddress);
            }

            ptr_t candidateEnd = candidate + size;

            if (candidateEnd <= region.base)
                return candidate;

            ptr_t regionEnd = region.base + region.size;

            if (candidate < regionEnd) {
                auto nextOpt = alignUp(regionEnd, ALLOCATION_GRANULARITY);

                if (!nextOpt) {
                    return std::unexpected(nextOpt.error());
                }

                candidate = *nextOpt;
            }
        }

        if (candidate >= MAX_USER_ADDRESS_EXCLUSIVE || size > MAX_USER_ADDRESS_EXCLUSIVE - candidate) {
            return std::unexpected(MemoryError::NoFreeAddress);
        }

        return candidate;
    }

    MemoryResult<> MemoryManager::read(ptr_t address, void* dst, size_t size) const {
        return memory_.read(address, dst, size);
    }

    MemoryResult<> MemoryManager::write(ptr_t address, const void* src, size_t size) {
        return memory_.write(address, src, size);
    }

    MemoryResult<PageProtection> MemoryManager::protect(ptr_t address, size_t size, PageProtection newProtect) {

        const MemoryRegion* region = findRegion(address);
        if (!region) {
            return std::unexpected(MemoryError::NotReserved);
        }

        if (size > UINT64_MAX - address) {
            return std::unexpected(MemoryError::AddressOverflow);
        }

        ptr_t requestedEnd = address + size;
        ptr_t regionEnd = region->base + region->size;

        if (requestedEnd > regionEnd) {
            return std::unexpected(MemoryError::RangeCrossesRegion);
        }

        if (size == 0) {
            return std::unexpected(MemoryError::InvalidSize);
        }

        auto end = alignUp(address + size, PAGE_SIZE);

        if (!end) {
            return std::unexpected(end.error());
        }

        ptr_t start = alignDown(address, PAGE_SIZE);

        // Verify that all pages in requested range are committed
        for (ptr_t page = start; page < *end; page += PAGE_SIZE) {
            if (!memory_.findPage(page)) {
                return std::unexpected(MemoryError::NotCommitted);
            }
        }

        PageProtection currentProtection = memory_.findPage(start)->protection;

        for (ptr_t page = start; page < *end; page += PAGE_SIZE) {
            auto status = memory_.protectPage(page, newProtect);

            if (!status) {
                return std::unexpected(status.error());
            }
        }

        return currentProtection;
    }

    MemoryResult<std::string> MemoryManager::readString(ptr_t address, size_t maxLength) const {
        std::string out;
        for (size_t i = 0; i < maxLength; ++i) {
            auto c = readObject<char>(address + i);
            if (!c) return std::unexpected(c.error());
            if (*c == '\0') return out;
            out.push_back(*c);
        }
        return std::unexpected(MemoryError::InvalidSize);
    }
}

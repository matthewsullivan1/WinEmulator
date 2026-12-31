#include "ApiSetResolver.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "pe/PEFile.h"
#include "windows/PeStructs.h"
#include "windows/WinStructs.h"
#include "windows/WinTypes.h"

using win::IMAGE_SECTION_HEADER;
using win::API_SET_NAMESPACE;
using win::API_SET_NAMESPACE_ENTRY;
using win::API_SET_HASH_ENTRY;
using win::API_SET_VALUE_ENTRY;

using win::BYTE;
using win::ULONG;

#define API_SET_SCHEMA_ENTRY_FLAGS_SEALED 1

namespace emu {

    namespace {

        bool validSchemaRange(size_t offset, size_t size, size_t total) {
            return offset <= total && size <= total - offset;
        }

        bool validArray(size_t offset, size_t count, size_t elementSize, size_t size) {
            return elementSize != 0 && offset <= size && count <= (size - offset) / elementSize;
        }

        template<typename T> std::expected<T, ApiSetStatus> readStruct(std::span<const uint8_t> data, size_t offset) {

            if (!validSchemaRange(offset, sizeof(T), data.size())) {
                return std::unexpected(ApiSetStatus::InvalidSchema);
            }

            T result{};
            std::memcpy(&result, data.data() + offset, sizeof(T));
            return result;
        }

        std::expected<std::string, ApiSetStatus> readUtf16(std::span<const uint8_t> data, uint32_t offset, uint32_t length) {

            if (length % 2 != 0 || !validSchemaRange(offset, length, data.size())) {
                return std::unexpected(ApiSetStatus::InvalidSchema);
            }

            std::string result;
            result.reserve(length / 2);

            for (size_t i = 0; i < length; i += 2) {
                uint8_t lo = data[offset + i];
                uint8_t hi = data[offset + i + 1];

                if (hi != 0 || lo > 0x7F)
                    return std::unexpected(ApiSetStatus::InvalidSchema);

                result.push_back(static_cast<char>(lo));
            }

            return result;
        }

        std::string lowerAscii(std::string_view name) {
            std::string result(name);

            for (char& c : result) {
                if (c >= 'A' && c <= 'Z')
                    c = static_cast<char>(c - 'A' + 'a');
            }

            return result;
        }
    }

    std::expected<void, ApiSetError> ApiSetResolver::initialize(const std::filesystem::path& schemaPath) {
        auto schema = PEFile::open(schemaPath);
        if (!schema) return std::unexpected(schema.error());

        for (uint16_t i = 0; i < schema->sections(); ++i) {
            auto section = schema->sectionHeader(i);
            if (!section) return std::unexpected(section.error());
            if (std::memcmp(section->Name, ".apiset", 8) != 0) continue;

            const auto data = schema->data();
            if (!validSchemaRange(section->PointerToRawData, section->SizeOfRawData, data.size()))
                return std::unexpected(ApiSetStatus::InvalidSchema);

            const auto bytes = data.subspan(section->PointerToRawData, section->SizeOfRawData);
            auto header = readStruct<API_SET_NAMESPACE>(bytes, 0);
            if (!header) return std::unexpected(header.error());
            if (header->Size < sizeof(API_SET_NAMESPACE) || header->Size > bytes.size())
                return std::unexpected(ApiSetStatus::InvalidSchema);
            if (header->Version != 6) return std::unexpected(ApiSetStatus::UnsupportedVersion);
            if (!validArray(header->EntryOffset, header->Count, sizeof(API_SET_NAMESPACE_ENTRY), header->Size) ||
                !validArray(header->HashOffset, header->Count, sizeof(API_SET_HASH_ENTRY), header->Size))
                return std::unexpected(ApiSetStatus::InvalidSchema);

            apiset_.assign(bytes.begin(), bytes.begin() + header->Size);
            return {};
        }
        return std::unexpected(ApiSetStatus::MissingSection);
    }

    std::expected<std::string, ApiSetStatus> ApiSetResolver::resolve(
        const std::string& contract, const std::string& importingModule) const {
        if (apiset_.empty()) return std::unexpected(ApiSetStatus::NotInitialized);
        std::span<const uint8_t> data(apiset_);
        // The header and both index arrays were validated at initialization.
        auto header = readStruct<API_SET_NAMESPACE>(data, 0);
        if (!header) return std::unexpected(header.error());

        std::string normalizedContract = lowerAscii(contract);

        if (normalizedContract.ends_with(".dll")) {
            normalizedContract.resize(normalizedContract.size() - 4);
        }


        // Remove version 
        size_t dash = normalizedContract.rfind('-');
        if (dash == std::string::npos || dash == 0 || dash + 1 == normalizedContract.size()) {
            return std::unexpected(ApiSetStatus::InvalidContract);
        }

        std::string hashedName = normalizedContract.substr(0, dash);

        uint32_t targetHash = 0;

        for (unsigned char c : hashedName) {
            targetHash = targetHash * header->HashFactor + c;
        }


        auto getHash = [&](size_t i) {
            return readStruct<API_SET_HASH_ENTRY>(data, header->HashOffset + i * sizeof(API_SET_HASH_ENTRY));
        };

        auto getEntry = [&](size_t i) {
            return readStruct<API_SET_NAMESPACE_ENTRY>(data, header->EntryOffset + i * sizeof(API_SET_NAMESPACE_ENTRY));
        };

        size_t low = 0;
        size_t high = header->Count;


        // Binary search for hashed namespace entry array. low will contain an index of a hash >= the target hash
        while (low < high) {
            size_t mid = low + (high - low) / 2;

            auto hashEntry = getHash(mid);
            if (!hashEntry) return std::unexpected(hashEntry.error());

            if (hashEntry->Hash < targetHash) {
                low = mid + 1;
            }
            else {
                high = mid;
            }
        }


        // Search from [low, count] to verify hash is correct
        for (size_t pos = low; pos < header->Count; pos++) {
            auto hashEntry = getHash(pos);
            if (!hashEntry) return std::unexpected(hashEntry.error());


            // current hash is greater than target hash. something went wrong
            if (hashEntry->Hash != targetHash) break;

            if (hashEntry->Index >= header->Count) return std::unexpected(ApiSetStatus::InvalidSchema);

            auto entry = getEntry(hashEntry->Index);
            if (!entry) return std::unexpected(entry.error());

            if (entry->HashedLength > entry->NameLength || !validSchemaRange(entry->NameOffset, entry->NameLength, data.size())) {
                return std::unexpected(ApiSetStatus::InvalidSchema);
            }

            auto name = readUtf16(data, entry->NameOffset, entry->HashedLength);
            if (!name) return std::unexpected(name.error());

            if (lowerAscii(*name) != hashedName) {
                continue;
            }

            if (entry->ValueCount == 0) return std::unexpected(ApiSetStatus::HostNotFound);
            if (!validArray(entry->ValueOffset, entry->ValueCount, sizeof(API_SET_VALUE_ENTRY), data.size())) {
                return std::unexpected(ApiSetStatus::InvalidSchema);
            }

            std::string importer = lowerAscii(importingModule);
            size_t slash = importer.find_last_of("/\\");
            if (slash != std::string::npos) importer.erase(0, slash + 1);

            std::optional<API_SET_VALUE_ENTRY> selected;
            std::optional<API_SET_VALUE_ENTRY> defaultValue;

            for (size_t i = 0; i < entry->ValueCount; ++i) {
                auto value = readStruct<API_SET_VALUE_ENTRY>(data, entry->ValueOffset + i * sizeof(API_SET_VALUE_ENTRY));
                if (!value) return std::unexpected(value.error());

                if (value->NameLength == 0) {
                    defaultValue = *value;
                    continue;
                }

                if (importer.empty()) continue;

                auto name = readUtf16(data, value->NameOffset, value->NameLength);
                if (!name) return std::unexpected(name.error());

                if (lowerAscii(*name) == importer) {
                    selected = *value;
                    break;
                }
            }

            if (!selected) selected = defaultValue;
            if (!selected || selected->ValueLength == 0) return std::unexpected(ApiSetStatus::HostNotFound);
            return readUtf16(data, selected->ValueOffset, selected->ValueLength);
        }

        return std::unexpected(ApiSetStatus::ContractNotFound);
    }
}

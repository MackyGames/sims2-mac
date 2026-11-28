#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sims2 {

struct DbpfEntry {
    uint32_t type_id = 0;
    uint32_t group_id = 0;
    uint32_t instance_id = 0;
    uint32_t instance_id2 = 0;
    uint32_t offset = 0;
    uint32_t size = 0;
};

/**
 * Read-only DBPF (.package) archive reader backed by macky-core's Win32 VFS.
 * Supports DBPF v1.x (index 7.0/7.1/7.2) and RefPack (0x10FB) decompression.
 */
class DbpfArchive {
public:
    bool Open(const std::string& win_or_posix_path);
    void Close();

    const std::vector<DbpfEntry>& Entries() const { return entries_; }
    bool ReadEntryRaw(const DbpfEntry& entry, std::vector<uint8_t>& out_data) const;
    bool ReadEntryDecompressed(const DbpfEntry& entry, std::vector<uint8_t>& out_data) const;

    static bool IsRefPackCompressed(const std::vector<uint8_t>& raw);
    static bool DecompressRefPack(const std::vector<uint8_t>& compressed, std::vector<uint8_t>& out_data);

private:
    void* file_handle_ = nullptr; // macky::HANDLE
    std::vector<DbpfEntry> entries_;
};

} // namespace sims2

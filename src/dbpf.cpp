#include "sims2/dbpf.hpp"
#include "macky/win32_vfs.hpp"

#include <cstring>

namespace sims2 {

namespace {

uint32_t ReadU32LE(const uint8_t* p) {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

} // namespace

bool DbpfArchive::Open(const std::string& win_or_posix_path) {
    Close();

    macky::HANDLE h = macky::CreateFileA(
        win_or_posix_path.c_str(),
        macky::GENERIC_READ,
        macky::FILE_SHARE_READ,
        nullptr,
        macky::OPEN_EXISTING,
        macky::FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (h == macky::INVALID_HANDLE_VALUE) {
        return false;
    }

    uint8_t hdr[96]{};
    macky::DWORD br = 0;
    if (!macky::ReadFile(h, hdr, sizeof(hdr), &br, nullptr) || br != sizeof(hdr)) {
        macky::CloseHandle(h);
        return false;
    }

    if (std::memcmp(hdr, "DBPF", 4) != 0) {
        macky::CloseHandle(h);
        return false;
    }

    const uint32_t idx_count = ReadU32LE(hdr + 36);
    const uint32_t idx_offset = ReadU32LE(hdr + 40);
    const uint32_t idx_minor = ReadU32LE(hdr + 60);
    // Index 7.0 and 7.1 (minor 0/1) use 20-byte entries; only 7.2 (minor 2) adds the second
    // instance word. Base/EP ui.package are minor 1 (index size / count = 20), Materials.package is minor 2.
    const uint32_t entry_stride = (idx_minor == 2) ? 24u : 20u;

    if (idx_count > 0) {
        if (macky::SetFilePointer(h, static_cast<macky::LONG>(idx_offset), nullptr, macky::FILE_BEGIN) == macky::INVALID_SET_FILE_POINTER) {
            macky::CloseHandle(h);
            return false;
        }
        std::vector<uint8_t> idx_buf(static_cast<size_t>(idx_count) * entry_stride);
        macky::DWORD idx_read = 0;
        if (!macky::ReadFile(h, idx_buf.data(), static_cast<macky::DWORD>(idx_buf.size()), &idx_read, nullptr) ||
            idx_read != idx_buf.size()) {
            macky::CloseHandle(h);
            return false;
        }

        entries_.reserve(idx_count);
        for (uint32_t i = 0; i < idx_count; ++i) {
            const uint8_t* rec = idx_buf.data() + static_cast<size_t>(i) * entry_stride;
            DbpfEntry e;
            e.type_id = ReadU32LE(rec + 0);
            e.group_id = ReadU32LE(rec + 4);
            e.instance_id = ReadU32LE(rec + 8);
            if (entry_stride == 24u) {
                e.instance_id2 = ReadU32LE(rec + 12);
                e.offset = ReadU32LE(rec + 16);
                e.size = ReadU32LE(rec + 20);
            } else {
                e.offset = ReadU32LE(rec + 12);
                e.size = ReadU32LE(rec + 16);
            }
            entries_.push_back(e);
        }
    }

    file_handle_ = h;
    return true;
}

void DbpfArchive::Close() {
    if (file_handle_) {
        macky::CloseHandle(static_cast<macky::HANDLE>(file_handle_));
        file_handle_ = nullptr;
    }
    entries_.clear();
}

bool DbpfArchive::ReadEntryRaw(const DbpfEntry& entry, std::vector<uint8_t>& out_data) const {
    if (!file_handle_) {
        return false;
    }
    auto h = static_cast<macky::HANDLE>(file_handle_);
    if (macky::SetFilePointer(h, static_cast<macky::LONG>(entry.offset), nullptr, macky::FILE_BEGIN) == macky::INVALID_SET_FILE_POINTER) {
        return false;
    }
    out_data.resize(entry.size);
    if (entry.size == 0) {
        return true;
    }
    macky::DWORD br = 0;
    return macky::ReadFile(h, out_data.data(), entry.size, &br, nullptr) == macky::WIN32_TRUE && br == entry.size;
}

bool DbpfArchive::IsRefPackCompressed(const std::vector<uint8_t>& raw) {
    if (raw.size() < 9) {
        return false;
    }
    const uint32_t declared_sz = ReadU32LE(raw.data());
    return declared_sz == raw.size() && (raw[4] & 0x1Eu) == 0x10u && raw[5] == 0xFBu;
}

bool DbpfArchive::DecompressRefPack(const std::vector<uint8_t>& compressed, std::vector<uint8_t>& out_data) {
    if (!IsRefPackCompressed(compressed)) {
        return false;
    }

    size_t pos = 4;
    const uint8_t flags = compressed[pos];
    pos += 2; // skip flags + 0xFB

    uint32_t uncomp_len = 0;
    if (flags & 0x80u) {
        if (pos + 4 > compressed.size()) return false;
        uncomp_len = (static_cast<uint32_t>(compressed[pos]) << 24) |
                     (static_cast<uint32_t>(compressed[pos + 1]) << 16) |
                     (static_cast<uint32_t>(compressed[pos + 2]) << 8) |
                     static_cast<uint32_t>(compressed[pos + 3]);
        pos += 4;
    } else {
        if (pos + 3 > compressed.size()) return false;
        uncomp_len = (static_cast<uint32_t>(compressed[pos]) << 16) |
                     (static_cast<uint32_t>(compressed[pos + 1]) << 8) |
                     static_cast<uint32_t>(compressed[pos + 2]);
        pos += 3;
    }

    out_data.clear();
    out_data.reserve(uncomp_len);

    auto copy_backref = [&](size_t offset, size_t count) -> bool {
        if (offset == 0 || offset > out_data.size()) {
            return false;
        }
        for (size_t i = 0; i < count; ++i) {
            out_data.push_back(out_data[out_data.size() - offset]);
        }
        return true;
    };

    while (pos < compressed.size()) {
        const uint8_t b0 = compressed[pos++];
        if (b0 < 0x80u) {
            if (pos >= compressed.size()) return false;
            const uint8_t b1 = compressed[pos++];
            const size_t lit = b0 & 0x03u;
            if (pos + lit > compressed.size()) return false;
            out_data.insert(out_data.end(), compressed.begin() + pos, compressed.begin() + pos + lit);
            pos += lit;
            const size_t copy_len = ((b0 & 0x1Cu) >> 2u) + 3u;
            const size_t offset = ((static_cast<size_t>(b0 & 0x60u)) << 3u) + b1 + 1u;
            if (!copy_backref(offset, copy_len)) return false;
        } else if (b0 < 0xC0u) {
            if (pos + 2 > compressed.size()) return false;
            const uint8_t b1 = compressed[pos++];
            const uint8_t b2 = compressed[pos++];
            const size_t lit = (b1 >> 6u) & 0x03u;
            if (pos + lit > compressed.size()) return false;
            out_data.insert(out_data.end(), compressed.begin() + pos, compressed.begin() + pos + lit);
            pos += lit;
            const size_t copy_len = (b0 & 0x3Fu) + 4u;
            const size_t offset = ((static_cast<size_t>(b1 & 0x3Fu)) << 8u) + b2 + 1u;
            if (!copy_backref(offset, copy_len)) return false;
        } else if (b0 < 0xE0u) {
            if (pos + 3 > compressed.size()) return false;
            const uint8_t b1 = compressed[pos++];
            const uint8_t b2 = compressed[pos++];
            const uint8_t b3 = compressed[pos++];
            const size_t lit = b0 & 0x03u;
            if (pos + lit > compressed.size()) return false;
            out_data.insert(out_data.end(), compressed.begin() + pos, compressed.begin() + pos + lit);
            pos += lit;
            const size_t copy_len = ((static_cast<size_t>(b0 & 0x0Cu)) << 6u) + b3 + 5u;
            const size_t offset = ((static_cast<size_t>(b0 & 0x10u)) << 12u) + (static_cast<size_t>(b1) << 8u) + b2 + 1u;
            if (!copy_backref(offset, copy_len)) return false;
        } else if (b0 < 0xFCu) {
            const size_t lit = ((b0 & 0x1Fu) + 1u) * 4u;
            if (pos + lit > compressed.size()) return false;
            out_data.insert(out_data.end(), compressed.begin() + pos, compressed.begin() + pos + lit);
            pos += lit;
        } else {
            const size_t lit = b0 & 0x03u;
            if (pos + lit > compressed.size()) return false;
            out_data.insert(out_data.end(), compressed.begin() + pos, compressed.begin() + pos + lit);
            pos += lit;
            break;
        }
    }

    if (out_data.size() > uncomp_len) {
        out_data.resize(uncomp_len);
    }
    return out_data.size() == uncomp_len;
}

bool DbpfArchive::ReadEntryDecompressed(const DbpfEntry& entry, std::vector<uint8_t>& out_data) const {
    std::vector<uint8_t> raw;
    if (!ReadEntryRaw(entry, raw)) {
        return false;
    }
    if (IsRefPackCompressed(raw)) {
        return DecompressRefPack(raw, out_data);
    }
    out_data = std::move(raw);
    return true;
}

} // namespace sims2

#include "macky/formats/dbpf.hpp"
#include "macky/win32_vfs.hpp"

#include <iostream>
#include <string>

namespace {

size_t CountOccurrences(const std::string& haystack, const std::string& needle) {
    size_t count = 0;
    size_t pos = 0;
    while ((pos = haystack.find(needle, pos)) != std::string::npos) {
        ++count;
        pos += needle.size();
    }
    return count;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: inspect_materials <path-to-Materials.package>\n";
        return 1;
    }

    macky::formats::DbpfArchive archive;
    if (!archive.Open(argv[1])) {
        std::cerr << "Failed to open DBPF: " << argv[1] << "\n";
        return 1;
    }

    size_t shader_entries = 0;
    size_t shader_programs = 0;
    size_t shader_sources = 0;
    size_t vs_1_1 = 0, vs_2_0 = 0, ps_2_0 = 0, ps_3_0 = 0;

    for (const auto& entry : archive.Entries()) {
        if (entry.type_id != 0xCD7FE87Au) {
            continue;
        }
        std::vector<uint8_t> data;
        if (!archive.ReadEntryDecompressed(entry, data)) {
            std::cerr << "Warning: failed to decompress entry at offset " << entry.offset << "\n";
            continue;
        }
        ++shader_entries;
        std::string txt(data.begin(), data.end());
        shader_programs += CountOccurrences(txt, "shaderProgram");
        shader_sources += CountOccurrences(txt, "shaderSource");
        vs_1_1 += CountOccurrences(txt, "vs_1_1");
        vs_2_0 += CountOccurrences(txt, "vs_2_0");
        ps_2_0 += CountOccurrences(txt, "ps_2_0");
        ps_3_0 += CountOccurrences(txt, "ps_3_0");
    }

    std::cout << "DBPF entries: " << archive.Entries().size()
              << " | Material/Shader scripts (0xcd7fe87a): " << shader_entries << "\n"
              << "shaderProgram blocks: " << shader_programs
              << " | shaderSource blocks: " << shader_sources << "\n"
              << "Profiles mentioned -> vs_1_1: " << vs_1_1
              << ", vs_2_0: " << vs_2_0
              << ", ps_2_0: " << ps_2_0
              << ", ps_3_0: " << ps_3_0 << "\n";
    return 0;
}

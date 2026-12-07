#include "sims2/shader_prep.hpp"
#include "macky/win32_vfs.hpp"

#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace {

void WriteU32(std::vector<uint8_t>& buf, size_t off, uint32_t v) {
    std::memcpy(buf.data() + off, &v, 4);
}

void BuildUncompressedMaterialsPackage(const fs::path& pkg_path) {
    const std::string payload =
        "shaderProgram TestRoof\n"
        "shaderSource\n"
        "vs_1_1\n"
        "dcl_position v0\n"
        "m4x4 oPos, v0, c0\n"
        "endShaderSource\n"
        "shaderSource\n"
        "vs_1_1\n"
        "mov oPos, $position\n"
        "endShaderSource\n";

    const uint32_t data_offset = 96;
    const uint32_t idx_offset = data_offset + static_cast<uint32_t>(payload.size());
    std::vector<uint8_t> dbpf(idx_offset + 24, 0);

    std::memcpy(dbpf.data(), "DBPF", 4);
    WriteU32(dbpf, 4, 1);
    WriteU32(dbpf, 8, 1);
    WriteU32(dbpf, 32, 7);
    WriteU32(dbpf, 36, 1);
    WriteU32(dbpf, 40, idx_offset);
    WriteU32(dbpf, 44, 24);
    WriteU32(dbpf, 60, 2);

    std::memcpy(dbpf.data() + data_offset, payload.data(), payload.size());
    WriteU32(dbpf, idx_offset + 0, 0xCD7FE87Au);
    WriteU32(dbpf, idx_offset + 4, 1u);
    WriteU32(dbpf, idx_offset + 8, 1u);
    WriteU32(dbpf, idx_offset + 12, 0u);
    WriteU32(dbpf, idx_offset + 16, data_offset);
    WriteU32(dbpf, idx_offset + 20, static_cast<uint32_t>(payload.size()));

    std::ofstream out(pkg_path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(dbpf.data()), static_cast<std::streamsize>(dbpf.size()));
}

} // namespace

int main() {
    // Everything goes under a per-process temp folder (never inside the repo tree).
    const fs::path tmp = fs::temp_directory_path() / ("sims2_shader_prep_test_" + std::to_string(::getpid()));
    fs::remove_all(tmp);
    fs::create_directories(tmp);

    const fs::path pkg = tmp / "Materials.package";
    const fs::path manifest = tmp / "manifest.tsv";
    const fs::path cache = tmp / "cache";
    BuildUncompressedMaterialsPackage(pkg);

    sims2::ShaderPreparer preparer;
    sims2::ShaderPrepStats stats;
    assert(preparer.PrepareFromPackage(pkg.string(), manifest.string(), cache.string(), stats));
    assert(stats.dbpf_scripts == 1);
    assert(stats.shader_blocks_found == 2 && stats.skipped_templated == 1);
    assert(stats.translated_ok == 1);
    assert(stats.prep.produced == 1);
    assert(fs::exists(manifest));
    // The MSL lives where macky::prep puts it, under the translator identity.
    assert(fs::exists(fs::path(macky::prep::D3D9MslDir(cache.string()))));

    // Second start: nothing is translated again, the output is found on disk.
    sims2::ShaderPrepStats warm;
    assert(preparer.PrepareFromPackage(pkg.string(), manifest.string(), cache.string(), warm));
    assert(warm.translated_ok == 1 && warm.prep.produced == 0 && warm.prep.cached == 1);

    // The shader Sims 2 itself cannot feed (templated) is a "skipped" manifest row, never translated.
    macky::prep::Manifest m;
    assert(m.Load(manifest.string()));
    assert(m.Rows().size() == 2 && m.Count(macky::prep::Status::Ok) == 1 &&
           m.Count(macky::prep::Status::Skipped) == 1);

    fs::remove_all(tmp);
    std::cout << "[test_shader_prep] Shader preparation pipeline passed.\n";
    return 0;
}

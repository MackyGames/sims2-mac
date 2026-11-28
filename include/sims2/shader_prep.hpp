#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sims2 {

struct ShaderPrepStats {
    size_t dbpf_scripts = 0;
    size_t shader_blocks_found = 0;
    size_t translated_ok = 0;
    size_t skipped_templated = 0;
    size_t skipped_unsupported = 0;
};

struct ShaderManifestEntry {
    uint64_t hash = 0;
    std::string profile;
    std::string stage;
    std::string status; // "translated", "templated", "unsupported"
};

/**
 * Extracts D3D9 shaderSource blocks from Materials.package, translates them to MSL
 * via macky::D3D9ShaderTranslator, and emits a community-safe manifest.tsv (hashes only).
 */
class ShaderPreparer {
public:
    bool PrepareFromPackage(
        const std::string& package_path,
        const std::string& manifest_out_path,
        const std::string& local_msl_cache_dir,
        ShaderPrepStats& out_stats) const;
};

} // namespace sims2

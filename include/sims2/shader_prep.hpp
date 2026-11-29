#pragma once

#include <cstdint>
#include <functional>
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
    // Called after each material script: (scripts processed, total scripts, running stats).
    using ProgressFn = std::function<void(size_t, size_t, const ShaderPrepStats&)>;

    bool PrepareFromPackage(
        const std::string& package_path,
        const std::string& manifest_out_path,
        const std::string& local_msl_cache_dir,
        ShaderPrepStats& out_stats,
        const ProgressFn& on_progress = {}) const;
};

} // namespace sims2

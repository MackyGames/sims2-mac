#pragma once

#include "macky/shader_prep.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sims2 {

struct ShaderPrepStats {
    size_t dbpf_scripts = 0;
    size_t shader_blocks_found = 0;
    size_t translated_ok = 0;          // produced now + already in the cache
    size_t skipped_templated = 0;      // $var / &var blocks, pending instantiation
    size_t skipped_unsupported = 0;    // HLSL fragments + translator refusals (now or remembered)
    bool preparing = false;            // false: reading scripts; true: macky::prep is translating
    macky::prep::PrepStats prep;       // the common step's own counters (cached, negative, crashed...)
};

/**
 * Sims 2 owns only the extraction of D3D9 shaderSource blocks from Materials.package. Translation,
 * the on-disk MSL cache, the negative cache, crash memory and the manifest are macky::prep::PrepareD3D9.
 */
class ShaderPreparer {
public:
    // While reading scripts: (scripts processed, total scripts, stats). While macky::prep runs
    // (stats.preparing): (shaders done, shaders total, stats), only once its screen rule says the
    // step is slow enough to show.
    using ProgressFn = std::function<void(size_t, size_t, const ShaderPrepStats&)>;

    // The Sims 2 part: reads the package and returns the blocks macky::prep can translate. Blocks
    // it cannot (templated, HLSL fragments) go to `skipped` as manifest rows.
    bool ExtractInputs(const std::string& package_path,
                       std::vector<macky::prep::D3D9Input>& inputs,
                       macky::prep::Manifest& skipped,
                       ShaderPrepStats& out_stats,
                       const ProgressFn& on_progress = {}) const;

    // Extract + macky::prep::PrepareD3D9. cache_dir is the game's cache root (MSL goes to
    // <cache_dir>/msl/<translator id>/); manifest_out_path gets the community-safe manifest.
    bool PrepareFromPackage(
        const std::string& package_path,
        const std::string& manifest_out_path,
        const std::string& cache_dir,
        ShaderPrepStats& out_stats,
        const ProgressFn& on_progress = {}) const;
};

} // namespace sims2

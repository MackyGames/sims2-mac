#include "sims2/shader_prep.hpp"
#include "macky/formats/dbpf.hpp"
#include "macky/d3d9_shader_translator.hpp"
#include "macky/shader_prep.hpp"

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <unordered_set>

namespace fs = std::filesystem;

namespace sims2 {

namespace {

std::string Trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return s.substr(start, end - start);
}

std::vector<std::string> ExtractShaderSourceBlocks(const std::string& script) {
    std::vector<std::string> blocks;
    size_t pos = 0;
    while (true) {
        const size_t start = script.find("shaderSource", pos);
        if (start == std::string::npos) {
            break;
        }
        const size_t line_end = script.find('\n', start);
        if (line_end == std::string::npos) {
            break;
        }
        const size_t end = script.find("endShaderSource", line_end);
        if (end == std::string::npos) {
            break;
        }
        std::string body = Trim(script.substr(line_end + 1, end - (line_end + 1)));
        if (!body.empty()) {
            blocks.push_back(std::move(body));
        }
        pos = end + std::string("endShaderSource").size();
    }
    return blocks;
}

} // namespace

bool ShaderPreparer::ExtractInputs(
    const std::string& package_path,
    std::vector<macky::prep::D3D9Input>& inputs,
    macky::prep::Manifest& skipped,
    ShaderPrepStats& out_stats,
    const ProgressFn& on_progress) const {
    out_stats = ShaderPrepStats{};
    inputs.clear();

    macky::formats::DbpfArchive archive;
    if (!archive.Open(package_path)) {
        return false;
    }

    std::unordered_set<uint64_t> seen_hashes;
    size_t total_scripts = 0;
    for (const auto& entry : archive.Entries()) {
        total_scripts += (entry.type_id == 0xCD7FE87Au) ? 1 : 0;
    }
    size_t scripts_seen = 0;

    for (const auto& entry : archive.Entries()) {
        if (entry.type_id != 0xCD7FE87Au) {
            continue;
        }
        if (on_progress) {
            on_progress(scripts_seen, total_scripts, out_stats);
        }
        ++scripts_seen;
        std::vector<uint8_t> data;
        if (!archive.ReadEntryDecompressed(entry, data)) {
            continue;
        }
        ++out_stats.dbpf_scripts;

        char name[40];
        std::snprintf(name, sizeof(name), "%08x-%08x", entry.group_id, entry.instance_id);

        std::string script(data.begin(), data.end());
        for (auto& block : ExtractShaderSourceBlocks(script)) {
            ++out_stats.shader_blocks_found;
            const uint64_t h = macky::D3D9ShaderTranslator::HashSource(block);
            if (!seen_hashes.insert(h).second) {
                continue; // deduplicate identical fragments
            }

            const char* skip_reason = nullptr;
            if (block.find('$') != std::string::npos || block.find('&') != std::string::npos) {
                ++out_stats.skipped_templated;
                skip_reason = "templated";
            } else if (block.find("vertexfragment") != std::string::npos ||
                       block.find("pixelfragment") != std::string::npos ||
                       block.find("asm_fragment") != std::string::npos) {
                ++out_stats.skipped_unsupported;
                skip_reason = "hlsl_fragment";
            }
            if (skip_reason) {
                macky::prep::ManifestRow row;
                row.hash = macky::prep::Hex64(h);
                row.name = name;
                row.size = block.size();
                row.status = macky::prep::Status::Skipped;
                row.reason = skip_reason;
                skipped.Add(std::move(row));
                continue;
            }

            macky::prep::D3D9Input in;
            in.name = name;
            in.asm_text = std::move(block);
            inputs.push_back(std::move(in));
        }
    }

    if (on_progress) {
        on_progress(total_scripts, total_scripts, out_stats);
    }
    return true;
}

bool ShaderPreparer::PrepareFromPackage(
    const std::string& package_path,
    const std::string& manifest_out_path,
    const std::string& cache_dir,
    ShaderPrepStats& out_stats,
    const ProgressFn& on_progress) const {
    std::vector<macky::prep::D3D9Input> inputs;
    macky::prep::Manifest manifest; // starts with the blocks Sims 2 itself skips
    if (!ExtractInputs(package_path, inputs, manifest, out_stats, on_progress)) {
        return false;
    }

    macky::prep::D3D9Options options;
    options.cache_dir = cache_dir;
    options.manifest_path = manifest_out_path;
    if (!manifest_out_path.empty()) {
        std::error_code ec;
        const fs::path parent = fs::path(manifest_out_path).parent_path();
        if (!parent.empty()) {
            fs::create_directories(parent, ec);
        }
    }
    out_stats.preparing = true;
    if (on_progress) {
        options.run.on_progress = [&](size_t done, size_t total) { on_progress(done, total, out_stats); };
    }
    const macky::prep::PrepStats st = macky::prep::PrepareD3D9(inputs, options, &manifest);
    out_stats.prep = st;
    out_stats.translated_ok = st.produced + st.cached;
    out_stats.skipped_unsupported += st.failed + st.negative + st.timed_out;
    return true;
}

} // namespace sims2

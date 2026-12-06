#include "sims2/shader_prep.hpp"
#include "macky/formats/dbpf.hpp"
#include "macky/d3d9_shader_translator.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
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

std::string Hex64(uint64_t v) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::setw(16) << std::setfill('0') << v;
    return oss.str();
}

} // namespace

bool ShaderPreparer::PrepareFromPackage(
    const std::string& package_path,
    const std::string& manifest_out_path,
    const std::string& local_msl_cache_dir,
    ShaderPrepStats& out_stats,
    const ProgressFn& on_progress) const {
    out_stats = ShaderPrepStats{};

    macky::formats::DbpfArchive archive;
    if (!archive.Open(package_path)) {
        return false;
    }

    if (!local_msl_cache_dir.empty()) {
        std::error_code ec;
        fs::create_directories(local_msl_cache_dir, ec);
    }
    {
        std::error_code ec;
        fs::path parent = fs::path(manifest_out_path).parent_path();
        if (!parent.empty()) {
            fs::create_directories(parent, ec);
        }
    }

    std::vector<ShaderManifestEntry> manifest;
    std::unordered_set<uint64_t> seen_hashes;
    macky::D3D9ShaderTranslator translator;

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

        std::string script(data.begin(), data.end());
        auto blocks = ExtractShaderSourceBlocks(script);
        for (const auto& block : blocks) {
            ++out_stats.shader_blocks_found;
            const uint64_t h = macky::D3D9ShaderTranslator::HashSource(block);
            if (!seen_hashes.insert(h).second) {
                continue; // deduplicate identical fragments
            }

            if (block.find('$') != std::string::npos || block.find('&') != std::string::npos) {
                ++out_stats.skipped_templated;
                manifest.push_back({h, "template", "mixed", "templated"});
                continue;
            }

            if (block.find("vertexfragment") != std::string::npos ||
                block.find("pixelfragment") != std::string::npos ||
                block.find("asm_fragment") != std::string::npos) {
                ++out_stats.skipped_unsupported;
                manifest.push_back({h, "hlsl_fragment", "fragment", "hlsl_fragment"});
                continue;
            }

            const std::string fn_name = "s2_" + Hex64(h);
            auto res = translator.TranslateAsm(block, fn_name);
            if (res.success) {
                ++out_stats.translated_ok;
                const std::string stage = (res.stage == macky::ShaderStage::Vertex) ? "vertex" : "pixel";
                manifest.push_back({h, res.profile, stage, "translated"});

                if (!local_msl_cache_dir.empty()) {
                    fs::path msl_path = fs::path(local_msl_cache_dir) / (fn_name + ".metal");
                    std::ofstream out(msl_path);
                    out << res.msl_source;
                }
            } else {
                ++out_stats.skipped_unsupported;
                manifest.push_back({h, res.profile.empty() ? "unknown" : res.profile, "unknown", "unsupported"});
            }
        }
    }

    if (on_progress) {
        on_progress(total_scripts, total_scripts, out_stats);
    }

    std::ofstream mf(manifest_out_path);
    if (!mf) {
        return false;
    }
    mf << "hash\tprofile\tstage\tstatus\n";
    for (const auto& row : manifest) {
        mf << Hex64(row.hash) << "\t" << row.profile << "\t" << row.stage << "\t" << row.status << "\n";
    }
    return true;
}

} // namespace sims2

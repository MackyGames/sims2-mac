#include "sims2/shader_prep.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: prepare_shaders <Materials.package> <manifest.tsv> [cache_dir]\n";
        return 1;
    }

    const std::string pkg_path = argv[1];
    const std::string manifest_path = argv[2];
    // Without a cache dir, MSL goes to a temp folder (macky::prep always writes its cache).
    const std::string cache_dir = (argc >= 4) ? argv[3] : (std::filesystem::temp_directory_path() / "sims2_prepare_shaders").string();

    sims2::ShaderPreparer preparer;
    sims2::ShaderPrepStats stats;
    if (!preparer.PrepareFromPackage(pkg_path, manifest_path, cache_dir, stats)) {
        std::cerr << "Failed to prepare shaders from: " << pkg_path << "\n";
        return 1;
    }

    std::cout << "Scripts read: " << stats.dbpf_scripts << "\n"
              << "shaderSource blocks found: " << stats.shader_blocks_found << "\n"
              << "Translated to Metal (unique): " << stats.translated_ok << "\n"
              << "Templated ($var, pending instantiation): " << stats.skipped_templated << "\n"
              << "Unsupported ASM ops: " << stats.skipped_unsupported << "\n"
              << "Already in cache: " << stats.prep.cached << ", remembered failures: " << stats.prep.negative << "\n"
              << "Cache: " << macky::prep::D3D9MslDir(cache_dir) << "\n"
              << "Manifest written: " << manifest_path << "\n";
    return 0;
}

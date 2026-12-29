#include "sims2/steam_guest.hpp"

#include "sims2/sources.hpp"

#include "macky/game_launch.hpp"
#include "macky/image_snapshot.hpp"
#include "macky/prepare.hpp"
#include "macky/steam_bridge/steamclient_x86.hpp"
#include "macky/x86_hybrid.hpp"

namespace sims2 {
namespace {
constexpr const char* kDevExeSha256 = "94ca5098cc5d715d883304e6850d4ab043c47cc4c142dbfa85f82edb37d44cb0"; // rld-s2mg
}

std::string CoverageDirName(const std::string& exe_sha256) {
    if (exe_sha256.empty() || exe_sha256 == kDevExeSha256) return "coverage-rld-s2mg";
    return macky::game::PerExeName("coverage", "", exe_sha256);
}

std::string NativeModuleName(const std::string& exe_sha256) {
    if (exe_sha256.empty() || exe_sha256 == kDevExeSha256) return "sims2_native.dylib";
    return macky::game::PerExeName("sims2_native", ".dylib", exe_sha256);
}

SteamGuestReport PrepareSteamGuest(macky::X86HybridExecutor& exec, const SteamGuestSetup& setup) {
    namespace sb = macky::steam_bridge;
    SteamGuestReport r;
    exec.SetGameDllLoading(true);
    std::string err;
    exec.BindStaticGameDlls(&err);
    r.steam_api_loaded = exec.FindGuestModule("steam_api.dll") != nullptr;

    sb::GuestSteamClientOptions opt;
    opt.injected_library = setup.injected_library;
    opt.client_dll_host_file = setup.steamclient_dll.empty() ? sb::FindWindowsSteamClientDll() : setup.steamclient_dll;
    opt.app_id = setup.injected_library ? 0u : kSteamAppId;
    opt.game_language = sb::SteamLanguageName(setup.language);
    r.steamclient_dll = opt.client_dll_host_file;
    sb::InstallGuestSteamClient(exec, opt);

    r.steam_pid = setup.steam_pid >= 0 ? static_cast<uint32_t>(setup.steam_pid) : sb::RunningSteamClientPid();
    sb::SeedGuestSteamRegistry(r.steam_pid, opt.guest_dll_path);
    sb::InstallSteamProcessProbe(exec, r.steam_pid);

    if (!setup.state_dir.empty() && !setup.exe_sha256.empty()) {
        r.snapshot = macky::DecryptedSnapshotPath(setup.state_dir, setup.exe_sha256);
        exec.SetDecryptedImageSnapshot(r.snapshot);
    }
    if (!setup.state_dir.empty() && !setup.recomp_helper.empty()) {
        macky::prepare::MemoryModuleBuild build;
        build.state_dir = setup.state_dir;
        build.helper_path = setup.recomp_helper;
        exec.SetMemoryModuleTranslator([build](const std::vector<uint8_t>& pe_file, uint32_t code_hash) {
            return macky::prepare::TranslateMemoryModule(build, pe_file, code_hash);
        });
    }
    r.note = std::string("steam_api.dll ") + (r.steam_api_loaded ? "loaded" : "NOT loaded (" + err + ")") +
             " | Valve's steamclient.dll: " + (r.steamclient_dll.empty() ? "none on this Mac (the DRM requires it)" : r.steamclient_dll) +
             " | Steam for Mac: " + (r.steam_pid ? "open (pid " + std::to_string(r.steam_pid) + ")" : "closed");
    return r;
}

std::string SteamErrorCode(const std::string& message) {
    const size_t colon = message.rfind(':');
    if (colon == std::string::npos) return message;
    const size_t space = message.rfind(' ', colon);
    return message.substr(space == std::string::npos ? 0 : space + 1);
}

bool SteamAccountLacksGame(const std::string& code) { return code.rfind("6:", 0) == 0; }

} // namespace sims2

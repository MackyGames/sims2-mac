// The Steam copy (The Sims 2 Legacy Collection, app 3314070) inside the x86 executor: everything the
// SteamStub 3.1 DRM and the game's own steam_api.dll need to reach the Steam client the user has open on
// this Mac, and nothing that answers for it (docs/fuentes-del-juego.md, "Steam: how it starts now").
//
//  - steam_api.dll (EP9/TSBin) runs as the real guest DLL it is (static import of the exe).
//  - steamclient.dll is Valve's own Windows file found on this Mac (a Windows Steam in a bottle), mapped
//    without running its code, with its exports detoured to macky-core's bridge to steamclient.dylib.
//  - HKCU\Software\Valve\Steam\ActiveProcess points at it, with the pid of steam_osx when it is running.
//  - The DRM's module (steamdrmp.dll, mapped in memory) runs translated to ARM64: it refuses the game when its
//    own checks take more than 10 s, and the interpreter needs over a minute. Same code, same checks.
//  - The code the DRM decrypts in memory is saved for the lifter only on this Mac (image snapshot).
#pragma once

#include "macky/steam_bridge/steam_bridge.hpp"

#include <cstdint>
#include <string>

namespace macky {
class X86HybridExecutor;
}

namespace sims2 {

struct SteamGuestSetup {
    std::string state_dir;                   // ~/Library/Application Support/MackyGames/TheSims2 ("" = no snapshot)
    std::string exe_sha256;
    std::string recomp_helper;               // macky_recomp: the DRM's own module runs translated ("" = interpreter)
    std::string language;                    // BCP 47: the exe asks Steam for its language ("" = the one set in Steam)
    std::string steamclient_dll;             // "" = macky::steam_bridge::FindWindowsSteamClientDll()
    const macky::steam_bridge::ClientLibrary* injected_library = nullptr; // tests: simulated client
    int64_t steam_pid = -1;                  // tests: pid that stands in for steam_osx (-1 = the real one)
};

struct SteamGuestReport {
    bool steam_api_loaded = false;
    std::string steamclient_dll;             // Valve file used ("" = none on this Mac: the DRM will refuse)
    uint32_t steam_pid = 0;                  // 0 = Steam for macOS is not running
    std::string snapshot;                    // where the decrypted .text goes
    std::string note;                        // one line for the log
};

// Call after LoadPe, before RunFromEntry.
SteamGuestReport PrepareSteamGuest(macky::X86HybridExecutor& exec, const SteamGuestSetup& setup);

// Per-exe names under state_dir, so two copies never share a coverage map or a module: the development
// exe keeps its historical names (coverage-rld-s2mg, sims2_native.dylib), any other exe gets its hash.
std::string CoverageDirName(const std::string& exe_sha256);
std::string NativeModuleName(const std::string& exe_sha256);

// "Application load error 6:0000065432" -> "6:0000065432" (the whole text when it has no code).
std::string SteamErrorCode(const std::string& message);
// Step 6 of the protection: Steam gave no ownership ticket for the game. The other steps are ours to support.
bool SteamAccountLacksGame(const std::string& code);

} // namespace sims2

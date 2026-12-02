// Where the user's own copy of The Sims 2 lives on this Mac, and which executable to run.
//
// Built on macky-core's game_sources (Steam libraries, Wine bottles, mounted discs, InspectExe).
// Evidence for every path and hash: docs/fuentes-del-juego.md (read-only inventory of the copies on
// this Mac, 2026-12-01). Only metadata lives here: Steam app id, folder layouts and SHA-256 hashes.
//   - Steam: The Sims 2 Legacy Collection, app 3314070, folders Base/, EP1..EP9/, SP1..SP7/;
//     the only exe is EP9/TSBin/Sims2EP9.exe (PE32 2025-04-07, base 0xa0000000, SteamStub 3.1 x86).
//   - EA App: The Sims 2 Ultimate Collection installed in a Wine bottle (EA App only runs on Windows),
//     folders "Double Deluxe/Base", "Fun with Pets/SP9", ...; exe "Fun with Pets/SP9/TSBin/Sims2EP9.exe"
//     (PE32 2008-10-11, base 0x400000, wrapped by Origin OOA: .ooa section + Core/Activation.dll).
//   - Disc: a mounted disc or image; detected and reported, not runnable yet (SafeDisc/SecuROM).
#pragma once

#include "macky/game_sources.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace sims2 {

inline constexpr uint32_t kSteamAppId = 3314070; // appmanifest_3314070.acf, "The Sims 2 Legacy Collection"

enum class SourceKind { Steam, EaApp, Disc };
const char* SourceKindName(SourceKind k);

struct Install {
    SourceKind kind = SourceKind::Steam;
    std::string game_root;      // folder that holds Base/... (Steam) or "Double Deluxe/..." (UC); disc: the volume
    std::string exe_path;       // host path of Sims2EP9.exe; empty for a disc (its installer is not run)
    std::string guest_exe_path; // the Windows path the guest sees (SetGuestModulePath)
    bool uc_layout = false;     // Ultimate Collection folder names (SeedSims2Registry, Win32Vfs)
};

// Every copy found, in the order the app prefers to run them today: EA App/UC data first, then Steam,
// then discs (same order as the old hard-coded candidates in main.cpp). SIMS2_GAME_DIR, when it exists,
// is listed first as an EA-style or Steam-style root according to its layout.
std::vector<Install> DetectInstalls();

// Known executables by SHA-256 (lower-case hex). Unknown: nullptr.
struct KnownExe {
    const char* sha256;
    const char* label;  // human description (Spanish, for logs and the onboarding)
    SourceKind kind;
    bool supported;     // true once that exe can be run end to end with the user's own license
};
const KnownExe* FindKnownExe(const std::string& sha256);
const std::vector<KnownExe>& KnownExes();

} // namespace sims2

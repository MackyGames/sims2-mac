#include "sims2/sources.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace sims2 {

namespace {

bool Exists(const std::string& p) {
    std::error_code ec;
    return fs::exists(p, ec);
}

// The two install layouts (docs/fuentes-del-juego.md, section "Steam" and "EA App").
constexpr const char* kUcExe = "Fun with Pets/SP9/TSBin/Sims2EP9.exe";
constexpr const char* kUcGuestExe = "C:\\Fun with Pets\\SP9\\TSBin\\Sims2EP9.exe";
constexpr const char* kSteamExe = "EP9/TSBin/Sims2EP9.exe";
constexpr const char* kSteamGuestExe = "C:\\EP9\\TSBin\\Sims2EP9.exe";
// Folder of the Ultimate Collection under Program Files of the bottle (InstallLog/installerdata of
// the EA App install on this Mac). 64-bit Windows puts 32-bit games in "Program Files (x86)" too.
const std::vector<std::string> kUcBottlePaths = {
    "Program Files/EA Games/The Sims 2 Ultimate Collection",
    "Program Files (x86)/EA Games/The Sims 2 Ultimate Collection",
    "Program Files/Origin Games/The Sims 2 Ultimate Collection",
    "Program Files (x86)/Origin Games/The Sims 2 Ultimate Collection",
};

Install UcInstall(const std::string& root) {
    Install i;
    i.kind = SourceKind::EaApp;
    i.game_root = root;
    i.exe_path = root + "/" + kUcExe;
    i.guest_exe_path = kUcGuestExe;
    i.uc_layout = true;
    return i;
}

Install SteamInstall(const std::string& root) {
    Install i;
    i.kind = SourceKind::Steam;
    i.game_root = root;
    i.exe_path = root + "/" + kSteamExe;
    i.guest_exe_path = kSteamGuestExe;
    return i;
}

// A disc/image of The Sims 2: autorun.inf at the root that names the game. Its exact files per disc
// are still to be inventoried (no disc was available, docs/fuentes-del-juego.md).
bool LooksLikeSims2Disc(const std::string& volume) {
    std::error_code ec;
    for (fs::directory_iterator it(volume, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        std::string name = it->path().filename().string();
        for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name != "autorun.inf") continue;
        std::ifstream in(it->path());
        std::ostringstream ss;
        ss << in.rdbuf();
        std::string text = ss.str().substr(0, 4096);
        for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return text.find("sims") != std::string::npos;
    }
    return false;
}

} // namespace

const char* SourceKindName(SourceKind k) {
    switch (k) {
    case SourceKind::Steam: return "Steam";
    case SourceKind::EaApp: return "EA App";
    case SourceKind::Disc: return "Disco";
    }
    return "?";
}

std::vector<Install> DetectInstalls() {
    std::vector<Install> out;
    auto add = [&out](Install i) {
        if (!Exists(i.game_root)) return;
        for (const auto& o : out)
            if (o.game_root == i.game_root) return;
        out.push_back(std::move(i));
    };
    if (const char* env = std::getenv("SIMS2_GAME_DIR"); env && *env && Exists(env)) {
        const std::string root = env;
        add(Exists(root + "/Fun with Pets/SP9") ? UcInstall(root) : SteamInstall(root));
    }
    // EA App / Ultimate Collection inside any bottle (CrossOver, Whisky, Sikarugir, /Volumes/*/Bottles).
    for (const auto& root : macky::sources::FindInBottles(macky::sources::FindBottleDriveCs(), kUcBottlePaths))
        add(UcInstall(root));
    // Steam: every library the Mac client knows (libraryfolders.vdf), including external disks.
    macky::sources::SteamApp app;
    if (macky::sources::FindSteamApp(macky::sources::SteamLibraries(macky::sources::DefaultSteamRoot()), kSteamAppId, app))
        add(SteamInstall(app.install_dir));
    for (const auto& vol : macky::sources::FindMountedVolumesWith({"autorun.inf"})) {
        if (!LooksLikeSims2Disc(vol)) continue;
        Install d;
        d.kind = SourceKind::Disc;
        d.game_root = vol;
        add(d);
    }
    return out;
}

const std::vector<KnownExe>& KnownExes() {
    // SHA-256 of the copies on the developer's Mac (docs/fuentes-del-juego.md, 2026-12-01).
    static const std::vector<KnownExe> k = {
        {"24041f834e979cc088714713c3207540ff9093f51ff126450a4f7989432156b6",
         "Steam Legacy Collection, Sims2EP9.exe 2025-04-07 (SteamStub 3.1, build 18015495)", SourceKind::Steam, false},
        {"c5b88af39a93d360e6b197368a64e06cd066fffbbff50c6a9797228174f9cb4d",
         "EA App Ultimate Collection, Sims2EP9.exe 2008-10-11 (Origin OOA + Core/Activation.dll)", SourceKind::EaApp, false},
        // Development only: a 2008 disc-build exe (SecuROM sections) paired with the EA data. It is what the
        // port runs today (coverage-rld-s2mg); it is never offered to users as a source.
        {"94ca5098cc5d715d883304e6850d4ab043c47cc4c142dbfa85f82edb37d44cb0",
         "Desarrollo: Sims2EP9.exe de disco 2008 (secciones SecuROM) con datos de EA; no es una fuente soportada", SourceKind::Disc, false},
    };
    return k;
}

const KnownExe* FindKnownExe(const std::string& sha256) {
    for (const auto& e : KnownExes())
        if (sha256 == e.sha256) return &e;
    return nullptr;
}

} // namespace sims2

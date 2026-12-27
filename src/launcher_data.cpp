#include "sims2/launcher_data.hpp"

#include "macky/game_launch.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace sims2 {
namespace {

bool Exists(const std::string& p) {
    std::error_code ec;
    return fs::exists(p, ec);
}

std::string ReadText(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

// Where the value of the AnyString `key` starts and ends; false when the file has none.
bool FindString(const std::string& xml, const std::string& key, size_t* begin, size_t* end) {
    const size_t k = xml.find("key=\"" + key + "\"");
    if (k == std::string::npos) return false;
    const size_t open = xml.rfind('<', k), close = xml.find('>', k);
    if (open == std::string::npos || close == std::string::npos || xml.compare(open, 10, "<AnyString") != 0) return false;
    *begin = close + 1;
    *end = xml.find("</AnyString>", close);
    return *end != std::string::npos;
}

std::map<std::string, std::string> LauncherCfg(const std::string& state_dir) {
    std::map<std::string, std::string> out;
    std::ifstream in(state_dir + "/launcher.cfg");
    for (std::string line; std::getline(in, line);) {
        const size_t eq = line.find('=');
        if (!line.empty() && line[0] != '#' && eq != std::string::npos) out[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return out;
}

bool LooksLikeRoot(const std::string& p, bool uc) {
    return Exists(p + (uc ? "/Double Deluxe/Base/TSData" : "/Base/TSData"));
}

// The folder that holds the game, `path` first and then breadth first, two levels down.
std::string FindRoot(const std::string& path, bool* uc) {
    std::vector<std::string> level = {path};
    for (int depth = 0; depth < 3; ++depth) {
        std::vector<std::string> next;
        for (const auto& p : level) {
            for (bool u : {true, false})
                if (LooksLikeRoot(p, u)) {
                    *uc = u;
                    return p;
                }
            std::error_code ec;
            for (fs::directory_iterator it(p, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
                std::error_code e;
                if (it->is_directory(e) && !it->is_symlink(e)) next.push_back(it->path().string());
            }
        }
        std::sort(next.begin(), next.end());
        level = std::move(next);
    }
    return "";
}

} // namespace

const std::vector<Pack>& Packs() {
    static const std::vector<Pack> k = {
        {"EP1", "University Life/EP1", "EP1", false},
        {"EP2", "Double Deluxe/EP2", "EP2", false},
        {"EP3", "Best of Business/EP3", "EP3", false},
        {"SP1", "Fun with Pets/SP1", "SP1", true},
        {"SP2", "Glamour Life Stuff", "SP2", true},
        {"EP4", "Fun with Pets/EP4", "EP4", false},
        {"EP5", "Seasons", "EP5", false},
        {"SP4", "Double Deluxe/SP4", "SP4", true},
        {"SP5", "Best of Business/SP5", "SP5", true},
        {"EP6", "Bon Voyage", "EP6", false},
        {"SP6", "University Life/SP6", "SP6", true},
        {"EP7", "Free Time", "EP7", false},
        {"SP7", "Best of Business/SP7", "SP7", true},
        {"SP8", "University Life/SP8", "SP8", true},
        {"EP8", "Apartment Life", "EP8", false},
        {"EP9", "Fun with Pets/SP9", "EP9", true},
    };
    return k;
}

std::string PackFolder(const Install& copy, const std::string& id) {
    std::string rel;
    if (id == "Base") rel = copy.uc_layout ? "Double Deluxe/Base" : "Base";
    for (const auto& p : Packs())
        if (id == p.id) rel = copy.uc_layout ? p.uc_folder : p.steam_folder;
    if (rel.empty()) return "";
    const std::string res = copy.game_root + "/" + rel + "/TSData/Res";
    for (const char* data : {"/Objects/objects.package", "/UI/ui.package"})
        if (Exists(res + data)) return copy.game_root + "/" + rel;
    return "";
}

std::vector<std::string> InstalledPacks(const Install& copy) {
    std::vector<std::string> out;
    for (const auto& p : Packs())
        if (!PackFolder(copy, p.id).empty()) out.push_back(p.id);
    return out;
}

const char* CopyStateName(CopyState s) {
    switch (s) {
    case CopyState::Ok: return "ok";
    case CopyState::NotTheGame: return "not_the_game";
    case CopyState::Incomplete: return "incomplete";
    case CopyState::NotForPlayers: return "not_for_players";
    }
    return "?";
}

CopyCheck CheckCopy(const std::string& path) {
    CopyCheck c;
    bool uc = false;
    const std::string root = FindRoot(path, &uc);
    if (root.empty()) return c;
    c.install.kind = uc ? SourceKind::EaApp : SourceKind::Steam;
    c.install.uc_layout = uc;
    c.install.game_root = root;
    c.install.exe_path = root + (uc ? "/Fun with Pets/SP9/TSBin/Sims2EP9.exe" : "/EP9/TSBin/Sims2EP9.exe");
    c.install.guest_exe_path = uc ? "C:\\Fun with Pets\\SP9\\TSBin\\Sims2EP9.exe" : "C:\\EP9\\TSBin\\Sims2EP9.exe";
    c.packs = InstalledPacks(c.install);
    c.state = CopyState::Incomplete;
    if (PackFolder(c.install, "Base").empty()) return c;
    const macky::sources::ExeInfo exe = macky::sources::InspectExe(c.install.exe_path);
    if (!exe.ok) return c;
    c.exe_sha256 = exe.sha256;
    const KnownExe* known = FindKnownExe(exe.sha256);
    c.known_exe = known != nullptr;
    // The only disc exe in the table is the development one (sources.cpp).
    c.state = known && known->kind == SourceKind::Disc ? CopyState::NotForPlayers : CopyState::Ok;
    return c;
}

std::string SoundOutputMode(const std::string& xml) {
    size_t b = 0, e = 0;
    return FindString(xml, "SoundOutputMode", &b, &e) ? xml.substr(b, e - b) : "";
}

std::string WithSoundOutputMode(const std::string& xml, const std::string& mode) {
    const size_t end_tag = xml.rfind("</cGZPropertySetString>");
    if (end_tag == std::string::npos) return "";
    size_t b = 0, e = 0;
    if (FindString(xml, "SoundOutputMode", &b, &e)) return xml.substr(0, b) + mode + xml.substr(e);
    return xml.substr(0, end_tag) + "  <AnyString key=\"SoundOutputMode\" type=\"0x0b8bea18\">" + mode + "</AnyString>\n" + xml.substr(end_tag);
}

bool Surround(const std::string& user_props, const std::string& state_dir) {
    const std::string mode = SoundOutputMode(ReadText(user_props));
    return mode.empty() ? LauncherValue(state_dir, "surround") != "0" : mode != "stereo";
}

bool SetSurround(const std::string& user_props, const std::string& state_dir, bool on) {
    if (!SetLauncherValue(state_dir, "surround", on ? "1" : "0")) return false;
    const std::string xml = ReadText(user_props);
    if (xml.empty()) return true;  // ApplySurroundDefault writes the choice before the first game
    if (Surround(user_props, state_dir) == on && !SoundOutputMode(xml).empty()) return true;
    const std::string updated = WithSoundOutputMode(xml, on ? "5.1" : "stereo");
    return !updated.empty() && macky::game::WriteFileAtomic(user_props, updated);
}

bool ApplySurroundDefault(const std::string& user_props, const std::string& state_dir) {
    std::string xml = ReadText(user_props);
    if (!SoundOutputMode(xml).empty()) return true;
    if (xml.empty()) {
        if (!Surround(user_props, state_dir)) return true;
        // Before the first game there is no file. Everything it does not say comes from the game's globalProps.xml,
        // but the game throws the file away unless it has the same revision (6 in every pack).
        std::error_code ec;
        fs::create_directories(fs::path(user_props).parent_path(), ec);
        xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<cGZPropertySetString>\n"
              "  <AnyUint32 key=\"propertyRevision\" type=\"0xeb61e4f7\">6</AnyUint32>\n</cGZPropertySetString>\n";
    }
    const std::string updated = WithSoundOutputMode(xml, Surround(user_props, state_dir) ? "5.1" : "stereo");
    return !updated.empty() && macky::game::WriteFileAtomic(user_props, updated);
}

std::string LauncherValue(const std::string& state_dir, const std::string& key) {
    const auto cfg = LauncherCfg(state_dir);
    const auto it = cfg.find(key);
    return it == cfg.end() ? "" : it->second;
}

bool SetLauncherValue(const std::string& state_dir, const std::string& key, const std::string& value) {
    std::error_code ec;
    fs::create_directories(state_dir, ec);
    auto cfg = LauncherCfg(state_dir);
    cfg[key] = value.substr(0, value.find('\n'));
    std::string text = "# What the launcher remembers (MackyGames).\n";
    for (const auto& [k, v] : cfg) text += k + "=" + v + "\n";
    return macky::game::WriteFileAtomic(state_dir + "/launcher.cfg", text);
}

} // namespace sims2

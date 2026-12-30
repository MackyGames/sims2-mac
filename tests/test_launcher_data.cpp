// The launcher's data over synthetic copies: packs, which folder is the game, and the sound setting.
#include "sims2/launcher_data.hpp"

#include <unistd.h>

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>

namespace fs = std::filesystem;
using namespace sims2;

static void Put(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
// A minimal valid PE32 x86: MZ header, PE header, optional header and two sections, `.text` holding the entry
// point and a second one named `extra` (".ooa", ".securom"... or "" for none). Headers only, 0x400 bytes.
static std::string MinimalPe32(const std::string& extra) {
    std::string f(0x400, '\0');
    auto u16 = [&f](size_t o, uint16_t v) { f[o] = char(v & 0xff); f[o + 1] = char(v >> 8); };
    auto u32 = [&](size_t o, uint32_t v) { u16(o, uint16_t(v & 0xffff)); u16(o + 2, uint16_t(v >> 16)); };
    f[0] = 'M'; f[1] = 'Z';
    const size_t pe = 0x80;
    u32(0x3c, pe);
    f.replace(pe, 4, std::string("PE\0\0", 4));
    const uint16_t nsec = extra.empty() ? 1 : 2;
    u16(pe + 4, 0x14c);   // i386
    u16(pe + 6, nsec);
    u16(pe + 20, 0xe0);   // optional header size
    u16(pe + 22, 0x0102); // executable, 32-bit
    const size_t opt = pe + 24;
    u16(opt, 0x10b);      // PE32
    u32(opt + 16, 0x1000);  // entry point inside .text
    u32(opt + 28, 0x400000);
    u32(opt + 32, 0x1000);  // section alignment
    u32(opt + 36, 0x200);   // file alignment
    u32(opt + 56, 0x3000);  // size of image
    u32(opt + 60, 0x200);   // size of headers
    u32(opt + 92, 16);      // data directories
    const size_t st = opt + 0xe0;
    auto section = [&](size_t i, const std::string& name, uint32_t va) {
        const size_t o = st + 40 * i;
        f.replace(o, name.size(), name);
        u32(o + 8, 0x1000);  // virtual size
        u32(o + 12, va);
        u32(o + 16, 0x200);  // raw size
        u32(o + 20, 0x200);  // raw offset
        u32(o + 36, 0x60000020);
    };
    section(0, ".text", 0x1000);
    if (!extra.empty()) section(1, extra, 0x2000);
    return f;
}

static std::string Get(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

int main() {
    const fs::path t = fs::temp_directory_path() / ("sims2_launcher_" + std::to_string(::getpid()));
    fs::remove_all(t);

    std::set<std::string> ids, folders;
    for (const auto& p : Packs()) assert(ids.insert(p.id).second && folders.insert(p.uc_folder).second);
    assert(ids.size() == 16);

    // An unpacked .zip: the game two folders down, in the Ultimate Collection layout.
    const fs::path uc = t / "zip/EA Games/The Sims 2 Ultimate Collection";
    Put(uc / "Double Deluxe/Base/TSData/Res/Objects/objects.package", "x");
    Put(uc / "Double Deluxe/EP2/TSData/Res/Objects/objects.package", "x");
    Put(uc / "Seasons/TSData/Res/UI/ui.package", "x");
    fs::create_directories(uc / "Free Time/TSData/Res");  // an empty pack is not a pack
    CopyCheck c = CheckCopy((t / "zip").string());
    assert(c.install.game_root == uc.string() && c.install.uc_layout && c.install.kind == SourceKind::EaApp);
    assert((c.packs == std::vector<std::string>{"EP2", "EP5"}));
    assert(c.state == CopyState::Incomplete);  // no exe
    Put(uc / "Fun with Pets/SP9/TSBin/Sims2EP9.exe", "not a program");
    assert(CheckCopy((t / "zip").string()).state == CopyState::Incomplete);

    const fs::path steam = t / "steam";
    Put(steam / "Base/TSData/Res/Objects/objects.package", "x");
    Put(steam / "SP7/TSData/Res/Objects/objects.package", "x");
    c = CheckCopy(steam.string());
    assert(!c.install.uc_layout && (c.packs == std::vector<std::string>{"SP7"}));
    assert(PackFolder(c.install, "Base") == (steam / "Base").string() && PackFolder(c.install, "XX").empty());
    // The exe's protection decides whether a complete copy can be played today.
    const fs::path steam_exe = steam / "EP9/TSBin/Sims2EP9.exe";
    Put(steam_exe, MinimalPe32(""));
    c = CheckCopy(steam.string());
    assert(c.state == CopyState::Ok && !c.known_exe && c.exe_sha256.size() == 64);
    Put(steam_exe, MinimalPe32(".ooa"));
    assert(CheckCopy(steam.string()).state == CopyState::EaUnsupported);
    Put(steam_exe, MinimalPe32(".securom"));
    assert(CheckCopy(steam.string()).state == CopyState::Ok);
    Put(steam_exe, MinimalPe32("stxt371"));
    assert(CheckCopy(steam.string()).state == CopyState::DiscUnsupported);
    assert(std::string(CopyStateName(CopyState::EaUnsupported)) == "ea_unsupported" &&
           std::string(CopyStateName(CopyState::DiscUnsupported)) == "disc_unsupported");
    fs::remove(steam_exe);

    Put(t / "photos/a.jpg", "x");
    assert(CheckCopy((t / "photos").string()).state == CopyState::NotTheGame);
    assert(CheckCopy((t / "nothing").string()).state == CopyState::NotTheGame);

    // Surround: on by default, from the first game on, and never over a choice made in the game.
    const std::string props = (t / "Config/userProps.xml").string(), state = (t / "state").string();
    assert(Surround(props, state) && ApplySurroundDefault(props, state));
    assert(SoundOutputMode(Get(props)) == "5.1" && Get(props).find("\"propertyRevision\" type=\"0xeb61e4f7\">6<") != std::string::npos);
    const std::string head = "<?xml version=\"1.0\"?>\n<cGZPropertySetString>\n", tail = "</cGZPropertySetString>\n";
    const std::string other = "  <AnyString key=\"lastLoadedNeighborhood\" type=\"0x0b8bea18\"></AnyString>\n";
    Put(props, head + other + tail);
    assert(ApplySurroundDefault(props, state));
    assert(Get(props) == head + other + "  <AnyString key=\"SoundOutputMode\" type=\"0x0b8bea18\">5.1</AnyString>\n" + tail);
    assert(SetSurround(props, state, false) && SoundOutputMode(Get(props)) == "stereo" && !Surround(props, state));
    assert(ApplySurroundDefault(props, state) && SoundOutputMode(Get(props)) == "stereo");
    Put(props, WithSoundOutputMode(Get(props), "7.1"));
    assert(SetSurround(props, state, true) && SoundOutputMode(Get(props)) == "7.1");  // already surround: kept
    assert(WithSoundOutputMode("garbage", "5.1").empty());
    Put(props, "garbage");
    assert(!ApplySurroundDefault(props, state) && Get(props) == "garbage");
    fs::remove(props);
    assert(SetSurround(props, state, false) && !Surround(props, state));
    assert(ApplySurroundDefault(props, state) && !fs::exists(props));  // stereo is what the game does by itself

    fs::remove_all(t);
    std::cout << "launcher data OK\n";
}

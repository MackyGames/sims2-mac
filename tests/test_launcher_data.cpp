// The launcher's data over synthetic copies: packs, which folder is the game, and the sound setting.
#include "sims2/launcher_data.hpp"

#include <unistd.h>

#include <cassert>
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

    assert(SetLauncherValue(state, "copy", "/a b/c") && LauncherValue(state, "copy") == "/a b/c" && LauncherValue(state, "surround") == "0");
    fs::remove_all(t);
    std::cout << "launcher data OK\n";
}

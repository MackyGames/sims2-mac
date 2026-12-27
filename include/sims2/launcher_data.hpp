// What The Sims 2 launcher needs to know and change, without a window: which packs a copy has, whether a
// folder is a copy of the game, and the settings that really exist today.
#pragma once

#include "sims2/sources.hpp"

#include <string>
#include <vector>

namespace sims2 {

struct Pack {
    const char* id;            // engine name: "EP1", "SP4"...
    const char* uc_folder;     // folder in the Ultimate Collection (EA App)
    const char* steam_folder;  // folder in the Legacy Collection (Steam)
    bool stuff;                // accessories pack
};
const std::vector<Pack>& Packs();  // in release order

// The folder of a pack ("Base" too) inside a copy, "" when the copy does not have it. A pack counts only with
// its objects or interface data, not with an empty folder.
std::string PackFolder(const Install& copy, const std::string& id);
std::vector<std::string> InstalledPacks(const Install& copy);

enum class CopyState {
    Ok,
    NotTheGame,       // no base game data in it
    Incomplete,       // the base game or the exe is missing something
    NotForPlayers,    // a development build: never offered
};
const char* CopyStateName(CopyState s);
struct CopyCheck {
    CopyState state = CopyState::NotTheGame;
    Install install;                 // valid unless NotTheGame
    std::string exe_sha256;
    bool known_exe = false;          // its exact version is in KnownExes()
    std::vector<std::string> packs;
};
// `path`: a folder the player chose; the game may be in it or up to two folders deeper (an unpacked .zip).
CopyCheck CheckCopy(const std::string& path);

// ---- Settings ----
// Surround. The game reads SoundOutputMode from Config/userProps.xml and mixes stereo without it. The player's
// choice inside the game always wins: ApplySurroundDefault writes 5.1 only when the game has no value yet.
//   user_props: ~/Documents/Games/The Sims 2/Config/userProps.xml
//   state_dir:  keeps the choice made before the game created that file (launcher.cfg, "surround=0|1")
bool Surround(const std::string& user_props, const std::string& state_dir);
bool SetSurround(const std::string& user_props, const std::string& state_dir, bool on);
bool ApplySurroundDefault(const std::string& user_props, const std::string& state_dir);  // false: could not write
// The text of userProps.xml with that key set (added when missing); "" when it is not such a file.
std::string WithSoundOutputMode(const std::string& xml, const std::string& mode);
std::string SoundOutputMode(const std::string& xml);  // "" when it has none

// One value of <state_dir>/launcher.cfg ("key=value" lines), and writing it without losing the others.
std::string LauncherValue(const std::string& state_dir, const std::string& key);
bool SetLauncherValue(const std::string& state_dir, const std::string& key, const std::string& value);

} // namespace sims2

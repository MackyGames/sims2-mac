// Languages of The Sims 2 and how the game is told which one to use.
//
// Evidence (Sims2EP9.exe, rld-s2mg build, read in Ghidra; the install under Teban SSD/Bottles/EA App):
//  - The engine's language object keeps an id 1..0x2c (name table 0x10c249f: 1 English, 2 UK English, 3 French,
//    4 German, 5 Italian, 6 Spanish, 7 Dutch, 8 Danish, 9 Swedish, 10 Norwegian, 11 Finnish, 13 Russian,
//    14 Portuguese, 15 Japanese, 16 Polish, 17 Simplified Chinese, 18 Traditional Chinese, 19 Thai,
//    20 Korean, 26 Czech, 28 Hungarian, 35 Brazilian Portuguese). That name is the folder it loads text from:
//    "%Language%" in TSData/Res/Locale/<name>/ (ui.package, ealogo_audio.movie). English has no folder (the base files).
//  - Id -> Windows LCID is the table at 0x10c1c32 (e.g. 6 -> 0x040a); 0x10c1c1c sets the id from GetUserDefaultLCID.
//  - The audio director (OnStart 0xee3704) reads the DWORD "Language" under <product key>\1.0 and maps it
//    with the table at 0x145942c (installer index -> engine id: 1 -> 1, 2 -> 3, 3 -> 4, 4 -> 5, 5 -> 6, 6 -> 9,
//    7 -> 11, 8 -> 7, 9 -> 8, 10 -> 35, 11 -> 26, 14 -> 15, 15 -> 20, 16 -> 13, 17 -> 17, 18 -> 18, 19 -> 2,
//    20 -> 16, 21 -> 19, 22 -> 10, 23 -> 14, 24 -> 28). The real registry of the Spanish install has
//    Language="es_ES", Locale="es_ES" under HKLM\Software\Wow6432Node\EA GAMES\The Sims 2 and, under
//    ...\1.0 of each product, Language=5 (dword) and LanguageName ("es_ES" in the base, "Spanish" in Fun with Pets).
// So the game is configured three ways from one code: the registry values (RegistryFor), the guest LCID
// (macky::SetGuestLcid(lcid)) and, for the data, the Locale folder that the engine derives from the id.
// Hebrew (12) and the Latin-script ids without a folder in the installation are not offered.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sims2 {

struct Language {
    const char* code;            // BCP 47, the code macky::locale uses
    int engine_id;               // the engine's language id (name table 0x10c249f)
    uint32_t lcid;               // Windows LCID the engine maps that id to (table 0x10c1c32)
    uint32_t installer_index;    // DWORD "Language" under <product>\1.0 (maps to engine_id through 0x145942c)
    const char* locale_folder;   // TSData/Res/Locale/<folder>; "" = the base (English) files
    const char* name;            // LanguageName under <product>\1.0 and the engine's own language name
    const char* locale_string;   // "Locale" / "Language" strings under "The Sims 2" (es_ES is from the real registry)
};

const std::vector<Language>& Languages();
std::vector<std::string> SupportedCodes();     // every code, in the order the picker lists them
const Language* Find(const std::string& code); // nullptr when unknown

// What SeedSims2Registry writes for a language (an unknown code gets English).
struct RegistryLanguage {
    std::string language;       // SZ "Language" under "The Sims 2" and the Fun with Pets product key
    std::string locale;         // SZ "Locale"
    uint32_t index = 1;         // DWORD "Language" under ...\1.0
    std::string name;           // SZ "LanguageName" under ...\1.0 (Fun with Pets)
    std::string base_name;      // SZ "LanguageName" under "The Sims 2\1.0"
    uint32_t lcid = 0x0409;
};
RegistryLanguage RegistryFor(const std::string& code);

}  // namespace sims2

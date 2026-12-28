// Sims 2 languages: the table that maps our language code to what the game reads (registry values, LCID,
// Locale folder), the text tables of the app, and the whole path macOS language -> game registry value.
#include "macky/locale.hpp"
#include "sims2/language.hpp"
#include "sims2/loading_jokes.hpp"

#include <cstdio>
#include <cstdlib>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            std::exit(1);                                                                 \
        }                                                                                 \
    } while (0)

using V = std::vector<std::string>;

int main() {
    const auto& langs = sims2::Languages();
    CHECK(langs.size() == 22);  // English + the 21 folders under TSData/Res/Locale

    // The installer index -> engine id table of Sims2EP9.exe (0x145942c, entries 1..24; -1 = no language).
    // Our indices must go through it to the engine id we claim.
    static const int kEngineIdOfIndex[25] = {0, 1, 3, 4, 5, 6, 9, 11, 7, 8, 35, 26, -1, -1, 15, 20, 13, 17, 18, 2, 16, 19, 10, 14, 28};
    // The engine id -> LCID table (0x10c1c32) for the ids we offer.
    struct IdLcid { int id; uint32_t lcid; };
    static const IdLcid kLcidOfId[] = {{1, 0x409}, {2, 0x809}, {3, 0x40c}, {4, 0x407}, {5, 0x410}, {6, 0x40a}, {7, 0x413}, {8, 0x406},
                                       {9, 0x41d}, {10, 0x414}, {11, 0x40b}, {13, 0x419}, {14, 0x816}, {15, 0x411}, {16, 0x415},
                                       {17, 0x804}, {18, 0x404}, {19, 0x41e}, {20, 0x412}, {26, 0x405}, {28, 0x40e}, {35, 0x416}};
    // The folder names under TSData/Res/Locale in the Ultimate Collection install.
    static const std::set<std::string> kFolders = {"Brazilian Portuguese", "Czech", "Danish", "Dutch", "Finnish", "French", "German",
                                                   "Hungarian", "Italian", "Japanese", "Korean", "Norwegian", "Polish", "Portuguese",
                                                   "Russian", "Simplified Chinese", "Spanish", "Swedish", "Thai", "Traditional Chinese",
                                                   "UK English"};
    std::set<std::string> codes, folders;
    std::set<int> ids, indices;
    for (const auto& l : langs) {
        CHECK(codes.insert(l.code).second && ids.insert(l.engine_id).second && indices.insert(static_cast<int>(l.installer_index)).second);
        CHECK(l.installer_index >= 1 && l.installer_index <= 24 && kEngineIdOfIndex[l.installer_index] == l.engine_id);
        bool lcid_ok = false;
        for (const auto& e : kLcidOfId) lcid_ok = lcid_ok || (e.id == l.engine_id && e.lcid == l.lcid);
        CHECK(lcid_ok);
        if (l.engine_id == 1) CHECK(std::string(l.locale_folder).empty());
        else CHECK(kFolders.count(l.locale_folder) == 1 && folders.insert(l.locale_folder).second);
        CHECK(std::string(l.locale_string).size() == 5 && l.locale_string[2] == '_');
        CHECK(macky::locale::NativeName(l.code) != l.code);  // the picker lists it in its own name
        CHECK(sims2::Find(l.code) == &l);
    }
    CHECK(folders == kFolders);
    CHECK(sims2::Find("xx") == nullptr);
    CHECK((sims2::SupportedCodes().front() == "en" && sims2::SupportedCodes().size() == langs.size()));

    // Registry values. Spanish matches the real registry of the Ultimate Collection install
    // (Language="es_ES", Locale="es_ES"; ...\1.0: Language=5 and LanguageName "Spanish" / "es_ES").
    const sims2::RegistryLanguage es = sims2::RegistryFor("es");
    CHECK(es.language == "es_ES" && es.locale == "es_ES" && es.index == 5 && es.name == "Spanish" && es.base_name == "es_ES" && es.lcid == 0x40a);
    // English keeps the values this seed always wrote (the game was validated with them).
    const sims2::RegistryLanguage en = sims2::RegistryFor("en");
    CHECK(en.language == "English US" && en.locale == "en_US" && en.index == 1 && en.name == "English U.S." && en.base_name == "English U.S." && en.lcid == 0x409);
    CHECK(sims2::RegistryFor("klingon").index == 1);  // unknown: English
    CHECK(sims2::RegistryFor("zh-Hant").index == 18 && sims2::RegistryFor("pt-BR").name == "Brazilian Portuguese");

    // macOS language -> game language -> registry value / LCID (the whole path).
    const V supported = sims2::SupportedCodes();
    auto code_for = [&](const V& mac) { return macky::locale::Resolve(mac, supported, "").code; };
    CHECK(code_for({"es-CO"}) == "es" && sims2::RegistryFor(code_for({"es-CO"})).index == 5);
    CHECK(code_for({"pt-BR", "en"}) == "pt-BR" && code_for({"pt-PT"}) == "pt-PT");
    CHECK(code_for({"zh-Hans-CN"}) == "zh-Hans" && sims2::RegistryFor(code_for({"zh-TW"})).lcid == 0x404);
    CHECK(code_for({"nb-NO"}) == "nb" && sims2::RegistryFor("nb").index == 22);
    CHECK(code_for({"en-GB"}) == "en-GB" && sims2::RegistryFor("en-GB").index == 19);
    CHECK(macky::locale::Resolve({"vi-VN"}, supported, "").needs_picker);  // Vietnamese: the game has no Vietnamese
    CHECK(macky::locale::Resolve({"he-IL"}, supported, "").needs_picker);  // nor Hebrew in this installation

    // The app's own tables: one per language, same keys as English, compatible placeholders, and every key
    // used in src/ exists.
    const std::string root = SIMS2_SOURCE_DIR;
    V found;
    const V problems = macky::locale::ValidateTables(root + "/locale", "sims2", &found);
    for (const auto& p : problems) std::fprintf(stderr, "locale: %s\n", p.c_str());
    CHECK(problems.empty());
    CHECK(std::set<std::string>(found.begin(), found.end()) == codes);  // a table for every game language
    size_t used = 0;
    const V missing = macky::locale::MissingUsedKeys(root + "/src", root + "/locale", "sims2", &used);
    for (const auto& k : missing) std::fprintf(stderr, "key used in the code but missing in en.strings: %s\n", k.c_str());
    CHECK(missing.empty() && used >= 7);  // the loading screen's own texts moved to macky-core
    // The jokes are in a list, so the scan above does not see them. Tables have the same keys, checked before.
    std::ifstream in(root + "/locale/en.strings");
    const auto english = macky::locale::ParseStrings(std::string(std::istreambuf_iterator<char>(in), {}));
    for (const char* k : sims2::kLoadingJokes) CHECK(english.count(k) == 1);
    // The launcher's texts are macky-core's; these are the ones only this game can say (launcher/Main.swift).
    for (const char* k : {"name", "pc_detail", "packs", "expansions", "stuff", "pack_count", "see_packs", "mods_row_detail", "mods_row_later", "legal_trademarks", "legal_others", "legal_credits"})
        CHECK(english.count(std::string("sims2.launcher.") + k) == 1);
    // No joke comes back until all have been seen, also across launches.
    const std::string place = (std::filesystem::temp_directory_path() / ("sims2_jokes_" + std::to_string(::getpid()))).string();
    std::set<std::string> seen;
    for (int launch = 0; launch < 4; ++launch) {
        sims2::LoadingJokes jokes(place);
        for (int i = 0; i < 10; ++i) {
            CHECK(seen.insert(jokes.Key(i * sims2::kJokeSeconds)).second);
            CHECK(!seen.insert(jokes.Key((i + .9) * sims2::kJokeSeconds)).second); // the same one while it is read
        }
    }
    CHECK(seen.size() == sims2::kLoadingJokes.size());
    std::filesystem::remove(place);

    std::puts("test_language OK");
    return 0;
}

#include "sims2/language.hpp"

namespace sims2 {

const std::vector<Language>& Languages() {
    // locale_string: only es_ES is read from a real registry; the rest follow the same xx_XX pattern.
    static const std::vector<Language> kLanguages = {
        {"en", 1, 0x0409, 1, "", "English U.S.", "en_US"},
        {"en-GB", 2, 0x0809, 19, "UK English", "UK English", "en_GB"},
        {"es", 6, 0x040a, 5, "Spanish", "Spanish", "es_ES"},
        {"fr", 3, 0x040c, 2, "French", "French", "fr_FR"},
        {"de", 4, 0x0407, 3, "German", "German", "de_DE"},
        {"it", 5, 0x0410, 4, "Italian", "Italian", "it_IT"},
        {"nl", 7, 0x0413, 8, "Dutch", "Dutch", "nl_NL"},
        {"pt-BR", 35, 0x0416, 10, "Brazilian Portuguese", "Brazilian Portuguese", "pt_BR"},
        {"pt-PT", 14, 0x0816, 23, "Portuguese", "Portuguese", "pt_PT"},
        {"pl", 16, 0x0415, 20, "Polish", "Polish", "pl_PL"},
        {"ru", 13, 0x0419, 16, "Russian", "Russian", "ru_RU"},
        {"sv", 9, 0x041d, 6, "Swedish", "Swedish", "sv_SE"},
        {"nb", 10, 0x0414, 22, "Norwegian", "Norwegian", "no_NO"},
        {"da", 8, 0x0406, 9, "Danish", "Danish", "da_DK"},
        {"fi", 11, 0x040b, 7, "Finnish", "Finnish", "fi_FI"},
        {"cs", 26, 0x0405, 11, "Czech", "Czech", "cs_CZ"},
        {"hu", 28, 0x040e, 24, "Hungarian", "Hungarian", "hu_HU"},
        {"ja", 15, 0x0411, 14, "Japanese", "Japanese", "ja_JP"},
        {"ko", 20, 0x0412, 15, "Korean", "Korean", "ko_KR"},
        {"zh-Hans", 17, 0x0804, 17, "Simplified Chinese", "Simplified Chinese", "zh_CN"},
        {"zh-Hant", 18, 0x0404, 18, "Traditional Chinese", "Traditional Chinese", "zh_TW"},
        {"th", 19, 0x041e, 21, "Thai", "Thai", "th_TH"},
    };
    return kLanguages;
}

std::vector<std::string> SupportedCodes() {
    std::vector<std::string> out;
    for (const Language& l : Languages()) out.push_back(l.code);
    return out;
}

const Language* Find(const std::string& code) {
    for (const Language& l : Languages())
        if (code == l.code) return &l;
    return nullptr;
}

RegistryLanguage RegistryFor(const std::string& code) {
    const Language* l = Find(code);
    if (!l) l = &Languages().front();
    RegistryLanguage r;
    const bool english = l->engine_id == 1;
    // English keeps the values this seed always wrote ("English US", validated by running the game).
    r.language = english ? "English US" : l->locale_string;
    r.locale = l->locale_string;
    r.index = l->installer_index;
    r.name = l->name;
    r.base_name = english ? "English U.S." : l->locale_string;  // the real base key: LanguageName="es_ES"
    r.lcid = l->lcid;
    return r;
}

}  // namespace sims2

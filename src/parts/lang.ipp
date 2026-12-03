// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): the drawn page in the
// game's own language (mod interface 1.35 and newer says which: game_language), English, French, German,
// Spanish or Italian, as the PAL disc has them. The page's words are looked up by their English
// (tr, trf: "{0}" and on filled in); the game's own words for its things, as its own text has them
// on the PAL disc (its weapons, gadgets, Quick Select, the camera's options), and its address to the
// player (tu, du, tú, tu). The other games by the names they had there (Ratchet: Gladiator, Ratchet &
// Clank 3). The text pages (older OpenRAC) stay English.

enum class Lang : std::uint8_t { En, Fr, De, Es, It };
Lang g_lang = Lang::En;  // the drawn page's while it is drawn (LangScope), else English

struct Words {
    const char* en;
    const char* fr;
    const char* de;
    const char* es;
    const char* it;
};

#include "lang_words.ipp"

const Words* words_for(const std::string& en) {
    static const std::unordered_map<std::string, const Words*> table = [] {
        std::unordered_map<std::string, const Words*> m;
        for (const Words& w : kWords) m.emplace(w.en, &w);
        return m;
    }();
    const auto it = table.find(en);
    return it == table.end() ? nullptr : it->second;
}

// English on the PAL disc: the other games by the names they had in Europe, as its players know
// them (Ratchet: Gladiator; Ratchet & Clank 3, written as the game writes its own title, the font
// having no ampersand), and this one as the PAL disc calls itself (Locked and Loaded).
std::string pal_english(std::string t) {
    static const std::pair<const char*, const char*> kNames[] = {
        {"Going Commando", "Locked and Loaded"}, {"Deadlocked", "Gladiator"}, {"Up Your Arsenal", "Ratchet and Clank 3"}, {"UYA", "RC 3"}};
    for (const auto& [us, eu] : kNames) {
        for (std::size_t at = t.find(us); at != std::string::npos; at = t.find(us, at + std::strlen(eu))) t.replace(at, std::strlen(us), eu);
    }
    return t;
}

// `en` in the page's language (itself when it has no translation, or in English).
std::string tr(const std::string& en) {
    if (g_lang == Lang::En) return g_pal ? pal_english(en) : en;
    const Words* w = words_for(en);
    if (w == nullptr) return en;
    const char* t = g_lang == Lang::Fr ? w->fr : g_lang == Lang::De ? w->de : g_lang == Lang::Es ? w->es : w->it;
    return t != nullptr && *t != 0 ? std::string(t) : en;
}

// `en` in the page's language, "{0}", "{1}" ... filled in with `args`.
std::string trf(const std::string& en, std::initializer_list<std::string> args) {
    std::string t = tr(en);  // (the {n} filled in after: a button's or a number's text is not renamed)
    int i = 0;
    for (const std::string& a : args) {
        const std::string slot = "{" + std::to_string(i++) + "}";
        for (std::size_t at = t.find(slot); at != std::string::npos; at = t.find(slot, at + a.size())) t.replace(at, slot.size(), a);
    }
    return t;
}

// The game's text language (mod interface 1.35 and newer), else English.
Lang game_lang(const openrac::Mod& mod) {
    const openrac_api& api = mod.api();
    if (api.api_minor < 35 || api.size < offsetof(openrac_api, game_language) + sizeof(void*) || api.game_language == nullptr) return Lang::En;
    char code[8] = {};
    if (api.game_language(code, sizeof code) <= 0) return Lang::En;
    const std::string c = code;
    return c == "fr" ? Lang::Fr : c == "de" ? Lang::De : c == "es" ? Lang::Es : c == "it" ? Lang::It : Lang::En;
}

// The drawn page's language while it is drawn.
struct LangScope {
    explicit LangScope(Lang l) { g_lang = l; }
    ~LangScope() { g_lang = Lang::En; }
};

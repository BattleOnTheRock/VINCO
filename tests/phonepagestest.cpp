// Every page of the apps on the phone that the built-in mods bring, as they are drawn, in English, German and Spanish: no text is cut
// off, what costs money asks first; what has no translation is counted. The pages come from the Lua tests of the parts of Better Life,
// which look at them in every state they bring about (tests/panels_stub.lua hands each one over: phone_audit).
// Usage: phonepagestest <source folder> [-v: all missing translations]
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "../menu/phone_check.h"

#include <cstdio>
#include <fstream>
#include <map>

#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
using namespace vhphone;
struct Seen { std::string where; Page page; };
static std::vector<Seen> g_seen;
static std::set<std::string> g_long;  // longer than the menu takes: it would be cut before it is translated

static std::string field(lua_State* L, int t, const char* k, size_t most, const std::string& where) {
    lua_getfield(L, t, k);
    size_t n = 0;
    const char* s = lua_isstring(L, -1) ? lua_tolstring(L, -1, &n) : nullptr;
    std::string out = s ? std::string(s, n) : "";
    lua_pop(L, 1);
    if (out.size() > most) g_long.insert(where + ": " + k + " has " + std::to_string(out.size()) + " of " + std::to_string(most) + " characters: " + out);
    return out;
}
static int audit(lua_State* L) {  // phone_audit(app, path, page); the limits are those of menu/lua/api_panels.cpp
    Seen s;
    s.where = std::string(luaL_checkstring(L, 1)) + " /" + luaL_optstring(L, 2, "");
    luaL_checktype(L, 3, LUA_TTABLE);
    s.page.title = field(L, 3, "title", 40, s.where);
    static const char* const kKinds[] = {"row", "head", "section", "text", "button", "step", "bar", "chart", "card", "photo", "input", "switch", "choice", "notice"};
    static const std::map<std::string, int> kTones = {{"good", vhnote::T_GOOD}, {"warn", vhnote::T_WARN}, {"bad", vhnote::T_BAD}, {"quiet", vhnote::T_QUIET}};
    for (lua_Integer i = 1, n = luaL_len(L, 3); i <= n; ++i) {
        lua_geti(L, 3, i);
        Item it;
        const int t = lua_gettop(L);
        if (lua_type(L, t) == LUA_TSTRING) it.kind = Item::TEXT, it.text = lua_tostring(L, t);
        else {
            const std::string kind = field(L, t, "kind", 12, s.where), tone = field(L, t, "tone", 12, s.where);
            for (int k = 0; k < static_cast<int>(std::size(kKinds)); ++k) if (kind == kKinds[k]) it.kind = k;
            if (const auto f = kTones.find(tone); f != kTones.end()) it.tone = f->second;
            it.text = field(L, t, "text", it.kind == Item::TEXT ? 600 : it.kind == Item::NOTICE ? 200 : 70, s.where), it.sub = field(L, t, "sub", 90, s.where), it.right = field(L, t, "right", 40, s.where);
            it.why = field(L, t, "why", 80, s.where), it.open = field(L, t, "open", 60, s.where), it.confirm = field(L, t, "confirm", 200, s.where);
            lua_getfield(L, t, "danger"), it.danger = lua_toboolean(L, -1) != 0, lua_pop(L, 1);
            lua_getfield(L, t, "value"), it.value = static_cast<float>(lua_tonumber(L, -1)), lua_pop(L, 1);
            if (it.kind == Item::INPUT) it.typed = field(L, t, "value", 240, s.where), lua_getfield(L, t, "max"), it.letters = lua_isnumber(L, -1) ? static_cast<int>(lua_tonumber(L, -1)) : 40, lua_pop(L, 1);
            lua_getfield(L, t, "on"), it.act = lua_isfunction(L, -1) ? static_cast<int>(i) : -1, lua_pop(L, 1);
            lua_getfield(L, t, "picture");
            if (lua_type(L, -1) == LUA_TNUMBER || lua_type(L, -1) == LUA_TSTRING) it.picture = "there";  // the place it takes counts here
            lua_pop(L, 1);
            lua_getfield(L, t, "face"), it.face = lua_toboolean(L, -1) != 0, lua_pop(L, 1);
            const auto truth = [&](const char* k) { lua_getfield(L, t, k); const bool is = lua_toboolean(L, -1) != 0; return lua_pop(L, 1), is; };
            it.half = truth("half"), it.top = truth("top"), it.paper = truth("paper"), it.search = truth("search");
            if (it.kind == Item::SWITCH) it.value = truth("is") ? 1.f : 0.f;
            if (it.kind == Item::CHOICE) lua_getfield(L, t, "chosen"), it.chosen = static_cast<int>(lua_tonumber(L, -1)), lua_pop(L, 1);
            lua_getfield(L, t, "points");
            if (lua_istable(L, -1)) for (lua_Integer p = 1; p <= luaL_len(L, -1); ++p) lua_geti(L, -1, p), it.points.push_back(static_cast<float>(lua_tonumber(L, -1))), lua_pop(L, 1);
            lua_pop(L, 1);
            lua_getfield(L, t, "fields");
            if (lua_istable(L, -1))
                for (lua_Integer p = 1; p <= luaL_len(L, -1); ++p) {
                    lua_geti(L, -1, p), lua_geti(L, -1, 1), lua_geti(L, -2, 2);
                    const char* a = lua_tostring(L, -2);
                    const char* b = lua_tostring(L, -1);
                    it.fields.emplace_back(a ? a : "", b ? b : "");
                    lua_pop(L, 3);
                }
            lua_pop(L, 1);
        }
        lua_settop(L, t - 1);
        s.page.items.push_back(std::move(it));
    }
    g_seen.push_back(std::move(s));
    return 0;
}

// A page as phone_preview reads it: the title, then a line for each item with its fields between tabs.
static std::string pageLines(const Page& p) {
    static const char* const kKinds[] = {"row", "head", "section", "text", "button", "step", "bar", "chart", "card", "photo", "input", "switch", "choice", "notice"};
    static const char* const kTones[] = {"plain", "good", "warn", "bad", "quiet"};
    static const int kTone[] = {vhnote::T_PLAIN, vhnote::T_GOOD, vhnote::T_WARN, vhnote::T_BAD, vhnote::T_QUIET};
    std::string out = p.title + "\n";
    const auto clean = [](std::string s) { for (char& ch : s) if (ch == '\t' || ch == '\n' || ch == '\r') ch = ' '; return s; };
    for (const Item& i : p.items) {
        const char* tone = "plain";
        for (int k = 0; k < 5; ++k) if (kTone[k] == i.tone) tone = kTones[k];
        std::string points, fields, marks;
        for (const float v : i.points) points += (points.empty() ? "" : ",") + std::to_string(v);
        for (const auto& f : i.fields) fields += (fields.empty() ? "" : "|") + clean(f.first) + "=" + clean(f.second);
        if (i.half) marks += 'h';
        if (i.top) marks += 't';
        if (i.paper) marks += 'p';
        if (i.search) marks += 's';
        out += std::string(kKinds[i.kind]) + "\t" + tone + "\t" + clean(i.text) + "\t" + clean(i.sub) + "\t" + clean(i.right) + "\t" + (i.act >= 0 ? "1" : "0") + "\t" + (i.danger ? "1" : "0") + "\t" + std::to_string(i.value) + "\t" +
               points + "\t" + fields + "\t" + clean(i.open) + "\t" + "\t" + (i.face ? "1" : "0") + "\t" + clean(i.typed) + "\t" + marks + "\t" + std::to_string(i.chosen) + "\t" + clean(i.why) + "\n";
    }
    return out;
}
int main(int argc, char** argv) {
    if (argc < 2) return std::printf("usage: phonepagestest <source folder> [-v]\n"), 2;
    const std::string root = argv[1];
    const bool all = argc > 2 && std::string(argv[2]) == "-v";
    int bad = 0;
    // City services and all parts together are tested with the whole bundle, the others with their own folder.
    static const char* const kTests[][2] = {{"phone", ""}, {"city", ""}, {"economy", "/parts/economy"}, {"rides", "/parts/rides"}, {"backroom", "/parts/backroom"}};
    const bool own = argc > 4 && std::string(argv[2]) == "-pages";  // -pages <folder> <script>: the pages of that script instead of the tests'
    for (const auto& t : kTests) {
        if (own && &t != &kTests[0]) break;
        const std::string file = own ? argv[4] : root + "/tests/" + t[0] + "_test.lua";
        lua_State* L = luaL_newstate();
        luaL_openlibs(L);
        lua_register(L, "phone_audit", audit);
        lua_newtable(L);
        lua_pushstring(L, file.c_str()), lua_seti(L, -2, 0);
        lua_pushstring(L, (root + "/mods-builtin/scripts/better-life" + t[1]).c_str()), lua_seti(L, -2, 1);
        lua_setglobal(L, "arg");
        const size_t had = g_seen.size();
        if (luaL_dofile(L, file.c_str()) != LUA_OK) ++bad, std::printf("FAIL  %s: %s\n", file.c_str(), lua_tostring(L, -1));
        lua_close(L);
        if (g_seen.size() == had) ++bad, std::printf("FAIL  %s handed no page over\n", file.c_str());
    }

    if (argc > 3 && std::string(argv[2]) == "-pages") {  // for tools/phone_preview.cpp: every page in a file of its own, and the ends of them in another state as "~2", "~3"
        std::map<std::string, int> times;
        std::set<std::string> same;
        for (const Seen& s : g_seen) {
            const std::string text = pageLines(s.page);
            if (!same.insert(s.where + text).second) continue;
            std::string name = s.where;
            for (char& ch : name) if (strchr("/:|#*?<>\"\\ ", ch)) ch = '_';
            const int n = ++times[name];
            if (n == 1) std::ofstream(std::string(argv[3]) + "/index.tsv", std::ios::binary | std::ios::app) << name << "\t" << s.where << "\n";
            std::ofstream(std::string(argv[3]) + "/" + name + (n > 1 ? "~" + std::to_string(n) : "") + ".txt", std::ios::binary) << text;
        }
        vhlang::load(root), vhlang::current() = 1;
        for (const Seen& s : g_seen) cutTexts(s.page, Style{true, 1.f, false, true});
        std::ofstream open(std::string(argv[3]) + "/german.missing", std::ios::binary);  // the texts that are not in lang/de.txt
        for (const auto& t : vhlang::detail::store().missing) open << t << "\n";
        return std::printf("%zu pages written\n", same.size()), 0;
    }
    vhlang::load(root);
    std::set<std::string> faults, cut[3], missing[3];
    for (int lang = 0; lang < 3; ++lang) {
        vhlang::current() = lang;
        vhlang::detail::store().missing.clear();
        for (const Seen& s : g_seen) {
            // These name a price and only lead to the place or the app where one pays (tests/phone_test.lua and city_test.lua press them).
            const bool leads = s.where == "city /notices" || s.where == "city-services.city /notices" || s.where == "phone.web /site:economy|mvo" || s.where == "phone.web /site:home|homes" || s.where == "home.estate /motels";
            if (lang == 0) for (const std::string& f : pageFaults(s.page)) if (!leads || f.rfind("costs money", 0) != 0) faults.insert(s.where + ": " + f);
            for (const Style& look : {Style{}, Style{true, 1.f}, Style{true, 1.3f}, Style{true, 1.f, false, true}, Style{true, 1.3f, false, true}})  // as before; the larger one, with the usual and the largest words; with tabs
                for (const std::string& t : cutTexts(s.page, look)) cut[lang].insert(s.where + (look.tabs ? " (with tabs): " : look.large ? look.text > 1.f ? " (larger, largest words): " : " (larger): " : ": ") + t);
        }
        if (lang) missing[lang] = {vhlang::detail::store().missing.begin(), vhlang::detail::store().missing.end()};
    }
    std::set<std::string> pages;
    for (const Seen& s : g_seen) pages.insert(s.where);
    if (pages.size() < 60) ++bad, std::printf("FAIL  only %zu pages were seen\n", pages.size());
    for (const auto& f : faults) ++bad, std::printf("FAIL  %s\n", f.c_str());
    for (const auto& f : g_long) ++bad, std::printf("FAIL  too long: %s\n", f.c_str());
    for (int lang = 0; lang < 3; ++lang) for (const auto& c : cut[lang]) ++bad, std::printf("FAIL  cut off (%s) %s\n", vhlang::kCode[lang], c.c_str());
    for (int lang = 1; lang < 3; ++lang) {
        std::printf("%s: %zu texts without a translation\n", vhlang::kCode[lang], missing[lang].size());
        if (all) for (const auto& m : missing[lang]) std::printf("  %s\n", m.c_str());
    }
    std::printf("%zu pages looked at %zu times, %d faults\n", pages.size(), g_seen.size(), bad);
    return bad != 0;
}

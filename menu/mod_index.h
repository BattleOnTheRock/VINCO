// The mod library's index (2026-12-22): what the menu knows about each Lua mod, put into one shape that the library
// (menu/mod_library.inc) lists, searches, filters and exports.
//
// Nothing in here touches the game, Windows or a file: the menu hands in what the Lua host and the mod folders say
// (a Source), and gets Entries back. tests/modindextest.cpp runs every function of it without the game.
//
// Where the texts come from, in this order:
//   one line about the mod   manifest.ini "summary", else the launch assistant's text for a built-in mod
//                            (launch_ui.h), else the first sentence of its guide.txt
//   category                 manifest.ini "category" when it names one of ours, else our table of the built-in mods
//   maturity                 manifest.ini "status" (confirmed, testing, experimental); every mod is "testing" until
//                            it says otherwise, so the list only marks what differs
//   needs                    manifest.ini "needs", and the permission "spawn" while experimental spawning is off
// The manifest stays an .ini: the four keys are optional, a mod without them is listed as well as before.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "launch_ui.h"
#include "text_core.h"

namespace vhmods {

// ---------------------------------------------------------------------------------------------------- text helpers
#include "forward/L-F.text.inc"
// The first sentence: up to the first ". ", "! " or "? " (or the end), at most MOST characters.
inline std::string firstSentence(const std::string& text, size_t most = 150) {
    std::string s = trim(text);
    for (size_t i = 0; i + 1 < s.size(); ++i)
        if ((s[i] == '.' || s[i] == '!' || s[i] == '?') && s[i + 1] == ' ') {
            s = s.substr(0, i + 1);
            break;
        }
    if (s.size() > most) {
        size_t cut = most;
        while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;  // never inside a character
        s = trim(s.substr(0, cut)) + "...";
    }
    return s;
}
// guide.txt: "title: ..." names it, "#" starts a note, a step may start with "do <what>:"; *bold* marks and {key}
// names are for the card in the game. The first step's first sentence says what the mod is.
inline std::string guideSummary(const std::string& guide) {
    for (const std::string& raw : lines(guide)) {
        std::string line = trim(raw);
        if (line.empty() || line[0] == '#' || lower(line).rfind("title:", 0) == 0) continue;
        if (lower(line).rfind("do ", 0) == 0) {
            const size_t colon = line.find(':');
            if (colon != std::string::npos) line = trim(line.substr(colon + 1));
        }
        std::string plain;
        for (char c : line)
            if (c != '*') plain += c;
        return firstSentence(plain);
    }
    return {};
}
// A text that may hold a file path of this computer (a Lua error names its file): everything in front of "scripts"
// goes, or all folders when there is no "scripts" in it. The library's export and report use it.
inline std::string scrubPaths(const std::string& text) {
    std::string out;
    size_t i = 0;
    while (i < text.size()) {
        const bool drive = i + 2 < text.size() && ((text[i] >= 'A' && text[i] <= 'Z') || (text[i] >= 'a' && text[i] <= 'z')) &&
                           text[i + 1] == ':' && (text[i + 2] == '\\' || text[i + 2] == '/') &&
                           (i == 0 || !((text[i - 1] >= 'A' && text[i - 1] <= 'Z') || (text[i - 1] >= 'a' && text[i - 1] <= 'z')));
        if (!drive) {
            out += text[i++];
            continue;
        }
        size_t end = i + 3;  // the path ends at a quote, a line end, or ":" that is not followed by a slash
        while (end < text.size() && text[end] != '"' && text[end] != '\'' && text[end] != '\n' && text[end] != '\r' &&
               text[end] != '<' && text[end] != '>' && text[end] != '|' && text[end] != '*' && text[end] != '?' &&
               text[end] != ':')
            ++end;
        std::string path = text.substr(i, end - i);
        // A path ends with its file name: cut what follows the last name that has a dot, when words follow it.
        const size_t dot = path.rfind('.');
        if (dot != std::string::npos) {
            size_t stop = dot + 1;
            while (stop < path.size() && path[stop] != ' ' && path[stop] != '\\' && path[stop] != '/') ++stop;
            if (stop < path.size() && path.find_first_of("\\/", stop) == std::string::npos) {
                end = i + stop;
                path = path.substr(0, stop);
            }
        }
        const std::string low = lower(path);
        size_t keep = low.rfind("scripts");
        if (keep == std::string::npos || (keep > 0 && low[keep - 1] != '\\' && low[keep - 1] != '/')) {
            keep = path.find_last_of("\\/");
            keep = keep == std::string::npos ? 0 : keep + 1;
        }
        out += path.substr(keep);
        i = end;
    }
    return out;
}

// ---------------------------------------------------------------------------------------------------- categories
// What a mod is about. The first six are the built-in mods' groups (MODS > Built-in has shown them since 2026-12-21);
// "Displays" holds the parts of a bundle that only show something.
struct Category { const char* name; const char* folders; };
inline const Category kCategories[] = {
    {"Bundles", " better-life "},
    {"Life", " pet partner my-boat my-plane match-day "},
    {"Driving", " speed-records street-race train-driver "},
    {"Jobs", " courier taxi police-duty bounty city-jobs city-careers collector crew air-service harbour big-jobs "},
    {"World", " come-back chaos cases arena doors city-hack hit-reactions outbreak riddles firefights "},
    {"Displays", " "},
    {"Tools", " photo-mode film sandbox-guns probe "},
    {"More", " "},          // a built-in mod newer than this table
    {"From others", " "},
};
constexpr int kCategoryCount = static_cast<int>(sizeof kCategories / sizeof kCategories[0]);
inline int categoryIndex(const std::string& name) {
    const std::string want = lower(trim(name));
    for (int i = 0; i < kCategoryCount; ++i)
        if (want == lower(kCategories[i].name)) return i;
    return -1;
}
inline std::string categoryOf(const std::string& folder, const std::string& manifestCategory, bool builtIn) {
    if (const int i = categoryIndex(manifestCategory); i >= 0) return kCategories[i].name;
    const std::string key = " " + folder + " ";
    for (const Category& c : kCategories)
        if (std::strstr(c.folders, key.c_str())) return c.name;
    return builtIn ? "More" : "From others";
}
// A bundle's area as the category of its parts in the list of single mods.
inline std::string categoryOfArea(const std::string& area) {
    const std::string a = lower(area);
    if (a.find("life") != std::string::npos) return "Life";
    if (a.find("city") != std::string::npos || a.find("world") != std::string::npos) return "World";
    if (a.find("driv") != std::string::npos) return "Driving";
    if (a.find("screen") != std::string::npos || a.find("display") != std::string::npos) return "Displays";
    if (a.find("tester") != std::string::npos || a.find("tool") != std::string::npos) return "Tools";
    return "More";
}

// ---------------------------------------------------------------------------------------------------- entries
// What the menu hands in for one mod.
struct Source {
    std::string folder, name, version, author, error;
    std::string manifest;  // manifest.ini as it is
    std::string guide;     // guide.txt as it is ("" none)
    bool on = false, switchedOff = false, offByDefault = false, permsDeclared = false;
    std::vector<std::string> perms;
    bool outside = false;     // the player is asked what it may do (mod_grants.h)
    bool waits = false;       // it is wanted and starts by itself later; `error` says what it waits for
    bool asks = false;        // for an answer, or it wants more than before
};
struct Entry {
    std::string key;       // the folder; "host/part name" for a part of a bundle
    std::string folder, name, version, author, summary, category, error;
    std::vector<std::string> how;    // how it works, up to three lines (built-in mods)
    std::string maturity = "testing";
    std::vector<std::string> perms;
    std::vector<std::string> needs;  // what it asks for, in words
    bool switchedOff = false;        // the choice; a mod that is not switched off may still not run: an error, or a file that is held
    bool builtIn = false, on = false, failed = false, favourite = false, hasGuide = false, permsDeclared = false;
    bool needsLabs = false;          // it brings people or cars, and experimental spawning is off
    bool bundle = false;
    bool outside = false, waits = false, asks = false;  // as in Source
    int parts = 0, partsOn = 0;      // a bundle's
    bool part = false;               // a part of a bundle, in the list of single mods
    std::string host, hostName;      // a part's bundle: folder and name
    int item = -1;                   // a part: its switch on the bundle's first page (-1: the bundle is off)
};

inline bool builtInMod(const Source& s) { return s.offByDefault || s.author.rfind("VINC", 0) == 0; }

inline Entry makeEntry(const Source& s, bool labsSpawn) {
    Entry e;
    const auto manifest = parseManifest(s.manifest);
    const auto get = [&](const char* key) {
        const auto it = manifest.find(key);
        return it == manifest.end() ? std::string() : it->second;
    };
    e.key = e.folder = s.folder;
    e.name = s.name.empty() ? s.folder : s.name;
    e.version = s.version, e.author = s.author;
    e.builtIn = builtInMod(s);
    e.on = s.on, e.switchedOff = s.switchedOff;
    e.outside = s.outside, e.asks = s.asks && !s.switchedOff;
    e.waits = s.waits && !s.on && !s.switchedOff;
    e.failed = !s.on && !s.switchedOff && !s.error.empty() && !e.waits;
    e.error = e.failed || e.waits ? s.error : std::string();
    e.hasGuide = !trim(s.guide).empty();
    e.perms = s.perms, e.permsDeclared = s.permsDeclared;
    e.category = categoryOf(s.folder, get("category"), e.builtIn);
    e.summary = firstSentence(get("summary"), 180);
    const vhlaunchui::ModText* text = e.builtIn ? vhlaunchui::modText(s.folder) : nullptr;
    if (e.summary.empty() && text) e.summary = text->sum;
    if (e.summary.empty()) e.summary = guideSummary(s.guide);
    if (text)
        for (const char* line : text->how)
            if (line && *line) e.how.push_back(line);
    const std::string status = lower(get("status"));
    if (status == "confirmed" || status == "experimental") e.maturity = status;
    for (const std::string& need : splitList(get("needs"))) {
        const std::string n = lower(need);
        if (n == "labs-spawn" || n == "spawn" || n == "labs") {
            if (!labsSpawn) e.needsLabs = true;
        } else e.needs.push_back(need);
    }
    if (!labsSpawn && s.permsDeclared && std::find(s.perms.begin(), s.perms.end(), "spawn") != s.perms.end()) e.needsLabs = true;
    if (e.needsLabs) e.needs.insert(e.needs.begin(), "SETTINGS > Labs > Enable experimental library spawning (it brings people or cars)");
    return e;
}

// The one mark a row carries. Every mod is in testing, so that is said once above the list and not on every row.
enum Mark { M_NONE, M_ERROR, M_ASKS, M_WAITS, M_NEEDS_LABS, M_BUNDLE, M_CONFIRMED, M_EXPERIMENTAL };
inline Mark markOf(const Entry& e) {
    if (e.failed) return M_ERROR;
    if (e.asks) return M_ASKS;
    if (e.waits) return M_WAITS;
    if (e.bundle) return M_BUNDLE;  // what a bundle needs is said in its details: only some of its parts need it
    if (e.needsLabs) return M_NEEDS_LABS;
    if (e.maturity == "confirmed") return M_CONFIRMED;
    if (e.maturity == "experimental") return M_EXPERIMENTAL;
    return M_NONE;
}
inline const char* markText(Mark m) {
    switch (m) {
        case M_ERROR: return "Error";
        case M_ASKS: return "Asks you";
        case M_WAITS: return "Waits";
        case M_NEEDS_LABS: return "Needs Labs";
        case M_BUNDLE: return "Bundle";
        case M_CONFIRMED: return "Confirmed";
        case M_EXPERIMENTAL: return "Experimental";
        default: return "";
    }
}
// Two letters for the row's tile: the first letters of the first two words ("Taxi fares" -> TF, "Chaos" -> CH).
inline std::string letters(const std::string& name) {
    std::string out;
    bool start = true;
    for (unsigned char c : name) {
        const bool alnum = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (alnum && start && out.size() < 2) out += static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
        start = !alnum;
    }
    if (out.size() == 1)
        for (size_t i = 1; i < name.size() && out.size() < 2; ++i) {
            const unsigned char c = static_cast<unsigned char>(name[i]);
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) out += static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
        }
    return out.empty() ? "?" : out;
}

// ---------------------------------------------------------------------------------------------------- search, filter
enum View { V_ALL, V_ON, V_FAVOURITES, V_PROBLEMS, V_OFF, kViewCount };
enum Origin { O_ANY, O_BUILT_IN, O_OTHERS, kOriginCount };
inline bool matches(const Entry& e, const std::string& query) {
    if (query.empty()) return true;
    const std::string hay = textcore::searchable(e.name + "\n" + e.summary + "\n" + e.category + "\n" + e.folder + "\n" + e.author + "\n" +
                                  e.hostName + "\n" + markText(markOf(e)));
    for (const std::string& word : splitList(textcore::lowerLetters(query), ' '))
        if (hay.find(word) == std::string::npos) return false;
    return true;
}
// A problem: it failed, or it runs but cannot do what it is for. A bundle that needs Labs is none: most of it works.
inline bool problem(const Entry& e) { return e.failed || e.waits || e.asks || (e.needsLabs && e.on && !e.bundle); }
inline bool inView(const Entry& e, int view) {
    switch (view) {
        case V_ON: return e.on;
        case V_FAVOURITES: return e.favourite;
        case V_PROBLEMS: return problem(e);
        case V_OFF: return !e.on && !e.waits && !e.failed;
        default: return true;
    }
}
inline bool inOrigin(const Entry& e, int origin) {
    return origin == O_ANY || (origin == O_BUILT_IN) == e.builtIn;
}
// The rows to show, in order: bundles first, then by category as kCategories has them, then by name.
// CATEGORY "" is every category.
inline std::vector<int> filter(const std::vector<Entry>& all, int view, int origin, const std::string& category,
                               const std::string& query) {
    std::vector<int> out;
    for (size_t i = 0; i < all.size(); ++i) {
        const Entry& e = all[i];
        if (!inView(e, view) || !inOrigin(e, origin) || !matches(e, query)) continue;
        if (!category.empty() && e.category != category) continue;
        out.push_back(static_cast<int>(i));
    }
    std::stable_sort(out.begin(), out.end(), [&](int a, int b) {
        const Entry &x = all[static_cast<size_t>(a)], &y = all[static_cast<size_t>(b)];
        if (x.bundle != y.bundle) return x.bundle;
        const int cx = categoryIndex(x.category), cy = categoryIndex(y.category);
        if (cx != cy) return cx < cy;
        return lower(x.name) < lower(y.name);
    });
    return out;
}
// The order the player chose for the list: by category as above, by name, the ones that run first, favourites first.
enum Sort { BY_CATEGORY, BY_NAME, BY_RUNNING, BY_FAVOURITE, kSortCount };
inline void sorted(const std::vector<Entry>& all, int by, std::vector<int>& rows) {
    if (by == BY_CATEGORY) return;
    std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) {
        const Entry &x = all[static_cast<size_t>(a)], &y = all[static_cast<size_t>(b)];
        if (by == BY_RUNNING) return x.on && !y.on;
        if (by == BY_FAVOURITE) return x.favourite && !y.favourite;
        return lower(x.name) < lower(y.name);
    });
}
inline int countIn(const std::vector<Entry>& all, int view) {
    int n = 0;
    for (const Entry& e : all) n += inView(e, view);
    return n;
}

// ---------------------------------------------------------------------------------------------------- pages, bundles
// A row of a mod's page as the Lua host has it (kinds as lh::Item::Kind counts them).
enum RowKind { R_ACTION, R_TOGGLE, R_CHOICE, R_LINK, R_INFO, R_SECTION, R_SLIDER, R_STATUS, R_KEY };
struct Row {
    int kind = R_INFO;
    std::string label, help;
    int link = -1;    // R_LINK: the page it opens
    bool on = false;  // R_TOGGLE
    bool part = false;  // R_TOGGLE: the mod says itself that this is the switch of a part (vh.bundle)
};
// The rows of a page under their section headings. The first group has no heading when rows come before one.
struct Group {
    std::string title;
    int header = -1;         // the section's row, -1 none
    std::vector<int> rows;   // the rows under it
    bool quiet = false;      // for testers, advanced, in testing: folded until asked for
};
inline bool quietTitle(const std::string& title) {
    const std::string t = lower(title);
    for (const char* word : {"in testing", "advanced", "tester", "expert", "debug", "experimental", "for research"})
        if (t.find(word) != std::string::npos) return true;
    return false;
}
inline std::vector<Group> groupsOf(const std::vector<Row>& rows) {
    std::vector<Group> out;
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].kind == R_SECTION) {
            Group g;
            g.title = rows[i].label, g.header = static_cast<int>(i), g.quiet = quietTitle(rows[i].label);
            out.push_back(std::move(g));
            continue;
        }
        if (out.empty()) out.push_back({});
        out.back().rows.push_back(static_cast<int>(i));
    }
    return out;
}
// A sum over what the sections of a page are made of (groupsOf, settingsLink): the kinds of its rows and their labels, in their order.
// Whoever keeps the sections of a page looks at this sum to see whether they still hold; a help text or a switch that changed does
// not change it. The sum is made without copying a row.
struct ShapeSum {
    uint64_t value = 14695981039346656037ull;
    void row(int kind, std::string_view label) {
        const auto take = [this](unsigned char c) { value = (value ^ c) * 1099511628211ull; };
        take(static_cast<unsigned char>(kind)), take(static_cast<unsigned char>(label.size())), take(static_cast<unsigned char>(label.size() >> 8));
        for (const char c : label) take(static_cast<unsigned char>(c));
    }
};
// A bundle: a mod whose first page is a list of parts by area. A part is a switch, followed by the links to its own
// pages ("Settings: ..."); an area is a section that holds nothing but parts. The other sections of the page (what
// is going on, the displays' size, a quick start) stay sections of their own.
struct Part {
    std::string name, about, area;
    std::string id;           // its folder, where the main.lua was read (parseBundleLua)
    int item = -1;            // its switch
    bool on = false;
    std::vector<int> links;   // the rows that open its pages
    std::vector<int> pages;   // those pages
};
struct Area {
    std::string name;
    std::vector<int> parts;   // index into Bundle::parts
};
struct Bundle {
    std::vector<Area> areas;
    std::vector<Part> parts;
    std::vector<Group> general;  // the first page's other sections
    bool said = false;           // by the mod itself, with vh.bundle: then a single part is enough
    bool any() const { return parts.size() >= (said ? 1u : 4u) && !areas.empty(); }
    int partsOn() const {
        int n = 0;
        for (const Part& p : parts) n += p.on;
        return n;
    }
};
inline bool settingsLink(const Row& r) { return r.kind == R_LINK && r.label.rfind("Settings: ", 0) == 0; }
inline Bundle bundleOf(const std::vector<Row>& rows) {
    Bundle b;
    b.said = std::any_of(rows.begin(), rows.end(), [](const Row& r) { return r.part; });
    for (const Group& g : groupsOf(rows)) {
        int toggles = 0, other = 0, parts = 0;
        for (int i : g.rows) {
            const Row& r = rows[static_cast<size_t>(i)];
            if (r.kind == R_TOGGLE) ++toggles, parts += r.part;
            else if (!settingsLink(r)) ++other;
        }
        if (g.header < 0 || other > 0 || (b.said ? !parts || parts != toggles : toggles < 2)) {
            if (!g.rows.empty()) b.general.push_back(g);
            continue;
        }
        Area area;
        area.name = g.title;
        for (int i : g.rows) {
            const Row& r = rows[static_cast<size_t>(i)];
            if (r.kind == R_TOGGLE) {
                Part p;
                p.name = r.label, p.about = r.help, p.area = g.title, p.item = i, p.on = r.on;
                area.parts.push_back(static_cast<int>(b.parts.size()));
                b.parts.push_back(std::move(p));
            } else if (!b.parts.empty() && !area.parts.empty()) {
                b.parts.back().links.push_back(i);
                b.parts.back().pages.push_back(r.link);
            }
        }
        b.areas.push_back(std::move(area));
    }
    if (!b.any()) {  // not a bundle: its page is a page like any other
        b.areas.clear(), b.parts.clear();
        b.general = groupsOf(rows);
    }
    return b;
}
// A bundle that is switched off has no page to read. Its main.lua lists the parts in a table, an area or a part a
// line:   {area = "Your life"},   {id = "needs", name = "Needs", ..., about = "..."},   - enough to show what is in it.
inline std::string luaStringAfter(const std::string& line, const std::string& key) {
    size_t at = line.find(key + " = \"");
    while (at != std::string::npos && at > 0 && (std::isalnum(static_cast<unsigned char>(line[at - 1])) || line[at - 1] == '_'))
        at = line.find(key + " = \"", at + 1);  // "id" is not the end of "grid"
    if (at == std::string::npos) return {};
    std::string out;
    for (size_t i = at + key.size() + 4; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size()) { out += line[++i]; continue; }
        if (line[i] == '"') return out;
        out += line[i];
    }
    return {};
}
inline Bundle parseBundleLua(const std::string& mainLua) {
    Bundle b;
    size_t start = mainLua.find("local PARTS = {");
    if (start == std::string::npos) start = mainLua.find("vh.bundle"), b.said = start != std::string::npos;
    if (start == std::string::npos) return b;
    size_t end = mainLua.find("\n}", start);
    if (end == std::string::npos) end = mainLua.size();
    std::string list = mainLua.substr(start, end - start), area = b.said ? "Parts" : "";
    if (b.said)  // several entries may stand in one line there
        for (size_t at = list.find("{id"); at != std::string::npos; at = list.find("{id", at + 2)) list.insert(at, "\n");
    for (const std::string& line : lines(list)) {
        const std::string id = luaStringAfter(line, "id"), name = luaStringAfter(line, "name");
        if (id.empty()) {
            const std::string a = luaStringAfter(line, "area");
            if (!a.empty() && name.empty()) {
                area = a;
                b.areas.push_back({a, {}});
                continue;
            }
        }
        if (!id.empty() && !name.empty()) {
            Part p;
            p.name = name, p.id = id, p.area = area, p.about = luaStringAfter(line, "about");
            if (b.areas.empty()) b.areas.push_back({area, {}});
            b.areas.back().parts.push_back(static_cast<int>(b.parts.size()));
            b.parts.push_back(std::move(p));
        } else if (!b.parts.empty() && b.parts.back().about.empty()) {
            const std::string about = luaStringAfter(line, "about");
            if (!about.empty()) b.parts.back().about = about;
        }
    }
    // As on the running mod's page (bundleOf): a section is an area when it holds at least two parts. A single part
    // under its own heading (a tester's switch) is a row of the bundle's page, not a part of the list.
    Bundle kept;
    kept.said = b.said;
    for (const Area& a : b.areas) {
        if (a.parts.size() < (b.said ? 1u : 2u)) continue;
        Area keep{a.name, {}};
        for (int p : a.parts) {
            keep.parts.push_back(static_cast<int>(kept.parts.size()));
            kept.parts.push_back(b.parts[static_cast<size_t>(p)]);
        }
        kept.areas.push_back(std::move(keep));
    }
    if (!kept.any()) kept = {};
    return kept;
}
// The parts of a bundle as rows of the list of single mods.
inline std::vector<Entry> partEntries(const Entry& host, const Bundle& b) {
    std::vector<Entry> out;
    for (const Part& p : b.parts) {
        Entry e;
        e.key = host.folder + "/" + p.name;
        e.folder = host.folder, e.host = host.folder, e.hostName = host.name;
        e.name = p.name, e.summary = firstSentence(p.about, 180);
        e.version = host.version, e.author = host.author;
        e.category = categoryOfArea(p.area);
        e.builtIn = host.builtIn, e.part = true;
        e.on = host.on && p.on;
        e.item = host.on ? p.item : -1;
        out.push_back(std::move(e));
    }
    return out;
}

// ---------------------------------------------------------------------------------------------------- the user's file
// VINCO_ModLibrary.ini: what the library keeps. One "key=value" a line; favourites, folds and sets repeat.
//   single=1                 the list shows every part of a bundle as a row of its own
//   favourite=<entry key>
//   fold=<mod folder>|<section>|<0 open, 1 closed>     a section the user opened or closed
//   set=<name>|<folder>:on,<folder>:off,...            a saved set of switched-on mods
struct SavedSet {
    std::string name;
    std::map<std::string, bool> mods;
};
struct Library {
    bool single = false;
    bool onlyStops = false;              // the question before a switch only when something stops, not when something gets less
    bool classic = false, grid = false;  // the page as it was before 2026-12-30; the mods as cards
    int sort = BY_CATEGORY;
    std::set<std::string> favourites;
    std::map<std::string, bool> folds;  // "folder|section" -> closed
    std::vector<SavedSet> sets;
};
constexpr size_t kMaxSets = 6;
// A set's name as it may stand in this file: its marks and line ends become blanks. Without a name the entry would not be read back.
inline std::string cleanName(const std::string& typed) {
    std::string name = textcore::cleanText(typed, 120, "|=,");
    return name.empty() ? "Set" : name;
}
inline Library parseLibrary(const std::string& text) {
    Library lib;
    for (const std::string& raw : lines(text)) {
        const std::string line = trim(raw);
        const size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "single") lib.single = value == "1";
        else if (key == "classic") lib.classic = value == "1";
        else if (key == "cards") lib.grid = value == "1";
        else if (key == "askonlystops") lib.onlyStops = value == "1";
        else if (key == "sort") lib.sort = value.size() == 1 && value[0] >= '0' && value[0] < '0' + kSortCount ? value[0] - '0' : 0;
        else if (key == "favourite" && !value.empty()) lib.favourites.insert(value);
        else if (key == "fold") {
            const size_t bar = value.rfind('|');
            if (bar != std::string::npos && bar > 0) lib.folds[value.substr(0, bar)] = value.substr(bar + 1) == "1";
        } else if (key == "set" && lib.sets.size() < kMaxSets) {
            const size_t bar = value.find('|');
            if (bar == std::string::npos || bar == 0) continue;
            SavedSet set;
            set.name = value.substr(0, bar);
            // The name of a folder may have a comma in it, never a colon: an entry goes up to its colon, its state up to the next comma.
            // Cut at every comma, such a mod fell out of the set without a word.
            const std::string list = value.substr(bar + 1);
            for (size_t from = 0; from < list.size();) {
                const size_t colon = list.find(':', from);
                if (colon == std::string::npos) break;
                const size_t end = std::min(list.find(',', colon), list.size());
                std::string folder = list.substr(from, colon - from);
                folder.erase(0, folder.find_first_not_of(", \t"));  // an entry before it that was broken, or a blank behind the comma
                folder = trim(folder);
                const std::string state = trim(list.substr(colon + 1, end - colon - 1));
                if (!folder.empty() && (state == "on" || state == "off")) set.mods[folder] = state == "on";
                from = end + 1;
            }
            lib.sets.push_back(std::move(set));
        }
    }
    return lib;
}
inline std::string writeLibrary(const Library& lib) {
    std::string out = "# VINCO mod library: favourites, folded sections and saved sets (MODS > Library)\n";
    out += std::string("single=") + (lib.single ? "1" : "0") + "\n";
    if (lib.classic) out += "classic=1\n";
    if (lib.grid) out += "cards=1\n";
    if (lib.onlyStops) out += "askonlystops=1\n";
    if (lib.sort) out += "sort=" + std::to_string(lib.sort) + "\n";
    for (const std::string& f : lib.favourites) out += "favourite=" + f + "\n";
    for (const auto& [key, closed] : lib.folds) out += "fold=" + key + "|" + (closed ? "1" : "0") + "\n";
    for (const SavedSet& set : lib.sets) {
        out += "set=" + cleanName(set.name) + "|";
        bool first = true;
        for (const auto& [folder, on] : set.mods) {
            out += (first ? "" : ",") + folder + ":" + (on ? "on" : "off");
            first = false;
        }
        out += "\n";
    }
    return out;
}

// ---------------------------------------------------------------------------------------------------- sets
// A set says which mods run. The launch assistant's kinds of game (launch_ui.h) are the ready-made ones: they
// name built-in mods only, so a mod of somebody else is left as it is.
struct ModSet {
    std::string name, about;
    std::map<std::string, bool> mods;
    bool readyMade = false;
};
inline std::vector<ModSet> readyMadeSets(const std::vector<Entry>& all) {
    std::vector<ModSet> out;
    int index = 0;
    for (const vhlaunchui::Profile& p : vhlaunchui::kProfiles) {
        ModSet set;
        set.name = p.name, set.about = p.desc, set.readyMade = true;
        for (const Entry& e : all)
            if (e.builtIn && !e.part) set.mods[e.folder] = vhlaunchui::inProfile(index, e.folder);
        out.push_back(std::move(set));
        ++index;
    }
    return out;
}
// Does a set have to switch a mod? What does not run is not off for that: a mod that waits for a file another program holds starts as
// soon as it is free, and one that an error has stopped starts with the next game. Only its choice keeps it off.
inline bool setSwitches(bool want, bool runs, bool switchedOff) { return want ? !runs || switchedOff : !switchedOff; }
// The mods as they are switched now, for a set of the player's own. By the choice as well, or using the set would switch off for good
// what only waited or failed when it was saved.
inline std::map<std::string, bool> setOfNow(const std::vector<Entry>& all) {
    std::map<std::string, bool> mods;
    for (const Entry& e : all)
        if (!e.part) mods[e.folder] = !e.switchedOff;
    return mods;
}
struct Change {
    std::string folder, name;
    bool on = false;
};
// What applying SET would switch: only mods that are there and differ.
inline std::vector<Change> changesOf(const std::map<std::string, bool>& set, const std::vector<Entry>& all) {
    std::vector<Change> out;
    for (const Entry& e : all) {
        if (e.part) continue;
        const auto it = set.find(e.folder);
        if (it != set.end() && setSwitches(it->second, e.on, e.switchedOff)) out.push_back({e.folder, e.name, it->second});
    }
    return out;
}
inline std::string changeSummary(const std::vector<Change>& changes) {
    std::string on, off;
    for (const Change& c : changes) (c.on ? on : off) += std::string((c.on ? on : off).empty() ? "" : ", ") + c.name;
    if (on.empty() && off.empty()) return "Nothing changes: these mods are already set like this.";
    std::string out;
    if (!on.empty()) out += "Switches on: " + on + ".";
    if (!off.empty()) out += std::string(out.empty() ? "" : " ") + "Switches off: " + off + ".";
    return out;
}

// ---------------------------------------------------------------------------------------------------- keys
struct KeyUse {
    std::string mod, label;
    int vk = 0;
    int with = -1;  // Ctrl, Alt, Shift that must be held with it and no others (a key for a row of the menu); -1: it runs whatever else is held
};
// Every pair of rows that have the same key. Two that each want their own Ctrl, Alt or Shift never run together.
inline std::vector<std::pair<KeyUse, KeyUse>> keyClashes(const std::vector<KeyUse>& keys) {
    std::vector<std::pair<KeyUse, KeyUse>> out;
    for (size_t a = 0; a < keys.size(); ++a)
        for (size_t b = a + 1; b < keys.size(); ++b)
            if (keys[a].vk && keys[a].vk == keys[b].vk && (keys[a].with < 0 || keys[b].with < 0 || keys[a].with == keys[b].with)) out.push_back({keys[a], keys[b]});
    return out;
}
// Who else runs on this key whatever is held with it, "Taxi > Ask for a fare, Pet > Call", for the one who is about to give the key
// a second job. Empty: nobody.
inline std::string usesOn(const std::vector<KeyUse>& keys, int vk, size_t most = 3) {
    std::string out;
    size_t count = 0;
    for (const KeyUse& use : keys) {
        if (!vk || use.vk != vk || use.with >= 0) continue;
        if (++count <= most) out += (out.empty() ? "" : ", ") + use.mod + " > " + use.label;
    }
    return count > most ? out + ", ..." : out;
}

// ---------------------------------------------------------------------------------------------------- export
// VINCO_Mods.json: the list for other tools. No path of this computer is in it.
inline std::string exportJson(const std::vector<Entry>& all, const std::string& menuVersion) {
    std::string out = "{\n  \"generated_by\": " + jsonString("VINCO " + menuVersion) + ",\n  \"mods\": [";
    bool first = true;
    for (const Entry& e : all) {
        if (e.part) continue;
        out += first ? "\n" : ",\n";
        first = false;
        out += "    {\"id\": " + jsonString(e.folder) + ", \"name\": " + jsonString(e.name) + ", \"version\": " + jsonString(e.version) +
               ", \"author\": " + jsonString(e.author) + ",\n     \"origin\": " + jsonString(e.builtIn ? "built-in" : "other") +
               ", \"category\": " + jsonString(e.category) + ", \"state\": " + jsonString(e.failed ? "error" : e.waits ? "waits" : e.on ? "on" : "off") +
               ", \"maturity\": " + jsonString(e.maturity) + ", \"bundle\": " + (e.bundle ? "true" : "false") +
               ", \"favourite\": " + (e.favourite ? "true" : "false") + ",\n     \"summary\": " + jsonString(e.summary);
        if (e.failed || e.waits) out += ",\n     \"error\": " + jsonString(scrubPaths(e.error));
        out += ",\n     \"permissions\": [";
        for (size_t i = 0; i < e.perms.size(); ++i) out += (i ? ", " : "") + jsonString(e.perms[i]);
        out += "], \"needs\": [";
        for (size_t i = 0; i < e.needs.size(); ++i) out += (i ? ", " : "") + jsonString(e.needs[i]);
        out += "]";
        bool anyPart = false;
        for (const Entry& p : all) {
            if (!p.part || p.host != e.folder) continue;
            out += anyPart ? ", " : ",\n     \"parts\": [";
            anyPart = true;
            out += "{\"name\": " + jsonString(p.name) + ", \"category\": " + jsonString(p.category) + ", \"on\": " + (p.on ? "true" : "false") + "}";
        }
        if (anyPart) out += "]";
        out += "}";
    }
    return out + "\n  ]\n}\n";
}

}  // namespace vhmods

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
    {"Life", " pet partner "},
    {"Driving", " speed-records train-driver "},
    {"Jobs", " courier taxi police-duty bounty city-jobs collector crew air-service harbour big-jobs "},
    {"World", " come-back chaos cases arena "},
    {"Displays", " "},
    {"Tools", " photo-mode sandbox-guns "},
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
    e.failed = !s.on && !s.switchedOff && !s.error.empty();
    e.error = e.failed ? s.error : std::string();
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
enum Mark { M_NONE, M_ERROR, M_NEEDS_LABS, M_BUNDLE, M_CONFIRMED, M_EXPERIMENTAL };
inline Mark markOf(const Entry& e) {
    if (e.failed) return M_ERROR;
    if (e.bundle) return M_BUNDLE;  // what a bundle needs is said in its details: only some of its parts need it
    if (e.needsLabs) return M_NEEDS_LABS;
    if (e.maturity == "confirmed") return M_CONFIRMED;
    if (e.maturity == "experimental") return M_EXPERIMENTAL;
    return M_NONE;
}
inline const char* markText(Mark m) {
    switch (m) {
        case M_ERROR: return "Error";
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
enum View { V_ALL, V_ON, V_FAVOURITES, V_PROBLEMS, kViewCount };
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
inline bool problem(const Entry& e) { return e.failed || (e.needsLabs && e.on && !e.bundle); }
inline bool inView(const Entry& e, int view) {
    switch (view) {
        case V_ON: return e.on;
        case V_FAVOURITES: return e.favourite;
        case V_PROBLEMS: return problem(e);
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
// A bundle: a mod whose first page is a list of parts by area. A part is a switch, followed by the links to its own
// pages ("Settings: ..."); an area is a section that holds nothing but parts. The other sections of the page (what
// is going on, the displays' size, a quick start) stay sections of their own.
struct Part {
    std::string name, about, area;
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
    bool any() const { return parts.size() >= 4 && !areas.empty(); }
    int partsOn() const {
        int n = 0;
        for (const Part& p : parts) n += p.on;
        return n;
    }
};
inline bool settingsLink(const Row& r) { return r.kind == R_LINK && r.label.rfind("Settings: ", 0) == 0; }
inline Bundle bundleOf(const std::vector<Row>& rows) {
    Bundle b;
    for (const Group& g : groupsOf(rows)) {
        int toggles = 0, other = 0;
        for (int i : g.rows) {
            const Row& r = rows[static_cast<size_t>(i)];
            if (r.kind == R_TOGGLE) ++toggles;
            else if (!settingsLink(r)) ++other;
        }
        if (g.header < 0 || toggles < 2 || other > 0) {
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
    const size_t start = mainLua.find("local PARTS = {");
    if (start == std::string::npos) return b;
    size_t end = mainLua.find("\n}", start);
    if (end == std::string::npos) end = mainLua.size();
    std::string area;
    for (const std::string& line : lines(mainLua.substr(start, end - start))) {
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
            p.name = name, p.area = area, p.about = luaStringAfter(line, "about");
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
    for (const Area& a : b.areas) {
        if (a.parts.size() < 2) continue;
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
        else if (key == "favourite" && !value.empty()) lib.favourites.insert(value);
        else if (key == "fold") {
            const size_t bar = value.rfind('|');
            if (bar != std::string::npos && bar > 0) lib.folds[value.substr(0, bar)] = value.substr(bar + 1) == "1";
        } else if (key == "set" && lib.sets.size() < kMaxSets) {
            const size_t bar = value.find('|');
            if (bar == std::string::npos || bar == 0) continue;
            SavedSet set;
            set.name = value.substr(0, bar);
            for (const std::string& part : splitList(value.substr(bar + 1))) {
                const size_t colon = part.rfind(':');
                if (colon == std::string::npos || colon == 0) continue;
                const std::string state = part.substr(colon + 1);
                if (state == "on" || state == "off") set.mods[part.substr(0, colon)] = state == "on";
            }
            lib.sets.push_back(std::move(set));
        }
    }
    return lib;
}
inline std::string writeLibrary(const Library& lib) {
    std::string out = "# VINCO mod library: favourites, folded sections and saved sets (MODS > Library)\n";
    out += std::string("single=") + (lib.single ? "1" : "0") + "\n";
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
// A set says which mods run. The launch assistant's four kinds of game (launch_ui.h) are the ready-made ones: they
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
};
// Every pair of rows that have the same key.
inline std::vector<std::pair<KeyUse, KeyUse>> keyClashes(const std::vector<KeyUse>& keys) {
    std::vector<std::pair<KeyUse, KeyUse>> out;
    for (size_t a = 0; a < keys.size(); ++a)
        for (size_t b = a + 1; b < keys.size(); ++b)
            if (keys[a].vk && keys[a].vk == keys[b].vk) out.push_back({keys[a], keys[b]});
    return out;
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
               ", \"category\": " + jsonString(e.category) + ", \"state\": " + jsonString(e.failed ? "error" : e.on ? "on" : "off") +
               ", \"maturity\": " + jsonString(e.maturity) + ", \"bundle\": " + (e.bundle ? "true" : "false") +
               ", \"favourite\": " + (e.favourite ? "true" : "false") + ",\n     \"summary\": " + jsonString(e.summary);
        if (e.failed) out += ",\n     \"error\": " + jsonString(scrubPaths(e.error));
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

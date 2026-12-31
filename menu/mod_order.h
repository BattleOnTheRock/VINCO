// What the mods want of each other: requires, conflicts, load_after, id and api of a manifest.ini, the order in which mods are loaded, and
// what stands in a mod's way, in words for the player. Pure logic: no game, no files, no Lua. The host asks it (menu/lua/host.cpp), the mod
// library shows the answers, tests/modloadertest.cpp runs every line of it. For authors: docs/lua-api.md, "manifest.ini" and "The order of
// loading".
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "mod_text.h"

namespace vhmods {

// The version of the interface that a mod writes against: vh.api(). What may change when: docs/lua-api.md, "Versions of the interface".
constexpr int kApiMajor = 1, kApiMinor = 1;
inline std::string apiText(int major = kApiMajor, int minor = kApiMinor) { return std::to_string(major) + "." + std::to_string(minor); }
inline bool parseApi(const std::string& text, int* major, int* minor) {  // "1.1"
    int n[2] = {0, 0};
    size_t at = 0;
    for (int part = 0; part < 2; ++part) {
        if (part && (at >= text.size() || text[at++] != '.')) return false;
        const size_t from = at;
        for (; at < text.size() && text[at] >= '0' && text[at] <= '9' && at - from < 3; ++at) n[part] = n[part] * 10 + (text[at] - '0');
        if (at == from) return false;
    }
    if (at != text.size()) return false;
    *major = n[0], *minor = n[1];
    return true;
}

// The id of a mod: letters, digits, - _ and . inside, 64 at most. It is how other mods name it; without the line it is the folder's name.
inline bool goodId(const std::string& id) {
    if (id.empty() || id.size() > 64 || id.front() == '.' || id.back() == '.') return false;
    return std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
    });
}

struct Need {
    std::string id, version;  // version: "1.2.0" or empty, any
    uint32_t least = 0;
};
struct Links {
    std::string id;                      // in small letters, to compare
    std::vector<Need> needs;             // requires
    std::vector<std::string> conflicts, after;
    int apiMajor = 0, apiMinor = 0;      // api; 0.0: no line
    std::string fault;                   // a line of the manifest that nobody can follow: the mod stays off with it
    bool any() const { return !needs.empty() || !conflicts.empty() || !after.empty(); }
};

// "crew >= 1.2.0" or "crew". False: neither.
inline bool parseNeed(const std::string& text, Need* need) {
    const size_t sign = text.find(">=");
    need->id = lower(trim(text.substr(0, sign)));
    need->version = sign == std::string::npos ? std::string() : trim(text.substr(sign + 2));
    need->least = 0;
    return goodId(need->id) && (sign == std::string::npos || parseVersion(need->version, &need->least));
}

inline Links linksOf(const std::map<std::string, std::string>& manifest, const std::string& folder) {
    Links out;
    const auto value = [&manifest](const char* key) {
        const auto it = manifest.find(key);
        return it == manifest.end() ? std::string() : it->second;
    };
    const auto wrong = [&out](const std::string& line, const std::string& what, const std::string& like) {
        if (out.fault.empty()) out.fault = line + " in its manifest.ini cannot be read: \"" + what + "\" (write it like " + like + ")";
    };
    const std::string id = value("id");
    out.id = lower(goodId(id) ? id : folder);
    if (!id.empty() && !goodId(id)) wrong("id", id, "my-mod");
    for (const std::string& one : splitList(value("requires"))) {
        Need need;
        if (!parseNeed(one, &need)) wrong("requires", one, "crew >= 1.2.0");
        else if (need.id == out.id) wrong("requires", one, "the id of another mod");
        else out.needs.push_back(std::move(need));
    }
    const auto ids = [&](const char* line, std::vector<std::string>* list) {
        for (const std::string& one : splitList(value(line))) {
            if (!goodId(one)) wrong(line, one, "crew, partner");
            else if (lower(one) != out.id) list->push_back(lower(one));
        }
    };
    ids("conflicts", &out.conflicts), ids("load_after", &out.after);
    if (const std::string api = value("api"); !api.empty() && !parseApi(api, &out.apiMajor, &out.apiMinor)) wrong("api", api, "1.1");
    return out;
}

// ---- the order ----------------------------------------------------------------------------------------------------------------
// MODS stand in the order of their folders. A mod comes after what it requires and after what it names in load_after; whatever is free of
// that keeps the order of the folders, so the same folders always load in the same order, and mods without these lines load as ever.
// CIRCLE gets true for each mod that needs itself in the end (a requires b, b requires a): it never starts. A ring that only load_after
// closes is no reason to stay off: the line that closes it is passed over.
inline std::vector<size_t> loadOrder(const std::vector<Links>& mods, std::vector<bool>* circle = nullptr) {
    const size_t n = mods.size();
    std::map<std::string, std::vector<size_t>> byId;
    for (size_t i = 0; i < n; ++i) byId[mods[i].id].push_back(i);
    std::vector<std::vector<size_t>> needs(n), before(n);  // before: needs and load_after together
    const auto add = [&byId](std::vector<size_t>& list, size_t me, const std::string& id) {
        const auto it = byId.find(id);
        if (it == byId.end()) return;
        for (const size_t other : it->second)
            if (other != me && std::find(list.begin(), list.end(), other) == list.end()) list.push_back(other);
    };
    for (size_t i = 0; i < n; ++i) {
        for (const Need& need : mods[i].needs) add(needs[i], i, need.id);
        before[i] = needs[i];
        for (const std::string& id : mods[i].after) add(before[i], i, id);
    }
    std::vector<bool> placed(n, false);
    const auto reachesItself = [n](size_t from, const std::vector<std::vector<size_t>>& way, const std::vector<bool>& gone) {
        std::vector<bool> seen(n, false);
        std::vector<size_t> open = way[from];
        while (!open.empty()) {
            const size_t at = open.back();
            open.pop_back();
            if (gone[at] || seen[at]) continue;
            if (at == from) return true;
            seen[at] = true;
            open.insert(open.end(), way[at].begin(), way[at].end());
        }
        return false;
    };
    if (circle) {
        circle->assign(n, false);
        for (size_t i = 0; i < n; ++i) (*circle)[i] = !needs[i].empty() && reachesItself(i, needs, placed);
    }
    std::vector<size_t> out;
    out.reserve(n);
    const auto free = [&placed](const std::vector<size_t>& list) { return std::all_of(list.begin(), list.end(), [&placed](size_t i) { return placed[i]; }); };
    while (out.size() < n) {
        size_t next = n;
        for (size_t i = 0; i < n && next == n; ++i)
            if (!placed[i] && free(before[i])) next = i;
        for (int kind = 0; kind < 2 && next == n; ++kind)  // a ring: first one that only load_after holds back
            for (size_t i = 0; i < n && next == n; ++i)
                if (!placed[i] && (kind || free(needs[i])) && reachesItself(i, before, placed)) next = i;
        placed[next] = true;
        out.push_back(next);
    }
    return out;
}

// ---- the order the player has set --------------------------------------------------------------------------------------------
// MODS > Library > Order writes it, VINCO_ModOrder.txt beside the menu keeps it: the folders of the mods, one a line, the first one first.
// It is a wish: what a manifest demands wins (loadOrder), and the page says so beside the mod. An empty one is the normal order, the names
// of the folders. A mod that is not named comes after those that are; one that is named and gone keeps its line and its place.
using Order = std::vector<std::string>;
constexpr size_t kOrderMost = 1000, kOrderNameMost = 260, kOrderFileMost = 512 * 1024;
// A mod of another kind (foreign_mods.h) by its id. No folder can be called like that: Windows allows no colon in a name.
inline std::string foreignKey(const std::string& id) { return "other: " + id; }

// What a file or a profile names, without what cannot be a name and without what stands there twice: the first place counts.
inline Order cleanOrder(const Order& names) {
    Order out;
    std::map<std::string, bool> had;
    for (const std::string& name : names) {
        std::string one = trim(name);
        const bool plain = std::none_of(one.begin(), one.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20; });
        if (one.empty() || one.size() > kOrderNameMost || !plain || out.size() >= kOrderMost || !had.emplace(lower(one), true).second) continue;
        out.push_back(std::move(one));
    }
    return out;
}
inline Order parseOrder(const std::string& text) {
    Order names;
    textcore::Lines lines = textcore::Lines::of(text);
    for (std::string_view line; lines.nextNamed(line);) names.push_back(textcore::nameAtStart(trim(line)));
    return cleanOrder(names);
}
inline std::string writeOrder(const Order& order) {
    std::string out =
        "# VINCO: the order in which your mods are loaded. One mod a line, the first one first: the name of its folder in mods\\scripts.\n"
        "# A mod that is not named here comes after the others. What a mod needs is always loaded before it, whatever stands here.\n"
        "# No line at all is the normal order: by the names of the folders. In the menu: MODS > Library > Order.\n";
    for (const std::string& name : order) out += textcore::nameToStart(name) + "\n";
    return out;
}

// KEYS stand in the normal order; the answer is their order as the player wants it, before any manifest was asked.
inline std::vector<size_t> asWished(const std::vector<std::string>& keys, const Order& order) {
    std::map<std::string, size_t> place;
    for (size_t i = 0; i < order.size(); ++i) place.emplace(lower(order[i]), i);
    std::vector<size_t> out(keys.size()), at(keys.size());
    for (size_t i = 0; i < keys.size(); ++i) {
        const auto it = place.find(lower(keys[i]));
        out[i] = i, at[i] = it == place.end() ? order.size() : it->second;
    }
    std::stable_sort(out.begin(), out.end(), [&at](size_t a, size_t b) { return at[a] < at[b]; });
    return out;
}
inline bool sameOrder(const std::vector<std::string>& keys, const Order& a, const Order& b) { return asWished(keys, a) == asWished(keys, b); }
// How the mods with these keys (in the normal order) are loaded: as the player wants it, and as their manifests demand it.
inline std::vector<size_t> loadOrder(const std::vector<Links>& mods, const std::vector<std::string>& keys, const Order& order) {
    std::vector<size_t> out;
    std::vector<Links> links;
    const std::vector<size_t> wished = asWished(keys, order);
    for (const size_t i : wished) links.push_back(mods[i]);
    for (const size_t i : loadOrder(links)) out.push_back(wished[i]);
    return out;
}

// The same for the page: mods of every kind with their numbers, and why one does not stand where the player has put it.
struct Orderable {
    std::string key, name;
    Links links;
    bool last = false;  // a plugin for another loader: it starts once, after every Lua mod. Its number counts among its like only
    bool on = true;      // the player has not switched it off: only these have a number
    std::string note;    // what its own loader says about it
};
struct Place {
    size_t number = 0;       // from 1 on; 0: it is off
    size_t wished = 0;       // the number the player gave it
    bool moved = false;      // what it needs, or asks to come after, stands behind that number
    bool late = false;       // it came after the order was set
    std::vector<size_t> needs, after, passed;  // mods that are there: loaded before it, and those of load_after that a circle passes over
};
struct Arranged {
    std::vector<size_t> all;    // every mod, in the order of loading
    std::vector<size_t> shown;  // those of them that are on
    std::vector<Place> places;  // of each mod, by its place in the list that was given
};
inline Arranged arrange(const std::vector<Orderable>& mods, const Order& order) {  // MODS stand in the normal order
    const size_t n = mods.size();
    Arranged out;
    out.places.resize(n);
    std::vector<std::string> keys;
    for (const Orderable& m : mods) keys.push_back(m.key);
    std::vector<size_t> wished = asWished(keys, order), base(n), at(n);
    std::stable_partition(wished.begin(), wished.end(), [&mods](size_t i) { return !mods[i].last; });
    std::vector<Links> links;
    std::vector<size_t> lua;
    for (const size_t i : wished)
        if (!mods[i].last) lua.push_back(i), links.push_back(mods[i].links);
    for (const size_t i : loadOrder(links)) out.all.push_back(lua[i]);
    for (const size_t i : wished)
        if (mods[i].last) out.all.push_back(i);
    std::map<std::string, bool> named;
    for (const std::string& name : order) named[lower(name)] = true;
    size_t number = 0;
    for (size_t i = 0; i < n; ++i) {
        base[wished[i]] = i, at[out.all[i]] = i;
        if (mods[wished[i]].on) out.places[wished[i]].wished = ++number;
    }
    for (const size_t i : out.all)
        if (mods[i].on) out.shown.push_back(i), out.places[i].number = out.shown.size();
    for (size_t i = 0; i < n; ++i) {
        Place& p = out.places[i];
        p.late = !order.empty() && !named.count(lower(mods[i].key));
        if (mods[i].last) continue;
        const auto find = [&](const std::string& id, bool needed) {
            for (size_t k = 0; k < n; ++k) {
                if (k == i || mods[k].last || mods[k].links.id != id || std::find(p.needs.begin(), p.needs.end(), k) != p.needs.end()) continue;
                std::vector<size_t>& list = at[k] > at[i] ? p.passed : needed ? p.needs : p.after;
                if ((!needed || at[k] < at[i]) && std::find(list.begin(), list.end(), k) == list.end()) list.push_back(k);  // a circle of requires keeps both off, and says so itself
            }
        };
        for (const Need& need : mods[i].links.needs) find(need.id, true);
        for (const std::string& id : mods[i].links.after) find(id, false);
        const auto later = [&at](size_t a, size_t b) { return at[a] > at[b]; };  // the one that decides comes first
        std::sort(p.needs.begin(), p.needs.end(), later), std::sort(p.after.begin(), p.after.end(), later);
    }
    for (size_t i = 0; i < n; ++i) {  // held back: something that has to come before it, by itself or through another one, was put behind it
        Place& p = out.places[i];
        if (p.late || order.empty()) continue;
        std::vector<bool> seen(n, false);
        std::vector<size_t> open = {i};
        while (!open.empty() && !p.moved) {
            const size_t one = open.back();
            open.pop_back();
            for (const auto* list : {&out.places[one].needs, &out.places[one].after})
                for (const size_t k : *list)
                    if (!seen[k]) seen[k] = true, open.push_back(k), p.moved = p.moved || base[k] > base[i];
        }
        p.moved = p.moved && p.number != p.wished;  // the others moved as far: it stands where it was put
    }
    return out;
}
// The order after the player has put one mod at a number. What is on the page now is the start of it: the mods keep the places they show,
// those that are off stay behind the one they follow, and so do names of mods that are gone.
inline Order putAt(const std::vector<Orderable>& mods, const Order& old, size_t me, size_t number) {
    const Arranged now = arrange(mods, old);
    std::vector<size_t> shown, all;
    size_t first = 0;  // so many Lua mods stand before the others
    for (const size_t i : now.shown)
        if (i != me) shown.push_back(i), first += !mods[i].last;
    for (const size_t i : now.all)
        if (i != me) all.push_back(i);
    size_t at = std::min(std::max<size_t>(number, 1) - 1, shown.size());
    at = mods[me].last ? std::max(at, first) : std::min(at, first);
    all.insert(at ? std::find(all.begin(), all.end(), shown[at - 1]) + 1 : all.begin(), me);
    Order out;
    std::map<std::string, bool> there;
    for (const size_t i : all) out.push_back(mods[i].key), there[lower(mods[i].key)] = true;
    for (size_t i = 0; i < old.size(); ++i) {
        if (there.count(lower(old[i]))) continue;
        const auto before = i ? std::find_if(out.begin(), out.end(), [&](const std::string& k) { return lower(k) == lower(old[i - 1]); }) : out.begin();
        out.insert(i && before != out.end() ? before + 1 : before, old[i]);
    }
    if (out.size() > kOrderMost) out.resize(kOrderMost);
    return out;
}

// Why a mod stands where it stands, one sentence each, the one that decides first. Nothing to say: none.
inline std::vector<std::string> placeInWords(const std::vector<Orderable>& mods, const Arranged& now, size_t me) {
    const Place& p = now.places[me];
    std::vector<std::string> out;
    const auto names = [&mods](const std::vector<size_t>& list) {
        std::string text;
        for (size_t i = 0; i < list.size() && i < 3; ++i) text += (i ? ", " : "") + mods[list[i]].name;
        return list.size() > 3 ? text + " (+" + std::to_string(list.size() - 3) + ")" : text;
    };
    const std::string put = p.moved ? "You put it at " + std::to_string(p.wished) + ". " : std::string();
    if (!p.needs.empty()) out.push_back("It needs " + names(p.needs) + (p.needs.size() == 1 ? ", so it comes after it." : ", so it comes after them."));
    if (!p.after.empty()) out.push_back("It asks to come after " + names(p.after) + ".");
    if (out.size() == 2 && p.moved && now.places[p.after[0]].number > now.places[p.needs[0]].number) std::swap(out[0], out[1]);
    if (!out.empty()) out[0] = put + out[0];
    if (!p.passed.empty()) out.push_back("It asks to come after " + names(p.passed) + ", but it is loaded before: they ask for each other in a circle.");
    if (p.late) out.push_back("New: it stands at the end until you give it a number.");
    return out;
}

// ---- what stands in the way ---------------------------------------------------------------------------------------------------
struct Standing {  // one mod as it stands now
    const Links* links = nullptr;
    std::string folder, name, version;
    bool wanted = true;  // the player has not switched it off
    bool runs = false;
    bool circle = false;
};
struct Hindrance {
    enum Kind { NONE, API, TWICE, CIRCLE, MISSING, OLD, OFF, STOPPED, CONFLICT } kind = NONE;
    std::string text;            // for the player: what is wrong, and what helps
    size_t other = SIZE_MAX;     // the mod it is about, in the list
    explicit operator bool() const { return kind != NONE; }
};
// Which of the mods with one id counts: the folder with the name of the id, else the first of those that are switched on.
inline size_t holderOf(const std::string& id, const std::vector<Standing>& all) {
    size_t found = SIZE_MAX;
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].links->id != id || !all[i].wanted) continue;
        if (lower(all[i].folder) == id) return i;
        if (found == SIZE_MAX || all[i].folder < all[found].folder) found = i;
    }
    return found;
}
inline Hindrance hindranceOf(size_t me, const std::vector<Standing>& all) {
    const Standing& mod = all[me];
    const Links& links = *mod.links;
    const auto say = [](Hindrance::Kind kind, std::string text, size_t other = SIZE_MAX) { return Hindrance{kind, std::move(text), other}; };
    if (links.apiMajor > kApiMajor || (links.apiMajor == kApiMajor && links.apiMinor > kApiMinor))
        return say(Hindrance::API, "needs version " + apiText(links.apiMajor, links.apiMinor) + " of the mod interface, this VINCO has " + apiText() + ": update VINCO");
    if (links.apiMajor && links.apiMajor < kApiMajor)
        return say(Hindrance::API, "was made for version " + apiText(links.apiMajor, links.apiMinor) + " of the mod interface, this VINCO has " + apiText() + ": look for a newer version of the mod");
    if (const size_t holder = holderOf(links.id, all); holder != SIZE_MAX && holder != me)
        return say(Hindrance::TWICE, "is there twice: the folder \"" + all[holder].folder + "\" holds the mod \"" + links.id + "\" too. Remove one of the two folders", holder);
    if (mod.circle) {
        const std::string other = links.needs.empty() ? std::string() : links.needs[0].id;
        return say(Hindrance::CIRCLE, "needs \"" + other + "\", which needs this mod in turn: neither can start. Only their authors can mend that");
    }
    for (const Need& need : links.needs) {
        const std::string wanted = need.version.empty() ? std::string() : " " + need.version + " or newer";
        size_t there = holderOf(need.id, all);
        if (there == SIZE_MAX)
            for (size_t i = 0; i < all.size() && there == SIZE_MAX; ++i)
                if (all[i].links->id == need.id) there = i;
        if (there == SIZE_MAX) return say(Hindrance::MISSING, "needs the mod \"" + need.id + "\"" + wanted + ", which is not there: put its folder into mods\\scripts");
        const Standing& other = all[there];
        if (uint32_t version = 0; need.least && (!parseVersion(other.version, &version) || version < need.least))
            return say(Hindrance::OLD, "needs " + other.name + wanted + ", and " + (other.version.empty() ? "one without a version" : other.version) + " is there: get the newer one", there);
        if (!other.wanted) return say(Hindrance::OFF, "waits for " + other.name + ": switch that mod on as well", there);
        if (!other.runs) return say(Hindrance::STOPPED, "waits for " + other.name + ", which does not run", there);
    }
    for (size_t i = 0; i < all.size(); ++i) {  // it is enough that one of the two names the other. Whoever runs already stays
        if (i == me || !all[i].runs || all[i].links->id == links.id) continue;
        const auto names = [](const Links& a, const std::string& id) { return std::find(a.conflicts.begin(), a.conflicts.end(), id) != a.conflicts.end(); };
        if (names(links, all[i].links->id) || names(*all[i].links, links.id))
            return say(Hindrance::CONFLICT, "does not get along with " + all[i].name + ", which is on: switch one of the two off", i);
    }
    return {};
}

}  // namespace vhmods

// Mod profiles: which mods and parts of bundles are on, and with which settings. One profile is one file in VINCO_ModProfiles beside the
// menu, so it can be given to others and taken in from them by copying a file. A profile never holds a key, a store, or what a mod may do:
// those stay with the player. No game, no Windows: tests/modprofiletest.cpp. The menu's side: menu/lua/mod_profile.inc.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "mod_left.h"
#include "mod_order.h"
#include "text_core.h"

namespace vhmods {

// ---- as much JSON as a profile needs ----------------------------------------------------------------------------------------
struct Json {
    enum Kind { NOTHING, YESNO, NUMBER, TEXT, LIST, TABLE } kind = NOTHING;
    bool yes = false;
    std::string text;  // TEXT: the text; NUMBER: as it stands in the file
    std::vector<Json> list;
    std::vector<std::pair<std::string, Json>> table;
    const Json* get(const std::string& key) const {
        for (const auto& [name, value] : table) if (name == key) return &value;
        return nullptr;
    }
    std::string textOf(const std::string& key) const { const Json* v = get(key); return v && v->kind == TEXT ? v->text : std::string(); }
};
class JsonReader {
public:
    static bool read(const std::string& text, Json* out) {
        JsonReader r(text);
        return r.value(out, 0) && (r.blank(), r.at_ == text.size());
    }
private:
    explicit JsonReader(const std::string& text) : s_(text), at_(text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0) {}
    void blank() { while (at_ < s_.size() && (s_[at_] == ' ' || s_[at_] == '\t' || s_[at_] == '\r' || s_[at_] == '\n')) ++at_; }
    bool take(char c) { return blank(), at_ < s_.size() && s_[at_] == c && ++at_; }
    bool word(const char* w) {
        const std::string want(w);
        return s_.compare(at_, want.size(), want) == 0 && (at_ += want.size(), true);
    }
    static void letter(std::string& out, uint32_t c) {
        if (c < 0x80) out += static_cast<char>(c);
        else if (c < 0x800) out += static_cast<char>(0xC0 | c >> 6), out += static_cast<char>(0x80 | (c & 63));
        else if (c < 0x10000) out += static_cast<char>(0xE0 | c >> 12), out += static_cast<char>(0x80 | (c >> 6 & 63)), out += static_cast<char>(0x80 | (c & 63));
        else out += static_cast<char>(0xF0 | c >> 18), out += static_cast<char>(0x80 | (c >> 12 & 63)), out += static_cast<char>(0x80 | (c >> 6 & 63)), out += static_cast<char>(0x80 | (c & 63));
    }
    bool four(uint32_t* out) {
        *out = 0;
        for (int i = 0; i < 4; ++i, ++at_) {
            if (at_ >= s_.size() || !std::isxdigit(static_cast<unsigned char>(s_[at_]))) return false;
            const char c = s_[at_];
            *out = *out * 16 + static_cast<uint32_t>(c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
        }
        return true;
    }
    bool text(std::string* out) {  // behind the opening quote
        while (at_ < s_.size()) {
            const char c = s_[at_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') { *out += c; continue; }
            if (at_ >= s_.size()) return false;
            const char e = s_[at_++];
            uint32_t code = 0, low = 0;
            switch (e) {
                case 'n': *out += '\n'; break;
                case 't': *out += '\t'; break;
                case 'r': *out += '\r'; break;
                case 'b': *out += '\b'; break;
                case 'f': *out += '\f'; break;
                case '"': case '\\': case '/': *out += e; break;
                case 'u':
                    if (!four(&code)) return false;
                    if (code >= 0xD800 && code < 0xDC00) {
                        if (!word("\\u") || !four(&low) || low < 0xDC00 || low > 0xDFFF) return false;
                        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                    } else if (code >= 0xDC00 && code < 0xE000) return false;
                    letter(*out, code);
                    break;
                default: return false;
            }
        }
        return false;
    }
    bool value(Json* out, int deep) {
        if (deep > 12) return false;
        blank();
        if (at_ >= s_.size()) return false;
        const char c = s_[at_];
        if (c == '"') return ++at_, out->kind = Json::TEXT, text(&out->text);
        if (c == '{') {
            ++at_, out->kind = Json::TABLE;
            if (take('}')) return true;
            do {
                std::string key;
                Json v;
                if (!take('"') || !text(&key) || !take(':') || !value(&v, deep + 1)) return false;
                out->table.emplace_back(std::move(key), std::move(v));
            } while (take(','));
            return take('}');
        }
        if (c == '[') {
            ++at_, out->kind = Json::LIST;
            if (take(']')) return true;
            do {
                Json v;
                if (!value(&v, deep + 1)) return false;
                out->list.push_back(std::move(v));
            } while (take(','));
            return take(']');
        }
        if (word("true")) return out->kind = Json::YESNO, out->yes = true;
        if (word("false")) return out->kind = Json::YESNO, true;
        if (word("null")) return true;
        const size_t from = at_;
        while (at_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[at_])) || s_[at_] == '-' || s_[at_] == '+' || s_[at_] == '.' || s_[at_] == 'e' || s_[at_] == 'E')) ++at_;
        out->kind = Json::NUMBER, out->text = s_.substr(from, at_ - from);
        char* end = nullptr;
        std::strtod(out->text.c_str(), &end);
        return !out->text.empty() && !*end;
    }
    const std::string& s_;
    size_t at_;
};
inline std::string jsonQuoted(const std::string& text) {
    static const char* const kHex = "0123456789abcdef";
    std::string out = "\"";
    for (const char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') out += '\\', out += c;
        else if (c == '\n') out += "\\n";
        else if (u < 0x20) out += std::string("\\u00") + kHex[u >> 4] + kHex[u & 15];
        else out += c;
    }
    return out + "\"";
}
inline std::string jsonText(const Json& v) {
    std::string out;
    switch (v.kind) {
        case Json::YESNO: return v.yes ? "true" : "false";
        case Json::NUMBER: return v.text;
        case Json::TEXT: return jsonQuoted(v.text);
        case Json::LIST:
            for (const Json& one : v.list) out += (out.empty() ? "" : ",") + jsonText(one);
            return "[" + out + "]";
        case Json::TABLE:
            for (const auto& [key, one] : v.table) out += (out.empty() ? "" : ",") + jsonQuoted(key) + ":" + jsonText(one);
            return "{" + out + "}";
        default: return "null";
    }
}

// ---- a profile ---------------------------------------------------------------------------------------------------------------
struct ProfileRow { std::string page, label, value; };  // a row that keeps a value, as the player sees it (lh::RowValue)
struct ProfileMod {
    bool on = false;
    std::map<std::string, bool> parts;  // of a bundle, by their names; one that is not named stays as it is
    bool hasSettings = false;           // false: this profile says nothing about them (a ready one)
    std::string settings;               // as the mod's settings.json, without its keys
    std::vector<ProfileRow> rows;
};
struct Profile {
    std::string name, about, file;      // file: its name in VINCO_ModProfiles, "" for a ready one
    std::map<std::string, ProfileMod> mods;
    bool ready = false;
    bool restOff = false;               // mods that it does not name go off as well
    bool hasOrder = false;              // false: it says nothing about the order of loading, as all profiles before 2026-12-25
    Order order;                        // mod_order.h; empty: the normal one
};
constexpr size_t kMaxProfiles = 24, kProfileMost = 1024 * 1024;

// The settings of a mod without what belongs to the player's hands: "key:..." (menu/lua/api_settings.cpp).
inline std::string withoutKeys(const std::string& settings) {
    Json all, out;
    out.kind = Json::TABLE;
    if (JsonReader::read(settings, &all) && all.kind == Json::TABLE)
        for (auto& one : all.table)
            if (one.first.rfind("key:", 0) != 0) out.table.push_back(std::move(one));
    return jsonText(out);
}
// The settings of a profile with the keys that the mod has now: for a mod that is off, whose file is written.
inline std::string withKeysOf(const std::string& settings, const std::string& now) {
    Json next, had;
    if (!JsonReader::read(settings, &next) || next.kind != Json::TABLE) next = {}, next.kind = Json::TABLE;
    if (JsonReader::read(now, &had) && had.kind == Json::TABLE)
        for (auto& one : had.table)
            if (one.first.rfind("key:", 0) == 0) next.table.push_back(std::move(one));
    return jsonText(next);
}
inline std::string profileName(const std::string& typed) {  // as the player sees it, on one line
    const std::string name = textcore::cleanText(typed, 48, "");
    return name.empty() ? "Profile" : name;
}
// The name of its file: letters, digits, blanks and dashes. What Windows keeps for itself (CON, NUL ...) gets a line in front.
inline std::string profileFile(const std::string& name, const std::vector<std::string>& taken) {
    std::string out;
    for (const char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x80 && (std::isalnum(u) || c == '-' || c == '_')) out += c;
        else if (!out.empty() && out.back() != ' ' && out.back() != '-') out += u < 0x80 ? ' ' : '-';
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '-')) out.pop_back();
    out = "profile " + (out.empty() ? std::string("1") : out);
    const auto used = [&taken](const std::string& file) {
        return std::any_of(taken.begin(), taken.end(), [&file](const std::string& t) {
            return t.size() == file.size() && std::equal(t.begin(), t.end(), file.begin(), [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); });
        });
    };
    std::string file = out + ".json";
    for (int n = 2; used(file); ++n) file = out + " " + std::to_string(n) + ".json";
    return file;
}

inline std::string writeProfile(const Profile& p) {
    std::string out = "{\n \"vinco_profile\": 1,\n \"name\": " + jsonQuoted(p.name) + ",\n \"about\": " + jsonQuoted(p.about) + ",\n \"rest_off\": " + (p.restOff ? "true" : "false");
    if (p.hasOrder) {
        std::string names;
        for (const std::string& name : p.order) names += (names.empty() ? "" : ", ") + jsonQuoted(name);
        out += ",\n \"order\": [" + names + "]";
    }
    out += ",\n \"mods\": {";
    bool first = true;
    for (const auto& [folder, m] : p.mods) {
        out += std::string(first ? "\n  " : ",\n  ") + jsonQuoted(folder) + ": {\"on\": " + (m.on ? "true" : "false");
        first = false;
        if (!m.parts.empty()) {
            std::string parts;
            for (const auto& [name, on] : m.parts) parts += (parts.empty() ? "" : ", ") + jsonQuoted(name) + ": " + (on ? "true" : "false");
            out += ",\n   \"parts\": {" + parts + "}";
        }
        if (m.hasSettings) out += ",\n   \"settings\": " + withoutKeys(m.settings);
        if (!m.rows.empty()) {
            std::string rows;
            for (const ProfileRow& r : m.rows) rows += std::string(rows.empty() ? "" : ",") + "\n    [" + jsonQuoted(r.page) + ", " + jsonQuoted(r.label) + ", " + jsonQuoted(r.value) + "]";
            out += ",\n   \"rows\": [" + rows + "]";
        }
        out += "}";
    }
    return out + "\n }\n}\n";
}
// A profile of before 2026-12-30 names the mods of mod_left.h as parts of Better Life: their switches and
// rows go to the mods they are now. A mod the profile names itself keeps what stands there.
inline void partsThatLeft(Profile& p) {
    const auto found = p.mods.find(vhsplit::kFrom);
    if (found == p.mods.end()) return;
    ProfileMod& life = found->second;
    for (const vhsplit::Part& left : vhsplit::kLeft) {
        ProfileMod own;
        bool named = false;
        if (const auto part = life.parts.find(left.name); part != life.parts.end()) named = true, own.on = part->second, life.parts.erase(part);
        std::vector<ProfileRow> stay;
        for (ProfileRow& r : life.rows) {
            const bool its = r.page == left.name || r.page.rfind(std::string(left.name) + " (", 0) == 0;
            if (its) own.rows.push_back(std::move(r));
            else if (r.label == left.name && (r.value == "on" || r.value == "off")) named = true, own.on = r.value == "on";
            else stay.push_back(std::move(r));
        }
        life.rows = std::move(stay);
        own.on = own.on && life.on;
        if (named) p.mods.emplace(left.id, std::move(own));
    }
}
// False: no profile, and WHY says it. Made by somebody else it may hold anything: what is no text, no switch or too much is left out.
inline bool parseProfile(const std::string& text, Profile* out, std::string* why) {
    Json all;
    *out = {};
    if (text.size() > kProfileMost) return *why = "it is over 1 MB", false;
    if (!JsonReader::read(text, &all) || all.kind != Json::TABLE) return *why = "it is not written as a profile", false;
    const Json *mark = all.get("vinco_profile"), *mods = all.get("mods"), *rest = all.get("rest_off");
    if (!mark || mark->kind != Json::NUMBER || !mods || mods->kind != Json::TABLE) return *why = "it is not a profile of the mod library", false;
    if (mark->text != "1") return *why = "it was made by a newer version of the menu", false;
    out->name = profileName(all.textOf("name"));
    out->about = textcore::cleanText(all.textOf("about"), 200, "");
    out->restOff = rest && rest->yes;
    if (const Json* order = all.get("order"); order && order->kind == Json::LIST) {
        out->hasOrder = true;
        for (const Json& one : order->list) if (one.kind == Json::TEXT) out->order.push_back(one.text);
        out->order = cleanOrder(out->order);
    }
    for (const auto& [folder, one] : mods->table) {
        const Json* on = one.get("on");
        if (one.kind != Json::TABLE || !on || on->kind != Json::YESNO || folder.empty() || folder.size() > 100 || out->mods.size() >= 500) continue;
        ProfileMod& m = out->mods[folder];
        m.on = on->yes;
        if (const Json* parts = one.get("parts"))
            for (const auto& [name, state] : parts->table) if (state.kind == Json::YESNO) m.parts[name] = state.yes;
        if (const Json* settings = one.get("settings"); settings && settings->kind == Json::TABLE) m.hasSettings = true, m.settings = withoutKeys(jsonText(*settings));
        if (const Json* rows = one.get("rows"))
            for (const Json& r : rows->list)
                if (r.list.size() == 3 && r.list[0].kind == Json::TEXT && r.list[1].kind == Json::TEXT && r.list[2].kind == Json::TEXT && m.rows.size() < 4000) m.rows.push_back({r.list[0].text, r.list[1].text, r.list[2].text});
    }
    partsThatLeft(*out);
    return true;
}

// ---- the ready ones: our own mods, and of Better Life its parts. Mods of others stay as they are, but for "Everything off" ----------
struct ReadyProfile { const char *name, *about, *mods, *parts; bool restOff; };
inline const ReadyProfile kReadyProfiles[] = {
    {"Quiet life", "A home, a dog, honest work and nobody who wants a fight.", "better-life pet partner taxi courier city-jobs city-careers photo-mode train-driver collector come-back",
     "Needs|Home and sleep|Planner|Work|Licence and wallet|Phone apps|Friends|Night out|Outdoors|City traffic|Street life|People answer|Conversations|City rhythm|City news|Hospital|City services|"
     "Car care|Speedometer and trip computer|Status display|Weather display|Map markers", false},
    {"Law and order", "What you do has consequences: traffic rules, a record, court and prison.", "better-life partner taxi courier city-jobs city-careers cases come-back",
     "Needs|Injuries|Home and sleep|Economy & money balancer|Planner|Work|Licence and wallet|Phone apps|City traffic|Street life|People answer|Conversations|Police Supremacy|Prison|Record and court|"
     "Traffic stop|Traffic rules|City rhythm|City news|Hospital|City services|Speedometer and trip computer|Status display|Wanted display|Map markers", false},
    {"Police duty", "You are the police: patrol, cases and bounties.", "better-life police-duty cases bounty partner",
     "Injuries|Licence and wallet|Phone apps|City traffic|Street life|People answer|Conversations|Traffic rules|City rhythm|City news|Hospital|City services|Speedometer and trip computer|Status display|"
     "Weapon display and crosshair|Map markers", false},
    {"Outlaw", "A crew, big jobs and the law behind you.", "better-life crew big-jobs bounty arena sandbox-guns come-back firefights street-race",
     "Injuries|Bleeding out|Economy & money balancer|Phone apps|Small businesses|Backroom|Night out|Market apps|City traffic|Street life|People answer|Police Supremacy|Prison|Record and court|"
     "City news|Hospital|Car trade|Speedometer and trip computer|Status display|Wanted display|Weapon display and crosshair|Map markers", false},
    {"Everything off", "No mod runs, mods of others neither. Only the menu.", "", "", true},
};
inline bool listed(const std::string& list, char mark, const std::string& name) {
    const std::string all = mark + list + mark;
    return all.find(mark + name + mark) != std::string::npos;
}
// The mods that are there: folder, and whether it is one of ours.
inline std::vector<Profile> readyProfiles(const std::vector<std::pair<std::string, bool>>& there, const std::vector<std::string>& betterLifeParts) {
    std::vector<Profile> out;
    for (const ReadyProfile& r : kReadyProfiles) {
        Profile p;
        p.name = r.name, p.about = r.about, p.ready = true, p.restOff = r.restOff;
        for (const auto& [folder, own] : there) {
            if (!own && !r.restOff) continue;
            ProfileMod& m = p.mods[folder];
            m.on = listed(r.mods, ' ', folder);
            if (folder == "better-life" && m.on)
                for (const std::string& part : betterLifeParts) m.parts[part] = listed(r.parts, '|', part);
        }
        out.push_back(std::move(p));
    }
    return out;
}

// ---- what a profile would change ---------------------------------------------------------------------------------------------------------
struct ProfileChange {
    std::string folder;
    enum What { SWITCH_ON, SWITCH_OFF, PARTS, SETTINGS, ORDER } what = SWITCH_ON;
    int count = 0;  // PARTS, SETTINGS: how many. ORDER: of all mods, without a folder
};
// NOW: the mods as they are, taken as a profile is. A mod that is not there is passed over (`missing` counts them).
inline std::vector<ProfileChange> changesOf(const Profile& p, const Profile& now, int* missing = nullptr) {
    std::vector<ProfileChange> out;
    if (missing) *missing = 0;
    if (p.hasOrder && now.hasOrder) {
        std::vector<std::string> keys;
        for (const auto& [folder, is] : now.mods) keys.push_back(folder);
        if (!sameOrder(keys, p.order, now.order)) out.push_back({{}, ProfileChange::ORDER, 1});
    }
    for (const auto& [folder, want] : p.mods)
        if (missing && want.on && !now.mods.count(folder)) ++*missing;
    for (const auto& [folder, is] : now.mods) {
        const auto it = p.mods.find(folder);
        if (it == p.mods.end()) {
            if (p.restOff && is.on) out.push_back({folder, ProfileChange::SWITCH_OFF});
            continue;
        }
        const ProfileMod& want = it->second;
        if (want.on != is.on) out.push_back({folder, want.on ? ProfileChange::SWITCH_ON : ProfileChange::SWITCH_OFF});
        if (!want.on) continue;
        int parts = 0, settings = 0;
        for (const auto& [name, on] : is.parts) {
            const auto part = want.parts.find(name);
            parts += part != want.parts.end() && part->second != on;
        }
        for (const ProfileRow& r : want.rows)
            for (const ProfileRow& n : is.rows) settings += r.page == n.page && r.label == n.label && r.value != n.value;
        if (want.hasSettings) {
            Json a, b;
            JsonReader::read(withoutKeys(want.settings), &a), JsonReader::read(withoutKeys(is.settings), &b);
            for (const auto& [key, value] : a.table) {
                const Json* other = b.get(key);
                settings += key.rfind("on:", 0) != 0 && (!other || jsonText(*other) != jsonText(value));
            }
            for (const auto& [key, value] : b.table) settings += key.rfind("on:", 0) != 0 && !a.get(key);
        }
        if (is.on && parts) out.push_back({folder, ProfileChange::PARTS, parts});
        if (settings) out.push_back({folder, ProfileChange::SETTINGS, settings});
    }
    return out;
}

}  // namespace vhmods

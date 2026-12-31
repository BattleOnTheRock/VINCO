// The fault report: what a fault is, how one is read out of a crash report or a script's error, how the faults of a session are kept, and the
// one text that is sent. No game, no file and no network in here: tests/faultstest.cpp includes it alone. The format is
// server/test-reports/FORMAT.md, the words are in fault_steps.h.
//
// The rule: every value is held against its list (fits) before it is kept and once more before it is sent. What does not fit is left out as
// a whole. So a damaged file, a mod of others or a name the player typed cannot put anything into a request.
#pragma once
#include "fault_steps.h"
#include "test_reports.h"  // sha256, stampOk, the limits

namespace vhfault {

enum class Kind { crash, script, guard, stall };
inline constexpr const char* kKinds[] = {"crash", "script", "guard", "stall"};
inline constexpr const char* kScriptCodes[] = {"nil", "call", "type", "args", "memory", "time", "other"};
inline constexpr const char* kStallCodes[] = {"250", "500", "1000", "3000"};
inline constexpr const char* kPrograms[] = {"menu", "hook", "studio", "game", "layer", "windows"};
inline constexpr size_t kStackMost = 12, kFaultsMost = 5, kKeptMost = 40;  // the last one: different faults of a running session, in memory
inline constexpr int kCountMost = 999;

struct Fault {
    Kind kind = Kind::guard;
    std::string code, at, native = "none", thread = "menu";
    std::vector<std::string> stack;
    int count = 1;
    Situation how;
    std::vector<Stepped> trail;
};
struct Session {
    std::string stamp;  // when it ran, as in the names of the logs. It stays on this PC
    std::string once;   // 16 hex letters by chance
    std::vector<Fault> faults;
};

// ---- does it fit? ---------------------------------------------------------------------------------------------------------------------------
inline bool isPlace(std::string_view s) {  // form P
    if (s == "other") return true;
    const size_t plus = s.find('+');
    return plus != std::string_view::npos && in(kPrograms, s.substr(0, plus)) && isHex(s.substr(plus + 1), 1, 8);
}
inline bool isScriptPlace(std::string_view s) {  // "taxi/main:212"
    const size_t slash = s.find('/'), colon = s.rfind(':');
    if (slash == std::string_view::npos || colon == std::string_view::npos || colon < slash) return false;
    const std::string_view line = s.substr(colon + 1);
    return isOwnMod(s.substr(0, slash)) && isWord(s.substr(0, slash)) && isWord(s.substr(slash + 1, colon - slash - 1)) && !line.empty() && line.size() <= 5 && line[0] != '0' && std::all_of(line.begin(), line.end(), digit);
}
inline bool fits(const Fault& f) {
    if (f.kind == Kind::crash ? !isHex(f.code, 8, 8) || !isPlace(f.at)
        : f.kind == Kind::script ? !in(kScriptCodes, f.code) || !isScriptPlace(f.at)
        : f.kind == Kind::guard  ? !in(kGuards, f.code) || f.at != f.code
                                 : !in(kStallCodes, f.code) || !isPlace(f.at))
        return false;
    if ((f.native != "none" && !isHex(f.native, 16, 16)) || (f.thread != "menu" && f.thread != "other") || f.stack.size() > kStackMost || !std::all_of(f.stack.begin(), f.stack.end(), isPlace) || f.count < 1 || f.count > kCountMost ||
        !fits(f.how) || f.trail.size() > kTrailMost)
        return false;
    ptrdiff_t before = 0;
    for (const Stepped& s : f.trail) {
        const ptrdiff_t ago = std::find_if(std::begin(kAgo), std::end(kAgo), [&](const char* a) { return s.ago == a; }) - std::begin(kAgo);
        if (!isStep(s.step) || ago == static_cast<ptrdiff_t>(std::size(kAgo)) || ago < before) return false;
        before = ago;
    }
    return true;
}
inline bool same(const Fault& a, const Fault& b) { return a.kind == b.kind && a.code == b.code && a.at == b.at; }
inline bool sameProgram(const Situation& a, const Situation& b) { return a.version == b.version && a.game == b.game && a.layer == b.layer; }  // a request says these once
inline bool fits(const Session& s) {
    if (!vhreports::stampOk(s.stamp) || !isHex(s.once, 16, 16) || s.faults.empty() || s.faults.size() > kFaultsMost) return false;
    for (size_t i = 0; i < s.faults.size(); ++i) {
        if (!fits(s.faults[i]) || !sameProgram(s.faults[i].how, s.faults[0].how)) return false;
        for (size_t k = 0; k < i; ++k)
            if (same(s.faults[k], s.faults[i])) return false;
    }
    return true;
}

// ---- the faults of a session --------------------------------------------------------------------------------------------------------------------
// The same fault again only counts: its steps and its situation are those of the first time. False: it does not fit, or there are too many.
inline bool add(std::vector<Fault>& all, const Fault& f) {
    if (!fits(f)) return false;
    for (Fault& o : all)
        if (same(o, f)) return o.count = std::min(kCountMost, o.count + f.count), true;
    if (all.size() >= kKeptMost && f.kind != Kind::crash) return false;
    return all.push_back(f), true;
}
// The five that go: a crash first, then by how often.
inline std::vector<Fault> chosen(std::vector<Fault> all) {
    std::stable_sort(all.begin(), all.end(), [](const Fault& a, const Fault& b) {
        const bool ca = a.kind == Kind::crash, cb = b.kind == Kind::crash;
        return ca != cb ? ca : a.count > b.count;
    });
    if (!all.empty()) all.erase(std::remove_if(all.begin(), all.end(), [first = all[0].how](const Fault& f) { return !sameProgram(f.how, first); }), all.end());
    if (all.size() > kFaultsMost) all.resize(kFaultsMost);
    return all;
}

// ---- the text that is sent -----------------------------------------------------------------------------------------------------------------------------
// Valid JSON with line breaks, so that a player can read the very thing. "": it does not fit, then nothing goes.
inline std::string json(const Session& s) {
    if (!fits(s)) return {};
    const auto q = [](const std::string& t) { return "\"" + t + "\""; };  // fits() let nothing through that would have to be written in another way
    std::string t = "{\n  \"format\": 1,\n  \"once\": " + q(s.once) + ",\n  \"menu\": " + q(s.faults[0].how.version) + ",\n  \"game\": " + q(s.faults[0].how.game) + ",\n  \"layer\": " + q(s.faults[0].how.layer) + ",\n  \"faults\": [";
    for (size_t n = 0; n < s.faults.size(); ++n) {
        const Fault& f = s.faults[n];
        const auto list = [&](const std::vector<std::string>& all) {
            std::string l = "[";
            for (size_t i = 0; i < all.size(); ++i) l += (i ? ", " : "") + q(all[i]);
            return l + "]";
        };
        t += std::string(n ? ", " : "") + "{\n    \"kind\": " + q(kKinds[static_cast<int>(f.kind)]) + ",\n    \"code\": " + q(f.code) + ",\n    \"at\": " + q(f.at) + ",\n    \"native\": " + q(f.native) + ",\n    \"thread\": " + q(f.thread) +
             ",\n    \"stack\": " + list(f.stack) + ",\n    \"count\": " + std::to_string(f.count) + ",\n    \"played\": " + q(f.how.played) + ",\n    \"state\": {";
        for (int i = 0; i < kStates; ++i) t += (i ? ", " : "") + q(stateFields()[static_cast<size_t>(i)].name) + ": " + q(f.how.state[i]);
        t += "},\n    \"mods\": " + list(f.how.mods) + ",\n    \"foreign\": " + q(f.how.foreign) + ",\n    \"trail\": [";
        for (size_t i = 0; i < f.trail.size(); ++i) t += std::string(i ? "," : "") + "\n      [" + q(f.trail[i].step) + ", " + q(f.trail[i].ago) + "]";
        t += f.trail.empty() ? "]\n  }" : "\n    ]\n  }";
    }
    t += "]\n}\n";
    return t.size() <= vhreports::kBodyMost ? t : std::string();
}

// ---- the same for the player, in words. This text is never sent. LABEL gives the row's text for its number, "" when it is not known. ---------------------
template <class Label>
inline std::string explained(const Session& s, Label&& label) {
    if (!fits(s)) return {};
    std::string t =
        "What the numbers and words in the file beside this one mean. This text is for you and is never sent.\r\n"
        "\"once\" is a number made by chance for this one request. It only keeps a request that is sent twice from being counted twice.\r\n";
    for (size_t n = 0; n < s.faults.size(); ++n) {
        const Fault& f = s.faults[n];
        t += "\r\nFault " + std::to_string(n + 1) + ": ";
        t += f.kind == Kind::crash    ? "the game went down (code " + f.code + ")"
             : f.kind == Kind::script ? "a script of ours had an error (kind: " + f.code + ")"
             : f.kind == Kind::guard  ? "the menu switched something off by itself, or found something that was not put back (" + f.code + ")"
                                      : "the menu held the game for at least " + f.code + " ms";
        t += ", " + std::to_string(f.count) + (f.count == 1 ? " time" : " times") + ", first seen after " + f.how.played + " minutes.\r\nThe place " + f.at + (f.kind == Kind::script ? " is a file of that mod and the line in it.\r\n" : f.kind == Kind::guard ? " says what it was.\r\n" : " is a program and how far into it.\r\n");
        t += "What you and the menu did before it, the oldest first:\r\n";
        for (const Stepped& one : f.trail) {
            const StepWord* const w = stepOf(one.step);
            std::string more;
            if (w->behind == Behind::row) more = label(static_cast<uint32_t>(std::strtoul(one.step.c_str() + 4, nullptr, 16)));
            else if (w->behind != Behind::nothing) more = one.step.substr(one.step.find(':') + 1);
            t += "  " + one.step + "   " + w->says + (more.empty() ? "" : ": " + more) + (one.ago == "5s" ? " (at most 5 seconds before)" : one.ago == "30s" ? " (at most 30 seconds before)" : one.ago == "5m" ? " (at most 5 minutes before)" : " (longer before)") + "\r\n";
        }
        if (f.trail.empty()) t += "  nothing was noted\r\n";
    }
    return t;
}

// ---- the file in the mod folder: sessions that wait for their next start ----------------------------------------------------------------------------------
inline std::string written(const std::vector<Session>& all) {
    std::string t = "# VINCO: faults of your last sessions, for the test reports. Fixed codes only. They go at a start of the game, or are deleted.\n";
    for (const Session& s : all) {
        if (!fits(s)) continue;
        t += "session=" + s.stamp + " " + s.once + "\n";
        for (const Fault& f : s.faults) {
            t += std::string("fault=") + kKinds[static_cast<int>(f.kind)] + " " + f.code + " " + f.at + " " + f.native + " " + f.thread + " " + std::to_string(f.count) + "\nstack=";
            for (size_t i = 0; i < f.stack.size(); ++i) t += (i ? " " : "") + f.stack[i];
            t += "\nhow=" + lineOf(f.how) + "\ntrail=";
            for (size_t i = 0; i < f.trail.size(); ++i) t += (i ? " " : "") + f.trail[i].step + "," + f.trail[i].ago;
            t += "\n";
        }
    }
    return t + "check=" + vhreports::sha256(t) + "\n";
}
inline std::vector<std::string> pieces(const std::string& s, char by) {
    std::vector<std::string> out;
    for (size_t at = 0; at < s.size();) {
        const size_t end = std::min(s.find(by, at), s.size());
        out.push_back(s.substr(at, end - at)), at = end + 1;
    }
    return out;
}
// False: cut off, changed by hand, or something in it is not of the lists. Then nothing in it counts.
inline bool read(const std::string& text, std::vector<Session>& out) {
    out.clear();
    constexpr size_t kLast = 6 + 64 + 1;  // check=<64>\n
    if (text.size() < kLast) return false;
    const std::string body = text.substr(0, text.size() - kLast);
    if (text.substr(body.size()) != "check=" + vhreports::sha256(body) + "\n") return false;
    std::vector<Session> all;
    for (const std::string& l : pieces(body, '\n')) {
        const size_t eq = l.find('=');
        if (l.empty() || l[0] == '#') continue;
        if (eq == std::string::npos) return false;
        const std::string key = l.substr(0, eq);
        const std::vector<std::string> v = pieces(l.substr(eq + 1), ' ');
        if (key == "session") {
            if (v.size() != 2 || all.size() >= vhreports::kWaitingMost) return false;
            all.push_back({v[0], v[1], {}});
            continue;
        }
        if (all.empty() || (key != "fault" && all.back().faults.empty())) return false;
        std::vector<Fault>& faults = all.back().faults;
        if (key == "fault") {
            const auto kind = v.size() == 6 ? std::find_if(std::begin(kKinds), std::end(kKinds), [&](const char* k) { return v[0] == k; }) : std::end(kKinds);
            if (kind == std::end(kKinds) || faults.size() >= kFaultsMost) return false;
            Fault f;
            f.kind = static_cast<Kind>(kind - std::begin(kKinds)), f.code = v[1], f.at = v[2], f.native = v[3], f.thread = v[4], f.count = std::atoi(v[5].c_str());
            faults.push_back(std::move(f));
        } else if (key == "stack") {
            faults.back().stack = v;
        } else if (key == "how") {
            if (!readSituation(l.substr(eq + 1), faults.back().how)) return false;
        } else if (key == "trail") {
            for (const std::string& one : v) {
                const size_t comma = one.find(',');
                if (comma == std::string::npos) return false;
                faults.back().trail.push_back({one.substr(0, comma), one.substr(comma + 1)});
            }
        } else {
            return false;
        }
    }
    if (!std::all_of(all.begin(), all.end(), [](const Session& s) { return fits(s); })) return false;
    return out = std::move(all), true;
}

// ---- out of a crash report of ours (hook/crash.cpp) -------------------------------------------------------------------------------------------------
// Only the four parts that are made of fixed words are read. False: they are not there (a report of an older hook, one that was cut off before
// them) or do not fit.
inline bool readCrash(const std::string& text, Fault& out) {
    const auto lineAt = [&](const char* front, size_t from = 0) -> std::pair<size_t, std::string> {
        const std::string f = std::string("\n") + front;
        const size_t at = text.find(f, from);
        if (at == std::string::npos) return {at, ""};
        const size_t start = at + f.size();
        return {start, text.substr(start, std::min(text.find_first_of("\r\n", start), text.size()) - start)};
    };
    Fault f;
    f.kind = Kind::crash;
    const auto [at, fault] = lineAt("Fault: ");
    const std::vector<std::string> v = pieces(fault, ' ');
    if (at == std::string::npos || v.size() != 4) return false;
    f.code = v[0], f.at = v[1], f.native = v[2], f.thread = v[3];
    const auto [howAt, how] = lineAt("Situation: ", at);
    if (howAt == std::string::npos || !readSituation(how, f.how)) return false;
    if (const size_t steps = lineAt("Steps before it, the newest last:", howAt).first; steps != std::string::npos) {
        size_t end = std::min(text.find('\n', steps), text.size());
        const size_t from = end = std::min(end + 1, text.size());
        while (text.compare(end, 2, "  ") == 0) end = std::min(text.find('\n', end), text.size() - 1) + 1;
        f.trail = trailOf(std::string_view(text).substr(from, end - from));
    }
    f.stack.push_back(f.at);
    for (const std::string& p : pieces(lineAt("Places:", at).second, ' ')) {
        if (p.empty() || (f.stack.size() == 1 && p == f.at)) continue;
        if (!isPlace(p) || f.stack.size() >= kStackMost) break;
        f.stack.push_back(p);
    }
    return fits(f) && (out = std::move(f), true);
}

// ---- out of the error of a script -----------------------------------------------------------------------------------------------------------------------
// What kind it is, from Lua's own words and the menu's. The words themselves go nowhere.
inline const char* scriptCode(std::string_view message) {
    const auto has = [&](const char* w) { return message.find(w) != std::string_view::npos; };
    return has("too much work in one go") ? "time" : has("not enough memory") ? "memory" : has("attempt to call") ? "call" : has("a nil value") || has("(nil)") || has("with nil") || has("nil with") ? "nil"
           : has("bad argument") || has("argument ") ? "args" : has("attempt to") || has("has no integer representation") || has("must be a number") ? "type" : "other";
}
// CHUNK as Lua names it: "taxi/main.lua", or "stage" for a file a mod loads by itself. FILES: those the mod came with in this build. The answer is
// a word made of one of them, or "": then the name could be anybody's.
inline std::string scriptFile(const std::string& mod, std::string_view chunk, const std::vector<std::string>& files) {
    if (chunk == mod + "/main.lua") return "main";
    for (const std::string& file : files) {
        const size_t slash = file.rfind('/');
        const std::string folder = slash == std::string::npos ? "" : file.substr(0, slash), name = file.substr(slash == std::string::npos ? 0 : slash + 1);
        const std::string part = folder.substr(folder.rfind('/') == std::string::npos ? 0 : folder.rfind('/') + 1);
        if (name.size() < 5 || name.compare(name.size() - 4, 4, ".lua") != 0) continue;
        if (chunk != name.substr(0, name.size() - 4) && !(name == "main.lua" && chunk == part)) continue;  // a part of a bundle is loaded under its own id
        std::string word(chunk);
        std::replace(word.begin(), word.end(), '_', '-');
        if (isWord(word)) return word;
    }
    return {};
}
// WHY: "taxi/main.lua:212: attempt to ..." and, behind a line break, Lua's own list of the calls. The first place in a file of the mod counts: an
// error in one of the menu's own functions is told where the mod called it. No such place: main:1.
inline Fault scriptFault(const std::string& mod, const std::string& why, const std::vector<std::string>& files) {
    Fault f;
    f.kind = Kind::script, f.at = mod + "/main:1";
    const std::vector<std::string> lines = pieces(why, '\n');
    f.code = scriptCode(lines.empty() ? std::string_view() : std::string_view(lines[0]));
    for (std::string l : lines) {
        l.erase(0, std::min(l.find_first_not_of(" \t"), l.size()));
        const size_t colon = l.find(':'), end = colon == std::string::npos ? colon : l.find(':', colon + 1);
        if (end == std::string::npos || end == colon + 1 || end - colon > 6 || l[colon + 1] == '0' || !std::all_of(l.begin() + static_cast<ptrdiff_t>(colon) + 1, l.begin() + static_cast<ptrdiff_t>(end), digit)) continue;
        const std::string file = scriptFile(mod, std::string_view(l).substr(0, colon), files);
        if (file.empty()) continue;
        f.at = mod + "/" + file + l.substr(colon, end - colon);
        break;
    }
    return f;
}
// A bundle of ours keeps an error of one of its parts to itself and only logs it: "better life: taxi: error 1: taxi:212: attempt to ...". The words
// behind "error:", or "" when the line is something else. Before the part's name only the bundle's own, never a text with spaces: that could be a player's.
inline std::string errorInLog(std::string line) {
    constexpr std::string_view bundle = "better life: ";
    if (line.compare(0, bundle.size(), bundle) == 0) line.erase(0, bundle.size());
    const size_t colon = line.find(": error");
    if (colon == std::string::npos || !colon || !isWord(std::string_view(line).substr(0, colon))) return {};
    size_t at = colon + 7;
    if (at < line.size() && line[at] == ' ') ++at;
    while (at < line.size() && digit(line[at])) ++at;
    return line.compare(at, 2, ": ") == 0 ? line.substr(at + 2) : std::string();
}

// The same out of a whole line of the mods' log, "Lua <folder of the mod>: <what it said>". FOLDER is only set when there is an error.
inline std::string errorOfMod(const std::string& line, std::string& folder) {
    if (line.compare(0, 4, "Lua ") != 0) return {};
    const size_t colon = line.find(": ");
    if (colon == std::string::npos) return {};
    std::string why = errorInLog(line.substr(colon + 2));
    if (!why.empty()) folder = line.substr(4, colon - 4);
    return why;
}

// A stall is a fault only while somebody plays. The game loads, the mods begin, the first pictures are made: that takes long at every start and on
// every PC, nobody notices it, and as a report it would use up the server's day (seen 2026-12-27: over a second, 5 s after the mods were loaded).
// PLAYED: ms in one piece on the screen "play".
inline constexpr unsigned long long kStallFrom = 10000;
inline bool stallCounts(const std::string& screen, unsigned long long played) { return screen == "play" && played >= kStallFrom; }
inline const char* stallCode(double ms) { return ms >= 3000 ? "3000" : ms >= 1000 ? "1000" : ms >= 500 ? "500" : ms >= 250 ? "250" : ""; }

}  // namespace vhfault

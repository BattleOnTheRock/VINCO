// How the last start of the game went, as far as VINCO_Launch.ini and the newest crash report say, and the wish to start without mods once.
// The launch screen asks before the game goes on (launch_trouble.h): whoever crashes while the mods load never gets as far as the menu, where
// "Which mod crashes the game?" is. Two lines of the file:
//   started=2026-12-31 14:03:11   when the game was last started, or handed over by the launch screen
//   handed=1                      the launch screen handed over, and the menu's script has not run since: the game was not reached
// Pure logic, no file and no game in here (tests/launchtest.cpp).
#pragma once
#include <atomic>
#include <cstddef>
#include <string>
#include <string_view>

namespace vhlastrun {

enum How { FINE, NOT_REACHED, CRASHED_EARLY, CRASHED_LATER };
constexpr long long kEarly = 5 * 60;  // seconds: loading takes one of these minutes, and the mods start behind it

// "2026-12-31 14:03:11" in seconds; only good for the distance between two of them. -1: this is no time.
inline long long secondsOf(std::string_view t) {
    if (t.size() != 19) return -1;
    constexpr std::string_view form = "0000-00-00 00:00:00";
    int n[6] = {}, at = 0;
    for (std::size_t i = 0; i < form.size(); ++i) {
        if (form[i] != '0') {
            if (t[i] != form[i]) return -1;
            ++at;
        } else if (t[i] < '0' || t[i] > '9') return -1;
        else n[at] = n[at] * 10 + (t[i] - '0');
    }
    if (n[1] < 1 || n[1] > 12 || n[2] < 1 || n[2] > 31 || n[3] > 23 || n[4] > 59 || n[5] > 60) return -1;
    const int y = n[0] - (n[1] <= 2 ? 1 : 0), m = n[1] + (n[1] <= 2 ? 12 : 0);  // the year begins in March: the odd day is its last one
    const long long days = 365LL * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + n[2];
    return days * 86400 + n[3] * 3600 + n[4] * 60 + n[5];
}
// HANDED, STARTED: the two lines as the last start left them. CRASHED: the time in the newest crash report, empty without one. A report from
// before the last start is an old story. Without STARTED (the first start with this version) nobody can tell.
inline How judge(bool handed, const std::string& started, const std::string& crashed) {
    const long long from = secondsOf(started), at = secondsOf(crashed);
    if (from >= 0 && at >= from) return handed || at - from <= kEarly ? CRASHED_EARLY : CRASHED_LATER;
    return handed ? NOT_REACHED : FINE;
}

// A line of the crash report ("Last action: Built-in > Taxi"), without its name; empty when it is not there or says nothing.
inline std::string lineOf(const std::string& report, std::string_view name) {
    std::size_t at = 0;
    if (report.rfind(name, 0) != 0) {
        at = report.find("\n" + std::string(name));
        if (at++ == std::string::npos) return {};
    }
    at += name.size();
    std::string out = report.substr(at, report.find_first_of("\r\n", at) - at);
    return out == "-" ? std::string() : out;
}

// "Without mods this time": written by the launch screen's thread before the game goes on, read where the mods are loaded (lua/mod_start.inc).
inline std::atomic<bool> g_withoutMods{false};

}  // namespace vhlastrun

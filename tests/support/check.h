// Counting checks for the test programs (header only, standard library only).
//   check("what must hold", condition, "detail");   ...   return vtest::finish("nametest");
// A detail that has to be as it is after the condition was tried (a condition that waits) is given as a function: it is asked for last, and
// only when the check failed. The compiler is free to work out a plain text first.
// Exit codes: 0 all passed or skipped, 1 something failed (a run without a single check counts as failed), 2 wrong usage.
// One thread checks: a test with threads collects first and checks after joining.
#pragma once
#include <cstdio>
#include <string>
#include <string_view>
#include <type_traits>

namespace vtest {

inline int passed = 0, failed = 0;

inline bool check(std::string_view what, bool ok, std::string_view detail = {}) {
    ++(ok ? passed : failed);
    std::string line = ok ? "pass  " : "FAIL  ";
    line += what;
    if (!ok && !detail.empty()) (line += "  -> ") += detail;
    line += '\n';
    std::fputs(line.c_str(), stdout);  // reaches the log at once: at_once.cpp
    return ok;
}

template <class F, class = std::enable_if_t<std::is_invocable_r_v<std::string, const F&>>>
bool check(std::string_view what, bool ok, const F& detail) { return check(what, ok, ok ? std::string() : std::string(detail())); }

inline int finish(std::string_view name) {
    const bool good = failed == 0 && passed > 0;
    std::string line(name);
    line += good ? ": PASS, " : ": FAIL, ";
    line += std::to_string(passed) + " passed, " + std::to_string(failed) + " failed";
    if (passed + failed == 0) line += " (nothing was checked)";
    std::puts(line.c_str());
    return good ? 0 : 1;
}

// For programs that need something this machine does not have. CTest shows the run as passed, the line says that nothing was tested.
inline int skip(std::string_view name, std::string_view why) {
    std::string line(name);
    (line += ": SKIPPED, nothing was tested: ") += why;
    std::puts(line.c_str());
    return 0;
}

}  // namespace vtest

using vtest::check;

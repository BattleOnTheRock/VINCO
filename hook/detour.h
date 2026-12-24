// VINCO: the detours of the hook. All go through detours() (inner.h); only detour.cpp knows the library behind it.
#pragma once
#include <algorithm>
#include <string>

#include "inner.h"

namespace vinco {

// What inner.h leaves open:
// - prepare() that refuses leaves *original as it was. A listed place stands in the list as off then, until its name is prepared with success.
// - commit() switches a place on only when the bytes are still the ones prepare() saw, and off only while our jump is what stands there: a
//   detour that somebody set over ours meanwhile stays, and so does ours below it, because taking ours away would take his with it.
//   Such a wish counts as failed. isOn() and list() always tell how it really is.
// - A wish to switch on a place that was refused counts as failed, too. A commit without a change stops nobody.
// - Places whose memory cannot be changed stay as they were; all others are switched, with one stop more.
// - forget() drops an open wish.

// "16 of 17 on, off: XInputGetState" out of what list() gives. For the log and the crash report.
inline std::string detourSummary(const std::string& list) {
    int on = 0, all = 0;
    std::string off;
    for (size_t at = 0, end; (end = list.find('\n', at)) != std::string::npos; at = end + 1) {
        const size_t tab = std::min(list.find('\t', at), end);
        ++all;
        if (list.compare(tab, 4, "\ton\t") == 0) ++on;
        else off += (off.empty() ? "" : ", ") + list.substr(at, tab - at);
    }
    return std::to_string(on) + " of " + std::to_string(all) + " on" + (off.empty() ? "" : ", off: " + off);
}

}  // namespace vinco

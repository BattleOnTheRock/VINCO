// VINCO_Settings.ini: the switches and choices of the menu. What its lines say, who may write over it, and when it is written by itself.
// No game, no window: tests/settingsfiletest.cpp includes this file alone.
#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "kept_file.h"
#include "row_names.h"
#include "text_core.h"

namespace vhsettings {

struct Value {
    int kind;  // 0 a switch, 1 a choice
    int value;
};
using Values = std::map<std::string, Value>;  // page title, \x1F, row label

// A line is kind, page, row and value with tabs between them; the last one of a row counts. A line that is not ours is skipped: it must
// never stop the rest. A row that got another name since then is found under its new one, and a switch that went into the Labs or out of them
// under both: what the file itself says about a row counts more. The name that no row has is never asked for.
inline Values valuesIn(textcore::Lines& lines) {
    Values out, across;
    for (std::string_view line; lines.next(line);) {
        const std::vector<std::string_view> c = textcore::cells(line);
        int value = 0;
        if (c.size() != 4 || (c[0] != "toggle" && c[0] != "choice") || !textcore::wholeNumber(c[3], value)) continue;
        const std::string row = newRowLabel(std::string(c[2]), &value), page = std::string(c[1]) + '\x1f';
        out[page + row] = {c[0] == "toggle" ? 0 : 1, value};
        if (c[0] != "toggle" || row.empty()) continue;
        const std::string other = rownames::acrossLabs(row, &value);
        across[page + other] = {0, value};
    }
    out.insert(across.begin(), across.end());
    return out;
}

// Where the rows keep their values (that stays when a page is built anew), and the values, in the order of the pages.
using Stands = std::vector<std::pair<const void*, int>>;
// The rows that stand differently NOW: what the player set in between. One that has come or gone since BEFORE is none.
inline std::vector<const void*> changed(const Stands& before, const Stands& now) {
    std::vector<const void*> out;
    if (now == before) return out;
    const std::map<const void*, int> was(before.begin(), before.end());
    for (const auto& [row, value] : now)
        if (const auto it = was.find(row); it != was.end() && it->second != value) out.push_back(row);
    return out;
}

// The file itself. It belongs to the player, and other programs write it as well (an editor, a copy from another computer): what stands in
// it and is not known here is never written over.
class File {
public:
    // unread() afterwards: another program holds it, and there are no lines.
    textcore::Lines read(const std::filesystem::path& path) {
        const Time before = timeOf(path);  // what somebody writes while we read is new again
        textcore::Lines lines = file_.read(path);
        if (!file_.unread()) known_ = before;
        since_ = 0;
        return lines;
    }
    bool unread() const { return file_.unread(); }
    // There is something in the file that is not known here: it could not be read yet, or somebody else has written it since then.
    bool behind(const std::filesystem::path& path) const {
        if (unread()) return true;
        const Time now = timeOf(path);
        return now != Time{} && now != known_ && !ours(path, now);
    }
    // The whole file, or false and the old one stays: it is behind, or it cannot be written now.
    bool write(const std::filesystem::path& path, const std::string& text) {
        if (behind(path) || !file_.write(path, text)) return false;
        known_ = timeOf(path);
        since_ = 0;
        return true;
    }
    // For whoever looks a few times a second: is it time to read it? One that was held once a second, one that somebody else wrote as soon
    // as it has stayed the same for half a second.
    bool due(const std::filesystem::path& path, uint64_t now) {
        if (unread()) {
            if (now < again_) return false;
            again_ = now + 1000;
            return true;
        }
        const Time time = timeOf(path);
        if (time == Time{} || time == known_ || ours(path, time)) return since_ = 0, false;
        if (!since_ || time != seen_) return seen_ = time, since_ = now, false;
        return now - since_ >= 500;
    }

private:
    using Time = filecore::Time;
    static bool ours(const std::filesystem::path& path, Time time) {  // written by a thread of ours, or going to be
        filecore::Behind* const behind = filecore::g_behind;
        return behind && behind->ours(path, time);
    }
    static Time timeOf(const std::filesystem::path& path) {  // Time{}: not there. A held file has its time all the same
        std::error_code ec;
        const Time time = std::filesystem::last_write_time(path, ec);
        return ec ? Time{} : time;
    }
    KeptFile file_;
    Time known_{}, seen_{};
    uint64_t since_ = 0, again_ = 0;
};

// When the rows are written by themselves: three seconds after the last change. A write that does not work is tried again, three seconds
// later and then less and less often, once a minute at last: each try costs the game some milliseconds. ROWS: a number made of all values.
class KeepClock {
public:
    bool due(uint64_t rows, uint64_t now) {
        if (!begun_) {
            // After a load the menu itself still sets a row or two. What stands when that is over is what the file says, without a write.
            // Not so when the player has set one: then there is something to write, and nothing to wait for.
            if (!since_) since_ = now;
            if (!owed_ && now - since_ < kSettles) return false;
            begun_ = true, saved_ = seen_ = rows;
        }
        if (!owed_ && rows == saved_) return seen_ = rows, at_ = 0, false;
        if (rows != seen_ || !at_) seen_ = rows, at_ = now + patience_, missed_ = 0;
        return now >= at_;
    }
    void hurry() { patience_ = 0, at_ = 0; }  // the end is near: what waits is due at the next look, and what is changed after it as well
    void owe() { owed_ = true; }  // the player has set a row before the first look, or the file came late: the rows differ from the file
    void settled(uint64_t rows) { owed_ = false, at_ = 0, missed_ = 0, saved_ = seen_ = rows; }  // the file is to be gone: as the rows stand now they are nothing to write
    // The menu itself has set a row, BEFORE it stood otherwise. That is nothing to write; what waits to be written still does.
    void menuSet(uint64_t before, uint64_t rows) {
        if (!owed_ && before == saved_) settled(rows);
    }
    bool begun() const { return begun_; }
    // After due(): did the write work? The answer: is it the first one in a row that did not?
    bool wrote(bool good, uint64_t now) {
        if (good) return saved_ = seen_, owed_ = false, at_ = 0, false;
        at_ = now + (std::min)(uint64_t{3000} << (std::min)(missed_, 5), uint64_t{60000});
        return missed_++ == 0;
    }

private:
    static constexpr uint64_t kSettles = 12000;
    bool begun_ = false, owed_ = false;
    uint64_t since_ = 0, saved_ = 0, seen_ = 0, at_ = 0, patience_ = 3000;
    int missed_ = 0;
};

}  // namespace vhsettings

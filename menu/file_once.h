// What was made of a file is kept while the file is the same one: same path, time and size, and not older than KEEP milliseconds
// (code review C11, 2026-12-26: the first page of a mod is built anew with every change of one of its rows, and read guide.txt each time).
// A file that is not there is remembered as that. No game. Tested by tests/fileoncetest.cpp.
#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <system_error>

namespace vhonce {

inline std::uint64_t nowMs() {  // a clock that only goes forward, for `now` below
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

struct Stamp {
    std::filesystem::path path;
    std::filesystem::file_time_type time{};
    std::uintmax_t size = 0;
    bool there = false, looked = false;
    std::uint64_t at = 0;
    // True: what was read after the last false still holds. False: read it now, the file was looked at.
    bool fresh(const std::filesystem::path& file, std::uint64_t now, std::uint64_t keep = 30000) {
        std::error_code e1, e2;
        const auto timeNow = std::filesystem::last_write_time(file, e1);
        const std::uintmax_t sizeNow = std::filesystem::file_size(file, e2);
        const bool thereNow = !e1 && !e2;
        const bool same = looked && path == file && there == thereNow && (!thereNow || (time == timeNow && size == sizeNow)) && now - at < keep;
        if (same) return true;
        path = file, time = thereNow ? timeNow : std::filesystem::file_time_type{}, size = thereNow ? sizeNow : 0, there = thereNow, looked = true, at = now;
        return false;
    }
};

}  // namespace vhonce

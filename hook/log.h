// VINCO: the log files of a run. say(), sayText(), runFile() and logPath() stand in inner.h.
#pragma once
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace vinco {

// Start thread, once logFolder() is known and before the first line: opens VINCOHook_<date>_<time>.log. False: there is no log, all else works.
// The time in the names of all files of this run is `loaded`, null: now.
bool openLog(const SYSTEMTIME* loaded = nullptr);

inline std::string utf8Of(std::wstring_view text) {  // for paths in a line: %ls loses every letter that is not plain ASCII
    const int length = static_cast<int>(text.size());
    const int need = length ? WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr) : 0;
    std::string out(static_cast<size_t>(std::max(need, 0)), '\0');
    if (need > 0) WideCharToMultiByte(CP_UTF8, 0, text.data(), length, out.data(), need, nullptr, nullptr);
    return out;
}

// Text put together without the C runtime and without memory, because in a crash both may be in any state. It is always closed with a 0;
// what does not fit is left out.
class PlainText {
public:
    PlainText(char* buffer, size_t size) : at_(buffer), size_(size) {
        if (size_) *at_ = 0;
    }

    PlainText& add(char letter) {
        if (used_ + 1 < size_) at_[used_++] = letter, at_[used_] = 0;
        return *this;
    }
    PlainText& add(const char* text) {  // null: nothing
        while (text && *text) add(*text++);
        return *this;
    }
    PlainText& add(const wchar_t* text) {  // becomes UTF-8
        for (; text && *text; ++text) {
            uint32_t c = static_cast<uint16_t>(*text);
            if (c >= 0xD800 && c < 0xDC00 && text[1] >= 0xDC00 && text[1] < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (*++text - 0xDC00u);
            const int more = c < 0x80 ? 0 : c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
            if (used_ + static_cast<size_t>(more) + 1 >= size_) break;  // whole letters only
            constexpr uint8_t kLead[] = {0, 0xC0, 0xE0, 0xF0};
            add(static_cast<char>(kLead[more] | c >> (6 * more)));
            for (int i = more - 1; i >= 0; --i) add(static_cast<char>(0x80 | (c >> (6 * i) & 0x3F)));
        }
        return *this;
    }
    PlainText& number(uint64_t value, int digits = 1) {  // at least so many digits, zeros in front
        char text[20];
        int n = 0;
        do text[n++] = static_cast<char>('0' + value % 10), value /= 10;
        while (value);
        for (int i = n; i < digits; ++i) add('0');
        while (n) add(text[--n]);
        return *this;
    }
    PlainText& hex(uint64_t value, int digits = 1) {  // upper case, no 0x
        int n = 16;
        while (n > 1 && n > digits && !(value >> (4 * (n - 1)))) --n;
        while (n--) add("0123456789ABCDEF"[value >> (4 * n) & 15]);
        return *this;
    }

    size_t size() const { return used_; }

private:
    char* at_;
    size_t size_, used_ = 0;
};

namespace test {
void holdLogLock();  // as if a thread had died while it wrote a line
void giveLogLock();  // the same thread: it was only slow
bool logLockIsFree();
}

}  // namespace vinco

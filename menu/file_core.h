// A whole file read, a whole file written. No game, no window: tests/helperstest.cpp includes this file alone.
// Both work on any thread. Texts are bytes: nothing is changed at line ends.
#pragma once
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

#include <io.h>
#include <share.h>

namespace filecore {

enum class Read {
    done,      // the text is there (an empty file is a text too)
    notThere,  // no such file or folder
    held,      // it is there, but cannot be read now: whoever wants to change the file must leave it alone
    tooBig     // more bytes than wanted, or than there is memory for
};

struct Closer {
    void operator()(std::FILE* f) const { std::fclose(f); }
};

using Time = std::filesystem::file_time_type;

// Whoever writes files while the caller goes on (late_writer.cpp). The flush of a write waits for the disk: a few milliseconds, or half a
// minute when the disk is busy, and in the game's script thread all scripts of the game would stand still for as long. A test has none.
struct Behind {
    virtual bool write(const std::filesystem::path& path, const std::string& text) = 0;  // false: it is plain already now that it cannot be done
    virtual bool waits(const std::filesystem::path& path, std::string& text) = 0;        // true: this text is taken, but not on the disk yet
    virtual bool ours(const std::filesystem::path& path, Time time) = 0;                 // the file has this time from us, or gets a new one soon
    virtual void settle(const std::filesystem::path& path) = 0;                          // back when it is written, or cannot be. Empty: all files
    virtual void drop(const std::filesystem::path& path) = 0;                            // no longer wanted, and nobody writes there any more
    virtual bool finish(unsigned most) = 0;  // the last look at everything, see below. False: not over after so many ms

protected:
    ~Behind() = default;
};
inline std::atomic<Behind*> g_behind{nullptr};

// Before anybody asks the disk itself for files that writeSoon may still have on the way: to list, copy, rename or remove them.
inline void settle(const std::filesystem::path& path = {}) {
    if (Behind* const behind = g_behind) behind->settle(path);
}
// Before the program is ended by us: what writeSoon has said yes to comes to the disk, also when a virus scanner holds the file for a moment.
// From now on every write is done by whoever asks for it. False: not over after so many ms.
inline bool finish(unsigned most) {
    Behind* const behind = g_behind;
    return !behind || behind->finish(most);
}
// Before a file goes for good: nothing that is still on its way, or could not be written yet, may bring it back.
inline void forget(const std::filesystem::path& path) {
    if (Behind* const behind = g_behind) behind->drop(path);
}

// Everything in the file, or nothing: `text` is empty unless the answer is `done`. Throws nothing: a file without end is an answer too.
inline Read readWhole(const std::filesystem::path& path, std::string& text, std::size_t most = static_cast<std::size_t>(-1)) {
    text.clear();
    if (path.empty()) return Read::notThere;
    try {
        if (Behind* const behind = g_behind; behind && behind->waits(path, text)) return text.size() <= most ? Read::done : (text.clear(), Read::tooBig);
    } catch (const std::exception&) {
        return text.clear(), Read::tooBig;
    }
    _set_doserrno(0);
    const std::unique_ptr<std::FILE, Closer> file(_wfsopen(path.c_str(), L"rb", _SH_DENYNO));  // closed on every way out
    std::FILE* const f = file.get();
    if (!f) {
        const unsigned long why = _doserrno;                     // the number of Windows, finer than errno
        return why == 2 || why == 3 ? Read::notThere : Read::held;  // file not found, folder not found
    }
    bool tooBig = false;
    try {
        if (const long long size = _filelengthi64(_fileno(f)); size > 0) {
            if (static_cast<unsigned long long>(size) > most) return Read::tooBig;
            text.reserve(static_cast<std::size_t>(size));
        }
        char piece[16384];
        while (const std::size_t n = std::fread(piece, 1, sizeof piece, f)) {
            if (n > most - text.size()) { tooBig = true; break; }  // it grew while we read
            text.append(piece, n);
        }
    } catch (const std::exception&) {  // bad_alloc or length_error of the text: no room for it
        tooBig = true;
    }
    const bool broken = std::ferror(f) != 0;  // for example a part that another program has locked
    if (!broken && !tooBig) return Read::done;
    std::string().swap(text);  // gives the memory back as well
    return tooBig ? Read::tooBig : Read::held;
}

// writeWhole without a look at what else is on its way there. WRITTEN gets the time that the file has from now on.
inline bool writeNow(const std::filesystem::path& path, const std::string& text, Time* written = nullptr) {
    if (path.empty()) return false;
    std::filesystem::path part = path;
    part += L".part";
    std::FILE* f = _wfsopen(part.c_str(), L"wb", _SH_DENYRW);
    if (!f) return false;  // not ours, so it is not ours to remove either
    bool good = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    good = std::fflush(f) == 0 && good;
    good = good && _commit(_fileno(f)) == 0;
    good = std::fclose(f) == 0 && good;
    std::error_code ec;
    if (good && written) *written = std::filesystem::last_write_time(part, ec);  // it keeps this time under its new name
    if (good) {
        std::filesystem::rename(part, path, ec);
        // A virus scanner or an editor may hold the old file for a moment. Two more looks, 10 ms apart, are cheaper than lost settings.
        for (int again = 0; ec && again < 2; ++again) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            std::filesystem::rename(part, path, ec);
        }
        good = !ec;
    }
    if (!good) std::filesystem::remove(part, ec);
    return good;
}

// The whole text or nothing: it goes to a new file beside the target (its name and ".part"), is flushed to the disk and then takes the
// target's place in one step. False when a step fails: the old file is as it was, the new one is gone. Makes no folder.
// A ".part" that is found later is rubbish of a crash. While one thread writes, a second write to the same target answers false.
// It is on the disk when this comes back. For whoever may wait, and for a file that somebody else opens right afterwards.
inline bool writeWhole(const std::filesystem::path& path, const std::string& text) {
    if (Behind* const behind = g_behind) behind->drop(path);  // or an older text would come over this one
    return writeNow(path, text);
}

// The same without waiting for the disk, for everything that is written in the game's script thread or while a window keeps the keys from
// the game. readWhole gives the new text from now on. False: nothing will be written, the old file stays. What fails later is tried again.
inline bool writeSoon(const std::filesystem::path& path, const std::string& text) {
    Behind* const behind = g_behind;
    return behind ? behind->write(path, text) : writeNow(path, text);
}

// ---- A name from outside as one step of a path ------------------------------------------------------------------------------------
// Out of a file somebody may have written by hand or got from somebody else, or typed by the player. Windows reads more out of a name
// than stands in it: "..", a drive or a stream behind a colon, the devices CON, NUL, COM1 ... whatever follows their first dot
// ("nul.txt" is the device), and it drops dots and blanks at the end, so that two names mean one file.
inline bool deviceName(std::string_view name) {
    std::string stem(name.substr(0, std::min(name.find_first_of(".:"), name.size())));
    while (!stem.empty() && stem.back() == ' ') stem.pop_back();
    for (char& c : stem) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
    for (const char* device : {"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$"})
        if (stem == device) return true;
    if (stem.compare(0, 3, "COM") != 0 && stem.compare(0, 3, "LPT") != 0) return false;
    const std::string_view number = std::string_view(stem).substr(3);  // 0 to 9, and the raised 1, 2 and 3 of Latin-1
    return (number.size() == 1 && number[0] >= '0' && number[0] <= '9') || number == "\xC2\xB9" || number == "\xC2\xB2" || number == "\xC2\xB3";
}
// May NAME be one step below a folder of ours: a folder or a file right in it, and nothing else?
inline bool oneStep(std::string_view name) {
    if (name.empty() || name.size() > 765 || name == "." || name == ".." || name.back() == '.' || name.back() == ' ') return false;  // 255 letters of Windows
    for (const char c : name)
        if (static_cast<unsigned char>(c) < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
    return !deviceName(name);
}
// A name the player typed, made the name of a file: what Windows does not take becomes _, dots and blanks at the end go, a device gets a _
// in front, and it is cut at MOST bytes between two letters. Empty: nothing of it is left. The answer is one step (oneStep).
inline std::string asFileName(std::string name, std::size_t most = 80) {
    for (char& c : name)
        if (static_cast<unsigned char>(c) < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = '_';
    if (name.size() > most) {
        std::size_t cut = most;  // the first byte that goes: when it is the rest of a letter of several bytes, the whole letter goes
        while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;
        name.resize(cut);
    }
    while (!name.empty() && (name.back() == '.' || name.back() == ' ')) name.pop_back();
    return deviceName(name) ? "_" + name : name;
}

}  // namespace filecore

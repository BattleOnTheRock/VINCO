// A small file of the player's own things (pins, looks, keys of rows, places of the widgets) that is read once and written whole.
// No game, no window: tests/keptfiletest.cpp includes this file alone.
#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include "file_core.h"
#include "text_core.h"

// It is there, but another program holds it at the start: then the menu has none of its lines, and to write would take them all away.
// So it is left alone until it was read, for most of them at the next start. A file that is not there is no obstacle: it is made by the first write.
class KeptFile {
public:
    textcore::Lines read(const std::filesystem::path& path) {
        textcore::Lines lines(path);
        unread_ = !lines.opened() && lines.state() != filecore::Read::notThere;
        return lines;
    }
    // For a file that is read when somebody asks for it: TAKE gets each line once, without empty ones and notes (#). False: another
    // program holds the file, and the next call tries again.
    template <class Take> bool read(const std::filesystem::path& path, Take take) { return readBy(&textcore::Lines::next, path, take); }
    // The same for a list whose lines begin with a name the player typed (textcore::nameToStart, nextNamed).
    template <class Take> bool readNamed(const std::filesystem::path& path, Take take) { return readBy(&textcore::Lines::nextNamed, path, take); }
    bool known() const { return known_; }  // read by one of the two above
    bool asked() const { return known_ || unread_; }  // it was tried at least once: for whoever shows the list in every frame
    bool write(const std::filesystem::path& path, const std::string& text) const { return !unread_ && !cut_ && filecore::writeSoon(path, text); }
    bool unread() const { return unread_; }
    // A list with a most: the reader took fewer lines than the file holds. To write would take the others away, as with a file that
    // was held, so it is left alone until the next start finds it shorter.
    void leftOut() { cut_ = true; }
    bool cut() const { return cut_; }

private:
    template <class Take> bool readBy(bool (textcore::Lines::*next)(std::string_view&), const std::filesystem::path& path, Take& take) {
        if (known_) return true;
        textcore::Lines lines = read(path);
        if (unread_) return false;
        known_ = true;
        for (std::string_view line; (lines.*next)(line);) take(line);
        return true;
    }

    bool unread_ = false, known_ = false, cut_ = false;
};

// The copy of such a file from before a test that writes into it as well. Is it there at the next start, the test did not come to its end and
// the copy takes the file's place. So it goes as soon as the player's own text is on the disk again, and not before.
class CopyBeside {
public:
    bool make(const std::filesystem::path& copy, const std::string& text) { return goes_ = false, filecore::writeWhole(copy, text); }
    void mayGo() { goes_ = true, look(); }
    bool goes() const { return goes_; }  // it is to go, but is still there
    void look() { next_ = 0, wait_ = 500; }  // the file gets a new text: the next tick looks at once
    // For each tick. TEXT is what the file is to hold; when nobody is writing it, that is tried again, less and less often.
    void tick(const KeptFile& file, const std::filesystem::path& path, const std::string& text, const std::filesystem::path& copy, uint64_t now) {
        if (!goes_ || now < next_) return;
        next_ = now + wait_;
        std::string there;
        if (filecore::Behind* const behind = filecore::g_behind; behind && behind->waits(path, there)) return;  // the thread tries by itself
        if (filecore::readWhole(path, there) == filecore::Read::done && there == text) {
            std::error_code ec;
            std::filesystem::remove(copy, ec);
            goes_ = static_cast<bool>(ec);
        } else file.write(path, text);
        wait_ = (std::min)(wait_ * 2, uint64_t{60'000});
    }

private:
    bool goes_ = false;
    uint64_t next_ = 0, wait_ = 500;
};

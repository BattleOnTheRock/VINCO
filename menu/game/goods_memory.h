// How the lists of the game are read (goods.cpp, carparts.cpp): whole blocks through a guarded copy, a little in each tick, everything
// checked before it is believed. The memory is handed in, so a test can put a made-up one in the place of the game.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace vinco::goods {

enum class State { waiting, reading, ready, off };

struct Memory {
    bool (*known)();                                               // a build whose addresses we know
    uint64_t (*place)(uint32_t rva);
    bool (*copy)(uint64_t address, void* out, std::size_t bytes);  // false: cannot be read
    uint64_t (*micros)();                                          // a clock
    std::string (*words)(uint32_t text);                           // "" when there are none (yet)
    bool (*waiting)(uint32_t text);                                // ask again in a moment
    void (*want)(const std::vector<uint32_t>& texts);
    unsigned (*changes)();                                         // another number: the language has changed
};
const Memory& memory();             // the game, or what a test has put there
void useMemory(const Memory* own);  // for tests, before startAnew() of the lists; null: the game again

template <class T>
T at(const void* block, std::size_t offset) {
    T value;
    std::memcpy(&value, static_cast<const uint8_t*>(block) + offset, sizeof value);
    return value;
}
constexpr bool plausible(uint64_t pointer) { return pointer >= 0x10000 && pointer <= 0x00007FFFFFFEFFFF; }
constexpr uint32_t kLongestList = 4096;  // entries of one list inside an entry; more is not a list of the game

// Copies a list of `count` entries behind `pointer`. An empty list is fine; false: too long, no pointer, or a fault.
bool copyList(uint64_t pointer, uint32_t count, std::size_t bytesEach, std::vector<uint8_t>& out, uint32_t most = kLongestList);

// The time the lists may use in one tick, all of them together. A single step stays far below the reserve that is left.
constexpr uint64_t kSlice = 1500;  // microseconds of the 2,000 that are allowed
uint64_t sliceLeft(uint64_t now);     // of this tick, for one who reads something beside the lists
void sliceUsed(uint64_t micros);

// Sorts a little at a time; equal entries keep their order. step() answers true when the whole is in order.
template <class T, class Less>
class SlowSort {
public:
    void start(std::vector<T>& list) {
        list_ = &list, spare_.clear(), width_ = 0, at_ = 0, merging_ = false;
        if (std::is_sorted(list.begin(), list.end(), Less{})) list_ = nullptr;
    }
    bool step() {
        if (!list_) return true;
        std::vector<T>& v = *list_;
        if (!width_) {  // runs first
            const std::size_t end = std::min(at_ + kRun, v.size());
            std::stable_sort(v.begin() + d(at_), v.begin() + d(end), Less{});
            if ((at_ = end) >= v.size()) width_ = kRun, at_ = 0, spare_.reserve(v.size());
            return false;
        }
        if (width_ >= v.size()) {
            list_ = nullptr, spare_ = {};
            return true;
        }
        if (!merging_) {
            left_ = at_, leftEnd_ = right_ = std::min(at_ + width_, v.size()), rightEnd_ = std::min(at_ + 2 * width_, v.size());
            merging_ = true;
        }
        for (std::size_t n = 0; n < kMoves && (left_ < leftEnd_ || right_ < rightEnd_); ++n) {
            const bool takeRight = left_ >= leftEnd_ || (right_ < rightEnd_ && Less{}(v[right_], v[left_]));
            spare_.push_back(std::move(v[takeRight ? right_++ : left_++]));
        }
        if (left_ < leftEnd_ || right_ < rightEnd_) return false;
        merging_ = false;
        if ((at_ = rightEnd_) >= v.size()) v.swap(spare_), spare_.clear(), at_ = 0, width_ *= 2;
        return false;
    }

private:
    static constexpr std::size_t kRun = 256, kMoves = 4096;
    static std::ptrdiff_t d(std::size_t n) { return static_cast<std::ptrdiff_t>(n); }
    std::vector<T>* list_ = nullptr;
    std::vector<T> spare_;
    std::size_t width_ = 0, at_ = 0, left_ = 0, leftEnd_ = 0, right_ = 0, rightEnd_ = 0;
    bool merging_ = false;
};

// One list of the game and its life: wait until the player is there, read in steps, start again after a bad round, rest after three
// of them until the next load, and look now and then whether the game has made its list anew.
class LiveList {
public:
    enum class Go {
        on,     // the next step may follow at once
        rest,   // enough for this tick: a large copy was made or comes next, or the words are still being looked up
        done,
        later,  // the game has not loaded its list yet
        bad     // this round is lost, see fail()
    };

    void tick(uint64_t now, bool inWorld);  // script thread
    State state(int* percent, std::string* why) const;
    void startAnew();                       // for tests: as at the start of the program

protected:
    ~LiveList() = default;
    explicit LiveList(const char* name) : name_(name) {}
    // fail(why) is for the log; the player gets one sentence out of four, which are translated.
    virtual void begin() = 0;                       // throws away what was half read
    virtual Go step() = 0;                          // a tenth of a millisecond, not more
    virtual void publish() = 0;                     // it is complete, and the game has not touched it meanwhile
    // Where and how long the list is, as one number. on: it is there; later: not yet; bad: that cannot be read, see fail().
    virtual Go mark(uint64_t& sum) = 0;
    virtual std::string result() const = 0;         // for the log when it is there
    virtual void keep(uint64_t now, uint64_t end) = 0;  // while it is there, until the clock says `end`
    virtual void forget() = 0;                      // startAnew()
    Go fail(std::string why) {
        fault_ = std::move(why);
        return Go::bad;
    }
    // A single entry or a table beside the main one that cannot be read costs the round like any other fault: a moment later all of it is
    // there. In the last round the list comes without it, because most of it is worth having. partial_ says so, and the next load tries again.
    bool lastRound() const { return bad_ + 1 >= kRounds; }
    bool partial_ = false;
    int percent_ = 0;

private:
    void endRound(Go how, uint64_t now);
    std::string sentence() const;
    static constexpr int kRounds = 3;  // bad ones in a row, then it rests
    const char* const name_;
    State state_ = State::waiting;
    std::string why_ = "The game has not loaded its list yet", fault_;
    uint64_t next_ = 0, look_ = 0, mark_ = 0, micros_ = 0, longest_ = 0;
    int bad_ = 0, ticks_ = 0;
    bool there_ = false, going_ = false, wasIn_ = false;
};

}  // namespace vinco::goods

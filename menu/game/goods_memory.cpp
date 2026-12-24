#include "goods_memory.h"
#include <windows.h>
#include "../host.h"
#include "image.h"
#include "texts.h"

namespace vinco::goods {
namespace {

constexpr uint64_t kFirst = 3000, kAskAgain = 1000, kNextRound = 2000, kLook = 10000;  // milliseconds

const Memory kGame = {
    image::known,
    image::place,
    image::copyOut,
    [] {
        static const uint64_t rate = [] {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            return static_cast<uint64_t>(f.QuadPart);
        }();
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        const uint64_t n = static_cast<uint64_t>(t.QuadPart);
        return n / rate * 1000000 + n % rate * 1000000 / rate;
    },
    texts::words,
    texts::waiting,
    texts::want,
    texts::changes,
};
const Memory* g_memory = &kGame;
uint64_t g_tick = 0, g_used = 0;  // the tick, and the microseconds one of the lists has used in it

}  // namespace

const Memory& memory() { return *g_memory; }
void useMemory(const Memory* own) { g_memory = own ? own : &kGame; }

bool copyList(uint64_t pointer, uint32_t count, std::size_t bytesEach, std::vector<uint8_t>& out, uint32_t most) {
    out.clear();
    if (!count) return true;
    if (count > most || !plausible(pointer)) return false;
    out.resize(count * bytesEach);
    return memory().copy(pointer, out.data(), out.size());
}

uint64_t sliceLeft(uint64_t now) {
    if (now != g_tick) g_tick = now, g_used = 0;
    return g_used >= kSlice ? 0 : kSlice - g_used;
}
void sliceUsed(uint64_t micros) { g_used += micros; }

void LiveList::tick(uint64_t now, bool inWorld) {
    const Memory& m = memory();
    if (!m.known()) {
        if (!there_) state_ = State::off, why_ = "This version of the game is not known to the menu";
        return;
    }
    if (!inWorld) {
        wasIn_ = false;  // a load, a film: a half-read list waits
        return;
    }
    const uint64_t left = sliceLeft(now);
    if (!left) return;  // the other list needed it all
    const uint64_t start = m.micros(), end = start + left;
    struct Used {
        const Memory& m;
        const uint64_t start;
        ~Used() { g_used += m.micros() - start; }
    } const used{m, start};
    if (!wasIn_) {
        wasIn_ = true;
        if (bad_ >= kRounds || (partial_ && !going_)) bad_ = 0, mark_ = 0;  // it has rested until this load
        if (!going_) next_ = now + kFirst;
        look_ = now + kFirst;
    }
    if (!going_) {
        if (there_) keep(now, end);
        if (there_ || bad_ >= kRounds) {
            if (now < look_) return;
            look_ = now + kLook;
            uint64_t is = 0;
            if (mark(is) != Go::on || (is == mark_ && (!bad_ || bad_ >= kRounds))) return;
            if (is != mark_) bad_ = 0;  // the game has made its list anew; else a round for the new one was lost
            next_ = now;
        }
        if (now < next_) return;
        partial_ = false;
        begin();
        percent_ = 0, ticks_ = 0, micros_ = 0, longest_ = 0;
        if (const Go there = mark(mark_); there != Go::on) {
            mark_ = 0;
            endRound(there, now);
            return;
        }
        going_ = true;
        if (!there_) state_ = State::reading, why_.clear();
    }
    ++ticks_;
    Go go;
    do go = step();
    while (go == Go::on && m.micros() < end);
    const uint64_t took = m.micros() - start;
    micros_ += took, longest_ = std::max(longest_, took);
    if (go != Go::on && go != Go::rest) endRound(go, now);
}

void LiveList::endRound(Go how, uint64_t now) {
    going_ = false;
    if (how == Go::done) {
        uint64_t is = 0;
        const Go there = mark(is);
        if (there == Go::bad) how = there;
        else if (there != Go::on || is != mark_) how = fail("the game changed it while it was read");
    }
    if (how == Go::done) {
        publish();
        there_ = true, bad_ = 0, percent_ = 100, state_ = State::ready, why_.clear(), look_ = now + kLook;
        char line[200];
        snprintf(line, sizeof line, " (%d ticks, %.1f ms together, %.1f ms at most in one)", ticks_, static_cast<double>(micros_) / 1000.0, static_cast<double>(longest_) / 1000.0);
        host::logLine(std::string("VINCO: ") + name_ + " read from the game: " + result() + line);
        return;
    }
    if (how == Go::later) {
        next_ = now + kAskAgain;
        if (!there_) state_ = State::waiting, why_ = "The game has not loaded its list yet";
        return;
    }
    ++bad_, next_ = now + kNextRound, look_ = now + kLook;
    host::logLine(std::string("VINCO: ") + name_ + " not read, round " + std::to_string(bad_) + " of " + std::to_string(kRounds) + ": " + fault_);
    if (there_) return;  // the old list stays
    state_ = bad_ >= kRounds ? State::off : State::waiting;
    why_ = bad_ >= kRounds ? "The game's list could not be read. The next load tries again; the reason is in the log." : "The game has not loaded its list yet";
}

std::string LiveList::sentence() const {
    return state_ == State::ready ? std::string() : state_ == State::reading ? "The game's list is being read: " + std::to_string(percent_) + "%" : why_;
}
State LiveList::state(int* percent, std::string* why) const {
    if (percent) *percent = state_ == State::ready ? 100 : state_ == State::reading ? percent_ : 0;
    if (why) *why = sentence();
    return state_;
}

void LiveList::startAnew() {
    forget();
    state_ = State::waiting, why_ = "The game has not loaded its list yet", fault_.clear();
    percent_ = 0, next_ = look_ = mark_ = micros_ = longest_ = 0, bad_ = ticks_ = 0;
    there_ = going_ = wasIn_ = partial_ = false;
}

}  // namespace vinco::goods

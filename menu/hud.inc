// The game's own notices with our words (2026-12-19): the hint box with a title and a text (the box of the game's tutorials), a tip and
// a toast. Included by menu.cpp inside its namespace; script thread only. tests/screentest.cpp runs this file against made-up functions
// and compares the addresses with the game's own file.
//
// Known: the game has a queue of messages with a manager. A hint is a message of type 7, built from its parts by hand, as the game's
// own builder does it. A tip (type 4) and a toast (type 11) come ready from a function of their own and want only their text. All of it
// happens under the lock that the game's scripts take for their displays. Seen in our game since 2026-12-19 (the hint box).
// Every function of the game used here is compared by its first bytes before the first call (game/first_bytes.h). Where one differs the
// menu's own notification is shown instead.
}  // namespace
#include <malloc.h>

#include "game/image.h"
#include "text_core.h"
namespace {
namespace vhhud {
enum Kind { TIP = 4, HINT = 7, TOAST = 11 };

struct Functions {  // of the game
    void* lockObject;
    const void *table, *secondTable;  // of a hint
    void (*lock)(void* lockObject);
    void (*unlock)(void* lockObject);
    void* (*manager)();
    uint8_t* (*allocate)(uint64_t bytes);
    void (*baseInit)(uint8_t* message, uint32_t type, void* const* nothing, void* none);
    void (*partInit)(uint8_t* part);
    void (*setText)(uint8_t* text, const char* utf8);
    void (*makeTip)(uint8_t* message);
    void (*makeToast)(uint8_t* message);
    int (*post)(void* manager, int type, uint8_t* message);
} g_game{};
enum class State { notAsked, usable, off } g_state = State::notAsked;

// Null when everything is where we expect it, else the first thing that is not. What the game calls itself stands in game/first_bytes.h, the
// lock and the two tables where its own instructions say (game/image.cpp, kLinks).
const char* findFunctions(Functions& f) {
    const auto take = [](auto& to, uint64_t address) { return (to = reinterpret_cast<std::remove_reference_t<decltype(to)>>(address)) != nullptr; };
    using vinco::image::at;
    using vinco::image::reach;
    if (!take(f.lockObject, reach(0x44CD502))) return "the lock";
    if (!take(f.lock, at(0x0004B40))) return "taking the lock";
    if (!take(f.unlock, at(0x4D9DAB0))) return "giving the lock back";
    if (!take(f.manager, at(0x1390610))) return "the manager";
    if (!take(f.allocate, at(0x4F97130))) return "memory for a message";
    if (!take(f.post, at(0x1CA1CD0))) return "handing a message in";
    // The game puts a hint together here. We never call it: fill() does the same by hand, with the same two tables.
    if (!at(0x23C0400)) return "putting a hint together";
    if (!take(f.table, reach(0x23C0425)) || !take(f.secondTable, reach(0x23C0433))) return "the tables of a hint";
    if (!take(f.baseInit, at(0x58B8960))) return "the front of a hint";
    if (!take(f.partInit, at(0x58E5090))) return "the parts of a hint";
    if (!take(f.setText, at(0x0C1B970))) return "setting a text";
    if (!take(f.makeTip, at(0x237EA50))) return "making a tip";
    if (!take(f.makeToast, at(0x5A7A130))) return "making a toast";
    return nullptr;
}
// Asked once, the answer stays; after a fault it is a no for the rest of the session.
bool ready() {
    if (g_state == State::notAsked) {
        const char* const missing = vhcompat::known() ? findFunctions(g_game) : "another build of the game";
        g_state = missing ? State::off : State::usable;
        if (missing) logLine((std::string("VINCO: the game's own hint box and tips are not used (") + missing + "): the menu's notifications take their place").c_str());
    }
    return g_state == State::usable;
}

template <class T>
void set(uint8_t* message, std::size_t at, T value) { std::memcpy(message + at, &value, sizeof value); }
// Puts one message together. Everything the game touches lies in the message itself, except for the texts, which it copies.
void fill(const Functions& f, uint8_t* m, int type, const char* title, const char* body, float seconds) {
    if (type == HINT) {
        void* const nothing = nullptr;
        f.baseInit(m, HINT, &nothing, nullptr);
        set(m, 0x00, f.table), set(m, 0x10, f.secondTable);
        for (const std::size_t at : {0x58, 0x68}) set<uint32_t>(m, at, 0), set<uint64_t>(m, at + 8, 0);  // two empty texts
        for (std::size_t at = 0x78; at <= 0xE8; at += 0x10) f.partInit(m + at);
        if (*title) f.setText(m + 0x60, title);
        f.setText(m + 0x70, body);
        set<uint32_t>(m, 0x34, 0xF77A5ECE);  // what sort of hint
        for (const std::size_t at : {0x38, 0x3C, 0x40}) set<uint32_t>(m, at, 0);
    } else {
        (type == TIP ? f.makeTip : f.makeToast)(m);
        f.setText(m + 0x60, body);
        if (type == TIP) set<uint32_t>(m, 0x34, 0xEDE11BCF);
    }
    set<uint32_t>(m, 0x48, static_cast<uint32_t>(type)), set(m, 0x4C, seconds);
}
// The number the game gives the message, 0: it did not take it. False: a fault. The game's lock is given back in every case.
bool hand(const Functions& f, int type, const char* title, const char* body, float seconds, int& number, unsigned long& fault) {
    __try {
        bool held = false;
        __try {
            f.lock(f.lockObject);
            held = true;
            if (void* const manager = f.manager())  // none: no messages now
                if (uint8_t* const message = f.allocate(type == HINT ? 0xF8 : 0x68)) {
                    fill(f, message, type, title, body, seconds);
                    number = f.post(manager, type, message);
                }
        } __finally {
            if (held) f.unlock(f.lockObject);
        }
        return true;
    } __except (fault = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        if (fault == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();  // or the next one would end the game without a word
        return false;
    }
}

// The game's manager of messages, 0: none now, or not the build we know.
uint64_t managerNow() {
    if (!ready()) return 0;
    const auto ask = [](unsigned long& fault) -> void* {
        __try {
            return g_game.manager();
        } __except (fault = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
            if (fault == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();
            return nullptr;
        }
    };
    unsigned long fault = 0;
    const auto at = reinterpret_cast<uint64_t>(ask(fault));
    if (fault) g_state = State::off, logLine("VINCO: the game's own hint box: its manager faulted, the menu's notifications take its place until the next start");
    return at;
}

// The game draws the text, so the filter that translates on the way to the screen never sees it: here it is translated, made one line,
// and cut to what the box takes, between two letters.
std::string forTheGame(const std::string& english) {
    std::string s = vhlang::tr(english);
    for (char& c : s)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) c = ' ';
    return s.size() <= 255 ? s : std::string(textcore::cutLetters(s, 252)) + "...";
}
int show(int type, const std::string& title, const std::string& body, float seconds) {
    if (body.empty()) return 0;
    if (ready()) {
        const std::string head = forTheGame(title), text = forTheGame(body);
        int number = 0;
        unsigned long fault = 0;
        const float shown = seconds >= 1.f ? std::min(seconds, 60.f) : 1.f;
        if (!hand(g_game, type, head.c_str(), text.c_str(), shown, number, fault)) {
            char b[140];
            snprintf(b, sizeof(b), "VINCO: the game's own hint box: fault 0x%08lX, the menu's notifications take its place until the next start", fault);
            logLine(b);
            g_state = State::off, number = 0;
        }
        if (number > 0) return number;
    }
    notify(title.empty() ? body : title + ": " + body);
    return 0;
}

int hint(const std::string& title, const std::string& body, float seconds) { return show(HINT, title, body, seconds); }
int notice(int kind, const std::string& text, float seconds) { return kind == TIP || kind == TOAST ? show(kind, "", text, seconds) : 0; }
void hintClear(int id) {
    if (id > 0) vh::invoke<void>(0x028F05B3DB4CB0FAull, static_cast<int>(HINT), id);
}
}  // namespace vhhud

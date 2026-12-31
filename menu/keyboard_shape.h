// The keyboards and the mouse the key page draws (launch_keys_page.h): where each key lies, what is printed on it, and which key Windows
// means by it. No game, no window, no drawing: tests/launchkeystest.cpp measures every board.
//
// A key is told by its place (the scan code), as Windows does it: what a place means depends on the layout that is set in Windows, not on the
// board somebody chose to look at. The codes in here are those of the layouts Windows ships (kbdgr, kbdsg, kbdus, kbduk, kbdsp, kbdfr, read on
// 2026-12-28); whoever has a Windows at hand gives the ones that are set (Codes).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vhboard {

enum Board { DE, CH, US, UK, ES, FR, kBoards };
// Not shown as they are: a board's own name in its language, and which languages of Windows it is the right one for.
struct BoardName { const char* name; const char* tag; };
inline constexpr BoardName boardNames[kBoards] = {{"Deutsch", "QWERTZ"}, {"Schweiz", "QWERTZ"}, {"US English", "QWERTY"}, {"UK English", "QWERTY"}, {"Espa\xC3\xB1ol", "QWERTY"}, {"Fran\xC3\xA7" "ais", "AZERTY"}};

constexpr int kExt = 0x100;                                     // added to the scan code of a key Windows calls an extended one
constexpr int kMouse = 0x200;                                   // the parts of the mouse: kMouse + their number
constexpr int kWheelUp = 0x100, kWheelDown = 0x101;             // no keys of Windows: only here, as codes for the wheel
constexpr int kLeftButton = 1, kRightButton = 2, kWheelButton = 4, kSide1 = 5, kSide2 = 6;  // Windows' numbers

// What stands on a cap: a word, or a sign that is drawn.
enum Sign : uint8_t { NO_SIGN, S_TAB, S_CAPS, S_SHIFT, S_BACK, S_ENTER, S_WIN, S_MENU, S_UP, S_DOWN, S_LEFT, S_RIGHT };
struct Cap {
    int place = 0;               // scan code, with kExt
    int code = 0;                // Windows' number of the key, 0: none
    float x = 0, y = 0, w = 1, h = 1;  // in keys, from the board's top left
    std::string main, top;       // below and above; one that has only `main` shows it in the middle
    Sign sign = NO_SIGN;
    bool corner = false;         // the Enter key over two rows: this is the lower part's box, the upper one is kEnterLeft further to the left
};
constexpr float kWide = 22.5f, kHigh = 6.35f, kEnterLeft = 0.25f;

namespace detail {
struct Printed { int code; const char *main, *top; };
// The keys that differ, by place: 0x29, 0x02..0x0D, 0x10..0x1B, 0x1E..0x28, 0x2B, 0x56, 0x2C..0x35.
inline constexpr int places[] = {0x29, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B,
                                 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2B, 0x56, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35};
constexpr int kPlaces = static_cast<int>(sizeof places / sizeof *places);
// What the layouts of Windows say, in the order above.
inline constexpr Printed printed[kBoards][kPlaces] = {
    {// DE
     {0xDC, "^", "\xC2\xB0"}, {'1', "1", "!"}, {'2', "2", "\""}, {'3', "3", "\xC2\xA7"}, {'4', "4", "$"}, {'5', "5", "%"}, {'6', "6", "&"}, {'7', "7", "/"}, {'8', "8", "("}, {'9', "9", ")"},
     {'0', "0", "="}, {0xDB, "\xC3\x9F", "?"}, {0xDD, "\xC2\xB4", "`"},
     {'Q', "Q", ""}, {'W', "W", ""}, {'E', "E", ""}, {'R', "R", ""}, {'T', "T", ""}, {'Z', "Z", ""}, {'U', "U", ""}, {'I', "I", ""}, {'O', "O", ""}, {'P', "P", ""}, {0xBA, "\xC3\x9C", ""}, {0xBB, "+", "*"},
     {'A', "A", ""}, {'S', "S", ""}, {'D', "D", ""}, {'F', "F", ""}, {'G', "G", ""}, {'H', "H", ""}, {'J', "J", ""}, {'K', "K", ""}, {'L', "L", ""}, {0xC0, "\xC3\x96", ""}, {0xDE, "\xC3\x84", ""},
     {0xBF, "#", "'"}, {0xE2, "<", ">"},
     {'Y', "Y", ""}, {'X', "X", ""}, {'C', "C", ""}, {'V', "V", ""}, {'B', "B", ""}, {'N', "N", ""}, {'M', "M", ""}, {0xBC, ",", ";"}, {0xBE, ".", ":"}, {0xBD, "-", "_"}},
    {// CH
     {0xBF, "\xC2\xA7", "\xC2\xB0"}, {'1', "1", "+"}, {'2', "2", "\""}, {'3', "3", "*"}, {'4', "4", "\xC3\xA7"}, {'5', "5", "%"}, {'6', "6", "&"}, {'7', "7", "/"}, {'8', "8", "("}, {'9', "9", ")"},
     {'0', "0", "="}, {0xDB, "'", "?"}, {0xDD, "^", "`"},
     {'Q', "Q", ""}, {'W', "W", ""}, {'E', "E", ""}, {'R', "R", ""}, {'T', "T", ""}, {'Z', "Z", ""}, {'U', "U", ""}, {'I', "I", ""}, {'O', "O", ""}, {'P', "P", ""}, {0xBA, "\xC3\xBC", "\xC3\xA8"}, {0xC0, "\xC2\xA8", "!"},
     {'A', "A", ""}, {'S', "S", ""}, {'D', "D", ""}, {'F', "F", ""}, {'G', "G", ""}, {'H', "H", ""}, {'J', "J", ""}, {'K', "K", ""}, {'L', "L", ""}, {0xDE, "\xC3\xB6", "\xC3\xA9"}, {0xDC, "\xC3\xA4", "\xC3\xA0"},
     {0xDF, "$", "\xC2\xA3"}, {0xE2, "<", ">"},
     {'Y', "Y", ""}, {'X', "X", ""}, {'C', "C", ""}, {'V', "V", ""}, {'B', "B", ""}, {'N', "N", ""}, {'M', "M", ""}, {0xBC, ",", ";"}, {0xBE, ".", ":"}, {0xBD, "-", "_"}},
    {// US
     {0xC0, "`", "~"}, {'1', "1", "!"}, {'2', "2", "@"}, {'3', "3", "#"}, {'4', "4", "$"}, {'5', "5", "%"}, {'6', "6", "^"}, {'7', "7", "&"}, {'8', "8", "*"}, {'9', "9", "("},
     {'0', "0", ")"}, {0xBD, "-", "_"}, {0xBB, "=", "+"},
     {'Q', "Q", ""}, {'W', "W", ""}, {'E', "E", ""}, {'R', "R", ""}, {'T', "T", ""}, {'Y', "Y", ""}, {'U', "U", ""}, {'I', "I", ""}, {'O', "O", ""}, {'P', "P", ""}, {0xDB, "[", "{"}, {0xDD, "]", "}"},
     {'A', "A", ""}, {'S', "S", ""}, {'D', "D", ""}, {'F', "F", ""}, {'G', "G", ""}, {'H', "H", ""}, {'J', "J", ""}, {'K', "K", ""}, {'L', "L", ""}, {0xBA, ";", ":"}, {0xDE, "'", "\""},
     {0xDC, "\\", "|"}, {0, "", ""},
     {'Z', "Z", ""}, {'X', "X", ""}, {'C', "C", ""}, {'V', "V", ""}, {'B', "B", ""}, {'N', "N", ""}, {'M', "M", ""}, {0xBC, ",", "<"}, {0xBE, ".", ">"}, {0xBF, "/", "?"}},
    {// UK
     {0xDF, "`", "\xC2\xAC"}, {'1', "1", "!"}, {'2', "2", "\""}, {'3', "3", "\xC2\xA3"}, {'4', "4", "$"}, {'5', "5", "%"}, {'6', "6", "^"}, {'7', "7", "&"}, {'8', "8", "*"}, {'9', "9", "("},
     {'0', "0", ")"}, {0xBD, "-", "_"}, {0xBB, "=", "+"},
     {'Q', "Q", ""}, {'W', "W", ""}, {'E', "E", ""}, {'R', "R", ""}, {'T', "T", ""}, {'Y', "Y", ""}, {'U', "U", ""}, {'I', "I", ""}, {'O', "O", ""}, {'P', "P", ""}, {0xDB, "[", "{"}, {0xDD, "]", "}"},
     {'A', "A", ""}, {'S', "S", ""}, {'D', "D", ""}, {'F', "F", ""}, {'G', "G", ""}, {'H', "H", ""}, {'J', "J", ""}, {'K', "K", ""}, {'L', "L", ""}, {0xBA, ";", ":"}, {0xC0, "'", "@"},
     {0xDE, "#", "~"}, {0xDC, "\\", "|"},
     {'Z', "Z", ""}, {'X', "X", ""}, {'C', "C", ""}, {'V', "V", ""}, {'B', "B", ""}, {'N', "N", ""}, {'M', "M", ""}, {0xBC, ",", "<"}, {0xBE, ".", ">"}, {0xBF, "/", "?"}},
    {// ES
     {0xDC, "\xC2\xBA", "\xC2\xAA"}, {'1', "1", "!"}, {'2', "2", "\""}, {'3', "3", "\xC2\xB7"}, {'4', "4", "$"}, {'5', "5", "%"}, {'6', "6", "&"}, {'7', "7", "/"}, {'8', "8", "("}, {'9', "9", ")"},
     {'0', "0", "="}, {0xDB, "'", "?"}, {0xDD, "\xC2\xA1", "\xC2\xBF"},
     {'Q', "Q", ""}, {'W', "W", ""}, {'E', "E", ""}, {'R', "R", ""}, {'T', "T", ""}, {'Y', "Y", ""}, {'U', "U", ""}, {'I', "I", ""}, {'O', "O", ""}, {'P', "P", ""}, {0xBA, "`", "^"}, {0xBB, "+", "*"},
     {'A', "A", ""}, {'S', "S", ""}, {'D', "D", ""}, {'F', "F", ""}, {'G', "G", ""}, {'H', "H", ""}, {'J', "J", ""}, {'K', "K", ""}, {'L', "L", ""}, {0xC0, "\xC3\x91", ""}, {0xDE, "\xC2\xB4", "\xC2\xA8"},
     {0xBF, "\xC3\x87", ""}, {0xE2, "<", ">"},
     {'Z', "Z", ""}, {'X', "X", ""}, {'C', "C", ""}, {'V', "V", ""}, {'B', "B", ""}, {'N', "N", ""}, {'M', "M", ""}, {0xBC, ",", ";"}, {0xBE, ".", ":"}, {0xBD, "-", "_"}},
    {// FR
     {0xDE, "\xC2\xB2", ""}, {'1', "&", "1"}, {'2', "\xC3\xA9", "2"}, {'3', "\"", "3"}, {'4', "'", "4"}, {'5', "(", "5"}, {'6', "-", "6"}, {'7', "\xC3\xA8", "7"}, {'8', "_", "8"}, {'9', "\xC3\xA7", "9"},
     {'0', "\xC3\xA0", "0"}, {0xDB, ")", "\xC2\xB0"}, {0xBB, "=", "+"},
     {'A', "A", ""}, {'Z', "Z", ""}, {'E', "E", ""}, {'R', "R", ""}, {'T', "T", ""}, {'Y', "Y", ""}, {'U', "U", ""}, {'I', "I", ""}, {'O', "O", ""}, {'P', "P", ""}, {0xDD, "^", "\xC2\xA8"}, {0xBA, "$", "\xC2\xA3"},
     {'Q', "Q", ""}, {'S', "S", ""}, {'D', "D", ""}, {'F', "F", ""}, {'G', "G", ""}, {'H', "H", ""}, {'J', "J", ""}, {'K', "K", ""}, {'L', "L", ""}, {'M', "M", ""}, {0xC0, "\xC3\xB9", "%"},
     {0xDC, "*", "\xC2\xB5"}, {0xE2, "<", ">"},
     {'W', "W", ""}, {'X', "X", ""}, {'C', "C", ""}, {'V', "V", ""}, {'B', "B", ""}, {'N', "N", ""}, {0xBC, ",", "?"}, {0xBE, ";", "."}, {0xBF, ":", "/"}, {0xDF, "!", "\xC2\xA7"}},
};
// The words on the other caps, as the boards of the country have them.
struct Words { const char *ctrl, *altgr, *print, *scroll, *pause, *insert, *home, *pageUp, *del, *end, *pageDown, *num; };
inline constexpr Words words[kBoards] = {
    {"Strg", "Alt Gr", "Druck", "Rollen", "Pause", "Einfg", "Pos1", "Bild\xE2\x86\x91", "Entf", "Ende", "Bild\xE2\x86\x93", "Num"},
    {"Ctrl", "Alt Gr", "PrtSc", "ScrLk", "Pause", "Ins", "Home", "PgUp", "Del", "End", "PgDn", "Num"},
    {"Ctrl", "Alt", "PrtSc", "ScrLk", "Pause", "Ins", "Home", "PgUp", "Del", "End", "PgDn", "Num"},
    {"Ctrl", "Alt Gr", "PrtSc", "ScrLk", "Pause", "Ins", "Home", "PgUp", "Del", "End", "PgDn", "Num"},
    {"Ctrl", "Alt Gr", "Impr", "BlDes", "Pausa", "Ins", "Inicio", "RePag", "Supr", "Fin", "AvPag", "BlNum"},
    {"Ctrl", "Alt Gr", "Impr", "Arr\xC3\xAAt", "Pause", "Inser", "D\xC3\xA9" "but", "Pg\xE2\x86\x91", "Suppr", "Fin", "Pg\xE2\x86\x93", "Verr"},
};
}  // namespace detail

constexpr bool isIso(int board) { return board != US; }  // a tall Enter and one key more beside the left Shift

// What Windows means by a place, for the layout that is set in it. Empty: the board's own table is taken.
struct Codes {
    std::array<uint8_t, 0x200> of{};  // by scan code, with kExt; 0: not known
    bool known = false;
};

// All keys of a board.
inline std::vector<Cap> capsOf(int board, const Codes& codes = {}) {
    using namespace detail;
    board = board < 0 || board >= kBoards ? US : board;
    const Words& say = words[board];
    std::vector<Cap> out;
    out.reserve(106);
    const auto put = [&](int place, int code, float x, float y, float w, float h, const char* main, const char* top = "", Sign sign = NO_SIGN) -> Cap& {
        if (codes.known && place < 0x200 && codes.of[static_cast<size_t>(place)]) code = codes.of[static_cast<size_t>(place)];
        out.push_back({place, code, x, y, w, h, main, top, sign, false});
        return out.back();
    };
    const auto letter = [&](int place, float x, float y) {
        for (int i = 0; i < kPlaces; ++i)
            if (places[i] == place) put(place, printed[board][i].code, x, y, 1, 1, printed[board][i].main, printed[board][i].top);
    };
    constexpr float r0 = 0.f, r1 = 1.35f, r2 = 2.35f, r3 = 3.35f, r4 = 4.35f, r5 = 5.35f;
    put(0x01, 0x1B, 0, r0, 1, 1, "Esc");
    static const char* const f[12] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
    for (int i = 0; i < 12; ++i) put(i < 10 ? 0x3B + i : 0x57 + i - 10, 0x70 + i, 2.f + static_cast<float>(i) + static_cast<float>(i / 4) * 0.5f, r0, 1, 1, f[i]);
    // the digits
    letter(0x29, 0, r1);
    for (int i = 0; i < 12; ++i) letter(0x02 + i, 1.f + static_cast<float>(i), r1);
    put(0x0E, 0x08, 13, r1, 2, 1, "", "", S_BACK);
    // the three rows of letters
    put(0x0F, 0x09, 0, r2, 1.5f, 1, "", "", S_TAB);
    for (int i = 0; i < 12; ++i) letter(0x10 + i, 1.5f + static_cast<float>(i), r2);
    put(0x3A, 0x14, 0, r3, 1.75f, 1, "", "", S_CAPS);
    for (int i = 0; i < 11; ++i) letter(0x1E + i, 1.75f + static_cast<float>(i), r3);
    if (isIso(board)) {
        letter(0x2B, 12.75f, r3);
        put(0x1C, 0x0D, 13.75f, r2, 1.25f, 2, "", "", S_ENTER).corner = true;
        put(0x2A, 0x10, 0, r4, 1.25f, 1, "", "", S_SHIFT);
        letter(0x56, 1.25f, r4);
    } else {
        letter(0x2B, 13.5f, r2), out.back().w = 1.5f;
        put(0x1C, 0x0D, 12.75f, r3, 2.25f, 1, "", "", S_ENTER);
        put(0x2A, 0x10, 0, r4, 2.25f, 1, "", "", S_SHIFT);
    }
    for (int i = 0; i < 10; ++i) letter(0x2C + i, 2.25f + static_cast<float>(i), r4);
    put(0x36, 0x10, 12.25f, r4, 2.75f, 1, "", "", S_SHIFT);
    // the row of the space bar
    put(0x1D, 0x11, 0, r5, 1.25f, 1, say.ctrl);
    put(0x5B | kExt, 0x5B, 1.25f, r5, 1.25f, 1, "", "", S_WIN);
    put(0x38, 0x12, 2.5f, r5, 1.25f, 1, "Alt");
    put(0x39, 0x20, 3.75f, r5, 6.25f, 1, "");
    put(0x38 | kExt, isIso(board) ? 0xA5 : 0x12, 10, r5, 1.25f, 1, say.altgr);
    if (isIso(board)) out.back().code = 0xA5;  // Alt Gr is Ctrl and Alt at once: nobody can be told by it alone
    else out.back().code = 0x12;
    put(0x5C | kExt, 0x5C, 11.25f, r5, 1.25f, 1, "", "", S_WIN);
    put(0x5D | kExt, 0x5D, 12.5f, r5, 1.25f, 1, "", "", S_MENU);
    put(0x1D | kExt, 0x11, 13.75f, r5, 1.25f, 1, say.ctrl);
    // the keys beside it
    constexpr float n = 15.25f;
    put(0x37 | kExt, 0x2C, n, r0, 1, 1, say.print), put(0x46, 0x91, n + 1, r0, 1, 1, say.scroll), put(0x45, 0x13, n + 2, r0, 1, 1, say.pause);
    out.back().code = 0x13;
    put(0x52 | kExt, 0x2D, n, r1, 1, 1, say.insert), put(0x47 | kExt, 0x24, n + 1, r1, 1, 1, say.home), put(0x49 | kExt, 0x21, n + 2, r1, 1, 1, say.pageUp);
    put(0x53 | kExt, 0x2E, n, r2, 1, 1, say.del), put(0x4F | kExt, 0x23, n + 1, r2, 1, 1, say.end), put(0x51 | kExt, 0x22, n + 2, r2, 1, 1, say.pageDown);
    put(0x48 | kExt, 0x26, n + 1, r4, 1, 1, "", "", S_UP);
    put(0x4B | kExt, 0x25, n, r5, 1, 1, "", "", S_LEFT), put(0x50 | kExt, 0x28, n + 1, r5, 1, 1, "", "", S_DOWN), put(0x4D | kExt, 0x27, n + 2, r5, 1, 1, "", "", S_RIGHT);
    // the number pad: its own keys, whatever Num Lock says
    constexpr float p = 18.5f;
    const auto pad = [&](int place, int code, float x, float y, const char* main) -> Cap& {
        put(place, code, x, y, 1, 1, main), out.back().code = code;
        return out.back();
    };
    pad(0x45 | kExt, 0x90, p, r1, say.num), pad(0x35 | kExt, 0x6F, p + 1, r1, "/"), pad(0x37, 0x6A, p + 2, r1, "*"), pad(0x4A, 0x6D, p + 3, r1, "-");
    pad(0x47, 0x67, p, r2, "7"), pad(0x48, 0x68, p + 1, r2, "8"), pad(0x49, 0x69, p + 2, r2, "9"), pad(0x4E, 0x6B, p + 3, r2, "+").h = 2;
    pad(0x4B, 0x64, p, r3, "4"), pad(0x4C, 0x65, p + 1, r3, "5"), pad(0x4D, 0x66, p + 2, r3, "6");
    pad(0x4F, 0x61, p, r4, "1"), pad(0x50, 0x62, p + 1, r4, "2"), pad(0x51, 0x63, p + 2, r4, "3");
    pad(0x1C | kExt, 0x0D, p + 3, r4, "").h = 2, out.back().sign = S_ENTER;
    pad(0x52, 0x60, p, r5, "0").w = 2;
    pad(0x53, 0x6E, p + 2, r5, board == US || board == UK || board == CH ? "." : ",");
    return out;
}

// The parts of the mouse, in a box that is kMouseWide keys wide and kMouseHigh high. The wheel's three places lie on each other's edge.
constexpr float kMouseWide = 5.6f, kMouseHigh = 6.f;
inline std::vector<Cap> mouseParts() {
    return {{kMouse + 1, kLeftButton, 0.9f, 0.f, 1.55f, 2.45f, "", "", NO_SIGN, false},   {kMouse + 2, kRightButton, 3.55f, 0.f, 1.55f, 2.45f, "", "", NO_SIGN, false},
            {kMouse + 3, kWheelUp, 2.55f, 0.f, 0.9f, 0.7f, "", "", S_UP, false},          {kMouse + 4, kWheelButton, 2.55f, 0.78f, 0.9f, 0.9f, "", "", NO_SIGN, false},
            {kMouse + 5, kWheelDown, 2.55f, 1.76f, 0.9f, 0.69f, "", "", S_DOWN, false},   {kMouse + 7, kSide2, 0.f, 2.62f, 0.82f, 0.95f, "5", "", NO_SIGN, false},
            {kMouse + 6, kSide1, 0.f, 3.65f, 0.82f, 0.95f, "4", "", NO_SIGN, false}};
}

// The board for a layout of Windows (the low word of its number, a LANGID). Others: the US one, the page lets everybody choose.
constexpr int boardFor(unsigned langId) {
    const unsigned language = langId & 0x3FF;
    switch (language) {
        case 0x07: return langId == 0x0807 || langId == 0x1407 ? CH : DE;                    // German; Switzerland and Liechtenstein
        case 0x0C: return langId == 0x100C ? CH : langId == 0x0C0C ? US : FR;                // French; Canada's keyboard is not France's
        case 0x10: return langId == 0x0810 ? CH : US;                                        // Italian of Switzerland
        case 0x0A: return ES;
        case 0x09: return langId == 0x0809 || langId == 0x1809 ? UK : US;                    // English; Ireland's is close to the British one
        default: return US;
    }
}

// The name of a key for a line of text. Letters and signs as they are printed on the board; the rest in words that go through the languages. "Shift key",
// not "Shift": alone it is the shift of a job there, "Home" the home, "Tab" a page.
struct Name { int code; const char* text; };
inline constexpr Name keyWords[] = {
    {0x08, "Backspace"}, {0x09, "Tab key"}, {0x0D, "Enter"}, {0x10, "Shift key"}, {0x11, "Ctrl"}, {0x12, "Alt"}, {0x13, "Pause"}, {0x14, "Caps Lock"}, {0x1B, "Esc"}, {0x20, "Space"},
    {0x21, "Page Up"}, {0x22, "Page Down"}, {0x23, "End key"}, {0x24, "Home key"}, {0x25, "Left"}, {0x26, "Up"}, {0x27, "Right"}, {0x28, "Down"}, {0x2C, "Print key"}, {0x2D, "Insert key"}, {0x2E, "Delete key"},
    {0x5B, "Windows"}, {0x5C, "Windows"}, {0x5D, "Menu key"}, {0x6A, "Num *"}, {0x6B, "Num +"}, {0x6D, "Num -"}, {0x6E, "Num ."}, {0x6F, "Num /"}, {0x90, "Num Lock"}, {0x91, "Scroll Lock"}, {0xA5, "Alt Gr"},
    {kLeftButton, "Left mouse button"}, {kRightButton, "Right mouse button"}, {kWheelButton, "Mouse wheel pressed"}, {kSide1, "Mouse button 4"}, {kSide2, "Mouse button 5"},
    {kWheelUp, "Mouse wheel up"}, {kWheelDown, "Mouse wheel down"}};
inline std::string nameOf(int code, const std::vector<Cap>& caps) {
    for (const Name& n : keyWords)
        if (n.code == code) return n.text;
    if (code >= 0x60 && code <= 0x69) return "Num " + std::to_string(code - 0x60);
    if (code >= 0x70 && code <= 0x87) return "F" + std::to_string(code - 0x6F);
    if ((code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z')) return std::string(1, static_cast<char>(code));
    for (const Cap& c : caps)
        if (c.code == code && !c.main.empty()) return c.main;
    static const char* const hex = "0123456789ABCDEF";
    return std::string("0x") + hex[code >> 4 & 15] + hex[code & 15];
}
inline const Cap* capOf(const std::vector<Cap>& caps, int code) {
    for (const Cap& c : caps)
        if (code && c.code == code) return &c;
    return nullptr;
}
// Does a letter lie somewhere else on a US keyboard? Then a layer that counts by places would mean another key (nobody measured which of the two it does).
inline bool liesElsewhere(int code, const std::vector<Cap>& caps) {
    if (code < 'A' || code > 'Z') return false;
    const Cap* const here = capOf(caps, code);
    for (int i = 0; here && i < detail::kPlaces; ++i)
        if (detail::places[i] == here->place) return detail::printed[US][i].code != code;
    return false;
}

}  // namespace vhboard

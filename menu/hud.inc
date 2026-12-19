// The game's own HUD messages with our words (2026-12-19): the hint box (title and body, the box the game's own
// tutorials use), a tip and a toast. Included by menu.cpp inside its namespace.
//
// Method: ViceHook v0.18.0 src/spawn.cpp (hudHint, hudNotice; MIT), which has it from VISE (core/src/hud_hint.cpp, MIT).
// A hint is a HUD message of type 7 (0xF8 bytes) built the way the game's own builder builds one, its texts written by
// the game's set_string (title +0x60, body +0x70), then posted to the message manager under the scripts' UI lock. A tip
// (type 4) and a toast (type 11) are 0x68 bytes from their own constructors, the line at +0x60. ViceHook finds the
// functions by byte pattern; we use the five places those patterns have in build 1.0.2.1 (checked against the game's
// executable: one match each) and check the same bytes in memory before any call, then every function the calls lead
// to by its first bytes, as ViceHook does. Anything that does not match: our own notification instead.
namespace vhhud {
constexpr uint64_t kRvaObjectiveSet = 0x044CD584, kRvaHintBuilder = 0x044F2520, kRvaTipCtor = 0x0237EA50,
                   kRvaToastCtor = 0x05A7A130;
constexpr uint8_t kObjectiveSetSig[] = {0x48, 0x8B, 0x06, 0x48, 0xB9, 0x1E, 0x2E, 0x4A, 0xF3, 0x5A, 0x27, 0x8C, 0xBB, 0x48, 0x89, 0x08, 0xE9};
constexpr uint8_t kHintBuilderSig[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8D, 0x41, 0x08, 0x48, 0x8D, 0x74,
                                       0x24, 0x20, 0x48, 0x89, 0x06, 0x48, 0x8B, 0x39, 0xE8};
constexpr uint8_t kTipSig[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xBA, 0x04, 0x00, 0x00, 0x00, 0x48, 0x89, 0xCE, 0xE8};
constexpr uint8_t kToastSig[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xBA, 0x0B, 0x00, 0x00, 0x00, 0x48, 0x89, 0xCE, 0xE8};

struct Fns {
    uint8_t *nativeLock, *lock, *unlock, *manager, *allocate, *ctor, *post, *baseInit, *partInit, *setString;
    void *vtable, *vtable2;
    uint8_t *tip, *toast;
};
uint8_t* relAt(uint8_t* p, int at) { int32_t d; memcpy(&d, p + at, 4); return p + at + 4 + d; }
bool startsWith(const uint8_t* p, const char* hex) {
    for (const char* s = hex; *s;) {
        if (*s == ' ') { s++; continue; }
        if (*s == '?') { p++, s++; continue; }
        char two[3] = {s[0], s[1], 0};
        if (*p++ != static_cast<uint8_t>(strtoul(two, nullptr, 16))) return false;
        s += 2;
    }
    return true;
}
// No C++ objects in this frame (SEH).
bool resolveGuarded(uint64_t base, Fns* f) {
    __try {
        uint8_t* body = relAt(reinterpret_cast<uint8_t*>(base + kRvaObjectiveSet), 0x11);
        if (body[0] != 0x48 || body[1] != 0x8D || body[2] != 0x0D || body[7] != 0xE8 || body[0x6A] != 0xE8) return false;
        f->nativeLock = relAt(body, 0x03), f->lock = relAt(body, 0x08), f->unlock = relAt(body, 0x77);
        uint8_t* b = reinterpret_cast<uint8_t*>(base + kRvaHintBuilder);
        f->manager = relAt(b, 0x19), f->allocate = relAt(b, 0x26), f->ctor = relAt(b, 0x37), f->post = relAt(b, 0x58);
        uint8_t* fields = f->ctor + 0x25;
        f->baseInit = relAt(f->ctor, 0x21), f->vtable = relAt(fields, 3), f->vtable2 = relAt(fields, 0x11), f->partInit = relAt(fields, 0x2A);
        f->setString = relAt(f->ctor + 0xEF, 0x10);
        f->tip = reinterpret_cast<uint8_t*>(base + kRvaTipCtor), f->toast = reinterpret_cast<uint8_t*>(base + kRvaToastCtor);
        return startsWith(f->lock, "41 57 41 56 56 57 55 53 48 83 EC 28 8B 69 1C") && startsWith(f->unlock, "48 8B 01 FF 49 10") &&
               startsWith(f->manager, "48 8B 05 ? ? ? ? C3") && startsWith(f->allocate, "BA 10 00 00 00 E9") &&
               startsWith(f->ctor, "41 57 41 56 56 57 53 48 83 EC 60 4D 8B 48 20") &&
               startsWith(f->post, "56 57 55 53 48 83 EC 38 4C 89 C6 45 8B 40 34") &&
               startsWith(f->baseInit, "41 56 56 57 55 53 48 83 EC 50") && startsWith(fields, "48 8D 05") &&
               startsWith(fields + 0x0E, "48 8D 05") && startsWith(f->partInit, "48 89 C8 48 8D 15") &&
               startsWith(f->ctor + 0xEF, "4C 8D 76 60 E8") &&
               startsWith(f->setString, "56 57 48 83 EC 28 48 89 CE 48 89 D1 BA FF FF FF FF");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// The message's id, 0 when the game took none, -1 when it faulted.
int hintGuarded(const Fns& f, const char* title, const char* body, float seconds) {
    reinterpret_cast<void (*)(void*)>(f.lock)(f.nativeLock);
    int id = 0;
    __try {
        void* mgr = reinterpret_cast<void* (*)()>(f.manager)();
        uint8_t* msg = mgr ? reinterpret_cast<uint8_t* (*)(uint64_t)>(f.allocate)(0xF8) : nullptr;
        if (msg) {
            void* noSource = nullptr;
            reinterpret_cast<void (*)(void*, int, void**, void*)>(f.baseInit)(msg, 7, &noSource, nullptr);
            *reinterpret_cast<void**>(msg) = f.vtable, *reinterpret_cast<void**>(msg + 0x10) = f.vtable2;
            *reinterpret_cast<uint32_t*>(msg + 0x58) = 0, *reinterpret_cast<uint64_t*>(msg + 0x60) = 0;
            *reinterpret_cast<uint32_t*>(msg + 0x68) = 0, *reinterpret_cast<uint64_t*>(msg + 0x70) = 0;
            for (int off = 0x78; off < 0xF8; off += 0x10) reinterpret_cast<void (*)(void*)>(f.partInit)(msg + off);
            auto setString = reinterpret_cast<void (*)(void*, const char*)>(f.setString);
            if (title && *title) setString(msg + 0x60, title);
            setString(msg + 0x70, body);
            *reinterpret_cast<uint32_t*>(msg + 0x34) = 0xF77A5ECE;  // the hint's category, as the game's own hints carry
            *reinterpret_cast<uint32_t*>(msg + 0x38) = 0, *reinterpret_cast<uint32_t*>(msg + 0x3C) = 0, *reinterpret_cast<uint32_t*>(msg + 0x40) = 0;
            *reinterpret_cast<uint32_t*>(msg + 0x48) = 7;
            *reinterpret_cast<float*>(msg + 0x4C) = seconds;
            id = reinterpret_cast<int (*)(void*, int, void*)>(f.post)(mgr, 7, msg);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        id = -1;
    }
    reinterpret_cast<void (*)(void*)>(f.unlock)(f.nativeLock);
    return id;
}
int noticeGuarded(const Fns& f, uint8_t* ctor, int type, const char* text, float seconds) {
    reinterpret_cast<void (*)(void*)>(f.lock)(f.nativeLock);
    int id = 0;
    __try {
        void* mgr = reinterpret_cast<void* (*)()>(f.manager)();
        uint8_t* msg = mgr ? reinterpret_cast<uint8_t* (*)(uint64_t)>(f.allocate)(0x68) : nullptr;
        if (msg) {
            reinterpret_cast<void* (*)(void*)>(ctor)(msg);
            if (type == 4) *reinterpret_cast<uint32_t*>(msg + 0x34) = 0xEDE11BCF;  // the tips' category
            *reinterpret_cast<uint32_t*>(msg + 0x48) = static_cast<uint32_t>(type);
            *reinterpret_cast<float*>(msg + 0x4C) = seconds;
            reinterpret_cast<void (*)(void*, const char*)>(f.setString)(msg + 0x60, text);
            id = reinterpret_cast<int (*)(void*, int, void*)>(f.post)(mgr, type, msg);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        id = -1;
    }
    reinterpret_cast<void (*)(void*)>(f.unlock)(f.nativeLock);
    return id;
}

int g_state = 0;  // 0 unchecked, 1 ready, -1 off
Fns g_fns{};
bool ready() {
    if (g_state) return g_state > 0;
    g_state = -1;
    const uint64_t base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!base || getGameVersion() != vhwallet::kGameBuild) return false;
    if (!gameCodeMatches(base + kRvaObjectiveSet, kObjectiveSetSig, sizeof(kObjectiveSetSig)) ||
        !gameCodeMatches(base + kRvaHintBuilder, kHintBuilderSig, sizeof(kHintBuilderSig)) ||
        !gameCodeMatches(base + kRvaTipCtor, kTipSig, sizeof(kTipSig)) ||
        !gameCodeMatches(base + kRvaToastCtor, kToastSig, sizeof(kToastSig)) || !resolveGuarded(base, &g_fns)) {
        logLine("ViceMenu: hud: the game's hint box is not where 1.0.2.1 has it - guides use the menu's notifications");
        return false;
    }
    g_state = 1;
    return true;
}
// The game's text takes UTF-8 without control characters, up to 255 bytes.
std::string clean(const std::string& s) {
    std::string out;
    for (unsigned char c : s) out += (c < 0x20 || c == 0x7F) ? ' ' : static_cast<char>(c);
    if (out.size() > 255) {
        size_t cut = 252;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;  // not inside a UTF-8 letter
        out = out.substr(0, cut) + "...";
    }
    return out;
}
// The hint box. Its id, or 0 when our own notification was shown instead.
int hint(const std::string& title, const std::string& body, float seconds) {
    const std::string t = clean(title), b = clean(body);
    if (b.empty()) return 0;
    seconds = std::clamp(seconds, 1.f, 60.f);
    if (ready()) {
        const int id = hintGuarded(g_fns, t.c_str(), b.c_str(), seconds);
        if (id > 0) return id;
        if (id < 0) { g_state = -1; logLine("ViceMenu: hud: building a hint faulted - switched off for this session"); }
    }
    notify(t.empty() ? b : t + ": " + b);
    return 0;
}
// A tip (kind 4) or a toast (kind 11).
int notice(int kind, const std::string& text, float seconds) {
    const std::string s = clean(text);
    if (s.empty() || (kind != 4 && kind != 11)) return 0;
    seconds = std::clamp(seconds, 1.f, 60.f);
    if (ready()) {
        const int id = noticeGuarded(g_fns, kind == 4 ? g_fns.tip : g_fns.toast, kind, s.c_str(), seconds);
        if (id > 0) return id;
        if (id < 0) { g_state = -1; logLine("ViceMenu: hud: building a notice faulted - switched off for this session"); }
    }
    notify(s);
    return 0;
}
void hintClear(int id) {
    if (id <= 0) return;
    nativeInit(0x028F05B3DB4CB0FAull), nativePush64(7), nativePush64(static_cast<uint32_t>(id)), nativeCall();
}
}  // namespace vhhud

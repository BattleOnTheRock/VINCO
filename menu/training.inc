// Training values (2026-12-19): Jason's and Lucia's strength, cardio and focus (the phone's Fitness app) set to the
// top or the bottom level or any level between, and frozen so they no longer drop when you don't train. Included by
// menu.cpp inside its namespace; the rows are on Player & Vitals.
//
// Adapted from Kerosene v0.13.5-alpha src/training_data.cpp (MIT; Training Levels by Daniel210191, PR #134; rewards
// by codeApe-7, PR #160; character attributes by Syarx, PR #100). The record is ScriptCharacterPhysique in the story
// VM's arena, reached through the VM's character map (key -> scoped owner -> physique); every write compares the
// bytes it replaces first and reads them back after. Changes against Kerosene, for the stutter lesson of 2026-12-17:
// the arena's pages are checked with VirtualQuery once per new arena (not on every check), and the arena is searched
// only when a row here asks for the record or a freeze waits for it (1 MiB a frame, then 2 to 30 s apart when not
// found). A frozen value is compared once a second: a handful of small reads.
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text);  // upstream_features.inc
namespace vhtrain {
enum Skill { Strength, Cardio, Focus };
struct Value {
    int level = 0, points = 0, sessions = 0;  // the level counts from 0 (the app shows 1)
    bool operator==(const Value& v) const { return level == v.level && points == v.points && sessions == v.sessions; }
};
constexpr uint32_t kCharacters[] = {0x072B3FF4u, 0xD058819Fu};  // Jason, Lucia
constexpr unsigned kScopes[] = {0x25350E5Cu, 0xB3634B85u};
constexpr const char* kWho[] = {"Jason", "Lucia"};
constexpr const char* kSkill[] = {"strength", "cardio", "focus"};
constexpr int kTopRegular = 3;   // level 4 in the app; Lucia's strength 5 is her one special body, never set here
constexpr int kRewardPerLevel = 10;  // one strength / cardio level: +10 max health / max stamina
int highest(int who, Skill s) { return who == 1 && s == Strength ? 4 : 3; }
bool allowed(int who, Skill s, Value v) {
    return v.level >= 0 && v.level <= highest(who, s) && v.points >= 0 && v.sessions >= 0 && v.sessions <= (s == Focus ? 0 : 3);
}

struct Record {
    uint32_t character;
    int body, weight, weightPoints;
    float weightChange;
    Value strength, cardio;
    int focusLevel, focusPoints, updateStamp;
};
static_assert(sizeof(Value) == 12 && offsetof(Record, strength) == 20 && offsetof(Record, cardio) == 32, "record layout");
struct Arena {
    uintptr_t base = 0, size = 0, mapType = 0;
    bool contains(uintptr_t p, size_t n) const { return p >= base && n <= size && p - base <= size - n; }
};
struct MapHeader {
    uintptr_t type;
    uint32_t count, capacity;
    uintptr_t stride, flags, descriptor;
};
struct Entry {
    uint64_t bucket, key;
    uintptr_t owner;
};
struct Owner {
    uint8_t prefix[12];
    uint32_t character, index, scope;
    uint8_t otherFields[56];
    uintptr_t physique;
};
static_assert(sizeof(MapHeader) == 40 && sizeof(Entry) == 24 && offsetof(Owner, physique) == 0x50, "map layout");
struct Binding {
    uintptr_t map = 0;
    unsigned slot = 0;
};
Arena g_arena, g_checked;  // g_checked: the last arena whose pages VirtualQuery passed
Binding g_bound[2], g_found[2];
bool g_ambiguous[2];
uintptr_t g_scanOffset = 0;
int g_missed = 0;
ULONGLONG g_retryAt = 0;
unsigned g_located = 0;

bool copyBytes(uintptr_t p, void* dest, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), dest, n, &got) && got == n;
}
// The arena's place and size from the game image (two small reads); its pages checked only when it is a new one.
Arena currentArena() {
    const uintptr_t image = reinterpret_cast<uintptr_t>(getGameBase());
    uintptr_t base = 0, size = 0;
    if (!image || !copyBytes(image + 0xABCE178, &base, sizeof(base)) || !copyBytes(image + 0xABCE1B0, &size, sizeof(size)) || !base ||
        size < 4096 || size > 64ull * 1024 * 1024 || base > UINTPTR_MAX - size)
        return {};
    const Arena a{base, size, image + 0xABC4750};
    if (g_checked.base == a.base && g_checked.size == a.size) return a;
    for (uintptr_t cursor = base; cursor < base + size;) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<const void*>(cursor), &region, sizeof(region)) || region.State != MEM_COMMIT ||
            (region.Type != MEM_PRIVATE && region.Type != MEM_MAPPED) ||
            (region.Protect != PAGE_READWRITE && region.Protect != PAGE_WRITECOPY))
            return {};
        const uintptr_t next = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
        if (next <= cursor) return {};
        cursor = next;
    }
    g_checked = a;
    return a;
}
template <class T> bool loadAt(uintptr_t p, T& out) { return g_arena.contains(p, sizeof(out)) && copyBytes(p, &out, sizeof(out)); }
bool headerAt(uintptr_t p, MapHeader& h) {
    return loadAt(p, h) && h.type == g_arena.mapType && h.stride == sizeof(Entry) && h.count && h.count <= h.capacity &&
           h.capacity <= 256 && g_arena.contains(p, sizeof(h) + h.capacity * sizeof(Entry));
}
bool resolve(Binding b, int who, Record& r, uintptr_t& field) {
    MapHeader h;
    Entry e;
    Owner owner;
    if (!b.map || !headerAt(b.map, h) || b.slot >= h.capacity || !loadAt(b.map + sizeof(h) + b.slot * sizeof(e), e) ||
        e.key != kCharacters[who] || !loadAt(e.owner, owner) || owner.character != kCharacters[who] ||
        owner.index != static_cast<unsigned>(who) || owner.scope != kScopes[who] ||
        !g_arena.contains(owner.physique, sizeof(uintptr_t) + sizeof(Record)))
        return false;
    field = owner.physique + sizeof(uintptr_t);
    return loadAt(field, r) && r.character == kCharacters[who] && allowed(who, Strength, r.strength) && allowed(who, Cardio, r.cardio) &&
           r.weight >= 0 && r.weight <= 3 && r.body >= 0 && r.body <= 4 * highest(who, Strength) + 3 && r.focusLevel >= 0 &&
           r.focusLevel <= 3 && r.focusPoints >= 0;
}
void inspectMap(uintptr_t p) {
    MapHeader h;
    if (!headerAt(p, h)) return;
    static Entry entries[256];
    if (!copyBytes(p + sizeof(h), entries, h.capacity * sizeof(Entry))) return;
    for (unsigned i = 0; i < h.capacity; ++i) {
        const int who = entries[i].key == kCharacters[0] ? 0 : entries[i].key == kCharacters[1] ? 1 : -1;
        if (who < 0) continue;
        const Binding candidate{p, i};
        Record r;
        uintptr_t address, previous;
        if (!resolve(candidate, who, r, address)) continue;
        if (g_found[who].map && (!resolve(g_found[who], who, r, previous) || previous != address)) g_ambiguous[who] = true;
        g_found[who] = candidate;
    }
}
void forget() {
    g_arena = {};
    g_bound[0] = g_bound[1] = g_found[0] = g_found[1] = {};
    g_ambiguous[0] = g_ambiguous[1] = false;
    g_scanOffset = 0, g_retryAt = 0, g_missed = 0, g_located = 0;
}
// Which leads' records are bound now (bit 0 Jason, bit 1 Lucia); searches on, 1 MiB a call, while WANTED has more.
unsigned ready(unsigned wanted) {
    if (getGameVersion() != vhwallet::kGameBuild || !me().valid() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() ||
        STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || CAM::IS_SCREEN_FADED_OUT()) {
        forget();
        return 0;
    }
    const Arena live = currentArena();
    if (live.base != g_arena.base || live.size != g_arena.size || live.mapType != g_arena.mapType) {
        forget();
        g_arena = live;
    }
    if (!g_arena.base) return 0;
    unsigned mask = 0;
    Record r;
    uintptr_t addr;
    for (int who = 0; who < 2; ++who) {
        if (resolve(g_bound[who], who, r, addr)) mask |= 1u << who;
        else g_bound[who] = {};
    }
    const ULONGLONG now = GetTickCount64();
    if ((!g_scanOffset && !(wanted & ~mask)) || now < g_retryAt) return mask;
    static uintptr_t chunk[0x10000 / sizeof(uintptr_t)];
    for (int batch = 0; batch < 16 && g_scanOffset < g_arena.size; ++batch) {
        const size_t bytes = std::min<size_t>(sizeof(chunk), g_arena.size - g_scanOffset);
        const uintptr_t start = g_arena.base + g_scanOffset;
        if (!copyBytes(start, chunk, bytes)) {
            forget();
            return 0;
        }
        for (size_t i = 0; i < bytes / sizeof(uintptr_t); ++i)
            if (chunk[i] == g_arena.mapType) inspectMap(start + i * sizeof(uintptr_t));
        g_scanOffset += bytes;
    }
    if (g_scanOffset < g_arena.size) return mask;
    mask = 0;
    for (int who = 0; who < 2; ++who) {
        g_bound[who] = g_ambiguous[who] ? Binding{} : g_found[who];
        if (resolve(g_bound[who], who, r, addr)) mask |= 1u << who;
        g_found[who] = {};
        g_ambiguous[who] = false;
    }
    g_scanOffset = 0;
    g_missed = (wanted & ~mask) ? std::min(g_missed + 1, 5) : 0;
    g_retryAt = now + static_cast<ULONGLONG>(std::min(30000, 2000 * (1 << std::max(0, g_missed - 1))));
    return mask;
}
Value skillValue(const Record& r, Skill s) { return s == Strength ? r.strength : s == Cardio ? r.cardio : Value{r.focusLevel, r.focusPoints, 0}; }
bool read(int who, Skill s, Value& out) {
    Record r;
    uintptr_t address;
    if (who < 0 || who > 1 || !resolve(g_bound[who], who, r, address)) return false;
    out = skillValue(r, s);
    return true;
}
bool replaceBytes(uintptr_t field, const void* before, const void* after, size_t size) {
    unsigned char current[sizeof(Value)];
    SIZE_T n = 0;
    void* dest = reinterpret_cast<void*>(field);
    return size <= sizeof(current) && ReadProcessMemory(GetCurrentProcess(), dest, current, size, &n) && n == size &&
           !memcmp(before, current, size) && WriteProcessMemory(GetCurrentProcess(), dest, after, size, &n) && n == size;
}

// The game's side of a level change: its stat, the body's muscle and the reward on max health / stamina (Kerosene's
// syncStat, syncAppearance, syncRewards). Character attributes: a lead's id (0x0CDE8ACB5D22736D), then get / set an
// attribute's base rank on it (0x5BEA2E0B99571F5A / 0xC9441974E6FA0BD7), as Kerosene calls them.
constexpr uint64_t kCharId = 0x0CDE8ACB5D22736Dull, kAttrGet = 0x5BEA2E0B99571F5Aull, kAttrSet = 0xC9441974E6FA0BD7ull;
constexpr int kAttrMuscle = 29, kAttrMaxHealth = 30, kAttrMaxStamina = 31, kAttrMax = 1000;
int characterId(int who) {
    if (who < 0 || who > 1 || !nativeExists(kCharId) || !nativeExists(kAttrGet) || !nativeExists(kAttrSet)) return -1;
    const int id = vh::invoke<int>(kCharId, kCharacters[who]);
    return id < 0 ? -1 : id;
}
int attribute(int id, int which) { return vh::invoke<int>(kAttrGet, id, which); }
bool playing(int who) { return static_cast<uint32_t>(PLAYER::VI_GET_PLAYER_CHARACTER_HASH(PLAYER::GET_PLAYER_INDEX())) == kCharacters[who]; }
int playingAs() { return playing(0) ? 0 : playing(1) ? 1 : -1; }
void setAttribute(int who, int id, int which, int rank) {
    if (attribute(id, which) != rank) vh::invoke<void>(kAttrSet, id, which, rank);
    if (playing(who)) {
        const Ped p = me();
        if (p.valid() && ATTRIBUTE::GET_ATTRIBUTE_RANK(p, which) != rank) ATTRIBUTE::SET_ATTRIBUTE_BASE_RANK(p, which, rank);
    }
}
void syncStat(int who, Skill s, int level) {
    alignas(16) unsigned id[4] = {0x29BF0DEEu, s == Strength ? 0xBA36579Au : s == Cardio ? 0x151FA137u : 0xE391E9E5u, kScopes[who], ~0u};
    const Any key = reinterpret_cast<Any>(id);
    alignas(16) int64_t old = -1;
    if (STATS::STAT_ID_IS_VALID(key) && STATS::STAT_ID_GET_INT(key, reinterpret_cast<Any>(&old)) && static_cast<int>(old) != level)
        STATS::STAT_ID_SET_INT(key, level);
}
void syncAppearance(int who, int level) {
    constexpr int muscleLook[] = {40, 60, 80, 90, 100};
    const int id = characterId(who);
    if (id < 0 || level < 0 || level > highest(who, Strength)) return;
    const int old = attribute(id, kAttrMuscle);
    if (old < 0 || old > 100) return;
    setAttribute(who, id, kAttrMuscle, who == 0 && level == kTopRegular ? 100 : muscleLook[level]);
}
void syncRewards(int who, Skill s, int from, int to) {
    if (s == Focus) return;
    const int steps = std::min(to, kTopRegular) - std::min(from, kTopRegular);
    const int id = steps ? characterId(who) : -1;
    if (id < 0) return;
    const int which = s == Strength ? kAttrMaxHealth : kAttrMaxStamina;
    const int old = attribute(id, which);
    if (old < 1 || old > kAttrMax) return;
    const int target = std::min(kAttrMax, std::max(1, old + steps * kRewardPerLevel));
    setAttribute(who, id, which, target);
    logLine((std::string("ViceMenu: training: ") + kWho[who] + (s == Strength ? " max health " : " max stamina ") + std::to_string(old) +
            " -> " + std::to_string(target)).c_str());
}
bool write(int who, Skill s, Value desired) {
    Record r;
    uintptr_t base;
    const Arena live = currentArena();
    if (!g_arena.base || live.base != g_arena.base || live.size != g_arena.size || who < 0 || who > 1 || !allowed(who, s, desired) ||
        !resolve(g_bound[who], who, r, base))
        return false;
    const Value old = skillValue(r, s);
    const size_t bytes = s == Focus ? 2 * sizeof(int) : sizeof(Value);
    const uintptr_t field = base + (s == Strength ? offsetof(Record, strength) : s == Cardio ? offsetof(Record, cardio) : offsetof(Record, focusLevel));
    if (!(old == desired) && !replaceBytes(field, &old, &desired, bytes)) return false;
    if (s == Strength) {
        // Body types 0..15: four strength and four weight grades; Lucia's fifth strength grade is type 16.
        const int shape = std::min(16, 4 * desired.level + r.weight);
        if (shape != r.body && !replaceBytes(base + offsetof(Record, body), &r.body, &shape, sizeof(shape))) {
            if (!(old == desired)) replaceBytes(field, &desired, &old, bytes);
            return false;
        }
    }
    if (old.level != desired.level) {
        syncStat(who, s, desired.level);
        if (s == Strength) syncAppearance(who, desired.level);
        syncRewards(who, s, old.level, desired.level);
    }
    Value verify;
    return read(who, s, verify) && verify == desired;
}

// ---- The rows (Player & Vitals > Training) ----
struct Freeze {
    bool on = false;
    Value target;
};
Freeze g_freeze[2][3];
int g_who = 0;     // 0 Jason, 1 Lucia: set once to whoever you play
bool g_whoSet = false;
int g_skill = 0;   // 0 all three, 1 strength, 2 cardio, 3 focus
int g_level = 3;   // 0..3: levels 1..4
bool g_freezeShown = false;
bool g_loaded = false;
std::function<void()> g_pending;
int g_pendingWho = -1;
ULONGLONG g_pendingUntil = 0, g_nextCheck = 0;

std::wstring file() { return menuFile(L"ViceMenu_Training.ini").wstring(); }
void save() {
    std::string text = "# VINCO training freezes: who.skill=level,points,workouts (level counts from 0)\n";
    for (int who = 0; who < 2; ++who)
        for (int s = 0; s < 3; ++s)
            if (g_freeze[who][s].on) {
                const Value& v = g_freeze[who][s].target;
                text += std::string(who ? "lucia." : "jason.") + kSkill[s] + "=" + std::to_string(v.level) + "," + std::to_string(v.points) +
                        "," + std::to_string(v.sessions) + "\n";
            }
    writeFileAtomic(file(), text);
}
void load() {
    if (g_loaded) return;
    g_loaded = true;
    std::ifstream in(file(), std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        for (int who = 0; who < 2; ++who)
            for (int s = 0; s < 3; ++s) {
                const std::string key = std::string(who ? "lucia." : "jason.") + kSkill[s] + "=";
                if (line.rfind(key, 0) != 0) continue;
                Value v;
                if (sscanf_s(line.c_str() + key.size(), "%d,%d,%d", &v.level, &v.points, &v.sessions) == 3 &&
                    allowed(who, static_cast<Skill>(s), v))
                    g_freeze[who][s] = {true, v};
            }
    }
}
bool anyFrozen() {
    for (auto& c : g_freeze)
        for (auto& f : c)
            if (f.on) return true;
    return false;
}
int who() { return std::clamp(g_who, 0, 1); }
std::vector<Skill> chosenSkills() {
    if (g_skill == 1) return {Strength};
    if (g_skill == 2) return {Cardio};
    if (g_skill == 3) return {Focus};
    return {Strength, Cardio, Focus};
}
std::string chosenName() { return g_skill == 0 ? "strength, cardio and focus" : kSkill[g_skill - 1]; }
void refreshShown() {
    load();
    bool all = true;
    for (Skill s : chosenSkills()) all = all && g_freeze[who()][s].on;
    g_freezeShown = all;
}
// Runs FN as soon as the lead's record is found (searched for now), or says why not within 15 s.
void withRecord(int w, std::function<void()> fn) {
    load();
    g_located = ready(1u << w);
    if (g_located & (1u << w)) return fn();
    g_pending = std::move(fn), g_pendingWho = w, g_pendingUntil = GetTickCount64() + 15000;
    notify(std::string("Training: looking for ") + kWho[w] + "'s values (a second or two)");
}
std::string describe(int w) {
    std::string out = std::string(kWho[w]) + ":";
    for (int s = 0; s < 3; ++s) {
        Value v;
        if (!read(w, static_cast<Skill>(s), v)) return std::string(kWho[w]) + ": the values could not be read";
        out += std::string(s ? "," : "") + " " + kSkill[s] + " " + std::to_string(v.level + 1) + (g_freeze[w][s].on ? " (frozen)" : "");
    }
    return out;
}
// Sets the chosen skills of the chosen lead to LEVEL (0-based), progress at zero. A frozen skill keeps the new value.
void setLevel(int level, const char* what) {
    const int w = who();
    withRecord(w, [w, level, what] {
        int changed = 0, failed = 0;
        bool frozenChanged = false;
        for (Skill s : chosenSkills()) {
            Value v;
            if (!read(w, s, v)) { ++failed; continue; }
            if (s == Strength && w == 1 && v.level > kTopRegular && level == kTopRegular) continue;  // Lucia's special body stays
            const Value want{std::min(level, highest(w, s)), 0, 0};
            if (v == want) continue;
            if (!write(w, s, want)) { ++failed; continue; }
            ++changed;
            if (g_freeze[w][s].on) g_freeze[w][s].target = want, frozenChanged = true;
        }
        if (frozenChanged) save();
        if (failed) return notify("Training: " + std::to_string(failed) + " value(s) could not be written - try again outside menus and cutscenes");
        notify(changed ? std::string(kWho[w]) + ": " + chosenName() + " " + what : std::string(kWho[w]) + ": already there");
    });
}
void setFreeze(bool on) {
    const int w = who();
    load();
    if (!on) {
        for (Skill s : chosenSkills()) g_freeze[w][s].on = false;
        save();
        return notify(std::string(kWho[w]) + ": " + chosenName() + " no longer frozen");
    }
    withRecord(w, [w] {
        int held = 0;
        for (Skill s : chosenSkills()) {
            Value v;
            if (!read(w, s, v)) continue;
            g_freeze[w][s] = {true, v};
            ++held;
        }
        save();
        refreshShown();
        notify(held ? std::string(kWho[w]) + ": " + chosenName() + " frozen at what it is now (kept after loads)"
                    : std::string(kWho[w]) + ": the values could not be read");
    });
}
// Once a second while something is frozen or a row waits; nothing at all otherwise.
void tick() {
    load();
    if (!g_whoSet && me().valid()) {
        g_whoSet = true;
        const int p = playingAs();
        if (p >= 0) g_who = p;
        refreshShown();
    }
    const ULONGLONG now = GetTickCount64();
    if (g_pending && now > g_pendingUntil) {
        g_pending = nullptr;
        notify(getGameVersion() != vhwallet::kGameBuild ? "Training: needs game build 1.0.2.1"
                                                         : "Training: the values were not found - play as that character, then try again");
    }
    unsigned wanted = g_pending ? 1u << g_pendingWho : 0u;
    for (int w = 0; w < 2; ++w)
        for (auto& f : g_freeze[w])
            if (f.on) wanted |= 1u << w;
    if (!wanted) return;
    // A search in progress runs every frame (1 MiB each); a found record is checked once a second.
    if (!g_scanOffset && now < g_nextCheck) return;
    g_nextCheck = now + 1000;
    const unsigned was = g_located;
    g_located = ready(wanted);
    if (was != g_located)
        logLine(("ViceMenu: training: found Jason=" + std::to_string(g_located & 1u) + " Lucia=" + std::to_string((g_located >> 1) & 1u)).c_str());
    if (g_pending && (g_located & (1u << g_pendingWho))) {
        auto fn = std::move(g_pending);
        g_pending = nullptr;
        fn();
    }
    for (int w = 0; w < 2; ++w) {
        if (!(g_located & (1u << w))) continue;
        for (int s = 0; s < 3; ++s) {
            Freeze& f = g_freeze[w][s];
            Value v;
            if (!f.on || !read(w, static_cast<Skill>(s), v) || v == f.target) continue;
            if (write(w, static_cast<Skill>(s), f.target))
                logLine((std::string("ViceMenu: training: ") + kWho[w] + " " + kSkill[s] + " put back to level " + std::to_string(f.target.level + 1)).c_str());
        }
    }
}
std::vector<std::string> whoNames() { return {"Jason", "Lucia"}; }
}  // namespace vhtrain

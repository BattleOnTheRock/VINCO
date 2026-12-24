// hook/parts.cpp without a running game: the addresses out of the game's own file (VINCO_GAME_EXE or the first argument), and a made-up
// game with the same byte patterns, a lock, a catalogue and a vehicle whose lists change as the game changes them.
#include "../hook/parts.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../hook/inner.h"
#include "support/check.h"

using namespace vinco;
using parts::Code;

namespace {
uint8_t* image;  // what the hook takes for the game
uint64_t imageSize;
std::vector<std::string> lines;
bool script = true, guardOn = true;
uint32_t depth = 0;  // how deep the made-up lock is held
int asked = 0, givenBack = 0;
std::map<uint64_t, NativeHandler> handlers;

uint64_t num(const void* p) { return reinterpret_cast<uint64_t>(p); }
template <class T>
void set(void* at, size_t offset, T value) {
    std::memcpy(static_cast<uint8_t*>(at) + offset, &value, sizeof value);
}
bool said(const char* part) {
    for (const std::string& l : lines)
        if (l.find(part) != std::string::npos) return true;
    return false;
}
std::string hex(uint64_t v) {
    char s[32];
    std::snprintf(s, sizeof s, "0x%llX", static_cast<unsigned long long>(v));
    return s;
}
}  // namespace

// ---- what parts.cpp needs of the hook -------------------------------------------------------------------------------
namespace vinco {
void say(const char* format, ...) {
    char text[1000];
    va_list values;
    va_start(values, format);
    std::vsnprintf(text, sizeof text, format, values);
    va_end(values);
    lines.emplace_back(text);
}
uint8_t* gameBase() { return image; }
uint64_t gameSize() { return imageSize; }
bool readMemory(const void* from, void* to, size_t bytes) {
    ++asked;
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(from, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    if (num(from) + bytes > num(m.BaseAddress) + m.RegionSize) return false;
    std::memcpy(to, from, bytes);
    return true;
}
bool inScript() { return script; }
uint32_t lockDepth() { return guardOn ? depth : 0; }
void giveLockBack(uint32_t before, const char*) {
    if (guardOn) givenBack += static_cast<int>(depth - before), depth = before;
}
NativeHandler handlerOf(uint64_t id) { return handlers.count(id) ? handlers[id] : nullptr; }
}  // namespace vinco

// ---- the game's file, laid out as Windows does it -------------------------------------------------------------------
static bool mapGame(const char* path) {
    FILE* f = nullptr;
    if (!path || fopen_s(&f, path, "rb") || !f) return false;
    std::vector<uint8_t> head(0x1000);
    bool ok = std::fread(head.data(), 1, head.size(), f) == head.size() && head[0] == 'M';
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(head.data() + (ok ? reinterpret_cast<IMAGE_DOS_HEADER*>(head.data())->e_lfanew : 0));
    ok = ok && num(nt + 1) < num(head.data() + 0x800) && nt->Signature == IMAGE_NT_SIGNATURE;
    if (ok) {
        imageSize = nt->OptionalHeader.SizeOfImage;
        image = static_cast<uint8_t*>(VirtualAlloc(nullptr, imageSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        const auto* s = IMAGE_FIRST_SECTION(nt);
        ok = image != nullptr;
        for (int i = 0; ok && i < nt->FileHeader.NumberOfSections && num(s + i + 1) <= num(head.data() + head.size()); ++i) {
            const uint64_t bytes = std::min<uint64_t>(s[i].SizeOfRawData, imageSize - s[i].VirtualAddress);
            ok = s[i].VirtualAddress < imageSize && !_fseeki64(f, s[i].PointerToRawData, SEEK_SET) && std::fread(image + s[i].VirtualAddress, 1, bytes, f) == bytes;
        }
    }
    std::fclose(f);
    return ok;
}

static void testGameFile(const char* path) {
    if (!mapGame(path)) {
        std::puts("SKIPPED: the addresses in the game's own file (VINCO_GAME_EXE names none that can be read)");
        return;
    }
    const uint64_t base = num(image);
    Code c;
    const char* why = "";
    check("the game's file: everything is found", parts::decode(base + 0x4A7E390, base + 0x4A8CF40, base, imageSize, &c, &why), why);
    const struct { const char* name; uint64_t got, want; } kAddresses[] = {
        {"the lock", c.lock, 0xAAD44E0}, {"taking it", c.take, 0x4B40}, {"giving it", c.give, 0x4D9DAB0}, {"entity to object", c.objectOf, 0xD35050},
        {"id to component", c.componentOf, 0x4E68150}, {"put on", c.putOn, 0x3D1E560}, {"take off", c.takeOff, 0x3D1E200},
        {"the catalogue", c.catalogue, 0xAB83EB8}, {"the records", c.records, 0xAB83EC0}};
    for (const auto& a : kAddresses) check(std::string("the game's file: ") + a.name, a.got - base == a.want, hex(a.got - base));
    check("the game's file: offsets", c.componentId == 0x9C && c.count == 0x304 && c.list == 0x308 && c.off == 0x290 && c.on == 0x288);
    VirtualFree(image, 0, MEM_RELEASE);
    image = nullptr;
}

// ---- the made-up game -----------------------------------------------------------------------------------------------
namespace {
constexpr uint64_t kAdd = 0x1000, kA = 0x1400, kB = 0x1800, kC = 0x1C00, kRemove = 0x2000, kD = 0x2400, kE = 0x2800;
constexpr uint64_t kTake = 0x3000, kGive = 0x3040, kObjectOf = 0x3080, kComponentOf = 0x30C0, kLock = 0x5000, kCatalogue = 0x5100, kRecords = 0x5108;

struct Mark {  // a byte the search needs
    uint64_t at;
    const char* step;
};
std::vector<Mark> needed;
void put(uint64_t at, std::initializer_list<int> bytes, const char* step) {  // step null: not needed
    for (const int b : bytes) {
        if (b >= 0) image[at] = static_cast<uint8_t>(b);
        if (b >= 0 && step) needed.push_back({at, step});
        ++at;
    }
}
void lead(uint64_t at, uint64_t to) { set(image, at, static_cast<int32_t>(static_cast<int64_t>(to) - static_cast<int64_t>(at + 4))); }
void jumpTo(uint64_t at, const void* function) {  // jmp [rip]: 14 bytes
    put(at, {0xFF, 0x25, 0, 0, 0, 0}, nullptr);
    set(image, at + 6, num(function));
}

struct alignas(8) Record {
    uint8_t bytes[0x28] = {};
};
constexpr int kRecordCount = 8;
constexpr uint64_t kPage = 0x1000;    // the records have three pages: the first one, one between, and one for a single record
Record* records;                      // [0] is not used: its offset would be 0
uint32_t offsets[kRecordCount];
uint8_t catalogue[0x28];
struct Waiting {
    uint8_t bytes[0x10] = {};
    uint64_t records[8] = {};
} off, on;
std::vector<uint64_t> onCar;
alignas(8) uint8_t component[0x400], object[0x100];
const VincoRef kCar = {0x10, 0x20}, kPerson = {0x30, 0x40}, kFaulty = {0x50, 0x60};

uint32_t idAt(int i) { return 0x1000u * static_cast<uint32_t>(i); }
uint64_t recordAt(int i) { return num(&records[i]); }
uint8_t markAt(int i) { return records[i].bytes[0x19]; }

void take(void* lock) { check("the lock itself is taken", lock == image + kLock), ++depth; }
void give(void* lock) { check("the lock itself is given back", lock == image + kLock && depth > 0), --depth; }
__declspec(noinline) void crash() { *reinterpret_cast<volatile int*>(0x650) = 1; }
void* objectOf(const VincoRef* v) {
    check("the entity lies at a multiple of 16", (num(v) & 15) == 0 && depth > 0);
    if (v->a == kFaulty.a) ++depth, crash();
    return v->a == kCar.a && v->b == kCar.b ? object : nullptr;
}
int zeroAsked = 0;
void* componentOf(uint32_t id) { return zeroAsked += !id, id == 0x4711 || !id ? component : nullptr; }  // 0 is a place in the game's table like any other

struct Seen {  // of the last change
    int calls = 0;
    uint64_t component = 0, record = 0;
    uint32_t id = 0, zero = 9, expand = 9, depth = 0;
    std::string marks;  // of the records 1..7 during the call
} seen;
enum { kNoFault, kFaultFirst, kFaultLocked } fault = kNoFault;
enum { kStays, kClosed, kGone } pageInCall = kStays;  // what happens to the page of the single record during the call
Record* farRecord() { return reinterpret_cast<Record*>(reinterpret_cast<uint8_t*>(records) + 2 * kPage); }
void closePage() {
    DWORD old;
    if (pageInCall == kClosed) VirtualProtect(farRecord(), kPage, PAGE_READONLY, &old);
#pragma warning(suppress : 6250)  // only the memory goes, the addresses stay taken
    if (pageInCall == kGone) VirtualFree(farRecord(), kPage, MEM_DECOMMIT);
}
DWORD protection() {
    MEMORY_BASIC_INFORMATION m = {};
    return VirtualQuery(farRecord(), &m, sizeof m) ? m.Protect : 0;
}
std::string marksNow() {
    std::string s;
    for (int i = 1; i < kRecordCount; ++i) s += static_cast<char>('0' + markAt(i));
    return s;
}
void putOn(uint64_t c, uint64_t record, uint32_t zero, uint32_t expand) {
    ++seen.calls, seen.component = c, seen.record = record, seen.zero = zero & 0xFF, seen.expand = expand & 0xFF, seen.depth = depth, seen.marks = marksNow();
    closePage();
    if (fault == kFaultLocked) ++depth;
    if (fault) crash();
}
void takeOff(uint64_t c, uint32_t id, uint32_t zero) {
    ++seen.calls, seen.component = c, seen.id = id, seen.zero = zero & 0xFF, seen.depth = depth, seen.marks = marksNow();
    closePage();
    if (fault) crash();
}

void build() {
    needed.clear();
    std::memset(image, 0xCC, imageSize);
    put(kAdd, {0x56, 0x57}, nullptr);
    put(kAdd + 0x0F, {0x48, 0x8D, 0x3D, -1, -1, -1, -1, 0x48, 0x89, 0xF9, 0xE8}, "add: the lock");
    needed.erase(needed.end() - 3, needed.end() - 1);  // which register: not looked at
    lead(kAdd + 0x12, kLock), lead(kAdd + 0x1A, kTake);
    put(kAdd + 0x2D, {0xC5, 0xF8, 0x29, 0x01, 0xE8}, "add: the call"), lead(kAdd + 0x32, kA);
    put(kAdd + 0x3D, {0x5F, 0x5E, 0xE9}, "add: giving"), lead(kAdd + 0x40, kGive);
    put(kA + 0x20, {0x89, 0xD6, 0xE8}, "A: from the entity"), lead(kA + 0x23, kObjectOf);
    put(kA + 0x2C, {0x8B, 0x88, -1, -1, -1, -1, 0xE8}, "A: from the object"), set(image, kA + 0x2E, 0x9Cu), lead(kA + 0x33, kComponentOf);
    put(kA + 0x3A, {0x89, 0xF2, 0x48, 0x83, 0xC4, -1, 0x5E, 0xE9}, "A: the way to B"), lead(kA + 0x42, kB);
    put(kB + 0x02, {0x48, 0x8B, 0x05}, "B: the catalogue"), lead(kB + 0x05, kCatalogue);
    put(kB + 0x2B, {0x44, 0x8B, 0x40, 0x14}, "B: the number"), put(kB + 0x38, {0x4C, 0x8B, 0x48, 0x18}, "B: the list");
    put(kB + 0x3C, {0x4C, 0x8B, 0x15}, "B: the records"), lead(kB + 0x3F, kRecords);
    put(kB + 0x59, {0x39, 0x56, 0x20}, "B: the id"), put(kB + 0xB6, {0x80, 0x78, 0x19, 0x01}, "B: the mark");
    put(kB + 0xC2, {0x41, 0xB1, 0x01, 0x5F, 0x5E, 0xE9}, "B: the way to putting on"), lead(kB + 0xC8, kC);
    jumpTo(kC, reinterpret_cast<void*>(&putOn));
    put(kC + 0x20, {0x8B, 0x89}, "putting on: the number"), set(image, kC + 0x22, 0x304u);
    put(kC + 0x29, {0x48, 0x8B, 0x96}, "putting on: the parts"), set(image, kC + 0x2C, 0x308u);
    put(kC + 0x39, {0x48, 0x8B, 0x86}, "putting on:"), set(image, kC + 0x3C, 0x290u);
    put(kC + 0x80, {0x48, 0x8B, 0x86}, "putting on: what waits to go on"), set(image, kC + 0x83, 0x288u);
    put(kRemove, {0x56, 0x57}, nullptr);
    put(kRemove + 0x2D, {0xC5, 0xF8, 0x29, 0x01, 0xE8}, "remove: the call"), lead(kRemove + 0x32, kD);
    put(kD + 0x3A, {0x89, 0xF2, 0x45, 0x31, 0xC0, 0x48, 0x83, 0xC4, -1, 0x5E, 0xE9}, "D: the way"), lead(kD + 0x45, kE);
    put(kE, {0x41, 0x57, 0x41, 0x56}, "taking off does not"), put(kE + 4, {0x41, 0x5E, 0x41, 0x5F}, nullptr);
    jumpTo(kE + 8, reinterpret_cast<void*>(&takeOff));
    jumpTo(kTake, reinterpret_cast<void*>(&take)), jumpTo(kGive, reinterpret_cast<void*>(&give));
    jumpTo(kObjectOf, reinterpret_cast<void*>(&objectOf)), jumpTo(kComponentOf, reinterpret_cast<void*>(&componentOf));

    for (int i = 1; i < kRecordCount; ++i) {
        records[i] = {};
        set(records[i].bytes, 0x20, idAt(i));
        offsets[i - 1] = static_cast<uint32_t>(i * sizeof(Record));
    }
    std::memset(catalogue, 0, sizeof catalogue);
    set(catalogue, 0x14, uint32_t{kRecordCount - 1}), set(catalogue, 0x18, num(offsets));
    set(image, kCatalogue, num(catalogue)), set(image, kRecords, num(records));
}
void car(std::initializer_list<int> has, std::initializer_list<int> goesOff, std::initializer_list<int> comesOn) {
    onCar.clear();
    for (const int i : has) onCar.push_back(recordAt(i));
    const auto wait = [](Waiting& w, std::initializer_list<int> which) {
        uint32_t n = 0;
        for (const int i : which) w.records[n++] = recordAt(i);
        set(w.bytes, 0xC, n);
    };
    wait(off, goesOff), wait(on, comesOn);
    set(object, 0x9C, 0x4711u);
    set(component, 0x304, static_cast<uint32_t>(onCar.size())), set(component, 0x308, num(onCar.data()));
    set(component, 0x290, goesOff.size() ? num(&off) : 0), set(component, 0x288, comesOn.size() ? num(&on) : 0);
}
void fresh() {
    parts::forgetAll();
    build();
    car({1, 2, 3}, {}, {});
    lines.clear();
    handlers[parts::kAddNative] = reinterpret_cast<NativeHandler>(image + kAdd);
    handlers[parts::kRemoveNative] = reinterpret_cast<NativeHandler>(image + kRemove);
    seen = {}, fault = kNoFault, depth = 0, givenBack = 0, script = guardOn = true;
}
bool holds(const uint32_t* got, int n, std::initializer_list<int> want) {
    if (n != static_cast<int>(want.size())) return false;
    for (const int i : want)
        if (*got++ != idAt(i)) return false;
    return true;
}
}  // namespace

static void testSearch() {
    fresh();
    const uint64_t base = num(image);
    const auto run = [&](const char** why) {
        Code c;
        return parts::decode(base + kAdd, base + kRemove, base, imageSize, &c, why);
    };
    const char* why = "";
    check("the made-up game is read", run(&why), why);
    int wrong = 0;
    for (const Mark& m : needed) {
        image[m.at] ^= 0x10;
        why = "";
        if (run(&why) || !std::strstr(why, m.step)) ++wrong, std::printf("      byte %s, step \"%s\": \"%s\"\n", hex(m.at).c_str(), m.step, why);
        image[m.at] ^= 0x10;
    }
    check("one byte changed: off, with the step that failed", wrong == 0 && needed.size() > 70, std::to_string(needed.size()) + " bytes");
    const struct { const char* name; uint64_t at; uint64_t to; } kLeads[] = {
        {"add: the lock", kAdd + 0x12, 0x700000}, {"add: the lock", kAdd + 0x1A, 0x700000}, {"add: giving", kAdd + 0x40, 0x700000}, {"routine A", kAdd + 0x32, 0x700000},
        {"A: leads", kA + 0x23, 0x700000}, {"A: leads", kA + 0x33, 0x700000}, {"routine B", kA + 0x42, 0x700000}, {"B: the catalogue leads", kB + 5, kCatalogue + 1},
        {"B: the catalogue leads", kB + 0x3F, 0x700000}, {"putting on is not", kB + 0xC8, 0x700000}, {"routine D", kRemove + 0x32, 0x700000}, {"taking off is not", kD + 0x45, 0x700000}};
    for (const auto& l : kLeads) {
        int32_t was;
        std::memcpy(&was, image + l.at, 4);
        lead(l.at, l.to);
        check(std::string("leads out of the game: ") + l.name, !run(&why) && std::strstr(why, l.name), why);
        set(image, l.at, was);
    }
    set(image, kC + 0x2C, 0x30Cu);
    check("the lists must lie side by side", !run(&why) && std::strstr(why, "as expected"));
    set(image, kC + 0x2C, 0x308u), set(image, kC + 0x83, 0x280u);
    check("the waiting lists, too", !run(&why) && std::strstr(why, "as expected"));
    set(image, kC + 0x83, 0x288u);
    for (const uint64_t native : {kAdd, kRemove})
        for (const uint8_t jump : {uint8_t{0xE9}, uint8_t{0xFF}}) {
            image[native] = jump;
            check("a detour on a native", !run(&why) && std::strstr(why, "detour"), why);
            image[native] = 0x56;
        }
    check("no native", !parts::decode(0, base + kRemove, base, imageSize, nullptr, &why) && !parts::decode(base + kAdd, 0, base, imageSize, nullptr, &why));
    check("and again as before", run(&why));
}

static void testList() {
    uint32_t got[16] = {};
    fresh();
    check("before the addresses are decided: off", parts::list(&kCar, got, 16) == -1 && !parts::add(&kCar, idAt(1)) && !parts::drop(&kCar, idAt(1)) && !depth);
    parts::decide();
    check("ready", said("are ready"));
    check("the list", holds(got, parts::list(&kCar, got, 16), {1, 2, 3}) && depth == 0);
    car({1, 2, 3, 4}, {2, 4}, {5, 6});
    check("without what comes off, with what goes on", holds(got, parts::list(&kCar, got, 16), {1, 3, 5, 6}));
    car({1, 2, 2}, {}, {2, 5, 1});
    check("none twice", holds(got, parts::list(&kCar, got, 16), {1, 2, 5}));
    std::memset(got, 0, sizeof got);
    check("more than fits: the number, and only what fits", parts::list(&kCar, got, 2) == 3 && got[1] == idAt(2) && got[2] == 0);
    check("only the number", parts::list(&kCar, nullptr, 16) == 3 && parts::list(&kCar, got, 0) == 3 && parts::list(&kCar, got, -5) == 3);
    car({}, {}, {});
    check("no parts at all", parts::list(&kCar, got, 16) == 0);
    set(component, 0x304, 4097u);
    check("more than 4,096: not a list", parts::list(&kCar, got, 16) == -1);
    car({1}, {}, {1});
    set(on.bytes, 0xC, 4097u);
    check("a waiting list, too", parts::list(&kCar, got, 16) == -1);
    car({1, 2}, {}, {});
    onCar[1] = 3;
    check("a record that is none", parts::list(&kCar, got, 16) == -1);
    car({1, 2, 3}, {}, {});
    check("not a vehicle", parts::list(&kPerson, got, 16) == -1);
    set(object, 0x9C, 1u);
    check("a vehicle without parts", parts::list(&kCar, got, 16) == -1 && !parts::add(&kCar, idAt(1)));
    zeroAsked = 0, seen = {};
    set(object, 0x9C, 0u);
    check("a vehicle that is being removed has no number", parts::list(&kCar, got, 16) == -1 && !parts::add(&kCar, idAt(1)) && !parts::drop(&kCar, idAt(1)));
    check("0 is not looked up, nothing is changed", !zeroAsked && !seen.calls && depth == 0, std::to_string(zeroAsked) + " " + std::to_string(seen.calls));
    set(object, 0x9C, 0x4711u);
    check("with its number it has its parts again", parts::list(&kCar, got, 16) == 3);
    const VincoRef none = {};
    check("none, null", parts::list(&none, got, 16) == -1 && parts::list(nullptr, got, 16) == -1);
    lines.clear(), script = false;
    check("outside of a script", parts::list(&kCar, got, 16) == -1 && !parts::add(&kCar, idAt(4)) && lines.size() == 1);
    script = true;
    asked = 0;
    for (int i = 0; i < 100; ++i) parts::list(&kCar, got, 16);
    check("a list asks Windows nothing", asked == 0 && depth == 0);

    std::vector<uint64_t> many(4096, 0);  // a full list of different parts
    std::vector<Record> lots(4096);
    for (uint32_t i = 0; i < 4096; ++i) set(lots[i].bytes, 0x20, i + 1), many[i] = num(&lots[i]);
    set(component, 0x304, 4096u), set(component, 0x308, num(many.data()));
    std::vector<uint32_t> all(5000);
    check("4,096 parts", parts::list(&kCar, all.data(), 5000) == 4096 && all[4095] == 4096);
}

static void testChange() {
    for (const bool sorted : {true, false}) {
        const std::string how = sorted ? "in order: " : "out of order: ";
        fresh();
        if (!sorted) std::swap(offsets[0], offsets[5]), offsets[2] = 0;  // an empty place: 3 is not in the catalogue
        records[2].bytes[0x19] = 1, records[3].bytes[0x19] = 7, records[5].bytes[0x19] = 1, records[6].bytes[0x19] = 2;
        parts::decide();
        check(how + "put on", parts::add(&kCar, idAt(4)) == 1 && seen.calls == 1 && seen.component == num(component) && seen.record == recordAt(4) && seen.zero == 0);
        check(how + "not one that stands alone", seen.expand == 0);
        check(how + "the parts of the car are marked, nothing else", seen.marks == "1110120", seen.marks);
        check(how + "the marks are put back", marksNow() == "0170120", marksNow());
        check(how + "under the lock, and free again", seen.depth == 1 && depth == 0);
        check(how + "one that stands alone", parts::add(&kCar, idAt(5)) == 1 && seen.expand == 1);
        check(how + "one that is on already", parts::add(&kCar, idAt(1)) == 1 && seen.expand == 0 && marksNow() == "0170120");
        const int calls = seen.calls;
        check(how + "not in the catalogue", !parts::add(&kCar, 0x1001) && !parts::add(&kCar, 1) && !parts::add(&kCar, 0xFFFFFFFF) && !parts::add(&kCar, 0) &&
                                                !parts::drop(&kCar, 0x1001) && seen.calls == calls && depth == 0);
        check(how + "not a vehicle", !parts::add(&kPerson, idAt(4)) && !parts::drop(&kPerson, idAt(4)) && !parts::add(nullptr, idAt(4)) && seen.calls == calls);
        check(how + "take off", parts::drop(&kCar, idAt(1)) == 1 && seen.id == idAt(1) && seen.zero == 0 && seen.component == num(component));
        check(how + "only its own mark is set", seen.marks == "1170120" && marksNow() == "0170120", seen.marks);
        check(how + "take off one with the mark", parts::drop(&kCar, idAt(2)) == 1 && seen.marks == "0170120" && marksNow() == "0170120");
        for (int i = 1; i < kRecordCount; ++i)
            if (sorted || i != 3) check(how + "every part is found", parts::add(&kCar, idAt(i)) == 1 && seen.record == recordAt(i));
    }

    // a double in the list: the first look must not be lost
    fresh();
    records[2].bytes[0x19] = 3;
    parts::decide();
    car({2, 1, 2, 2}, {}, {});
    check("a part twice in the list", parts::add(&kCar, idAt(4)) == 1 && seen.marks == "1100000" && marksNow() == "0300000", marksNow());

    // faults
    lines.clear();
    fault = kFaultFirst;
    check("a fault while putting on", !parts::add(&kCar, idAt(4)) && said("putting on: fault C0000005"));
    check("the marks are put back, the lock is free", marksNow() == "0300000" && depth == 0 && givenBack == 1);
    fault = kFaultLocked;
    check("a fault with the lock taken twice", !parts::add(&kCar, idAt(4)) && depth == 0 && givenBack == 3);
    fault = kNoFault;
    check("a good one in between", parts::add(&kCar, idAt(4)) == 1);
    fault = kFaultFirst, guardOn = false;
    check("without the lock guard our own turn is given back", !parts::drop(&kCar, idAt(1)) && depth == 0 && marksNow() == "0300000");
    fault = kNoFault, guardOn = true;
    uint32_t got[4];
    check("a fault while listing", parts::list(&kFaulty, got, 4) == -1 && depth == 0);
    check("still on", parts::list(&kCar, got, 4) == 2);
    for (int i = 0; i < 3; ++i) parts::list(&kFaulty, got, 4);
    check("three in a row: off for this run", said("off for this run") && parts::list(&kCar, got, 4) == -1 && !parts::add(&kCar, idAt(4)) && depth == 0);
    parts::decide();
    check("and it stays so", parts::list(&kCar, got, 4) == -1);

    // a catalogue that cannot be written to
    fresh();
    parts::decide();
    DWORD old;
    VirtualProtect(records, 0x1000, PAGE_READONLY, &old);
    check("read only: nothing is called", !parts::add(&kCar, idAt(4)) && !parts::drop(&kCar, idAt(1)) && !seen.calls && depth == 0 && said("cannot be written"));
    check("but it can be listed", parts::list(&kCar, got, 4) == 3);
    VirtualProtect(records, 0x1000, PAGE_READWRITE, &old);

    // decided once, before anybody can watch the natives
    fresh();
    parts::decide();
    image[kAdd] = 0xE9, image[kRemove] = 0xE9;
    parts::decide();
    check("a detour that comes later does no harm", parts::add(&kCar, idAt(4)) == 1 && lines.size() == 1);
    fresh();
    image[kAdd] = 0xFF;
    parts::decide();
    image[kAdd] = 0x56;
    parts::decide();
    check("off stays off, and says why", !parts::add(&kCar, idAt(4)) && lines.size() == 1 && said("detour"));
    fresh();
    handlers.clear();
    parts::decide();
    check("no such natives", !parts::add(&kCar, idAt(4)) && said("is not there"));
}

// The order of the ids is not known, so a search that takes one for granted must not make a part unknown.
static void testOrder() {
    // Two bytes that look like "it is in order", with the code that reads them: they are in no specification and must not be believed.
    const auto claim = [] {
        fresh();
        put(kB + 0x1F, {0x80, 0x78, 0x20, 0x01}, nullptr), put(kB + 0x25, {0x80, 0x78, 0x21, 0x01}, nullptr);
        catalogue[0x20] = catalogue[0x21] = 1;
    };
    claim();
    set(records[7].bytes, 0x20, 0x80000001u);
    std::rotate(offsets, offsets + 6, offsets + 7);  // in order as signed numbers: this one comes first
    parts::decide();
    int found = 0;
    for (int i = 1; i < 7; ++i) found += parts::add(&kCar, idAt(i)) == 1 && seen.record == recordAt(i);
    check("in order as signed numbers: every part is found", found == 6 && parts::add(&kCar, 0x80000001u) == 1 && seen.record == recordAt(7), std::to_string(found));
    int order[] = {0, 1, 2, 3, 4, 5, 6}, missed = 0, n = 0;
    do {
        if (n++ % 97) continue;  // some of the 5,040
        claim();
        for (int i = 0; i < 7; ++i) offsets[i] = static_cast<uint32_t>((order[i] + 1) * sizeof(Record));
        parts::decide();
        for (int i = 1; i < kRecordCount; ++i) missed += parts::add(&kCar, idAt(i)) != 1 || seen.record != recordAt(i);
    } while (std::next_permutation(order, order + 7));
    check("in any order at all", missed == 0, std::to_string(missed));
}

// A car whose parts lie on two pages of the catalogue, and the page of one of them can no longer be written to.
static void testLostPage() {
    Record* const lone = farRecord();
    const auto prepare = [&](int place, bool drop) {
        DWORD old;
        VirtualAlloc(lone, kPage, MEM_COMMIT, PAGE_READWRITE);
        VirtualProtect(lone, kPage, PAGE_READWRITE, &old);
        pageInCall = kStays;
        fresh();
        records[2].bytes[0x19] = 3;
        *lone = {};
        set(lone->bytes, 0x20, 0x7777u), lone->bytes[0x19] = 5;
        if (drop) offsets[6] = static_cast<uint32_t>(num(lone) - num(records));  // in the place of record 7
        parts::decide();
        car({1, 2, 3}, {}, {});
        onCar.insert(onCar.begin() + place, num(lone));
        set(component, 0x304, 4u), set(component, 0x308, num(onCar.data()));
        check("both pages are asked about", parts::add(&kCar, idAt(4)) == 1 && lone->bytes[0x19] == 5 && marksNow() == "0300000");
        seen = {}, lines.clear();
    };
    for (int place = 0; place < 4; ++place)
        for (const bool faults : {false, true}) {
            const std::string how = "place " + std::to_string(place) + (faults ? ", and a fault: " : ": ");
            prepare(place, false);
            pageInCall = kClosed, fault = faults ? kFaultFirst : kNoFault;
            const int answer = parts::add(&kCar, idAt(4));
            check("closed during the call, " + how + "every mark is put back", answer == !faults && marksNow() == "0300000" && lone->bytes[0x19] == 5, marksNow());
            check("closed during the call, " + how + "and the page is closed again", protection() == PAGE_READONLY && !said("put back") && depth == 0);
            pageInCall = kStays, fault = kNoFault, seen = {};
            check("closed during the call, " + how + "the next one asks and changes nothing", !parts::add(&kCar, idAt(4)) && !seen.calls && said("cannot be written"));

            prepare(place, false);
            pageInCall = kGone, fault = faults ? kFaultFirst : kNoFault;
            parts::add(&kCar, idAt(4));
            check("gone during the call, " + how + "all others are put back", marksNow() == "0300000" && depth == 0, marksNow());
            check("gone during the call, " + how + "and the log says so", said("could not be put back: 1"));
        }
    for (int place = 0; place < 4; ++place) {  // closed after it was asked about: the mark itself faults
        const std::string how = "closed before the call, place " + std::to_string(place) + ": ";
        prepare(place, false);
        pageInCall = kClosed, closePage(), pageInCall = kStays;
        check(how + "nothing is called", !parts::add(&kCar, idAt(4)) && !seen.calls && said("putting on: fault C0000005"));
        check(how + "every mark is put back", marksNow() == "0300000" && lone->bytes[0x19] == 5 && !said("put back") && depth == 0, marksNow());
        for (int i = 0; i < 5; ++i) parts::add(&kCar, idAt(4));
        check(how + "it is one fault, not three", !said("off for this run") && said("cannot be written") && parts::list(&kCar, nullptr, 0) == 4);
    }
    prepare(3, true);
    pageInCall = kClosed;
    check("closed while taking off", parts::drop(&kCar, 0x7777) == 1 && lone->bytes[0x19] == 5 && protection() == PAGE_READONLY && !said("put back"));
    prepare(0, false);  // open again
}

int main(int argc, char** argv) {
    char* path = nullptr;
    size_t length = 0;
    if (argc < 2) _dupenv_s(&path, &length, "VINCO_GAME_EXE");
    testGameFile(argc > 1 ? argv[1] : path);
    std::free(path);

    imageSize = 0x10000;
    image = static_cast<uint8_t*>(VirtualAlloc(nullptr, imageSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    records = static_cast<Record*>(VirtualAlloc(nullptr, 3 * kPage, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!image || !records) return 1;
    testSearch();
    testList();
    testChange();
    testOrder();
    testLostPage();
    return vtest::finish("parttest");
}

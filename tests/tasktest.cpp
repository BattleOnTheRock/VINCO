// hook/tasks.cpp without the game: a made-up image with the game's functions at their places, a thread block, scripts with their tables,
// a heap whose tasks move, and natives that write down what they get.
#include "../hook/tasks.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <limits>
#include <string>
#include <vector>

#include "../hook/inner.h"
#include "support/check.h"
#include "support/name_hash.h"

using namespace vinco;
using tasks::Kind;

// ---- the stand-in game ----------------------------------------------------------------------------------------------
namespace {
constexpr uint64_t kSize = 0x4000000, kFunctions = 0x2000, kFifth = 0x3000;
uint8_t* image;
uint64_t clockNow = 1000;
int asked = 0;  // questions to Windows
bool script = true, rightBuild = true;
uint32_t depth = 0;  // of the game's lock on this thread
std::vector<std::string> lines;
int givenBack = 0;

struct alignas(16) Block {  // the thread block
    uint8_t bytes[0x1500] = {};
};
struct Program {
    uint8_t bytes[0x160] = {};
};
struct Module {
    uint8_t bytes[0x40] = {};
};
struct Entry {
    uint64_t module, unused;
    uint32_t first, end;
};
struct alignas(16) Task {
    uint8_t bytes[0x40] = {};
};
template <class T>
void set(void* at, size_t offset, T value) {
    std::memcpy(static_cast<uint8_t*>(at) + offset, &value, sizeof value);
}
uint64_t num(const void* p) { return reinterpret_cast<uint64_t>(p); }

Block block, other;
uint64_t context[2];
struct Heap {
    uint8_t bytes[0x1620] = {};
} heap;
constexpr uint32_t kSlotBytes = 24;
uint8_t heapSlots[kSlotBytes * 4096];
void* slots[128];
int fifthCalls = 0;
bool fifthFaults = false;

struct Script {
    Program program;
    std::vector<Entry> entries;
    std::deque<Module> modules;
    std::deque<std::vector<uint8_t>> records;
    void module(uint32_t first, const std::vector<uint64_t>& types) {
        records.emplace_back(types.size() * 136);
        for (size_t i = 0; i < types.size(); ++i) set(records.back().data(), i * 136 + 0x10, types[i]);
        modules.emplace_back();
        set(modules.back().bytes, 0x30, num(records.back().data()));
        entries.push_back({num(modules.back().bytes), 0, first, first + static_cast<uint32_t>(types.size())});
        set(program.bytes, 0x144, static_cast<uint32_t>(entries.size()));
        set(program.bytes, 0x148, num(entries.data()));
    }
};
const Script* running = nullptr;

__declspec(noinline) void crash() { *reinterpret_cast<volatile int*>(0x650) = 1; }

uint64_t fifth(uint64_t c) {
    ++fifthCalls;
    if (fifthFaults) ++depth, crash();
    return c == num(context) && running ? num(running->program.bytes) : 0;
}

// The natives
struct Call {
    uint64_t id;
    std::vector<uint64_t> cells;
};
std::vector<Call> calls;
int nativeAnswer = VINCO_CALL_DONE;
uint64_t nativeTask = 1;  // 1: a real one
std::deque<Task> made;
Task* newest = nullptr;

// Holding and letting go
struct Held {
    uint32_t handle;
    Task* task;
    uint64_t* holder;
};
std::vector<Held> held;
int badLetGo = 0;
bool holdFaults = false, holdRefuses = false, letGoFaults = false;
uint32_t nextIndex = 5;

uint8_t* slotOf(uint32_t handle) { return heapSlots + size_t{handle >> 4} * kSlotBytes; }
void hold(uint64_t* holder, uint64_t task) {
    check("the holder is zero before", !(holder[0] | holder[1] | holder[2] | holder[3]));
    if (holdFaults) ++depth, crash();
    if (holdRefuses) return;
    const uint32_t handle = nextIndex++ << 4 | 0x3;
    set(slotOf(handle), 0, task | 0xAB00000000000000ull);
    holder[0] = 0x7700000000000000ull | handle, holder[1] = 1;
    held.push_back({handle, reinterpret_cast<Task*>(task), holder});
}
void letGo(uint64_t* holder) {
    if (letGoFaults) ++depth, crash();
    for (size_t i = 0; i < held.size(); ++i)
        if (held[i].holder == holder) {
            if (held[i].task->bytes[0x12] != 5) ++badLetGo;
            set(slotOf(held[i].handle), 0, uint64_t{0});
            held.erase(held.begin() + static_cast<ptrdiff_t>(i));
            return;
        }
    ++badLetGo;
}
void jumpTo(uint64_t at, const void* function) {  // mov rax, function; jmp rax
    uint8_t code[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    set(code, 2, num(function));
    VirtualAlloc(image + (at & ~0xFFFull), 0x2000, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    std::memcpy(image + at, code, sizeof code);
}

uint64_t testNow() { return clockNow; }
void* const* testSlots() { return slots; }

void finishTask(Task* t, uint64_t a, uint64_t b, uint64_t refused = 0) {
    set(t->bytes, 0x20, refused), set(t->bytes, 0x28, a), set(t->bytes, 0x30, b);
    t->bytes[0x12] = 5;
}
Task* taskOf(size_t i) { return held.at(i).task; }
void move(Held& h) {  // the game moves a task: the old place is rubbish
    made.push_back(*h.task);
    std::memset(h.task->bytes, 0xCC, sizeof h.task->bytes);
    h.task = &made.back();
    set(slotOf(h.handle), 0, num(h.task) | 0x1200000000000000ull);
}
void fresh() {  // everything as at the start of the hook
    tasks::forgetAll();
    std::memset(slots, 0, sizeof slots);
    slots[23] = &block, slots[0] = &other, slots[5] = reinterpret_cast<void*>(3), slots[9] = reinterpret_cast<void*>(0x123456789000ull);
    held.clear(), calls.clear(), lines.clear();
    nativeAnswer = VINCO_CALL_DONE, nativeTask = 1;
    holdFaults = holdRefuses = letGoFaults = fifthFaults = false;
    script = rightBuild = true;
    asked = fifthCalls = givenBack = badLetGo = 0, depth = 0;
    nextIndex = 5;
    clockNow += 100000;
}
bool said(const char* part) {
    for (const std::string& l : lines)
        if (l.find(part) != std::string::npos) return true;
    return false;
}
void pass(uint64_t ms = 38) { clockNow += ms, tasks::tick(); }

const float kAt[3] = {1.5f, -2.f, 3.25f};
const VincoRef kSomebody = {0x1111222233334444ull, 0x5555666677778888ull};
uint32_t ask(int kind) {
    return kind == tasks::kObject ? tasks::startObject(0xABCDEF0123456789ull, kAt)
         : kind == tasks::kVehicle ? tasks::startVehicle(0xABCDEF0123456789ull, kAt, 0.5f)
         : kind == tasks::kPed ? tasks::startPed(0xABCDEF0123456789ull, kAt, 0.5f)
                               : tasks::startGive(&kSomebody, 0xDEADBEEF);
}
}  // namespace

// ---- what tasks.cpp needs of the hook -------------------------------------------------------------------------------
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
uint64_t gameSize() { return kSize; }
uint32_t gameBuild() { return 1794606036; }
bool knownBuild() { return rightBuild; }
bool readMemory(const void* from, void* to, size_t bytes) {
    ++asked;
    const uint8_t* p = static_cast<const uint8_t*>(from);
    for (const uint8_t* q = p; q < p + bytes;) {
        MEMORY_BASIC_INFORMATION m;
        if (!VirtualQuery(q, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
        q = static_cast<const uint8_t*>(m.BaseAddress) + m.RegionSize;
    }
    std::memcpy(to, from, bytes);
    return true;
}
bool inScript() { return script; }
uint32_t lockDepth() { return depth; }
void giveLockBack(uint32_t before, const char*) { givenBack += static_cast<int>(depth - before), depth = before; }
int callNative(uint64_t id, const uint64_t* cells, int count, uint64_t result[16], uint32_t* fault) {
    calls.push_back({id, std::vector<uint64_t>(cells, cells + count)});
    std::memset(result, 0, 16 * sizeof *result);
    if (fault) *fault = 0;
    if (nativeAnswer != VINCO_CALL_DONE) return nativeAnswer;
    made.emplace_back();
    newest = &made.back();
    newest->bytes[0x12] = 3;
    result[0] = nativeTask == 1 ? num(newest) : nativeTask;
    return VINCO_CALL_DONE;
}
}  // namespace vinco

// The two fixed places and the offsets of the thread block, in the game's own file. Beside them the code uses the same numbers as we do.
static void testGameFile() {
    char* path = nullptr;
    size_t length = 0;
    FILE* f = nullptr;
    _dupenv_s(&path, &length, "VINCO_GAME_EXE");
    if (!path || fopen_s(&f, path, "rb") || !f) std::puts("SKIPPED: the places in the game's own file (VINCO_GAME_EXE names none that can be read)");
    std::free(path);
    if (!f) return;
    // Of this build only: the code lies at 0x1000 in memory and at 0x400 in the file.
    const auto read = [&](uint64_t at) {
        std::string code(0x180, '\0');
        if (_fseeki64(f, static_cast<long long>(at - 0x1000 + 0x400), SEEK_SET) || std::fread(&code[0], 1, code.size(), f) != code.size()) code.clear();
        return code;
    };
    const auto has = [](const std::string& code, uint32_t number) { return code.find(std::string(reinterpret_cast<const char*>(&number), 4)) != std::string::npos; };
    const std::string begins("\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xEC", 12);
    const std::string takes = read(tasks::kHold), gives = read(tasks::kLetGo);
    std::fclose(f);
    check("the game's file: holding", takes.compare(0, 12, begins) == 0 && has(takes, 0x1478) && has(takes, 0x1470) && has(takes, 0x1610) && has(takes, 0x161C));
    check("the game's file: letting go", gives.compare(0, 12, begins) == 0 && has(gives, 0x1470));
}

int main() {
    testGameFile();
    image = static_cast<uint8_t*>(VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!image || !VirtualAlloc(image + kFunctions, 0x1000, MEM_COMMIT, PAGE_READWRITE)) return 1;
    jumpTo(tasks::kHold, reinterpret_cast<void*>(&hold)), jumpTo(tasks::kLetGo, reinterpret_cast<void*>(&letGo));
    jumpTo(kFifth, reinterpret_cast<void*>(&fifth));
    set(image, kFunctions + 0x20, num(image + kFifth));
    context[0] = num(image + kFunctions);
    set(block.bytes, 0x1478, num(context)), set(block.bytes, 0x1470, num(&heap));
    set(heap.bytes, 0x1610, num(heapSlots)), set(heap.bytes, 0x161C, kSlotBytes);
    static uint64_t foreign[1] = {num(&foreign)};  // a block of somebody else: its table lies outside of the game
    set(other.bytes, 0x1478, num(foreign));

    using tasks::kTypes;
    Script a, b, poor;
    a.module(100, {1, 2, 3});
    a.module(500, {7, kTypes[tasks::kPed].type, 8, kTypes[tasks::kObject].type});
    a.module(900, {kTypes[tasks::kGive].type, kTypes[tasks::kPed].type, kTypes[tasks::kVehicle].type});
    b.module(40, {kTypes[tasks::kVehicle].type, kTypes[tasks::kGive].type, kTypes[tasks::kPed].type, kTypes[tasks::kObject].type});
    poor.module(10, {kTypes[tasks::kPed].type});
    running = &a;

    // ---- the real storage of this thread: no block of the game in it, and nothing breaks
    check("a program without the game", !tasks::startObject(1, kAt) && calls.empty() && !fifthCalls && said("thread block was not found"));
    tasks::seams = {testSlots, testNow};

    // ---- cells, as the table in SPEC 5.1 names them
    fresh();
    const uint32_t f1 = 0x3FC00000, f2 = 0xC0000000, f3 = 0x40500000, half = 0x3F000000;  // 1.5, -2, 3.25, 0.5
    const uint64_t xy = uint64_t{f2} << 32 | f1, model = 0xABCDEF0123456789ull;
    const std::vector<uint64_t> want[4] = {
        {model, xy, f3, 0, 1, 0, 0, 0, 0, 0, 503},
        {model, 0, 0, 0xFFFFFFFF00000000ull, xy, f3, half, 0x10100, 0, 0, 0xBF80000000000000ull, 0, 0, 902},
        {model, xy, f3, half, 1, 0, 1, 0, 0, 0xFF0F0403ull, 1, 0, 0, 501},
        {kSomebody.a, kSomebody.b, 0, 0, 0xDEADBEEF, 0xFFFFFFFF00000002ull, uint64_t{vtest::nameHash("default")} << 32, 0, 0, 900},
    };
    for (int kind = 0; kind < 4; ++kind) {
        const uint32_t ticket = ask(kind);
        check(std::string("a ticket: ") + kTypes[kind].name, ticket == static_cast<uint32_t>(kind + 1), std::to_string(ticket));
        check(std::string("one native, cell by cell: ") + kTypes[kind].name,
              calls.size() == static_cast<size_t>(kind + 1) && calls.back().id == kTypes[kind].native && calls.back().cells == want[kind]);
    }
    check("the slot is said once", lines.size() == 1 && said("slot 23"));
    check("nothing is let go while under way", held.size() == 4 && !badLetGo);

    // ---- how often Windows is asked: once found, only for the new task
    asked = 0;
    ask(tasks::kPed), ask(tasks::kGive), ask(tasks::kVehicle);
    check("one question for each new task and no search", asked == 3, std::to_string(asked));
    asked = 0;
    pass();
    check("looking at seven tasks asks nothing", asked == 0);
    for (int i = 0; i < 50; ++i) tasks::state(1, nullptr);
    check("asking for a ticket reads nothing of the game", asked == 0 && fifthCalls == 7, std::to_string(fifthCalls));

    // ---- the way of a task: it moves, it is done, the answer is told once
    VincoRef out = {9, 9};
    check("under way", tasks::state(1, &out) == 1 && !out.a && !out.b);
    for (Held& h : held) move(h);
    pass();
    check("moved and still under way", tasks::state(1, &out) == 1 && held.size() == 7);
    finishTask(taskOf(0), 0x77, 0x88);
    check("done only after the next look", tasks::state(1, &out) == 1);
    pass();
    check("let go when done", held.size() == 6 && !badLetGo);
    check("done, with the thing", tasks::state(1, &out) == 2 && out.a == 0x77 && out.b == 0x88);
    check("the answer is told once", tasks::state(1, &out) == 3 && !out.a && !out.b);
    check("0 and unknown numbers", tasks::state(0, nullptr) == 3 && tasks::state(4711, nullptr) == 3);
    finishTask(taskOf(0), 0x77, 0x88, 0x5000);
    pass();
    check("refused by the game", held.size() == 5 && tasks::state(2, &out) == 3 && !out.a && said("refused the vehicle"));
    finishTask(taskOf(1), 0x99, 0xAA);  // the weapon
    pass();
    check("a weapon is done without a thing", tasks::state(4, &out) == 2 && !out.a && !out.b);
    finishTask(taskOf(0), 0, 0);
    pass();
    check("done but empty is a failure", tasks::state(3, &out) == 3 && said("gave nothing"));

    // ---- time
    fresh();
    uint32_t t1 = ask(tasks::kPed), t2 = ask(tasks::kGive), t3 = ask(tasks::kObject);
    check("numbers begin at 1 again", t1 == 1 && t2 == 2 && t3 == 3);
    finishTask(taskOf(0), 1, 2), finishTask(taskOf(1), 0, 0);
    pass(100);
    pass(1999);
    check("a weapon's answer waits", tasks::state(t1, nullptr) == 2 && lines.size() == 1);
    pass(1);
    check("and is forgotten after 2 s", tasks::state(t2, nullptr) == 3);
    clockNow += 17898;  // 19,998 in all
    pass(0);
    check("under way until 20 s", tasks::state(t3, nullptr) == 1 && held.size() == 1);
    pass(2);
    check("too late after 20 s, and never let go", tasks::state(t3, nullptr) == 3 && said("after 20 s") && held.size() == 1 && !badLetGo);
    const uint64_t* const lost = held[0].holder;
    for (int i = 0; i < tasks::kAtOnce; ++i) ask(tasks::kGive);
    bool usedAgain = false;
    for (size_t i = 1; i < held.size(); ++i) usedAgain |= held[i].holder == lost;
    check("its holder is never used again", held.size() == 97 && !usedAgain && lost[0]);

    fresh();
    t1 = ask(tasks::kVehicle);
    finishTask(taskOf(0), 1, 2);
    pass();
    pass(59999);
    t2 = ask(tasks::kVehicle);
    finishTask(taskOf(0), 3, 4);
    pass(1);
    check("a thing's answer is forgotten after 60 s", tasks::state(t1, nullptr) == 3);
    pass(59999);
    check("and waits so long", tasks::state(t2, &out) == 2 && out.a == 3);

    // ---- 96 at once
    fresh();
    for (int i = 0; i < 96; ++i) t1 = ask(i % 4);
    const size_t before = calls.size();
    check("96 tickets", t1 == 96 && ask(0) == 0 && calls.size() == before && said("96 requests are open"));
    finishTask(taskOf(7), 1, 2);
    pass();
    check("an answer nobody asked for keeps its place", ask(0) == 0);
    check("asked for, and there is room", tasks::state(8, nullptr) == 2 && ask(0) == 97);
    for (int i = 0; i < 95; ++i) finishTask(taskOf(static_cast<size_t>(i)), 1, 2);
    pass();
    check("many done in one tick", held.size() == 1 && !badLetGo);

    // ---- a reload of the plugins
    fresh();
    t1 = ask(tasks::kPed), t2 = ask(tasks::kPed), t3 = ask(tasks::kPed);
    finishTask(taskOf(0), 1, 2);
    pass();
    tasks::resetAfterPlugin();
    check("old tickets are unknown", tasks::state(t1, nullptr) == 3 && tasks::state(t2, nullptr) == 3 && held.size() == 2);
    const uint32_t t4 = ask(tasks::kPed);
    check("new numbers go on", t4 == 4);
    finishTask(taskOf(0), 1, 2);
    pass();
    check("a task of the old plugin is still let go, its result dropped", held.size() == 2 && tasks::state(t2, &out) == 3 && !badLetGo);
    pass(20000);
    int open = 0;
    for (int i = 0; i < 96; ++i) open += ask(tasks::kPed) ? 1 : 0;
    check("and nothing keeps a place", open == 95, std::to_string(open));  // t4 is not asked for yet

    // ---- scripts
    fresh();
    ask(tasks::kPed);
    running = &b;
    asked = 0;
    check("another script has other numbers", ask(tasks::kPed) && calls.back().cells[13] == 42);
    check("all four are found in one pass", ask(tasks::kGive) && ask(tasks::kObject) && ask(tasks::kVehicle) && calls.back().cells[13] == 40 &&
                                                asked == 6, std::to_string(asked));  // table, one module, four tasks
    running = &a;
    asked = 0;
    check("the first one is still known", ask(tasks::kPed) && calls.back().cells[13] == 501 && asked == 1);
    set(a.records[1].data(), 136 + 0x10, uint64_t{12});  // the memory belongs to another script now
    check("a number is checked before it is used", ask(tasks::kPed) && calls.back().cells[13] == 901);
    set(a.records[1].data(), 136 + 0x10, kTypes[tasks::kPed].type);
    running = &poor;
    const size_t callsBefore = calls.size();
    check("a script without the type", !ask(tasks::kGive) && calls.size() == callsBefore && said("does not know"));
    asked = 0;
    check("is not searched again at once", !ask(tasks::kGive) && asked == 0);
    poor.module(70, {kTypes[tasks::kGive].type});
    check("but when it has changed", ask(tasks::kGive) && calls.back().cells[9] == 70);
    Script many[12];
    for (Script& s : many) s.module(300, {5, kTypes[tasks::kPed].type}), running = &s, clockNow += 10, ask(tasks::kPed);
    asked = 0;
    running = &many[4];
    ask(tasks::kPed);
    const int kept = asked;
    running = &many[3];
    ask(tasks::kPed);
    check("the last 8 scripts are kept", kept == 1 && asked > kept + 1);
    Script odd;
    odd.module(1, {5});
    odd.entries[0].module = 7;  // no pointers, no order, too many
    odd.entries.push_back({num(&odd), 0, 9, 9}), odd.entries.push_back({num(&odd), 0, 9, 0xFFFFFFFF}), odd.entries.push_back({num(&foreign), 0, 9, 12});
    for (int i = 0; i < 80; ++i) odd.entries.push_back({0, 0, 0, 0});
    odd.module(20, {kTypes[tasks::kPed].type});
    running = &odd;
    check("only 64 modules are looked at, rubbish is passed over", !ask(tasks::kPed));
    running = &a;

    // ---- the thread block
    fresh();
    slots[23] = nullptr;
    check("no block: refused", !ask(tasks::kPed) && calls.empty() && said("thread block was not found"));
    asked = 0;
    slots[23] = &block;
    check("no second search at once", !ask(tasks::kPed) && asked == 0);
    clockNow += 5000;
    check("later there is one", ask(tasks::kPed) != 0);
    slots[23] = nullptr, slots[16] = &block;  // another thread
    check("another slot is found", ask(tasks::kPed) != 0 && said("slot 16"));
    finishTask(taskOf(0), 1, 2);
    slots[16] = nullptr;
    pass();
    check("without the block nothing is decided", tasks::state(2, nullptr) == 1 && tasks::state(1, nullptr) == 1 && held.size() == 2);
    slots[16] = &block;
    pass();
    check("and with it the tick goes on", tasks::state(1, nullptr) == 2);
    fresh();
    fifthFaults = true;
    check("a fault while asking for the script", !ask(tasks::kPed) && calls.empty() && givenBack == 1 && depth == 0);

    // ---- refused before anything is called
    fresh();
    const float bad[3] = {0, std::numeric_limits<float>::quiet_NaN(), 0};
    const VincoRef nobody = {};
    check("bad requests", !tasks::startObject(0, kAt) && !tasks::startObject(1, nullptr) && !tasks::startObject(1, bad) &&
                              !tasks::startPed(1, kAt, std::numeric_limits<float>::infinity()) && !tasks::startVehicle(1, bad, 0) &&
                              !tasks::startGive(nullptr, 1) && !tasks::startGive(&nobody, 1) && !tasks::startGive(&kSomebody, 0) && calls.empty());
    script = false;
    check("not in a script", !ask(tasks::kPed) && calls.empty() && asked == 0 && said("outside of a script"));
    script = true, rightBuild = false, lines.clear();
    for (int i = 0; i < 4; ++i) check("another build", !ask(i));
    check("says so once", lines.size() == 1 && calls.empty() && asked == 0);

    // ---- what the game may do wrong
    fresh();
    nativeAnswer = VINCO_CALL_FAULT;
    check("the native faults", !ask(tasks::kPed) && held.empty() && said("answer 4"));
    nativeAnswer = VINCO_CALL_DONE, nativeTask = 0;
    check("no task", !ask(tasks::kPed) && held.empty());
    nativeTask = 0x123456789000ull;
    check("a task that is none", !ask(tasks::kPed) && held.empty());
    nativeTask = 1, holdRefuses = true;
    check("it cannot be held", !ask(tasks::kPed) && said("could not be held"));
    holdRefuses = false, holdFaults = true;
    check("holding faults", !ask(tasks::kPed) && givenBack == 1 && depth == 0 && said("the game faulted"));
    holdFaults = false;
    t1 = ask(tasks::kPed);
    check("and the next one works", t1 == 1);
    finishTask(taskOf(0), 1, 2);
    letGoFaults = true;
    pass();
    check("letting go faults: the thing is there", tasks::state(t1, &out) == 2 && out.b == 2 && givenBack == 2 && depth == 0);
    letGoFaults = false;
    t1 = ask(tasks::kPed);
    set(slotOf(held.back().handle), 0, uint64_t{0});
    for (int i = 0; i < 10; ++i) pass();
    check("a task without a place just now is waited for", tasks::state(t1, nullptr) == 1);
    set(slotOf(held.back().handle), 0, uint64_t{0x123456789000});
    pass(), pass();
    check("a task that cannot be read is waited for", tasks::state(t1, nullptr) == 1);
    pass();
    check("three times", tasks::state(t1, nullptr) == 3 && said("cannot be read"));

    // ---- a script that asks in every tick does not fill the log
    fresh();
    nativeTask = 0;
    for (int i = 0; i < 200; ++i) ask(tasks::kPed), clockNow += 38;  // 7.6 s
    const size_t said1 = lines.size();
    clockNow += 10000;
    ask(tasks::kPed);
    check("five lines, then the number of the rest", said1 == 6 && lines.size() == 8 && said("195 more"), std::to_string(said1) + " " + std::to_string(lines.size()));
    fresh();  // the same, but the reason never comes again
    nativeTask = 0;
    for (int i = 0; i < 50; ++i) ask(tasks::kPed);
    check("the fifth line says that more are only counted", lines.size() == 6 && lines[5].find("only counted") != std::string::npos && lines[4].find("only counted") == std::string::npos);
    pass(9999);
    check("the number waits for its time", lines.size() == 6);
    pass(1);
    check("and comes by itself, with the reason", lines.size() == 7 && said("45 more") && lines[6].find("the native gave no task") != std::string::npos, lines.back());
    for (int i = 0; i < 100; ++i) pass(1000);
    check("once", lines.size() == 7);
    ask(tasks::kPed);
    check("after that a line is a line again", lines.size() == 8 && lines[7].find("only counted") == std::string::npos);
    fresh();  // many that are too late in one tick
    for (int i = 0; i < 40; ++i) ask(tasks::kPed);
    pass(20000);
    check("forty too late at once", lines.size() == 6 && said("ticket 5: the person was not there after 20 s"));
    pass(10000);
    check("the other 35 are counted", lines.size() == 7 && said("35 more") && said("the last one: ticket 40:"), lines.back());

    check("nothing was ever let go too early", badLetGo == 0);
    return vtest::finish("tasktest");
}

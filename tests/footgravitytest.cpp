// "Change gravity" for a person on foot: menu/foot_gravity.inc, the real file, over a made-up game. Who is held up, who is not, and the call
// that does it. With the folder menu/ of the source as argument also how tickGravity asks it. The force itself: tests/footfalltest.cpp.
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "../menu/file_core.h"
#include "../sdk/vinco/natives.h"
#include "support/check.h"
#include "support/hook_table.h"

namespace {
constexpr uint64_t kOnFoot = 0x4C80A64DFE011982ull, kSitting = 0x124601077D955A79ull, kFalling = 0x0E3B205C046D5EFDull, kSpeed = 0x95BE623A0D24F67Eull,
                   kForce = 0xCCC0F63B0EA170A2ull, kRagdoll = 0xA7E3A4AAB81B1688ull;
struct Game {
    std::set<uint64_t> yes;  // these natives say yes, all others no
    float speed = 0.f;       // up and down
    std::vector<float> forces;
    int asked = 0;           // IS_PED_ON_FOOT
} g_game;
Ped me() { return Ped{7, 9}; }
Vector3 vec(float x, float y, float z) { return {x, y, z, 0.f}; }
void logLine(const char*) {}
#include "../menu/foot_gravity.inc"

int call(uint64_t id, const uint64_t* cells, int, uint64_t* result, uint32_t* fault) {
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    result[0] = g_game.yes.count(id);
    if (id == kOnFoot) ++g_game.asked;
    if (id == kSpeed) {
        const Vector3 v{0.f, 0.f, g_game.speed, 0.f};
        std::memcpy(result, &v, sizeof v);
    } else if (id == kForce) {
        Vector3 f;
        std::memcpy(&f, cells + 3, sizeof f);  // after the person (two cells) and the kind
        g_game.forces.push_back(f.z);
    }
    return VINCO_CALL_DONE;
}
// Falls for some ticks, faster than is wanted. Were you held up?
bool held(std::set<uint64_t> yes, float share = 0.25f, bool wanted = true, bool* mine = nullptr) {
    g_game = {};
    gravityOnFoot(share, wanted);  // on the ground: the next fall is a new one
    g_game.yes = std::move(yes);
    bool on = true;
    for (int i = 0; i < 8; ++i) {
        g_game.speed -= 2.f;
        on = gravityOnFoot(share, wanted) && on;
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    if (mine) *mine = on;
    return !g_game.forces.empty() && *std::min_element(g_game.forces.begin(), g_game.forces.end()) > 0.f;
}
}  // namespace

int main(int argc, char** argv) {
    VincoHook table = vtest::makeHook();
    vinco::hook = &table;
    table.callNative = call;

    bool mine = false;
    check("falling, and the game says \"on foot\": held up", held({kFalling, kOnFoot}));
    check("falling, and the game says no to \"on foot\", as of somebody who means to get into a car: held up all the same", held({kFalling}, 0.25f, true, &mine) && mine);
    check("the question is not asked", g_game.asked == 0);
    check("not falling: nothing", !held({kOnFoot}));
    check("the world only: you fall as always, and nobody else looks after you", !held({kFalling}, 0.25f, false, &mine) && mine);
    check("normal gravity: nothing", !held({kFalling}, 1.f));
    check("in a vehicle: the rest of tickGravity is about you", !held({kFalling, kSitting}, 0.25f, true, &mine) && !mine);
    check("a ragdoll is left to the game", !held({kFalling, kRagdoll}));

    if (argc > 1) {
        std::string source;
        const bool there = filecore::readWhole(std::filesystem::path(argv[1]) / "menu.cpp", source) == filecore::Read::done;
        const size_t from = source.find("\nvoid tickGravity() {"), to = source.find("\n}", from);
        const std::string body = there && from != std::string::npos ? source.substr(from, to - from) : "";
        check("tickGravity leaves the question who is on foot to it", body.find("gravityOnFoot(") != std::string::npos && body.find("IS_PED_ON_FOOT") == std::string::npos);
    }
    return vtest::finish("footgravitytest");
}

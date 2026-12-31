// A small world for the rehearsal of the release test (VH_RENDER_RELEASETEST in pagerender_hook.cpp): flat ground, roads in a grid of
// 100 m, cars that drive along them, people who sit in and get out, the game's map markers, a clock, voices that know a few lines.
// Only there while a step runs whose test needs it (steps() below), so that nothing changes for the others. It answers as natives.h
// describes the functions; whether the game does the same, only the game can say.
// Its cars drive three times as fast as they were told (SPEED), so that two cab rides take less time.
#pragma once
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace world {
struct V { float x = 0, y = 0, z = 0, w = 0; };
struct Thing {
    char kind = 'p';             // p person, v vehicle, o object
    uint64_t model = 0;
    V at;
    float heading = 0, speed = 0, cruise = 0;
    bool frozen = false, stolen = false;
    int lock = 1, health = 200, seat = -9;
    uint64_t in = 0;             // the vehicle this person sits in
    std::vector<V> way;          // of a vehicle: still to drive
    uint32_t says = 0, said = 0;
    ULONGLONG until = 0, from = 0;
};
inline constexpr uint64_t kMe = 2;
inline constexpr float SPEED = 1.5f;
inline std::map<uint64_t, Thing> g_things;
inline std::set<uint32_t> g_blips;
inline std::map<uint32_t, V> g_blipAt;
inline uint64_t g_next = 1000;
inline uint32_t g_nextBlip = 50;
inline int g_clock = 600;
inline bool g_on = false;
inline ULONGLONG g_last = 0;
inline struct { uint64_t who = 0, car = 0; int seat = 0; ULONGLONG at = 0; } g_enter;

inline void step(const char* log) {  // every line of the log: which step begins
    const char* s = std::strstr(log, "release test: STEP ");
    if (!s) return;
    s += 19;
    bool on = false;
    for (const char* p : {"map icons", "picture: map-icons", "streets", "picture: streets", "minimap", "world map", "backroom", "picture: backroom", "rides", "picture: rides", "voices", "documents", "city", "picture: city",
                          "the names are read", "mod: Better Life", "mod: Game probe", "to the place of the test", "mod: My plane", "mod: Backroom", "mod: Small businesses"})
        on = on || !std::strncmp(s, p, std::strlen(p));
    static const bool mirror = GetEnvironmentVariableW(L"VINCO_RT_MIRROR", nullptr, 0) != 0;  // release_mirror_compare.inc with made-up pictures
    if (mirror) for (const char* p : {"mirror", "Mirror comparison", "out of the car"}) on = on || !std::strncmp(s, p, std::strlen(p));
    g_on = on;
    if (on && !g_things.count(kMe)) g_things[kMe] = Thing{};
    g_last = GetTickCount64();
}
inline float flat(const V& a, const V& b) { return std::hypot(a.x - b.x, a.y - b.y); }
// The roads: x = 40 + 100 n run north, y = 30 + 100 n run east.
inline float line(float v, float first) { return std::round((v - first) / 100.f) * 100.f + first; }
inline V road(const V& p, float* heading) {
    const float lx = line(p.x, 40.f), ly = line(p.y, 30.f);
    const bool north = std::fabs(p.x - lx) <= std::fabs(p.y - ly);
    if (heading) *heading = north ? 0.f : -1.5707963f;
    return north ? V{lx, p.y, 5.f} : V{p.x, ly, 5.f};
}
inline void drive(Thing& car, V to) {  // along the roads, round the corners
    const V a = road(car.at, nullptr), b = road(to, nullptr);
    const bool aNorth = std::fabs(a.x - line(a.x, 40.f)) < 0.01f, bNorth = std::fabs(b.x - line(b.x, 40.f)) < 0.01f;
    car.way = {a};
    if (aNorth && bNorth && std::fabs(a.x - b.x) > 1.f) car.way.push_back({a.x, line((a.y + b.y) / 2, 30.f), 5.f}), car.way.push_back({b.x, line((a.y + b.y) / 2, 30.f), 5.f});
    else if (!aNorth && !bNorth && std::fabs(a.y - b.y) > 1.f) car.way.push_back({line((a.x + b.x) / 2, 40.f), a.y, 5.f}), car.way.push_back({line((a.x + b.x) / 2, 40.f), b.y, 5.f});
    else if (aNorth != bNorth) car.way.push_back(aNorth ? V{a.x, b.y, 5.f} : V{b.x, a.y, 5.f});
    car.way.push_back(b);
}
inline void tick() {
    const ULONGLONG now = GetTickCount64();
    const float dt = std::min(0.2f, static_cast<float>(now - g_last) / 1000.f);
    g_last = now;
    for (auto& [id, t] : g_things) {
        if (t.kind == 'v') {
            float left = t.frozen || t.way.empty() ? 0.f : t.cruise * SPEED * dt;
            t.speed = left > 0 ? t.cruise * SPEED : t.way.empty() || t.frozen ? 0.f : t.speed;
            while (left > 0 && !t.way.empty()) {
                const V to = t.way.front();
                const float d = flat(t.at, to);
                if (d > 0.01f) t.heading = std::atan2(-(to.x - t.at.x), to.y - t.at.y);
                if (d <= left) t.at = to, left -= d, t.way.erase(t.way.begin());
                else t.at.x += (to.x - t.at.x) / d * left, t.at.y += (to.y - t.at.y) / d * left, left = 0;
            }
            if (t.way.empty()) t.speed = 0;
        }
        if (t.says && now >= t.until) t.says = 0;
    }
    if (g_enter.car) {  // walks there, three metres a second
        auto& p = g_things[g_enter.who];
        const auto car = g_things.find(g_enter.car);
        const float d = car == g_things.end() ? 0.f : flat(p.at, car->second.at), way = 3.f * dt;
        if (car == g_things.end() || now >= g_enter.at) g_enter = {};
        else if (d < 3.f) p.in = g_enter.car, p.seat = g_enter.seat, g_enter = {};
        else p.at.x += (car->second.at.x - p.at.x) / d * way, p.at.y += (car->second.at.y - p.at.y) / d * way;
    }
    for (auto& [id, t] : g_things) if (t.in) { if (!g_things.count(t.in)) t.in = 0; else t.at = g_things[t.in].at, t.heading = g_things[t.in].heading, t.speed = g_things[t.in].speed; }
}
inline bool make(char kind, uint64_t model, const V* at, float heading, uint64_t* out) {
    if (!g_on || !at || !out) return false;
    Thing t;
    t.kind = kind, t.model = model, t.at = *at, t.at.z = std::max(5.f, at->z), t.heading = heading, t.health = 200;
    g_things[++g_next] = t;
    out[0] = g_next, out[1] = 7;
    return true;
}
inline bool knows(uint32_t context, uint64_t who) {  // the seven lines VISE heard in the game; "you" know fewer
    static const uint32_t seven[] = {0x9C023ECAu, 0x9123729Au, 0x7544FF0Bu, 0x697B520Fu, 0x9AE2B3FCu, 0xA2BF3AD2u, 0x8A9AE125u};
    int i = 0;
    for (const uint32_t s : seven) if (++i; s == context) return who != kMe || i < 4;
    return false;
}
// CELLS come in as zeros. An entity and a vector take two cells each.
inline void answer(uint64_t id, const std::vector<uint64_t>& a, uint64_t* out) {
    if (!g_on) return;
    tick();
    const auto num = [&](size_t i) { return i < a.size() ? static_cast<int>(a[i]) : 0; };
    const auto real = [&](size_t i) { float f = 0; if (i < a.size()) memcpy(&f, &a[i], 4); return f; };
    const auto vec = [&](size_t i) { V v; if (i + 1 < a.size()) memcpy(&v, &a[i], 16); return v; };
    const auto put = [&](float f) { memcpy(out, &f, 4); };
    const auto it = a.empty() ? g_things.end() : g_things.find(a[0]);
    Thing* const t = it == g_things.end() ? nullptr : &it->second;
    const auto give = [&](uint64_t e) { out[0] = e, out[1] = e == kMe ? 0 : e ? 7 : 0; };
    switch (id) {
        case 0x6471F11FF69D8A77ull: give(kMe); break;                                         // PLAYER_PED_ID
        case 0xD1F0E9882BD42914ull: out[0] = t != nullptr; break;                             // DOES_ENTITY_EXIST
        case 0xA03313B33C26950Bull: out[0] = t && t->kind == 'v'; break;
        case 0xD225B15A307E896Eull: out[0] = t && t->kind == 'p'; break;
        case 0x5C8A0210F5D85AB9ull: out[0] = t && t->kind == 'o'; break;
        case 0x566D8862467FF9E2ull: out[0] = t && t->kind == 'p'; break;                      // IS_PED_HUMAN
        case 0x805BFB3500369134ull: out[0] = t != nullptr; break;                             // IS_ENTITY_VISIBLE
        case 0x6DEF2C9A2589560Cull: if (t) out[0] = t->model; break;
        case 0x6C660BB25792A0F9ull: if (t) memcpy(out, &t->at, 16); break;                    // GET_ENTITY_COORDS
        case 0x5ACC207E04945AEFull: if (t) put(t->speed); break;
        case 0x91D0AAF83DCF226Aull: if (t) put(t->heading); break;
        case 0xF9F5FD94F97BC258ull: case 0x53E25C7ADC65CCAEull: if (t) t->at = vec(2), t->in = 0; break;  // SET_ENTITY_COORDS
        case 0xBA3B9AE430D463F9ull: if (t) t->heading = real(2); break;
        case 0x294E68AB82610485ull: if (t) t->frozen = num(2) != 0; break;
        case 0xAD4630A3414E9FF6ull: out[0] = 1; break;                                        // the ground is loaded
        case 0xAE9F3C41A9C67419ull: put(1.f); break;                                          // upright
        case 0xD69AB11FF2A2EE6Aull: out[0] = 1; break;
        case 0x4F1ED7B7E7660CD7ull:                                                           // GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS
            if (t) {
                const V o = vec(2), r{t->at.x + std::cos(t->heading) * o.x - std::sin(t->heading) * o.y, t->at.y + std::sin(t->heading) * o.x + std::cos(t->heading) * o.y, t->at.z + o.z};
                memcpy(out, &r, 16);
            }
            break;
        case 0x158C3F087DC97878ull: if (t) out[0] = static_cast<uint64_t>(t->health); break;
        case 0x92E8F3C3EA28A89Full: if (t) out[0] = 200; break;
        case 0x742054EA53D89812ull: if (t) t->health = num(2); break;
        case 0x42E65B68B32C7387ull:                                                           // DELETE_ENTITY (pointer to the entity)
            if (!a.empty() && a[0] > 0x10000) {
                auto* e = reinterpret_cast<uint64_t*>(a[0]);
                g_things.erase(e[0]), e[0] = e[1] = 0;
            }
            break;
        // people and cars
        case 0x4C80A64DFE011982ull: out[0] = t && !t->in; break;                              // IS_PED_ON_FOOT
        case 0xE2DA35F466854298ull: out[0] = t && t->in; break;                               // IS_PED_IN_ANY_VEHICLE
        case 0xE5D157829F6B52FEull: if (t) give(t->in); break;                                // GET_VEHICLE_PED_IS_USING
        case 0x61E3F9C208A4F29Dull: if (t && a.size() > 4 && g_things.count(a[2])) t->in = a[2], t->seat = num(4); break;
        case 0x8F49AC9944BF22DDull: for (const auto& [e, p] : g_things) if (t && p.in == a[0] && p.seat == num(2)) give(e); break;
        case 0x355B131B1FAD3E4Eull: out[0] = t != nullptr; for (const auto& [e, p] : g_things) if (t && p.in == a[0] && p.seat == num(2)) out[0] = 0; break;
        case 0xB92F63573DF1AF55ull: if (t && a.size() > 5) g_enter = {a[0], a[2], num(5), GetTickCount64() + 12000}; break;  // TASK_ENTER_VEHICLE
        case 0xC090DDB8AFB2AB20ull: case 0x834CDF67555CB075ull: if (t && t->in) t->in = 0, t->seat = -9, t->at.x += 2.f; break;
        case 0x9A6288581D5D55D0ull:                                                           // TASK_VEHICLE_DRIVE_TO_COORD
            if (a.size() > 6 && g_things.count(a[2])) g_things[a[2]].cruise = real(6), drive(g_things[a[2]], vec(4));
            break;
        case 0x82CE26F7A3647B42ull: if (t && t->in && g_things.count(t->in)) g_things[t->in].cruise = real(2); break;
        case 0x61CD95DFD9F4170Full: if (t) t->way.clear(), t->speed = 0; break;               // BRING_VEHICLE_TO_HALT
        case 0x200DA36593CD037Eull: if (t) t->stolen = num(2) != 0; break;
        case 0x14E9193CDDCCA2CFull: out[0] = t && t->stolen; break;
        case 0xF8A2AA2669087595ull: if (t) t->lock = num(2); break;
        case 0xB0DB962C379802EBull: if (t) out[0] = static_cast<uint64_t>(t->lock); break;
        case 0x81CC3E91BDEEC47Aull: case 0xBC4DDF7E6F240053ull: put(1.f); break;              // body and engine
        // roads and the ground
        case 0x34DBCCABDC3002B3ull:                                                           // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
            if (a.size() > 3 && a[2] > 0x10000 && a[3] > 0x10000) {
                float h = 0;
                const V r = road(vec(0), &h);
                memcpy(reinterpret_cast<void*>(a[2]), &r, 12), memcpy(reinterpret_cast<void*>(a[3]), &h, 4);
                out[0] = 1;
            }
            break;
        case 0x03AC94F6EDA40B54ull: out[0] = flat(vec(0), road(vec(0), nullptr)) < 5.f; break;
        case 0x4B3E1B3FD14BEF8Dull:                                                           // GET_STREET_NAME_AT_COORD: 4 bytes each
            if (a.size() > 3 && a[2] > 0x10000 && a[3] > 0x10000) {
                const uint32_t code = 0x00352E82u, none = 0;
                memcpy(reinterpret_cast<void*>(a[2]), &code, 4), memcpy(reinterpret_cast<void*>(a[3]), &none, 4);
            }
            break;
        case 0x9CE61954D5D63565ull:                                                           // the height of the ground
            if (a.size() > 3 && a[2] > 0x10000) { const float z = 5.f; memcpy(reinterpret_cast<void*>(a[2]), &z, 4); out[0] = 1; }
            break;
        // the clock
        case 0x3D4E6E6637D30DF7ull: out[0] = static_cast<uint64_t>(g_clock / 60 % 24); break;
        case 0x47DC2440B1E9DDCEull: out[0] = static_cast<uint64_t>(g_clock % 60); break;
        case 0x3ABB7F5A20D02869ull: out[0] = 14; break;                                        // the day of the month
        case 0x88FE2CC95483DAE3ull: g_clock = (g_clock + num(0) * 60 + num(1)) % 1440; break;
        case 0x04D21127C5AD3A60ull: g_clock = (num(0) * 60 + num(1)) % 1440; break;
        // the markers of the map
        case 0x09692FFDAAB262ACull: g_blips.insert(++g_nextBlip), g_blipAt[g_nextBlip] = vec(1), out[0] = g_nextBlip; break;
        case 0x1DC2B631B0098B0Aull: if (g_blips.count(static_cast<uint32_t>(num(0)))) g_blipAt[static_cast<uint32_t>(num(0))] = vec(1), out[0] = 1; break;
        case 0x684259FCDFE3CE68ull: if (g_blipAt.count(static_cast<uint32_t>(num(0)))) memcpy(out, &g_blipAt[static_cast<uint32_t>(num(0))], 16); break;
        case 0xBF7F4C4E327D05E8ull: out[0] = g_blips.count(static_cast<uint32_t>(num(0))); break;
        case 0xB8555AB50D3C3625ull:                                                           // REMOVE_BLIP (pointer to the number)
            if (!a.empty() && a[0] > 0x10000) { auto* n = reinterpret_cast<uint32_t*>(a[0]); g_blips.erase(*n), g_blipAt.erase(*n), *n = 0; }
            break;
        case 0x40E921D099D2C9B5ull: case 0xC2873E904FA62842ull: out[0] = 1; break;            // a marker's colour
        // voices: a line begins two hundredths of a second later and lasts six
        case 0xD72BDB9D71FB0122ull:
            if (t && a.size() > 2 && a[2] > 0x10000) {
                const uint32_t context = static_cast<uint32_t>(reinterpret_cast<const uint64_t*>(a[2])[2]);
                out[0] = 1;
                if (knows(context, a[0])) t->says = t->said = context, t->from = GetTickCount64() + 20, t->until = t->from + 60;
            }
            break;
        case 0x56C92433B5671DD7ull: if (t && t->says && GetTickCount64() >= t->from) out[0] = t->says; break;
        case 0x897996699400483Dull: if (t) out[0] = t->said; break;
        case 0x90F124F047413F35ull: if (t) t->says = 0; break;
        case 0xAB0564C417F0A05Full: if (t) out[0] = 0x11110000u + static_cast<uint32_t>(a[0]); break;
        default: break;
    }
}
}  // namespace world

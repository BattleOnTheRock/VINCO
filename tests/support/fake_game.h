// The game as the Lua host sees it, made up (header only): it answers with fixed values and writes down what it was asked.
// Everything is a plain member that a test sets and reads. A test that needs more takes it as its base and overrides a function.
//   ScriptedGame g;  g.answers[id] = {5, 6};  lh::Host host(g);  host.loadAll(folder);  check("...", g.wasTold("..."));
#pragma once
#include "../../menu/luahost.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace vtest {

struct ScriptedGame : lh::Game {
    // ---- time and versions: nothing here goes on by itself ----
    uint64_t clock = 417300;                   // of the mods, in ms
    bool standing = false;                     // the world stands still
    uint64_t session = 0x2E71C9A4F06B83D5ull;  // this run of the game
    uint32_t level = 0x000C00, version = 0x010000;
    uint64_t ticks() override { return clock; }
    bool paused() override { return standing; }
    uint64_t runNumber() override { return session; }
    uint32_t apiLevel() override { return level; }
    uint32_t vincoVersion() override { return version; }

    // ---- words ----
    std::vector<std::string> told, lines;  // to the player; in the log
    void notify(const std::string& words) override { told.push_back(words); }
    void log(const std::string& line) override { lines.push_back(line); }
    void enters(const std::string& folder) override { entered = folder; }
    std::string entered;  // the last mod whose code ran while somebody was held back
    static int countIn(const std::vector<std::string>& list, const std::string& text) {
        return static_cast<int>(std::count_if(list.begin(), list.end(), [&text](const std::string& one) { return one.find(text) != std::string::npos; }));
    }
    bool wasTold(const std::string& text) const { return countIn(told, text) != 0; }
    bool wasLogged(const std::string& text) const { return countIn(lines, text) != 0; }

    // ---- natives ----
    struct Asked { uint64_t first; std::vector<uint64_t> second; };  // the id, its cells
    std::vector<Asked> asked;
    std::map<uint64_t, std::vector<uint64_t>> answers;               // up to four cells; else zeros
    std::map<uint64_t, lh::NativeEnd> ends;                          // how a native comes back, when not well
    bool faulting = false;                                           // every one of them faults
    std::function<void(uint64_t, const uint64_t*)> during;           // for natives that write to an address among their cells
    lh::NativeAnswer callNative(uint64_t id, const uint64_t* cells, int count) override {
        asked.push_back({id, std::vector<uint64_t>(cells, cells + count)});
        lh::NativeAnswer answer;
        const auto end = ends.find(id);
        if (end != ends.end()) answer.end = end->second;
        else if (faulting) answer.end = lh::NativeEnd::faulted;
        if (answer.end == lh::NativeEnd::faulted) answer.fault = 0xC0000005u;
        if (answer.end != lh::NativeEnd::done) return answer;
        if (during) during(id, cells);
        const auto known = answers.find(id);
        if (known != answers.end())
            for (size_t i = 0; i < known->second.size() && i < std::size(answer.cell); ++i) answer.cell[i] = known->second[i];
        return answer;
    }
    int timesAsked(uint64_t id) const {
        return static_cast<int>(std::count_if(asked.begin(), asked.end(), [id](const Asked& one) { return one.first == id; }));
    }

    // ---- models, and what is made of them ----
    struct Made { Entity thing; lh::Model model; Vector3 at; float heading; std::vector<uint32_t> parts; };
    struct Armed { Entity who; uint32_t weapon; };
    std::vector<lh::Model> models;          // the only ones there are
    Entity nextThing{0x6C1F, 0x35};         // what the next thing made is called; the one after it has the next number
    std::vector<uint32_t> factoryParts;     // on every vehicle from its start
    std::vector<uint32_t> looseParts;       // the ones that can be put on and taken off
    size_t partsMost = 8;                   // on one vehicle
    std::vector<Made> made;
    std::vector<Armed> armed;
    std::vector<Entity> letGo;
    Made* madeOne(Entity thing) {
        const auto it = std::find_if(made.begin(), made.end(), [thing](const Made& one) { return one.thing == thing; });
        return it == made.end() ? nullptr : &*it;
    }
    template <class Fits>
    lh::Model modelThat(Fits fits) const {
        const auto it = std::find_if(models.begin(), models.end(), fits);
        return it == models.end() ? lh::Model{} : *it;
    }
    lh::Model modelOf(uint64_t key) override { return modelThat([key](const lh::Model& one) { return one.key == key; }); }
    lh::Model modelNamed(const std::string& name) override { return modelThat([&name](const lh::Model& one) { return one.name == name; }); }
    Entity create(uint64_t key, lh::ModelKind kind, Vector3 at, float heading) override {
        const lh::Model model = modelOf(key);
        if (!model.key || model.kind != kind) return {};
        made.push_back({nextThing, model, at, heading, kind == lh::VEHICLE ? factoryParts : std::vector<uint32_t>{}});
        ++nextThing.a;
        return made.back().thing;
    }
    lh::FittedParts partsOn(Entity vehicle) override {
        const Made* const one = madeOne(vehicle);
        return one && one->model.kind == lh::VEHICLE ? lh::FittedParts{one->parts, true} : lh::FittedParts{};
    }
    bool setPart(Entity vehicle, uint32_t part, bool on) override {
        Made* const one = madeOne(vehicle);
        if (!one || one->model.kind != lh::VEHICLE || !std::count(looseParts.begin(), looseParts.end(), part)) return false;
        const auto there = std::find(one->parts.begin(), one->parts.end(), part);
        if (on == (there != one->parts.end()) || (on && one->parts.size() >= partsMost)) return false;
        if (on) one->parts.push_back(part);
        else one->parts.erase(there);
        return true;
    }
    bool arm(Entity who, uint32_t weapon) override {  // anybody, but no vehicle and no thing
        const Made* const one = madeOne(who);
        if (one && one->model.kind != lh::PED) return false;
        return armed.push_back({who, weapon}), true;
    }
    bool release(Entity thing) override {
        if (!madeOne(thing) || std::count(letGo.begin(), letGo.end(), thing)) return false;
        return letGo.push_back(thing), true;
    }

    // ---- people ----
    bool storyPerson(Entity) override { return true; }
    bool outfit(Entity who, Outfit* o) override {
        if (!who.valid()) return false;
        return *o = {3, 2, 0.5f, true, false, "police"}, true;
    }
    std::vector<uint32_t> worn = {0x59E0B7C4u, 0xC7F85520u};  // the pieces of clothing on anybody; the second is negative as a signed number
    bool wears(Entity who, std::vector<uint32_t>* pieces) override {
        if (!who.valid()) return false;
        return *pieces = worn, true;
    }

    // ---- money and things: each answer comes with a sentence ----
    int64_t purse = 100, deposit = 500, walletHolds = 8650;
    uint32_t bagTakes = 0;            // the only thing it has room for
    int bag = 0;
    static bool say(std::string* why, bool good, const char* yes, const char* no) {
        if (why) *why = good ? yes : no;
        return good;
    }
    int64_t cash() override { return purse; }
    int64_t bank() override { return deposit; }
    bool cashAdd(int64_t dollars, std::string* why) override {
        const bool good = purse + dollars <= walletHolds;
        if (good) purse += dollars;
        return say(why, good, "Wallet: added", "Wallet: full");
    }
    bool cashTake(int64_t dollars, std::string* why) override {
        const bool good = purse >= dollars;
        if (good) purse -= dollars;
        return say(why, good, "Wallet: taken", "Wallet: not enough");
    }
    bool bankMove(int64_t dollars, std::string* why) override {
        const bool good = deposit + dollars >= 0;
        if (good) deposit += dollars;
        return say(why, good, "Booked", "Not enough in the account");
    }
    bool itemMove(uint32_t item, int count, std::string* why) override {
        const bool good = item == bagTakes && bag + count >= 0;
        if (good) bag += count;
        return say(why, good, "In order", "The bag does not have it");
    }

    // ---- markers ----
    std::map<int, Vector3> onMap;     // from 101 on
    int lastMarker = 100;
    int markerMake(Vector3 at, uint32_t, Entity) override { return onMap[++lastMarker] = at, lastMarker; }
    bool markerTo(int id, Vector3 at) override { return onMap.count(id) && (onMap[id] = at, true); }
    bool markerGone(int id) override { return onMap.erase(id) != 0; }
    bool markerLook(int id, Look, uint32_t) override { return onMap.count(id) != 0; }
    bool markerSize(int id, float) override { return onMap.count(id) != 0; }

    // ---- the screen ----
    float dimmed = 0.f;
    std::string caption, symbol;      // of the dark layer; the last symbol: name, place in hundredths, size in thousandths, two colours
    std::vector<std::string> written;
    int flatArrows = 0;
    std::vector<lh::Arrow3d> worldArrows;
    void dim(float alpha, uint32_t, const std::string& words) override { dimmed = alpha, caption = words; }
    bool drawIcon(const std::string& name, float x, float y, float size, uint32_t rgba, uint32_t plate) override {
        symbol = name + " " + std::to_string(std::lround(x * 100)) + " " + std::to_string(std::lround(y * 100)) + " " + std::to_string(std::lround(size * 1000)) + " " +
                 std::to_string(rgba) + " " + std::to_string(plate);
        return name == "cross";
    }
    void drawText(const std::string& text, float, float, float, uint32_t, int) override { written.push_back(text); }
    void drawArrow(float, float, float, float, float) override { ++flatArrows; }
    void drawArrow3d(const lh::Arrow3d& arrow) override { worldArrows.push_back(arrow); }
    bool worldToScreen(Vector3 at, float* x, float* y) override {
        if (at.y < 0.f) return false;  // behind the camera
        return *x = 0.5f + at.x / 100.f, *y = 0.9f - at.y / 400.f, true;
    }
    std::vector<lh::RoutePoint> route;
    bool gpsRoute(float ahead, float, std::vector<lh::RoutePoint>* out) override {
        out->clear();
        for (const lh::RoutePoint& point : route)
            if (point.dist <= ahead) out->push_back(point);
        return !route.empty();
    }

    // ---- hints and guides ----
    std::vector<std::string> hints;                // "title|text|seconds", "kind|text"
    std::vector<std::vector<std::string>> guides;  // the title, then the steps
    int hudHint(const std::string& title, const std::string& body, float seconds) override {
        return hints.push_back(title + "|" + body + "|" + std::to_string(static_cast<int>(seconds))), 7;
    }
    int hudNotice(int kind, const std::string& text, float) override { return hints.push_back(std::to_string(kind) + "|" + text), kind == 4 ? 8 : 0; }
    bool guide(const std::string&, const std::string& title, const std::vector<std::string>& steps) override {
        guides.push_back({title});
        guides.back().insert(guides.back().end(), steps.begin(), steps.end());
        return true;
    }

    // ---- the menu ----
    std::vector<std::string> opened;               // "folder page"
    std::function<bool(const std::string& tab, const std::string& row, int mode, int value, int* state)> useRow;  // false: no such row
    bool openPage(const std::string& folder, size_t page) override { return opened.push_back(folder + " " + std::to_string(page)), true; }
    bool runRow(const std::string& tab, const std::string& row, int mode, int value, int* state, std::string* why) override {
        *state = -1;
        return say(why, useRow && useRow(tab, row, mode, value, state), "", "no such row");
    }
    bool keyHeld(int code) override { return code == 'S'; }
};

}  // namespace vtest

using vtest::ScriptedGame;

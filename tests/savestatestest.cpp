// The stores of the mods follow the saves of the game: the keeper (menu/save_states.cpp) with the real host of the mods, in a pretend game
// that saves and loads. The saves lie in a folder of the test, in the shape the game gives them.
#include <windows.h>

#include <functional>
#include <thread>

#include "../menu/file_core.h"
#include "../menu/late_writer.h"
#include "../menu/lua/inside.h"
#include "../menu/save_states.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using namespace vhsave;
namespace {

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// A mod that keeps money in its store, a setting, and says what it hears.
const char* const kMod = R"(
local n = vh.store.get("things", 0)
vh.log("begins with " .. n)
vh.on("buy", function() n = n + 1; vh.store.set("things", n) end)
vh.on("volume", function(_, v) vh.store.set("cfg.volume", v.to) end)
vh.on("save_loaded", function(_, v)
  local s = vh.save_state()
  vh.log(string.format("loaded matched=%s older=%s asked=%s from=%s things=%d same=%s", v.matched, v.older, v.asked, v.from, n, s and s.from == v.from))
end)
vh.on_stop(function(why) vh.log("stopped", why) vh.store.set("things", n) end)
)";

struct Stage final : lh::Game, Side {
    const fs::path root, vinco = root / "VINCO", scripts = root / "scripts", saves = root / "data" / "title" / "saves";
    std::unique_ptr<lh::Host> host;
    std::unique_ptr<Keeper> keeper;
    vhsave::Look look;
    std::map<std::string, World> inSlot;  // what the game wrote into a save
    std::vector<std::string> lines, said;
    std::string waiting;
    bool loaded = false, folderKnown = true;
    int asked = 0, version = 0, agains = 0;
    std::string place;                    // the store of where you start (menu/start_place.inc); empty: this stage has none
    Question question;
    std::function<void(const std::string&, bool)> answer;
    int64_t dayMs = 0;

    explicit Stage(const fs::path& folder) : root(folder) {
        fs::create_directories(vinco), fs::create_directories(scripts), fs::create_directories(saves);
        look.now = {0, 1000 * 1440, 100, 5000}, look.body = "1.1", look.ms = 1000;
    }
    void mod(const std::string& name, const std::string& extra = {}, const std::string& manifest = {}) {
        fs::create_directories(scripts / name);
        filecore::writeWhole(scripts / name / "main.lua", kMod + extra);
        if (!manifest.empty()) filecore::writeWhole(scripts / name / "manifest.ini", manifest);
    }
    std::string file(const std::string& name) const {
        std::string text;
        filecore::readWhole(scripts / name / "store.json", text);
        return text;
    }
    // ---- the game
    uint64_t ticks() override { return look.ms; }
    uint64_t runNumber() override { return 1; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& line) override { lines.push_back(line); }
    void notify(const std::string& words) override { said.push_back(words); }
    lh::NativeAnswer callNative(uint64_t, const uint64_t*, int) override { return {}; }
    Entity create(uint64_t, lh::ModelKind, Vector3, float) override { return {}; }
    lh::Model modelOf(uint64_t) override { return {}; }
    lh::Model modelNamed(const std::string&) override { return {}; }
    lh::FittedParts partsOn(Entity) override { return {}; }
    bool setPart(Entity, uint32_t, bool) override { return false; }
    std::string saveState() override { return keeper->answer(); }
    // ---- the menu
    Texts stores() override {
        Texts all = host->stores(scripts.wstring());
        if (!place.empty()) all[":start-place"] = place;
        return all;
    }
    bool silent(const std::string& store) const override { return store == ":start-place"; }
    void again() override { ++agains; }
    void putStores(const Texts& texts) override { host->putStores(scripts.wstring(), texts); }
    void putStoresFor(const Texts& texts, const char* why) override {
        Texts mods = texts;
        if (const auto one = mods.extract(":start-place"); !one.empty()) place = one.mapped();
        host->putStores(scripts.wstring(), mods, why);
    }  // vh.on_stop hears why
    bool files(Slots& out) override { return folderKnown && listSaves(saves, out); }
    void event(const std::string& json) override { waiting = json; }
    bool ask(const Question& q, std::function<void(const std::string&, bool)> then) override { return ++asked, question = q, answer = std::move(then), true; }
    void tell(const std::string& text) override { said.push_back(text); }

    void start() {  // the program starts, a save is being loaded
        host = std::make_unique<lh::Host>(*this), keeper = std::make_unique<Keeper>();
        loaded = false;
        keeper->begin(*this, vinco, scripts);
    }
    void end() { host.reset(), keeper.reset(); }  // the player leaves the game
    void run(int ms) {  // as tickLua does it, ten times a second; two seconds are a minute of the game
        for (int gone = 0; gone < ms; gone += 100) {
            look.ms += 100, dayMs += look.loading ? 0 : 100;
            while (dayMs >= 2000) dayMs -= 2000, ++look.now.minute;
            keeper->tick(look);
            if (!loaded && keeper->holds()) continue;
            if (!loaded) loaded = true, host->loadAll(scripts.wstring());
            if (!waiting.empty()) host->event("save_loaded", std::exchange(waiting, {}));
            host->frame(keeper->holds());
        }
    }
    // The game writes the next version of this save and takes the one before away. PAYS: booked just before, the balance is read only now.
    void save(int slot, int64_t pays = 0) {
        look.saving = true;
        run(700);
        char name[16];
        snprintf(name, sizeof name, "SARC%04d", slot);
        const fs::path home = saves / "0009" / "u-1" / (std::string(name) + "~ab12");
        std::error_code e;
        fs::remove_all(home, e);
        const fs::path in = home / ("v" + std::to_string(++version));
        fs::create_directories(in);
        filecore::writeWhole(in / "blobs", std::string(1000, 'x') + std::to_string(version));
        filecore::writeWhole(in / "manifest", "m" + std::to_string(version));
        fs::create_directories(saves / "0009" / "Player~cd" / ("v" + std::to_string(version)));
        inSlot[name] = look.now, inSlot[name].bank -= pays;
        if (pays) run(300), look.now.bank -= pays, buy();
        run(900);
        look.saving = false;
        run(4000), filecore::settle();  // the thread that writes goes by the real clock
    }
    void load(const World& to, bool screen = true) {
        look.loading = true, look.screen = screen;
        run(3000);
        look.now = to, look.body = "1." + std::to_string(look.ms), dayMs = 0;
        look.loading = look.screen = false;
        run(6000);
    }
    void loadSlot(int slot) {
        char name[16];
        snprintf(name, sizeof name, "SARC%04d", slot);
        load(inSlot[name]);
    }
    void startWith(const World& to) {  // a new start of the program that loads this save
        start();
        look.loading = look.screen = true, look.now = {}, look.body.clear();
        run(2000);
        look.now = to, look.body = "9." + std::to_string(look.ms), look.loading = look.screen = false;
        run(6000);
    }
    void buy(int times = 1) { while (times-- > 0) host->event("buy", "{}"), run(200); }
    std::string last(const std::string& part) const {
        for (size_t i = lines.size(); i-- > 0;) if (has(lines[i], part)) return lines[i];
        return {};
    }
    int count(const std::string& part) const { return static_cast<int>(std::count_if(lines.begin(), lines.end(), [&](const std::string& l) { return has(l, part); })); }
    std::string tail() const {
        std::string all;
        for (size_t i = lines.size() > 12 ? lines.size() - 12 : 0; i < lines.size(); ++i) all += "\n      " + lines[i];
        return all;
    }
};
#define SEE(what, ok) check(what, ok, [&] { return s.tail(); })

void theWay() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.mod("off", "", "default = off\n");
    filecore::writeWhole(s.scripts / "off" / "store.json", "{\"things\":7}");
    s.start(), s.run(3000);
    SEE("the first time nothing is held up, and the event comes once", s.loaded && s.count("loaded matched=false older=false asked=false from=unknown things=0 same=true") == 1);
    s.buy(2);
    s.save(15);
    SEE("the autosave keeps the stores", has(s.last("save states: kept"), "autosave") && s.keeper->book().states.size() == 1 && s.keeper->book().states[0].stores.size() == 2);
    s.look.now.cash = 40;
    s.buy();
    s.save(3);
    SEE("a save by hand as well", has(s.last("save states: kept"), "save 4") && s.keeper->book().states.size() == 2);
    const std::string kept = s.file("one");
    s.run(60000);
    s.look.now.cash = 10, s.buy(4);
    s.host->event("volume", "{\"to\":9}"), s.run(200);
    filecore::writeWhole(s.scripts / "off" / "store.json", "{\"things\":8}");
    s.save(15);
    SEE("before the load", has(s.file("one"), "\"things\":7") && s.keeper->book().states.size() == 3);
    s.loadSlot(3);
    SEE("an older save: the store of then", has(s.file("one"), "\"things\":3") && s.count("begins with 3") == 1);
    SEE("the setting of now", has(s.file("one"), "\"cfg.volume\":9") && !has(kept, "cfg.volume"));
    SEE("a mod that is off as well", has(s.file("off"), "\"things\":7"));
    SEE("the mods hear of it, with the right store already", s.count("loaded matched=true older=true asked=false from=save 4 things=3 same=true") == 1);
    SEE("nobody was asked, one line for the player", s.asked == 0 && has(s.said.back(), "as they were at this save"));
    SEE("vh.on_stop heard that a save was loaded", s.count("stopped\tload") == 1 && s.count("stopped\t") == 1);
    s.run(30000);
    SEE("and only once", s.count("loaded matched=true") == 1);
    SEE("back to before the load", s.keeper->canUndo() && s.keeper->undo() && has(s.file("one"), "\"things\":7") && has(s.file("off"), "\"things\":8"));
    SEE("vh.on_stop heard that the load was taken back", s.count("stopped\tundo") == 1 && s.count("stopped\t") == 2);
    SEE("and forward again", s.keeper->undo() && has(s.file("one"), "\"things\":3"));
    // on from the older save: the later autosave is a new branch
    s.buy(), s.save(15), s.buy(5);
    s.loadSlot(15);
    SEE("the autosave after it", s.count("loaded matched=true older=true asked=false from=autosave things=4 same=true") + s.count("loaded matched=true older=false asked=false from=autosave things=4 same=true") == 1);

    // ---- no load
    const int before = s.count("loaded matched");
    s.look.now.who = 1, s.look.now.cash = 77, s.look.body = "2.2", s.run(5000);
    SEE("the other character is no load", s.count("loaded matched") == before);
    s.look.now.minute -= 300, s.run(8000);
    SEE("a clock that somebody set back is no load", s.count("loaded matched") == before);
    World on = s.look.now;
    on.minute += 90, s.load(on);
    SEE("a journey with a loading screen is no load", s.count("loaded matched") == before && has(s.last("save states:"), "the game goes on"));
    s.save(4), s.buy(), s.look.now.cash = 5, s.run(9000);
    s.loadSlot(4);
    SEE("a save as the other character", s.count("from=save 5") == 1 && has(s.last("loaded matched"), "matched=true"));

    // ---- the next day, with another clock in the computer
    s.look.now.cash = 1, s.buy(3), s.end();
    const auto past = fs::file_time_type::clock::now() - std::chrono::hours(24 * 400);
    s.startWith(s.inSlot["SARC0003"]);
    SEE("a new start with an older save: the mods begin with its store", s.loaded && has(s.last("begins with"), "begins with 3") && has(s.last("loaded matched"), "matched=true older=true asked=false from=save 4 things=3"));
    s.buy(), s.save(5);
    for (const auto& one : fs::recursive_directory_iterator(s.saves / "0009" / "u-1" / "SARC0005~ab12")) if (one.is_regular_file()) fs::last_write_time(one.path(), past);
    s.run(1000), s.save(5);
    s.buy(2), s.look.now.cash = 2, s.run(4000), s.loadSlot(5);
    SEE("a computer clock that jumped changes nothing", has(s.last("loaded matched"), "matched=true") && has(s.last("loaded matched"), "from=save 6 things=4"));

    // ---- a store that was changed a moment before the save, and is not on the disk yet
    s.host->event("buy", "{}"), s.host->event("buy", "{}"), s.run(100), s.save(6);
    s.look.now.cash = 3, s.buy(), s.run(5000), s.loadSlot(6);
    SEE("what was stored a moment before the save is in it", has(s.last("loaded matched"), "from=save 7 things=6"));
    s.end();
}

void bookings() {  // a booking makes the game save at once, and what was paid for comes a moment later
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.start(), s.run(3000), s.buy(), s.save(1);
    SEE("nothing booked: one state", s.keeper->book().states.size() == 1);
    s.run(60000), s.save(2, 1000);
    SEE("a booking under way: two of them", s.keeper->book().states.size() == 3 && has(s.last("save states: money moved"), "bank 4000"));
    const World paid = s.inSlot["SARC0002"];
    World unpaid = paid;
    unpaid.bank = 5000;
    s.buy(3), s.look.now.cash = 6, s.run(60000), s.load(paid);
    SEE("the save has the money paid: the thing is there, nobody is asked", s.asked == 0 && has(s.last("loaded matched"), "matched=true") && has(s.last("loaded matched"), "from=save 3 things=2"));
    s.buy(3), s.look.now.cash = 7, s.run(60000), s.load(unpaid);
    SEE("it has it not: the thing is not there", s.asked == 0 && has(s.last("loaded matched"), "matched=true") && has(s.last("loaded matched"), "from=save 3 things=1"));
    s.end(), s.startWith(paid);
    SEE("after a new start as well", s.asked == 0 && has(s.last("loaded matched"), "from=save 3 things=2"));
    s.end();
}

void crashes() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.mod("two");
    s.start(), s.run(3000), s.buy(), s.save(1), s.buy(), s.look.now.cash = 9, s.save(15);
    const Book book = s.keeper->book();
    s.end();
    // Broken off between two stores: the way was written down, one store is new, one is old.
    Book way;
    way.states.resize(1), way.states[0].stores = book.states[0].stores;
    filecore::writeWhole(s.vinco / "save-states" / "going-back.txt", writeBook(way));
    filecore::writeWhole(s.scripts / "one" / "store.json", "{\"things\":1}");
    s.startWith(s.inSlot["SARC0001"]);
    SEE("a way back that was broken off is done to the end", has(s.file("one"), "\"things\":1") && has(s.file("two"), "\"things\":1") && !fs::exists(s.vinco / "save-states" / "going-back.txt"));
    s.end();
    // A store that somebody holds: the way is not forgotten, the next start does it.
    filecore::writeWhole(s.vinco / "save-states" / "going-back.txt", writeBook(way));
    filecore::writeWhole(s.scripts / "one" / "store.json", "{\"things\":7}");
    {
        const HANDLE holds = CreateFileW((s.scripts / "one" / "store.json").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        s.startWith(s.inSlot["SARC0001"]);
        SEE("a way back whose store is held stays to be done", holds != INVALID_HANDLE_VALUE && !s.keeper->ready() && fs::exists(s.vinco / "save-states" / "going-back.txt"));
        s.end(), CloseHandle(holds);
    }
    filecore::writeWhole(s.vinco / "save-states" / "going-back.txt", writeBook(way));
    s.startWith(s.inSlot["SARC0001"]);
    SEE("... and is done at the next start", has(s.file("one"), "\"things\":1") && s.keeper->ready() && !fs::exists(s.vinco / "save-states" / "going-back.txt"));
    s.end();
    // The list is cut off: put aside, nothing goes back by mistake.
    std::string list;
    filecore::readWhole(s.vinco / "save-states" / "states.txt", list);
    filecore::writeWhole(s.vinco / "save-states" / "states.txt", list.substr(0, list.size() / 2));
    s.startWith(s.inSlot["SARC0015"]);
    SEE("a damaged list: put aside, the stores stay", fs::exists(s.vinco / "save-states" / "states.txt.bad") && has(s.file("one"), "\"things\":1") && s.loaded);
    SEE("and texts nobody names are gone", !fs::exists(s.vinco / "save-states" / book.states[0].stores.at("one")));
    s.end();
    filecore::writeWhole(s.vinco / "save-states" / "states.txt", list);
    s.startWith(s.inSlot["SARC0015"]);
    SEE("a list whose texts are missing brings nothing back", has(s.file("one"), "\"things\":1") && has(s.last("loaded matched"), "matched=false"));
    s.end();
    // No folder, no saves, no states: the mods run all the same.
    fs::remove_all(s.vinco), filecore::writeWhole(s.vinco, "a file in its place");
    s.startWith(s.inSlot["SARC0015"]);
    SEE("without a folder of ours: as before", s.loaded && has(s.last("save states:"), "cannot be made"));
    s.save(15), s.end();
}

void questions() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.start(), s.run(3000), s.buy(), s.save(1), s.buy(), s.run(200000), s.look.now.cash = 9, s.save(2), s.buy(3);
    World w = s.inSlot["SARC0001"];
    w.cash += 13;
    s.load(w);
    SEE("other money: one question", s.asked == 1 && s.question.options.size() == 2 && has(s.question.options[0].text, "save 2") && s.question.options.back().id == "stay" && s.keeper->answer().empty());
    SEE("with the clock and the money of the game that runs", s.question.facts.size() == 2 && s.question.facts[0].first == "The clock of this game" && s.question.facts[1].first == "Money in this game" && has(s.question.facts[1].second, "$"));
    s.run(20000);
    SEE("only one, and no event yet", s.asked == 1 && s.count("loaded matched") == 1 && has(s.file("one"), "\"things\":5"));
    s.answer("", false), s.run(1000);
    SEE("it never came up: asked again", s.asked == 2);
    s.save(15);
    s.answer(s.question.options[0].id, true), s.run(1000);
    SEE("the answer brings the store", s.count("loaded matched=true older=true asked=true from=save 2 things=1") == 1);
    SEE("a save written meanwhile belongs to it", s.keeper->book().states.size() >= 3 && [&] {
        for (const State& one : s.keeper->book().states) if (has(one.slot, "SARC0015")) { std::string text; filecore::readWhole(s.vinco / "save-states" / one.stores.at("one"), text); return has(text, "\"things\":1"); }
        return false; }());
    s.buy(5), s.load(w), s.answer("stay", true), s.run(1000);
    SEE("\"keep\": everything stays, the mods know that you were asked", s.count("matched=false older=true asked=true from=unknown things=6") == 1);
    const int asked = s.asked;
    s.load({0, 500 * 1440, 0, 0});
    SEE("a new game: asked whether to start afresh", s.asked == asked + 1 && s.question.options[0].id == "fresh");
    s.host->event("volume", "{\"to\":4}"), s.run(300);
    s.answer("fresh", true), s.run(1000);
    SEE("the mods start afresh, their settings stay", has(s.last("loaded matched"), "matched=true older=true asked=true from=new game things=0") && has(s.file("one"), "\"cfg.volume\":4"));
    SEE("vh.on_stop heard of the fresh start", s.count("stopped\tfresh") == 1);
    s.folderKnown = false;
    s.buy(), s.save(8), s.look.now.cash = 1, s.buy(), s.run(200000), s.look.now.cash = 2, s.save(8), s.buy();
    s.loadSlot(8);
    SEE("without the game's save folder: by clock and money", has(s.last("loaded matched"), "matched=true") && has(s.last("loaded matched"), "things=2"));
    s.keeper->turn(false);
    const size_t states = s.keeper->book().states.size();
    s.save(8), s.loadSlot(1);
    SEE("switched off: nothing is kept, nothing comes back", s.keeper->book().states.size() == states && has(s.keeper->words(), "Off") && !s.keeper->holds());
    s.keeper->turn(true), s.run(1000), s.save(8);
    SEE("and on again without a new start", s.keeper->book().states.size() > states);
    s.end();
}

// From an earlier save to a later one: the clock goes on, as on a journey, and still it is a load.
void forward() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.start(), s.run(3000), s.buy(), s.save(1), s.buy(), s.look.now.cash = 60, s.run(10000), s.save(2);
    s.loadSlot(1);
    SEE("the earlier save", has(s.last("loaded matched"), "from=save 2 things=1"));
    s.run(4000), s.loadSlot(2);
    SEE("the later one again, a few minutes on", has(s.last("loaded matched"), "matched=true older=false asked=false from=save 3 things=2") && has(s.file("one"), "\"things\":2"));
    s.run(60000), s.save(3), s.loadSlot(1), s.loadSlot(3);
    SEE("the same money, a long way on", has(s.last("loaded matched"), "from=save 4 things=2"));
    // back in the earlier save the game reaches the time of the later ones by itself, and then somebody goes on a journey
    s.loadSlot(1), s.buy(6);
    const int loads = s.count("loaded matched");
    World on = s.look.now;
    on.minute = s.inSlot["SARC0002"].minute + 12, on.cash -= 5, s.load(on);
    SEE("a journey that costs money is no load", s.count("loaded matched") == loads && has(s.file("one"), "\"things\":7"));
    // Lucia saves, Jason plays on and saves, and you are Lucia again, with a loading screen for each change
    on = {1, s.look.now.minute + 2, 44, 700}, s.load(on), s.save(4), s.buy();
    on = {0, s.look.now.minute + 2, 95, 5000}, s.load(on), s.save(5), s.buy();
    on = {1, s.look.now.minute + 2, 44, 700}, s.load(on);
    SEE("back to the other character is no load", s.count("loaded matched") == loads && has(s.file("one"), "\"things\":9"));
    s.end();
}

void bounded() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.start(), s.run(3000), s.save(1);
    for (int i = 0; i < 60; ++i) s.buy(), s.save(15);
    size_t files = 0;
    for (const auto& one : fs::directory_iterator(s.vinco / "save-states")) (void)one, ++files;
    SEE("sixty autosaves later: bounded, and the save by hand is still there", s.keeper->book().states.size() <= 12 && has(s.keeper->book().states.front().slot, "SARC0001") && files <= 16);
    s.loadSlot(1);
    SEE("and it comes back", has(s.last("loaded matched"), "from=save 2 things=0"));
    s.end();
}

// Another program holds the list when the game starts (a virus scanner, a copy tool). Nobody knows the states then: the first save of the
// session took every kept text for one that no list names, removed it, and wrote a list with that one save in it.
void heldList() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.start(), s.run(3000), s.buy(), s.save(1), s.buy(), s.look.now.cash = 9, s.save(15);
    const Book before = s.keeper->book();
    const fs::path states = s.vinco / "save-states" / "states.txt";
    std::string list;
    filecore::settle(), filecore::readWhole(states, list);
    s.end();
    const auto texts = [&] {
        std::error_code e;
        int there = 0, all = 0;
        for (const State& one : before.states)
            for (const auto& [mod, blob] : one.stores) ++all, there += fs::exists(s.vinco / "save-states" / blob, e);
        return std::to_string(there) + " of " + std::to_string(all);
    };
    const std::string whole = texts();
    const auto allKept = [&] {  // every state of before is in the list still, with the same texts (a load adds one: what the mods had before it)
        return std::all_of(before.states.begin(), before.states.end(), [&](const State& was) {
            const State* const is = s.keeper->book().find(was.no);
            return is && is->stores == was.stores;
        });
    };
    HANDLE other = CreateFileW(states.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("held list: another program holds it", other != INVALID_HANDLE_VALUE && before.states.size() >= 2 && whole[0] != '0', whole);
    s.startWith(s.inSlot["SARC0015"]);
    SEE("held list: the keeper says so, and the mods run", !s.keeper->ready() && s.loaded && has(s.last("save states:"), "another program holds") && has(s.keeper->words(), "another program"));
    s.buy(), s.look.now.cash = 12, s.save(15);
    CloseHandle(other);
    filecore::settle();
    std::string after;
    filecore::readWhole(states, after);
    SEE("held list: a save in that session leaves the list as it was", after == list);
    SEE("held list: and every text of it", texts() == whole);
    s.end();
    s.startWith(s.inSlot["SARC0001"]);
    SEE("held list: the next start has every state again", s.keeper->ready() && allKept() && has(s.last("loaded matched"), "matched=true"));
    s.end();
    other = CreateFileW(states.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);  // held for a moment only
    std::thread lets([other] { Sleep(300), CloseHandle(other); });
    s.startWith(s.inSlot["SARC0001"]);
    lets.join();
    SEE("held list: held for a moment at the start, it is waited for", s.keeper->ready() && allKept());
    s.end();
}

// A kept text whose bytes are not the ones its name stands for (a fault of the disk, a file changed by hand): the size fits, the content
// does not. Nothing of it may reach a mod.
void damagedText() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.start(), s.run(3000), s.buy(), s.save(1), s.buy(2), s.look.now.cash = 9, s.save(15);
    filecore::settle();
    std::string blob, text;
    for (const State& one : s.keeper->book().states)
        if (has(one.slot, "SARC0001") && one.stores.count("one")) blob = one.stores.at("one");
    s.end();
    const fs::path at = s.vinco / "save-states" / blob;
    const bool read = !blob.empty() && filecore::readWhole(at, text) == filecore::Read::done && has(text, "\"things\":1");
    if (read) text[text.find("\"things\":1") + 9] = '7';
    check("damaged text: the text kept for the save by hand, with one digit changed", read && filecore::writeWhole(at, text), blob);
    const std::string before = s.file("one");
    s.startWith(s.inSlot["SARC0001"]);
    SEE("damaged text: the state still counts as kept, its size fits", s.keeper->ready() && s.loaded);
    SEE("damaged text: nothing of it reaches the mod, and the player is told", s.file("one") == before && has(before, "\"things\":3") && !s.said.empty() &&
                                                                                   has(s.said.back(), "could not be brought back") && has(s.last("loaded matched"), "matched=false") && has(s.last("loaded matched"), "things=3"));
    s.buy(), s.save(15);
    SEE("damaged text: the game goes on, and the next save is kept", has(s.file("one"), "\"things\":4") && s.count("the stores could not be written") == 0);
    s.end();
}

// The list cannot be written at a save (another program holds it just then). The texts are there, the list is the one of before, and it
// still fits: nothing of an earlier save is lost by it.
void listHeldAtSave() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.start(), s.run(3000), s.buy(), s.save(1);
    filecore::settle();
    const fs::path states = s.vinco / "save-states" / "states.txt";
    const HANDLE other = CreateFileW(states.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("list held at a save: another program holds it", other != INVALID_HANDLE_VALUE);
    s.buy(2), s.look.now.cash = 9, s.save(15);
    CloseHandle(other);
    s.buy(), s.end();
    s.startWith(s.inSlot["SARC0001"]);
    SEE("list held at a save: the save before it is still known and comes back", s.keeper->ready() && has(s.last("loaded matched"), "matched=true") && has(s.file("one"), "\"things\":1"));
    s.end();
}

// A save whose stores could not be written, while the save before it still waits for its files: it must not leave a state without stores
// behind, which a load of this save would take for "the mods had nothing then".
void unwritten() {
    const vtest::TempFolder folder("vinco-savestates");
    Stage s(folder.path());
    s.mod("one"), s.start(), s.run(3000), s.buy(2);
    s.look.saving = true, s.run(300), s.look.saving = false, s.run(300);  // the game says it saves; no file of it has been seen yet
    s.buy();
    std::vector<fs::path> blocked;  // a folder where the next text would go: it cannot be written
    for (const auto& [mod, text] : s.stores()) {
        std::error_code e;
        if (const fs::path at = s.vinco / "save-states" / blobName(text); !fs::exists(at, e) && fs::create_directories(at, e)) blocked.push_back(at);
    }
    SEE("the next store has no place", blocked.size() == 1);
    s.save(15);
    SEE("the keeper says that it could not write", s.count("the stores could not be written") >= 1);
    bool whole = !s.keeper->book().states.empty();
    for (const State& one : s.keeper->book().states) whole = whole && one.no > 0 && one.stores.size() == 1;
    SEE("no state without stores is kept", whole);
    for (const fs::path& at : blocked) fs::remove(at);
    s.look.now.cash = 3, s.buy(4), s.run(5000);
    s.loadSlot(15);
    SEE("a load of that save does not empty the mods: the store kept last", has(s.file("one"), "\"things\":2") && has(s.last("loaded matched"), "things=2"));
    s.end();
}

}  // namespace

// Where you saved goes with the save, and nobody hears of it when it is all that went back.
void thePlace() {
    const vtest::TempFolder folder("vinco-startplace");
    Stage s(folder.path());
    s.mod("one"), s.place = "{}";
    s.start(), s.run(3000), s.buy();
    s.place = "{\"x\":1}", s.save(3);
    s.run(120000);
    s.place = "{\"x\":2}", s.save(4);
    s.run(120000);
    const size_t states = s.keeper->book().states.size(), said = s.said.size();
    s.loadSlot(3);
    SEE("place: the older save brings its own", s.place == "{\"x\":1}" && has(s.last("loaded matched"), "matched=true"));
    SEE("place: nothing else changed, so nobody is told, nothing is put aside and no mod starts again", s.said.size() == said && s.keeper->book().states.size() == states && s.count("stopped\t") == 0 && has(s.last("save states: found"), "0 stores went back"));
    s.end(), s.place = "{}";
    s.startWith(s.inSlot["SARC0004"]);
    SEE("place: a new start of the program", s.place == "{\"x\":2}" && has(s.last("loaded matched"), "matched=true") && s.said.size() == said);
    s.buy(), s.place = "{}", s.loadSlot(3);
    SEE("place: together with the store of a mod", s.place == "{\"x\":1}" && s.said.size() == said + 1 && s.count("stopped\tload") == 1);
    // saved and loaded in one pause: the clock did not go on, and that is no reason to leave you where the game puts you
    s.place = "{\"x\":5}", s.save(5);
    const World then = s.inSlot["SARC0005"];
    for (int i = 0; i < 60; ++i) s.look.now = then, s.dayMs = 0, s.run(100);  // the pause: the clock stands still
    const int before = s.count("loaded matched");
    s.loadSlot(5);
    SEE("again: the save of a moment ago", s.agains == 1 && s.place == "{\"x\":5}" && s.count("loaded matched") == before);
    const std::string body = s.look.body;
    s.look.loading = s.look.screen = true, s.run(3000), s.look.body = body, s.look.loading = s.look.screen = false, s.run(6000);
    SEE("again: a journey keeps your body and is none", s.agains == 1);
    s.run(60000);
    World on = s.look.now;
    ++on.minute, s.load(on);
    SEE("again: another body long after the save is none", s.agains == 1);
}

int main() {
    thePlace(), theWay(), bookings(), crashes(), questions(), forward(), bounded(), unwritten(), heldList(), damagedText(), listHeldAtSave();
    std::puts("---- the same with the thread that writes the files, as in the menu");
    check("the writer runs", vhwriter::start({[](const std::string& line) { std::puts(line.c_str()); }, nullptr}));
    theWay(), questions(), forward(), bounded(), unwritten(), heldList(), damagedText(), listHeldAtSave();
    check("the writer ends", vhwriter::stop(5000));
    return vtest::finish("savestatestest");
}

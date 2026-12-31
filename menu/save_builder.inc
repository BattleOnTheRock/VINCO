// SETTINGS > System > Save builder: money, training, weapons, garages, clothes and more put into the save you are playing, from a template
// or part by part. Rules, templates and the order of the steps: save_builder.h. Pulled in by platform_pages.inc after save_pages.inc.
//
// Every step goes through the function its own row in the menu has, with the checks of that function. Nothing here writes into the game's
// save folder, nothing marks a mission as done, and nothing saves the game: that is left to the player. Script thread only.

namespace vhbuilder {
using vhbuild::Game, vhbuild::Info, vhbuild::Line, vhbuild::Plan, vhbuild::Read, vhbuild::Run, vhbuild::Step, vhbuild::Sure, vhbuild::Template, vhbuild::What;
using vhbuild::WALLET, vhbuild::ACCOUNT, vhbuild::TRAINING, vhbuild::WEAPONS, vhbuild::GARAGES, vhbuild::COPIES, vhbuild::YOUR_CAR, vhbuild::RELATIONSHIP, vhbuild::STATUS,
    vhbuild::CLOTHES, vhbuild::WHOLE_MAP, vhbuild::kParts;
using vhbuild::chosen, vhbuild::info, vhbuild::ours, vhbuild::planOf, vhbuild::spread, vhbuild::textOf;

Plan g_plan{};
Run g_run;

// ---- Where things stand: read when the page opens, after a change and after a run, never in every frame ----------------------
struct Seen {
    std::string now, then;
    bool same = false;  // nothing to do any more
    std::string whole;  // said instead of the two: there is no before and after
};
const char* const kNotRead = "cannot be read right now";
const char* const kNeedsLabs = "needs SETTINGS > Labs > Experimental features";
std::string onlyCaps(const char* const* names, int count, int i) { return i >= 0 && i < count ? names[i] : "not known"; }
std::string relationText(int tier) { return onlyCaps(kRelationshipTiers, 4, tier); }
std::string statusText(int tier) { return onlyCaps(kCriminalTiers, 4, tier); }
std::string choiceText(int part, int value) {
    if (!value) return "Off";
    switch (part) {
    case WALLET: case ACCOUNT: return vinco::moneyText(value);
    case TRAINING: return "Level " + std::to_string(value);
    case WEAPONS: return value == 5 ? "Every weapon" : kLoadoutNames[value - 1];
    case COPIES: return value == 1 ? "1 car" : std::to_string(value) + " cars";
    case RELATIONSHIP: return relationText(value - 1);
    case STATUS: return statusText(value - 1);
    case CLOTHES: return value == 1 ? "5 of each kind" : value == 2 ? "20 of each kind" : "Every piece";
    default: return "On";
    }
}
vinco::arms::Weapons weaponsFor(int value) { return value == 5 ? vinco::arms::everyWeapon() : vinco::arms::ofSet(value - 1); }
int ownedOf(const vinco::arms::Weapons& list) {
    int n = 0;
    for (const vinco::arms::Weapon* w : list) n += playerHasWeapon(me(), w->item);
    return n;
}
struct Garages { int real = 0, ten = 0; std::vector<uint64_t> cars; };  // those you drive into; the cars in all of them
bool garagesNow(Garages& g, std::string* why) {  // about 15 ms
    uint64_t base = 0, inventory = 0;
    if (*why = localInventory("Garage", base, inventory); !why->empty()) return false;
    for (const auto& v : vhgarage::listGarages(vhgaragegame::items(inventory))) {
        g.real += v.real, g.ten += v.real && v.spots >= 10;
        for (const auto& c : v.cars) g.cars.push_back(c.ptr);
    }
    return true;
}
int skillsAt(int level, std::string* both = nullptr) {  // how many of the six values are there, -1: not all of them can be read
    int n = 0;
    for (int who = 0; who < vinco::training::kPersons; ++who) {
        vinco::training::Record r;
        if (!vinco::training::read(who, r)) return -1;  // asked for: the tick looks for them now
        for (int s = 0; s < vinco::training::kSkills; ++s) n += vinco::training::valueOf(r, s).level >= level;
        if (both) *both += (both->empty() ? "" : "  \xC2\xB7  ") + vinco::training::text(who);
    }
    return n;
}
constexpr int kMapSamples = 144;
int mapShown() {  // of so many cells spread over the map
    int n = 0;
    for (uint32_t i = 0; i < kMapSamples; ++i) {
        const uint32_t cell = i * (kFowCells / kMapSamples);
        n += _UNNAMED::_0x7F9AA9034D23A7FB(vec(kFowOrigin + static_cast<float>(cell % kFowColumns) * kFowSpacing,
                                               kFowOrigin + static_cast<float>(cell / kFowColumns) * kFowSpacing, 0.f), kFowMap) ? 1 : 0;
    }
    return n;
}
// The pieces a choice stands for, for whoever you play: so many of each kind, spread over the kind.
std::vector<ClothingItem> clothesFor(int value) {
    std::vector<ClothingItem> out;
    const int who = bodyWho();
    if (who < 0) return out;
    std::map<std::string, std::vector<const ClothingItem*>> kinds;
    for (const ClothingItem& c : g_clothes)
        if (vhclothes::isFor(c.who, who ? "Lucia" : "Jason")) kinds[c.category].push_back(&c);
    for (const auto& [name, list] : kinds)
        for (const std::size_t i : spread(list.size(), value == 1 ? 5 : value == 2 ? 20 : list.size())) out.push_back(*list[i]);
    return out;
}
Seen look(int part, int value) {
    Seen s;
    s.then = choiceText(part, value);
    const auto of = [&s](int have, int all) { s.now = std::to_string(have) + " of " + std::to_string(all), s.then = std::to_string(all) + " of " + std::to_string(all), s.same = have >= all; };
    switch (part) {
    case WALLET: case ACCOUNT: {
        const int64_t have = part == WALLET ? vinco::ledger::cash() : vinco::ledger::account();
        s.now = have < 0 ? kNotRead : vinco::moneyText(have), s.same = have >= value;
        break;
    }
    case TRAINING:
        if (const int n = skillsAt(value - 1); n < 0) s.now = "being looked for";
        else of(n, vinco::training::kPersons * vinco::training::kSkills);
        break;
    case WEAPONS: {
        const auto list = weaponsFor(value);
        of(ownedOf(list), static_cast<int>(list.size()));
        break;
    }
    case GARAGES: case COPIES: {
        Garages g;
        std::string why;
        if (!garagesNow(g, &why)) s.now = kNotRead;
        else if (part == GARAGES && !g_labsEnabled) s.whole = kNeedsLabs;
        else if (part == GARAGES && g.real) of(g.ten, g.real);
        else if (part == GARAGES) s.whole = "no garage of your own";
        else if (g.cars.empty()) s.whole = "no car to copy";
        else s.now = std::to_string(g.cars.size()) + " parked", s.then = std::to_string(g.cars.size() + static_cast<std::size_t>(value)) + " parked";
        break;
    }
    case YOUR_CAR: s.whole = myVehicle().valid() ? "the one you sit in now" : "you sit in none"; break;
    case RELATIONSHIP: {
        const int now = PLAYER::_0x079CC8ACD422F8FD();
        s.now = relationText(now), s.same = now == value - 1;
        break;
    }
    case STATUS: {
        int tier[2] = {0, 0}, same = 0, there = 0;
        for (int c = 0; c < 2; ++c)
            if (storyCharacterHash(c, &tier[c])) ++there, same += criminalFromGameTier(tier[c]) == value - 1;
        s.now = there ? std::string() : std::string(kNotRead), s.same = there && same == there;
        for (int c = 0; c < 2; ++c)
            if (tier[c] != kTemperamentNotFound) s.now += (s.now.empty() ? "" : ", ") + statusText(criminalFromGameTier(tier[c]));
        break;
    }
    case CLOTHES:
        if (!g_clothesLoaded) loadClothing(), s.now = "being looked for";
        else s.whole = "up to " + std::to_string(clothesFor(value).size()) + " pieces, without those you own";
        break;
    case WHOLE_MAP: {
        const int n = mapShown() * 100 / kMapSamples;
        s.now = std::to_string(n) + " %", s.then = "100 %", s.same = n >= 100;
        break;
    }
    }
    return s;
}

// ---- The steps ---------------------------------------------------------------------------------------------------------------
struct Doing : Game {
    Ped who;
    uint32_t loads = 0;
    // of the part under way
    ULONGLONG next = 0;
    int ok = 0, all = 0, stage = 0, moved = 0;
    int before = 0;  // so many of ALL were there already
    int64_t want = 0;
    std::string words, why;
    ULONGLONG asked[2][3] = {};
    vinco::arms::Weapons weapons;
    std::vector<uint64_t> cars;
    std::vector<ClothingItem> clothes;
    std::vector<uint32_t> added;
    std::size_t at = 0;
    int had = 0, refused = 0;
    std::string copy;  // the name of the copy of the saves

    std::string mustEnd() override {
        if (vhgs::missionMayRun()) return "a mission is running";
        if (DLC::GET_IS_LOADING_SCREEN_ACTIVE() || !(me() == who) || vhsaves::g_keeper.loads() != loads) return "the game loaded, or you play somebody else now";
        if (ENTITY::IS_ENTITY_DEAD(who)) return "you died";
        if (vhsaves::sayNow() != vhsave::Guard::GO) return "the save protection holds changes back";
        return {};
    }
    bool rests() override { return vhgs::worldStands() || host::gameIsSaving(); }
    std::string copySaves() override { return vinco::ledger::copySaves(&copy, L"builder"); }

    Step going(const std::string& text) { return {What::going, ok + had + refused + moved, words = text}; }
    static std::string of(int n, int most) { return std::to_string(n) + " of " + std::to_string(most); }
    // OK of ALL came; MORE: why not the rest.
    Step sum(const std::string& text, const std::string& more = {}) const {
        const std::string said = more.empty() ? text : text + ". " + more;
        return {ok >= all ? What::done : ok > before ? What::partly : What::refused, 0, said};
    }

    Step begin(int part, int value) override {
        next = 0, ok = all = stage = moved = before = 0, want = 0, words.clear(), why.clear(), at = 0, had = refused = 0;
        weapons.clear(), cars.clear(), clothes.clear(), added.clear();
        for (auto& p : asked) for (ULONGLONG& a : p) a = 0;
        return goOn(part, value);
    }
    Step goOn(int part, int value) override {
        const ULONGLONG now = GetTickCount64();
        if (now < next) return going(words);
        switch (part) {
        case WALLET: case ACCOUNT: return money(part, value, now);
        case TRAINING: return train(value - 1, now);
        case WEAPONS: return arm(value, now);
        case GARAGES: return widen(now);
        case COPIES: return copyCars(value, now);
        case YOUR_CAR: return keepCar();
        case RELATIONSHIP: return relation(value - 1);
        case STATUS: return status(value - 1);
        case CLOTHES: return dress(value, now);
        default: return map(now);
        }
    }
    Step leave(int part, bool late) override {
        if (part == WHOLE_MAP) g_fowActive = false;
        if (late) return {ok > before ? What::partly : What::refused, 0, words + ". Nothing more happened for a while"};
        return {What::going, 0, words};
    }

    Step money(int part, int64_t value, ULONGLONG now) {
        const int64_t have = part == WALLET ? vinco::ledger::cash() : vinco::ledger::account();
        next = now + 250;
        if (have < 0) return going(kNotRead);
        if (have >= value) return {stage ? What::done : What::already, 0, vinco::moneyText(have)};
        if (stage) return going("booked, the balance does not show it yet");
        const vinco::Answer a = part == WALLET ? vinco::ledger::wallet(value - have) : vinco::ledger::accountIn(value - have);
        if (a.outcome == vinco::Outcome::fault) return {What::fault, 0, a.text};
        if (a.outcome == vinco::Outcome::busy || a.outcome == vinco::Outcome::unreadable) return next = now + 1000, going(a.text);
        if (!a.ok()) return {What::refused, 0, a.text};
        return stage = 1, ok = 1, going("booked, the balance does not show it yet");
    }
    Step train(int level, ULONGLONG now) {
        namespace tr = vinco::training;
        if (tr::off()) return {stage ? What::fault : What::refused, 0, "Training is switched off for this session"};
        all = tr::kPersons * tr::kSkills, next = now + 250;
        int there = 0, seen = 0, open = 0, person = -1, skill = 0;
        for (int p = 0; p < tr::kPersons; ++p) {
            tr::Record r;
            if (!tr::read(p, r)) continue;  // the tick looks for them while somebody asks
            ++seen;
            for (int s = 0; s < tr::kSkills; ++s) {
                if (tr::valueOf(r, s).level >= level) ++there;
                else if (!asked[p][s]) ++open, person = p, skill = s;
                else if (now - asked[p][s] < 8000) ++open;  // it may still wait for the values
            }
        }
        const std::string text = of(there, all) + " values are there";
        if (!stage && seen < tr::kPersons) return going("being looked for");
        if (!stage) before = there, stage = 1;
        ok = there;
        if (there == all) return {before == all ? What::already : What::done, 0, text};
        if (person >= 0) {
            asked[person][skill] = now;
            const tr::Rows rows = tr::rows();  // the rows of the page Training stay as the player has them
            tr::rows().who = person, tr::rows().skill = 1 + skill;
            const vinco::Answer done = tr::setLevel(level, now);
            tr::rows() = rows;
            if (done.outcome == vinco::Outcome::fault) return {What::fault, 0, done.text};
            if (!done.ok()) why = done.text;
        }
        return open || seen < tr::kPersons ? going(text) : sum(text, why);
    }
    Step arm(int value, ULONGLONG now) {
        if (!stage) {
            const auto list = weaponsFor(value);
            all = static_cast<int>(list.size()), ok = ownedOf(list);
            for (const vinco::arms::Weapon* w : list) if (!playerHasWeapon(me(), w->item)) weapons.push_back(w);
            if (weapons.empty()) return {What::already, 0, of(ok, all) + " weapons are yours"};
            stage = 1, before = ok;
        }
        if (at < weapons.size()) {  // one after the other, as the weapon sets do
            giveWeaponSoon(me(), weapons[at++]->item);
            ++moved;
            next = now + (at < weapons.size() ? 250 : 2500);
            return going(of(static_cast<int>(at), static_cast<int>(weapons.size())) + " weapons asked for");
        }
        const auto list = weaponsFor(value);
        ok = ownedOf(list);
        std::string missing;
        for (const vinco::arms::Weapon* w : list) if (missing.empty() && !playerHasWeapon(me(), w->item)) missing = w->label;
        return sum(of(ok, all) + " weapons are yours", missing.empty() ? "" : "The first one missing: " + missing);
    }
    Step widen(ULONGLONG now) {
        if (!g_labsEnabled) return {What::refused, 0, kNeedsLabs};
        Garages g;
        next = now + 1000;
        if (!garagesNow(g, &why)) return going(why);
        if (!g.real) return {What::refused, 0, "no garage of your own"};
        all = g.real, ok = g.ten;
        const std::string text = of(ok, all) + " garages have 10 spots";
        if (ok == all && g_garageTen) return {stage ? What::done : What::already, 0, text};
        if (!stage) stage = 1, before = ok, g_garageTen = true, garageTenChanged(true);  // its row in VEHICLE > Garage stands on "on" from now on
        return going(text);
    }
    Step copyCars(int value, ULONGLONG now) {
        using namespace vhgaragegame;
        next = now + 500;
        if (g_copy.stage) return going(of(ok, value) + " cars are there");  // one under way, also one of the row in VEHICLE > Garage
        if (g_copyFault) return {What::fault, 0, vinco::ledger::stopped("Garage")};
        Garages g;
        if (!garagesNow(g, &why)) return going(why);
        if (!stage) {
            cars = g.cars, all = value, stage = 1;
            if (cars.empty()) return {What::refused, 0, "no car to copy"};
        } else if (static_cast<int64_t>(g.cars.size()) > want) {
            ++ok;
        } else {
            return sum(of(ok, all) + " cars are there", "The game did not keep the last one");
        }
        want = static_cast<int64_t>(g.cars.size());
        if (ok >= all) return sum(of(ok, all) + " cars are there");
        const uint64_t inventory = openForCars(&why);
        if (!inventory) return sum(of(ok, all) + " cars are there", why);
        bool sent = false;
        const std::string said = garageCopySend(items(inventory), inventory, cars[static_cast<std::size_t>(ok) % cars.size()], 0, &sent);
        if (g_copyFault) return {What::fault, 0, said};
        if (!sent) return sum(of(ok, all) + " cars are there", said);
        return going(of(ok, all) + " cars are there");
    }
    Step keepCar() {
        const Vehicle v = myVehicle();
        if (!v.valid()) return {What::refused, 0, "you sit in none"};
        moreRegisterVehicle();
        if (VEHICLE::IS_VEHICLE_STOLEN(v)) return {What::refused, 0, "the game still calls it stolen"};
        return {What::done, 0, "registered as yours. Drive into a Pay 'n' Spray to make it stick"};
    }
    Step relation(int tier) {
        if (!stage) {
            if (const int now = PLAYER::_0x079CC8ACD422F8FD(); now == tier) return {What::already, 0, relationText(tier)};
            const int row = std::exchange(g_relTarget, tier);  // the choice on the page Story stays as the player has it
            storySetRelationship();
            g_relTarget = row, stage = 1;
            return going("asked for");
        }
        if (g_story.pendingRel >= 0) return going("asked for");
        return {g_story.relationship == tier ? What::done : What::refused, 0, relationText(g_story.relationship)};
    }
    Step status(int tier) {
        int changed = 0;
        for (int c = 0; c < 2; ++c) {
            int game = 0;
            const Hash hash = storyCharacterHash(c, &game);
            if (!hash) continue;
            ++all;
            const bool was = criminalFromGameTier(game) == tier;
            if (was || storyApplyCriminal(hash, tier)) ++ok, changed += !was, before += was;
        }
        storyRefresh();
        if (!all) return {What::refused, 0, kNotRead};
        const std::string text = of(ok, all) + " have it";
        return ok == all && !changed ? Step{What::already, 0, text} : sum(text);
    }
    Step dress(int value, ULONGLONG now) {
        if (bodyWho() < 0) return {What::refused, 0, "only as Jason or Lucia"};
        if (!g_clothesLoaded) return loadClothing(), going("the game's list of clothes is being read");
        if (!g_wardrobeQueue.empty() || g_wardrobeCheck.pending) return going("the wardrobe is busy");
        if (!stage) {
            stage = 1, clothes = clothesFor(value);
            if (clothes.empty()) return {What::refused, 0, clothesWhy()};
        }
        const auto text = [this] { return std::to_string(added.size()) + " pieces added, " + std::to_string(had) + " were yours, " + std::to_string(refused) + " refused"; };
        for (int n = 0; stage == 1 && n < 6 && at < clothes.size(); ++n, ++at) {  // as many in a tick as "Add all shown"
            const ClothingItem& c = clothes[at];
            const int have = wardrobeCount(c.hash);
            if (have > 0) { ++had; continue; }
            const vinco::Answer a = wardrobeBook(c, have);
            if (a.outcome == vinco::Outcome::busy) return next = now + 100, going(text());
            if (a.outcome == vinco::Outcome::fault) return {What::fault, 0, a.text};
            if (a.outcome == vinco::Outcome::done) added.push_back(c.hash), ++ok;
            else if (a.outcome == vinco::Outcome::failed) ++refused;
            else return {ok ? What::partly : What::refused, 0, text() + ". " + a.text};
        }
        if (at < clothes.size()) return going(text());
        if (added.empty()) return {refused ? What::refused : What::already, 0, text()};
        if (stage == 1) return stage = 2, next = now + 2000, going(text());
        const std::vector<std::size_t> some = spread(added.size(), 20);
        int there = 0;
        for (const std::size_t i : some) there += wardrobeCount(added[i]) > 0;
        const bool good = there == static_cast<int>(some.size());
        return {good && !refused ? What::done : there ? What::partly : What::refused, 0, text() + ". Looked up again: " + of(there, static_cast<int>(some.size()))};
    }
    Step map(ULONGLONG now) {
        if (!stage) {
            if (mapShown() >= kMapSamples) return {What::already, 0, "100 %"};
            if (!g_fowActive) labsStartMapReveal();
            return stage = 1, going("being revealed");
        }
        if (g_fowActive) return ok = static_cast<int>(g_fowIndex), going("being revealed");
        if (stage == 1) return stage = 2, next = now + 500, going("being revealed");
        const int n = mapShown() * 100 / kMapSamples;
        return {n >= 100 ? What::done : n ? What::partly : What::refused, 0, std::to_string(n) + " %"};
    }
} g_doing;

// ---- Templates ----------------------------------------------------------------------------------------------------------------
int g_pick = 0;  // 0: your own choice, then ours, then the files
std::vector<std::filesystem::path> g_files;
std::filesystem::path templatesFolder() { return dataFolder().empty() ? std::filesystem::path() : dataFolder() / L"save-templates"; }
void listFiles() {
    g_files.clear();
    std::error_code e;
    for (std::filesystem::directory_iterator it(templatesFolder(), e), end; !e && it != end; it.increment(e)) {
        std::error_code none;
        if (it->path().extension() == L".txt" && it->is_regular_file(none)) g_files.push_back(it->path());
    }
    std::sort(g_files.begin(), g_files.end());
    if (g_files.size() > vhbuild::kFilesMost) g_files.resize(vhbuild::kFilesMost);
}
void rebuildPage();
void chosenTemplate(int i) {
    const int own = static_cast<int>(ours().size());
    if (i <= 0) return;
    if (i <= own) {
        g_plan = ours()[static_cast<std::size_t>(i - 1)].plan;
    } else if (static_cast<std::size_t>(i - own - 1) < g_files.size()) {
        std::string text;
        const auto got = filecore::readWhole(g_files[static_cast<std::size_t>(i - own - 1)], text, vhbuild::kTextMost);
        const Read r = got == filecore::Read::done ? planOf(text) : Read{};
        if (!r.ok) {
            g_pick = 0;
            notify("Save builder: this file is no template");
        } else {
            g_plan = r.plan;
            if (r.left) notify("Save builder: " + std::to_string(r.left) + " lines of the template are not allowed and were left out");
        }
    }
    rebuildPage();
}
const char* const kKeepRow = "Keep this choice as a template";
void keepTemplate() {
    if (!chosen(g_plan)) return notify("Save builder: switch a part on first");
    startTextEdit(BUILDER_P, kKeepRow, [](std::string typed) {
        const std::string name = filecore::asFileName(std::move(typed), 40);
        if (name.empty() || templatesFolder().empty()) return;
        const std::filesystem::path at = templatesFolder() / std::filesystem::u8path(name + ".txt");
        std::error_code e;
        std::filesystem::create_directories(templatesFolder(), e);
        if (std::filesystem::exists(at, e)) return notify("Save builder: there is a template with this name already");
        if (!filecore::writeWhole(at, textOf(g_plan))) return notify("Save builder: the template could not be written");
        listFiles();
        const auto it = std::find(g_files.begin(), g_files.end(), at);
        g_pick = it == g_files.end() ? 0 : static_cast<int>(ours().size() + 1 + static_cast<std::size_t>(it - g_files.begin()));
        notify("Save builder: template kept");
        rebuildPage();
    }, nullptr);
}

// ---- Beginning and end --------------------------------------------------------------------------------------------------------
const char* const kApplyRow = "Put it into this save";
const char* staysOf(const MenuRow& row) { return row.caption == kApplyRow ? "Everything you chose: money, training, weapons, garages, cars, clothes, story values, the map." : nullptr; }
const char* wordOf(What w) {
    switch (w) {
    case What::waiting: return "not reached";
    case What::going: return "under way";
    case What::already: return "it was so already";
    case What::done: return "done";
    case What::partly: return "in part";
    case What::refused: return "not taken";
    case What::stopped: return "stopped in the middle";
    case What::fault: return "went wrong";
    default: return "Off";
    }
}
void logRun() {
    for (int i = 0; i < kParts; ++i)
        if (const Line& l = g_run.lines()[static_cast<std::size_t>(i)]; l.what != What::off)
            logLine((std::string("VINCO: save builder: ") + info(i).key + "=" + std::to_string(g_plan[static_cast<std::size_t>(i)]) + ": " + wordOf(l.what) + ": " + l.words).c_str());
    logLine(("VINCO: save builder: end" + (g_run.why().empty() ? std::string() : ": " + g_run.why()) + (g_doing.copy.empty() ? "" : "; copy " + g_doing.copy)).c_str());
}
void apply() {
    if (g_run.running()) return;
    if (vhgs::releaseTestRuns()) return notify("Save builder: not during the release test");
    if (!me().valid() || !vhgs::playing()) return notify("Save builder: not now, you have to be in the game and free to move");
    g_doing = Doing();
    g_doing.who = me(), g_doing.loads = vhsaves::g_keeper.loads();
    if (const std::string why = g_doing.mustEnd(); !why.empty()) return notify("Save builder: nothing changed: " + why);
    if (!g_run.begin(g_plan, GetTickCount64())) return notify("Save builder: switch a part on first");
    logLine(("VINCO: save builder: begin, " + std::to_string(chosen(g_plan)) + " parts").c_str());
    rebuildPage();
}
void stop() {
    if (!g_run.running()) return;
    g_run.stop(g_doing, "you stopped it");
}

// ---- The page -----------------------------------------------------------------------------------------------------------------
std::array<int, kParts> g_at{};                 // the place of each choice in its row
std::array<std::vector<int>, kParts> g_offers;  // what the row offers: a template may have brought a number of its own
std::array<std::shared_ptr<std::string>, kParts> g_live;
bool g_looksFor = false;  // a value on the page is still being looked for
int g_looks = 0;          // so often in a row

const char* helpOf(int part) {
    switch (part) {
    case WALLET: return "Fills the wallet of whoever you play up to this sum, as a transaction of the game. More than that stays. In testing.";
    case ACCOUNT: return "Fills the bank account up to this sum, as a transaction of the game. More than that stays. In testing.";
    case TRAINING: return "Strength, cardio and focus of Jason and Lucia, raised to this level. What is higher stays. Health and stamina go up with it. In testing.";
    case WEAPONS: return "The weapons of a set, or every weapon of the weapon wheel, for whoever you play. Only those you do not have. In testing.";
    case GARAGES: return "Every garage you drive into gets 10 spots. Switches on the row \"All garages: 10 spots\" in VEHICLE > Garage, and needs SETTINGS > Labs > Experimental features. In testing.";
    case COPIES: return "So many copies of the cars that stand in your garages, one car after the other, into free spots. In testing.";
    case YOUR_CAR: return "The car you sit in is not stolen any more and is registered as yours. Drive into a Pay 'n' Spray afterwards. In testing.";
    case RELATIONSHIP: return "How close the two are. This is story state: dialogue and later missions may play differently. In testing.";
    case STATUS: return "The criminal status of Jason and Lucia, as far as they are in this save. This is story state. In testing.";
    case CLOTHES: return "Clothes for whoever you play, into the wardrobe. So many at once were never tried. In testing.";
    default: return "Takes the fog off the whole map. In testing.";
    }
}
const char* const kClothesWarning =
    "Clothes before the end of the story: some missions give you clothes, and with everything owned already your wardrobe can be empty there. Reported for Bird in the Hand, Afternoon Delight and Watch It.";
const char* sureWord(Sure s) { return s == Sure::checked ? "checked" : s == Sure::probably ? "probably" : "trial"; }
const char* sureHelp(Sure s) {
    return s == Sure::checked ? "Seen in the game: it is still there after saving and loading."
         : s == Sure::probably ? "The game takes it. Nobody has checked yet whether it is still there after saving and loading."
                               : "A trial: so many at once were never tried.";
}
std::string question() {
    std::string q = "Change the save you are playing now? " + std::to_string(chosen(g_plan)) + " parts are switched on. Your saves are copied first. It cannot be taken back in the menu, only by loading an older save.";
    if (g_plan[CLOTHES]) q += std::string(" ") + kClothesWarning;
    return q;
}
void addParts(std::vector<MenuRow>& rows) {
    for (int i = 0; i < kParts; ++i) {
        const std::size_t p = static_cast<std::size_t>(i);
        std::vector<int>& offers = g_offers[p] = info(i).values;
        if (std::find(offers.begin(), offers.end(), g_plan[p]) == offers.end()) offers.insert(std::upper_bound(offers.begin(), offers.end(), g_plan[p]), g_plan[p]);
        g_at[p] = static_cast<int>(std::find(offers.begin(), offers.end(), g_plan[p]) - offers.begin());
        std::vector<std::string> texts;
        for (const int v : offers) texts.push_back(choiceText(i, v));
        rows.push_back(oneOf(info(i).title, &g_at[p], std::move(texts), [p](int at) {
            if (at >= 0 && static_cast<std::size_t>(at) < g_offers[p].size()) g_plan[p] = g_offers[p][static_cast<std::size_t>(at)];
            g_pick = 0, g_looks = 0;
            rebuildPage();
        }).explain(helpOf(i)));
    }
}
void addLook(std::vector<MenuRow>& rows) {
    rows.push_back(headline("What would change"));
    if (!chosen(g_plan)) rows.push_back(captioned("Nothing is switched on"));
    g_looksFor = false;
    if (!me().valid() || DLC::GET_IS_LOADING_SCREEN_ACTIVE()) return rows.push_back(captioned("Only in the game"));
    for (int i = 0; i < kParts; ++i) {
        const int value = g_plan[static_cast<std::size_t>(i)];
        if (!value) continue;
        const Seen s = look(i, value);
        g_looksFor |= s.now == "being looked for";
        MenuRow row = captioned(std::string(info(i).title) + ": " + (!s.whole.empty() ? s.whole : s.same ? "it is so already" : "now " + s.now + ", then " + s.then)).explain(sureHelp(info(i).sure));
        row.read.live = std::make_shared<std::string>(sureWord(info(i).sure));
        rows.push_back(std::move(row));
    }
    if (g_plan[CLOTHES]) rows.push_back(luaNote(kClothesWarning));
    rows.push_back(buttonFor("Look again", [] { g_looks = 0, rebuildPage(); }).explain("Reads the values of the game anew."));
}
void addResult(std::vector<MenuRow>& rows) {
    if (!g_run.ran()) return;
    rows.push_back(headline(g_run.running() ? "Under way" : "What became of it"));
    if (g_run.faulted()) rows.push_back(luaNote("Something in the game failed. Do not save now. Load your last save."));
    int step = 0;
    for (int i = 0; i < kParts; ++i) {
        const Line& l = g_run.lines()[static_cast<std::size_t>(i)];
        if (l.what == What::off) continue;
        MenuRow row = captioned("Step " + std::to_string(++step) + ": " + info(i).title).explain(l.words);
        row.read.live = g_live[static_cast<std::size_t>(i)] = std::make_shared<std::string>(wordOf(l.what));
        rows.push_back(std::move(row));
    }
    if (g_run.running()) return;
    if (!g_run.why().empty()) rows.push_back(luaNote("It ended early: " + g_run.why()));
    bool any = false;
    for (int i = 0; i < kParts; ++i) {
        const Line& l = g_run.lines()[static_cast<std::size_t>(i)];
        if (l.what != What::partly && l.what != What::refused && l.what != What::stopped && l.what != What::fault) continue;
        if (!std::exchange(any, true)) rows.push_back(headline("What the game did not take"));
        rows.push_back(luaNote(std::string(info(i).title) + ": " + l.words));
    }
    if (!g_run.faulted()) rows.push_back(luaNote("Nothing is saved yet. To keep it, save in the game's own menu, best into a free place. To drop it, load your last save."));
    if (!g_doing.copy.empty()) rows.push_back(captioned("Copy of your saves: " + g_doing.copy).explain("In SETTINGS > System > Saves, with the way to put it back."));
}
void rebuildPage() {
    std::vector<MenuRow> rows;
    if (g_run.running()) {  // nothing to choose while it runs
        rows.push_back(buttonFor("Stop", [] { stop(); }).explain("Ends it at once, also in the middle of a step. What has changed by then stays, and the page says what it is."));
    } else {
        rows.push_back(headline("Template"));
        std::vector<std::string> names{"My own choice"};
        for (const Template& t : ours()) names.push_back(t.name);
        for (const auto& f : g_files) names.push_back(utf8Path(f.stem()));
        g_pick = std::clamp(g_pick, 0, static_cast<int>(names.size()) - 1);
        rows.push_back(oneOf("Choose a template", &g_pick, std::move(names), [](int i) { chosenTemplate(i); }).explain(
            "Sets the parts below. Nothing changes in the game before you say so. In testing."));
        MenuRow keep = buttonFor(kKeepRow, [] { keepTemplate(); }).explain("Type a name. The parts are written into a small text file you can give to others: names and numbers only.");
        keep.button.word = "TYPE";
        rows.push_back(std::move(keep));
        rows.push_back(buttonFor("Open the folder with the templates", [] {
            std::error_code e;
            std::filesystem::create_directories(templatesFolder(), e);
            vhfolders::showFolder(templatesFolder());
        }).explain("Put a template from somebody else in here, then open this page again. What is not allowed in it is left out."));
        rows.push_back(headline("Parts"));
        addParts(rows);
        addLook(rows);
        rows.push_back(headline("Do it"));
        MenuRow go = asks(buttonFor(kApplyRow, [] { apply(); }), [] { return question(); }).explain(
            "One part after the other, after a copy of all your saves. Not during a mission. A part the game refuses does not stop the others. In testing.");
        go.held.red = true;
        rows.push_back(std::move(go));
    }
    addResult(rows);
    replacePageItems(BUILDER_P, std::move(rows));
    g_book.sheets[BUILDER_P].heading = "Save builder";
}
void tick() {
    static bool was = false, ran = false;
    static ULONGLONG next = 0;
    const bool shown = g_open && !g_book.way.empty() && g_book.way.back() == BUILDER_P;
    if (shown && !was) g_looks = 0, listFiles(), rebuildPage();
    was = shown;
    if (g_run.running()) {
        ran = true;
        g_run.tick(g_doing, GetTickCount64());
        if (shown)
            for (int i = 0; i < kParts; ++i)
                if (const Line& l = g_run.lines()[static_cast<std::size_t>(i)]; l.what != What::off && g_live[static_cast<std::size_t>(i)])
                    *g_live[static_cast<std::size_t>(i)] = l.what == What::going && !l.words.empty() ? l.words : wordOf(l.what);
    }
    if (std::exchange(ran, g_run.running()) && !g_run.running()) {  // it has just ended
        logRun();
        if (g_run.faulted()) ::vhfault::guard(::vhfault::Guard::saveBuilder);
        const int open = g_run.count(What::partly) + g_run.count(What::refused) + g_run.count(What::stopped) + g_run.count(What::waiting);
        notify(g_run.faulted() ? "Save builder: something in the game failed. Do not save now. Load your last save."
               : !g_run.why().empty() ? "Save builder: ended early: " + g_run.why()
               : open ? "Save builder: finished, " + std::to_string(open) + " parts not or not completely. The page says which"
                      : std::string("Save builder: finished. Save in the game's own menu to keep it"));
        rebuildPage();
    }
    if (shown && g_looksFor && g_looks < 15 && !g_run.running() && !g_textEdit && !g_confirm.open && GetTickCount64() >= next)
        next = GetTickCount64() + 1500, ++g_looks, rebuildPage();
}

}  // namespace vhbuilder

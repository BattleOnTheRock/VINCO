// Release test, part "newest features" (2026-12-22): a script for everything built after the first list of rows.
// Rule: what has to be tested in the game gets its script here or in release_rows.inc in the same change
// (tests/release_coverage_test.py looks after it). What only an eye can judge gets a picture and says LOOK.
// Included by release_test.inc after release_rows.inc.
namespace vhrt {
void addSight(), addSightWanted(), addOneStar(), addOtherPerson(), addCold(), peopleEnd(), lifeSleeps(), sightOn();  // release_people.inc
#define VH_IN " \xE2\x80\xBA "

// ---------------------------------------------------------------------------------------------------- a Lua mod by its rows
constexpr const char* kLife = "better-life";
struct ModRow { size_t mod = SIZE_MAX, page = 0, item = 0; lh::Item* it = nullptr; };
ModRow modRow(const std::string& page, const std::string& label) {  // looked up each time: a press may build the pages anew
    ModRow r;
    r.mod = modNumber(page == "Round with you" ? "probe" : kLife);
    if (r.mod == SIZE_MAX || !g_lua.mods()[r.mod]->on) return r;
    auto& pages = g_lua.mods()[r.mod]->pages;
    for (r.page = 0; r.page < pages.size(); ++r.page) {
        if (pages[r.page].heading != page) continue;
        for (r.item = 0; r.item < pages[r.page].rows.size(); ++r.item)
            if (pages[r.page].rows[r.item].label == label) return r.it = &pages[r.page].rows[r.item], r;
    }
    return r;
}
bool modToggle(const std::string& page, const std::string& label, bool on) {
    const ModRow r = modRow(page, label);
    if (!r.it || r.it->kind != lh::Item::TOGGLE || !r.it->on) return false;
    if (*r.it->on == on) return true;
    *r.it->on = on;
    g_lua.select(g_lua.generation(), r.mod, r.page, r.item);
    return true;
}
std::string modSays(const std::string& page, const std::string& label) {
    ModRow r = modRow(page, label);
    if (!r.it || r.it->kind != lh::Item::STATUS) return "(no such row)";
    g_lua.refresh(g_lua.generation(), r.mod, r.page);
    r = modRow(page, label);
    return r.it && r.it->text ? *r.it->text : "(no answer)";
}
// What Better Life saved is put aside for the test and comes back afterwards, also when the game ended in the middle.
struct { bool set = false, was = false; } g_life;
std::filesystem::path lifeStore() { return filecore::settle(), scriptsFolder() / L"better-life" / L"store.json"; }
std::filesystem::path lifeKept() { return scriptsFolder() / L"better-life" / L"store.before-test.json"; }
// The blood and the dirt your character has on them go out of the store the test runs with (yours stands aside): an officer who sees
// blood gives a star after nine seconds, and passers-by speak of nothing else. Needs reads it with its first tick, so an event comes too early.
void lifeClean() {
    std::ifstream in(lifeStore(), std::ios::binary);
    if (!in) return;
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    bool any = false;
    for (const char* const key : {"\"blood\":", "\"dirt\":"})
        for (size_t at = text.find(key); at != std::string::npos; at = text.find(key, at + 1)) {
            const size_t from = at + std::strlen(key), to = text.find_first_not_of("0123456789.eE+-", from);
            if (to == std::string::npos || to == from) continue;
            text.replace(from, to - from, "0"), any = true;
        }
    if (any) writeFileAtomic(lifeStore(), text);
}
bool lifeFresh() {  // the mod starts again from the saved state
    const size_t i = modNumber(kLife);
    if (i == SIZE_MAX) return false;
    g_lua.setOn(i, false);
    std::error_code ec;
    std::filesystem::copy_file(lifeKept(), lifeStore(), std::filesystem::copy_options::overwrite_existing, ec);
    lifeClean();
    return g_lua.setOn(i, true);
}
bool lifeBegin() {
    const size_t i = modNumber(kLife);
    if (i == SIZE_MAX || g_life.set) return g_life.set;
    std::error_code ec;
    g_life.was = g_lua.mods()[i]->on;
    if (g_life.was) g_lua.setOn(i, false);  // writes its store
    if (!std::filesystem::exists(lifeStore(), ec)) writeFileAtomic(lifeStore(), "{}");
    // Your own state may lie there already (the mods stand aside for their tests, or the last run did not end): it is never written
    // over. Until 2026-12-26 it was, with the store of a test, and lifeEnd() then put that in the place of yours.
    if (!std::filesystem::exists(lifeKept(), ec)) std::filesystem::copy_file(lifeStore(), lifeKept(), ec);
    if (ec) { if (g_life.was) g_lua.setOn(i, true); return false; }
    g_life.set = true;
    // Clean, dry and nobody after you: on 2026-12-22 the blood of the save sent the police into every part that came next.
    if (const Ped p = me(); p.valid()) PED::CLEAR_PED_BLOOD_DAMAGE(p), PED::CLEAR_PED_ENV_DIRT(p);
    dropStars();
    lifeClean();
    return g_lua.setOn(i, true);
}
void lifeEnd() {
    if (!g_life.set) return;
    g_life.set = false;
    const size_t i = modNumber(kLife);
    if (i == SIZE_MAX) return;
    g_lua.setOn(i, false);
    std::error_code ec;
    std::filesystem::copy_file(lifeKept(), lifeStore(), std::filesystem::copy_options::overwrite_existing, ec);
    if (!ec) std::filesystem::remove(lifeKept(), ec);
    if (g_life.was) g_lua.setOn(i, true);
    rebuildLuaModsPage();
    rebuildLuaPage();
    line(std::string("Better Life: your own state is back") + (ec ? ", but store.before-test.json could not be cleared away" : ""));
}
void lifeRecover() {  // the game ended during the last test: your state lies beside it
    static bool looked = false;
    if (looked || g_life.set || modNumber(kLife) == SIZE_MAX) return;
    looked = true;
    std::error_code ec;
    if (!std::filesystem::exists(lifeKept(), ec)) return;
    g_life.set = true, g_life.was = g_lua.mods()[modNumber(kLife)]->on;
    line("Better Life: the last test did not end by itself");
    lifeEnd();
}

// ---------------------------------------------------------------------------------------------------- body
std::map<uint32_t, float> g_bodyA, g_bodyB;
int g_fineKept[kBodyControlCount];
bool g_fineSet = false;
bool bodyNow(std::map<uint32_t, float>& out) {
    return bodyControls(me(), out);
}
void fineTest(int group, int pct) {  // not through bodyFineSet: nothing of this goes into the file
    if (!g_fineSet) memcpy(g_fineKept, g_bodyFine, sizeof(g_fineKept)), g_fineSet = true;
    for (int i = 0; i < kBodyControlCount; ++i) g_bodyFine[i] = pct && kBodyControls[i].group == group ? pct : g_fineKept[i];
}
void fineBack() { if (g_fineSet) memcpy(g_bodyFine, g_fineKept, sizeof(g_fineKept)), g_fineSet = false; }
void addBodyValues() {
    for (int g = 0; g < 6; ++g) {
        const std::string name = std::string("Measurements, single values: ") + kBodyGroups[g];
        add(name, 6000, [g, name](ULONGLONG t) {
            if (t == 0) {
                if (bodyWho() < 0 || !bodyNow(g_bodyA)) { g_bodyA.clear(); result(SKIP, name, "the body controls cannot be read now"); return true; }
                fineTest(g, 60);
            }
            if (t < 1800) return false;
            bodyNow(g_bodyB);
            return true;
        });
        shot("body-" + std::string(kBodyGroups[g]), [] { return !g_bodyA.empty(); });
        add(name + ": back", 6000, [g, name](ULONGLONG t) {
            if (g_bodyA.empty()) return true;
            if (t == 0) fineBack();
            if (t < 1800) return false;
            std::map<uint32_t, float> after;
            bodyNow(after);
            int moved = 0, home = 0, all = 0, absent = 0;
            std::string bad;
            for (int i = 0; i < kBodyControlCount; ++i) {
                const BodyControl& c = kBodyControls[i];
                if (c.group != g) continue;
                if (!g_bodyA.count(c.more)) { ++absent; continue; }
                ++all;
                const float a = g_bodyA[c.more], b = g_bodyB.count(c.more) ? g_bodyB[c.more] : NAN, z = after.count(c.more) ? after[c.more] : NAN;
                const float want = std::clamp(a + 0.60f, kBodyMin, kBodyMax);
                const bool up = std::fabs(b - want) < 0.05f, back = std::fabs(z - a) < 0.05f;
                moved += up, home += back;
                line(name + fmt(": %s %08X %.3f -> %.3f (wanted %.3f) -> %.3f", kBodyControlName[i], c.more, a, b, want, z));
                if (!up || !back) bad += std::string(bad.empty() ? "" : ", ") + kBodyControlName[i];
            }
            result(all && moved == all && home == all ? PASS : all ? FAIL : SKIP, name, fmt("%d of %d took +60 %%, %d came back, %d not on this body", moved, all, home, absent) + (bad.empty() ? "" : "; wrong: " + bad));
            return true;
        });
    }
}

// ---------------------------------------------------------------------------------------------------- clothes
lh::Game::Outfit g_wearA, g_wearB;
std::string wearText(const lh::Game::Outfit& o) { return fmt("%d pieces, %d known, warm %.2f, %s%s, uniform %s", o.pieces, o.known, o.warm, o.jacket ? "a jacket" : "no jacket", o.mask ? ", a mask" : "", o.uniform.empty() ? "none" : o.uniform.c_str()); }
bool wearJob(ULONGLONG t, ULONGLONG most = 13000) { return (t > 1500 && !vhuni::g_job.kind) || t > most; }
void ownClothes(const char* say) {
    once(say, [] { if (!vhuni::g_job.kind && (vhuni::g_keptDonor || wornDiffer() > 0.5)) vhuni::ownLook(); });
    add(say, 15000, [](ULONGLONG t) { return wearJob(t); });
}
bool wearUniform(const char* part) {  // the first uniform for your body with that in its name
    const int i = uniformAt(0, part);
    return i >= 0 && (press("Look" VH_IN "Uniform goes on as", 0), press("Look" VH_IN "Uniform look" VH_IN "Uniform look", i), press("Look" VH_IN "Uniform look" VH_IN "WEAR"));
}
void wearRowsBack() { for (const char* k : {"Look" VH_IN "Uniform look" VH_IN "Uniform look", "Look" VH_IN "Uniform goes on as"}) putBack(k); }
bool wearKind(const char* category) {  // the first piece of that list for this body; false: there is none, or it does not begin
    if (!g_clothesLoaded) loadClothing();
    const char* const you = PED::IS_PED_MALE(me()) ? "Jason" : "Lucia";
    const std::string kind = textcore::lower(category);
    for (const ClothingItem& c : g_clothes)
        if ((c.who == you || c.who == "Both") && textcore::lower(c.category).rfind(kind, 0) == 0) return vinco::dresser::wearPiece({c.hash, 0, {}, c.base}, true).outcome == vinco::Outcome::waiting;
    return false;
}
bool g_jacketOn = false;
void addOutfits() {
    once("clothes: what everybody wears", [] {
        wstudio::refreshWorn();
        g_wornBefore = wstudio::g_on;
        g_wearA = {};
        const bool ok = g_luaGame.outfit(me(), &g_wearA);
        result(!ok ? FAIL : g_wearA.pieces && g_wearA.known ? PASS : LOOK, "Clothes: yours are read", ok ? wearText(g_wearA) : std::string("not readable"));
        if (const auto all = vinco::dresser::worn(me())) for (const auto& p : *all) line(fmt("clothes: you: item %08X, category %08X", p.goods, p.category));
        int n = 0, uniforms = 0, wrong = 0;
        for (const Ped& q : peopleNearby(80.f, 24, 8)) {
            lh::Game::Outfit o;
            if (!PED::IS_PED_HUMAN(q) || !g_luaGame.outfit(q, &o)) continue;
            ++n, uniforms += !o.uniform.empty();
            const bool cop = policePed(q);
            wrong += cop != (o.uniform == "police" || o.uniform == "tactical");
            line("clothes: " + personName(q) + (cop ? " [police]: " : ": ") + wearText(o));
        }
        result(n ? LOOK : SKIP, "Clothes: people near you", fmt("%d read, %d in uniform, %d where police and uniform do not agree; each in the log", n, uniforms, wrong));
    });
    add("clothes: a jacket", 14000, [](ULONGLONG t) {
        if (t == 0) {
            g_jacketOn = !vhuni::g_job.kind && wearKind("Jackets");
            if (!g_jacketOn) return true;
        }
        return wearJob(t);
    });
    once("clothes: a jacket is seen", [] {
        g_wearB = {};
        if (!g_jacketOn) return result(SKIP, "Clothes: a jacket", "no jacket in the list for this body");
        const bool ok = g_luaGame.outfit(me(), &g_wearB);
        result(ok && g_wearB.jacket && g_wearB.warm >= g_wearA.warm ? PASS : FAIL, "Clothes: a jacket", "before " + wearText(g_wearA) + "; with it " + (ok ? wearText(g_wearB) : std::string("not readable")));
    });
    shot("clothes-jacket", [] { return g_jacketOn; });
}

// ---------------------------------------------------------------------------------------------------- Needs: rain
struct { int hour = 12, minute = 0, weather = 0; bool hold = false, set = false; } g_sky;
void skyKeep() { if (!g_sky.set) g_sky = {CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES(), g_wish.nature.sky, g_wish.nature.skyStays, true}; }
void skyBack() {
    if (!g_sky.set) return;
    g_sky.set = false;
    CLOCK::SET_CLOCK_TIME(g_sky.hour, g_sky.minute, 0, FALSE);
    g_wish.nature.sky = g_sky.weather, g_wish.nature.skyStays = g_sky.hold;
    if (!g_sky.hold) weatherBack();
}
int g_wetAt[2] = {-1, -1};  // game minutes until soaked: with the jacket, without it
void addRain(int pass) {
    const std::string name = pass ? "Needs: rain in your own clothes" : "Needs: rain with a jacket";
    add(name, 90000, [pass, name](ULONGLONG t) {
        static ULONGLONG next = 0;
        static int minutes = 0;
        static float rain = 0.f;
        static std::string first;
        if (t == 0) {
            g_wetAt[pass] = -1, minutes = 0, next = 0, rain = 0.f, first.clear();
            if (!pass && !g_jacketOn) return result(SKIP, name, "no jacket is on"), true;
            if (!(g_life.set ? lifeFresh() : lifeBegin())) return result(SKIP, name, "Better Life does not run"), true;
            if (!modToggle("Better Life", "Needs", true)) return result(SKIP, name, "no Needs in Better Life"), true;
            skyKeep();
            CLOCK::SET_CLOCK_TIME(10, 0, 0, FALSE);
            g_wish.nature.skyStays = true, g_wish.nature.sky = 6, setWeather(6);
        }
        if (!g_phase) {
            if (t < 1500) return false;
            const bool a = modToggle("Needs", "Rain and cold make me ill", true), b = modToggle("Needs", "My clothes count (in testing)", true);
            if (!a || !b) return result(FAIL, name, "the switches of Needs are not there"), true;
            rain = MISC::GET_RAIN_LEVEL();
            if (rain < 0.3f && t < 30000) return false;
            g_phase = 1;
            if (rain < 0.15f) return result(SKIP, name, fmt("no rain came: %.2f", rain)), true;
        }
        if (t < next) return false;
        next = t + 1500;
        const std::string says = modSays("Needs", "Clothes");
        line(name + fmt(": %d minutes, rain %.2f, ", minutes, MISC::GET_RAIN_LEVEL()) + says + "; cold: " + modSays("Needs", "Cold"));
        if (first.empty() && says.rfind("dry", 0) != 0) first = fmt("wet after %d", minutes);
        if (says.rfind("soaked", 0) == 0) g_wetAt[pass] = minutes;
        if (g_wetAt[pass] < 0 && minutes < 200) {
            minutes += 10;
            CLOCK::SET_CLOCK_TIME(10 + minutes / 60, minutes % 60, 0, FALSE);
            return false;
        }
        result(g_wetAt[pass] >= 0 ? PASS : FAIL, name, (first.empty() ? std::string("never wet") : first) + fmt(", soaked after %d game minutes (-1 never), rain %.2f, interior %d, ", g_wetAt[pass], rain,
               INTERIOR::GET_INTERIOR_FROM_ENTITY(me())) + says);
        return true;
    });
    shot(pass ? "rain-own-clothes" : "rain-jacket", [pass] { return g_wetAt[pass] >= 0; });
}
void addWeatherClothes() {  // what the clothes do in rain and cold
    addRain(0);
    ownClothes("clothes: your own again");
    addRain(1);
    once("Needs: the sky again", [] {
        if (g_wetAt[0] >= 0 && g_wetAt[1] >= 0)
            result(g_wearA.jacket ? LOOK : g_wetAt[0] > g_wetAt[1] ? PASS : FAIL, "Needs: a jacket keeps the rain off", fmt("soaked after %d minutes with it, %d without%s", g_wetAt[0], g_wetAt[1], g_wearA.jacket ? "; but your own clothes have a jacket too" : ""));
        skyBack();
        lifeEnd();
    });
    addCold();
}

// ---------------------------------------------------------------------------------------------------- police: the sight, the uniform, a shot
Ped g_officer{};
void officerAt(float metres, bool facing) {
    if (!thereIs(g_officer)) return;
    ENTITY::SET_ENTITY_COORDS(g_officer, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, metres, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f);
    ENTITY::SET_ENTITY_HEADING(g_officer, ENTITY::GET_ENTITY_HEADING(me()) + (facing ? kHalfTurn : 0.f));
    ENTITY::FREEZE_ENTITY_POSITION(g_officer, TRUE);
}
std::string needOfficer() { return thereIs(g_officer) > 0.5 && !ENTITY::IS_ENTITY_DEAD(g_officer) ? "" : "no test officer"; }
void addOfficer() {
    add("an officer for the test", 9000, [](ULONGLONG t) {
        if (t == 0) {
            g_officer = Ped{};
            g_wish.law.noStars = false, PLAYER::SET_MAX_WANTED_LEVEL(5), dropStars();
            for (const auto& u : vinco::dresser::uniforms()) {
                if (u.job != vinco::dresser::Job::police) continue;
                if (spawnPed(u.key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 12.f, 0.f)), ENTITY::GET_ENTITY_HEADING(me()) + kHalfTurn, &g_officer) && g_officer.valid()) { rememberSpawn(g_officer, "ped", u.key); break; }
            }
            if (!g_officer.valid()) return result(SKIP, "Police: test officer", "the game gave none"), true;
        }
        if (t < 1500) return false;
        const bool born = policePed(g_officer);
        if (!born) PED::SET_PED_RELATIONSHIP_GROUP_HASH(g_officer, joaat("COP"));
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_officer, TRUE);
        line(fmt("test officer: police by itself %d, after we said so %d", born, policePed(g_officer)));
        officerAt(12.f, true);
        return true;
    });
}
void addUniform() {
    const std::string name = "Police Supremacy: a police uniform";
    static bool dressed = false;
    once("uniform: the card looks, empty hands", sightOn);  // the short run has no other step that does it
    add("uniform: put it on", 15000, [](ULONGLONG t) {
        if (t == 0) dressed = needOfficer().empty() && !vhuni::g_job.kind && wearUniform("Police"), officerAt(14.f, true);
        return !dressed || wearJob(t);
    });
    add(name + " from afar", 26000, [name](ULONGLONG t) {
        if (t == 0) {
            lh::Game::Outfit o;
            const bool ok = dressed && g_luaGame.outfit(me(), &o);
            const std::string kept = o.uniform;
            if (!dressed) return result(SKIP, name, "no officer or no uniform"), true;
            result(ok && (kept == "police" || kept == "tactical") ? PASS : FAIL, "Clothes: a police uniform is known", ok ? wearText(o) : std::string("not readable"));
            if (!(g_life.set ? lifeFresh() : lifeBegin()) || !modToggle("Better Life", "Police Supremacy", true)) return dressed = false, result(SKIP, name, "Better Life or its police part does not run"), true;
            modToggle("Better Life", "Needs", false);  // the blood on you would bring a star of its own
            dropStars();
        }
        static ULONGLONG calm = 0, began = 0;
        if (t == 0) calm = began = 0;
        if (!g_phase) {  // the steps before this one gave stars: only once nobody is after you for three seconds does the uniform count
            if (PLAYER::GET_PLAYER_WANTED_LEVEL(me()) > 0) dropStars(), calm = t;
            if (t < calm + 3000 && t < 10000) return false;
            g_phase = 1, began = t;
            if (!modToggle("Police Supremacy", "A police uniform fools them", true)) return dressed = false, result(FAIL, name, "the switch is not there"), true;
        }
        if (t < began + 13500) return false;
        const std::string says = modSays("Police Supremacy", "Your uniform");
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        result(stars == 0 && says == "fools them from afar" ? PASS : FAIL, name + " from afar", fmt("officer at 14 m for 13 s: %d stars, the police sight card ", stars) + vhrules::cardSays(GetTickCount64(), vhgs::g_ps.at, vhgs::g_ps.seeing) + ", the mod says: " + says);
        return true;
    });
    shot("uniform-afar", [] { return dressed; });
    add(name + " close by", 26000, [name](ULONGLONG t) {
        if (!dressed) return true;
        static ULONGLONG at = 0;  // the first star
        static int first = 0;
        if (t == 0) at = 0, first = 0, officerAt(3.f, true);
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        if (!at && stars) at = t, first = stars;
        if (at ? t < at + 5000 : t < 20000) return false;  // one star is meant and stays one: on 2026-12-22 it was three
        result(at && first == 1 && stars <= 1 ? PASS : FAIL, name + " close by", fmt("%d stars after %.1f s at 3 m (8 s are meant), %d five seconds later (1 at most is meant: who stands still has given up by then), the mod says: ", first, static_cast<double>(at) / 1000.0, stars) + modSays("Police Supremacy", "Your uniform"));
        return true;
    });
    shot("uniform-close", [] { return dressed; });
    once("uniform: over", [] { dropStars(); lifeSleeps(); wearRowsBack(); });  // asleep: no star of its own when you shoot
    ownClothes("uniform: your own clothes again");
}
void addShot() {  // a deed before an officer's eyes: the values before the first star go into the log (police-sight:)
    add("police: a shot in the air before an officer", 26000, [](ULONGLONG t) {
        static ULONGLONG at = 0;
        static int shots = 0;
        if (!needOfficer().empty()) return result(SKIP, "Police: a shot in the air", needOfficer()), true;
        if (t == 0) at = 0, shots = 0, dropStars(), officerAt(12.f, true), ENTITY::FREEZE_ENTITY_POSITION(g_officer, FALSE), PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_officer, FALSE);
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        if (t < 4000) return false;  // quiet seconds first
        if (!stars && shots < 8 && t >= at) {
            at = t + 900, ++shots;
            const Vector3 h = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
            MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(vec(h.x, h.y, h.z + 1.5f), vec(h.x, h.y, h.z + 60.f), 1, TRUE, WEAPON::GET_BEST_PED_WEAPON(me(), FALSE, FALSE), me(), TRUE, 400.f, FALSE);
        }
        if (!stars && t < 20000) return false;
        result(LOOK, "Police: a shot in the air", fmt("%d shots, %d stars after %.1f s, wanted score %d; what the game held before is in the log, police-sight:", shots, stars, static_cast<double>(t) / 1000.0, LAW::GET_WANTED_SCORE(me())));
        return true;
    });
    shot("sight-star");
}
void addPoliceOver() {
    once("police: over", [] { dropStars(); if (thereIs(g_officer) > 0.5) deletePerson(g_officer); g_officer = Ped{}; putBack("View" VH_IN "Police sight"); lifeEnd(); });
}

// ---------------------------------------------------------------------------------------------------- rows still marked in testing
// Rows whose effect no single number shows: what can be read before and after, a picture, and the recording beside it. LOOK.
void tried(const std::string& key, int to, ULONGLONG ms, std::function<std::string()> read, std::function<void()> prep = nullptr, std::function<void()> undo = nullptr, bool car = false) {
    static std::string before;
    add(key, ms + 4000, [key, to, ms, read, prep, car](ULONGLONG t) {
        if (t == 0) {
            before.clear();
            if (car && !needCar().empty()) return rowResult(SKIP, key, needCar()), true;
            if (!rowOf(key)) return rowResult(SKIP, key, "the menu has no such row"), true;
            if (prep) prep();
        }
        if (t < 500) return false;
        if (!g_phase) {
            g_phase = 1, before = read();
            if (!press(key, to)) return before.clear(), rowResult(SKIP, key, "the row cannot be used now"), true;
        }
        return t > 500 + ms;
    });
    shot("row-" + key, [] { return !before.empty(); });
    once(key + ": back", [key, read, undo] {
        if (!before.empty()) rowResult(LOOK, key, "before: " + before + "; with it: " + read());
        if (undo && !before.empty()) undo(); else putBack(key);
        before.clear();
    });
}
std::string crowdText() {
    int parked = 0;
    std::vector<Entity> cars;
    g_luaGame.nearbyVehicles(120.f, 96, &cars);
    for (const Entity& v : cars) parked += !VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1).valid();
    return fmt("%zu people within 120 m, %zu vehicles, %d of them without a driver", peopleNearby(120.f, 96, 8).size(), cars.size(), parked);
}
std::string appliedText() { return fmt("switched on this car: strong %d, explosions %d, lock-on %d, contact %d, top speed %d", (g_labsApplied & kLabsStrong) != 0, (g_labsApplied & kLabsExplode) != 0, (g_labsApplied & kLabsLockon) != 0,
                                               (g_moreApplied & kMoreContact) != 0, (g_moreApplied & kMoreTopSpeed) != 0); }
void putKey(BYTE vk, DWORD flags) {
    INPUT in{};
    in.type = INPUT_KEYBOARD, in.ki.wVk = vk, in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC)), in.ki.dwFlags = flags;
    SendInput(1, &in, sizeof(INPUT));
}
void tapKey(BYTE vk) {  // only while the game is in front: the key goes to whoever is
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid == GetCurrentProcessId()) putKey(vk, 0);
}
void freeKey(BYTE vk) { if (keyDownRaw(vk)) putKey(vk, KEYEVENTF_KEYUP); }  // raw: Windows says "up" for a key the hook keeps from the game, and it stayed down (782)
// The live lists of the running game (menu/game/goods.h, carparts.h) against what the lists held that they took the place of, and the list of
// the test car's own parts, which nobody has seen yet: the log says in which form it is. Only reads.
void addLists() {
    add("the game's own lists", 45000, [](ULONGLONG t) {
        namespace goods = vinco::goods;
        namespace carparts = vinco::carparts;
        const auto over = [](goods::State s) { return s == goods::State::ready || s == goods::State::off; };
        if (rehearsal() || !vhcompat::known()) return result(SKIP, "Lists of the running game", "no game, or a version we do not know"), true;
        std::string why, whyParts;
        const goods::State list = goods::state(nullptr, &why), parts = carparts::state(nullptr, &whyParts);
        if ((!over(list) || !over(parts)) && t < 40000) return false;
        if (parts == goods::State::ready && myVehicle().valid() && !carparts::offerOf(wsKitOf(myVehicle())).read && t < 40000) return false;  // read in a few ticks
        if (list != goods::State::ready) result(FAIL, "Lists: goods", why);
        else {
            size_t named = 0, words = 0, guns = 0, versions = 0;
            for (const uint32_t hash : goods::inGroup(-1))
                if (goods::find(hash)->named) ++named, words += !goods::wordsFor(hash).empty();
            for (const uint32_t weapon : goods::weapons()) guns += !goods::placesOf(weapon).empty(), versions += goods::namedVersions(weapon).size();
            const size_t give = goods::inGroup(-1).size(), clothes = goods::clothes().size();
            result(give >= 1500 && clothes >= 4831 ? PASS : FAIL, "Lists: goods", fmt("%zu in all, %zu to give (1,627 before), %zu clothes (4,831 before)", goods::list()->all().size(), give, clothes));
            result(named && words * 100 >= named * 95 ? PASS : FAIL, "Lists: names", fmt("%zu of %zu goods with a name have their words", words, named));
            result(guns >= 85 && versions >= 130 ? PASS : FAIL, "Lists: weapons", fmt("%zu with places (85 before), %zu named versions (130 before)", guns, versions));
        }
        if (parts != goods::State::ready) return result(FAIL, "Lists: vehicle parts", whyParts), true;
        result(carparts::all().size() >= 20550 && !carparts::presets().empty() ? PASS : FAIL, "Lists: vehicle parts",
               fmt("%zu parts (20,550 before) in %zu places, %zu versions", carparts::all().size(), carparts::places().size(), carparts::presets().size()));
        if (!myVehicle().valid()) return result(SKIP, "Lists: parts of the car", "no test car"), true;
        const uint32_t number = wsKitOf(myVehicle());  // as the workshop asks
        const carparts::Offer o = carparts::offerOf(number);
        std::string how;
        if (!number) how = "the number of its goods is not known: " + vinco::carcare::goodsOf(myVehicle()).why;
        else if (!o.known) how = fmt("its goods 0x%08X are not in the game's list (log: parts of the vehicle)", number);
        else how = fmt("its goods 0x%08X: %zu parts of its own, %zu groups, %zu collections, %zu different parts in all (%zu out of the groups) in %zu places%s", number, o.own, o.groups, o.collections, o.parts, o.shared, o.places,
                       !o.read ? "; not read to the end" : o.whole ? "" : "; not all of it could be read");
        result(o.parts && o.read ? PASS : FAIL, "Lists: parts of the car", how);
        return true;
    });
}
// The vehicle studio from the driver's seat. On foot it only says "Nothing on the lift yet" (2026-12-24).
void addStudioInCar() {
    const std::string name = "Vehicle studio: the parts of the car you sit in";
    add(name, 60000, [name](ULONGLONG t) {
        if (!needCar().empty()) return result(SKIP, name, needCar()), true;
        if (t == 0) setMenuOpen(true), press("Workshop" VH_IN "Vehicle studio", 1);
        if (rehearsal()) return t > 1500;
        const bool sorted = !g_wsParts.empty() && g_wsSorted >= g_wsParts.size() && !g_wsCategories.empty() && g_wsListsFor == wsModelId(myVehicle());
        if (t < 2500 || (!(vstudio::g_open && sorted) && t < 58000)) return false;  // the camera comes to rest, and each part is asked for its place once
        result(vstudio::g_open && sorted && !g_wsVehicleParts.empty() ? PASS : FAIL, name, fmt("open %d, %zu of %zu parts sorted after %.1f s, %zu lists with %zu parts", vstudio::g_open, g_wsSorted, g_wsParts.size(), static_cast<double>(t) / 1000.0,
               g_wsCategories.size(), g_wsVehicleParts.size()));
        return true;
    });
    const auto open = [] { return vstudio::g_open && needCar().empty(); };
    shot("vehicle-studio-in-the-car", open);
    for (int g = 0; g < vstudio::kGroups; ++g) {
        once(std::string("vehicle studio in the car: ") + vstudio::kGroupName[g], [g, open] { if (open()) vstudio::setGroup(g); });
        wait(1200);
        shot(std::string("vehicle-studio-in-the-car-") + vstudio::kGroupName[g], open);
    }
    once("vehicle studio in the car: closing", [] { closeStudios(); setMenuOpen(false); });
    wait(1200);
}
void addOpenVehicle() {
    takeCar("newest: a car", true);
    addLists();
    addStudioInCar();
    tried("Handling" VH_IN "Power control", 2, 3000, [] { return fmt("%.1f m/s", carSpeed()); }, nullptr, nullptr, true);
    // the same push, without and with the lower limit
    check(Check("Handling" VH_IN "Top speed", "metres a second 0.7 s after a push to 45", carSpeed, [](double b, double n) { return n < b - 3; }).Why(needCar).Soft()
              .Prep([] { boost(0.f); VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), 45.f, FALSE); }, 700).To(1)
              .Then([] { VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), 45.f, FALSE); }, 600).Most(1300).Hold().Undo([] { putBack("Handling" VH_IN "Top speed"); boost(0.f); }));
    static Vector3 slidFrom{}, slidRight{};  // the game has no reader for a velocity: metres moved instead
    auto slide = [] {
        const Vehicle v = myVehicle();
        const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(v);
        slidFrom = ENTITY::GET_ENTITY_COORDS(v, FALSE), slidRight = vec(f.y, -f.x, 0.f);
        ENTITY::SET_ENTITY_VELOCITY(v, vec(f.x * 12.f + f.y * 9.f, f.y * 12.f - f.x * 9.f, 0.f));
    };
    auto sideways = [] {
        if (!myVehicle().valid()) return static_cast<double>(NAN);
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(myVehicle(), FALSE);
        return std::fabs(static_cast<double>((at.x - slidFrom.x) * slidRight.x + (at.y - slidFrom.y) * slidRight.y));
    };
    check(Check("Handling" VH_IN "Grip", "metres sideways, 0.6 s after the same slide", sideways, [](double b, double n) { return n < b - 0.5; }).Why(needCar).Soft().Prep([slide] { boost(0.f); slide(); }, 600).To(5)
              .Then([slide] { boost(0.f); slide(); }, 1200).Most(1800).Hold().Undo([] { putBack("Handling" VH_IN "Grip"); boost(0.f); }));
    check(Check("Handling" VH_IN "Vehicle jump key", "height of the car in metres", [] { return myVehicle().valid() ? static_cast<double>(ENTITY::GET_ENTITY_COORDS(myVehicle(), FALSE).z) : NAN; }, rises(0.8)).Why(needCar).Soft()
              .Prep([] { setMenuOpen(false); boost(0.f); }, 1200).To(1).Then([] { tapKey(VK_DIVIDE); }, 400).Most(1200).Undo([] { freeKey(VK_DIVIDE); putBack("Handling" VH_IN "Vehicle jump key"); }));
    wait(1500);
    tried("This vehicle" VH_IN "Radio on and off" VH_IN "OFF", 1, 2500, radioState, nullptr, [] {}, true);
    tried("This vehicle" VH_IN "Radio on and off" VH_IN "ON", 1, 3500, radioState, nullptr, [] {}, true);
    tried("This vehicle" VH_IN "Radio: skip forward", 1, 3000, radioState, nullptr, [] {}, true);
    tried("This vehicle" VH_IN "Radio: next track on NUM *", 1, 1200, radioState, [] { setMenuOpen(false); }, [] { tapKey(VK_MULTIPLY); }, true);
    wait(300);
    once("radio: the key again", [] { freeKey(VK_MULTIPLY); line("radio after NUM *: " + radioState()); putBack("This vehicle" VH_IN "Radio: next track on NUM *"); });
    tried("This vehicle" VH_IN "No homing-missile lock-on", 1, 1500, appliedText, nullptr, nullptr, true);
    tried("Garage" VH_IN "Auto-add my vehicles", 1, 3000, [] { return fmt("%zu cars on your list", g_myVehicles.size()); }, nullptr, [] {
        putBack("Garage" VH_IN "Auto-add my vehicles");
        if (g_myVehicles.size() == g_was.mine + 1) g_myVehIndex = static_cast<int>(g_myVehicles.size()) - 1, press("Garage" VH_IN "My vehicle" VH_IN "REMOVE");
    }, true);
    leaveCar(true);
    check(Check("Garage" VH_IN "Spawn by name or key", "cars made", spawnedNow, rises(0.5)).Then([] { typeName("0x1E4C5B339626C217"); }, 400).Most(7000).Undo(clearSpawned));
    static bool others = false;
    check(Check("Build" VH_IN "Spawned by you" VH_IN "AGAIN", "things made", spawnedNow, rises(0.5)).Why([] { return std::string(g_lastSpawnPage < 0 ? "nothing came from a catalogue yet" : ""); }).Most(8000).Undo([] {}));
    check(Check("Build" VH_IN "Spawned by you" VH_IN "DELETE", "things made that still stand", [] { double n = 0; for (const auto& s : g_spawned) n += ENTITY::DOES_ENTITY_EXIST(s.e) != FALSE; return n; }, is(0))
              .Why([] { others = g_spawnMark > 0; return std::string(others ? "things you spawned before the test would go too" : g_spawned.empty() ? "nothing to delete" : ""); }).Most(4000).Undo([] {}));
}
// Fix game weather at its work: a weather nobody owns has to go by itself, and the season is what was picked. Ends as it began.
void addWeatherCare() {
    static const char* const kFix = "Time & weather" VH_IN "Fix game weather";
    static const char* const kSeason = "Time & weather" VH_IN "Season";
    static int was = -1;  // the season before
    once("weather care: begin", [] {
        skyKeep();
        g_wish.nature.skyStays = false;
        weatherBack();
        was = vinco::weather::seasonNow();
        press("Time & weather" VH_IN "Let go of stuck weather", 1), press(kFix, 1);
    });
    wait(6000, "weather care: begin");
    // 20 s behind a mission, 30 s behind a load, else 180 s of the game's clock
    add("Weather care: a weather nobody owns (up to 4 minutes)", 250000, [](ULONGLONG t) {
        static int epoch = 0;
        const char* const name = "Weather care: let go";
        if (t == 0) {
            if (was < 0 || valueOf(kFix) != 1) return result(SKIP, name, vhports::wfix::statusText()), true;
            epoch = CLOCK::GET_CLOCK_MINUTES();
            MISC::SET_WEATHER_TYPE(joaat("thunder"), TRUE, TRUE, FALSE, 0.f, 2, FALSE);  // not through the menu: nobody owns it
            return false;
        }
        if (t < 2000) return false;
        const int stuck = vinco::weather::stuckNow();
        if (stuck == 0) return result(t < 15000 ? LOOK : PASS, name, fmt("gone after %llu s%s; ", t / 1000, t < 15000 ? ", too early to be the care" : "") + vhports::wfix::statusText()), true;
        if (t < 240000) return false;
        const bool stood = epoch == CLOCK::GET_CLOCK_MINUTES() && g_wish.clock.stands;
        return result(stood ? SKIP : FAIL, name, std::string(stood ? "the clock is frozen, so no time counts; " : "still there after 240 s; ") + vhports::wfix::statusText()), true;
    });
    for (int back = 0; back < 2; ++back)  // another season, then the one before
        add(back ? "Weather care: the season before" : "Weather care: another season", 40000, [back](ULONGLONG t) {
            const char* const name = back ? "Weather care: the season before" : "Weather care: another season";
            if (was < 0 || valueOf(kFix) != 1) return result(SKIP, name, vhports::wfix::statusText()), true;
            const int want = back ? was : (was + 4) % 8;
            if (t == 0) press(kSeason, want + 1);
            if (vinco::weather::seasonNow() == want) return result(PASS, name, fmt("read back after %llu s; ", t / 1000) + vhports::wfix::statusText()), true;
            if (t < 35000) return false;
            return result(FAIL, name, "not read back; " + vhports::wfix::statusText()), true;
        });
    once("weather care: follow the story again", [] { putBack(kSeason); });
    wait(15000, "weather care: follow the story again");
    once("weather care: end", [] {
        const int now = vinco::weather::seasonNow();
        if (was >= 0) result(now >= was ? PASS : FAIL, "Weather care: follows again", fmt("season %d before, %d now; ", was, now) + vhports::wfix::statusText());
        putBack(kFix), putBack("Time & weather" VH_IN "Let go of stuck weather");
        skyBack();
    });
}
#include "mod_loader_probe.inc"  // addModLoader
#include "foreign_probe.inc"     // addForeignMods
void addOpenWorld() {
    for (const char* k : {"City" VH_IN "Parked cars", "City" VH_IN "Scenario people"}) for (int o : {1, 6}) tried(k, o, 9000, crowdText);
    tried("Crowd" VH_IN "Animals ignore me (hunting)", 1, 3000, [] { return fmt("%zu animals kept calm", g_calmAnimals.size()); });
    for (const char* k : {"Time & weather" VH_IN "Let go of stuck weather", "Time & weather" VH_IN "Timed weather ends properly"})
        tried(k, valueOf(k) == 1 ? 0 : 1, 2500, [] { return vhports::wfix::statusText() + fmt(", weather %08X", static_cast<uint32_t>(MISC::GET_PREV_WEATHER_TYPE_HASH_NAME())); });
    addWeatherCare();
    once("Time & weather" VH_IN "Panel: Weather fix", [] { rowResult(LOOK, "Time & weather" VH_IN "Panel: Weather fix", "the panel says: " + vhports::wfix::statusText()); });
    tried("Explorer" VH_IN "Focus meter: read", 1, 800, [] { return fmt("slots %.3f %.3f %.3f %.3f", PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(me(), 0), PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(me(), 1),
                                                                      PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(me(), 2), PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(me(), 3)); }, nullptr, [] {});
    tried("Discovery" VH_IN "Prop sweep (find props without aiming)", valueOf("Discovery" VH_IN "Prop sweep (find props without aiming)") == 1 ? 0 : 1, 4000,
          [] { return fmt("%u rays, %u hits, %u props in the last scan", g_diagOther.sweepRays, g_diagOther.sweepHits, g_diagOther.sweepProps); });
    // the menu's own places
    for (const char* k : {"Handling" VH_IN "Navigation widget", "Handling" VH_IN "Story meters widget"}) look(k, -1, -1, 1200);
    look("Menu" VH_IN "Mod library", -1, -1, 1500, [] { setMenuOpen(true), selectMenuPage(MODS_LIBRARY_P); });  // the page itself: with the menu closed only the street was seen
    once("mod library: closing", [] { setMenuOpen(false); });
    addModLoader();
    addForeignMods();
    for (const char* k : {"View" VH_IN "Arrange widgets on the screen", "Handling" VH_IN "Arrange widgets on the screen", "Menu" VH_IN "Arrange widgets on the screen", "Designs" VH_IN "One by one: arrange widgets"})
        tried(k, 1, 1200, [] { return fmt("arranging %d", ::g_arrange); }, [] { setMenuOpen(true); }, [] { arrangeEnd(false); setMenuOpen(false); });
    once("widgets: do the default places lie on each other?", [] {
        const std::string on = vhgs::widgetsOverlapping();
        result(on.empty() ? PASS : FAIL, "Widgets: default places", on.empty() ? "no widget lies on another one" : on);
    });
    tried("Look" VH_IN "Character editor", 1, 2500, [] { return fmt("open %d", cstudio::g_open); }, [] { setMenuOpen(true); }, [] { cstudio::close(); setMenuOpen(false); });
    tried("Look" VH_IN "Wardrobe studio", 1, 2500, [] { return fmt("open %d", vstudio::g_open || cstudio::g_open); }, [] { setMenuOpen(true); }, [] { if (vstudio::g_open) vstudio::close(); if (cstudio::g_open) cstudio::close(); setMenuOpen(false); });
    tried("Workshop" VH_IN "Vehicle studio", 1, 2500, [] { return fmt("open %d", vstudio::g_open); }, [] { setMenuOpen(true); }, [] { if (vstudio::g_open) vstudio::close(); setMenuOpen(false); });
}
// The first of four homes of homes.txt (part Home of Better Life) the game has loaded and whose rooms have sets.
struct HomeStop { const char* name; float x, y, z; };
constexpr HomeStop kHomeStops[] = {
    {"Starlet Motel room", -5313.2f, 3513.f, 65.f}, {"Kingfishers Trailer", -3480.2f, -4788.f, 0.f}, {"Sunrise Motel room", -962.1f, -841.f, 2.f}, {"Manatee Motel room", -2670.7f, -4756.1f, 2.f}};
void addInteriorSets() {
    static bool in = false;
    add("an interior with sets", 60000, [](ULONGLONG t) {
        static int place = -1;
        static ULONGLONG until = 0;
        if (t == 0) place = -1, until = 0, in = false;
        if (t < until) return false;
        if (place >= 0) {
            press("Build" VH_IN "Interior sets" VH_IN "SCAN");
            line(fmt("interior at %s: id %d, row %d", kHomeStops[place].name, g_intScan.id, g_intScan.row));
            if (g_intScan.row >= 0) return in = true;
        }
        if (++place >= static_cast<int>(std::size(kHomeStops))) return true;
        beginTeleport(vec(kHomeStops[place].x, kHomeStops[place].y, kHomeStops[place].z), kHomeStops[place].name);
        until = t + 9000;
        return false;
    });
    tried("Explorer" VH_IN "Interior here: read id", 1, 600, [] { const int id = INTERIOR::GET_INTERIOR_FROM_ENTITY(me()); return fmt("interior %d, valid %d", id, id && INTERIOR::IS_VALID_INTERIOR(id)); }, nullptr, [] {});
    auto set = [] {
        if (g_intScan.row < 0) return static_cast<double>(NAN);
        const auto& r = vhinterior::kInteriors[g_intScan.row];
        return INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(g_intScan.id, static_cast<int>(vhinterior::kEntitySets[r.first + std::clamp(g_intSetIndex, 0, r.count - 1)].hash)) ? 1.0 : 0.0;
    };
    auto why = [] { return std::string(in ? "" : "none of the four homes has sets here"); };
    for (int back = 0; back < 2; ++back)  // the second press puts it back
        check(Check("Build" VH_IN "Interior set" VH_IN "ON / OFF", back ? "the set is on (1 yes), switched back" : "the set is on (1 yes)", set, [](double b, double n) { return n != b; }).Why(why)
                  .Prep([back] { if (!back) press("Build" VH_IN "Interior set" VH_IN "Interior set", 0); }).Most(4000).Undo([] {}));
}
void addOpenLoud() {
    // a grenade beside the car, without the row and with it: what the body lost
    takeCar("newest: a car for the blasts", true);
    for (const char* key : {"This vehicle" VH_IN "Reinforced vehicle", "This vehicle" VH_IN "Survives heavy explosions", "This vehicle" VH_IN "No explosion on contact"}) {
        add(key, 14000, [key](ULONGLONG t) {
            static float lost[2];
            static ULONGLONG at = 0;
            const Vehicle v = myVehicle();
            if (!needCar().empty()) return rowResult(SKIP, key, needCar()), true;
            if (t == 0) g_phase = 0, at = 0, lost[0] = lost[1] = 0.f;
            if (t < at) return false;
            const int run = g_phase / 2;
            if (g_phase % 2 == 0) {
                if (run == 2) {
                    rowResult(lost[0] < 1.f ? LOOK : lost[1] < lost[0] * 0.7f ? PASS : LOOK, key, fmt("a grenade 3 m beside it took %.1f of the body without the row, %.1f with it; ", lost[0], lost[1]) + appliedText());
                    putBack(key);
                    VEHICLE::SET_VEHICLE_FIXED(v);
                    return true;
                }
                VEHICLE::SET_VEHICLE_FIXED(v);
                if (run) press(key, 1);
                at = t + 1500, ++g_phase;
                return false;
            }
            if (at) {
                static float before = 0.f;
                static bool lit = false;
                if (!lit) {
                    before = VEHICLE::GET_VEHICLE_BODY_HEALTH(v), lit = true, at = t + 1800;
                    FIRE::ADD_EXPLOSION(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v, vec(3.f, 0.f, 0.f)), 0, 1.f, TRUE, FALSE, 0.5f);
                    return false;
                }
                lit = false, lost[run] = before - VEHICLE::GET_VEHICLE_BODY_HEALTH(v), ++g_phase;
            }
            return false;
        });
        shot(std::string("row-") + key);
    }
    leaveCar(true);
    // a bullet of yours at the test person, without the row and with it
    takePerson();
    static int hurt[3];  // without a row, with it, with the other one (alt native) alone
    add("Weapons" VH_IN "Weapon damage", 16000, [](ULONGLONG t) {
        const std::string key = "Weapons" VH_IN "Weapon damage", alt = "Labs" VH_IN "Weapon damage, second way";  // its row stands under SETTINGS > Labs
        static ULONGLONG at = 0;
        static int from = 0;
        if (t == 0) { at = 0, hurt[0] = hurt[1] = hurt[2] = 0; if (!needPed().empty()) return rowResult(SKIP, key, needPed()), true; testPistol(); PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_person, TRUE); ENTITY::FREEZE_ENTITY_POSITION(g_person, TRUE); }
        if (t < at) return false;
        const int run = g_phase / 2;
        if (run == 3) {
            rowResult(hurt[1] > hurt[0] && hurt[0] > 0 ? PASS : LOOK, key, fmt("the same shot took %d health without the row, %d with x5", hurt[0], hurt[1]));
            rowResult(LOOK, alt, fmt("the same shot took %d health without the row, %d with x5 of this row alone", hurt[0], hurt[2]));
            putBack(alt);
            return true;
        }
        if (g_phase % 2 == 0) {
            if (run == 1) press(key, 2);
            if (run == 2) putBack(key), press(alt, 2);
            ENTITY::SET_ENTITY_HEALTH(g_person, ENTITY::GET_ENTITY_MAX_HEALTH(g_person, FALSE), Entity{}, FALSE, FALSE);
            from = ENTITY::GET_ENTITY_HEALTH(g_person);
            at = t + 1500, ++g_phase;
            return false;
        }
        static bool shotNow = false;
        if (!shotNow) {
            from = ENTITY::GET_ENTITY_HEALTH(g_person), shotNow = true, at = t + 800;
            const Vector3 p = ENTITY::GET_ENTITY_COORDS(g_person, FALSE);
            MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(vec(p.x + 0.8f, p.y, p.z), vec(p.x, p.y, p.z), 5, TRUE, kTestPistol, me(), TRUE, 400.f, FALSE);
            return false;
        }
        shotNow = false, hurt[run] = from - ENTITY::GET_ENTITY_HEALTH(g_person), ++g_phase;
        return false;
    });
    once("weapon damage: over", [] { if (thereIs(g_person) > 0.5) deletePerson(g_person); g_person = Ped{}; dropStars(); });
    tried("Wanted" VH_IN "No crime reports", 1, 6000, [] { return fmt("wanted score %d, stars %d, witnesses %d", LAW::GET_WANTED_SCORE(me()), PLAYER::GET_PLAYER_WANTED_LEVEL(me()), LAW::ARE_WITNESSES_ACTIVE(me()) != FALSE); });
    // a small civil war with heavy shelling for half a minute
    const auto war = [] { return fightState() + fmt(", %d troops made, ", g_troopsMade) + crowdText(); };
    once("civil war: small", [] { press("City" VH_IN "Civil war" VH_IN "Size", 0); press("City" VH_IN "Civil war" VH_IN "Shelling", 3); });
    tried("City" VH_IN "Civil war" VH_IN "ON", 1, 30000, war);
    wait(3000);
    once("civil war: over", [war] {
        result(!g_war && g_fighters.empty() ? PASS : LOOK, "Civil war: ends", war());
        putBack("City" VH_IN "Civil war" VH_IN "Size"), putBack("City" VH_IN "Civil war" VH_IN "Shelling");
        dropStars();
    });
}

// The real mirror and the reversing camera's picture are in release_mirror.inc.

// ---------------------------------------------------------------------------------------------------- the part
void newestEnd() {  // also after a stop in the middle; before rowsEnd
    modLoaderEnd();
    mirrorEnd();
    fineBack();
    peopleEnd();
    skyBack();
    lifeEnd();
    if (g_officer.valid() && ENTITY::DOES_ENTITY_EXIST(g_officer)) deletePerson(g_officer);
    g_officer = Ped{};
    if (vhuni::g_keptDonor && !vhuni::g_job.kind && g_was.set) vhuni::ownLook();
}
// The short runs, by the words "clothes" and "cars" in the file of release_auto.inc: what the first run in the game left open.
bool g_doClothes = false, g_doCars = false;
void addShort() {
    once("short run: begin", rowsBegin);
    if (g_doCars) takeCar("short run: a car", true), addLists(), addStudioInCar(), leaveCar(true);
    if (g_doClothes) addOutfits(), addWeatherClothes(), addOfficer(), addUniform(), addPoliceOver();
    once("short run: end", [] { newestEnd(); rowsEnd(); });
}
// By day and under a clear sky: at night a picture shows nothing of a body (seen on 2026-12-24).
void byDay() {
    once("newest: by day", [] { skyKeep(), CLOCK::SET_CLOCK_TIME(11, 0, 0, FALSE), g_wish.nature.skyStays = true, g_wish.nature.sky = 1, setWeather(1); });
    wait(2500);
}
void dayOver() { once("newest: the hour as before", skyBack); }
void addNewest(bool loud) {
    if (!loud && g_onlyMirror) return;
    once("newest: begin", rowsBegin);
    if (g_onlyMirror) addMirrors();
    else if (!loud) byDay(), addBodyValues(), dayOver(), addOutfits(), addWeatherClothes(), byDay(), addOtherPerson(), dayOver(), addOpenVehicle(), addOpenWorld(), addInteriorSets();
    else addOfficer(), addSight(), addSightWanted(), addOneStar(), addUniform(), addShot(), addPoliceOver(), addOpenLoud(), addMirrors();  // the mirrors last: they touch how the game draws
    once("newest: end", [] { newestEnd(); rowsEnd(); });
}
#undef VH_IN
}  // namespace vhrt

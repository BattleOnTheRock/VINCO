// Release test, group "studiopics" (2026-12-22): advertising pictures of the five studios, taken in the game with the real camera
// and the real model: vehicle, weapon, character, wardrobe and inspector. Word in VINCO_ReleaseTest.txt: studiopics (showcase
// takes it too). The files are called NNN-showcase-studio-<studio>-<what>.jpg.
// Each scene opens its page, chooses something that looks good by its name in the catalogue, waits until the camera runs, the
// model stands there and the catalogue's pictures are loaded, and takes its picture. What does not stand is left out with SKIP
// and the reason. The group begins no new scene after six and a half minutes.
// studioPicsEnd() gives everything back however the run ends: clothes, body, height, gun, saved builds, what the studios had open,
// lights, sky and clock; showcaseEnd() calls it. The car is the test's own and goes as in every other part of the test.
// Included by release_showcase.inc after release_topics.inc, whose spot in the car park and whose light it uses.
bool g_alsoStudios = false, g_noTopics = false;  // the word studiopics: the studios also without the rest of the showcase; the topics not
constexpr ULONGLONG kStudioMost = 390000;        // no new scene after this
struct StudioPics {
    bool set = false, ok = false, wore = false, risk = false, spawn = false, tall = false, hudOff = false, hidden = false, lights = false;
    bool characterLive = false, inspectorLive = false, inspector3d = false, vehicleLive = false, vehicle3d = false;
    int notes = 0, gunView = 0, gunCam = 0, characterView = 0, wardrobeView = 0, inspectorView = 0, inspectorShow = 0, inspectorSort = 0, inspectorSize = 0, wide = 0;
    uint32_t gun = 0;                                      // the gun the test gave: only this one is taken away again
    std::vector<std::pair<uint32_t, int>> parts;           // parts it fitted on that gun, and how many you had before
    std::vector<wpstudio::Build> builds;                   // your saved builds
    bool ownBuilds = false;                                // they were read: only then the list may be changed for a picture
    std::string scene, note;
    ULONGLONG began = 0;
    int taken = 0, left = 0;
} g_pics;

// ---------------------------------------------------------------------------------------------------- a scene
void picLeft(const std::string& what, const std::string& why) { ++g_pics.left, result(SKIP, "Studio picture: " + what, why); }
void picFail(const std::string& why) {
    if (g_pics.ok) picLeft(g_pics.scene, why);
    g_pics.ok = false;
}
void picTick() {
    g_quiet = true;
}
void picStep(const std::string& say, ULONGLONG most, std::function<bool(ULONGLONG)> fn) {  // nothing any more once the scene failed
    add("studio pictures: " + say, most, [fn](ULONGLONG t) { picTick(); return !g_pics.ok || fn(t); });
}
void picOnce(const std::string& say, std::function<void()> fn) { picStep(say, 1000, [fn](ULONGLONG) { fn(); return true; }); }
void picPause(ULONGLONG ms) { picStep("a moment", ms + 1000, [ms](ULONGLONG t) { return t >= ms; }); }
void picScene(const std::string& name) {
    once("studio pictures: " + name, [name] {
        picTick();
        g_pics.scene = name, g_pics.ok = g_pics.set, g_pics.note.clear();
        const double at = static_cast<double>(clockNow() - g_pics.began) / 1000.0;
        if (clockNow() - g_pics.began > kStudioMost) picFail(fmt("the time for this group is used up after %.0f s", at));
        else line(fmt("studio pictures: scene at %.0f s: ", at) + name);
    });
}
void picAlways(const std::string& say, ULONGLONG most, std::function<bool(ULONGLONG)> fn) {  // giving back: also after a failed scene
    add("studio pictures: " + say, most, [fn](ULONGLONG t) { picTick(); return !g_pics.set || fn(t); });
}
// One picture. SETTLE: the camera glides so long; CHECK: empty, or what is still missing (after four seconds the picture is left out).
void picShot(const std::string& slug, std::function<std::string()> check, ULONGLONG settle = 1200) {
    picStep("picture " + slug, 16000, [slug, check, settle](ULONGLONG t) {
        static ULONGLONG from = 0;
        static int step = 1, shots = 0;
        if (t == 0) from = 0, step = 1;
        if (t < settle) return false;
        if (!from) {
            const std::string missing = check ? check() : std::string();
            if (!missing.empty()) {
                if (t < settle + 4000) return false;
                picLeft(slug, missing);
                return true;
            }
            from = t, shots = g_shotNo;
        }
        if (!snap("showcase-studio-" + slug, t - from, step)) return false;
        if (g_shotNo <= shots) return picLeft(slug, "no picture: the game was not in front"), true;
        ++g_pics.taken;
        result(LOOK, "Studio picture: " + slug, "a picture was taken" + (g_pics.note.empty() ? std::string() : "; " + g_pics.note));
        return true;
    });
}
bool hasWord(const std::string& in, const std::string& wish) { return lowerCopy(in).find(lowerCopy(wish)) != std::string::npos; }
void stand(float away) {  // you, AWAY metres towards the light, on foot, looking to it
    standAt(me(), along(g_topic.at, g_topic.sun, away), g_topic.sun);
    feetDown(me(), g_topic.sun);
    viewAhead();
}

// ---------------------------------------------------------------------------------------------------- 1 weapon
struct PicGun { uint32_t key; const char* name; };
constexpr PicGun kPicGuns[] = {{0x298D4E30u, "Duke 556 Assault Rifle"}, {0x9B877501u, "Vom Feuer VF5"}, {0x5DD5E66Du, "Kozlov KZ-59"}, {kTestPistol, "Klose K17"}};
// After these every other long gun of the list, for a player who owns all four (measured on 2026-12-27).
const std::vector<PicGun>& picGuns() {
    static const std::vector<PicGun> all = [] {
        std::vector<PicGun> list(std::begin(kPicGuns), std::end(kPicGuns));
        using S = vinco::arms::Shelf;
        for (const auto& w : vinco::arms::kWeapons)
            if ((w.shelf == S::assaultRifles || w.shelf == S::smgs || w.shelf == S::tacticalRifles) &&
                std::none_of(list.begin(), list.end(), [&](const PicGun& g) { return g.key == w.item; })) list.push_back({w.item, w.label});
        return list;
    }();
    return all;
}
bool gunShown() { return wpstudio::g_open && wpstudio::g_camOn && wpstudio::g_weapon && !wpstudio::busy() && wpstudio::inHand() == wpstudio::g_weapon; }
std::string gunMissing() {
    return !wpstudio::g_open ? "the studio is not open" : !wpstudio::g_weapon || wpstudio::inHand() != wpstudio::g_weapon ? "no gun in the hand" : wpstudio::busy() ? "a part is still being fitted" : !wpstudio::g_camOn ? "the studio's camera does not run" : "";
}
// A part or finish: one of WISHES first, by a word of its name or its number (#), then any other the gun has a place for; never one that needs another
// part. Until 2026-12-28 the whole English names were looked for: with the game in another language nothing was found, nothing was ever asked of
// the game, and the note said that it had refused. Only on the gun the test gave: your own guns stay as they are.
void gunFit(const char* say, wpstudio::Tab tab, std::vector<const char*> wishes) {
    picStep(say, 26000, [say, tab, wishes](ULONGLONG t) {
        struct Try { uint32_t slot, item; std::string name; size_t rank; };
        static std::vector<Try> tries;
        static size_t at = 0;
        static uint32_t item = 0;
        static ULONGLONG asked = 0;
        static std::string why;
        if (t == 0) {
            at = 0, item = 0, asked = 0, why.clear(), tries.clear();
            size_t order = 0;
            for (const auto& s : wpstudio::g_game)
                if (s.tab == tab)
                    for (const auto& g : s.groups)
                        for (const auto& e : g.entries) {
                            if (!e.item || e.needs || e.standard || e.item == g.on) continue;
                            const auto wish = std::find_if(wishes.begin(), wishes.end(), [&](const char* w) { return w[0] == '#' ? e.item == std::strtoul(w + 1, nullptr, 16) : hasWord(e.name, w); });
                            tries.push_back({g.slot, e.item, e.name, wish != wishes.end() ? static_cast<size_t>(wish - wishes.begin()) : wishes.size() + ++order});
                        }
            std::stable_sort(tries.begin(), tries.end(), [](const Try& a, const Try& b) { return a.rank < b.rank; });
            line(fmt("studio pictures: %s: %zu parts to choose from", say, tries.size()) + (tries.empty() ? std::string() : ", first " + tries.front().name));
            if (tries.size() > 3) tries.resize(3);
        }
        const auto choose = [](const Try& wanted) {  // its tile is the chosen one; false: it is not on the shelf now
            for (size_t s = 0; s < wpstudio::g_game.size(); ++s)
                for (size_t k = 0; k < wpstudio::g_game[s].groups.size(); ++k) {
                    if (wpstudio::g_game[s].groups[k].slot != wanted.slot) continue;
                    for (int i = 0; i < wpstudio::tiles(wpstudio::g_game[s].groups[k]); ++i)
                        if (const wpstudio::Entry* e = wpstudio::entryAt(wpstudio::g_game[s].groups[k], i); e && e->item == wanted.item) {
                            wpstudio::setTab(static_cast<int>(s)), wpstudio::setGroup(static_cast<int>(k)), wpstudio::g_sel = i;
                            return true;
                        }
                }
            return false;
        };
        const std::string name = std::string("Studio pictures: a part goes on the gun: ") + say;
        if (tries.empty()) return g_pics.note = std::string(say) + ": the gun has no other part for it", result(SKIP, name, "the game's list has none for this gun that goes on alone"), true;
        if (item) {
            if ((wpstudio::busy() || wpstudio::inHand() != wpstudio::g_weapon) && t < asked + 9000) return false;
            bool on = false;
            for (const auto& s : wpstudio::g_game) for (const auto& g : s.groups) on |= g.slot == tries[at].slot && g.on == item;
            if (!on && t < asked + 1200) return false;
            if (!on) why += (why.empty() ? "" : "; ") + tries[at].name + ": " + wpstudio::g_status;
            item = 0;
            if (!on && ++at < tries.size() && t < 15000) return false;
            const std::string last = tries[std::min(at, tries.size() - 1)].name;
            result(on ? PASS : FAIL, name, on ? last + " is on" + (why.empty() ? std::string() : ", after " + why) : why);
            g_pics.note = std::string(say) + (on ? ": " + last + " is on the gun" : ": the game took none of " + std::to_string(at) + " (log)");
            if (!on) choose(tries.front()), wpstudio::g_status = wpstudio::kHint;
            return true;
        }
        if (host::gameIsSaving() && t < 9000) return false;  // the gun was given a moment ago, and the workshop asks for nothing while the game saves
        const bool there = choose(tries[at]);
        if (!g_pics.gun || g_pics.gun != wpstudio::g_weapon || !wpstudio::g_gunOk) return g_pics.note = std::string(say) + ": shown, not fitted, the gun is your own or cannot be read", true;
        item = tries[at].item, asked = t;
        g_pics.parts.push_back({item, wardrobeCount(item)});
        if (there) wpstudio::fitTile(wpstudio::g_sel);
        if (!wpstudio::g_ask.empty()) wpstudio::askYes();
        return false;
    });
}
void gunCam(int view) { picOnce("the camera", [view] { wpstudio::setCamView(view); }); }
void gunBack() {  // the parts off, the gun gone, only what the test gave
    if (!g_pics.gun) return;
    const uint32_t gun = g_pics.gun;
    g_pics.gun = 0;
    if (!me().valid()) return;
    bareHands();
    if (!playerHasWeapon(me(), gun)) return;
    line("studio pictures: the gun goes: " + bagTake(gun, 1));
    for (const auto& p : g_pics.parts) if (p.second >= 0 && wardrobeCount(p.first) > p.second) line("studio pictures: its part goes: " + bagTake(p.first, 1));
    g_pics.parts.clear();
}
bool haveGun(const PicGun& g) {  // you carry it, or it is given; false: neither
    const int count = wardrobeCount(g.key);
    bool has = playerHasWeapon(me(), g.key);
    const bool given = !has && count <= 0 && giveWeaponTo(me(), g.key);
    if (given) g_pics.gun = g.key, has = true;
    line(std::string("studio pictures: ") + g.name + fmt(": %d in the inventory, ", count) + (given ? "given for the pictures, it is taken away again" : has ? "you carry it" : count > 0 ? "yours, but not with you" : "the game refused it"));
    return has;
}
// The same four views with a long gun, which is held with two hands. Given for this and taken away again; the pistol comes back into the hand.
void addRifleViews() {
    add("weapon workshop: a rifle in the hand", 24000, [](ULONGLONG t) {
        static size_t at = 0;
        static ULONGLONG since = 0, drawn = 0;
        if (t == 0) at = 0, since = 0, drawn = 0, setMenuOpen(false);
        const auto& guns = picGuns();  // one you do not own: what lies in your stash is not touched, and is not taken away afterwards
        while (at < guns.size() && guns[at].key == kTestPistol) ++at;
        if (at >= guns.size()) return line("weapon workshop: none of the rifles came into the hand"), true;
        const PicGun& g = guns[at];
        if (!since) {
            if (!haveGun(g)) return ++at, false;
            since = t + 1, drawn = 0;
            return false;
        }
        const ULONGLONG on = t - since;
        if (on > 400 && wpstudio::inHand() == g.key) return true;
        if (on >= drawn) drawn = on + 1300, WEAPON::SET_CURRENT_PED_WEAPON(me(), g.key, TRUE, 0, FALSE, FALSE, 0);
        if (on > 4500) gunBack(), since = 0, ++at;
        return false;
    });
    static uint32_t gun = 0;  // 0: there is none
    once("weapon workshop: the rifle", [] {
        gun = wpstudio::inHand();
        if (std::none_of(picGuns().begin(), picGuns().end(), [](const PicGun& g) { return g.key != kTestPistol && g.key == gun; })) gun = 0;
        if (!gun) return result(SKIP, "Weapon workshop: rifle", "no rifle came into the hand");
        setMenuOpen(true);
        wpstudio::open();
        wpstudio::g_view = wpstudio::LIVE;
        wpstudio::setCamView(wpstudio::V_LEFT);
    });
    add("weapon workshop: camera", 6000, [](ULONGLONG t) { return !gun || (wpstudio::g_camOn && wpstudio::g_weapon == gun) || t > 5000; });
    for (int v : {static_cast<int>(wpstudio::V_LEFT), static_cast<int>(wpstudio::V_RIGHT), static_cast<int>(wpstudio::V_MUZZLE), static_cast<int>(wpstudio::V_SIGHTS)}) {
        once("weapon workshop: next view", [v] { if (gun) wpstudio::setCamView(v); });
        wait(1300);
        addGunInView("rifle", v, [] { return gun != 0; });
        shot("weapon-view-rifle-" + std::to_string(v), [] { return gun != 0; });
    }
    once("weapon workshop: the rifle goes", [] { closeStudios(), gunBack(), testPistol(); });
    wait(1200);
}
void picGun() {
    picStep("a gun of the test's own", 30000, [](ULONGLONG t) {
        static size_t at = 0;
        static ULONGLONG since = 0, drawn = 0;
        if (t == 0) {
            at = 0, since = 0, drawn = 0;
            setMenuOpen(false);
            standAt(me(), g_topic.at, g_topic.sun - 1.5707963f);  // the gun's left side to the light
            viewAhead();
        }
        if (at >= picGuns().size()) return picFail("the game drew none of the guns that were tried, see the log"), true;
        const PicGun& g = picGuns()[at];
        if (!since) {  // one gun after the other until the game draws one
            since = t + 1, drawn = 0;
            if (!haveGun(g)) since = 0, ++at;
            return false;  // SINCE lies a millisecond ahead: until 2026-12-22 the time since then was counted right away and came out as endless
        }
        const ULONGLONG on = t - since;
        if (on > 400 && wpstudio::inHand() == g.key) return true;
        if (on >= drawn) drawn = on + 1300, WEAPON::SET_CURRENT_PED_WEAPON(me(), g.key, TRUE, 0, FALSE, FALSE, 0);
        if (on > 4500) line(fmt("studio pictures: it did not come into the hand, there is %08X", wpstudio::inHand())), gunBack(), since = 0, ++at;
        return false;
    });
}
void picGunAway();
void picWeapon() {
    picScene("weapon");
    picGun();
    picOnce("weapon studio", [] {
        setMenuOpen(true);
        wpstudio::open();
        g_pics.ownBuilds = wpstudio::g_buildsFile.known(), g_pics.builds = wpstudio::g_builds, g_pics.risk = wpstudio::g_riskKnown;
        wpstudio::g_way = wpstudio::GAME, wpstudio::g_view = wpstudio::LIVE;
        wpstudio::setCamView(wpstudio::V_LEFT);
    });
    picStep("the gun is read", 6000, [](ULONGLONG t) { return t > 1200 && (gunShown() || t > 5000); });
    picShot("weapon-rest", gunMissing);
    picShot("weapon-whole", gunMissing, 1800);
    gunFit("optic", wpstudio::T_OPTIC, {"Brighthour", "Flexor"});
    picShot("weapon-part", gunMissing, 2000);
    gunCam(wpstudio::V_SIGHTS);
    picShot("weapon-part-close", gunMissing, 1500);
    gunFit("muzzle", wpstudio::T_MUZZLE, {"Aftermath", "Deever"});
    // Dragon Skin and Electric Cheetah
    gunFit("finish", wpstudio::T_FINISH, {"#3978368D", "#EF91C010"});
    gunCam(wpstudio::V_LEFT);
    picShot("weapon-finish", gunMissing, 2000);
    gunCam(wpstudio::V_RIGHT);
    picShot("weapon-finish-right", gunMissing, 1500);
    picOnce("saved builds", [] {  // examples beside your own ones, in memory only: the file is not written
        wpstudio::setCamView(wpstudio::V_LEFT);
        std::vector<std::pair<uint32_t, uint32_t>> now;
        for (const auto& s : wpstudio::g_game) for (const auto& g : s.groups) now.push_back({g.slot, g.on});
        if (now.empty() || !g_pics.ownBuilds) return;
        auto& all = wpstudio::g_builds;
        all.erase(std::remove_if(all.begin(), all.end(), [](const wpstudio::Build& b) { return b.weapon == wpstudio::g_weapon; }), all.end());
        const char* const names[] = {"Show piece", "Quiet", "Long range"};
        for (int i = 0; i < 3; ++i) {
            wpstudio::Build b;
            b.weapon = wpstudio::g_weapon, b.place = i + 1, b.name = names[i], b.parts = now;
            if (i) for (auto& p : b.parts) p.second = 0;  // another state than now: only the first one is on
            all.push_back(std::move(b));
        }
        for (size_t s = 0; s < wpstudio::g_game.size(); ++s) if (wpstudio::g_game[s].tab == wpstudio::T_MUZZLE) wpstudio::setTab(static_cast<int>(s));
    });
    picShot("weapon-builds", gunMissing, 1200);
    picGunAway();
}
void picGunAway() {
    picAlways("the gun as it was", 14000, [](ULONGLONG t) {
        if (t == 0) {
            if (g_pics.gun && wpstudio::g_open && wpstudio::g_weapon == g_pics.gun && wpstudio::changeCount()) wpstudio::undoAll();
        }
        return t > 600 && (!wpstudio::busy() || t > 12000);
    });
    picAlways("the gun goes", 6000, [](ULONGLONG t) {
        static uint32_t gun = 0;
        if (t == 0) {
            gun = g_pics.gun;
            if (g_pics.ownBuilds) wpstudio::g_builds = g_pics.builds;
            closeStudios();
            setMenuOpen(false);
            gunBack();
            bareHands();
        }
        if (t < 800) return false;
        if (gun && playerHasWeapon(me(), gun)) {
            if (t < 5000) return false;
            result(LOOK, "Studio pictures: the gun is gone", "it is still in your inventory; it was not there before and may be dropped. No proven way is known to take a gun out again that you carry");
        } else if (gun) result(PASS, "Studio pictures: the gun is gone", "given for the pictures and taken away again");
        return true;
    });
}

// ---------------------------------------------------------------------------------------------------- 2 character
std::string characterMissing() {
    if (!cstudio::isOpen()) return "the studio is not open";
    if (const char* why = cstudio::camBlocked()) return why;
    return cstudio::g_camOn ? "" : "the studio's camera does not run";
}
void picCharacter() {
    picScene("character");
    picOnce("character studio", [] {
        if (transformed()) return picFail("you play somebody else at the moment");
        bareHands();
        stand(0.f);
        setMenuOpen(true);
        cstudio::open(cstudio::T_BODY);
        cstudio::g_live = true;
        cstudio::setView(cstudio::V_WHOLE);
        for (int i = 0; i < cstudio::kBodyRows; ++i) g_bodyWas[i] = cstudio::body(i);
        g_show.body = true;
    });
    picShot("character-whole", characterMissing, 2500);
    picOnce("body values", [] { cstudio::setBody(0, 1), cstudio::setBody(2, 5), cstudio::setBody(6, 5), cstudio::setBody(1, 5), cstudio::g_row = 1; });
    picShot("character-body", characterMissing, 2200);
    picOnce("close to the arms", [] { cstudio::g_row = 6, cstudio::setView(cstudio::V_FOLLOW); });
    picShot("character-close", characterMissing, 1500);
    picOnce("the height", [] { showBody(); cstudio::setTab(cstudio::T_MEASURE), cstudio::setView(cstudio::V_WHOLE); });
    picShot("character-height-own", characterMissing, 1800);
    picOnce("taller", [] { g_pics.tall = true, cstudio::setHeight(vhheight::kOwn + 8); });
    picShot("character-height-tall", [] { return !characterMissing().empty() ? characterMissing() : vhheight::g_pick == vhheight::kOwn ? "the height cannot be changed right now" : ""; }, 2200);
    picAlways("your own body", 3000, [](ULONGLONG t) {
        if (t == 0) {
            showBody();
            if (g_pics.tall) g_pics.tall = false, cstudio::setHeightOwn();
        }
        return t > 900;
    });
}

// ---------------------------------------------------------------------------------------------------- 3 wardrobe
bool tilesLoaded() {  // the pictures of the twelve pieces on screen
    for (int i = wstudio::g_first * wstudio::kCols, n = 0; n < wstudio::kCols * wstudio::kRowsShown && static_cast<size_t>(i) < wstudio::g_items.size(); ++i, ++n) {
        vhthumbs::TileRef ref;
        const uint32_t item = g_clothes[static_cast<size_t>(wstudio::g_items[static_cast<size_t>(i)])].hash;
        if (g_thumbIndex.Find("clothing", "native_hash32", clothHash(item), ref) &&
            g_thumbPages.Acquire(thumbPageFile("clothing", ref.page)) < 0) return false;
    }
    return true;
}
std::string wardrobeMissing() {
    if (const std::string why = characterMissing(); !why.empty()) return why;
    return wstudio::g_items.empty() ? "the catalogue is empty" : vhuni::g_job.kind || wstudio::g_pending.kind ? "a piece is still loading" : !tilesLoaded() ? "the catalogue's pictures are not loaded" : "";
}
bool hasPicture(size_t i) {
    vhthumbs::TileRef ref;
    return i < wstudio::g_items.size() && g_thumbIndex.Find("clothing", "native_hash32", clothHash(g_clothes[static_cast<size_t>(wstudio::g_items[i])].hash), ref);
}
int rowsPictured(int item) {  // the first of four rows with that piece in which every tile has a picture; -1: none
    const int row = item / wstudio::kCols, last = std::max(0, (static_cast<int>(wstudio::g_items.size()) + wstudio::kCols - 1) / wstudio::kCols - wstudio::kRowsShown);
    for (int first = std::min(row, last); first >= 0 && first > row - wstudio::kRowsShown; --first) {
        bool all = true;
        for (int i = first * wstudio::kCols; all && i < (first + wstudio::kRowsShown) * wstudio::kCols && i < static_cast<int>(wstudio::g_items.size()); ++i) all = hasPicture(static_cast<size_t>(i));
        if (all) return first;
    }
    return -1;
}
// Opens a list and chooses the first of WISHES in it that has a picture (of its colours the one whose neighbours have one too), else
// the first piece with one.
bool choosePiece(int place, const char* cat, const std::vector<const char*>& wishes) {
    if (!wstudio::searchText().empty()) { std::lock_guard<std::mutex> lock(wstudio::g_searchLock); wstudio::g_searchText.clear(), ++wstudio::g_searchRev; }
    wstudio::setPlace(place);
    wstudio::ensureBuilt();
    for (size_t i = 0; i < wstudio::g_cats.size(); ++i) if (wstudio::g_cats[i].name == cat) wstudio::setCat(static_cast<int>(i));
    wstudio::ensureBuilt();
    int best = -1, rank = 1000000;
    for (size_t i = 0; i < wstudio::g_items.size(); ++i) {
        if (!hasPicture(i)) continue;
        const ClothingItem& c = g_clothes[static_cast<size_t>(wstudio::g_items[i])];
        const auto wish = std::find_if(wishes.begin(), wishes.end(), [&](const char* w) { return c.base == w; });
        const int r = static_cast<int>(wish - wishes.begin()) * 2 + (rowsPictured(static_cast<int>(i)) < 0);
        if (r < rank) rank = r, best = static_cast<int>(i);
    }
    if (best < 0) return false;
    wstudio::g_sel = best;
    wstudio::showSelection();
    if (const int first = rowsPictured(best); first >= 0) wstudio::g_first = first;
    return true;
}
void wearPiece(const std::string& what, int place, const char* cat, std::vector<const char*> wishes) {
    picStep("trying on: " + what, 14000, [=](ULONGLONG t) {
        static uint32_t item = 0;
        static ULONGLONG from = 0;
        if (t == 0) from = 0, item = 0;
        if (!from) {
            if (vhuni::g_job.kind || wstudio::g_pending.kind) return t > 6000;
            if (!choosePiece(place, cat, wishes)) return g_pics.note = "no " + what + " in the catalogue for you", true;
            item = g_clothes[static_cast<size_t>(wstudio::g_items[static_cast<size_t>(wstudio::g_sel)])].hash;
            from = t + 1;
            if (!wstudio::isOn(item)) g_pics.wore = true, wstudio::tryOn(wstudio::g_sel);  // a second time would take it off
            return false;
        }
        if (t - from < 1600 || vhuni::g_job.kind || wstudio::g_pending.kind) return t > 13000;
        if (!wstudio::isOn(item) && t - from < 4000) return false;
        g_pics.note = wstudio::isOn(item) ? "" : what + ": not on, " + wstudio::g_status;
        return true;
    });
}
void picWardrobe() {
    picScene("wardrobe");
    picOnce("wardrobe studio", [] {
        if (transformed()) return picFail("you play somebody else at the moment");
        if (!cstudio::isOpen()) {
            stand(0.f);
            setMenuOpen(true);
            cstudio::open(cstudio::T_BODY);
            cstudio::g_live = true;
        }
        cstudio::setTab(cstudio::T_WARDROBE);
        wstudio::g_turn = 0.f;
        wstudio::setView(wstudio::V_WHOLE);
        wstudio::refreshWorn();
        g_wornBefore = wstudio::g_on;
    });
    picPause(2500);  // what you wear is read once a second
    picOnce("the catalogue", [] {
        g_wornBefore = wstudio::g_on;
        choosePiece(2, "T-shirts & tops", {"Vice City T-Shirt", "Leonida T-Shirt"});
    });
    picShot("wardrobe-catalogue", wardrobeMissing, 1800);
    wearPiece("jacket", 3, "Jackets", {"Racing Patches Jacket", "Classic Biker Jacket", "Leather Racer Jacket", "Liberty City Swingers Jacket", "Eris Basics Bomber Jacket"});
    picOnce("the camera", [] { wstudio::setView(wstudio::V_FOLLOW); });
    picShot("wardrobe-jacket", wardrobeMissing, 1600);
    wearPiece("glasses", 1, "Glasses", {"Classic Aviators", "Pilot Aviators", "Flat Top Aviators", "Donnie's Aviators", "Cat Eye Shades"});
    picShot("wardrobe-glasses", wardrobeMissing, 1600);
    wearPiece("cap", 0, "Hats & caps", {"Vice City Cap", "Leonida Mermaid Cap", "Baseball Cap", "Cowboy Hat"});
    picShot("wardrobe-cap", wardrobeMissing, 1600);
    wearPiece("trousers", 4, "Pants", {"Straight Jeans", "Slim Jeans", "Baggy Jeans", "Baggy Cargos"});
    wearPiece("shoes", 5, "Shoes", {"Eris Rook 1 High", "Eris Rook 1 Low", "Aged Eris Rook 1 High"});
    picOnce("the camera", [] { wstudio::setView(wstudio::V_WHOLE); });
    picShot("wardrobe-outfit", wardrobeMissing, 1600);
    picOnce("from the side", [] { wstudio::g_turn = 35.f; });
    picShot("wardrobe-outfit-side", wardrobeMissing, 1000);
    picOnce("the low sun", [] { wstudio::g_turn = 0.f, showSky(18, 0, 1); });  // a second light to choose from
    picShot("wardrobe-outfit-evening", wardrobeMissing, 3000);
    picAlways("your own clothes again", 26000, [](ULONGLONG t) {
        static int tries = 0;
        static ULONGLONG at = 0;
        if (t == 0) tries = 0, at = 0, wstudio::g_turn = 0.f;
        if (!g_pics.wore) return true;
        if (vhuni::g_job.kind || t < at) return false;
        if (t > 400 && !tries) return ++tries, at = t + 2500, wstudio::backToOwn(), false;
        if (!tries) return false;
        if (wornDiffer() > 0.5 && tries < 2) return ++tries, at = t + 3000, vhuni::ownLook(), false;
        g_pics.wore = false;
        const double differ = wornDiffer();
        if (!std::isfinite(differ)) return result(SKIP, "Studio pictures: your own clothes are back", "what you wear cannot be read; BACK TO OWN LOOK was used"), true;
        const int off = static_cast<int>(differ);
        result(off ? LOOK : PASS, "Studio pictures: your own clothes are back", off ? fmt("%d pieces differ from before", off) : std::string("every piece as before"));
        return true;
    });
    picAlways("closing", 2000, [](ULONGLONG t) {
        if (t == 0) closeStudios(), setMenuOpen(false), showSky(16, 40, 1);
        return t > 600;
    });
}

// ---------------------------------------------------------------------------------------------------- 4 inspector
bool wallLoaded() {  // the atlas pages of the pictures on screen: each was drawn at least once
    return std::all_of(istudio::g_pages.begin(), istudio::g_pages.end(), [](const auto& p) { return p.second.frame != 0; });
}
std::string inspectorMissing() {
    if (!istudio::g_open) return "the studio is not open";
    if (!istudio::selected()) return "nothing of that name in the library";
    if (!wallLoaded()) return "the catalogue's pictures are not loaded";
    if (!istudio::g_live) return "";
    return !istudio::g_camOn ? "the studio's camera does not run" : !istudio::g_ent.valid() || !ENTITY::DOES_ENTITY_EXIST(istudio::g_ent) || istudio::g_entKey != istudio::selKey() ? "the game did not make the model: " + istudio::g_status : "";
}
bool drawn3d() { return istudio::g_3d && istudio::state3d() == 3 && vs3d::state() == 2; }
std::string why3d() {  // the picture is not there: which of the four reasons
    if (drawn3d()) return "";
    const int s = istudio::state3d();
    const std::string say = !istudio::g_3d ? "the 3D view went off by itself" : s == 1 ? "there is no 3D: no setting is missing" : s == 2 ? "this model is not in the index of the 3D module" :
                            vs3d::state() == -1 ? "the model could not be read from the game files" : vs3d::state() == 1 ? "the 3D view was still being made" : "the 3D view was never asked for";
    return s == 2 || vs3d::why().empty() ? say : say + ": " + vs3d::why();  // 2: what the module says is about another model
}
// Two seconds of turning, as with the mouse: the picture has to follow while it turns, not only when it rests.
void picTurning(const std::string& what) {
    picStep("turning the 3D model", 4000, [what](ULONGLONG t) {
        static unsigned before = 0;
        static float from = 0.f;
        const std::string title = "Studio pictures: the 3D model follows, " + what;
        if (t == 0) before = vs3d::pictures(), from = istudio::g_orbit.yaw;
        if (!drawn3d() && vs3d::state() != 1) return result(SKIP, title, why3d()), true;
        istudio::g_orbit.yaw = std::fmod(from + static_cast<float>(t) * 0.06f, 360.f), istudio::g_orbit.movedAt = GetTickCount64();
        if (t < 2000) return false;
        const int came = static_cast<int>(vs3d::pictures() - before);
        result(came >= 20 ? PASS : came >= 5 ? LOOK : FAIL, title, fmt("%d new pictures in two seconds of turning, ", came) + vs3d::costText());
        return true;
    });
}
void inspect(int kind, bool live, bool in3d, int view, std::vector<const char*> wishes) {  // a model by its file name, else the first one with a picture
    picOnce(std::string("inspector: ") + istudio::kKindName[kind], [=] {
        setMenuOpen(true);
        if (!vstudio::g_open) vstudio::open();
        vstudio::goTo(2);
        istudio::g_live = false;
        istudio::searchClear();
        istudio::open(kind);
        istudio::g_view = view, istudio::g_size = 1, istudio::g_sort = istudio::S_PICTURES, istudio::g_show = istudio::F_PICTURE, istudio::g_3d = in3d;
        istudio::ensureBuilt();
        for (const char* wish : wishes) {
            int at = -1;
            for (size_t i = 0; i < istudio::g_items.size() && at < 0; ++i) if (hasWord(istudio::g_cells[static_cast<size_t>(istudio::g_items[i])].find, istudio::words(wish))) at = static_cast<int>(i);
            if (at < 0) continue;
            istudio::select(at);
            break;
        }
        istudio::g_turn = 0.f;
        istudio::g_live = live;
        const istudio::Cell* c = istudio::selected();
        line(std::string("studio pictures: inspector shows ") + (c ? c->title : std::string("nothing")));
    });
    if (live) picStep("the model", 16000, [](ULONGLONG t) { return t > 15000 || (t > 1500 && (inspectorMissing().empty() || istudio::g_failedKey)); });
}
void inspectorOff() {
    picAlways("the model goes", 2500, [](ULONGLONG t) {
        if (t == 0) istudio::g_live = false;
        return t > 500;
    });
}
void picInspector() {
    picScene("inspector");
    picOnce("where the models stand", [] {  // six metres before you, the camera between you and them
        g_allowLibrarySpawn = true;
        if (!g_topic.open && !rehearsal()) return picFail("no free place in the open was found (log)");
        standAt(me(), along(g_topic.at, g_topic.sun, 3.f), g_topic.sun + 3.1415927f);
        viewAhead();
    });
    inspect(istudio::PEOPLE, true, false, istudio::V_LIST, {"s_m_x_aa_photographer", "s_f_x_aa_coastguard", "s_m_x_aa_landscaper", "a_f_y_aa_streetwear"});
    picShot("inspector-person", inspectorMissing, 1500);
    picOnce("close", [] { istudio::frameWhole(true), istudio::g_turn = 18.f; });
    picShot("inspector-person-close", inspectorMissing, 900);
    inspectorOff();
    inspect(istudio::ANIMALS, true, false, istudio::V_LIST, {"dog_shepherdgerman", "dog_retrieverlabrador", "fox_redamerican"});
    picOnce("from the side", [] { istudio::g_turn = 38.f; });
    picShot("inspector-animal", inspectorMissing, 1500);
    inspectorOff();
    inspect(istudio::PROPS, true, false, istudio::V_LIST, {"pool_table", "vending_soda", "gym_treadmill"});
    picOnce("a little from the side", [] { istudio::g_turn = 25.f; });
    picShot("inspector-prop", inspectorMissing, 1500);
    inspectorOff();
    // vehicles and weapons: the model out of the game files, turned (VincoStudio.dll); without it the picture of the catalogue
    static constexpr struct { int kind; const char* slug; float yaw; } kTurned[] = {{istudio::VEHICLES, "inspector-vehicle-3d", 215.f}, {istudio::WEAPONS, "inspector-weapon-3d", 250.f}};
    for (const auto& k : kTurned) {
        inspect(k.kind, false, true, istudio::V_LIST, k.kind == istudio::VEHICLES ? std::vector<const char*>{"cheetah2", "infernus2", "banshee", "coquette4"} : std::vector<const char*>{"Duke 556", "VF5", "KZ-59"});
        picOnce("turned", [yaw = k.yaw] { istudio::g_orbit.yaw = yaw, istudio::g_orbit.elevation = 12.f, istudio::g_orbit.zoom = 1.45f, istudio::g_orbit.movedAt = GetTickCount64(); });
        picStep("the 3D model", 13000, [](ULONGLONG t) { return t > 12000 || (t > 1500 && (drawn3d() || vs3d::state() == -1)); });
        picOnce("the 3D model", [] { line(fmt("studio pictures: 3D: found %d, picture %d, ", istudio::state3d(), vs3d::state()) + vs3d::costText() + (vs3d::why().empty() ? "" : ", " + vs3d::why())); });
        picShot(k.slug, [] { return !inspectorMissing().empty() ? inspectorMissing() : why3d(); }, 900);
        picTurning(istudio::kKindName[k.kind]);
    }
    inspect(istudio::VEHICLES, false, false, istudio::V_WALL, {"cheetah2", "infernus2"});
    picShot("inspector-catalogue-vehicles", inspectorMissing, 2500);
    inspect(istudio::ANIMALS, false, false, istudio::V_WALL, {"alligator", "dog_shepherdgerman"});
    picShot("inspector-catalogue-animals", inspectorMissing, 2500);
    picAlways("closing", 2500, [](ULONGLONG t) {
        if (t == 0) istudio::g_live = false;
        if (t < 500) return false;
        if (vstudio::g_open) closeStudios(), setMenuOpen(false);
        return t > 1100;
    });
}

// ---------------------------------------------------------------------------------------------------- 5 vehicle
std::string carMissing() {
    return !vstudio::g_open ? "the studio is not open" : !myVehicle().valid() ? "no car" : vstudio::g_try.active || vstudio::g_check.active ? "a part is still being fitted" : !vstudio::g_camOn ? "the studio's camera does not run" : carLies(myVehicle()).empty() ? "" : "the car: " + carLies(myVehicle());
}
// A part of the open group by name: first WISHES, then what the model's own kits have. LISTS: the names of the lists. The test
// says whether a part really went on, by the car's own list of parts; when none does the page is shown all the same.
struct CarWish { int cat; std::string name; uint32_t item; int rank; };
void carFit(const char* what, int group, std::vector<const char*> lists, std::vector<const char*> wishes) {
    picStep(std::string("on the car: ") + what, 16000, [=](ULONGLONG t) {
        static std::vector<CarWish> tries;
        static std::vector<uint32_t> before;
        static size_t at = 0, had = 0;
        static ULONGLONG from = 0;
        const Vehicle v = myVehicle();
        if (!v.valid()) return picFail("no car"), true;
        if (t == 0) {
            tries.clear(), at = 0, from = 0;
            vstudio::setGroup(group);
            int seen = 0;
            for (const int cat : vstudio::g_cats) {
                const WsCategory& c = g_wsCategories[static_cast<size_t>(cat)];
                if (std::none_of(lists.begin(), lists.end(), [&](const char* l) { return c.label == l; })) continue;
                for (size_t i = c.first; i < c.first + c.count; ++i) {
                    const auto& p = g_wsVehicleParts[i];
                    const auto wish = std::find_if(wishes.begin(), wishes.end(), [&](const char* w) { return p.name == w; });
                    ++seen;
                    unsigned rgb = 0;  // paints: the strongest colour first, it shows best
                    if (wish == wishes.end() && sscanf(p.swatch.c_str(), "#%6X", &rgb) == 1) {
                        const int r = rgb >> 16 & 0xFF, g = rgb >> 8 & 0xFF, b = rgb & 0xFF;
                        tries.push_back({cat, p.name, p.item, static_cast<int>(wishes.size()) * 100 + 255 - (std::max({r, g, b}) - std::min({r, g, b}))});
                        continue;
                    }
                    if (wish == wishes.end() && (i - c.first > 12 || hasWord(p.name, "remove") || hasWord(p.name, "restore") || hasWord(p.name, "stock"))) continue;
                    tries.push_back({cat, p.name, p.item, static_cast<int>(wish - wishes.begin()) * 100 + static_cast<int>(wish == wishes.end() ? i - c.first : 0)});
                }
            }
            std::stable_sort(tries.begin(), tries.end(), [](const CarWish& a, const CarWish& b) { return a.rank < b.rank; });
            wsPartsOf(v, &before), had = before.size();
            line(fmt("studio pictures: %s: %d parts in the lists, %zu to try, %zu on the car", what, seen, tries.size(), had));
        }
        const auto show = [&](const CarWish& w) {  // the tile of this part, with the one version that is meant
            for (size_t i = 0; i < vstudio::g_cats.size(); ++i) if (vstudio::g_cats[i] == w.cat) vstudio::setList(static_cast<int>(i));
            vstudio::g_builtCat = -1;
            vstudio::buildNames();
            for (size_t i = 0; i < vstudio::g_names.size(); ++i)
                if (vstudio::g_names[i].name == w.name) return vstudio::g_partSel = static_cast<int>(i), vstudio::g_names[i].items = {w.item}, true;
            return false;
        };
        const std::string row = std::string("Vehicle studio: a part goes on: ") + what;
        if (from) {
            if (vstudio::g_try.active || vstudio::g_check.active || t < from + 1000) return false;
            const CarWish& w = tries[at - 1];
            std::vector<uint32_t> now;
            wsPartsOf(v, &now);
            const bool on = wsWentOn(v, w.item, wsSlotOf(w.item), before) == 1;
            line(fmt("studio pictures: %s (%08X): %s, parts %zu -> %zu", w.name.c_str(), w.item, on ? "on the car" : "not on it", before.size(), now.size()));
            if (const std::string fell = wsWhatFell(v, w.item, before); on && !fell.empty()) return result(FAIL, row, w.name + " took off " + fell), vstudio::undoAll(), g_pics.note = "a part threw others off", true;
            if (on) return result(PASS, row, w.name + fmt(", try %zu", at)), g_pics.note = w.name + " is on the car", true;
            from = 0;
        }
        if (at < tries.size() && at < 6 && t < 13000) {
            const CarWish w = tries[at++];
            if (!show(w) || vstudio::isFitted(vstudio::g_names[static_cast<size_t>(vstudio::g_partSel)])) return false;
            wsPartsOf(v, &before);
            vstudio::fitName(vstudio::g_partSel);
            from = t + 1;
            return false;
        }
        result(tries.empty() || !had ? SKIP : FAIL, row, tries.empty() ? "the lists have none for this car" : !had ? "the parts of the car cannot be read" : fmt("the game put none of %zu parts on the car", std::min<size_t>(at, tries.size())));
        vstudio::g_refused.clear();
        if (vstudio::g_visit.empty()) vstudio::say(vstudio::kIdle);
        if (!tries.empty()) show(tries.front());
        else vstudio::buildNames();
        g_pics.note = std::string(what) + ": nothing went on; the page is shown";
        return true;
    });
}
void carPage(int group, const char* list, const char* part) {  // a page without fitting anything: the list and the tile by name
    vstudio::setGroup(group);
    for (size_t i = 0; i < vstudio::g_cats.size(); ++i)
        if (g_wsCategories[static_cast<size_t>(vstudio::g_cats[i])].label == list) { vstudio::setList(static_cast<int>(i)); break; }
    vstudio::buildNames();
    for (size_t i = 0; i < vstudio::g_names.size(); ++i) if (vstudio::g_names[i].name == part) { vstudio::g_partSel = static_cast<int>(i); break; }
    if (!vstudio::g_isBefore) vstudio::say(vstudio::kIdle);
}
void carView(int view) { picOnce("the camera", [view] { vstudio::setView(view, true); }); }
void carLights(bool on) {
    if (on == g_pics.lights) return;
    g_pics.lights = on;
    press(on ? "This vehicle" VH_IN "Lights" VH_IN "ON" : "This vehicle" VH_IN "Lights" VH_IN "NORMAL");
}
void picCarLists() {
    picStep("the parts are sorted", 45000, [](ULONGLONG t) {  // the game is asked once for the place of each of its parts
        const bool ready = !g_wsParts.empty() && g_wsSorted >= g_wsParts.size() && !g_wsCategories.empty() && g_wsListsFor == wsModelId(myVehicle());
        if (!ready && t < 44000) return false;
        line(fmt("studio pictures: %zu of %zu parts sorted after %.1f s, %zu lists for ", g_wsSorted, g_wsParts.size(), static_cast<double>(t) / 1000.0, g_wsCategories.size()) + g_wsListsFor);
        result(ready ? PASS : FAIL, "Vehicle studio: lists of parts", fmt("%zu lists, %zu parts for this car", g_wsCategories.size(), g_wsVehicleParts.size()));
        return true;
    });
}
void picCarAsItWas() {
    picAlways("the car as it was", 6000, [](ULONGLONG t) {
        if (t == 0) {
            carLights(false);
            vstudio::g_toggleBefore = false;
            showSky(16, 40, 1);
        }
        if (t < 900) return false;
        if (vstudio::g_open) {
            if (vstudio::g_try.active || vstudio::g_check.active || vstudio::g_isBefore) return t > 5000;
            if (!vstudio::g_visit.empty()) vstudio::undoAll();
            closeStudios();
            setMenuOpen(false);
        }
        if (const Vehicle v = myVehicle(); v.valid()) {  // the widgets of the showcase look along the freest way
            ENTITY::SET_ENTITY_HEADING(v, g_topic.free);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE);
        }
        return true;
    });
}
void picVehicle() {
    openCar();
    picScene("vehicle");
    picOnce("the car in the light", [] {  // its front right corner towards the light
        if (!g_topic.carWhy.empty()) picFail("no car on its wheels: " + g_topic.carWhy);
        else if (!g_topic.open && !rehearsal()) picFail("no free place in the open was found (log)");
    });
    picOnce("vehicle studio", [] {
        setMenuOpen(true);
        vstudio::open();
        vstudio::g_3d = false, vstudio::g_live = true;
        vstudio::setView(vstudio::V_SIDE, true);
    });
    picCarLists();
    carFit("paint", 0, {"Paint 1", "Ready mix 1"}, {"Azure", "Tropical", "Candy Apple"});
    picShot("vehicle-paint", carMissing, 2000);
    // Race Prep 18 went on in the game and shows; the only part in the list Complete wheels of this car throws the wheels off
    carFit("wheels", 1, {"Wheel size", "Wheel size, front"}, {"Race Prep 18", "Race Prep 25", "Race Prep 6"});
    carView(vstudio::V_WHEEL);
    picShot("vehicle-wheels", carMissing, 2000);
    carFit("body", 2, {"Spoiler", "Hood", "Side skirts", "Aero parts", "Bull bars"}, {"Aggressive Drag Wing", "Cut Drag Spoiler", "Small Ducktail", "Bullbar 1"});
    carView(vstudio::V_FRONT);
    picShot("vehicle-front", carMissing, 2000);
    carView(vstudio::V_REAR);
    picShot("vehicle-rear", carMissing, 1800);
    picOnce("the interior", [] { carPage(4, "Seats", ""), vstudio::setView(vstudio::V_INTERIOR, true); });
    picShot("vehicle-interior", carMissing, 1800);
    picOnce("compare", [] {
        carPage(0, "Paint 1", "Azure"), vstudio::setView(vstudio::V_FRONT, true);
        if (!vstudio::comparables()) return line("studio pictures: nothing on the car that could be compared");
        vstudio::g_toggleBefore = true;
    });
    picShot("vehicle-compare-before", [] { return vstudio::comparables() && !vstudio::g_isBefore ? "the car does not show how it was" : !vstudio::comparables() ? "nothing was fitted that could be compared" : carMissing(); }, 2000);
    picOnce("compare", [] { vstudio::g_toggleBefore = false; });
    picShot("vehicle-compare-after", [] { return !vstudio::comparables() ? "nothing was fitted that could be compared" : vstudio::g_isBefore ? "the parts are not back on" : carMissing(); }, 1600);
    picOnce("dusk", [] {
        showSky(19, 25, 1);
        carLights(true);
        carPage(3, "Headlight tint", ""), vstudio::setView(vstudio::V_FRONT, true);
    });
    picShot("vehicle-lights", carMissing, 3500);
    picCarAsItWas();
}

// ---------------------------------------------------------------------------------------------------- begin and end
constexpr const char* kPicRows[] = {"View" VH_IN "Hide the game's HUD", "View" VH_IN "Hide the game's minimap"};
void studioPicsEnd() {  // also after a stop in the middle, and more than once
    if (!g_pics.set) return gunBack();  // the rifle of the weapon workshop's views
    g_pics.set = g_pics.ok = false;
    if (g_pics.lights && myVehicle().valid()) carLights(false);
    g_pics.lights = false;
    vstudio::g_toggleBefore = false;
    showBody();
    if (g_pics.tall) g_pics.tall = false, cstudio::setHeightOwn();
    if (g_pics.wore) {
        g_pics.wore = false;
        if (vhuni::g_job.kind) cstudio::g_undo.on = true, cstudio::g_undo.since = GetTickCount64();  // as soon as the piece is through
        else if (vhuni::g_keptDonor || wornDiffer() > 0.5) wstudio::backToOwn();
    }
    if (g_pics.ownBuilds) wpstudio::g_builds = g_pics.builds;
    wpstudio::g_jobs.clear();
    gunBack();
    closeStudios();
    istudio::g_live = false;
    istudio::searchClear();
    cstudio::g_live = g_pics.characterLive, cstudio::g_view = g_pics.characterView, wstudio::g_view = g_pics.wardrobeView, wstudio::g_turn = 0.f;
    istudio::g_3d = g_pics.inspector3d, istudio::g_view = g_pics.inspectorView, istudio::g_show = g_pics.inspectorShow, istudio::g_sort = g_pics.inspectorSort, istudio::g_size = g_pics.inspectorSize, istudio::g_builtKind = -1;
    vstudio::g_live = false, vstudio::g_3d = g_pics.vehicle3d;
    wpstudio::g_view = g_pics.gunView, wpstudio::setCamView(g_pics.gunCam), wpstudio::g_riskKnown = g_pics.risk;
    g_allowLibrarySpawn = g_pics.spawn;
    vhpanels::g_show = g_pics.notes, vhgs::g_widgetsHidden = g_pics.hidden, g_shotWide = g_pics.wide;
    for (const char* row : kPicRows) putBack(row);
    setMenuOpen(false);
}
#include "release_studio_models.inc"
int g_modelAsk = 0;  // 1: only the model of a weapon, 2: only that of a car
void addStudioPics() {  // the sky is the showcase's
    once("studio pictures: begin", [] {
        setMenuOpen(false);
        g_pics = StudioPics{};
        g_pics.set = true, g_pics.began = clockNow();
        g_pics.notes = vhpanels::g_show, g_pics.hidden = vhgs::g_widgetsHidden, g_pics.spawn = g_allowLibrarySpawn, g_pics.wide = g_shotWide;
        g_pics.characterLive = cstudio::g_live, g_pics.characterView = cstudio::g_view, g_pics.wardrobeView = wstudio::g_view;
        g_pics.inspector3d = istudio::g_3d, g_pics.inspectorView = istudio::g_view, g_pics.inspectorShow = istudio::g_show, g_pics.inspectorSort = istudio::g_sort, g_pics.inspectorSize = istudio::g_size;
        g_pics.vehicle3d = vstudio::g_3d;
        g_pics.ownBuilds = wpstudio::loadBuilds();
        g_pics.gunView = wpstudio::g_view, g_pics.gunCam = wpstudio::g_camView, g_pics.risk = wpstudio::g_riskKnown, g_pics.builds = wpstudio::g_builds;
        g_shotWide = 1920;
        vhpanels::g_show = 2;  // alarms only: no notes of what is being done
        vhgs::g_widgetsHidden = true;
        press("View" VH_IN "Hide the game's HUD", 1), press("View" VH_IN "Hide the game's minimap", 1);
        dropStars();
        if (rehearsal()) line("studio pictures: a rehearsal, no pictures");
    });
    openPlace();  // the sun from the front, and room for the models and the car, also above them
    wait(2000, "studio pictures: the light changes");
    if (g_modelAsk) g_modelAsk == 1 ? modelGun() : modelCar();
    else picWeapon(), picCharacter(), picWardrobe(), picInspector(), picVehicle();
    once("studio pictures: end", [] {
        line(fmt("studio pictures: over after %.0f s, %d taken, %d left out", static_cast<double>(clockNow() - g_pics.began) / 1000.0, g_pics.taken, g_pics.left));
        studioPicsEnd();
    });
}
void addGunModel() { g_modelAsk = 1, addStudioPics(), g_modelAsk = 0; }
void addCarModel() { g_modelAsk = 2, addStudioPics(), g_modelAsk = 0; }

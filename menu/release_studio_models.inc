// Release test, the words "gunmodel" (question 680) and "carmodel" (681), 2026-12-27: the turning model of the studios with the parts of the real gun
// and of the real car. Both try parts on, look whether the model follows, how long it takes and whether the game's picture stands still meanwhile, fit
// one for real and take a picture of the model and of the thing itself beside it. Begin, end, the test's own gun and car: release_studio_pics.inc,
// which includes this file.
struct ModelRun { int asked = 0, came = 0, same = 0; double slowest = 0, sum = 0, quiet = 0, busy = 0; std::string how; } g_models;

bool modelStands() { return vs3d::state() == 2 && !vs3d::reading(); }
std::string modelMissing() { return !vs3d::canTurn() ? vs3d::noModule() : vs3d::state() == -1 ? "the model could not be read: " + vs3d::why() : !modelStands() ? "the model is not there yet" : ""; }
void modelReady(const char* what) {
    picStep(std::string("the model of ") + what, 13000, [](ULONGLONG t) { return t > 12000 || (t > 1500 && (modelStands() || vs3d::state() == -1 || !vs3d::canTurn())); });
}
void modelQuiet() {  // the longest pause between two pictures of the game with nothing asked for
    picStep("nothing changes", 3000, [](ULONGLONG t) {
        if (t == 0) return g_hitch = {true}, false;
        if (t < 2000) return false;
        g_models.quiet = g_hitch.longest, g_hitch = {};
        return true;
    });
}
// Goes over the tiles of a list one after the other; CHOOSE makes one the chosen one and says whether there is such a tile.
void modelTiles(const std::string& what, int most, std::function<bool(int)> choose) {
    picStep("trying on: " + what, 26000, [=](ULONGLONG t) {
        static int at = 0;
        static ULONGLONG asked = 0;
        static unsigned before = 0;
        static bool waits = false;
        if (t == 0) at = 0, asked = 0, waits = false, g_hitch = {true};
        if (waits) {
            const unsigned now = vs3d::pictures();
            if (now == before && t - asked < 1500) return false;
            if (now != before) ++g_models.came, g_models.sum += static_cast<double>(t - asked), g_models.slowest = std::max(g_models.slowest, static_cast<double>(t - asked));
            else ++g_models.same;  // the same model: the part is on already, sits on something that is missing, or cannot be shown
            waits = false;
        }
        if (at >= most || t > 24000 || !choose(at)) return g_models.busy = std::max(g_models.busy, g_hitch.longest), g_hitch = {}, true;
        before = vs3d::pictures(), asked = t, waits = true, ++at, ++g_models.asked;
        return false;
    });
}
void modelSays(int nr, const char* title) {
    picAlways("what the model did", 1000, [nr, title](ULONGLONG) {
        const ModelRun& m = g_models;
        const std::string all = fmt("%d tiles tried on, %d changed the model, %d did not; a change took %.0f ms, %.0f at most; longest pause of the game's picture %.0f ms, %.0f with nothing asked for; ", m.asked, m.came, m.same,
                                    m.came ? m.sum / m.came : 0.0, m.slowest, m.busy, m.quiet) + vs3d::costText() + m.how;
        const bool good = m.came >= 3 && m.slowest <= 1000 && m.busy <= std::max(60.0, m.quiet * 2.5);
        result(!m.asked ? SKIP : good ? PASS : FAIL, title, !m.asked ? "nothing could be tried on" : all);
        line(fmt("measure: M%d ", g_round.now ? g_round.now : nr) + all);
        g_menuHow = m.asked ? "answered" : "skipped";
        return true;
    });
}

void modelGun() {
    picScene("weapon model");
    picOnce("begin", [] { g_models = {}; });
    picGun();
    picOnce("weapon studio, the model", [] {
        setMenuOpen(true);
        wpstudio::open();
        wpstudio::g_way = wpstudio::GAME, wpstudio::g_view = wpstudio::MODEL;
        wpstudio::g_orbit3d = vs3d::Orbit{20.f, 10.f};
        wpstudio::toFitted();
    });
    modelReady("the gun");
    picShot("model-gun-own", modelMissing, 1500);
    modelQuiet();
    for (const wpstudio::Tab tab : {wpstudio::T_OPTIC, wpstudio::T_MAG, wpstudio::T_MUZZLE, wpstudio::T_FINISH}) {
        picOnce("a tab", [tab] { for (size_t s = 0; s < wpstudio::g_game.size(); ++s) if (wpstudio::g_game[s].tab == tab) wpstudio::setTab(static_cast<int>(s)); });
        modelTiles(wpstudio::kTabName[tab], 6, [tab](int i) {
            const wpstudio::Group* g = wpstudio::group();
            const auto& s = wpstudio::g_game;
            if (!g || i >= wpstudio::tiles(*g) || static_cast<size_t>(wpstudio::g_tab) >= s.size() || s[static_cast<size_t>(wpstudio::g_tab)].tab != tab) return false;
            return wpstudio::g_sel = i, true;
        });
        picShot(std::string("model-gun-tried-") + std::to_string(static_cast<int>(tab)), modelMissing, 700);
        picOnce("back", [] { wpstudio::toFitted(); });
    }
    gunFit("optic", wpstudio::T_OPTIC, {"Brighthour", "Flexor"});
    gunFit("muzzle", wpstudio::T_MUZZLE, {"Aftermath", "Deever"});
    modelReady("the gun with its new parts");
    picShot("model-gun-fitted", modelMissing, 1500);
    picOnce("the same gun in your hands, from the same side", [] {
        wpstudio::g_orbit3d.movedAt = GetTickCount64();
        wpstudio::setView(wpstudio::LIVE);
    });
    picShot("model-gun-beside", gunMissing, 2000);
    picGunAway();
    modelSays(680, "Weapon studio: the model shows what is tried on and fitted");
}

void modelCar() {
    openCar();
    picScene("vehicle model");
    picOnce("the car", [] {
        g_models = {};
        if (!g_topic.carWhy.empty()) picFail("no car on its wheels: " + g_topic.carWhy);
    });
    picOnce("vehicle studio, the model", [] {
        setMenuOpen(true);
        vstudio::open();
        vstudio::g_live = false, vstudio::g_3d = true;
        vstudio::setView(vstudio::V_FRONT, true);
    });
    picCarLists();
    modelReady("the car");
    picShot("model-car-own", modelMissing, 1500);
    picOnce("its parts", [] {
        const auto* const all = vs3d::withParts(true, joaat(wsModelId(myVehicle()).c_str()), {vstudio::g_fitted.begin(), vstudio::g_fitted.end()});
        g_models.how = fmt("; the car carries %zu parts, the model is made of %zu", vstudio::g_fitted.size(), all ? all->size() : size_t{0}) + (vstudio::g_ownPaint ? fmt(", paint %06X", vstudio::g_ownPaint & 0xFFFFFFu) : std::string(", its paint has no name")) +
                       (vstudio::g_ownRims ? fmt(", rims %06X", vstudio::g_ownRims & 0xFFFFFFu) : std::string(", its rims have no colour"));
    });
    modelQuiet();
    static constexpr struct { int group; const char* list; const char* slug; } kLists[] = {{0, "Paint 1", "paint"}, {1, "Rims", "rims"}, {2, "Hood", "hood"}, {2, "Spoiler", "spoiler"}, {2, "Front bumper", "bumper"}};
    for (const auto& l : kLists) {
        picOnce("a list", [l] { carPage(l.group, l.list, ""); });
        modelTiles(l.list, 5, [](int i) { return static_cast<size_t>(i) < vstudio::g_names.size() ? (vstudio::g_partSel = i, true) : false; });
        picShot(std::string("model-car-tried-") + l.slug, modelMissing, 700);
    }
    carFit("body", 2, {"Spoiler", "Hood", "Side skirts", "Aero parts", "Bull bars"}, {"Aggressive Drag Wing", "Cut Drag Spoiler", "Small Ducktail", "Bullbar 1"});
    carFit("paint", 0, {"Paint 1", "Ready mix 1"}, {"Azure", "Tropical", "Candy Apple"});
    carView(vstudio::V_REAR);
    modelReady("the car with its new parts");
    picShot("model-car-fitted", modelMissing, 2000);
    picOnce("the car itself, from the same side", [] { vstudio::g_3d = false, vstudio::g_live = true; });
    picShot("model-car-beside", carMissing, 2000);
    picCarAsItWas();
    modelSays(681, "Vehicle studio: the model shows what is tried on and fitted");
}

// Release test, part "blipkinds" (2026-12-30): which of the game's own map symbols belong to which kind. The game keeps a table of kinds, one bit
// each (blip_kinds.h); which name is which and whether a set bit shows or hides is not known. The map is opened with the game's own key, a picture
// is taken, then every kind is switched over by itself, with a picture, and back. In the end the bits are read again: they have to be as before.
// Pictures "kind-NN"; the log says "blipkinds|number,name,bit before". The switching is done by blipKindsTick(), on the script thread.
namespace vhrt {
std::atomic<int> g_blipAsk{0};
std::vector<vhblipkinds::Kind> g_blipBefore;
std::vector<vhblipkinds::Kind> blipRead() {
    return vhblipkinds::kinds(reinterpret_cast<uint64_t>(getGameBase()), [](uint64_t at, auto& v) { return at >= 0x10000 && vhgs::rd(at, v); });
}
void blipThread(MapPlan plan, std::vector<int> numbers) {
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        while (g_shotBusy && mapWait(20)) {}
        MapLook look;
        if (plan.key) mapPress(plan.key, 90);
        if (!plan.key || !look.until(5000, mapIsOpen) || !look.until(4000, mapIsReady)) mapTell(SKIP, "the kinds of symbols", "the map did not open");
        else {
            mapWait(700);
            mapWheel(-8);
            mapWait(1200);
            mapPicture("kind 00 as the game has it");
            const int from = g_mapTicks;
            mapWait(600);
            const bool runs = g_mapTicks > from || rehearsal();
            line(fmt("blipkinds: the game's scripts %s under the map", runs ? "run" : "stand still"));
            for (const int k : numbers) {
                if (g_mapStop) break;
                if (!runs) {  // then the switch is made with the map shut
                    mapShut(look, plan);
                    g_blipAsk = k;
                    if (!mapWait(500)) break;
                    mapPress(plan.key, 90);
                    if (!look.until(5000, mapIsOpen) || !look.until(4000, mapIsReady) || !mapWait(700)) break;
                    mapWheel(-8), mapWait(900);
                } else g_blipAsk = k, mapWait(900);
                mapPicture(fmt("kind %02d switched over", k));
            }
            if (!runs) mapShut(look, plan);
            g_blipAsk = 0;
            mapWait(900);
            if (runs) mapPicture("kind 99 all back");
        }
        g_blipAsk = 0;
        mapShut(look, plan);
    } catch (const std::exception& e) {
        mapTell(FAIL, "the kinds of symbols", e.what());
    }
    g_blipAsk = 0;
    if (SUCCEEDED(co)) CoUninitialize();
    g_mapDone = true;
}
void addBlipKinds() {
    if (vhmap::usable() != vhmap::OK) return once("blipkinds: no map", [] { result(SKIP, "Map symbols: the kinds", vhmap::reasonText(vhmap::usable())), g_menuHow = "unclear"; });
    add("blipkinds: hands off, the map opens by itself", 280000, [](ULONGLONG t) {
        g_quiet = true;
        ++g_mapTicks;
        if (t == 0) {
            setMenuOpen(false);
            mapEnd();
            g_blipBefore = blipRead();
            line(fmt("blipkinds: %zu kinds", g_blipBefore.size()));
            std::vector<int> numbers;
            for (const auto& k : g_blipBefore) {
                line(fmt("blipkinds|%d,%08X,%d", k.bit + 1, k.name, k.set));
                if (numbers.size() < 64) numbers.push_back(k.bit + 1);
            }
            if (numbers.empty()) return true;
            g_mapRun.set = true, vhmap::g_placesForce = 0;  // ours do not lie over the game's
            MapPlan plan;
            plan.key = mapOpenKey();
            g_mapStop = false, g_mapDone = false, g_mapAsk = 0, g_blipAsk = 0;
            {
                std::lock_guard<std::mutex> lock(g_mapLock);
                g_mapResults.clear(), g_mapPictures.clear();
            }
            g_mapRun.worker = std::thread(blipThread, plan, std::move(numbers));
            return false;
        }
        vhmap::g_blipKind = g_blipAsk;
        return g_mapDone.load();
    });
    once("blipkinds: as before", [] { mapWorkerStop(), g_blipAsk = 0, vhmap::g_blipKind = 0; });
    wait(500, "the last kind goes back");
    once("blipkinds: read again", [] {
        for (const Result& r : g_mapResults) result(r.verdict, r.name, r.detail);
        const int pictures = static_cast<int>(g_mapPictures.size());
        for (const Station& p : g_mapPictures) g_stations.push_back(p);
        g_mapResults.clear(), g_mapPictures.clear();
        mapEnd();
        const auto now = blipRead();
        int other = now.size() == g_blipBefore.size() ? 0 : 999;
        for (size_t i = 0; !other && i < now.size(); ++i) other += now[i].set != g_blipBefore[i].set;
        const std::string all = fmt("%zu kinds, %d pictures, %d bits other than before", g_blipBefore.size(), pictures, other);
        line(fmt("measure: M%d ", g_round.now ? g_round.now : 886) + all);
        result(g_blipBefore.empty() ? SKIP : other ? FAIL : LOOK, "Map symbols: the kinds", all + ": which symbols are gone or new in the pictures \"kind NN\"");
        g_menuHow = g_blipBefore.empty() || !pictures ? "unclear" : "answered";
    });
}
}  // namespace vhrt

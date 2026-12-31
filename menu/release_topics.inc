// Release test, group "topics" (2026-12-22): pictures for the sections of the release page, one topic after the other: clothing,
// police, companions, talking, places, the phone, chaos, driving, the world map and the prison. Word in VINCO_ReleaseTest.txt:
// topics (showcase takes both groups). The files are called NNN-topics-<topic>-<angle>.jpg.
// Each scene shows its subject from a camera of its own, never the player's back: it is built, waited for, looked at, and taken
// away again. A scene that does not stand is left out with SKIP. The group ends after twelve minutes whatever is still to come.
// topicsEnd() gives everything back however the run ends; showcaseEnd() calls it. Untested in the game until its first run there.
// Included by release_showcase.inc, inside namespace vhrt.
bool g_onlyTopics = false;                    // the word topics without showcase
constexpr ULONGLONG kTopicsMost = 660000;     // no new scene after eleven minutes; the longest one takes about a minute
struct Topics {
    bool set = false, ok = false, clean = false, hidden = false, inside = false, shown = true, wore = false, lights = false, siren = false, wet = false,
         braking = false;                     // S is held down for you
    int rain = 0, lang = 0, mapOn = 0, wheel = 0;
    ULONGLONG began = 0;
    int cam = -1;
    std::string name, note, valuesKept;
    Vector3 at{};                             // the open spot of the car park
    float free = 0.f, room = 0.f, sun = 0.f, hip = 1.f;  // headings in radians: the freest way, and where the light comes from
    Vector3 spare{};                          // openPlace: another free spot of the same place, for a second try with a car
    bool open = false;                        // openPlace found a place with nothing above it
    float way = 0.f;                          // the heading of the police car
    Vector3 eye{};                            // where the scene's camera is
    std::function<void()> follow;             // runs in every frame while a mod plays its part: a camera that goes along
    std::string carWhy;                       // openCar: why there is no car on its wheels, empty when there is one
    std::vector<Entity> made;
    Vehicle car{};
    Ped who{};
    size_t mod = SIZE_MAX;                    // the Lua mod on the stage now
} g_topic;

// ---------------------------------------------------------------------------------------------------- where things stand
Vector3 along(const Vector3& from, float h, float ahead_, float right = 0.f, float up = 0.f) {
    return vec(from.x - std::sin(h) * ahead_ + std::cos(h) * right, from.y + std::cos(h) * ahead_ + std::sin(h) * right, from.z + up);
}
float headingTo(const Vector3& from, const Vector3& to) { return std::atan2(from.x - to.x, to.y - from.y); }
Vector3 whereIs(const Entity& e) { return ENTITY::GET_ENTITY_COORDS(e, FALSE); }
Vector3 onGround(Vector3 p, float over) {  // OVER metres above the ground there, when that is about as high as here
    float z = 0.f;
    if (!g_topic.inside && groundUnder(vec(p.x, p.y, p.z + 1.5f), &z) && std::fabs(z - p.z) < 5.f) p.z = z + over;
    return p;
}
void standAt(const Entity& e, const Vector3& p, float h) {  // a person: on their feet, turned to H
    if (!there(e)) return;
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e, onGround(p, g_topic.hip), FALSE, FALSE, FALSE, 0.f);
    ENTITY::SET_ENTITY_HEADING(e, h);
}
// How far from the middle of a car its edge is in a direction (radians against its own heading).
float carEdge(float a) { return std::min(2.7f / std::max(0.01f, std::fabs(std::cos(a))), 1.1f / std::max(0.01f, std::fabs(std::sin(a)))); }

// ---------------------------------------------------------------------------------------------------- the camera
void topicCamOff() {
    if (g_topic.cam < 0) return;
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    vhgs::g_testCamera = false;
    releaseCam(g_topic.cam);
    STREAMING::CLEAR_FOCUS();
}
// The subject sits above the dark strip along the bottom (release_rules.h).
void topicCam(const Vector3& eye, Vector3 look, float fov) {
    g_topic.eye = eye;
    look.z -= vhrules::lowerBy(distanceBetween(eye, look), fov);
    if (g_topic.cam < 0) {
        fovRelease();  // a view angle of yours has a camera of its own
        g_topic.cam = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
        if (g_topic.cam < 0) return line("topics: the game gave no camera");
        CAM::SET_CAM_ACTIVE(g_topic.cam, TRUE);
    }
    CAM::SET_CAM_COORD(g_topic.cam, eye, FALSE);
    CAM::POINT_CAM_AT_COORD(g_topic.cam, look);
    CAM::SET_CAM_FOV(g_topic.cam, fov);  // degrees
    if (!vhgs::g_testCamera) CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    vhgs::g_testCamera = true;
}
// A vehicle other than the one at C stands at that spot: the camera would be in it. A ray that begins in a car does not meet it, and one that has
// drawn up since is not known to the first look (2026-12-28: the rear picture in the rain looked as if taken from inside a car behind).
bool eyeInCar(const Vector3& eye, const Vector3& c) {
    std::vector<Entity> cars;
    g_luaGame.nearbyVehicles(40.f, 48, &cars);
    for (const Entity& e : cars) {
        if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || e == g_topic.car || distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), c) < 1.f) continue;
        const Vector3 in = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(e, eye);
        const vhdown::Model m = vhdown::modelSize(ENTITY::GET_ENTITY_MODEL(e));
        const float wide = (m.wide > 0.3f ? m.wide : 1.2f) + 0.4f, far_ = (m.longer > 0.5f ? m.longer : 3.f) + 0.4f;
        if (std::fabs(in.x) < wide && std::fabs(in.y) < far_ && in.z > -2.f && in.z < 4.f) return true;
    }
    return false;
}
// Looks at a point LIFT over C from the direction H, D metres away and UP over C. A wall in between: a little to the side, else
// closer. CLEAR: how far the subject itself reaches, where the ray begins.
void lookFrom(const Vector3& c, float h, float d, float up, float lift, float fov, float clear = 0.7f) {
    const Vector3 look = vec(c.x, c.y, c.z + lift);
    float best = -1.f, way = h;
    for (const float turn : {0.f, 0.35f, -0.35f, 0.7f, -0.7f, 1.1f, -1.1f}) {
        const float k = clear / d;
        const Vector3 end = along(c, h + turn, d + 0.4f, 0.f, up);
        const Vector3 from = vec(look.x + (end.x - look.x) * k, look.y + (end.y - look.y) * k, look.z + (end.z - look.z) * k);
        const Hit w = ray(from, end);
        float room = w.any ? clear + w.dist - 0.4f : d;
        const auto taken = [&] { return eyeInCar(along(c, h + turn, room, 0.f, up * room / d + lift * (1.f - room / d)), c); };
        const bool full = room >= d && !taken();
        while (!full && room > 1.6f && taken()) room -= 0.5f;
        if (room > best + 0.2f) best = room, way = h + turn;
        if (full) break;
    }
    const float use = std::clamp(best, 1.2f, d);
    Vector3 eye = along(c, way, use, 0.f, up * use / d + lift * (1.f - use / d));
    float z = 0.f;
    if (!g_topic.inside && groundUnder(vec(eye.x, eye.y, eye.z + 1.f), &z) && std::fabs(z - c.z) < 5.f) eye.z = std::max(eye.z, z + 0.35f);
    if (use < d - 0.2f) line(fmt("topics: only %.1f of %.1f m for the camera", use, d));
    topicCam(eye, look, fov);
}
void playerShown(bool on) { g_topic.shown = on; youShown(on); }

// ---------------------------------------------------------------------------------------------------- a scene
// Takes away what the scene made. Also when it was never complete, and in the middle of a run that is being stopped.
void topicModOff() {
    if (g_topic.mod >= g_lua.mods().size()) return void(g_topic.mod = SIZE_MAX);
    const size_t at = g_topic.mod;
    g_topic.mod = SIZE_MAX;
    std::vector<Entity> its = g_lua.mods()[at]->spawned;  // most mods only let their people go: here they are taken away
    g_lua.tap.on = g_lua.tap.busy = false, g_lua.tap.shot.clear();
    if (g_lua.mods()[at]->on) g_lua.setOn(at, false);
    for (Entity& e : its) clearAway(e);
    g_modsRest = true;
}
void topicClear() {
    if (g_show.ask) vhpanels::close(g_show.ask), g_show.ask = 0;
    if (g_topic.braking) g_topic.braking = false, sendKey('S', false);  // never left pressed
    topicModOff();
    topicCamOff();
    if (!g_topic.shown) playerShown(true);
    if (me().valid() && myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);  // out, before the car goes
    for (Entity& e : g_topic.made) clearAway(e);
    g_topic.made.clear();
    g_topic.car = Vehicle{}, g_topic.who = Ped{};
    g_topic.inside = false, g_topic.lights = false;
    g_topic.follow = nullptr;
    g_topic.note.clear();
    vhpanels::g_show = 2;              // alarms only: no notes of what is being done
    vhgs::g_widgetsHidden = true;
}
void sceneFail(const std::string& why) {
    if (!g_topic.ok) return;
    g_topic.ok = false;
    result(SKIP, "Topics: " + g_topic.name, why);
}
void sceneBegin(const std::string& name) {
    once("topics: " + name, [name] {
        g_quiet = true;
        topicClear();
        g_topic.name = name, g_topic.ok = g_topic.set;
        if (clockNow() - g_topic.began > kTopicsMost) sceneFail("the time for this group is used up");
        line(fmt("topics: scene at %.0f s: ", static_cast<double>(clockNow() - g_topic.began) / 1000.0) + name);
    });
}
void sceneEnd() { once("topics: the scene goes", [] { g_quiet = true; topicClear(); }); }
void sceneStep(const std::string& say, ULONGLONG most, std::function<bool(ULONGLONG)> fn) {  // nothing any more once the scene failed
    add("topics: " + say, most, [fn](ULONGLONG t) { g_quiet = true; return !g_topic.ok || fn(t); });
}
void sceneOnce(const std::string& say, std::function<void()> fn) { sceneStep(say, 1000, [fn](ULONGLONG) { fn(); return true; }); }
void scenePause(ULONGLONG ms) { sceneStep("a moment", ms + 1000, [ms](ULONGLONG t) { return t >= ms; }); }
// Makes what the scene needs: MAKE is asked again every 1.2 s until it says that everything is there, else the scene is left out.
void sceneMake(const std::string& what, ULONGLONG most, std::function<bool()> make) {
    sceneStep("making " + what, most + 2000, [what, most, make](ULONGLONG t) {
        static ULONGLONG next = 0;
        if (t == 0) next = 0;
        if (t < next) return false;
        next = t + 1200;
        if (make()) return true;
        if (t < most) return false;
        sceneFail("the game did not make " + what);
        return true;
    });
}
void feetDown(const Ped& p, float h);
std::string carLies(const Vehicle& v);
// Everybody of the scene who stands higher than a person does (2026-12-22: you, the officers and the crew stood on a beam). They
// are set down; empty when all are on the ground.
std::string inTheAir() {
    if (rehearsal() || g_topic.inside) return "";
    std::vector<Ped> all;
    if (g_topic.shown) all.push_back(me());
    if (there(g_topic.who)) all.push_back(g_topic.who);
    for (const Entity& e : g_topic.made) if (there(e) && ENTITY::IS_ENTITY_A_PED(e) && !(e == g_topic.who)) all.push_back(e);
    if (g_topic.mod < g_lua.mods().size()) for (const Entity& e : g_lua.mods()[g_topic.mod]->spawned) if (there(e) && ENTITY::IS_ENTITY_A_PED(e)) all.push_back(e);
    int up = 0;
    for (const Ped& p : all) {
        if (PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) continue;
        const Vector3 c = whereIs(p);
        float z = 0.f;
        if (!groundUnder(vec(c.x, c.y, c.z + 0.2f), &z) || c.z - z < 1.25f) continue;  // no answer is no fault
        ++up, feetDown(p, ENTITY::GET_ENTITY_HEADING(p));
    }
    return up ? fmt("%d of %zu people do not stand on the ground", up, all.size()) : std::string();
}
// Is E in the picture: its chest on the screen, and nothing before it? Empty: yes.
std::string unseen(const char* what, const Entity& e) {
    if (rehearsal()) return "";
    if (!there(e)) return std::string(what) + ": not there";
    const Vector3 c = whereIs(e), chest = vec(c.x, c.y, c.z + 0.3f);
    const auto on = vhgs::screenPlace(chest);
    if (!on || on.x < 0.04f || on.x > 0.96f || on.y < 0.04f || on.y > 0.96f) return std::string(what) + fmt(": not in the picture, %.1f m from the camera", distanceBetween(g_topic.eye, c));
    const Hit w = ray(g_topic.eye, chest);
    return w.any && !(w.what == e) && w.dist < distanceBetween(g_topic.eye, chest) - 0.6f ? std::string(what) + fmt(": something stands before them, %.1f m from the camera", w.dist) : std::string();
}
// One picture: AIM sets the camera (none: the camera stays), CHECK says whether the scene stands. TICK runs in every frame.
void scenePicture(const std::string& name, std::function<void()> aim, std::function<bool()> check = nullptr, ULONGLONG settle = 1300, std::function<void()> tick = nullptr) {
    sceneStep("picture " + name, 16000, [=](ULONGLONG t) {
        static ULONGLONG from = 0;
        static int step = 1, shots = 0, looks = 0;
        static ULONGLONG again = 0;
        if (t == 0) {
            from = 0, step = 1, looks = 0, again = 0;
            if (aim) aim();
        }
        if (tick) tick();
        if (t < settle) return false;
        if (!from) {
            if (check && !check()) {
                if (t < settle + 3500) return false;
                result(SKIP, "Topics: " + name, "the scene did not stand, no picture");
                return true;
            }
            if (aim && g_topic.cam >= 0 && looks < 6 && there(g_topic.car) && eyeInCar(g_topic.eye, whereIs(g_topic.car))) {  // somebody has drawn up to where the camera stands
                if (t < again) return false;
                ++looks, again = t + 700, aim();
                return line("topics: another car stands where the camera is, it looks for another place"), false;
            }
            if (t < again) return false;
            if (const std::string why = inTheAir(); !why.empty()) {
                if (t < settle + 4500) return false;
                result(SKIP, "Topics: " + name, why + ", no picture");
                return true;
            }
            from = t, shots = g_shotNo;
        }
        if (!snap("topics-" + name, t - from, step)) return false;
        const bool took = g_shotNo > shots;
        result(took ? LOOK : SKIP, "Topics: " + name, took ? "a picture was taken" + (g_topic.note.empty() ? std::string() : "; " + g_topic.note) : "no picture: the game was not in front");
        return true;
    });
}
void topicSky(int hour, int minute, int weather = 1) {
    if (g_topic.wet && weather != 6) g_topic.wet = false, setRainLook(g_rain = g_topic.rain);
    showSky(hour, minute, weather);
}
void sceneGo(const std::string& what, const Vector3& at) {  // to a room whose floor is known, as goExact, but only while the scene stands
    sceneStep("on the way: " + what, 13000, [at](ULONGLONG t) {
        holdAt(at);
        if (t < 2500 || (t < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        return true;
    });
}
void sceneSky(int hour, int minute, ULONGLONG settle = 2500) {
    sceneOnce("the light", [=] { topicSky(hour, minute); });
    scenePause(settle);
}

// ---------------------------------------------------------------------------------------------------- people, cars, things
uint64_t keyNamed(const char* name) { return g_luaGame.modelNamed(name).key; }  // 0: no such model
void ours(const Entity& e) {
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
    g_topic.made.push_back(e);
}
Ped topicPed(uint64_t key, const Vector3& at, float h) {  // stands there and minds nobody
    Ped p{};
    if (!key || !spawnPed(key, onGround(at, g_topic.hip), h, &p) || !p.valid()) return Ped{};
    ours(p);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
    standAt(p, at, h);
    return p;
}
Vehicle topicCar(uint64_t key, const Vector3& at, float h, uint32_t preset = 0) {
    Vehicle v{};
    if (!key || !spawnVehicle(key, onGround(at, 0.6f), h, &v) || !v.valid()) return Vehicle{};
    ours(v);
    ENTITY::SET_ENTITY_HEADING(v, h);
    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE);
    if (preset) _UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH(v, static_cast<int>(preset));
    return v;
}
Vehicle serviceCar(vinco::fleet::Kind kind, const char* model, const Vector3& at, float h) {
    for (const auto& s : svc::kVersions)
        if (s.kind == kind && s.name.find(model) != std::string::npos && !s.presets.empty()) {  // "Police Stanier G2": the names come out of the game
            const bool taxi = kind == vinco::fleet::Kind::taxi;
            const Vehicle v = topicCar(s.key, at, h, taxi ? 0 : s.presets[0]);
            if (taxi && v.valid()) svc::taxiSign(v, s.presets[0]);
            return v;
        }
    return Vehicle{};
}
Object topicThing(const char* model, const Vector3& at, float h) {
    Object o{};
    const uint64_t key = keyNamed(model);
    if (!key || !spawnObject(key, at, &o) || !o.valid()) return Object{};
    ours(o);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(o, at, FALSE, FALSE, FALSE, 0.f);
    ENTITY::SET_ENTITY_HEADING(o, h);
    ENTITY::FREEZE_ENTITY_POSITION(o, TRUE);
    return o;
}
void pose(const Ped& p, uint32_t scenario) { if (there(p)) TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, scenario, 0, TRUE, 0, -1.0f, FALSE); }
constexpr uint32_t kArmsCrossed = 0x240964F6u, kWaits = 0xC6315488u, kGuards = 0xAD5C9085u, kSmokes = 0x53C5566Fu;

// ---------------------------------------------------------------------------------------------------- a mod on the stage
// Lets one of our mods play its own part. TEXT is a test in Lua (docs/mod-tests.md): it sets the mod up, puts everybody in their
// places and asks for its pictures with T.shot("<angle>"); AIM sets the camera for each. Money is pretended, as in every mod test.
void modScene(const std::string& topic, const std::string& folder, std::vector<std::string> parts, std::string code, std::function<std::string()> text, std::function<void(const std::string&)> aim,
              ULONGLONG most = 60000, std::function<std::string()> check = nullptr) {  // CHECK: empty, or what is wrong with the picture
    most *= static_cast<ULONGLONG>(std::max(1, rehearsal()));  // the mods' own clock does not run faster in a rehearsal
    sceneStep("the mod " + (parts.empty() ? folder : parts.front()), most + 4000, [=](ULONGLONG t) {
        static ULONGLONG from = 0;
        static int step = 0;
        static size_t shots = 0;
        static bool good = false;
        if (g_topic.follow) g_topic.follow();
        lh::Tap& tap = g_lua.tap;
        const auto over = [&](const std::string& why) {
            if (!why.empty()) sceneFail(why);
            topicModOff();
            dropStars();
            if (g_topic.ok && shots == 0) sceneFail("the mod asked for no picture");
            return true;
        };
        if (t == 0) {
            from = 0, step = 0, shots = 0;
            const size_t at = modNumber(folder.c_str());
            if (at == SIZE_MAX || !g_mt.set) return over("the mod " + folder + " is not installed");
            if (g_lua.mods()[at]->on) g_lua.setOn(at, false);
            std::string store = "{";
            if (folder == kLife) {
                std::error_code ec;
                for (std::filesystem::directory_iterator it(storeOf(kLife).parent_path() / L"parts", ec), end; !ec && it != end; it.increment(ec)) {
                    const std::string id = it->path().filename().u8string();
                    store += (store.size() > 1 ? "," : "") + ("\"on." + id + "\":") + (std::find(parts.begin(), parts.end(), id) != parts.end() ? "true" : "false");
                }
            }
            writeFileAtomic(storeOf(folder), store + "}");
            g_modsRest = false;
            g_topic.mod = at;
            if (!g_lua.setOn(at, true)) return over("the mod does not start: " + g_lua.mods()[at]->error);
        }
        if (g_topic.mod >= g_lua.mods().size() || !g_lua.mods()[g_topic.mod]->on) return over("the mod went off in the middle");
        if (!g_phase) {
            if (t < 1500) return false;  // it settles first
            g_phase = 1;
            std::string why;
            tap.rehearsal = rehearsal() != 0;
            const bool one = parts.size() == 1;
            if (!g_lua.testStart(g_topic.mod, one ? "=" + parts.front() : "@" + folder + "/main.lua", "topics-" + topic, code + (text ? text() : std::string()), one ? parts.front() : std::string(), &why))
                return over(why);
            return false;
        }
        for (const auto& s : tap.said) if (s.verdict == FAIL || s.verdict == SKIP) result(SKIP, "Topics: " + s.name.substr(std::min<size_t>(s.name.size(), 7)), s.detail);
        tap.said.clear(), tap.log.clear();
        if (!tap.shot.empty()) {
            const std::string name = tap.shot;
            if (!step) {
                step = 1, from = t, good = false;
                aim(name.substr(std::min(name.size(), topic.size() + 8)));  // without "topics-<topic>-"
            }
            if (t - from >= 1300) {
                static int no = 0;
                if (!good) {  // once: is everybody there, and on their feet?
                    std::string why = check ? check() : std::string();
                    if (why.empty()) why = inTheAir();
                    if (!why.empty() && t - from < 5000) return false;
                    if (!why.empty()) {
                        result(SKIP, "Topics: " + name.substr(7), why + ", no picture");
                        ++shots, step = 0;
                        tap.shot.clear();
                        return false;
                    }
                    good = true, from = t - 1300;
                }
                if (step == 1) no = g_shotNo;
                if (snap(name, t - from - 1300, step)) {
                    const bool took = g_shotNo > no;
                    result(took ? LOOK : SKIP, "Topics: " + name.substr(7), took ? "a picture was taken" : "no picture: the game was not in front");
                    ++shots, step = 0;
                    tap.shot.clear();
                }
            }
        }
        if (!tap.busy) return over(tap.error);
        return t > most ? over("the mod did not come to its end in time") : false;
    });
}
// What the scenes in Lua share: a skip that ends the scene, and a place beside you in metres to the right and ahead.
const char kStageLua[] = R"lua(
T.noSweep = true
local n = vh.native
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function alive(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) end
local function put(e, right, ahead, turn)
  local p = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = right, y = ahead, z = -.9})
  n("ENTITY::SET_ENTITY_COORDS", e, p, false, false, false, false, -1.0)
  n("ENTITY::SET_ENTITY_HEADING", e, n("ENTITY::GET_ENTITY_HEADING", me()) + (turn or 0))
end
)lua";
const char kDogLua[] = R"lua(
T.case("a dog at your side", function()
  T.press("Call my dog")
  T.till(8000, function() return alive(T.get("dog")) end)
  local dog = T.get("dog")
  if not alive(dog) then return T.skip("dog", "the game made none") end
  T.wait(1200)
  T.press("Stay / follow again")
  put(dog, .85, .35, -.15)
  T.wait(1500)
  T.shot("front") T.shot("low")
end)
)lua";
const char kPartnerLua[] = R"lua(
T.case("a partner", function()
  T.keep(T.need("cfg")).gun = 5
  T.press("Call / dismiss partner")
  T.till(8000, function() return alive(T.get("partner")) end)
  local p = T.get("partner")
  if not alive(p) then return T.skip("partner", "the game made nobody") end
  T.wait(1000)
  T.press("Wait here")
  put(p, .95, .1, .12)
  T.wait(1500)
  T.shot("front") T.shot("side")
end)
)lua";
const char kCrewLua[] = R"lua(
T.case("a crew of three", function()
  for i = 1, 3 do T.press("Someone new joins") T.need("members")[i].gun = 1 end
  T.press("Call the crew / send them home")
  T.till(12000, function() local c = 0 for _, o in pairs(T.need("out")) do if alive(o.ped) then c = c + 1 end end return c == 3 end)
  T.wait(1000)
  T.press("Wait here / come along")
  local out, there = T.need("out"), 0
  for i, at in ipairs({{-1.05, -.25, -.15}, {1.0, -.2, .1}, {1.95, -.55, .25}}) do
    if out[i] and alive(out[i].ped) then put(out[i].ped, at[1], at[2], at[3]) there = there + 1 end
  end
  if there < 3 then return T.skip("crew", there .. " of 3 came") end
  T.wait(1500)
  T.shot("front") T.shot("wide")
end)
)lua";
const char kStopLua[] = R"lua(
T.case("a traffic stop", function()
  T.press("Test: pull me over now")
  local s = T.get("stop")
  if not s then return T.skip("traffic stop", "it did not begin") end
  if not s.cop then T.need("endStop")("no officer", true) return T.skip("traffic stop", "no officer near") end
  local function state() local now = T.get("stop") return now and now.state end
  T.till(9000, function() return state() ~= "signal" end)
  if state() == "coming" then T.wait(1200) T.shot("officer-comes") end
  T.till(20000, function() return state() ~= "coming" end)
  s = T.get("stop")
  if not s or s.state ~= "papers" then return T.skip("traffic stop", "the officer did not get to the window") end
  s.till = vh.ticks() + 20000
  T.wait(900)
  T.shot("at-the-window") T.shot("at-the-window-wide")
  T.need("endStop")("over", true)
end)
)lua";
const char kFriendLua[] = R"lua(
T.case("a friend", function()
  local name, key
  for _, m in ipairs({"a_f_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"}) do
    key = vh.find_model(m)
    if key then break end
  end
  if not key then return T.skip("friend", "no model for them") end
  local at = n("ENTITY::GET_ENTITY_COORDS", me(), true)
  local f = {name = "Kim", model = string.format("0x%X", key), v = 60, day = 0, times = 3}
  local m = {f = f, spot = {x = at.x, y = at.y, z = at.z - .5}, till = vh.ticks() + 480000, state = "way", task = 0, busy = true}
  T.set("meet", m)
  T.need("arrive")(m, vh.ticks())
  if not alive(m.ped) then T.set("meet", nil) return T.skip("friend", "the game made nobody") end
  m.task = vh.ticks() + 90000
  put(m.ped, .25, 1.35, math.pi)
  T.wait(1800)
  m.task = vh.ticks() + 90000
  T.shot("side") T.shot("front")
end)
)lua";
const char kMarkerLua[] = R"lua(
T.case("a place marker", function()
  local cfg = T.keep(T.need("cfg"))
  cfg.symbols, cfg.arrow = true, false
  local kinds = {}
  for _, k in ipairs({"hospital", "pharmacy", "police", "gas", "garage", "food", "bar", "hotel", "club", "sight", "boat", "clothes", "gym", "bank", "shop"}) do kinds[k] = true end
  local list = T.need("townNear")(kinds, 40, 420, 12, true)
  if #list == 0 then return T.skip("place marker", "no place near") end
  local p, h, best, off = n("ENTITY::GET_ENTITY_COORDS", me(), true), n("ENTITY::GET_ENTITY_HEADING", me()), nil, 9
  for _, s in ipairs(list) do                                 -- the one closest to the free way
    s.way = math.atan(p.x - s.x, s.y - p.y)
    local d = math.abs((s.way - h + 3 * math.pi) % (2 * math.pi) - math.pi)
    if d < off then best, off = s, d end
  end
  T.set("target", {name = best.name, x = best.x, y = best.y, z = best.ground or 0, kind = best.what, ground = best.ground})
  for i, turn in ipairs({.30, -.28}) do                       -- not in the middle: there the symbol fades, that is where you aim
    n("ENTITY::SET_ENTITY_HEADING", me(), best.way + turn)
    T.wait(700)
    T.shot(i == 1 and "right" or "left")
  end
  T.set("target", nil)
end)
)lua";
const char kDrunkLua[] = R"lua(
T.case("very drunk", function()
  local v = T.keep(T.need("values"))
  v.drunk = 1
  T.wait(4500)
  T.shot("front") v.drunk = 1 T.shot("game-view")
  v.drunk = 0
  T.wait(1500)
end)
)lua";
const char kPhoneLua[] = R"lua(
T.case("our apps on the phone", function()
  T.purse(140, 2600)                                          -- pretended, if a page should show it
  T.wait(800)
  for _, a in ipairs({"home", "web", "city", "rides"}) do T.shot(a) end
end)
)lua";
const char kChaosLua[] = R"lua(
-- only the scene's own cars fly, and nobody in the street is thrown about
local function show(kind, name, shots)
  T.case(name, function()
    T.fakeVh("nearby_people", function() return {} end)
    local all = vh.nearby_vehicles
    T.fakeVh("nearby_vehicles", function(radius, most)
      local out = {}
      for _, v in ipairs(all(radius, most)) do if n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) then out[#out + 1] = v end end
      return out
    end)
    T.choose("What", kind) T.choose("Power", kind) T.slide("How long", 30) T.slide("Reach", 30) T.slide("Starts in front of me", AWAY)
    T.press("Start it")
    local run = T.get("run")
    if not run then return T.skip(name, "it did not start") end
    local x, y = run.at.x, run.at.y
    T.wait(kind == 1 and 3500 or 2500)
    for _, s in ipairs(shots) do
      if not T.get("run") then return T.skip(name, "it was over too early") end
      run.at.x, run.at.y = x, y                                -- it wanders: back into the picture
      T.shot(name .. "-" .. s)
    end
    T.press("Stop")
  end)
end
)lua";
const char kArrowsLua[] = R"lua(
-- a route along the road you are on, from the game's own road nodes: no waypoint of yours is touched
local cut, cutAt = nil, -9999
local function route()
  if vh.ticks() - cutAt < 600 then return cut end
  cutAt = vh.ticks()
  local at, h = n("ENTITY::GET_ENTITY_COORDS", me(), true), n("ENTITY::GET_ENTITY_HEADING", me())
  local list, last = {{x = at.x, y = at.y, z = at.z - .9, h = h}}, {x = at.x, y = at.y, z = at.z - .9}
  for _ = 1, 10 do
    local q = {x = last.x - math.sin(h) * 16, y = last.y + math.cos(h) * 16, z = last.z}
    local r = vh.road_near(q)
    if r and (r.x - q.x) ^ 2 + (r.y - q.y) ^ 2 < 144 and (r.x - last.x) ^ 2 + (r.y - last.y) ^ 2 > 36 and math.abs(r.z - last.z) < 4 then q = {x = r.x, y = r.y, z = r.z} end
    local to = math.atan(last.x - q.x, q.y - last.y)
    local bend = (to - h + 3 * math.pi) % (2 * math.pi) - math.pi
    if math.abs(bend) > .9 then to = h q = {x = last.x - math.sin(h) * 16, y = last.y + math.cos(h) * 16, z = last.z} bend = 0 end
    list[#list].h, list[#list].turn = to, math.abs(bend) > .4 and (bend > 0 and 3 or 4) or nil
    q.h, h, last = to, to, q
    list[#list + 1] = q
  end
  local out, d = {}, 0
  for i = 1, #list - 1 do
    local a, b = list[i], list[i + 1]
    local long = math.sqrt((b.x - a.x) ^ 2 + (b.y - a.y) ^ 2)
    for k = 0, 1 do
      local s = k / 2
      if d + long * s >= 5 then
        out[#out + 1] = {x = a.x + (b.x - a.x) * s, y = a.y + (b.y - a.y) * s, z = a.z + (b.z - a.z) * s, h = math.deg(a.h) % 360, d = d + long * s, turn = k == 0 and a.turn or nil}
      end
    end
    d = d + long
  end
  cut = out
  return out
end
T.case("arrows on the road", function()
  T.fakeVh("gps_route", route)
  T.keep(T.need("cfg"))
  T.choose("Arrows", 1) T.slide("How far ahead", 140)
  T.wait(2500)
  T.shot("one") T.wait(2500) T.shot("two") T.wait(2500) T.shot("three")
end)
)lua";

// ---------------------------------------------------------------------------------------------------- the scenes: the car park
void roomRound() {  // from g_topic.at: how far it is free, the freest way, and the way nearest to the light that has nine metres
    const Vector3 at = g_topic.at;
    const float light = 2.1f;  // west-south-west at 16:30: a heading in radians, 0 north, growing left
    float worst = 9.f;
    g_topic.room = 0.f, g_topic.sun = light;
    for (int k = 0; k < 24; ++k) {
        const float h = 0.2617994f * static_cast<float>(k);
        float room = 90.f;
        for (const float up : {-0.3f, 0.6f, 2.5f})
            if (const Hit w = ray(vec(at.x, at.y, at.z + up), along(at, h, 90.f, 0.f, up)); w.any) room = std::min(room, w.dist);
        if (room > g_topic.room) g_topic.room = room, g_topic.free = h;
        const float off = std::fabs(std::remainder(h - light, 6.2831853f));
        if (room >= 9.f && off < worst) worst = off, g_topic.sun = h;
    }
    line(fmt("topics: %.0f m free towards %.2f rad, camera from %.2f rad", g_topic.room, g_topic.free, g_topic.sun));
}
// The spot of the showcase: a car park UNDER a deck, painted pillars round it. Good for one person, too low for a car.
// H: you look towards the light, so that the camera has it behind it.
void topicHome() {
    goExact("topics: the car park", vec(kShowX, kShowY, kShowZ), 12000);
    once("topics: where there is room", [] {
        g_quiet = true;
        const Vector3 at = here();
        g_topic.at = at, g_topic.open = false;
        float z = 0.f;
        g_topic.hip = groundUnder(vec(at.x, at.y, at.z + 0.3f), &z) && at.z - z > 0.6f && at.z - z < 1.4f ? at.z - z : 1.f;
        roomRound();
    });
}
// A place in the open for models and cars (2026-12-22: under the deck the car came down on the roof and lay on its side, the
// people stood against the light). Goes through known places, looks at 49 spots of each with rays: nothing over it for 60 m, the
// ground level under a whole car, nothing within twelve metres if possible, the sun on it. The best spot is g_topic.at.
struct OpenPlace { const char* name; float x, y, z; };
constexpr OpenPlace kOpen[] = {{"the car park by the bay", -3275.5f, -2985.9f, 8.2f}, {"the airport", -2374.4f, -774.4f, 4.f}, {"the beach", 2010.f, 605.3f, 2.f}, {"the beach gym", 2021.7f, 388.1f, 2.f}};
struct FreeSpot { Vector3 at{}; float room = 0.f; };
FreeSpot spotAt(float x, float y, float from) {  // room 0: no place for a car
    FreeSpot s;
    float z = 0.f, lo = 1e9f, hi = -1e9f;
    if (!groundUnder(vec(x, y, from), &z)) return s;
    for (int k = 0; k < 8; ++k) {
        const float a = 0.7853982f * static_cast<float>(k);
        float g = 0.f;
        if (!groundUnder(vec(x + 2.6f * std::sin(a), y + 2.6f * std::cos(a), z + 1.5f), &g)) return s;
        lo = std::min(lo, g), hi = std::max(hi, g);
    }
    if (std::max(hi, z) - std::min(lo, z) > 0.22f) return s;
    s.at = vec(x, y, z + 1.f);
    if (ray(vec(x, y, z + 0.4f), vec(x, y, z + 60.f)).any) return s;                                     // a roof, a tree, a car on it
    for (const float slope : {0.35f, 0.8f}) if (ray(s.at, along(s.at, 2.1f, 90.f, 0.f, 90.f * slope)).any) return s;  // in the shade at 16:30
    float room = 16.f;
    for (int k = 0; k < 16; ++k)
        for (const float up : {-0.55f, 0.5f})
            if (const Hit w = ray(vec(x, y, s.at.z + up), along(s.at, 0.3926991f * static_cast<float>(k), 16.f, 0.f, up)); w.any) room = std::min(room, w.dist);
    s.room = room;
    return s;
}
void openPlace(bool unlessQuiet) {
    add("topics: a place in the open", 75000, [unlessQuiet](ULONGLONG t) {
        if (unlessQuiet && g_quietFound) return true;
        static size_t place = 0;
        static ULONGLONG since = 0;
        static int spot = 0;
        static FreeSpot best, second;
        static Vector3 middle;
        g_quiet = true;
        static bool known = false;
        if (t == 0) place = 0, since = 0, spot = -1, best = second = FreeSpot{}, known = g_topic.open;  // the part before this one found it
        if (known) {
            holdAt(g_topic.at);
            if (t < 2500 || (t < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
            letGo();
            roomRound();
            return true;
        }
        const auto done = [&] {
            letGo();
            if (best.room <= 0.f) {
                g_topic.at = here(), g_topic.spare = g_topic.at;
                line("topics: no place in the open was found");
            } else {
                g_topic.at = best.at, g_topic.spare = second.room > 0.f ? second.at : best.at, g_topic.open = !rehearsal(), g_topic.hip = 1.f;
                ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), best.at, FALSE, FALSE, FALSE, 0.f);
                line(fmt("topics: open place: %.1f %.1f %.1f, %.0f m free round it, nothing above; second spot %.1f m away with %.0f m", best.at.x, best.at.y, best.at.z, best.room,
                         distanceBetween(best.at, g_topic.spare), second.room));
            }
            roomRound();
            return true;
        };
        if (rehearsal()) return best.at = here(), best.room = 16.f, done();
        if (place >= std::size(kOpen)) return done();
        const OpenPlace& p = kOpen[place];
        if (spot < 0) {  // on the way
            holdAt(vec(p.x, p.y, p.z + 1.f));
            if (t - since < 3000 || (t - since < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
            middle = vec(p.x, p.y, p.z + 1.f), spot = 0;
            return false;
        }
        for (int n = 0; n < 3 && spot < 49; ++n, ++spot) {  // 49 spots, six metres apart, three a tick
            const FreeSpot s = spotAt(middle.x + 6.f * static_cast<float>(spot % 7 - 3), middle.y + 6.f * static_cast<float>(spot / 7 - 3), middle.z + 2.f);
            if (s.room > best.room + 0.3f) {
                if (best.room > 5.f && distanceBetween(best.at, s.at) > 8.f) second = best;
                best = s;
            } else if (s.room > second.room && distanceBetween(best.at, s.at) > 8.f) second = s;
        }
        if (spot < 49) return false;
        line(fmt("topics: %s: the best spot has %.0f m of room", p.name, best.room));
        if (best.room >= 8.f) return done();
        best = second = FreeSpot{};  // the next place is far away: a spot of this one is of no use there
        ++place, spot = -1, since = t;
        return false;
    });
    wait(1500, "topics: the place loads");
}
// Does it stand on its wheels? "On all wheels" alone was true for a car lying on its roof (2026-12-22). Empty: yes.
std::string carLies(const Vehicle& v) {
    if (!there(v)) return "no car";
    if (rehearsal()) return "";
    const Vector3 c = whereIs(v);
    const float up = ENTITY::GET_ENTITY_UPRIGHT_VALUE(v), speed = ENTITY::GET_ENTITY_SPEED(v);
    float z = 0.f;
    const bool ground = groundUnder(vec(c.x, c.y, c.z + 0.2f), &z);
    if (up < 0.96f) return fmt("it lies on its side or roof (upright %.2f)", up);
    if (!ground || c.z - z < 0.15f || c.z - z > 1.5f) return ground ? fmt("its middle is %.2f m over the ground", c.z - z) : std::string("no ground under it");
    if (!VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v)) return "a wheel is in the air";
    if (speed > 0.25f) return fmt("it still moves (%.1f m/s)", speed);
    return "";
}
// The test car on its wheels in the open, with you in it: at the best spot, then at the second one. What came of it: g_topic.carWhy.
void openCar() {
    add("topics: a car on its wheels", 30000, [](ULONGLONG t) {
        static int tries = 0;
        static ULONGLONG since = 0;
        g_quiet = true;
        if (t == 0) {
            tries = 0, since = 0, g_topic.carWhy.clear();
            if (myVehicle().valid() && myVehicle() == g_car && carLies(g_car).empty()) return true;
        }
        if (!since) {
            if (myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
            if (there(g_car)) clearAway(g_car);
            g_car = Vehicle{};
            const Vector3 at = tries ? g_topic.spare : g_topic.at;
            standAt(me(), along(at, g_topic.sun, -4.5f), g_topic.sun);  // beside it, out of its way
            if (!spawnVehicle(0x1E4C5B339626C217ull, onGround(at, 0.7f), g_topic.sun + 1.05f, &g_car) || !g_car.valid()) {
                g_topic.carWhy = "the game gave no car";
                return true;
            }
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_car, TRUE, TRUE);
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, TRUE, 0, FALSE);
            since = t + 1, ++tries;
            return false;
        }
        const ULONGLONG on = t - since;
        if (on < 1500) return false;
        const std::string why = carLies(g_car);
        if (!why.empty() && on < 4500) return false;
        if (!why.empty()) {
            line(fmt("topics: try %d for a car: ", tries) + why);
            g_topic.carWhy = why, since = 0;
            if (tries < 2) return false;
            if (there(g_car)) clearAway(g_car);
            g_car = Vehicle{};
            return true;
        }
        if (!myVehicle().valid() && on < 9000) return PED::SET_PED_INTO_VEHICLE(me(), g_car, -1), rehearsal() != 0;
        const Vector3 c = whereIs(g_car);
        float z = 0.f;
        groundUnder(vec(c.x, c.y, c.z + 0.2f), &z);
        line(fmt("topics: the car stands: upright %.2f, its middle %.2f m over the ground, %.1f m/s, try %d", ENTITY::GET_ENTITY_UPRIGHT_VALUE(g_car), c.z - z, ENTITY::GET_ENTITY_SPEED(g_car), tries));
        g_topic.carWhy = myVehicle().valid() || rehearsal() ? "" : "you did not get into the car";
        return true;
    });
}
// A person put down: is the middle as high over the ground as yours? Otherwise once more (2026-12-22: the stranger stood a metre up).
void feetDown(const Ped& p, float h) {
    if (!there(p) || rehearsal()) return;
    const Vector3 c = whereIs(p);
    float z = 0.f;
    if (!groundUnder(vec(c.x, c.y, c.z + 0.2f), &z)) return line("topics: no ground under the person");
    line(fmt("topics: the person's middle is %.2f m over the ground", c.z - z));
    if (std::fabs(c.z - z - 1.f) < 0.2f) return;
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(p, vec(c.x, c.y, z + g_topic.hip), FALSE, FALSE, FALSE, 0.f);
    ENTITY::SET_ENTITY_HEADING(p, h);
}
void backToSpot(float h) {  // you, on the open spot, turned to H, with bare hands
    bareHands();
    standAt(me(), g_topic.at, h);
}
void frontOf(float turn, float d, float up, float fov, float lift = -0.05f) { lookFrom(whereIs(me()), g_topic.sun + turn, d, up, lift, fov); }

bool startSet() {  // clothes of somebody in the street, for your own body
    const bool man = PED::IS_PED_MALE(me()) != FALSE;
    for (const char* name : {man ? "a_m_y_aa_streetwear_casual_mixed_mid_00" : "a_f_y_aa_streetwear_casual_mixed_mid_00", man ? "a_m_y_aa_nightlife_casual_mixed_mid_00" : "a_f_y_aa_nightlife_casual_mixed_mid_00",
                             man ? "a_m_y_aa_genpop_casual_mixed_mid_00" : "a_f_y_aa_genpop_casual_mixed_mid_00"})
        if (const uint64_t key = keyNamed(name); key && vinco::dresser::wearClothes(key, 0, "a set", true).outcome == vinco::Outcome::waiting) {
            line(std::string("topics: the set comes from ") + name);
            return true;
        }
    return false;
}
void outfitPictures(const char* which) {
    scenePicture(std::string("clothing-") + which + "-front", [] { frontOf(0.f, 3.7f, 0.15f, 40.f); }, [] { return there(me()) && !vhuni::g_job.kind; });
    scenePicture(std::string("clothing-") + which + "-side", [] { frontOf(0.75f, 3.7f, 0.1f, 40.f); }, nullptr, 700);
}
void topicClothing() {
    sceneBegin("clothing");
    sceneSky(16, 30);
    sceneOnce("what you wear", [] {
        wstudio::refreshWorn();
        g_wornBefore = wstudio::g_on;
        g_topic.wore = true;
        backToSpot(g_topic.sun);
    });
    scenePause(1500);
    outfitPictures("own");
    sceneStep("a set from the catalogue", 28000, [](ULONGLONG t) {
        static ULONGLONG from = 0;
        if (t == 0) from = 0, g_phase = startSet() ? 1 : 0;
        if (g_phase == 1) {
            if (!wearJob(t)) return false;
            if (wornDiffer() > 0.5) return backToSpot(g_topic.sun), true;
            line("topics: the clothes of the street did not go on, a uniform of the fire service instead");
        }
        if (g_phase < 2) g_phase = 2, from = t, wearUniform("Fire");
        if (!wearJob(t - from)) return false;
        if (!(wornDiffer() > 0.5)) sceneFail("no second outfit went on");
        backToSpot(g_topic.sun);
        return true;
    });
    scenePause(1200);
    outfitPictures("set");
    sceneEnd();
}
void topicUniform() {  // the third outfit; it stays on for the picture beside the car
    sceneBegin("uniform");
    sceneStep("a police uniform", 16000, [](ULONGLONG t) {
        if (t == 0) g_phase = wearUniform("Police") ? 1 : 0;
        if (g_phase && !wearJob(t)) return false;
        if (!g_phase || !(wornDiffer() > 0.5)) sceneFail("the police uniform did not go on");
        backToSpot(g_topic.sun);
        return true;
    });
    scenePause(1200);
    outfitPictures("uniform");
    sceneEnd();
}

float policeSide() { return g_topic.sun; }  // from the police car to the camera
void policeCar(float turn, float ahead_, float light) {  // TURN against the light, AHEAD metres along its own way, LIGHT metres towards the light; its lights on
    sceneMake("a police car", 9000, [=] {
        g_topic.way = g_topic.sun + turn;
        if (!there(g_topic.car)) {
            standAt(me(), along(g_topic.at, g_topic.sun, 6.f), g_topic.sun);  // out of its way
            g_topic.car = serviceCar(vinco::fleet::Kind::police, "Stanier", along(along(g_topic.at, g_topic.way, ahead_), g_topic.sun, light), g_topic.way);
        }
        return there(g_topic.car);
    });
    sceneStep("the police car stands", 6000, [](ULONGLONG t) {
        if (t < 900) return false;
        const std::string why = carLies(g_topic.car);
        if (!why.empty() && t < 5000) return false;
        if (!why.empty()) sceneFail("the police car: " + why);
        return true;
    });
    sceneStep("its lights", 9000, [](ULONGLONG t) {
        if (t == 0) {
            PED::SET_PED_INTO_VEHICLE(me(), g_topic.car, -1);
            VEHICLE::SET_VEHICLE_ENGINE_ON(g_topic.car, TRUE, TRUE, FALSE);
        }
        const bool on = VEHICLE::IS_VEHICLE_SIREN_ON(g_topic.car) != FALSE;
        if (!on && t < 5500) {
            if (t > 900 && (t / 350) % 3 == 0) PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_VEH_HORN"), 1.f);  // a tap on the horn switches them
            return false;
        }
        if (!g_phase) {
            g_phase = 1;
            AUDIO::SET_SIREN_WITH_NO_DRIVER(g_topic.car, TRUE);
            VEHICLE::SET_VEHICLE_LIGHTS(g_topic.car, 3);
            TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
            g_topic.lights = on;
            return false;
        }
        if (t < 1500 || (myVehicle().valid() && t < 8000)) return false;
        g_topic.lights = VEHICLE::IS_VEHICLE_SIREN_ON(g_topic.car) != FALSE;
        g_topic.note = g_topic.lights ? "the lights are on" : on ? "the lights went off as you got out" : "the lights did not come on";
        line("topics: police car: " + g_topic.note);
        return true;
    });
}
Vector3 besideCar(float right) {
    const float h = policeSide();
    return along(whereIs(g_topic.car), h, carEdge(h - g_topic.way) + 0.75f, right);
}
void carPicture(float turn, float back, float up, float fov) {
    const float h = policeSide();
    lookFrom(along(whereIs(g_topic.car), h, 0.8f), h + turn, carEdge(h - g_topic.way) + back, up, 0.25f, fov, carEdge(h - g_topic.way) + 1.6f);
}
void topicPolice() {
    sceneBegin("police uniform beside the car");  // still in the uniform of the scene before
    policeCar(-1.3f, 0.f, -2.f);
    sceneOnce("you beside the car", [] {
        if (!(wornDiffer() > 0.5)) return sceneFail("you wear no uniform");
        bareHands();
        Vector3 p = besideCar(-0.9f);
        p.z = g_topic.at.z;
        standAt(me(), p, policeSide() - 0.25f);
    });
    scenePause(1200);
    scenePicture("police-uniform-car", [] { carPicture(0.12f, 4.6f, 0.45f, 42.f); }, [] { return there(g_topic.car) && !myVehicle().valid(); });
    scenePicture("police-uniform-close", [] { lookFrom(whereIs(me()), policeSide() + 0.3f, 2.9f, 0.2f, 0.1f, 42.f); }, nullptr, 700);
    // an officer in your place, by day and in the evening
    sceneMake("an officer", 9000, [] {
        if (!there(g_topic.who)) {
            Vector3 p = besideCar(0.95f);
            p.z = g_topic.at.z;
            g_topic.who = topicPed(0x2E713F3A837DDE71ull, p, policeSide() + 0.2f);  // s_m_x_ca_policeambient_00
        }
        return there(g_topic.who);
    });
    sceneOnce("the officer", [] { playerShown(false), pose(g_topic.who, kArmsCrossed); });
    scenePause(1500);
    scenePicture("police-officer-day", [] { carPicture(-0.15f, 4.6f, 0.4f, 42.f); }, [] { return there(g_topic.who); });
    sceneSky(19, 10, 3000);
    scenePicture("police-officer-dusk", [] { carPicture(-0.15f, 4.6f, 0.4f, 42.f); }, [] { return there(g_topic.who); });
    scenePicture("police-officer-dusk-low", [] { carPicture(0.45f, 5.4f, -0.35f, 45.f); }, nullptr, 700);
    sceneOnce("afternoon", [] { topicSky(16, 30); });
    sceneEnd();
}
void topicStop() {  // Police Supremacy stops you: the officer walks to your window by itself
    sceneBegin("traffic stop");
    policeCar(-0.7f, -5.f, 0.f);  // both cars on the open spot, the driver's side towards the light and the camera
    sceneMake("your car and the officer", 14000, [] {
        const float h = g_topic.way;
        static Vehicle mine;
        if (g_topic.made.size() < 2) mine = topicCar(kProbeCar, along(g_topic.at, h, 4.f), h);
        if (!there(mine)) return false;
        if (!there(g_topic.who)) g_topic.who = topicPed(0x2E713F3A837DDE71ull, along(g_topic.at, h, -3.5f, -1.9f), h);
        if (!there(g_topic.who)) return false;
        PED::SET_PED_INTO_VEHICLE(me(), mine, -1);
        return myVehicle().valid() || rehearsal() != 0;
    });
    scenePause(1200);
    modScene("police-stop", kLife, {"police-supremacy"}, kStageLua, [] { return std::string(kStopLua); }, [](const std::string& angle) {
        const Vector3 c = whereIs(myVehicle().valid() ? Entity(myVehicle()) : Entity(me()));
        const float h = g_topic.way;  // the driver's window is on the left: the camera ahead of the car, on that side
        if (angle == "officer-comes") lookFrom(c, h + 0.55f, 6.6f, 0.6f, 0.2f, 48.f, 3.2f);
        else if (angle == "at-the-window") lookFrom(along(c, h, 0.2f, -1.1f), h + 0.5f, 4.6f, 0.55f, 0.35f, 42.f, 2.6f);
        else lookFrom(c, h + 0.95f, 7.6f, 1.1f, 0.2f, 48.f, 3.2f);
    }, 55000, [] {  // on 2026-12-22 three pictures showed nobody
        if (rehearsal()) return std::string();
        if (const std::string why = carLies(myVehicle()); !why.empty()) return "your car: " + why;
        return unseen("the officer", g_topic.who);
    });
    sceneOnce("out of the car", [] { if (myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE); });
    sceneEnd();
}
void topicCompany() {
    sceneBegin("dog");
    sceneOnce("your place", [] { topicSky(16, 30), backToSpot(g_topic.sun); });
    modScene("companions-dog", "pet", {}, kStageLua, [] { return std::string(kDogLua); }, [](const std::string& angle) {
        const Vector3 c = along(whereIs(me()), g_topic.sun, 0.1f, 0.4f);
        angle == "low" ? lookFrom(c, g_topic.sun - 0.45f, 3.0f, -0.55f, -0.25f, 45.f) : lookFrom(c, g_topic.sun + 0.2f, 3.6f, 0.1f, -0.15f, 42.f);
    });
    sceneEnd();
    sceneBegin("partner");
    sceneOnce("your place", [] { backToSpot(g_topic.sun); });
    modScene("companions-partner", "partner", {}, kStageLua, [] { return std::string(kPartnerLua); }, [](const std::string& angle) {
        const Vector3 c = along(whereIs(me()), g_topic.sun, 0.f, 0.48f);
        lookFrom(c, g_topic.sun + (angle == "side" ? 0.65f : -0.1f), 3.9f, 0.2f, 0.f, 42.f);
    });
    sceneEnd();
    sceneBegin("crew");
    sceneOnce("your place", [] { backToSpot(g_topic.sun); });
    modScene("companions-crew", "crew", {}, kStageLua, [] { return std::string(kCrewLua); }, [](const std::string& angle) {
        const Vector3 c = along(whereIs(me()), g_topic.sun, -0.1f, 0.4f);
        angle == "wide" ? lookFrom(c, g_topic.sun + 0.4f, 6.2f, 0.5f, 0.f, 42.f) : lookFrom(c, g_topic.sun - 0.12f, 4.7f, 0.05f, 0.f, 45.f);
    });
    sceneEnd();
}
void topicLife() {
    // the talk panel stands beside the person it belongs to
    sceneBegin("talk");
    sceneMake("somebody to talk to", 9000, [] {
        backToSpot(g_topic.sun + 1.35f);
        if (!there(g_topic.who)) {
            uint64_t key = keyNamed("a_f_y_aa_streetwear_casual_mixed_mid_00");
            if (!key) key = keyNamed("a_m_y_aa_genpop_casual_mixed_mid_00");
            g_topic.who = topicPed(key, along(g_topic.at, g_topic.sun + 1.35f, 1.7f), g_topic.sun + 1.35f + kHalfTurn);
        }
        return there(g_topic.who);
    });
    scenePause(1200);
    sceneOnce("feet on the ground", [] { feetDown(g_topic.who, g_topic.sun + 1.35f + kHalfTurn); });
    scenePause(900);
    sceneOnce("a question", [] {
        vhnote::Ask a;
        a.kind = vhnote::TALK, a.name = "Hungry stranger", a.text = "\"Could you spare something to eat?\"", a.level = 3;
        a.options = {{"yes", "Buy a meal", "", "", false}, {"rob", "Take their money", "", "", true}, {"no", "Not today", "", "", false}};
        vhpanels::g_show = 0;
        g_show.ask = vhpanels::ask(std::move(a), g_topic.who);
    });
    const auto asks = [] { return there(g_topic.who) && vhpanels::g_notes.current() != nullptr; };
    scenePicture("life-talk-side", [] { lookFrom(along(g_topic.at, g_topic.sun + 1.35f, 0.85f), g_topic.sun, 3.6f, 0.25f, 0.1f, 42.f); }, asks);
    scenePicture("life-talk-close", [] { lookFrom(along(g_topic.at, g_topic.sun + 1.35f, 1.2f), g_topic.sun + 0.35f, 2.7f, 0.45f, 0.25f, 42.f); }, asks, 900);
    sceneEnd();
    sceneBegin("friend");
    sceneOnce("your place", [] { backToSpot(g_topic.sun + 1.3f); });
    modScene("life-friend", kLife, {"friends"}, kStageLua, [] { return std::string(kFriendLua); }, [](const std::string& angle) {
        const Vector3 c = along(whereIs(me()), g_topic.sun + 1.3f, 0.65f);
        angle == "front" ? lookFrom(c, g_topic.sun - 0.5f, 2.9f, 0.4f, 0.15f, 45.f) : lookFrom(c, g_topic.sun, 3.5f, 0.2f, 0.f, 42.f);
    });
    sceneEnd();
    sceneBegin("place marker");
    sceneOnce("your place", [] { backToSpot(g_topic.free), playerShown(false); });
    modScene("life-place-marker", kLife, {"map-markers"}, kStageLua, [] { return std::string(kMarkerLua); }, [](const std::string&) {
        const Vector3 p = g_topic.at;  // from where you stand, over the roofs of the cars
        const float h = ENTITY::GET_ENTITY_HEADING(me());
        topicCam(vec(p.x, p.y, p.z + 1.1f), along(p, h, 30.f, 0.f, 4.f), 45.f);
    });
    sceneEnd();
    sceneBegin("very drunk");
    sceneOnce("your place", [] { backToSpot(g_topic.sun); });
    modScene("life-drunk", kLife, {"needs"}, kStageLua, [] { return std::string(kDrunkLua); }, [](const std::string& angle) {
        if (angle != "game-view") return frontOf(0.15f, 3.2f, 0.1f, 42.f);
        topicCamOff();  // what the game does to the picture may only show in its own camera
        CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH(kHalfTurn, 0.f);
    });
    sceneOnce("the game's camera", [] { viewAhead(); });
    sceneEnd();
}

// ---- the phone: the game's own one is out, but the camera looks past it, so only our apps are in the picture
void topicPhone() {
    sceneBegin("phone");
    sceneOnce("the phone", [] {
        if (rehearsal()) return;
        backToSpot(g_topic.free);
        PhoneRun& r = g_phoneRun;
        r = PhoneRun{};
        r.set = true, r.on = vhphoneui::g_on, r.look = vhphoneui::g_look, vhphoneui::g_on = true;
        if (g_phoneKeys.empty()) readPhoneKeys();
        r.before = vhphoneui::state(me());
    });
    sceneStep("the phone comes out", 12000, [](ULONGLONG t) {
        if (rehearsal()) return true;
        PhoneRun& r = g_phoneRun;
        static ULONGLONG down = 0;
        if (t == 0) down = 0;
        r.out = vhphoneui::state(me()) >= 0;
        if (r.held && t - down > 140) phoneSend(r.held, true);
        if (r.out) return !r.held;
        if (!r.held && !g_phoneKeys.empty() && gameInFront() && g_phase < 2 && t > static_cast<ULONGLONG>(g_phase) * 4500 + 300) ++g_phase, down = t, phoneSend(g_phoneKeys.front(), false);
        if (t < 10500) return false;
        if (r.held) phoneSend(r.held, true);
        sceneFail(g_phoneKeys.empty() ? "the key of the game's phone is not known" : "the phone did not come out");
        return true;
    });
    modScene("phone", kLife, {"phone", "city-services", "rides"}, kStageLua, [] { return std::string(kPhoneLua); }, [](const std::string& angle) {
        const Vector3 p = g_topic.at;
        topicCam(along(p, g_topic.free, 1.6f, 0.f, 0.9f), along(p, g_topic.free, 40.f, 0.f, 5.f), 45.f);
        if (rehearsal()) return;
        auto& phone = vhphoneui::g_phone;
        if (!phone.isOpen()) vhphoneui::onKey(vhphoneui::kKeys[static_cast<size_t>(std::clamp(vhphoneui::g_key, 0, static_cast<int>(vhphoneui::kKeys.size()) - 1))][0], false);
        if (!phone.isOpen()) return line("topics: the apps did not open for " + angle);
        if (angle == "web") phone.openApp("better-life:phone.web");
        if (angle == "city") phone.openApp("better-life:city-services.city");
        if (angle == "rides") phone.openApp("better-life:rides.app");
    });
    add("topics: the phone goes away", 24000, [](ULONGLONG t) {  // whatever became of the scene; the way of phone_probe.inc
        g_quiet = true;
        PhoneRun& r = g_phoneRun;
        static ULONGLONG next = 0, down = 0;
        static int presses = 0;
        static std::vector<int> keys;
        if (!r.set) return true;
        if (t == 0) {
            next = 700, down = 0, presses = 0, keys = phoneBackKeys();
            vhphoneui::shut("the picture is taken");
            topicCamOff();
        }
        const int s = vhphoneui::state(me());
        if (r.held && (s < 0 || t - down > 140)) phoneSend(r.held, true);
        if (r.before < 0 && s >= 0 && t < 21000) {
            const bool safe = gameInFront() && !g_open && vhgs::playing() && !vhgs::screen() && !myVehicle().valid();
            if (!r.held && t >= next && safe && presses < 8 && !keys.empty()) phoneSend(keys[static_cast<size_t>(presses++) % keys.size()], false), down = t, next = t + 1500;
            return false;
        }
        if (r.held || t < 400) return false;
        if (r.before < 0 && s >= 0) line("topics: the phone is still out");
        phoneEnd();
        return true;
    });
    sceneEnd();
}

// ---- chaos: six cars of our own on the free way, seen from where you stand
float chaosAway() { return std::round(std::clamp(g_topic.room - 14.f, 30.f, 60.f) / 10.f) * 10.f; }
void topicChaos() {
    for (const int kind : {1, 2}) {
        sceneBegin(kind == 1 ? "tornado" : "black hole");
        sceneOnce("room for it", [] { if (g_topic.room < 34.f) sceneFail(fmt("only %.0f m free", g_topic.room)); else topicSky(16, 30), backToSpot(g_topic.free); });
        sceneMake("six cars", 14000, [] {
            static const uint64_t kCars[] = {kProbeCar, 0xBF0A70C52349C98Full, 0xAFB9906D03F76A66ull};  // Gauntlet, Stanier, Minivan
            static ULONGLONG count = 0;
            const Vector3 c = along(g_topic.at, g_topic.free, chaosAway());
            while (g_topic.made.size() < 6) {
                const float a = 1.0471976f * static_cast<float>(g_topic.made.size());
                if (!there(topicCar(kCars[count++ % 3], vec(c.x + std::cos(a) * 9.f, c.y + std::sin(a) * 9.f, c.z), a))) return false;
            }
            return true;
        });
        sceneOnce("you are out of the picture", [] { playerShown(false); });
        modScene("chaos", "chaos", {}, kStageLua, [kind] {
            return fmt("local AWAY = %d\n", static_cast<int>(chaosAway())) + kChaosLua + (kind == 1 ? "show(1, 'tornado', {'whole', 'foot'})\n" : "show(2, 'black-hole', {'far', 'near'})\n");
        }, [](const std::string& angle) {
            const float d = chaosAway(), h = g_topic.free;
            const Vector3 p = g_topic.at;
            if (angle == "tornado-whole") topicCam(along(p, h, 1.5f, 0.f, 1.2f), along(p, h, d, 0.f, 18.f), std::clamp(2.f * std::atan(27.f / d) * 57.3f, 45.f, 75.f));
            else if (angle == "tornado-foot") topicCam(along(p, h, d - 27.f, 0.f, 2.f), along(p, h, d, 0.f, 9.f), 58.f);
            else if (angle == "black-hole-far") topicCam(along(p, h, std::max(1.5f, d - 36.f), 0.f, 1.5f), along(p, h, d, 0.f, 7.f), 45.f);
            else topicCam(along(p, h, d - 22.f, 0.f, 1.2f), along(p, h, d, 0.f, 7.f), 55.f);
        });
        sceneEnd();
    }
}

// ---------------------------------------------------------------------------------------------------- the scenes: the road
struct { Vector3 at{}; float way = 0.f; } g_topicRoad;
const Vector3 kTown = vec(kShowX, kShowY, kShowZ);  // the car park in the city: the street beside it, and the middle of the map
void toRoad() {  // the lane nearest to a place in the city; you are set down beside it, so that the ground is there
    sceneStep("a road near", 26000, [](ULONGLONG t) {
        static ULONGLONG went = 0;
        if (t == 0) went = 0;
        if (!went) {
            if (distanceBetween(here(), kTown) > 150.f || t > 0) {  // the game knows the roads round you only
                holdAt(kTown);
                if (!rehearsal() && (t < 3000 || (t < 11000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me())))) return false;
            }
            went = t + 1;
            alignas(16) float node[4] = {}, way[4] = {};
            const Vector3 q = along(kTown, 0.79f, 30.f);
            if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(q, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) && !rehearsal()) return sceneFail("no road near"), true;
            g_topicRoad.at = vec(node[0], node[1], node[2]), g_topicRoad.way = way[0];  // radians
            if (distanceBetween(g_topicRoad.at, kTown) > 400.f && !rehearsal()) return sceneFail("the next road is too far away"), true;
            line(fmt("topics: road at %.1f %.1f %.1f, %.2f rad", node[0], node[1], node[2], way[0]));
            return false;
        }
        holdAt(along(g_topicRoad.at, g_topicRoad.way, 0.f, 6.f, 1.f));
        if (t - went < 2500 || (t - went < 11000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        return true;
    });
}
void roadCar(bool drive) {
    sceneMake("a car on the road", 9000, [] {
        if (!there(g_topic.car)) g_topic.car = topicCar(kProbeCar, g_topicRoad.at, g_topicRoad.way);
        return there(g_topic.car);
    });
    sceneStep("into the car", 7000, [drive](ULONGLONG t) {
        if (!myVehicle().valid()) {
            if (t > 6000) sceneFail("you did not get into the car");
            else if (t % 500 < 60 || t == 0) PED::SET_PED_INTO_VEHICLE(me(), g_topic.car, -1);
            return t > 6000 || rehearsal() != 0;
        }
        if (t < 800) return false;
        VEHICLE::SET_VEHICLE_ENGINE_ON(g_topic.car, TRUE, TRUE, FALSE);
        if (drive) TASK::TASK_VEHICLE_DRIVE_WANDER(me(), g_topic.car, 11.f, 786603, FALSE);
        return true;
    });
}
void topicRoad() {
    sceneBegin("route arrows");
    toRoad();
    roadCar(true);
    sceneOnce("the speedometer", [] {
        topicSky(19, 15);  // in the afternoon the road is so bright that the arrows cannot be seen
        vhgs::g_widgetsHidden = false;
        press("View" VH_IN "Speedometer", 1);
        for (const char* k : {"View" VH_IN "Status widget", "View" VH_IN "Compass widget", "View" VH_IN "Weather widget", "View" VH_IN "Money widget", "View" VH_IN "Rear-view widget", "View" VH_IN "Weapon widget",
                              "Handling" VH_IN "Navigation widget", "Handling" VH_IN "Story meters widget"}) press(k, 0);
        viewAhead();
    });
    scenePause(3500);
    modScene("driving-arrows", kLife, {"route-arrows"}, kStageLua, [] { return std::string(kArrowsLua); }, [](const std::string&) {
        // behind and above the car: from the game's own camera the car hid the arrows right before it (2026-12-22)
        g_topic.follow = [] {
            const Vehicle v = myVehicle();
            if (!v.valid()) return;
            const Vector3 c = whereIs(v);
            const float h = ENTITY::GET_ENTITY_HEADING(v);
            topicCam(along(c, h, -7.5f, 0.f, 4.8f), along(c, h, 11.f, 0.f, -0.5f), 52.f);
        };
        g_topic.follow();
    });
    sceneOnce("the arrows are over", [] { g_topic.follow = nullptr, topicCamOff(), viewAhead(); });
    sceneOnce("the speedometer", [] { putBack("View" VH_IN "Speedometer"); });
    once("topics: afternoon", [] { if (g_topic.set) topicSky(16, 30); });
    sceneEnd();

    sceneBegin("cab");
    toRoad();
    sceneMake("a cab with a driver", 12000, [] {
        if (!there(g_topic.car)) {
            g_topic.car = serviceCar(vinco::fleet::Kind::taxi, "Stanier", g_topicRoad.at, g_topicRoad.way);
            if (!there(g_topic.car)) return false;
        }
        if (!svc::signOn()) return false;
        if (!there(g_topic.who)) {
            g_topic.who = topicPed(keyNamed("a_m_y_aa_genpop_casual_mixed_mid_00"), along(g_topicRoad.at, g_topicRoad.way, 0.f, 4.f, 1.f), g_topicRoad.way);
            if (!there(g_topic.who)) return false;
        }
        PED::SET_PED_INTO_VEHICLE(g_topic.who, g_topic.car, -1);
        VEHICLE::SET_VEHICLE_ENGINE_ON(g_topic.car, TRUE, TRUE, FALSE);
        VEHICLE::SET_VEHICLE_LIGHTS(g_topic.car, 3);
        return true;
    });
    sceneOnce("you at the kerb", [] {
        const Vector3 c = whereIs(g_topic.car);
        const float h = g_topicRoad.way;
        standAt(me(), along(c, h, 0.6f, 2.1f, 0.4f), h + kHalfTurn * 0.5f);  // to the right of it, looking at the cab
    });
    scenePause(1500);
    const auto cab = [] { return there(g_topic.car) && there(g_topic.who) && PED::IS_PED_IN_ANY_VEHICLE(g_topic.who, FALSE, FALSE, FALSE); };
    scenePicture("driving-cab-front", [] { lookFrom(whereIs(g_topic.car), g_topicRoad.way - 0.65f, 6.4f, 0.7f, 0.15f, 45.f, 3.2f); }, cab);
    scenePicture("driving-cab-side", [] { lookFrom(whereIs(g_topic.car), g_topicRoad.way + 0.8f, 6.0f, 0.4f, 0.15f, 45.f, 3.2f); }, cab, 800);
    sceneEnd();

    sceneBegin("rain");
    toRoad();
    roadCar(false);
    sceneStep("rain comes", 26000, [](ULONGLONG t) {
        if (t == 0) {
            showSky(18, 0, 6);
            g_topic.wet = true;
            setRainLook(g_rain = 4);
            if (there(g_topic.car)) VEHICLE::SET_VEHICLE_LIGHTS(g_topic.car, 3);
        }
        const float rain = MISC::GET_RAIN_LEVEL();
        if (t < 12000 || (rain < 0.3f && t < 24000)) return false;  // the road gets wet by and by
        g_topic.note = fmt("rain level %.2f", rain);
        return true;
    });
    const auto car = [] { return there(g_topic.car); };
    scenePicture("driving-rain-front", [] { lookFrom(whereIs(g_topic.car), ENTITY::GET_ENTITY_HEADING(g_topic.car) + 0.55f, 6.0f, 0.15f, 0.1f, 45.f, 3.2f); }, car);
    scenePicture("driving-rain-rear", [] { lookFrom(whereIs(g_topic.car), ENTITY::GET_ENTITY_HEADING(g_topic.car) + 2.6f, 6.0f, 0.3f, 0.1f, 45.f, 3.2f); }, car, 800);
    sceneOnce("the sky clears up", [] { topicSky(16, 30); });
    sceneEnd();
}

// The speedometer's cruise control (game_state.inc): it holds the speed, another unit changes the number and not the car, and a stopped
// engine, an empty tank and the brake end it. The set and the real speed go into the log twice a second. Behind the pictures of the group:
// when the time is used up, only this is left out.
struct { float set = 0.f, worst = 0.f; ULONGLONG next = 0; int number = 0; } g_topicCruise;
void cruiseLine(const char* what) {
    const auto& c = vhgs::g_cruise;
    line(fmt("cruise: %s: %s, set %.2f m/s, shown %.0f %s, real %.2f m/s", what, c.on ? "holds" : c.say.c_str(), c.hold.set(), c.target, vhgs::g_unit ? "mph" : "kph", ENTITY::GET_ENTITY_SPEED(g_topic.car)));
}
void cruiseHolds() {  // the car drives, then the row switches the cruise control on
    sceneStep("the car drives", 22000, [](ULONGLONG t) {
        const Vehicle v = g_topic.car;
        if (t == 0) {
            VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
            TASK::TASK_VEHICLE_DRIVE_WANDER(me(), v, 13.f, 786603, FALSE);
        }
        if (rehearsal()) return sceneFail("only in the game"), true;
        if (ENTITY::GET_ENTITY_SPEED(v) < 7.5f || !VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v)) {  // 27 kph, 17 mph
            if (t > 20000) sceneFail("the car did not get to 27 kph");
            return t > 20000;
        }
        if (!vhgs::g_cruise.on) press("Handling" VH_IN "Cruise control on / off");
        if (!vhgs::g_cruise.on) return sceneFail("it did not switch on: " + vhgs::g_cruise.say), true;
        g_topicCruise.set = vhgs::g_cruise.hold.set();
        cruiseLine("on");
        return true;
    });
}
// WHAT is done once; then it has to end with this REASON in the pill. The thing that ends it may bring another end along: `or_`.
// An end for another reason (the traffic) says nothing.
void cruiseEnds(const std::string& what, std::function<void()> act, const char* reason, const char* or_ = nullptr) {
    sceneStep(what, 7000, [=](ULONGLONG t) {
        const auto& c = vhgs::g_cruise;
        if (t == 0 && !c.on) return result(SKIP, "Topics: cruise control, " + what, "it was off already: " + c.say), true;
        if (t == 0) act();
        if (c.on && t < 5000) return false;
        cruiseLine(what.c_str());
        const bool right = !c.on && (c.say.find(reason) != std::string::npos || (or_ && c.say.find(or_) != std::string::npos));
        result(right ? PASS : c.on ? FAIL : SKIP, "Topics: cruise control, " + what, c.on ? "it holds on" : c.say);
        if (c.on) vhgs::cruiseStop(nullptr);
        return true;
    });
}
void topicCruise() {
    sceneBegin("cruise control");
    toRoad();
    sceneStep("the row on foot", 4000, [](ULONGLONG t) {  // no gauge there, and the answer has to be seen all the same
        static unsigned drawn = 0;
        if (rehearsal() || g_open || myVehicle().valid()) return result(SKIP, "Topics: cruise control, on foot", "only in the game, on foot and with the menu closed"), true;
        if (t == 0) vhgs::g_widgetsHidden = false, drawn = vhgs::g_cruise.sayDrawn, press("Handling" VH_IN "Cruise control on / off");
        if (t < 600) return false;
        const unsigned seen = vhgs::g_cruise.sayDrawn - drawn;
        result(seen && vhgs::g_cruise.say.find("GET IN A VEHICLE") != std::string::npos ? PASS : FAIL, "Topics: cruise control, on foot", fmt("drawn in %u pictures: ", seen) + vhgs::g_cruise.say);
        return true;
    });
    scenePicture("cruise-on-foot", nullptr, nullptr, 0);
    roadCar(true);
    sceneOnce("the speedometer", [] { vhgs::g_widgetsHidden = false, press("View" VH_IN "Speedometer", 1), viewAhead(); });
    cruiseHolds();
    sceneStep("it holds", 6000, [](ULONGLONG t) {
        auto& s = g_topicCruise;
        const auto& c = vhgs::g_cruise;
        if (t == 0) s.next = 0, s.worst = 0.f;
        if (c.on) s.worst = std::max(s.worst, std::fabs(ENTITY::GET_ENTITY_SPEED(g_topic.car) - s.set));
        if (t >= s.next) s.next = t + 500, cruiseLine("holding");
        if (c.on && t < 3000) return false;
        // the traffic may stop the car, so an end here says nothing about the cruise control
        result(c.on ? s.worst < 2.f ? PASS : FAIL : SKIP, "Topics: cruise control, it holds the speed", c.on ? fmt("%.1f m/s set, at most %.1f m/s away", s.set, s.worst) : c.say);
        return true;
    });
    scenePicture("driving-cruise", nullptr, nullptr, 0);
    sceneStep("another unit", 4000, [](ULONGLONG t) {
        auto& s = g_topicCruise;
        const auto& c = vhgs::g_cruise;
        if (!c.on) return result(SKIP, "Topics: cruise control, another unit", "it was off already: " + c.say), true;
        if (t == 0) s.number = static_cast<int>(c.target), press("Time & weather" VH_IN "Widget units", vhgs::g_unit ? 1 : 2);
        if (t < 700) return false;
        cruiseLine("another unit");
        const bool kept = std::fabs(c.hold.set() - s.set) < 0.01f, other = static_cast<int>(c.target) != s.number;
        result(kept && other ? PASS : FAIL, "Topics: cruise control, another unit", fmt("%d became %.0f, the set speed went from %.2f to %.2f m/s", s.number, c.target, s.set, c.hold.set()));
        return true;
    });
    sceneOnce("the unit as before", [] { putBack("Time & weather" VH_IN "Widget units"), vhgs::cruiseStop(nullptr); });
    cruiseHolds();
    scenePause(800);  // it has to have seen the engine run
    cruiseEnds("the engine stops", [] { VEHICLE::SET_VEHICLE_ENGINE_ON(g_topic.car, FALSE, TRUE, TRUE); }, "ENGINE STOPPED");
    cruiseHolds();
    cruiseEnds("the brake", [] { g_topic.braking = true, sendKey('S', true); }, "BRAKE");
    sceneOnce("the brake is let go", [] { g_topic.braking = false, sendKey('S', false); });
    cruiseHolds();
    cruiseEnds("the tank is empty", [] { vh::invoke<void>(0x27AF2B2CB362AC7Bull, g_topic.car, 0.f); }, "TANK EMPTY", "ENGINE STOPPED");  // Car care empties it the same way
    sceneOnce("all as before", [] { vhgs::cruiseStop(nullptr), putBack("View" VH_IN "Speedometer"); });
    sceneEnd();
}

// ---------------------------------------------------------------------------------------------------- the world map
// One opening of the map: English from far to near, German back again, then the game's own map without names. In the thread of
// map_probe.inc, which calls no native. The game's scripts may stand still meanwhile, so the language is told to the names here.
void topicMapPicture(const std::string& name) {  // as mapPicture, in the row of the other pictures
    const HWND w = GetForegroundWindow();
    RECT r{};
    if (g_mapStop || !w || !gameInFront()) return mapTell(SKIP, name, "no picture: the game was not in front");
    const auto before = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    GetWindowRect(w, &r);
    const std::string file = fmt("%03d-topics-", ++g_shotNo) + name + ".jpg";
    const int way = vhshot::write(r, g_folder / file, 2560);
    if (before) SetThreadDpiAwarenessContext(before);
    way ? ++g_shotGood : ++g_shotBad;
    line((way ? "PICTURE " : "NO picture ") + file);
    mapTell(way ? LOOK : SKIP, name, way ? fmt("a picture was taken, %d names", vhmap::g_names.load()) : std::string("no picture could be read"));
    if (!way) return;
    std::lock_guard<std::mutex> lock(g_mapLock);
    g_mapPictures.push_back({"topics: " + name, file});
}
std::atomic<int> g_topicTongue{0};       // for the step below: scripts that do run under the map would tell the names their own idea
std::atomic<bool> g_topicPlain{false};   // no names any more
void topicMapSession(const MapPlan& plan) {
    while (g_shotBusy && mapWait(20)) {}
    MapLook look;
    if (look.now().open) return mapTell(SKIP, "topics", "the map counts as open while you play");
    if (plan.key) mapPress(plan.key, 90);
    if (!plan.key || !look.until(5000, mapIsOpen)) return mapTell(SKIP, "topics", plan.key ? "the map did not open" : "its key is not known");
    if (!look.until(4000, mapIsReady)) return mapTell(SKIP, "topics", "its view cannot be read"), mapShut(look, plan);
    mapWait(1200);
    static constexpr struct { const char* name; float scale; } kViews[] = {{"state", 0.f}, {"city", 3.f}, {"streets", 1.3f}};
    const auto take = [&](const char* set, int view) {
        if (g_mapStop || !look.now().open) return;
        mapZoomTo(look, kViews[view].scale);
        topicMapPicture(std::string("map-") + set + "-" + kViews[view].name);
    };
    for (const int v : {0, 1, 2}) take("en", v);
    vhmap::g_language = g_topicTongue = 1;
    mapWait(500);
    for (const int v : {2, 1, 0}) take("de", v);
    g_topicPlain = true;
    for (int i = 0; i < 10; ++i) vhmap::g_want = false, mapWait(70);  // the thread of the names ends and takes them along
    for (const int v : {0, 1, 2}) take("plain", v);
    mapShut(look, plan);
}
void topicMap() {
    sceneBegin("world map");
    if (rehearsal() || vhmap::usable() != vhmap::OK) {
        sceneOnce("the map", [] { sceneFail(rehearsal() ? "only in the game" : vhmap::reasonText(vhmap::usable())); });
        sceneEnd();
        return;
    }
    sceneGo("the city", kTown);  // the map opens round you
    sceneOnce("the names are read", [] {
        mapEnd();
        g_mapRun.set = true, vhmap::g_probe = true, vhmap::g_placesForce = 0;  // the names by themselves
        bareHands();
        g_topicTongue = 0, g_topicPlain = false;
        vhlang::current() = 0;  // the menu's own tick tells the names which language: English first
        vhmap::g_on = 0;
        g_modsRest = true;
        topicSky(3, 30);  // in the light of the day the game's map is nearly white in a picture (seen on 2026-12-24)
    });
    scenePause(5000);  // the picture gets used to the dark
    sceneStep("the map opens by itself", 90000, [](ULONGLONG t) {
        if (t == 0) {
            MapPlan plan;
            plan.key = mapOpenKey();
            g_mapStop = false, g_mapDone = false, g_mapAsk = 0;
            {
                std::lock_guard<std::mutex> lock(g_mapLock);
                g_mapResults.clear(), g_mapPictures.clear();
            }
            g_mapRun.worker = std::thread([plan] {
                const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                try {
                    topicMapSession(plan);
                    if (g_mapStop) {  // stopped with the map open: one press of its key closes it
                        MapLook look;
                        if (plan.key && look.now().open) mapKey(plan.key, false), Sleep(90), mapKey(plan.key, true);
                    }
                } catch (const std::exception& e) {
                    mapTell(FAIL, "topics", e.what());
                }
                if (SUCCEEDED(co)) CoUninitialize();
                g_mapDone = true;
            });
            return false;
        }
        vhlang::current() = g_topicTongue.load();
        if (g_topicPlain) vhmap::g_probe = false;
        return g_mapDone.load();
    });
    once("topics: the map is over", [] {
        g_quiet = true;
        if (!g_mapRun.set) return;
        const bool whole = g_mapDone;
        mapWorkerStop();
        for (const Result& r : g_mapResults) result(r.verdict, r.name, r.detail);
        for (const Station& p : g_mapPictures) g_stations.push_back(p);
        g_mapResults.clear(), g_mapPictures.clear();
        if (!whole) result(SKIP, "Topics: world map", "it took too long and was stopped");
        mapEnd();
        vhlang::current() = g_topic.lang;
        vhmap::g_on = g_topic.mapOn;
        if (g_topic.set) topicSky(16, 30);
    });
    sceneEnd();
}

// ---------------------------------------------------------------------------------------------------- the prison
constexpr float kSickFloor = 8.9f;  // the warehouse: you stood at 9.9 there; the thing at -2485.0 -3407.0 is 0.8 m high and loads late
float sickFloor() {                 // under your feet, when that is the floor
    const Vector3 p = here();
    const Hit w = ray(p, vec(p.x, p.y, p.z - 1.6f));
    return w.any && std::fabs(p.z - w.dist - kSickFloor) < 0.25f ? p.z - w.dist : kSickFloor;
}
// Without protection the yard gives four stars after 9 to 14 s (measured on 2026-12-22): the shield of prison_probe.inc is up in
// every step, everything stands before the first picture, and you are gone again at once.
constexpr float kYardLook = 0.471f;  // compass 333: fence on the left, the watch tower right of the middle (radians)
void topicPrison() {
    const size_t first = g_steps.size();
    sceneBegin("police station");
    sceneGo("the police station", vec(-2654.6f, -3530.5f, 10.4f));
    sceneOnce("the room", [] {
        g_topic.inside = true;
        playerShown(false);
        if (ENTITY::IS_ENTITY_IN_AIR(me())) sceneFail("the floor of the room is not there");
    });
    scenePause(2500);
    const auto room = [](float h, float fov) { const Vector3 p = here(); topicCam(along(p, h, -0.2f, 0.f, 0.65f), along(p, h, 9.f, 0.f, 0.2f), fov); };
    scenePicture("prison-station-desk", [room] { room(-0.21f, 50.f); });
    scenePicture("prison-station-room", [room] { room(0.45f, 58.f); }, nullptr, 800);
    sceneEnd();

    sceneBegin("infirmary");  // furnished as the part Prison does it (prison/main.lua, SICKROOM)
    sceneGo("the infirmary", vec(-2488.2f, -3411.6f, 9.9f));
    sceneOnce("the room", [] {
        g_topic.inside = true;
        if (ENTITY::IS_ENTITY_IN_AIR(me())) sceneFail("the floor of the room is not there");
    });
    sceneMake("the furniture and the medic", 14000, [] {
        static constexpr struct { const char* model; float x, y, h; } kThings[] = {
            {"prop_am_bed_medical_01b", -2485.f, -3410.f, 0.f}, {"prop_am_screen_privacy_01a", -2483.4f, -3410.f, 1.5707963f},
            {"prop_am_trolley_medical_01a", -2486.5f, -3410.8f, 1.5707963f}, {"prop_am_monitor_medical_02a", -2486.3f, -3412.f, 0.f}};
        const float floor_ = sickFloor();
        while (g_topic.made.size() < std::size(kThings)) {
            const auto& w = kThings[g_topic.made.size()];
            if (!there(topicThing(w.model, vec(w.x, w.y, floor_), w.h))) return false;
        }
        if (!there(g_topic.who)) g_topic.who = topicPed(keyNamed("s_f_x_aa_medicalstaff_00"), vec(-2486.4f, -3409.f, floor_ + 1.f), -0.61f);
        if (there(g_topic.who)) line(fmt("topics: the infirmary: floor %.2f, you stand %.2f above it", floor_, here().z - floor_));
        return there(g_topic.who);
    });
    sceneOnce("the medic", [] { playerShown(false), pose(g_topic.who, kWaits); });
    scenePause(1500);
    const auto medic = [] {  // everything is there, and the four things stand on the floor
        if (!there(g_topic.who) || g_topic.made.size() < 5) return false;
        for (size_t i = 0; i < 4; ++i) if (!there(g_topic.made[i]) || std::fabs(whereIs(g_topic.made[i]).z - kSickFloor) > 0.25f) return false;
        return true;
    };
    const auto bed = [](float x, float y, float up, float fov) { topicCam(vec(x, y, kSickFloor + up), vec(-2485.3f, -3410.2f, kSickFloor + 0.75f), fov); };
    scenePicture("prison-infirmary-left", [bed] { bed(-2483.0f, -3406.8f, 2.0f, 54.f); }, medic);         // the roller door behind it
    scenePicture("prison-infirmary-right", [bed] { bed(-2484.0f, -3414.6f, 1.8f, 50.f); }, medic, 800);  // the bare wall behind it, no tyres
    sceneEnd();

    sceneBegin("prison yard");
    sceneStep("on the way: the yard", 18000, [](ULONGLONG t) {
        if (t == 0) topicSky(16, 30), beginTeleport(vec(-2900.f, -2860.f, 0.f), "Hamlet yard");
        if (t > 16000) sceneFail("the way to the yard took too long");
        return t > 16000 || (t > 0 && g_tp.phase == 0);
    });
    sceneMake("guards, prisoners and a dog", 9000, [] {
        static constexpr struct { float ahead_, right, turn; } kPlace[] = {{5.2f, -2.3f, 2.7f}, {5.6f, 1.7f, -2.7f}, {7.8f, -0.7f, -1.3f}, {8.0f, 0.6f, 1.4f}, {5.0f, 2.6f, -2.6f}};
        const Vector3 p = here();
        bool all = true;
        for (size_t i = 0; i < std::size(kPlace); ++i) {
            Walker& w = g_walkers[i];
            if (!there(w.ped)) w.ped = topicPed(w.key, along(p, kYardLook, kPlace[i].ahead_, kPlace[i].right), kYardLook + kPlace[i].turn);
            all &= there(w.ped);
        }
        return all;
    });
    sceneOnce("they stand about", [] {
        playerShown(false);
        pose(g_walkers[0].ped, kGuards), pose(g_walkers[1].ped, kGuards), pose(g_walkers[2].ped, kArmsCrossed), pose(g_walkers[3].ped, kSmokes);
        const float z = here().z - 1.f;  // the dog is lower than a person
        const Vector3 p = along(here(), kYardLook, 5.0f, 2.6f);
        if (there(g_walkers[4].ped)) ENTITY::SET_ENTITY_COORDS(g_walkers[4].ped, vec(p.x, p.y, z), FALSE, FALSE, FALSE, FALSE, -1.f);
    });
    const auto yard = [] { return there(g_walkers[0].ped) && there(g_walkers[2].ped); };
    scenePicture("prison-yard-people", [] { const Vector3 p = here(); topicCam(along(p, kYardLook, 0.f, 0.f, 0.6f), along(p, kYardLook, 7.f, 0.2f, -0.05f), 50.f); }, yard, 1500);
    scenePicture("prison-yard-guards", [] { const Vector3 p = here(); topicCam(along(p, kYardLook, 1.6f, -1.2f, 0.2f), along(p, kYardLook, 5.6f, 1.5f, -0.1f), 45.f); }, yard, 700);
    scenePicture("prison-yard-prisoners", [] { const Vector3 p = here(); topicCam(along(p, kYardLook, 4.2f, 0.2f, 0.5f), along(p, kYardLook, 7.9f, 0.f, 0.f), 45.f); }, yard, 700);
    scenePicture("prison-tower", [] { const Vector3 p = here(); topicCam(along(p, 0.244f, 0.f, 0.f, 0.7f), along(p, 0.244f, 60.f, 0.f, 9.f), 26.f); }, nullptr, 900);
    sceneOnce("the evening", [] {
        topicSky(19, 10);
        const Vector3 p = here();
        const float h = kYardLook;
        for (int i = 0; i < 2; ++i) if (there(g_walkers[i].ped)) TASK::CLEAR_PED_TASKS(g_walkers[i].ped, FALSE, FALSE);
        standAt(me(), along(p, h, 3.4f), h + kHalfTurn - 0.2f);
        playerShown(true);
        g_topic.at = p;  // the camera stays where you stood
    });
    scenePause(2500);
    scenePicture("prison-player-dusk", [] { topicCam(along(g_topic.at, kYardLook, 0.f, 0.3f, 0.45f), along(g_topic.at, kYardLook, 3.6f, 0.f, 0.05f), 45.f); }, [yard] { return yard() && there(me()); });
    scenePicture("prison-player-dusk-low", [] { topicCam(along(g_topic.at, kYardLook, 0.2f, -1.6f, -0.3f), along(g_topic.at, kYardLook, 3.6f, 0.f, 0.1f), 48.f); }, yard, 700);
    sceneEnd();
    for (size_t i = first; i < g_steps.size(); ++i)
        g_steps[i].run = [take = g_steps[i].run](ULONGLONG t) {
            if (shieldTick(t)) return take(t);
            topicClear();  // a guard was about to take you: you are on the way home, nothing of ours stays there
            g_topic.ok = false;
            return true;
        };
    once("topics: the prison is over", [] { g_quiet = true; topicClear(), probeEnd(), dropStars(); });
}

// ---------------------------------------------------------------------------------------------------- all of them
void topicsEnd() {  // also after a stop in the middle, and more than once
    if (!g_topic.set) return;
    g_topic.set = g_topic.ok = false;
    mapEnd();
    topicClear();
    phoneEnd();
    probeEnd();
    vhlang::current() = g_topic.lang, vhmap::g_on = g_topic.mapOn;
    g_cleanMode = g_topic.clean, vhgs::g_widgetsHidden = g_topic.hidden;
    vhpanels::g_show = g_show.look;
    if (g_topic.wet) g_topic.wet = false, setRainLook(g_rain = g_topic.rain);
    if (g_topic.wore) {
        g_topic.wore = false;
        if (!vhuni::g_job.kind && (vhuni::g_keptDonor || wornDiffer() > 0.5)) vhuni::ownLook();
    }
    wearRowsBack();
    letGo();
    modsEnd();
    if (!g_topic.valuesKept.empty()) {  // the values of the mod tests of the same run stay in their file
        std::ofstream(g_folder / L"mod-values.tsv", std::ios::binary) << g_topic.valuesKept;
        g_topic.valuesKept.clear();
    }
    viewAhead();
}
void addTopics() {
    once("topics: begin", [] {
        g_quiet = true;
        setMenuOpen(false);
        const Topics was = g_topic;
        g_topic = Topics{};
        if (was.open) g_topic.at = was.at, g_topic.spare = was.spare, g_topic.hip = was.hip, g_topic.open = true;  // the pictures of the studios found the open place
        g_topic.set = true, g_topic.began = clockNow();
        g_topic.clean = g_cleanMode, g_topic.hidden = vhgs::g_widgetsHidden, g_topic.rain = g_rain, g_topic.lang = vhlang::current(), g_topic.mapOn = vhmap::g_on;
        g_topic.valuesKept = g_mt.set ? std::string() : wholeFile(g_folder / L"mod-values.tsv");
        modsBegin();
        g_modsRest = true;
        g_cleanMode = false;  // the arrows, the symbols and the panels are drawn by the menu
        vhgs::g_widgetsHidden = true;
        vhpanels::g_show = 2;
        press("View" VH_IN "Hide the game's HUD", 1), press("View" VH_IN "Hide the game's minimap", 1);
        dropStars();
        topicSky(16, 30);
        if (rehearsal()) line("topics: a rehearsal, no pictures");
    });
    openPlace();  // until 2026-12-22 the car park in the city: under its deck everybody stood on a beam and against the light
    wait(2000, "topics: the light changes");
    topicClothing();
    topicUniform();
    topicPolice();
    ownClothes("topics: your own clothes again");
    topicStop();
    topicCompany();
    topicLife();
    topicPhone();
    topicChaos();
    topicRoad();
    topicMap();
    topicPrison();
    topicCruise();
    once("topics: end", [] { line(fmt("topics: over after %.0f s", static_cast<double>(clockNow() - g_topic.began) / 1000.0)); topicsEnd(); });
    add("topics: your clothes", 15000, [](ULONGLONG t) { return wearJob(t); });
}

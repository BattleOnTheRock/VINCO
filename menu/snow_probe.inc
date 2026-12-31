// Release test, words "snow", "snowfield", "snowcity", "snowfall", "snowtown", "snownight", "snowroom", "snowlook", "snowkinds", "snowswitch", "snownumbers" and "snowflakes": the rows "Snow on the ground" and "Falling snow" as you would press them, with
// pictures of every state from the same spot and what the game's memory says (features/snow). History: on 2026-12-26 kinds 2 and 3 alone showed
// nothing (question 410); with the white map, at any warmth and with the square over the city away the meadow was white after five seconds (465).
// It writes into the game's memory, so the words are only run when they are asked for by name. Included after release_showcase.inc, whose camera it uses.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
struct SnowTest { bool on = false, held = false; Vector3 from{}, home{}; float way = 0.f, walk = 6.f; int pinned = 0; Vehicle car{}; } g_snowTest;
constexpr float kSnowRoom[3] = {-2654.6f, -3530.3f, 10.4f};  // the hall of the Hamlet police, stood in on 2026-12-26: lit, furnished, nobody minds
constexpr ULONGLONG kSnowLight = 3000;  // after a cut the game begins its light anew: 0.15 s later the ground before the camera was dark, with a bright outline of you in it (703)
const char* const kSnowGround = "Time & weather" VH_IN "Snow on the ground";
const char* const kSnowFalls = "Time & weather" VH_IN "Falling snow";
const char* const kSnowRain = "Time & weather" VH_IN "Rain";
// Where you stand, on the ground below. Right after the way to the place you are still in the air there: a car put beside you hung nine metres up (597, 622 to 624).
Vector3 snowHere() {
    Vector3 p = here();
    if (float z = 0.f; groundUnder(vec(p.x, p.y, p.z + 0.5f), &z) && p.z - z < 30.f) p.z = z + 1.f;
    return p;
}
// While the pictures are taken nobody may harm you: in 727 people beat you down in the middle of the road, and the game's picture of a wounded man lay over every sky after it.
const char* const kSnowIgnored = "Crowd" VH_IN "Everyone ignores you";
const char* const kSnowUpright = "Vitals" VH_IN "No ragdoll";
struct SnowShield { bool on = false; vinco::Guards before{}; } g_snowShield;
void snowShield() {
    if (std::exchange(g_snowShield.on, true)) return;
    g_snowShield.before = guardsNow();
    makeWhole();
    setGod(true);
    const bool rows = press(kSnowIgnored, 1) && press(kSnowUpright, 1);
    line(rows ? "snow: nobody cares about you and nothing hurts you until the end of the question" : "snow: a row that keeps you safe was not found");
}
void snowShieldAway() {
    if (!std::exchange(g_snowShield.on, false)) return;
    putBack(kSnowUpright), putBack(kSnowIgnored);
    setGuards(g_snowShield.before);
    line("snow: your own protection is as it was");
}
void snowEnd() {  // however the run ends
    snowShieldAway();
    vhx::g_snowPatches = vhx::g_snowTracksAsked = false, vhx::g_snowRoofsToo = true, vhx::g_snowSpeed = 1.f;
    vhx::g_snowSky = vhx::kSnowSky, vhx::g_snowShadeAsked = -1.f, vinco::snow::look(vinco::snow::rowsLook()), vinco::snow::map({});
    if (std::exchange(g_snowTest.held, false)) ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    if (const int room = std::exchange(g_snowTest.pinned, 0)) INTERIOR::UNPIN_INTERIOR(room);
    if (Vehicle car = std::exchange(g_snowTest.car, Vehicle{}); there(car)) removeEntity(car);  // of the question "snowcars"
    if (!g_snowTest.on) return;
    g_snowTest.on = false;
    for (const char* row : {kSnowGround, kSnowFalls, kSnowRain}) putBack(row);
    line("snow: the rows are as they were");
    topicCamOff(), skyBack();
}
// A car for a picture: on the ground, and as dark as its paints go, so that white is seen on it (623 gave a light grey one, each a colour of its own).
Vehicle snowDarkCar(uint64_t key, const Vector3& at, float h) {
    const Vehicle v = topicCar(key, at, h);
    if (!there(v)) return v;
    std::vector<uint32_t> has;
    int painted = 0;
    if (wsPartsOf(v, &has) && vinco::carparts::state() == vinco::goods::State::ready)
        for (const uint32_t item : has) {
            const uint32_t place = vinco::carcare::placeOf(item);
            if (vinco::carparts::groupOf(place) != vinco::carparts::Group::paint) continue;
            uint32_t best = 0;
            int least = 766;
            for (const auto& part : vinco::carparts::inPlace(place))
                if (const uint32_t c = wsPaintOf(part.id))
                    if (const int sum = static_cast<int>((c >> 16 & 0xFF) + (c >> 8 & 0xFF) + (c & 0xFF)); sum < least) least = sum, best = part.id;
            if (best && best != item) wsPut(v, best);
            painted += best != 0;
        }
    float ground = 0.f;
    const Vector3 is = whereIs(v);
    const bool known = groundUnder(vec(is.x, is.y, is.z + 1.f), &ground);
    line(fmt("snow: a car of the test, %.2f m over the ground, %d places painted dark", known ? is.z - ground : -1.f, painted));
    return v;
}
// Each state is given its time while you walk to and fro, since the game works the cover out anew with every metre.
void addSnowState(const char* name, int ground, int falling, int rain, int seconds) {
    add(std::string("snow: ") + name, seconds * 1000ull + 6000, [name, ground, falling, rain, seconds](ULONGLONG t) {
        static ULONGLONG next = 0;
        static int leg = 0;
        const SnowTest& s = g_snowTest;
        if (!s.on) return true;
        if (t == 0) {
            next = 0, leg = 0;
            line(fmt("snow: %s now; before: ", name) + vinco::snow::status());  // in the log before it happens
            press(kSnowGround, ground), press(kSnowFalls, falling), press(kSnowRain, rain);
        }
        const ULONGLONG most = seconds * 1000ull;
        if (t >= next && t + 4000 < most) {  // six metres there, then back
            next = t + 4000;
            TASK::TASK_GO_TO_COORD_ANY_MEANS(me(), ++leg % 2 ? along(s.from, s.way, s.walk) : s.from, 1.5f, Entity{}, FALSE, 0, -1.f);
        }
        if (t < most) return false;
        TASK::CLEAR_PED_TASKS(me(), TRUE, FALSE);
        const bool good = vinco::snow::lies() == (ground != 0);
        result(good ? LOOK : FAIL, std::string("Snow: ") + name, fmt("after %d s: ", seconds) + vinco::snow::status());
        return true;
    });
    const std::string slug = std::string("snow3-") + name;
    const auto there = [] { return g_snowTest.on; };
    once("snow: the camera, wide", [] { if (g_snowTest.on) lookFrom(g_snowTest.from, g_snowTest.way + 2.6f, 9.f, 2.6f, 0.5f, 60.f); });  // always from the same spot
    wait(kSnowLight, "snow: the light settles");
    shot(slug + "-wide", there);
    once("snow: the camera, the ground", [] { if (g_snowTest.on) lookFrom(g_snowTest.from, g_snowTest.way + 0.6f, 2.6f, 0.4f, -0.8f, 50.f); });
    wait(kSnowLight, "snow: the light settles");
    shot(slug + "-ground", there);
    once("snow: the camera goes", topicCamOff);
}
// Into the room: you are held until the game has it, so that nobody falls through a floor that is not there yet.
void addSnowRoom() {
    once("snow: near the room", [] { g_snowTest = {}, g_snowTest.home = here(), beginTeleport(vec(kSnowRoom[0], kSnowRoom[1] - 40.f, kSnowRoom[2]), "Hamlet police"); });
    add("snow: into the room", 40000, [](ULONGLONG t) {
        static ULONGLONG in = 0;
        SnowTest& s = g_snowTest;
        if (t == 0) in = 0;
        if (t < 9000 || (g_tp.phase != 0 && t < 25000)) return false;
        const Vector3 to = vec(kSnowRoom[0], kSnowRoom[1], kSnowRoom[2]);
        if (!in) {
            in = t, s.held = true;
            ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
            STREAMING::REQUEST_COLLISION_AT_COORD(to);
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), to, FALSE, FALSE, FALSE, 0.f);
            return false;
        }
        const int room = INTERIOR::GET_INTERIOR_AT_COORDS(to);
        if (room && !s.pinned) s.pinned = room, INTERIOR::PIN_INTERIOR_IN_MEMORY(room);
        const bool ready = room && INTERIOR::IS_INTERIOR_READY(room) && t > in + 5000;
        if (!ready && t < 38000) return false;
        result(ready ? PASS : SKIP, "Snow: into a room", fmt("interior %d, %s after %.1f s", room, ready ? "ready" : "not ready", static_cast<double>(t - in) / 1000.0));
        if (!ready) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), s.home, FALSE, FALSE, FALSE, 0.f);
        ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE), s.held = false;
        return true;
    });
    wait(2500);
}
// The same spot, one look after the other, first without anything and at the end without again.
struct SnowLook { const char* name; int ground, falling, rain; vinco::snow::Look look; int seconds = 5; int hour = 0; int sky = -1; };
void addSnowLookRow(int question, const char* title, const std::vector<SnowLook>& looks, int hour) {
    once("snow: ready", [hour] {
        setMenuOpen(false);
        const std::string why = vinco::snow::whyNot();
        line("snow: " + (why.empty() ? vinco::snow::status() : why));
        if (!why.empty()) return result(SKIP, "Snow", why);
        SnowTest& s = g_snowTest;
        snowShield();
        s.on = true, s.from = snowHere(), s.way = ENTITY::GET_ENTITY_HEADING(me()), s.walk = 2.f;
        skyKeep(), CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE);
    });
    for (const SnowLook& s : looks) {
        once("snow: the look", [s] {
            if (!g_snowTest.on) return;
            vinco::snow::look(s.look);
            if (s.hour) CLOCK::SET_CLOCK_TIME(s.hour, 0, 0, FALSE);
            if (s.sky >= 0) g_wish.nature.sky = s.sky, setWeather(s.sky);
        });
        addSnowState(s.name, s.ground, s.falling, s.rain, s.seconds);
    }
    once("snow: the look goes", [] { vinco::snow::look(vinco::snow::rowsLook()); });
    addSnowState("look-off-again", 0, 0, 0, 5);
    once("snow: end", [question, title] {
        const bool looked = g_snowTest.on;
        snowEnd();
        line(fmt("measure: M%d snow, %s: %s; the pictures snow3 say what is seen", g_round.now ? g_round.now : question, title, looked ? "shown and taken back" : "not touched"));
        g_menuHow = looked ? "answered" : "skipped";
    });
}
// 503: snow that is less glaring, every way we have. The order goes from what we know to what nobody has seen.
void addSnowLooks() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    addSnowLookRow(503, "how bright", {{"look-thick", 2, 0, 0, {}},           {"look-thin", 1, 0, 0, {}},
                                       {"look-amount-75", 2, 0, 0, {0.75f}},  {"look-amount-50", 2, 0, 0, {0.5f}},
                                       {"look-amount-25", 2, 0, 0, {0.25f}},  {"look-grey-map", 2, 0, 0, {1.f, false, true}},
                                       {"look-grey-colour", 2, 0, 0, {1.f, true, false}}, {"look-grey-colour-75", 2, 0, 0, {0.75f, true, false}}}, 12);
}
// 506: where the brightness and the relief sit. The colour as black as can be, the numbers the game has for bare ground, then the numbers of the
// snow one by one, all at noon. Then the plain look and the strongest relief with the sun low: there the relief must show.
void addSnowNumbers() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    using namespace vinco::snow;
    Look black, bare;
    black.blackColour = true, black.barePair = false;
    const auto with = [](int number, float value) { Look l; l.barePair = false, l.number = number, l.value = value; return l; };
    addSnowLookRow(506, "its numbers", {{"number-none", 2, 0, 0, with(-1, 0.f)},
                                        {"colour-black", 2, 0, 0, black},
                                        {"numbers-bare", 2, 0, 0, bare},
                                        {"number-0-low", 2, 0, 0, with(kFirst, 0.4f)},
                                        {"number-6-high", 2, 0, 0, with(kPointTwo, 0.7f)},
                                        {"number-7-low", 2, 0, 0, with(kOneA, 0.4f)},
                                        {"number-8-low", 2, 0, 0, with(kOneB, 0.4f)},
                                        {"number-9-high", 2, 0, 0, with(kRelief, 4.f)},
                                        {"number-11-low", 2, 0, 0, with(kHalf, 0.1f)},
                                        {"number-12-low", 2, 0, 0, with(kLast, 0.2f)},
                                        {"low-sun-none", 2, 0, 0, with(-1, 0.f), 5, 18},
                                        {"low-sun-number-9-high", 2, 0, 0, with(kRelief, 4.f), 5, 18}}, 12);
}
// 511: flakes as bright as snow by daylight. In 510 they were brown and dark before the white ground, so: a picture that shines by itself, more light, and
// without the second drawing. Under the sky of heavy rain, the only one that did not wash out the ground at noon. The roads are dry this time (snow.inc).
void addSnowGlow() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    using namespace vinco::snow;
    const auto of = [](bool glow, float light, bool unlit = false, uint32_t name = kHeavySnow) { Look l; l.flakes = name, l.drops = 20.f, l.box = 5.5f, l.slowest = 1.5f, l.fastest = 2.5f, l.glow = glow, l.light = light, l.unlit = unlit; return l; };
    once("snow: one sky for all of it", [] { skyKeep(), g_wish.nature.skyStays = true, g_wish.nature.sky = 6, setWeather(6); });
    wait(6000, "snow: the sky comes");
    addSnowLookRow(511, "how bright the flakes are", {{"glow-none", 2, 3, 0, of(false, 0.f), 10},
                                                      {"glow-picture", 2, 3, 0, of(true, 0.f), 10},
                                                      {"glow-light-1", 2, 3, 0, of(false, 1.f), 10},
                                                      {"glow-light-100", 2, 3, 0, of(false, 100.f), 10},
                                                      {"glow-light-5000", 2, 3, 0, of(false, 5000.f), 10},
                                                      {"glow-picture-light-100", 2, 3, 0, of(true, 100.f), 10},
                                                      {"glow-unlit", 2, 3, 0, of(false, 0.f, true), 10},
                                                      {"glow-low-sun-picture", 2, 3, 0, of(true, 0.f), 12, 18, 3},
                                                      {"glow-night-picture", 2, 3, 0, of(true, 0.f), 12, 22, 3},
                                                      {"glow-night-blizzard", 2, 3, 0, of(false, 0.f, false, kGroundBlizzard), 12, 22, 3}}, 12);
}
// 536: noon by how wet the ground is. A thin film of water makes snow and tarmac darker, and at noon ours is far too bright while it is bone dry. The
// steps lie on both sides of 0.15, where a film of water is said to begin. Under a clear sky first, the hardest case, then half of it with thick clouds.
void addSnowWet() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    using namespace vinco::snow;
    const auto of = [](float wet) { Look l; l.flakes = kHeavySnow, l.drops = 20.f, l.box = 5.5f, l.slowest = 1.5f, l.fastest = 2.5f, l.wet = wet; return l; };
    Look grey;  // the grey map gave no snow at all (503), perhaps because grey is below the last number, 0.7: is that where snow begins?
    grey.greyMap = true, grey.barePair = false, grey.number = kLast, grey.value = 0.3f;
    once("snow: one sky for all of it", [] { skyKeep(), g_wish.nature.skyStays = true, g_wish.nature.sky = 3, setWeather(3); });
    wait(6000, "snow: the sky comes");
    addSnowLookRow(536, "noon by how wet the ground is", {{"wet-0", 2, 3, 0, of(0.f), 10},
                                                          {"wet-10", 2, 3, 0, of(0.1f), 10},
                                                          {"wet-14", 2, 3, 0, of(0.14f), 10},
                                                          {"wet-20", 2, 3, 0, of(0.2f), 10},
                                                          {"wet-35", 2, 3, 0, of(0.35f), 10},
                                                          {"wet-0-rain-sky", 2, 3, 0, of(0.f), 14, 12, 6},
                                                          {"wet-14-rain-sky", 2, 3, 0, of(0.14f), 10},
                                                          {"map-grey-edge-low", 2, 0, 0, grey, 8}}, 12);
}
// 521: the hours. In 511 the snow was at its best with the sun low, but only with the picture that shines by itself: here without it. Then the morning, the
// afternoon and noon under the sky of heavy rain, right away and half a minute later, since in 511 the ground was washed out again after the fourth look. The
// game's grey for its colour is there because flakes are dark only before ground that is brighter than they are.
void addSnowHours() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    using namespace vinco::snow;
    const auto of = [](uint32_t name, bool grey = false) { Look l; l.greyColour = grey, l.flakes = name, l.drops = 20.f, l.box = 5.5f, l.slowest = 1.5f, l.fastest = 2.5f; return l; };
    once("snow: one sky for all of it", [] { skyKeep(), g_wish.nature.skyStays = true, g_wish.nature.sky = 3, setWeather(3); });
    wait(6000, "snow: the sky comes");
    addSnowLookRow(521, "from morning to evening", {{"hours-low-sun", 2, 3, 0, of(kHeavySnow), 12, 18, 3},
                                                    {"hours-low-sun-blizzard", 2, 3, 0, of(kGroundBlizzard), 12, 18, 3},
                                                    {"hours-morning", 2, 3, 0, of(kHeavySnow), 12, 8, 3},
                                                    {"hours-afternoon", 2, 3, 0, of(kHeavySnow), 12, 15, 3},
                                                    {"hours-afternoon-grey", 2, 3, 0, of(kHeavySnow, true), 12, 15, 3},
                                                    {"hours-noon-rain-sky", 2, 3, 0, of(kHeavySnow), 12, 12, 6},
                                                    {"hours-noon-rain-sky-later", 2, 3, 0, of(kHeavySnow), 28},
                                                    {"hours-noon-rain-sky-grey", 2, 3, 0, of(kHeavySnow, true), 12}}, 18);
}
// 510: thicker and slower. In 507 real flakes fell, but few: there are 16384 at most, spread over a wide box. Then noon, where snow is washed out under a
// bright sky (508): under a dark one, which is when it snows anyway.
void addSnowFall() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    using namespace vinco::snow;
    const auto of = [](float box, float slowest = 0.f, float fastest = 0.f, uint32_t name = kHeavySnow) { Look l; l.flakes = name, l.drops = 20.f, l.box = box, l.slowest = slowest, l.fastest = fastest; return l; };
    once("snow: one sky for all of it", [] { skyKeep(), g_wish.nature.skyStays = true, g_wish.nature.sky = 3, setWeather(3); });
    wait(6000, "snow: the sky comes");
    addSnowLookRow(510, "thicker and slower", {{"fall-box-15", 2, 3, 0, of(15.f), 10},
                                               {"fall-box-8", 2, 3, 0, of(8.f), 10},
                                               {"fall-box-5", 2, 3, 0, of(5.f), 10},
                                               {"fall-box-8-slow", 2, 3, 0, of(8.f, 1.5f, 2.5f), 12},
                                               {"fall-box-8-slow-blizzard", 2, 3, 0, of(8.f, 1.5f, 2.5f, kGroundBlizzard), 12},
                                               {"fall-noon-rain-sky", 2, 3, 0, of(8.f, 1.5f, 2.5f), 14, 12, 6},
                                               {"fall-noon-fog-sky", 2, 3, 0, of(8.f, 1.5f, 2.5f), 14, 12, 5},
                                               {"fall-night", 2, 3, 0, of(8.f, 1.5f, 2.5f), 12, 22, 3}}, 18);
}
// 508: a colour of our own, darker and a little blue, since at noon white and the game's grey are equally washed out (503, 506). With the numbers the
// game has for bare ground: in 506 snow lay on trees, roofs and signs with them. The last two are the whole of it, with flakes.
void addSnowColours() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    using namespace vinco::snow;
    const auto of = [](uint32_t tint, float drops = 0.f) { Look l; l.barePair = true, l.tint = tint, l.drops = drops, l.flakes = drops > 0.f ? kHeavySnow : 0; return l; };
    once("snow: one sky for all of it", [] { skyKeep(), g_wish.nature.skyStays = true, g_wish.nature.sky = 3, setWeather(3); });
    wait(6000, "snow: the sky comes");
    addSnowLookRow(508, "its own colour", {{"tint-none", 2, 0, 0, of(0), 6},
                                           {"tint-160", 2, 0, 0, of(0xA89C94), 6},
                                           {"tint-120", 2, 0, 0, of(0x7E756F), 6},
                                           {"tint-80", 2, 0, 0, of(0x544E4A), 6},
                                           {"tint-40", 2, 0, 0, of(0x2A2725), 6},
                                           {"tint-80-low-sun", 2, 0, 0, of(0x544E4A), 6, 18},
                                           {"tint-80-flakes", 2, 3, 0, of(0x544E4A, 6.f), 10, 12},
                                           {"tint-120-flakes-low-sun", 2, 3, 0, of(0x7E756F, 6.f), 10, 18}}, 12);
}
// 507: the kinds of snow once more, with more flakes than they have. The game knows their pictures (read on 2026-12-26), but makes a sixth of the
// hail's number and a hundredth of the rain's. Without snow on the ground and under one held sky, since in 504 white flakes stood before a white ground
// and a brightening sky. Once with the pictures of the hail, should their own show nothing.
void addSnowFlakes() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    using namespace vinco::snow;
    const auto kind = [](uint32_t name, float drops, bool borrowed = false) { Look l; l.flakes = name, l.drops = drops, l.pictures = borrowed ? kHail : 0; return l; };
    once("snow: one sky for all of it", [] { skyKeep(), g_wish.nature.skyStays = true, g_wish.nature.sky = 3, setWeather(3); });  // mixed: no rain of its own that could fall between two states
    wait(6000, "snow: the sky comes");
    addSnowLookRow(507, "how many flakes", {{"flakes-hail", 0, 3, 0, {}, 8},
                                            {"flakes-heavy-own", 0, 3, 0, kind(kHeavySnow, 0.f), 9},
                                            {"flakes-heavy-6", 0, 3, 0, kind(kHeavySnow, 6.f), 10},
                                            {"flakes-heavy-20", 0, 3, 0, kind(kHeavySnow, 20.f), 10},
                                            {"flakes-light-20", 0, 3, 0, kind(kLightSnow, 20.f), 10},
                                            {"flakes-clear-20", 0, 3, 0, kind(kClearSnow, 20.f), 10},
                                            {"flakes-heavy-6-borrowed", 0, 3, 0, kind(kHeavySnow, 6.f, true), 10},
                                            {"flakes-heavy-20-night", 0, 3, 0, kind(kHeavySnow, 20.f), 10, 22}}, 17);
}
// 504: the game's own kinds of falling snow, which nothing in it ever picks, against the hail we had. Under the sky of heavy rain.
void addSnowKinds() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    using namespace vinco::snow;
    const auto kind = [](uint32_t name) { Look l; l.flakes = name; return l; };
    addSnowLookRow(504, "the kinds that fall", {{"kind-hail", 2, 3, 5, {}, 10},
                                                {"kind-light-snow", 2, 3, 5, kind(kLightSnow), 10},
                                                {"kind-heavy-snow", 2, 3, 5, kind(kHeavySnow), 10},
                                                {"kind-heavy-snow-few", 2, 1, 5, kind(kHeavySnow), 8},
                                                {"kind-clear-snow", 2, 3, 5, kind(kClearSnow), 8},
                                                {"kind-ground-blizzard", 2, 3, 5, kind(kGroundBlizzard), 8},
                                                {"kind-blizzard", 2, 3, 5, kind(kBlizzard), 10}}, 17);
}
// 505: the cover's own switches, one after the other, half in the open and half under a roof: does one of them leave the ground under a roof bare?
void addSnowSwitches() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    once("snow: the covered walk downtown", [] { beginTeleport(vec(-822.4f, 67.2f, 2.0f), "downtown"); });  // where question 466 stood
    wait(16000, "snow: the covered walk downtown");
    using namespace vinco::snow;
    const auto turned = [](int bits) { Look l; l.turned = static_cast<uint8_t>(bits); return l; };
    addSnowLookRow(505, "its switches", {{"switch-none", 2, 0, 0, {}},
                                         {"switch-a", 2, 0, 0, turned(kTurnA)},
                                         {"switch-b", 2, 0, 0, turned(kTurnB)},
                                         {"switch-c", 2, 0, 0, turned(kTurnC)},
                                         {"switch-d", 2, 0, 0, turned(kTurnD)},
                                         {"switch-e", 2, 0, 0, turned(kTurnE)},
                                         {"switch-abce", 2, 0, 0, turned(kTurnA | kTurnB | kTurnC | kTurnE)}}, 12);
}
void addSnow(int what) {  // 0 the ground, 1 the ground in town, 2 what falls, 3 Vice City by day, 4 by night, 5 a room
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    if (what == 3 || what == 4) {
        once("snow: downtown", [] { beginTeleport(travelGoal<travelGoalAt("Downtown")>(), "downtown"); });
        wait(16000, "snow: downtown");
    }
    if (what == 5) addSnowRoom();
    once("snow: ready", [what] {
        setMenuOpen(false);
        const std::string why = vinco::snow::whyNot();
        line("snow: " + (why.empty() ? vinco::snow::status() : why));
        if (!why.empty()) return result(SKIP, "Snow", why);
        SnowTest& s = g_snowTest;
        if (what == 5 && !INTERIOR::GET_INTERIOR_FROM_ENTITY(me())) return result(SKIP, "Snow", "not in the room");
        snowShield();
        s.on = true, s.from = snowHere(), s.way = ENTITY::GET_ENTITY_HEADING(me()), s.walk = what == 5 ? 2.f : 6.f;
        skyKeep(), CLOCK::SET_CLOCK_TIME(what == 4 ? 23 : 12, 0, 0, FALSE);
    });
    addSnowState("without", 0, 0, 0, 3);
    if (what != 2) {
        addSnowState("thick", 2, 0, 0, 8);
        addSnowState("thin", 1, 0, 0, 8);
    } else {
        addSnowState("falls-clear-sky", 2, 3, 0, 10);
        addSnowState("falls-heavy-rain", 2, 3, 5, 12);  // the look of heavy rain, and all of it snow
        addSnowState("falls-few", 2, 1, 5, 10);
        once("snow: night", [] { if (g_snowTest.on) CLOCK::SET_CLOCK_TIME(23, 0, 0, FALSE); });
        addSnowState("falls-night", 2, 3, 5, 8);
        once("snow: midday", [] { if (g_snowTest.on) CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE); });
    }
    addSnowState("off-again", 0, 0, 0, 8);
    once("snow: end", [what] {
        const bool looked = g_snowTest.on;
        const Vector3 home = g_snowTest.home;
        snowEnd();
        if (what == 5 && INTERIOR::GET_INTERIOR_FROM_ENTITY(me())) beginTeleport(home, "where you were");
        static const char* const kWhere[] = {"on a meadow", "in town", "what falls", "Vice City by day", "Vice City by night", "in a room"};
        line(fmt("measure: M%d snow, %s: %s; the pictures snow3 say what is seen", g_round.now ? g_round.now : 465, kWhere[what], looked ? "shown and taken back" : "not touched"));
        g_menuHow = looked ? "answered" : "skipped";
    });
}
}  // namespace vhrt
#undef VH_IN

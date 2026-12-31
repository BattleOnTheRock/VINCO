// "Snow on the ground" and "Falling snow": the work is in features/snow. Included by extra_rows.inc, inside vhx.
// Snow on the ground brings the sky of heavy rain along, but dry: under a clear one it is washed out from noon to the afternoon (questions 511, 521, 536). The
// weather is only lent (features/weather_care): one that you choose has its place at once, and what was there before goes on when the snow goes.
constexpr uint32_t kRainSky = 0xC989B7CA;  // am_heavyrain
constexpr uint32_t kSnowSky = kRainSky;
uint32_t g_snowSky = kSnowSky;               // only the test word "snowtone" takes another one
int g_snowGround = 0, g_snowFalling = 0;  // the rows
// The sun. Seen on 2026-12-27 (question 613): under the lent cloud the snow is good, until after a minute the sun finds a gap; then there are shadows and all of
// the ground is one white. The game has a filter of its own that takes nothing but the direct light away, OPTI_DirectLight_OFF (light_dir_mult 0), so it is laid
// on by day while snow lies. Low sun looks best of all, so mornings and evenings keep theirs. There is one filter for all scripts: whoever has it keeps it.
float g_snowShadeAsked = -1.f;  // only the test word "snowsun": how much of the sun goes, below 0 the hour says it
struct SnowShade {
    vinco::air::Loan loan;
    bool on = false;
    float set = -1.f, before = 1.f;
    ULONGLONG next = 0;
} g_snowShade;
float snowShadeAt(float hour) { return std::clamp(std::min((hour - 7.f) / 2.f, (18.f - hour) / 2.f), 0.f, 1.f); }
void snowShade(bool lies) {
    SnowShade& s = g_snowShade;
    const ULONGLONG now = GetTickCount64();
    if (!lies && !s.on) return;
    if (lies && now < s.next) return;
    s.next = now + 250;
    const int is = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
    const float want = !lies ? 0.f : g_snowShadeAsked >= 0.f ? g_snowShadeAsked : snowShadeAt(static_cast<float>(CLOCK::GET_CLOCK_HOURS()) + static_cast<float>(CLOCK::GET_CLOCK_MINUTES()) / 60.f);
    const bool rowHasIt = g_labs.nightVision || g_visionMode || g_rain || g_noScreenEffects;  // rows of the menu that need the filter themselves
    if (s.on && s.loan.look(is, now) == vinco::air::Loan::lost) return void((s.on = false, s.next = now + 5000));  // another one's stands there now
    if (s.on && (want <= 0.f || rowHasIt)) {
        s.on = false;
        if (!s.loan.giveBack(is)) return;
        GRAPHICS::CLEAR_TIMECYCLE_MODIFIER(), GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(s.before);
        return;
    }
    if (want <= 0.f || rowHasIt) return;
    if (!s.on) {
        if (!vinco::air::Loan::may(is)) return;
        const uint64_t at = vinco::image::reach(0x0498219);  // the strength as it stands (game/image, kLinks)
        if (float v = 1.f; at && vinco::image::read(at, v) && v >= 0.f && v <= 10.f) s.before = v;
        GRAPHICS::_0xDF6B189FEBC2F881(static_cast<int>(joaat("OPTI_DirectLight_OFF")));
        s.loan.asked(is, now), s.on = true, s.set = -1.f;
    }
    if (std::fabs(want - s.set) > 0.004f) GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(s.set = want);
}
// Snow that grows and melts in patches (features/snow_cover) has no row yet: only the test word "snowpatches" asks for it. Tracks have the row "Tracks in the
// snow", which is only there when snowmap::mayTrack allows it: nothing of this happens before the questions "snowmap" and "snowmapsmall" have brought their values.
bool g_snowPatches = false, g_snowTracksAsked = false;  // for tests
bool g_snowTracks = false;                               // the row
bool rowOffered(std::string_view caption) { return vinco::snowmap::mayTrack(vinco::snowmap::kMeasured) || caption != "Tracks in the snow"; }
float g_snowSpeed = 1.f;
vinco::snowcover::Course g_snowCourse;
// The ground under low roofs stays bare, together with the tracks. Question 621 found them on 2026-12-27: 599 of 2401 squares round a shop, 0.013 ms each.
bool g_snowRoofsToo = true;
vinco::snowroofs::Roofs g_snowRoofs;
bool g_snowAbove = false;  // the camera is high over them
// Metres of air between the ground at this spot and what is over it, below 0: open sky, no ground there, or a closed room. A ray sees what a map from above cannot.
// `feet`: the height you stand at. The ground is looked for from two metres above that, so a roof further up is never taken for it.
float snowAirOver(const vinco::snowmap::Spot& at, float feet, float* ground = nullptr) {
    using namespace vinco::viewing;
    float z = 0.f;
    if (!groundUnder(vec(at.x, at.y, feet + 2.f), &z) || std::fabs(z - feet) > 12.f) return -1.f;
    if (ground) *ground = z;
    const Hit up = ray(vec(at.x, at.y, z + 0.4f), vec(at.x, at.y, z + 0.4f + vinco::snowroofs::kLowest), me(), kWorld);
    if (!up.any) return -1.f;
    const Vector3 eye = vec(at.x, at.y, z + 1.f);
    for (const auto& [x, y] : {std::pair{9.f, 0.f}, std::pair{-9.f, 0.f}, std::pair{0.f, 9.f}, std::pair{0.f, -9.f}})  // walls all round: a house, and its roof keeps its snow
        if (!ray(eye, vec(eye.x + x, eye.y + y, eye.z), me(), kWorld).any) return up.distance + 0.4f;
    return -1.f;
}
// A few squares each tick, the nearest first: all of them round you are known after about twenty seconds.
void snowRoofs(const Vector3& you, int most = 4) {
    vinco::snowmap::Spot todo[64];
    const float feet = you.z - 1.f;
    for (int i = 0, n = g_snowRoofs.next(you.x, you.y, todo, std::clamp(most, 1, 64)); i < n; ++i) g_snowRoofs.tell(todo[i], snowAirOver(todo[i], feet));
}
// Whoever leaves tracks: you, what you drive, what hangs behind it, and some of the cars and people round you. The others come from the lists that the widgets and the
// mods share, so there is no search of our own; and only a few of them are looked at in each tick, one after the other.
struct SnowShape { vinco::snowtracks::Car car; bool rolls = false; };
struct SnowMover {
    Entity who;
    vinco::snowtracks::Wheels wheels;
    vinco::snowtracks::Feet feet;
    bool person = false, covered = false, listed = true;
};
struct SnowMovers {
    vinco::snowtracks::Wheels wheels, towed;
    vinco::snowtracks::Feet feet;
    Vehicle yours{}, trailer{};
    bool covered = false, coveredTrailer = false;
    std::vector<SnowMover> others;
    std::size_t turn = 0;
    vinco::snowtracks::Roofs roofs;
    ULONGLONG nextList = 0, nextTrailer = 0;
    std::unordered_map<uint64_t, SnowShape> shapes;  // by the whole key of the model
} g_snowMovers;
constexpr int kSnowOthersATick = 3;
bool g_snowNoMap = false;  // the game gave us no picture: not asked again until the row goes off and on
const bool g_snowForgets = vinco::forgetAtLoad([] { g_snowMovers = {}, g_snowCourse.rest(), g_snowRoofs.forget(); });  // another world: nobody has been there yet

vinco::carcare::Kind vehicleKind(uint64_t model);  // forward/K8.grip.inc
// Where the wheels are is taken from the size of the model. A trailer has them further back; trains, boats and aircraft leave nothing.
const SnowShape& snowShapeOf(const Vehicle& v, bool trailer = false) {
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(v);
    const auto [it, fresh] = g_snowMovers.shapes.try_emplace(model);
    SnowShape& s = it->second;
    if (!fresh) return s;
    alignas(16) float lo[4] = {}, hi[4] = {};
    if (model) vh::invoke<void>(0x2FAB58182347222Aull, model, lo, hi);  // GET_MODEL_DIMENSIONS
    const float wide = hi[0] - lo[0], long_ = hi[1] - lo[1];
    const auto kind = vehicleKind(model);
    using vinco::carcare::Kind;
    s.car.two = kind == Kind::motorbike || kind == Kind::bicycle;
    s.rolls = (kind != Kind::other || trailer) && wide > 0.2f && wide < 5.f && long_ > 1.f && long_ < 20.f;
    s.car.halfWidth = std::min(wide * 0.41f, 1.15f), s.car.halfLength = long_ * (trailer ? 0.22f : 0.3f);
    s.car.halfTyre = kind == Kind::bicycle ? 0.03f : kind == Kind::motorbike ? 0.07f : wide > 2.3f ? 0.16f : 0.12f;
    return s;
}
// Is something over it? Kept for the place; as long as it is not known, what was true a moment ago goes on.
bool snowCovered(const Vector3& at, bool& last) {
    auto& roofs = g_snowMovers.roofs;
    auto is = roofs.at(at.x, at.y, at.z);
    if (const ULONGLONG now = GetTickCount64(); is == vinco::snowtracks::Roofs::unknown && roofs.mayAsk(now)) {
        float top = 0.f;
        roofs.learn(at.x, at.y, at.z, groundZ(at, &top) && top > at.z + vinco::snowtracks::kRoofOver, now);
        is = roofs.at(at.x, at.y, at.z);
    }
    if (is != vinco::snowtracks::Roofs::unknown) last = is == vinco::snowtracks::Roofs::covered;
    return last;
}
void snowRolls(const Vehicle& v, vinco::snowtracks::Wheels& wheels, bool& covered, bool own, bool trailer = false) {
    const SnowShape& shape = snowShapeOf(v, trailer);
    if (!shape.rolls) return wheels.lift();
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
    if (ENTITY::IS_ENTITY_IN_AIR(v) || ENTITY::IS_ENTITY_IN_WATER(v) || snowCovered(at, covered)) return wheels.lift();
    vinco::snowtracks::Car car = shape.car;
    car.x = at.x, car.y = at.y, car.heading = ENTITY::GET_ENTITY_HEADING(v), car.speed = ENTITY::GET_ENTITY_SPEED(v), car.own = own, car.behind = !own || trailer;
    for (const auto& p : wheels.roll(car, GetTickCount64(), g_snowCourse.tracks())) g_snowCourse.wear().roll(p.ax, p.ay, p.bx, p.by);
}
void snowTracksOfYours() {
    SnowMovers& m = g_snowMovers;
    const Ped p = me();
    const bool inside = INTERIOR::GET_INTERIOR_FROM_ENTITY(p) != 0;
    const Vehicle v = PED::IS_PED_SITTING_IN_ANY_VEHICLE(p) ? myVehicle() : Vehicle{};
    if (v != m.yours) m.yours = v, m.trailer = {}, m.nextTrailer = 0, m.wheels.lift(), m.towed.lift(), m.feet.lift();
    if (inside) return m.wheels.lift(), m.towed.lift(), m.feet.lift();
    if (!v.valid()) {
        // On the bed of a lorry, on a train or a boat you walk on that, not in the snow.
        if (!g_snowCourse.openForFeet() || !PED::IS_PED_ON_FOOT(p) || ENTITY::IS_ENTITY_IN_AIR(p) || ENTITY::IS_ENTITY_IN_WATER(p) || PED::IS_PED_ON_VEHICLE(p, FALSE)) return m.feet.lift();
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        if (snowCovered(at, m.covered)) return m.feet.lift();
        return m.feet.walk(at.x, at.y, GetTickCount64(), ENTITY::GET_ENTITY_SPEED(p), g_snowCourse.tracks());
    }
    snowRolls(v, m.wheels, m.covered, true);
    if (const ULONGLONG now = GetTickCount64(); now >= m.nextTrailer) {
        m.nextTrailer = now + 1000;
        static const bool can = nativeExists(0x613CF8BE307985DCull) != FALSE;
        Out<Entity> cell;
        const Vehicle hangs = can && VEHICLE::GET_VEHICLE_TRAILER_VEHICLE(v, cell.cell()) ? cell.value() : Vehicle{};
        if (hangs != m.trailer) m.trailer = hangs, m.towed.lift();
    }
    if (m.trailer.valid() && ENTITY::DOES_ENTITY_EXIST(m.trailer)) snowRolls(m.trailer, m.towed, m.coveredTrailer, true, true);
}
void snowTracksOfOthers() {
    SnowMovers& m = g_snowMovers;
    if (const ULONGLONG now = GetTickCount64(); now >= m.nextList) {  // who is there: once a second. Everybody keeps his wheels as long as he is in the list
        m.nextList = now + 1000;
        for (SnowMover& o : m.others) o.listed = false;
        std::vector<Entity> found;
        const auto take = [&](bool person) {
            for (const Entity& e : found) {
                if (e == m.yours || e == m.trailer || e == me()) continue;
                const auto it = std::find_if(m.others.begin(), m.others.end(), [&](const SnowMover& o) { return o.who == e; });
                if (it != m.others.end()) it->listed = true;
                else m.others.push_back({e, {}, {}, person});
            }
        };
        vhgs::nearbyCarsShared(70.f, 14, &found), take(false);
        found.clear();
        if (g_snowCourse.openForFeet()) vhgs::nearbyPeopleShared(30.f, 8, &found), take(true);
        m.others.erase(std::remove_if(m.others.begin(), m.others.end(), [](const SnowMover& o) { return !o.listed; }), m.others.end());
    }
    for (int i = 0; i < kSnowOthersATick && i < static_cast<int>(m.others.size()); ++i) {
        SnowMover& o = m.others[m.turn++ % m.others.size()];
        if (!ENTITY::DOES_ENTITY_EXIST(o.who)) {
            o.wheels.lift(), o.feet.lift();
        } else if (!o.person) {
            snowRolls(Vehicle(o.who), o.wheels, o.covered, false);
        } else if (const Ped p = Ped(o.who); !PED::IS_PED_ON_FOOT(p) || ENTITY::IS_ENTITY_IN_AIR(p) || ENTITY::IS_ENTITY_IN_WATER(p)) {
            o.feet.lift();
        } else {
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
            if (snowCovered(at, o.covered)) o.feet.lift();
            else o.feet.walk(at.x, at.y, GetTickCount64(), ENTITY::GET_ENTITY_SPEED(p), g_snowCourse.tracks(), false);
        }
    }
}
// `may`: no mission. In one all of it goes, and afterwards as much snow lies as before.
void snowPatches(vinco::snow::Wish& wish, bool may) {
    static bool was = false;
    static int kind = 0;
    const bool row = wish.ground != 0;
    if (!row) g_snowNoMap = false;
    if (row) kind = wish.ground;
    const bool tracks = (g_snowTracks || g_snowTracksAsked) && g_snowCourse.openForTracks(), wanted = g_snowCourse.open() && !g_snowNoMap && (g_snowPatches ? row || g_snowCourse.lies() : tracks && row);
    if (!may || !wanted) {
        if (std::exchange(was, false)) wanted ? g_snowCourse.rest() : g_snowCourse.forget(), g_snowMovers = {}, g_snowRoofs.forget(), vinco::snow::map({});
        else if (!wanted && g_snowCourse.lies()) g_snowCourse.forget();
        return;
    }
    if (was && !vinco::snow::mapWaits() && !vinco::snow::mapWhyNot().empty()) {  // said in the log already. Else it would be tried with every new track
        g_snowNoMap = true, was = false, g_snowCourse.forget(), g_snowMovers = {}, vinco::snow::map({});
        return;
    }
    was = true;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    if (tracks && g_snowCourse.ready()) snowTracksOfYours(), snowTracksOfOthers();
    vinco::snowcover::In in{true, row, at.x, at.y, GetTickCount64(), g_snowSpeed, tracks, wish.falling != 0};
    in.grows = g_snowPatches, in.waits = vinco::snow::mapWaits(), in.makes = vinco::ownpicture::lastMs();
    in.close = tracks && !PED::IS_PED_SITTING_IN_ANY_VEHICLE(me());
    if (g_snowRoofsToo) {
        // The map knows one height only: bare under a roof is bare on it, too (625, seen from above). So whoever looks from high up gets the roofs white.
        static float floor = 0.f;
        const uint32_t before = g_snowRoofs.count();
        snowRoofs(at);
        if (g_snowRoofs.count() != before) floor = at.z - 1.f;
        const float eye = CAM::GET_FINAL_RENDERED_CAM_COORD().z;
        if (!vinco::snowroofs::fromAbove(g_snowAbove, eye - floor)) in.roofs = &g_snowRoofs;
    }
    if (g_snowCourse.tick(in)) vinco::snow::map({g_snowCourse.picture(), g_snowCourse.plan().points, g_snowCourse.plan().area, false, vinco::snowmap::Frame::turned});
    if (g_snowPatches) wish.ground = g_snowCourse.ready() && g_snowCourse.lies() ? kind : 0;  // also while it melts; not before there is a first picture
}
void snowTick() {
    vinco::snow::Wish wish{g_snowGround, g_snowFalling};
    if (wish.ground || wish.falling || g_snowCourse.lies()) {  // never in a mission or an activity: their sky and light are their own
        static ULONGLONG next = 0;
        static bool may = false;
        if (const ULONGLONG now = GetTickCount64(); now >= next) next = now + 500, may = me().valid() && vhports::wfix::missionNow() == 0;
        snowPatches(wish, may);
        if (!may) wish = {};
    } else {
        snowPatches(wish, false);
    }
    if (wish.falling) {
        const int hour = CLOCK::GET_CLOCK_HOURS();
        vinco::snow::daylight(hour >= 7 && hour < 19);
    }
    const bool sky = wish.ground && (vinco::weather::lent() || vinco::snow::lies()) ? vinco::weather::lend(g_snowSky, GetTickCount64(), g_wish.nature.skyStays) : (vinco::weather::lendBack(), false);
    vinco::snow::underRainSky(sky && g_snowSky == kRainSky);
    wish.dry = sky && !wish.falling;  // it is a rain cloud, and rain does not go with snow
    vinco::snow::tick(wish, GetTickCount64());
    snowShade(wish.ground && vinco::snow::lies());
    static float put = 0.f;  // how wet the ground was made last
    static bool dry = true;  // snow does not shine like a wet road (510): dry while it lies, then as the row "Wet roads" has it. The first tick says so too: a menu before this one may have gone in the snow
    if (const bool lies = wish.ground && vinco::snow::lies(); lies != dry || (lies && vinco::snow::wet() != put)) {
        dry = lies;
        put = vinco::snow::wet();
        if (dry) vh::invoke<void>(0xA0A82DD5D52BBF6Eull, put);  // VINCO_SET_GROUND_WETNESS
        else wetRoads(g_wetRoads);
    }
    static ULONGLONG shaken = 0;  // and nobody gets wet of it
    if (const ULONGLONG now = GetTickCount64(); dry && (wish.falling || wish.dry) && now >= shaken) {
        shaken = now + 500;
        if (const Ped p = me(); p.valid()) PED::CLEAR_PED_WETNESS(p);
    }
}

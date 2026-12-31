// The rows of the stance and the tyres. Steps, places and names come out of the running game: menu/features/carcare.
namespace care = vinco::carcare;
int g_tyreSet = 0, g_stance = 0, g_stanceWhere = 0, g_tyreKind = 0;
std::vector<care::Tyres> g_tyreSets, g_tyreKinds{{"As the game made it", 0}};
std::vector<std::string> tyreNames() { return svc::namesOf(g_tyreSets); }
std::vector<std::string> tyreKindNames() { return svc::namesOf(g_tyreKinds); }
void fitTyres() {
    if (g_tyreSets.empty()) return notify(care::noListYet(true));
    care::fitTyres(g_tyreSets[static_cast<size_t>(std::clamp(g_tyreSet, 0, static_cast<int>(g_tyreSets.size()) - 1))], GetTickCount64());
}
// "Kind of tyre" fits at every step, and after a refusal it goes back to what the car has. From there the next step would ask for the same
// kind again, for ever: so a step passes what this car did not take, until you are at the first entry or every one was refused.
struct {
    Vehicle car;
    int shown = 0, asked = -1;     // where the row stood before the step; the entry that is being fitted
    std::vector<uint32_t> refused;  // by part
    void startAnew() { asked = -1, refused.clear(); }
    bool passes(int entry) const { return std::find(refused.begin(), refused.end(), g_tyreKinds[static_cast<size_t>(entry)].part) != refused.end(); }
    int from(int entry) {  // the entry a step to this one leads to. One that is not beside the last was chosen by itself
        const int all = static_cast<int>(g_tyreKinds.size()), way = entry == (shown + 1) % all ? 1 : entry == (shown + all - 1) % all ? all - 1 : 0;
        if (!way) return entry;
        for (int at = entry; at != shown; at = (at + way) % all)
            if (!passes(at)) return at;
        return refused.clear(), entry;
    }
    void fitted(int has) {  // read back: the car has this one now
        if (asked >= 0 && has != asked && !passes(asked)) refused.push_back(g_tyreKinds[static_cast<size_t>(asked)].part);
        if (asked == 0 && has == 0) refused.clear();
        asked = -1;
    }
} g_tyreSteps;
void fitTyreKind(int i) {
    if (i < 0 || i >= static_cast<int>(g_tyreKinds.size())) return;
    const Vehicle v = myVehicle();
    if (!(v == g_tyreSteps.car)) g_tyreSteps.startAnew(), g_tyreSteps.car = v;
    g_tyreKind = g_tyreSteps.shown = g_tyreSteps.from(i);
    g_tyreSteps.asked = v.valid() ? g_tyreKind : -1;
    care::fitKind(g_tyreKinds[static_cast<size_t>(g_tyreKind)], GetTickCount64());
}
void stanceStep(int direction) {
    care::stance(static_cast<care::Row>(std::clamp(g_stance, 0, care::kRows - 1)), static_cast<care::Where>(std::clamp(g_stanceWhere, 0, 2)), direction, GetTickCount64());
}
void stanceBack() {
    g_tyreSteps.startAnew();
    care::stanceBack(GetTickCount64());
}
// The sets when the game's list is there or has changed; the kinds of tyres also with the vehicle you sit in. That row shows the one the
// vehicle has: also after a kit has refused one, after UNDO and after a visit to a workshop. While one is being fitted it shows that one.
// Of both rows only what this model has not refused before (wsNoteRefused); what is refused now goes with the next vehicle you sit in.
std::vector<care::Tyres> notRefused(std::vector<care::Tyres> list, const Vehicle& v, uint64_t model) {
    care::Parts on;  // what the vehicle has fits it, whatever was noted
    care::partsOf(v, on);
    list.erase(std::remove_if(list.begin(), list.end(), [&](const care::Tyres& t) { return t.part && !care::holds(on, t.part) && wsMemory().holds(model, t.part); }), list.end());
    return list;
}
void tickTyreRows() {
    if (const care::TyresTried t = care::tyresTried(); t.part) wsNoteRefused(t.model, t.part, t.refused);
    static uint64_t model = 0;
    static unsigned goodsAre = 0, partsAre = 0;
    static care::Kind kind = care::Kind::car;
    static ULONGLONG next = 0;
    if (GetTickCount64() < next) return;
    next = GetTickCount64() + 500;
    if (static bool given = false; !given) care::useKinds(vehicleKind), given = true;
    if (vinco::carparts::state() != vinco::carparts::State::ready) return;
    const Vehicle v = myVehicle();
    const care::Kind now = v.valid() ? care::kindOf(v) : kind;
    const uint64_t modelNow = v.valid() ? ENTITY::GET_ENTITY_MODEL(v) : model;
    const bool fresh = goodsAre != vinco::goods::version() || partsAre != vinco::carparts::version() || modelNow != model;
    model = modelNow;
    if (fresh) g_tyreSets = notRefused(care::tyreSets(), v, model), svc::refill("Tyre set", tyreNames(), g_tyreSet);
    if (fresh || now != kind) g_tyreKinds = notRefused(care::tyreKinds(now), v, model), svc::refill("Kind of tyre", tyreKindNames(), g_tyreKind), g_tyreSteps.startAnew(), g_tyreSteps.shown = g_tyreKind;
    goodsAre = vinco::goods::version(), partsAre = vinco::carparts::version(), kind = now;
    care::Parts parts;
    if (!v.valid() || care::busy() || !care::partsOf(v, parts)) return;
    g_tyreKind = g_tyreSteps.shown = care::kindOn(g_tyreKinds, parts);
    if (v == g_tyreSteps.car) g_tyreSteps.fitted(g_tyreKind);
}

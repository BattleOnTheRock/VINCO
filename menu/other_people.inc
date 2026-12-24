// Height and build of other people (2026-12-22, [Lab]). Included by menu.cpp after character_height.inc, whose function
// and lock handling it uses, and after the body shape code (the same controls as your own body, here all fat and all muscle
// at once). A change holds as long as the person exists: the height is looked at every second, the body like your own.
namespace vhother {
int g_who = 0, g_height = 5, g_fat = 2, g_muscle = 2;  // the rows; 5 = 100 %, 2 = "Own"
constexpr int kLow = 90, kStep = 2, kCount = 21, kOwn = 5;
constexpr size_t kMost = 8;
int percent(int pick) { return kLow + kStep * std::clamp(pick, 0, kCount - 1); }
std::vector<std::string> heights() {
    std::vector<std::string> o;
    for (int i = 0; i < kCount; ++i) o.push_back(i == kOwn ? "Their own" : std::to_string(percent(i)) + " %");
    return o;
}
struct One {
    Ped who{};
    std::string name;
    int height = kOwn, fat = 2, muscle = 2, again = 0;
    float target = 1.f;                      // the scale they have now: the share of their own
    ULONGLONG next = 0;
    vinco::body::shape::Shape body;          // their own values, and what was written last
    vinco::body::shape::Fights left;         // what an animation of theirs sets back
};
std::vector<One> g_list;

// Their body controls, one pass. -1: no such controls on this person, else how many are held.
int shape(One& o) {
    const vinco::body::shape::Rows rows{o.fat, o.muscle};
    int percent[kBodyControlCount];
    for (int i = 0; i < kBodyControlCount; ++i) percent[i] = vinco::body::shape::wished(rows, 0, i);
    return o.body.pass(o.who, percent, GetTickCount64(), o.left);
}
void ownAgain(One& o) {
    if (!ENTITY::DOES_ENTITY_EXIST(o.who)) return;
    float was = 0.f, now = 0.f;
    if (o.height != kOwn && vhheight::ready()) vhheight::scale(o.who, 0.f, &was, &now);
    o.fat = o.muscle = 2;
    shape(o);
}
void allBack(bool tell) {
    const size_t n = g_list.size();
    for (One& o : g_list) ownAgain(o);
    g_list.clear();
    if (tell) notify(n ? "Other people: " + std::to_string(n) + (n == 1 ? " person is back to their own" : " people are back to their own") : "Other people: nobody is changed");
}
void changeOne(const Ped& p) {
    auto it = std::find_if(g_list.begin(), g_list.end(), [&](const One& o) { return o.who == p; });
    if (it == g_list.end()) {
        if (g_list.size() >= kMost) ownAgain(g_list.front()), g_list.erase(g_list.begin());  // the one changed first makes room
        g_list.emplace_back();
        it = std::prev(g_list.end());
        it->who = p, it->name = shownPersonName(p);
    }
    One& o = *it;
    const bool hadHeight = o.height != kOwn;
    o.height = std::clamp(g_height, 0, kCount - 1), o.fat = std::clamp(g_fat, 0, 6), o.muscle = std::clamp(g_muscle, 0, 6), o.again = 0, o.left = {};
    float was = 0.f, now = 0.f;
    const float before = PED::_GET_PED_HEIGHT(p);
    int done = vhheight::kDone;
    if (o.height != kOwn || hadHeight) {
        float own = 1.f;
        done = vhheight::ready() ? vhheight::scale(p, 0.f, &was, &own) : vhheight::kNobody;  // their own first, then the share of it
        now = own, o.target = own * static_cast<float>(percent(o.height)) / 100.f;
        if (done == vhheight::kDone && o.height != kOwn) done = vhheight::scale(p, o.target, &own, &now);
    }
    const float after = PED::_GET_PED_HEIGHT(p);
    const bool wantsBody = o.fat != 2 || o.muscle != 2;
    const int held = shape(o);
    o.next = GetTickCount64() + 1500;
    char b[240];
    snprintf(b, sizeof(b), "VINCO: other person: %s, height %d %% (%.3f -> %.3f m, scale %.3f -> %.3f), fat %d, muscle %d, body controls held %d", o.name.c_str(),
             percent(o.height), before, after, was, now, kBodyStepPct[o.fat], kBodyStepPct[o.muscle], held);
    logLine(b);
    std::string text = o.name + ": ";
    text += done == vhheight::kDone ? std::to_string(percent(o.height)) + " % height" : "the height could not be changed";
    if (wantsBody) text += held < 0 ? ", no body controls on this person" : ", body changed";
    notify(text);
    if (o.height == kOwn && (!wantsBody || held < 0)) g_list.erase(it);
}
void change() {
    std::vector<Ped> who;
    if (g_who == 2) {
        for (const Ped& g : g_guards) if (alivePed(g)) who.push_back(g);
        if (who.empty()) return notify("Other person: you have no bodyguards");
        if (who.size() > kMost) who.resize(kMost);
    } else if (g_who == 1) {
        if (!needPerson()) return;
        who.push_back(g_peopleSel);
    } else {
        if (const auto target = aimedPerson()) who.push_back(target.who);
        else return notify("Other person: aim at a person first, the menu remembers it for 30 s");
    }
    const Ped self = me();
    for (const Ped& p : who)
        if (p != self && p != otherCharacter() && PED::IS_PED_HUMAN(p)) changeOne(p);
        else notify("Other person: not Jason or Lucia, and no animals. Your own body has its own rows");
}
void tick() {
    if (g_list.empty()) return;
    if (!g_labsEnabled) return allBack(false);
    static LONGLONG s_next = 0, s_hz = 0;
    LARGE_INTEGER from{}, to{};
    if (!s_hz) QueryPerformanceFrequency(&to), s_hz = to.QuadPart;
    QueryPerformanceCounter(&from);
    if (from.QuadPart < s_next) return;
    const ULONGLONG t = GetTickCount64();
    for (size_t i = 0; i < g_list.size();) {
        One& o = g_list[i];
        if (!ENTITY::DOES_ENTITY_EXIST(o.who)) { g_list.erase(g_list.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
        ++i;
        shape(o);
        if (t < o.next || o.height == kOwn || !vhheight::ready() || !PED::IS_PED_ON_FOOT(o.who) || ENTITY::IS_ENTITY_DEAD(o.who)) continue;
        o.next = t + 1000;
        float was = 0.f, now = 0.f;
        const float want = o.target;
        if (vhheight::scale(o.who, -1.f, &was, &now) != vhheight::kDone || std::fabs(now - want) < 0.005f) continue;
        if (++o.again > 40) { o.height = kOwn; continue; }  // the game wants its own height here: no tug of war
        vhheight::scale(o.who, want, &was, &now);
    }
    QueryPerformanceCounter(&to);
    s_next = to.QuadPart + std::min<LONGLONG>((to.QuadPart - from.QuadPart) * 20, s_hz / 2);  // never more than 5 % of the time
}
}  // namespace vhother

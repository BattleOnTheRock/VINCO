// The talk menu (2026-12-22, asked for): on foot and with empty hands you look at a person, a short right click opens a small
// menu beside them: greet, compliment, small talk, money, come along, wait, apologise, insult, threaten, send away. Greeting,
// insulting and thanking use the game's own street lines (the request of vh.say); the rest is not voiced and shows
// as a line of text, but people react: they turn to you, walk with you, leave, raise their hands, run or fight. The game's own
// focus on them (right button held) is kept away as long as this is on, except for people of the story or of an event. Included by game_state.inc inside vhgs, after hud_widgets.inc.
// Tasks go only to living people within 45 m, never while the game stands, never to the story's people (storyPerson) and never in a mission,
// your guards, the second character, somebody in a car or somebody who fights you. The game gets its input back when the
// menu closes: a choice that ends it, Esc, right click, W A S D, 15 s without a choice, the person too far away.
// Whom you can talk to - how far, how high, nothing between you - is one rule for the hint and the click (talk_reach.h).
// The panel itself - its place beside the person, the keys, the mouse - is a question of notes_core.h (later that day).
// A mod may take the person instead (vh.on_talk: Better Life's Conversations); without one these ten rows come up.
// Below the ten stand the game's own two answers (game_people.inc): they give the person to the game, so that its events stay possible.
int g_talk = 1;  // PEOPLE > Nearby > Talk menu: 0 off, 1 short right click, 2 the same without the hint
bool g_talkSheet = false;  // the page renderer (tests) shows a sample
enum TalkAct { T_GREET, T_PRAISE, T_CHAT, T_GIVE, T_ALONG, T_WAIT, T_SORRY, T_INSULT, T_THREAT, T_AWAY, T_COUNT };
enum TalkLine : uint32_t { L_GREET = 0x9C023ECAu, L_FRIENDLY = 0x9123729Au, L_TAUNT = 0x7544FF0Bu, L_THANKS = 0x697B520Fu, L_BYE = 0x9AE2B3FCu, L_INSULT = 0xA2BF3AD2u };
enum TalkLaterWhat { LATER_SAY, LATER_FLEE, LATER_RELEASE, LATER_CALM };
struct TalkMind { Ped who; int mood = 0; uint32_t done = 0; int greets = 0; };  // what a person thinks of you (-4..4), what was done already, how often you said hello
struct TalkLater { ULONGLONG at; Ped who; int what; uint32_t line; };
struct TalkState {
    Ped seen;                 // the person you look at and can talk to: the hint, the click
    vhtalk::Reach reach;      // since when, and whether nothing is between you
    ULONGLONG lookAt = 0;
    float sx = 0.f, sy = 0.f; // where they are on the screen
    ULONGLONG pressedAt = 0, askedAt = 0;  // the right button went down on them; a mod's question was up
    Ped pressed;
    bool right = false;
    bool keeps = false, gameNear = false;  // the game does not get the right button now; somebody of the game's stands near
    bool open = false, tasked = false;
    int panel = 0;            // the question in the panels
    Ped who, along;           // the one you talk to, the one who walks with you
    ULONGLONG alongAt = 0, saidUntil = 0;
    std::string name, said;
    std::vector<Ped> people;
    ULONGLONG listAt = 0;
} g_tk;
std::deque<TalkMind> g_tkMinds;
std::vector<TalkLater> g_tkLater;

TalkMind& talkMind(const Ped& p) {
    for (TalkMind& m : g_tkMinds) if (m.who == p) return m;
    if (g_tkMinds.size() >= 32) g_tkMinds.pop_front();
    g_tkMinds.push_back({p});
    return g_tkMinds.back();
}
// 0 easy-going, 1 nervous, 2 hot-headed: the same person stays the same
int talkTemper(const Ped& p) {
    const uint64_t h = (p.a ^ (p.b * 0x9E3779B97F4A7C15ull)) * 0xBF58476D1CE4E5B9ull;
    const int v = static_cast<int>((h >> 40) % 100);
    return v < 55 ? 0 : v < 80 ? 1 : 2;
}
bool talkCop(const Ped& p) {
    std::string n = personName(p);
    for (char& c : n) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return n.find("police") != std::string::npos || n.find("officer") != std::string::npos || n.find("sheriff") != std::string::npos;
}
float talkDistance(const Ped& p) { return distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE)); }
bool talkReach(const Ped& p) { return alivePed(p) && talkDistance(p) < 45.f && !worldStands(); }  // tasks only here (see the crash of 2026-12-22)
void talkSay(const Ped& p, uint32_t line) {
    static const bool can = nativeExists(0xD72BDB9D71FB0122ull) != FALSE;
    if (!can || !p.valid()) return;
    vh::invoke<BOOL>(0xD72BDB9D71FB0122ull, p, reinterpret_cast<Any>(vhspeech::request(line)));
}
void talkLater(const Ped& p, ULONGLONG ms, int what, uint32_t line = 0) {
    if (g_tkLater.size() < 32) g_tkLater.push_back({GetTickCount64() + ms, p, what, line});
}
void talkForget(const Ped& p) {  // what was planned for them no longer counts
    g_tkLater.erase(std::remove_if(g_tkLater.begin(), g_tkLater.end(), [&](const TalkLater& l) { return l.who == p; }), g_tkLater.end());
}
void talkRelease(const Ped& p) {  // back to their own life
    if (!talkReach(p)) return;
    if (gamesNow(p)) return giveToGame(p, false);  // the game's by now: what its script told them stays
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
    PED::SET_PED_KEEP_TASK(p, FALSE);
    TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    TASK::TASK_WANDER_STANDARD(p, 10.f, 10);
}
// The people of the story (2026-12-22, asked for): with them only the game's own options count, so that missions start and go on as
// they should. Whoever a script of the game holds, whoever speaks in one of its conversations, and every model that is made for
// the story, a mission or an event, also when they stand around in free roam. The street's models are a_, s_, g_ and u_; people of the
// street who bring an event of the game say so in other ways (gameHas, game_people.inc).
bool storyModel(uint64_t key) {
    static std::unordered_map<uint64_t, bool> known;
    if (const auto it = known.find(key); it != known.end()) return it->second;
    static bool asked = false;  // the list is empty until the library was opened once
    if (g_pedRecords.empty() && !asked && g_catalogLogger) asked = true, g_pedRecords = g_catalogLogger->Snapshot("ped");
    char hex[24];
    snprintf(hex, sizeof(hex), "0x%016llX", static_cast<unsigned long long>(key));
    for (const auto& r : g_pedRecords)
        if (_stricmp(r.model_hash.c_str(), hex) == 0) return known[key] = vhperson::ofStory(r.model_name, r.model_class);
    return g_pedRecords.empty() ? false : known[key] = false;
}
bool storyPerson(const Ped& p) {
    static const bool talks = nativeExists(0xEE263907AB4E780Eull) != FALSE, speaks = nativeExists(0x338F7B0B33655E72ull) != FALSE;
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) return false;
    return ENTITY::IS_ENTITY_A_MISSION_ENTITY(p) || storyModel(ENTITY::GET_ENTITY_MODEL(p)) || (speaks && AUDIO::IS_SCRIPTED_SPEECH_PLAYING(p)) ||
           (talks && AUDIO::_IS_PED_IN_ANY_CONVERSATION(p, FALSE)) || gameHas(p) != NOT_THE_GAMES;
}
// The game's IS_PED_ON_FOOT says no as soon as somebody means to get into a car, long before they are there (2026-12-22: at a petrol
// station for two minutes of people who stood before the player). They can be talked to like anybody else.
bool afoot(const Ped& p) {
    return PED::IS_PED_ON_FOOT(p) || !(PED::IS_PED_SITTING_IN_ANY_VEHICLE(p) || PED::IS_PED_SWIMMING(p) || PED::IS_PED_CLIMBING(p));
}
// Who can be talked to at all.
bool talkFits(const Ped& p) {
    if (!alivePed(p) || p == me() || p == otherCharacter() || isGuard(p) || PED::IS_PED_A_PLAYER(p)) return false;
    if (!PED::IS_PED_HUMAN(p) || !afoot(p) || PED::IS_PED_RAGDOLL(p)) return false;
    if (!(p == g_tk.along) && storyPerson(p)) return false;
    return !PED::IS_PED_IN_COMBAT(p, me()) && !PED::IS_PED_FLEEING(p);
}
bool talkHandsFree() {
    const Ped p = me();
    if (!p.valid() || !PED::IS_PED_ON_FOOT(p) || PED::IS_PED_RAGDOLL(p) || ENTITY::IS_ENTITY_DEAD(p)) return false;
    static bool free = false;
    static ULONGLONG at = 0;
    if (GetTickCount64() - at > 200) {
        at = GetTickCount64();
        // cuffed: under arrest the hint stood in your own face (picture 009 of 2026-12-22, 23:26)
        free = !WEAPON::IS_PED_ARMED(p, 7) && !PED::IS_PED_IN_MELEE_COMBAT(p) && !TASK::IS_PED_CUFFED(p);
    }
    return free;
}
// Somebody at work: the models of staff begin with "s_".
bool staffOf(const Ped& p) { return personName(p).rfind("s_", 0) == 0; }
Vector3 talkHead(const Ped& p) {
    static const int kHead = static_cast<int>(joaat("skel_head"));
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE), head = PED::GET_PED_BONE_COORDS(p, kHead, vec(0.f, 0.f, 0.f));
    return distanceBetween(at, head) < 2.f ? head : vec(at.x, at.y, at.z + 0.65f);  // no answer: about where it is on somebody who stands
}
// Is nothing between your head and theirs? Which lines are drawn, and why a counter does not count: talk_reach.h. At most three, most of the time one.
bool talkClear(const Ped& p, float flat) {
    namespace viewing = vinco::viewing;
    const Vector3 a = talkHead(me()), b = talkHead(p);
    // 6: nothing without a body and nothing one sees through, such as a fence of wire, stops the line, but glass does (7 is the usual one, 1 of it: glass does not)
    const bool pane = vhtalk::paneCounts(staffOf(p), flat);
    const int what = viewing::kWorld | viewing::kThings | (pane ? viewing::kGlass : 0), options = pane ? 6 : 7;
    for (int i = 0; i < vhtalk::kLines; ++i) {
        const vhtalk::Line l = vhtalk::lineOf({a.x, a.y, a.z}, {b.x, b.y, b.z}, i);
        const viewing::Hit hit = viewing::ray(vec(l.from.x, l.from.y, l.from.z), vec(l.to.x, l.to.y, l.to.z), me(), what, options);
        if (!hit.any || hit.thing == p) return true;
    }
    return false;
}
// The person in the middle of the view whom you can talk to: the nearest to the centre wins.
void talkLook() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_tk.listAt >= 400) {
        g_tk.listAt = now;
        g_tk.people.clear();
        g_tk.gameNear = false;
        for (const Ped& p : peopleNearby(9.f, 12)) {
            if (talkFits(p)) g_tk.people.push_back(p);
            else if (alivePed(p) && !ourOwn(p) && storyPerson(p)) g_tk.gameNear = true;
        }
    }
    if (now - g_tk.lookAt < 60) return;
    g_tk.lookAt = now;
    const Vector3 mine = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    std::vector<vhtalk::Somebody> all;
    std::vector<vinco::ScreenPlace> where;
    all.reserve(g_tk.people.size()), where.reserve(g_tk.people.size());
    for (const Ped& p : g_tk.people) {
        vhtalk::Somebody one;
        vinco::ScreenPlace on{};
        if (alivePed(p)) {
            Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
            one.flat = std::hypot(at.x - mine.x, at.y - mine.y), one.up = at.z - mine.z;
            if (vhtalk::inReach(one.flat, one.up, true)) at.z += 0.45f, on = screenPlace(at);
            if (on) {
                const float room = 0.055f + 0.16f / std::max(1.f, talkDistance(p));  // close people fill more of the view
                one.who = personKey(p), one.off = std::hypot((on.x - 0.5f) / room, (on.y - 0.5f) / (room * 2.6f));
            }
        }
        all.push_back(one), where.push_back(on);
    }
    const int n = g_tk.reach.look(now, all, [&](size_t i) { return talkClear(g_tk.people[i], all[i].flat); });
    g_tk.seen = n < 0 ? Ped{} : g_tk.people[static_cast<size_t>(n)];
    if (n >= 0) g_tk.sx = where[static_cast<size_t>(n)].x, g_tk.sy = where[static_cast<size_t>(n)].y;
}
// Somebody at work (the models of staff begin with "s_"), or one whose model has no name here, while the game shows a hint.
bool sellsNow(const Ped& p) {
    const std::string name = personName(p);
    return promptsShown() > 0 && (staffOf(p) || name.rfind("0x", 0) == 0);
}
void talkClose(const char* why) {
    if (!g_tk.open) return;
    g_tk.open = false;
    vhpanels::close(std::exchange(g_tk.panel, 0));
    if (!strcmp(why, "game")) {  // the game wants them: nothing of ours comes any more
        talkForget(g_tk.who);
        if (g_tk.along == g_tk.who) g_tk.along = Ped{};
        giveToGame(g_tk.who, false);
    } else if (g_tk.tasked && !(g_tk.who == g_tk.along)) {
        bool planned = false;
        for (const TalkLater& l : g_tkLater) planned = planned || (l.who == g_tk.who && l.what != LATER_SAY);
        if (!planned) talkRelease(g_tk.who);
    }
    static int logs = 0;
    if (logs++ < 30) logLine((std::string("VINCO: talk menu: closed (") + why + ")").c_str());
}
const char* talkLabel(int act) {
    static const char* const kLabels[T_COUNT] = {"Greet", "Compliment", "Small talk", "Give $20", "Come along", "Wait here", "Apologise", "Insult", "Threaten", "Send away"};
    if (act == T_ALONG && g_tk.along.valid() && g_tk.along == g_tk.who) return "That's it, thanks";
    return kLabels[act];
}
// What the panel shows now: who, how they feel about you, what they just did, the ten things you can do and the game's own two answers.
void talkFill(vhnote::Ask& a, int feeling) {
    static const char* const kFeel[5] = {"Hates you", "Annoyed", "Neutral", "Friendly", "Likes you"};
    const int f = feeling <= -3 ? 0 : feeling < 0 ? 1 : feeling == 0 ? 2 : feeling < 3 ? 3 : 4;
    a.name = g_tk.name, a.side = kFeel[f], a.level = f;
    a.sideTone = f < 2 ? vhnote::T_BAD : f == 2 ? vhnote::T_QUIET : vhnote::T_GOOD;
    a.text = GetTickCount64() < g_tk.saidUntil ? g_tk.said : std::string();
    a.options.resize(T_COUNT);
    for (int i = 0; i < T_COUNT; ++i) {
        vhnote::Option& o = a.options[static_cast<size_t>(i)];
        o.id = std::to_string(i), o.text = talkLabel(i), o.right = i == T_GREET || i == T_INSULT ? "spoken" : "";
        o.danger = i == T_INSULT || i == T_THREAT;
    }
    if (g_talkSheet || gameRowsFor(g_tk.who)) addGameRows(a, gameWords(g_tk.who));
}
void talkDo(int act);
void talkOpen(const Ped& p) {
    vhpanels::close(std::exchange(g_tk.panel, 0));
    g_tk.open = true, g_tk.tasked = false, g_tk.who = p, g_tk.saidUntil = 0;
    g_tk.name = vinco::shorten(shownPersonName(p), 26);
    talkForget(p);
    // somebody sitting or leaning keeps doing it; others stop and turn to you
    if (talkReach(p) && !(p == g_tk.along) && !PED::IS_PED_USING_ANY_SCENARIO(p, FALSE)) {
        holdPerson(p);
        TASK::TASK_TURN_PED_TO_FACE_ENTITY(p, me(), 20000, 0.f, 0.f, 0.f);
        g_tk.tasked = true;
    }
    vhnote::Ask a;
    a.kind = vhnote::TALK, a.keep = true, a.seconds = 15.f;
    talkFill(a, talkMind(p).mood);
    a.answer = [](const std::string& id, const std::string& why) {
        const vhpanels::ByPlayer answer;
        if (!g_tk.open) return;
        if (id.empty()) return g_tk.panel = 0, talkClose(why.c_str());
        if (const int row = gameRow(id)) {
            const Ped p = g_tk.who;
            return talkClose("game"), leaveToGame(p, row);
        }
        talkDo(std::atoi(id.c_str()));
    };
    g_tk.panel = vhpanels::ask(std::move(a), p);
    if (!g_tk.panel) return talkClose("too many questions wait");
    static int logs = 0;
    char b[200];
    snprintf(b, sizeof(b), "VINCO: talk menu: open for %s, %.1f m, mood %d, temper %d%s", g_tk.name.c_str(), talkDistance(p), talkMind(p).mood, talkTemper(p), g_tk.tasked ? "" : " (left in place)");
    if (logs++ < 30) logLine(b);
}
void talkFlee(const Ped& p) {
    if (!talkReach(p)) return;
    holdPerson(p);
    vhpeds::flee(p, me());
    talkLater(p, 15000, LATER_CALM);
}
void talkFight(const Ped& p) {
    if (!talkReach(p)) return;
    holdPerson(p);
    vhpeds::fight(p, me());
    talkLater(p, 30000, LATER_CALM);
}
void talkEvent(const std::string& json);  // platform_pages.inc: "talked" for the Lua mods
bool talkToMods(const Ped& p);            // the same: a mod takes the person, or nobody does
void talkDo(int act) {
    const Ped p = g_tk.who;
    if (!talkReach(p)) return talkClose("they are gone");
    TalkMind& m = talkMind(p);
    const bool first = !(m.done & (1u << act));
    m.done |= 1u << act;
    const int temper = talkTemper(p), dice = rand() % 100;
    const bool cop = talkCop(p);
    std::string said;
    bool ends = false;
    const auto mood = [&](int by) { m.mood = std::clamp(m.mood + by, -4, 4); };
    const auto reply = [&](uint32_t line) { talkLater(p, 1100, LATER_SAY, line); };
    switch (act) {
    case T_GREET:
        talkSay(me(), L_FRIENDLY);  // the main characters' voices have this one, but not L_GREET
        ++m.greets;
        if (m.mood <= -2) reply(L_INSULT), said = "They remember you, and not fondly";
        else if (m.greets > 4) { if (m.greets == 6) mood(-1); reply(L_BYE); said = "You have said hello often enough"; }
        else if (m.greets > 2) said = "They nod. You two have met by now";
        else { if (first) mood(1); reply(L_FRIENDLY); said = m.mood >= 2 ? "They are glad to see you" : "They greet you back"; }
        break;
    case T_PRAISE:
        if (m.mood <= -2) said = "They do not believe a word";
        else if (first) { mood(1); reply(L_THANKS); said = temper == 1 ? "They blush" : "They smile"; }
        else if (temper == 2) mood(-1), said = "\"That's enough now\"";
        else said = "They heard that one before";
        break;
    case T_CHAT: {
        static const char* const kTalk[6] = {"\"Same heat as every day out here\"", "\"The traffic gets worse every week\"", "\"You are not from around here, are you?\"",
                                             "\"Did you hear the sirens last night?\"", "\"I would rather be at the beach\"", "\"Rent went up again. Of course it did\""};
        if (m.mood < 0) { said = "They do not want to talk to you"; break; }
        if (first) mood(1);
        said = kTalk[dice % 6];
        break;
    }
    case T_GIVE: {
        const vinco::Answer paid = vinco::ledger::wallet(-20);
        if (!paid.ok()) { m.done &= ~(1u << act); said = paid.text; break; }
        mood(2), reply(L_THANKS), said = "They take the $20 and thank you";
        break;
    }
    case T_ALONG:
        if (g_tk.along == p) { g_tk.along = Ped{}; reply(L_BYE); talkLater(p, 1500, LATER_RELEASE); said = "They go their own way again", ends = true; break; }
        if (cop) { said = "\"I am on duty\""; break; }
        if (m.mood < 1 || (m.mood == 1 && temper == 1)) { said = m.mood < 0 ? "Not with you" : "They do not know you well enough"; break; }
        if (alivePed(g_tk.along)) talkRelease(g_tk.along);
        holdPerson(p);
        g_tk.along = p, g_tk.alongAt = 0;
        said = "They come along, as long as you are on foot", ends = true;
        break;
    case T_WAIT:
        if (m.mood < 0) { said = "They will not wait for you"; break; }
        if (g_tk.along == p) g_tk.along = Ped{};
        holdPerson(p);
        TASK::TASK_STAND_STILL(p, 60000);
        talkLater(p, 60000, LATER_RELEASE);
        said = "They wait here for a minute", ends = true;
        break;
    case T_SORRY:
        if (m.mood < 0) mood(2), said = m.mood < 0 ? "It is a start" : "They accept it";
        else said = "\"What for?\"";
        break;
    case T_INSULT:
        talkSay(me(), L_INSULT);
        mood(-2), ends = true;
        if (cop) { reply(L_TAUNT); said = "\"Move along\""; ends = false; }
        else if (temper == 2 && dice < 60) talkFight(p), said = "They come at you";
        else if (temper == 1) talkFlee(p), said = "They run";
        else { reply(L_INSULT); talkLater(p, 2500, LATER_RELEASE); said = "They answer in kind and leave"; }
        break;
    case T_THREAT:
        talkSay(me(), L_TAUNT);
        mood(-3), ends = true;
        if (cop || (temper == 2 && dice < 70)) talkFight(p), said = cop ? "You threatened an officer" : "They do not scare that easily";
        else if (temper == 1 || dice < 50) {
            holdPerson(p);
            vhpeds::handsUp(p, 7000, me());
            talkLater(p, 7000, LATER_FLEE);
            said = "They raise their hands";
        } else talkFlee(p), said = "They run for it";
        break;
    default:
        if (first) mood(-1);
        if (g_tk.along == p) g_tk.along = Ped{};
        reply(L_BYE);
        talkLater(p, 900, LATER_RELEASE);
        said = "They leave", ends = true;
        break;
    }
    static const char* const kIds[T_COUNT] = {"greet", "praise", "chat", "give", "along", "wait", "sorry", "insult", "threaten", "away"};
    char who[64];
    snprintf(who, sizeof(who), "entity %p:%p", reinterpret_cast<void*>(p.a), reinterpret_cast<void*>(p.b));  // as tostring(entity) in the mods
    talkEvent(std::string("{\"what\":\"") + kIds[act] + "\",\"mood\":" + std::to_string(m.mood) + ",\"first\":" + (first ? "true" : "false") + ",\"who\":\"" + who + "\"}");
    static int logs = 0;
    if (logs++ < 60) logLine(("VINCO: talk menu: " + std::string(kIds[act]) + " -> " + said + " (mood " + std::to_string(m.mood) + ")").c_str());
    g_tk.said = said, g_tk.saidUntil = GetTickCount64() + 5000;
    if (ends) {
        notify(said);
        talkClose("done");
    }
}
void talkTick() {
    const ULONGLONG now = GetTickCount64();
    for (size_t i = 0; i < g_tkLater.size();) {  // answers and what they do a moment later
        if (now < g_tkLater[i].at || worldStands()) { ++i; continue; }
        const TalkLater l = g_tkLater[i];
        g_tkLater.erase(g_tkLater.begin() + static_cast<std::ptrdiff_t>(i));
        if (!talkReach(l.who)) continue;
        if (l.what != LATER_SAY && l.what != LATER_RELEASE && gamesNow(l.who)) { giveToGame(l.who, false); continue; }
        if (l.what == LATER_SAY) talkSay(l.who, l.line);
        else if (l.what == LATER_FLEE) talkFlee(l.who);
        else if (l.what == LATER_RELEASE) { if (!(g_tk.open && g_tk.who == l.who)) talkRelease(l.who); }
        else PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(l.who, FALSE);  // calm: whatever comes next is their own
    }
    const bool usable = g_talk && vhports::wfix::missionNow() != 1 && !g_open && !g_arrange && !screen() && !g_cleanMode && !g_freecam && playing() && gameInFront();
    // the one who walks with you
    if (g_tk.along.valid() && now - g_tk.alongAt > 1500) {
        g_tk.alongAt = now;
        if (!alivePed(g_tk.along) || talkDistance(g_tk.along) > 45.f) {
            g_tk.along = Ped{};
            notify("Whoever walked with you is gone");
        } else if (vhports::wfix::missionNow() == 1) {  // never in a mission: no task of ours any more, and whom its script has taken is left alone
            if (!ENTITY::IS_ENTITY_A_MISSION_ENTITY(g_tk.along)) talkRelease(g_tk.along);
            g_tk.along = Ped{};
            notify("Whoever walked with you goes their own way: a mission or activity began");
        } else if (!g_talk) {  // switched off: nothing of it stays
            talkRelease(g_tk.along), g_tk.along = Ped{};
            notify("They go their own way again");
        } else if (gamesNow(g_tk.along)) {  // an event of the game begins with them
            giveToGame(g_tk.along, false), g_tk.along = Ped{};
            notify("Whoever walked with you goes their own way: the game wants something of them");
        } else if (talkReach(g_tk.along) && talkDistance(g_tk.along) > 3.f && PED::IS_PED_ON_FOOT(me()))
            TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(g_tk.along, me(), vec(1.1f, -1.0f, 0.f), talkDistance(g_tk.along) > 9.f ? 3.f : 1.6f, -1, 0.75f, TRUE, FALSE, FALSE, FALSE, FALSE);
    }
    gamePeopleTick(g_tk.pressedAt ? g_tk.pressed : Ped{});
    const bool right = keyDownRaw(VK_RBUTTON);
    if (!g_tk.open) {
        const bool asked = vhpanels::g_notes.takes() == 1;  // a mod's question: the click that closes it is not one on a person
        if (asked) g_tk.askedAt = now;
        if (asked || now - g_tk.askedAt < 300 || !usable || !talkHandsFree()) { g_tk.seen = Ped{}, g_tk.reach.nobody(now), g_tk.pressedAt = 0, g_tk.right = right, g_tk.keeps = false; return; }
        talkLook();
        // The game's own focus on people of the street is not needed beside our menu (2026-12-28, asked for): it does not get the right button.
        // Decided before the press and kept until it is let go. With somebody of the story or of an event near it stays the game's.
        // Whoever works there and has a hint of the game on them sells something: that is the game's counter, and holding the button is the only way to buy
        // (2026-12-29, reported from a restaurant). A short click still opens our window.
        if (!right) g_tk.keeps = g_tk.seen.valid() && !g_tk.gameNear && !sellsNow(g_tk.seen);
        if (g_tk.keeps) blockGameKey(VK_RBUTTON);
        const bool ready = g_tk.seen.valid() && g_tk.reach.ready(now);  // as the hint: what it does not show cannot be clicked
        if (right && !g_tk.right && ready) g_tk.pressedAt = now, g_tk.pressed = g_tk.seen;
        if (!right && g_tk.right && g_tk.pressedAt && now - g_tk.pressedAt <= 240 && talkFits(g_tk.pressed) && g_tk.reach.still(now, personKey(g_tk.pressed))) {
            const vhpanels::ByPlayer you;  // what a mod says or asks now is the answer to your click
            if (!talkToMods(g_tk.pressed)) talkOpen(g_tk.pressed);
            else if (g_tk.along == g_tk.pressed) g_tk.along = Ped{};  // the mod says where they go now
        }
        else if (right && !g_tk.right && !ready) {
            static int logs = 0;
            char b[120];
            snprintf(b, sizeof(b), "VINCO: talk menu: right click, nobody to talk to in the middle of the view (%d people near)", static_cast<int>(g_tk.people.size()));
            if (logs++ < 10) logLine(b);
        }
        if (!right) g_tk.pressedAt = 0;
        g_tk.right = right;
        return;
    }
    g_tk.right = right;
    if (!usable) return talkClose("another screen");
    if (!alivePed(g_tk.who) || talkDistance(g_tk.who) > 12.f) return talkClose("too far away");
    if (vhnote::Ask* a = vhpanels::g_notes.find(g_tk.panel)) talkFill(*a, talkMind(g_tk.who).mood);
    else talkClose("the panel is gone");
}
void talkStop() {  // the menu unloads: nobody stays frozen
    if (g_tk.open) talkClose("the menu unloads");
    if (alivePed(g_tk.along)) talkRelease(g_tk.along);
    g_tk.along = Ped{};
}
// Somebody to talk to by a right click, and where they are (0..1). The panels draw the hint, as every other one (notes_core.h).
bool talkHint(float& x, float& y) {
    if (g_tk.open || g_talk != 1 || g_widgetsHidden || !g_tk.seen.valid() || !g_tk.reach.ready(GetTickCount64()) || !g_scene.says(vhscene::TALK_HINT_, true)) return false;
    x = g_tk.sx, y = g_tk.sy;
    return true;
}
// PREVIEW: the page renderer's sample.
void talkDraw(bool preview) {
    if (!preview) return;
    const ULONGLONG now = GetTickCount64();
    g_tk.name = "Beach visitor", g_tk.said = "They greet you back", g_tk.saidUntil = now + 1000;
    vhnote::Ask a;
    talkFill(a, 1);
    vhpanels::sample(a);
}

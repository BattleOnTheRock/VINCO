// The talk menu (2026-12-22, asked for): on foot and with empty hands you look at a person, a short right click opens a small
// menu beside them: greet, compliment, small talk, money, come along, wait, apologise, insult, threaten, send away. Greeting,
// insulting and thanking use the game's own street lines (the request of vh.say); the rest is not voiced and shows
// as a line of text, but people react: they turn to you, walk with you, leave, raise their hands, run or fight. Holding the
// right button stays the game's own focus with its key prompts. Included by game_state.inc inside vhgs, after hud_widgets.inc.
// Tasks go only to living people within 45 m, never while the game stands, never to the story's people (storyPerson) and never in a mission,
// your guards, the second character, somebody in a car or somebody who fights you. The game gets its input back when the
// menu closes: a choice that ends it, Esc, right click, W A S D, 15 s without a choice, the person too far away.
// The panel itself - its place beside the person, the keys, the mouse - is a question of notes_core.h (later that day).
// A mod may take the person instead (vh.on_talk: Better Life's Conversations); without one these ten rows come up.
int g_talk = 1;  // PEOPLE > Nearby > Talk menu: 0 off, 1 short right click, 2 the same without the hint
bool g_talkSheet = false;  // the page renderer (tests) shows a sample
enum TalkAct { T_GREET, T_PRAISE, T_CHAT, T_GIVE, T_ALONG, T_WAIT, T_SORRY, T_INSULT, T_THREAT, T_AWAY, T_COUNT };
enum TalkLine : uint32_t { L_GREET = 0x9C023ECAu, L_FRIENDLY = 0x9123729Au, L_TAUNT = 0x7544FF0Bu, L_THANKS = 0x697B520Fu, L_BYE = 0x9AE2B3FCu, L_INSULT = 0xA2BF3AD2u };
enum TalkLaterWhat { LATER_SAY, LATER_FLEE, LATER_RELEASE, LATER_CALM };
struct TalkMind { Ped who; int mood = 0; uint32_t done = 0; int greets = 0; };  // what a person thinks of you (-4..4), what was done already, how often you said hello
struct TalkLater { ULONGLONG at; Ped who; int what; uint32_t line; };
struct TalkState {
    Ped seen;                 // the person you look at (the hint), and since when
    ULONGLONG seenSince = 0, lookAt = 0;
    float sx = 0.f, sy = 0.f; // where they are on the screen
    ULONGLONG pressedAt = 0, askedAt = 0;  // the right button went down on them; a mod's question was up
    Ped pressed;
    bool right = false;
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
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
    PED::SET_PED_KEEP_TASK(p, FALSE);
    TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    TASK::TASK_WANDER_STANDARD(p, 10.f, 10);
}
// The people of the story (2026-12-22, asked for): with them only the game's own options count, so that missions start and go on as
// they should. Whoever a script of the game holds, whoever speaks in one of its conversations, and every model that is made for
// the story, a mission or an event, also when they stand around in free roam. The street's models are a_, s_, g_ and u_.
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
           (talks && AUDIO::_IS_PED_IN_ANY_CONVERSATION(p, FALSE));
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
// The person in the middle of the view, within 9 m: the nearest to the centre wins.
void talkLook() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_tk.listAt >= 400) {
        g_tk.listAt = now;
        g_tk.people.clear();
        for (const Ped& p : peopleNearby(9.f, 12)) if (talkFits(p)) g_tk.people.push_back(p);
    }
    if (now - g_tk.lookAt < 60) return;
    g_tk.lookAt = now;
    Ped best;
    float most = 1.f, bx = 0.f, by = 0.f;
    for (const Ped& p : g_tk.people) {
        if (!alivePed(p)) continue;
        Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        at.z += 0.45f;
        const auto on = screenPlace(at);
        if (!on) continue;
        const float room = 0.055f + 0.16f / std::max(1.f, talkDistance(p));  // close people fill more of the view
        const float off = std::hypot((on.x - 0.5f) / room, (on.y - 0.5f) / (room * 2.6f));
        if (off < most) most = off, best = p, bx = on.x, by = on.y;
    }
    if (!(best == g_tk.seen)) g_tk.seen = best, g_tk.seenSince = now;
    g_tk.sx = bx, g_tk.sy = by;
}
void talkClose(const char* why) {
    if (!g_tk.open) return;
    g_tk.open = false;
    vhpanels::close(std::exchange(g_tk.panel, 0));
    if (g_tk.tasked && !(g_tk.who == g_tk.along)) {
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
// What the panel shows now: who, how they feel about you, what they just did, the ten things you can do.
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
        } else if (talkReach(g_tk.along) && talkDistance(g_tk.along) > 3.f && PED::IS_PED_ON_FOOT(me()))
            TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(g_tk.along, me(), vec(1.1f, -1.0f, 0.f), talkDistance(g_tk.along) > 9.f ? 3.f : 1.6f, -1, 0.75f, TRUE, FALSE, FALSE, FALSE, FALSE);
    }
    const bool right = keyDownRaw(VK_RBUTTON);
    if (!g_tk.open) {
        const bool asked = vhpanels::g_notes.takes() == 1;  // a mod's question: the click that closes it is not one on a person
        if (asked) g_tk.askedAt = now;
        if (asked || now - g_tk.askedAt < 300 || !usable || !talkHandsFree()) { g_tk.seen = Ped{}, g_tk.pressedAt = 0, g_tk.right = right; return; }
        talkLook();
        if (right && !g_tk.right && g_tk.seen.valid()) g_tk.pressedAt = now, g_tk.pressed = g_tk.seen;
        if (!right && g_tk.right && g_tk.pressedAt && now - g_tk.pressedAt <= 240 && talkFits(g_tk.pressed) && talkDistance(g_tk.pressed) < 9.f) {
            if (!talkToMods(g_tk.pressed)) talkOpen(g_tk.pressed);
            else if (g_tk.along == g_tk.pressed) g_tk.along = Ped{};  // the mod says where they go now
        }
        else if (right && !g_tk.right && !g_tk.seen.valid()) {
            static int logs = 0;
            char b[120];
            snprintf(b, sizeof(b), "VINCO: talk menu: right click, nobody in the middle of the view (%d people near)", static_cast<int>(g_tk.people.size()));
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
// PREVIEW: the page renderer's sample.
void talkDraw(bool preview) {
    const ULONGLONG now = GetTickCount64();
    if (!preview && !g_tk.open) {
        if (g_talk != 1 || g_widgetsHidden || !g_tk.seen.valid() || now - g_tk.seenSince < 250 || !g_scene.says(vhscene::TALK_HINT_, true)) return;
        static const char* const kHint = "Right click: talk";
        const float w = 0.074f, h = 0.020f, x = std::clamp(g_tk.sx + 0.020f, 0.01f, 0.99f - w), y = std::clamp(g_tk.sy - 0.060f, 0.03f, 0.95f);
        wRound(x, y, w, h, h / 2, vhnote::ink(vhslate::kSurface, 0.86f));
        wRound(x + 0.0045f, y + h / 2 - 0.0030f, 0.0060f * 9.f / 16.f, 0.0060f, 0.0030f, vhnote::ink(vhslate::kMint, 1.f));
        wText(kHint, x + 0.0100f, y + 0.0040f, 0.0115f, vhnote::ink(vhslate::kText, 1.f), 0);
        return;
    }
    if (!preview) return;
    g_tk.name = "Beach visitor", g_tk.said = "They greet you back", g_tk.saidUntil = now + 1000;
    vhnote::Ask a;
    talkFill(a, 1);
    vhpanels::sample(a);
}

// Whose is this person just now, the game's or anybody's? (2026-12-28, asked for by a player: people of the street bring events of the game, and you have to
// give one of its two answers for them to begin.) One place says it, and the talk menu, vh.story_person and with it all mods ask here (gameHas).
// What it reads, all of it only read in the program and not yet seen at a person of an event:
//   marker    a script of the game pinned a marker of the map to them (features/game_answers.h)
//   asked     a script of the game shows a hint while the game has them in its focus, that is while you hold the right button on them
//   choice    two hints of a script stand there without a button: whoever is close is left alone. Seen in a log of 2026-12-28: "Decline, Give cigarette"
//   left      you gave them to the game yourself, with one of the last two rows of the talk window: for a minute no mod touches them
// Everybody in the street has the game's own answers while the button is held; those alone say nothing. Whom a mod brought or took over is never the game's here.
// While our window is open the game gets no key, so it closes as soon as one of these begins (watchTalk, called by notes.inc). Reads only; changes nothing in
// the game except to let go of a person. Included by game_state.inc inside vhgs, before talk_menu.inc.
bool g_gameFirst = true;  // PEOPLE > Nearby > The game's own talk comes first
constexpr ULONGLONG kLeftFor = 60000, kOwnVoice = 8000;
constexpr float kChoiceNear = 5.f;
enum GameWhy { NOT_THE_GAMES, HAS_MARKER, WAS_ASKED, CHOICE_STANDS, LEFT_TO_GAME, HELD_BY_SCRIPT, IN_CONVERSATION };
struct GameSeen {  // what the last look at somebody gave: for the log and for the test that only watches
    ULONGLONG at = 0;
    std::string who, lines;
    float far_ = 0.f;
    bool held = false, marker = false;
    int why = NOT_THE_GAMES;
};
struct GamePeople {
    vinco::gameanswers::Told told;
    vinco::gameanswers::Window window;
    std::vector<vinco::gameanswers::Spot> marked;
    bool markedRead = false;
    ULONGLONG markedAt = 0, lookedAt = 0, leftAt = 0, voiceAt = 0, watchedAt = 0;
    uint32_t voices = 0;
    Ped left, focus;
    bool wanders = false;          // they were told nothing since they were let go: their way goes on in a moment
    int question = 0, before = 0;  // the window that is watched, and what they were when the first one about them opened
    uint64_t about = 0;
    int twice = 0;
    int marks = 0, looks = 0;      // for the test: how many markers on people were read, how often it was looked
    GameSeen last;
} g_gp;

uint64_t personKey(const Ped& p) { return p.valid() ? (p.a ^ (p.b * 0x9E3779B97F4A7C15ull)) | 1u : 0; }
const char* gameWhyText(int why) {
    static const char* const k[] = {"nobody of the game's", "a marker of a script is on them", "a script asks something about them", "a choice of a script stands there", "left to the game by you",
                                    "a script holds them", "in a conversation of the game"};
    return k[std::clamp(why, 0, static_cast<int>(std::size(k)) - 1)];
}
// Whom a mod or the menu brought, took over or leads: the game holds them the same way, and still they are ours.
bool ourOwn(const Ped& p) {
    return ::modOwns(p) || isGuard(p) || std::any_of(g_spawned.begin(), g_spawned.end(), [&](const auto& s) { return s.e == p; });
}
bool markedByGame(const Ped& p) {
    const ULONGLONG now = GetTickCount64();
    if (now - g_gp.markedAt > 1000) {
        g_gp.markedAt = now;
        g_gp.markedRead = ready() && vinco::gameanswers::markedPeople(reinterpret_cast<uint64_t>(g_image), [](uint64_t a, auto& v) { return rd(a, v); }, g_gp.marked);
        g_gp.marks = g_gp.markedRead ? static_cast<int>(g_gp.marked.size()) : -1;
        static int said = -2, logs = 0;
        if (g_gp.marks != said && logs < 12) ++logs, said = g_gp.marks, logLine(("VINCO: the game's people: " + (said < 0 ? std::string("the markers of its scripts are not readable") : std::to_string(said) + " with a marker of a script")).c_str());
    }
    if (g_gp.marked.empty()) return false;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    return vinco::gameanswers::marked(g_gp.marked, at.x, at.y, at.z);
}
// What says that they are the game's now, beyond what storyPerson always knew.
int gameHas(const Ped& p) {
    if (!g_gameFirst || !p.valid()) return NOT_THE_GAMES;
    const ULONGLONG now = GetTickCount64();
    int why = NOT_THE_GAMES;
    if (g_gp.left == p && now - g_gp.leftAt < kLeftFor) why = LEFT_TO_GAME;
    else if (g_gp.told.asked(now, personKey(p))) why = WAS_ASKED;
    else if (g_gp.told.choice(now) && distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE)) < kChoiceNear) why = CHOICE_STANDS;
    else if (markedByGame(p)) why = HAS_MARKER;
    return why && !ourOwn(p) ? why : NOT_THE_GAMES;
}
// Whether a script holds somebody: then nobody of ours may end what they do.
bool scriptHolds(const Ped& p) {
    static const bool talks = nativeExists(0xEE263907AB4E780Eull) != FALSE;
    return ENTITY::IS_ENTITY_A_MISSION_ENTITY(p) || (talks && GetTickCount64() - g_gp.voiceAt > kOwnVoice && AUDIO::_IS_PED_IN_ANY_CONVERSATION(p, FALSE));  // whether a line we asked for counts as one is not known
}
// The game wants something of them just now, or its script holds them. Off: nobody, as it was before there was this.
bool gamesNow(const Ped& p) { return g_gameFirst && p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && (scriptHolds(p) || gameHas(p) != NOT_THE_GAMES) && !ourOwn(p); }
std::vector<vinco::gameanswers::Line> hintLines() {
    std::vector<vinco::gamehints::Hint> shown;
    std::vector<vinco::gamehints::Offer> own;
    if (!everyHint(shown) || !offeredActions(own)) return {};  // without the player's actions every hint would look like a script's
    return vinco::gameanswers::linesOf(shown, own);
}
std::string linesText(const std::vector<vinco::gameanswers::Line>& lines) {
    std::string s;
    for (const auto& l : lines) s += (s.empty() ? "\"" : ", \"") + l.text + (l.script ? "\" (a script)" : "\" (your action)");
    return s.empty() ? "none" : s;
}
void gameSeen(const Ped& p, bool held, const std::vector<vinco::gameanswers::Line>& lines) {
    GameSeen s;
    s.at = GetTickCount64(), s.held = held, s.who = personName(p), s.lines = linesText(lines);
    s.far_ = p.valid() ? distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE)) : -1.f;
    s.marker = p.valid() && markedByGame(p);
    s.why = !p.valid() ? NOT_THE_GAMES : gameHas(p) ? gameHas(p) : ENTITY::IS_ENTITY_A_MISSION_ENTITY(p) ? HELD_BY_SCRIPT : scriptHolds(p) ? IN_CONVERSATION : NOT_THE_GAMES;
    g_gp.last = s;
    static int logs = 0;
    char far_[24] = "";
    if (p.valid()) snprintf(far_, sizeof(far_), ", %.1f m", s.far_);
    if (logs++ < 6) logLine(("VINCO: the game's people: " + s.who + far_ + (held ? ", button held" : ", no button") + ": " + gameWhyText(s.why) +
                             "; hints " + s.lines + "; marker " + (g_gp.markedRead ? s.marker ? "yes" : "no" : "not readable")).c_str());
}
// Whom the game itself has in its focus while the right button is held. The same kind of handle as GET_ENTITY_PLAYER_IS_FREE_AIMING_AT gives.
Ped gameFocus() {
    static const bool can = nativeExists(0x3CD0DB1EC11E0857ull) != FALSE;
    Out<Entity> target;
    if (!can || !PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY(PLAYER::GET_PLAYER_INDEX(), target.cell(), FALSE, TRUE)) return {};
    const Entity e = target.value();
    return e.valid() && !(e == me()) && ENTITY::DOES_ENTITY_EXIST(e) && ENTITY::IS_ENTITY_A_PED(e) ? e : Entity{};
}
// Every tick on foot: a look every quarter of a second, more often while the button is held.
void gamePeopleTick(const Ped& pressed) {
    const ULONGLONG now = GetTickCount64();
    GamePeople& g = g_gp;
    if (const uint32_t n = vhspeech::asked(); n != g.voices) g.voices = n, g.voiceAt = now;
    if (g.left.valid() && g.wanders && now - g.leftAt > 12000) {  // you did not go on with it: they need not stand there
        const bool busy = keyDownRaw(VK_RBUTTON) || g.told.asked(now, personKey(g.left)) || (alivePed(g.left) && (scriptHolds(g.left) || markedByGame(g.left)));
        if (!alivePed(g.left) || now - g.leftAt > kLeftFor || ourOwn(g.left)) g.wanders = false;
        else if (!busy && !worldStands() && now - g.lookedAt > 200) {
            g.wanders = false;
            if (distanceBetween(ENTITY::GET_ENTITY_COORDS(g.left, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE)) < 45.f && !PED::IS_PED_FLEEING(g.left) && !PED::IS_PED_IN_COMBAT(g.left, me()) && !PED::IS_PED_RAGDOLL(g.left))
                TASK::TASK_WANDER_STANDARD(g.left, 10.f, 10);
        }
    }
    const bool held = keyDownRaw(VK_RBUTTON) && gameInFront();
    if (now - g.lookedAt < (held ? 60u : 250u)) return;
    if (!playing()) return void((g.told.forget(), g.left = Ped{}));  // a loading screen: the numbers of people begin anew
    g.lookedAt = now;
    if (!g_gameFirst || g_open || g_arrange || carNow().valid() || vhports::wfix::missionNow() == 1 || vhpanels::g_notes.takes() == 1) return;
    ++g.looks;
    const auto lines = hintLines();
    g.focus = held ? gameFocus() : Ped{};
    const Ped who = g.focus.valid() ? g.focus : held ? pressed : Ped{};
    const bool stood = g.told.choice(now), more = g.told.look(now, personKey(who), held, lines);
    if (more) gameSeen(who, true, lines);
    else if (!held && !stood && g.told.choice(now)) {
        const auto near_ = peopleNearby(kChoiceNear, 1);
        gameSeen(near_.empty() ? Ped{} : near_.front(), false, lines);
    }
    g.window.idle(now, lines);
}

// Lets go of somebody for the game: nothing of ours on them, and what a script gave them to do stays.
void giveToGame(const Ped& p, bool byYou) {
    GamePeople& g = g_gp;
    if (!alivePed(p)) return;
    if (byYou) g.left = p, g.leftAt = GetTickCount64(), g.wanders = false;
    if (ENTITY::IS_ENTITY_A_MISSION_ENTITY(p)) return;  // a script has them already: it says what they block and keep
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
    PED::SET_PED_KEEP_TASK(p, FALSE);
    if (scriptHolds(p) || (!byYou && gameHas(p)) || worldStands()) return;
    TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);  // ours: turned to you, waiting
    g.wanders = byYou;
}
// The two rows at the end of the talk window. The game's own words where they were read at this person, else only which of the two.
constexpr const char* kGameRow[2] = {"+1", "+2"};
int gameRow(const std::string& id) { return id == kGameRow[0] ? 1 : id == kGameRow[1] ? 2 : 0; }
std::vector<std::string> gameWords(const Ped& p) { return g_gp.told.words(GetTickCount64(), personKey(p)); }
bool gameRowsFor(const Ped& p) { return g_gameFirst && p.valid() && !ourOwn(p); }
void addGameRows(vhnote::Ask& a, const std::vector<std::string>& words) {
    for (int i = 0; i < 2; ++i) {
        vhnote::Option o;
        o.id = kGameRow[i], o.right = "the game's";
        const bool read = words.size() == 2;  // more or fewer: not the two answers
        o.text = read ? "\"" + words[static_cast<size_t>(i)] + "\"" : i ? "The game's second answer" : "The game's first answer";
        a.options.push_back(std::move(o));
    }
}
// One of them was chosen and the window is closed. No way is known to give the answer for you, so you hear how the game wants it.
void leaveToGame(const Ped& p, int row) {
    const auto words = gameWords(p);
    giveToGame(p, true);
    std::string say = vhlang::tr("Hold the right mouse button on them: the game shows its answers with their keys");
    if (words.size() == 2 && row >= 1 && row <= 2) say += std::string(". ") + vhlang::tr("Yours is") + " \"" + words[static_cast<size_t>(row - 1)] + "\"";
    notify(say);
    static int logs = 0;
    if (logs++ < 20) logLine(("VINCO: the game's people: left to the game by you: " + personName(p) + (words.size() == 2 ? ", its answers were read before" : ", its answers were never read")).c_str());
}
// Called while a question with answers about somebody of the street is open. Not null: the game wants them, close it.
const char* watchTalk(int question, const Ped& p) {
    GamePeople& g = g_gp;
    const ULONGLONG now = GetTickCount64();
    if (!g_gameFirst || !p.valid() || ourOwn(p) || !ENTITY::DOES_ENTITY_EXIST(p)) return nullptr;
    if (g.question == question && now - g.watchedAt < 150) return nullptr;
    const uint64_t key = personKey(p);
    const bool goesOn = key == g.about && now - g.watchedAt < 1500;  // the next panel of the same talk
    g.watchedAt = now, g.about = key;
    static const bool talks = nativeExists(0xEE263907AB4E780Eull) != FALSE;
    const int is = (ENTITY::IS_ENTITY_A_MISSION_ENTITY(p) ? 1 : 0) | (markedByGame(p) ? 2 : 0) |
                   (talks && now - g.voiceAt > kOwnVoice && AUDIO::_IS_PED_IN_ANY_CONVERSATION(p, FALSE) ? 4 : 0);
    if (g.question != question) g.question = question, g.twice = 0, g.before = goesOn ? g.before : is;
    g.twice = is & ~g.before ? g.twice + 1 : 0;
    const auto lines = hintLines();
    const std::string fresh = g.window.look(now, key, lines);
    if (g.twice < 2 && fresh.empty()) return nullptr;
    const char* const why = !fresh.empty() ? "a hint of a script came up" : is & ~g.before & 1 ? "a script holds them" : is & ~g.before & 2 ? "a script put a marker on them" : "a conversation of the game began";
    static int logs = 0;
    if (logs++ < 20) logLine((std::string("VINCO: the game's people: our window closes, ") + why + (fresh.empty() ? "" : ": \"" + fresh + "\"") + ", " + personName(p)).c_str());
    return why;
}

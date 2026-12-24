// Release test, part "talk" (2026-12-22): Better Life > Conversations with a real person of the street, by script.
//   talk     the way of the short right click (vhgs::talkToMods) and the real texts: hello, the time, the way to a place, something nice
//   body     each posture a line can ask for, with a few lines of the test's own: what the game says of it after three seconds, a picture
//   people   they walk with you, are arrested (City services is asked for its patrol car) and let go, ring the police (talked out of it,
//            then not: one star), run, fight; whoever stands around; somebody speaks first; somebody of the story is left alone
// talk.tsv: each question with its answers, how far they stand, whether they face you, speak, play a scenario. talk-people.tsv: who is
// about, what the game itself thinks of them, what they do. Better Life runs with a copy of your settings meanwhile (partsOn), costs
// nothing. Part of the release test, which stays for good. Included by release_test.inc after estate_probe.inc.
namespace vhrt {
constexpr const char* kChatPage = "Conversations";
constexpr ULONGLONG kChatMost = 330000;  // the whole part; after that only the way back is left
struct ChatPose { const char* act; uint32_t scenario; };  // as POSE in talk.lua
constexpr ChatPose kChatPoses[] = {{"arms", 0x240964F6u}, {"map", 0xE7FE060Bu}, {"film", 0xF7356024u}, {"notes", 0x34609DACu}, {"stress", 0x151CCB19u},
                                   {"cheer", 0x739EC644u}, {"tired", 0xCFC20DF1u}, {"flirt", 0x08F52994u}, {"guard", 0xAD5C9085u}};
constexpr uint32_t kChatPhone = 0xA98783F1u, kChatFilm = 0xF7356024u;
struct ChatRun {
    bool on = false, never = false, lawful = true;
    Ped who{}, made[3]{};
    std::string table, people, now;
    ULONGLONG began = 0;
    int level = 0;
    float far0 = 0.f;
} g_chat;

bool chatOn() { return g_chat.on && clockNow() - g_chat.began < kChatMost && alivePed(g_chat.who); }
std::string chatKey(const Ped& p) {  // as tostring(entity) in the mods
    char b[64];
    snprintf(b, sizeof(b), "entity %p:%p", reinterpret_cast<void*>(p.a), reinterpret_cast<void*>(p.b));
    return b;
}
const vhnote::Ask* chatAsk() {  // the question or the line beside them that is up now
    const vhnote::Ask* a = vhpanels::g_notes.current();
    return a && a->kind == vhnote::TALK ? a : nullptr;
}
float chatTurned(const Ped& p) {  // how far they look past you, in degrees
    const Vector3 a = ENTITY::GET_ENTITY_COORDS(p, FALSE), b = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const float want = std::atan2(-(b.x - a.x), b.y - a.y), off = std::remainder(ENTITY::GET_ENTITY_HEADING(p) - want, 6.2831853f);
    return std::fabs(off) * 57.29578f;
}
void chatRow(const std::string& step) {
    ChatRun& r = g_chat;
    const Ped& p = r.who;
    if (r.table.empty()) r.table = "ms\tstep\tname\tfeeling\tlevel\tthey say\tyour answers\tmetres\tlooks past you, degrees\tm/s\tscenario\tline spoken\tnegative\tpositive\tthe mod says\n";
    const vhnote::Ask* a = chatAsk();
    std::string answers;
    if (a) for (const auto& o : a->options) answers += (answers.empty() ? "" : " | ") + o.text;
    r.table += fmt("%llu\t", clockNow() - r.began) + step + "\t" + (a ? a->name + "\t" + a->side + "\t" + std::to_string(a->level) + "\t" + a->text : std::string("\t\t\t")) + "\t" + answers;
    if (alivePed(p))
        r.table += fmt("\t%.1f\t%.0f\t%.1f\t%d\t0x%08X\t%d\t%d", vhgs::talkDistance(p), chatTurned(p), ENTITY::GET_ENTITY_SPEED(p), PED::IS_PED_USING_ANY_SCENARIO(p, FALSE) ? 1 : 0, voiceNow(p),
                       PED::GET_IS_PED_RESPONDING_TO_NEGATIVE_INTERACTION(p, me()) ? 1 : 0, PED::GET_IS_PED_RESPONDING_TO_POSITIVE_INTERACTION(p, me()) ? 1 : 0);
    else r.table += "\tgone\t\t\t\t\t\t";
    r.table += "\t" + modSays(kChatPage, "Now") + "\n";
    if (a) r.level = a->level;
}
void chatSave() {  // after each block: there even when the game ends in the middle
    if (!g_chat.table.empty()) writeFileAtomic(g_folder / L"talk.tsv", g_chat.table);
    if (!g_chat.people.empty()) writeFileAtomic(g_folder / L"talk-people.tsv", g_chat.people);
}
void chatStart(const Ped& p, const std::string& moment) { g_lua.event("talk_start", "{\"who\":\"" + chatKey(p) + "\",\"moment\":\"" + moment + "\"}"); }
bool chatPress(const char* english) {  // the number key of that answer, where onKey puts it
    const vhnote::Ask* a = chatAsk();
    const std::string want = vhlang::tr(english);
    if (a) for (size_t i = 0; i < a->options.size() && i < 9; ++i) if (a->options[i].text == want) return vhpanels::onKey('1' + static_cast<int>(i), false);
    return false;
}
void chatPlace(const Ped& p, float x = 0.5f, float y = 2.3f) {  // before you, on the ground, looking at you
    if (!alivePed(p)) return;
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE);  // hands up, a run: over
    TASK::TASK_STAND_STILL(p, 20000);  // given back to the game they look for a car at once and walk off (2026-12-22); the mod takes over from here
    ENTITY::SET_ENTITY_COORDS(p, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(x, y, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f);
    ENTITY::SET_ENTITY_HEADING(p, ENTITY::GET_ENTITY_HEADING(me()) + kHalfTurn);
}
void chatShut() {  // what stands beside them ends as it would for a player: a line goes, a question gets its last answer or Esc
    const vhnote::Ask* a = chatAsk();
    if (!a) return;
    if (a->options.empty()) vhpanels::close(a->id);
    else vhpanels::onKey(a->options.size() == 1 ? '1' : VK_ESCAPE, false);
}
void chatPeople() {  // read only: who is about, and what the game holds of them
    std::string& s = g_chat.people;
    s = "metres\tmodel\tman\tof the story\tscenario\tinteraction personality\trelationship group\tvoice\ton foot\tcan be talked to\n";
    const bool knows = nativeExists(0x4507736D2852C381ull) != FALSE;
    std::map<uint32_t, int> kinds;
    int n = 0;
    for (const Ped& p : peopleNearby(40.f, 16)) {
        const uint32_t kind = knows ? static_cast<uint32_t>(PED::_GET_PED_INTERACTION_PERSONALITY(p)) : 0;
        ++kinds[kind], ++n;
        s += fmt("%.1f\t", vhgs::talkDistance(p)) + personName(p) + fmt("\t%d\t%d\t%d\t0x%08X\t0x%08X\t0x%08X\t%d\t%d\n", PED::IS_PED_MALE(p) ? 1 : 0, vhgs::storyPerson(p) ? 1 : 0, PED::IS_PED_USING_ANY_SCENARIO(p, FALSE) ? 1 : 0, kind,
                 static_cast<uint32_t>(PED::GET_PED_RELATIONSHIP_GROUP_HASH(p)), static_cast<uint32_t>(AUDIO::GET_AMBIENT_VOICE_NAME_HASH(p)), PED::IS_PED_ON_FOOT(p) ? 1 : 0, vhgs::talkFits(p) ? 1 : 0);
    }
    std::string list;
    for (const auto& [kind, times] : kinds) list += fmt(" 0x%08X x%d", kind, times);
    line(fmt("talk: %d people within 40 m, interaction personality%s:", n, knows ? "" : " (not in this build)") + list);
}
void chatEnd() {
    ChatRun& r = g_chat;
    if (!r.on) return;
    chatSave();
    if (const vhnote::Ask* a = chatAsk()) vhpanels::close(a->id);
    if (!r.lawful) dropStars(), g_wish.law.noStars = r.never, limitStars(), r.lawful = true;
    g_lua.event("talk_lines", "{\"from\":\"the release test\"}");
    partsOff();  // the mod lets everybody go
    bool ours = false;
    for (Ped& p : r.made) ours |= p.valid() && p == r.who, clearAway(p);
    if (!ours && alivePed(r.who)) vhgs::talkRelease(r.who);
    r = ChatRun{};
}
// Presses ANSWER and waits for the next thing they say. RIGHT looks at it; without one it is enough that it changes.
void addChatAnswer(const std::string& name, const char* answer, std::function<bool(const vhnote::Ask&)> right = nullptr, int otherwise = FAIL, const std::string& pic = "") {
    static std::string s_before;
    add("talk: " + name, 7000, [=](ULONGLONG t) {
        if (!chatOn()) return true;
        const vhnote::Ask* a = chatAsk();
        const auto all = [](const vhnote::Ask& q) { std::string s = q.text; for (const auto& o : q.options) s += "|" + o.text; return s; };
        if (t == 0) {
            s_before = a ? all(*a) : "";
            if (chatPress(answer)) return false;
            result(SKIP, "Talk: " + name, a ? std::string("this person has no answer \"") + answer + "\" now" : std::string("no question is open"));
            return true;
        }
        if (t < 1000 || ((!a || all(*a) == s_before) && t < 5000)) return false;
        chatRow(name);
        const bool good = a && all(*a) != s_before && (!right || right(*a));
        result(good ? PASS : otherwise, "Talk: " + name, a ? "\"" + a->text + "\", " + a->side + fmt(", %zu answers", a->options.size()) : std::string("nothing came"));
        return true;
    });
    if (!pic.empty()) shot(pic, [] { return chatOn() && chatAsk(); });
}
std::string chatState(const Ped& p);
// They say a line of the test's own that does ACT, and SECONDS later SEEN looks at them.
void addChatAct(const std::string& name, const char* act, float seconds, std::function<bool(std::string* what)> seen, int otherwise, const std::string& pic) {
    add("talk: " + name, static_cast<ULONGLONG>(seconds * 1000.f) + 4000, [=](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) {
            chatShut();
            chatPlace(g_chat.who);
            return false;
        }
        if (g_phase == 0) return t > 500 && (g_phase = 1, chatStart(g_chat.who, std::string("rt_") + act), false);
        if (static_cast<float>(t) < 500.f + seconds * 1000.f) return false;
        std::string what;
        const bool good = seen(&what);
        chatRow(name);
        if (!good) what += "; " + chatState(g_chat.who);
        result(good ? PASS : otherwise, "Talk: " + name, what);
        return true;
    });
    if (!pic.empty()) shot(pic, chatOn);
}
std::string chatState(const Ped& p) {  // what decides whether somebody can be talked to, as the menu sees it
    if (!alivePed(p)) return "gone or dead";
    return fmt("on foot %d (in a car %d, getting in %d, in the air %d, falling %d, getting up %d, jumping %d, climbing %d, swimming %d), lying %d, of the story %d, fighting you %d, running away %d, held by a script %d", PED::IS_PED_ON_FOOT(p) ? 1 : 0, PED::IS_PED_SITTING_IN_ANY_VEHICLE(p) ? 1 : 0, PED::IS_PED_GETTING_INTO_A_VEHICLE(p) ? 1 : 0,
               ENTITY::IS_ENTITY_IN_AIR(p) ? 1 : 0, PED::IS_PED_FALLING(p) ? 1 : 0, TASK::IS_PED_GETTING_UP(p) ? 1 : 0, PED::IS_PED_JUMPING(p) ? 1 : 0, PED::IS_PED_CLIMBING(p) ? 1 : 0, PED::IS_PED_SWIMMING(p) ? 1 : 0,
               PED::IS_PED_RAGDOLL(p) ? 1 : 0, vhgs::storyPerson(p) ? 1 : 0,
               PED::IS_PED_IN_COMBAT(p, me()) ? 1 : 0, PED::IS_PED_FLEEING(p) ? 1 : 0, ENTITY::IS_ENTITY_A_MISSION_ENTITY(p) ? 1 : 0);
}
void addChat() {
    if (rehearsal()) { once("talk", [] { result(SKIP, "Talking to people", "only in the game"); }); return; }
    quietPlace();     // a road for the patrol car, and nobody and nothing in the way; until 2026-12-22 the car park by the bay
    openPlace(true);  // that one only when no quiet road was free
    add("talk: somebody of the street", 12000, [](ULONGLONG t) {
        ChatRun& r = g_chat;
        if (t == 0) {
            r = ChatRun{};
            setMenuOpen(false);
            chatShut();
            if (const std::string why = partsOn({"Conversations", "Map markers", "Friends", "City services"}); !why.empty()) return partsOff(), result(SKIP, "Talking to people", why), true;
            r.on = true, r.began = clockNow(), r.never = g_wish.law.noStars;
            chatPeople();
            for (const Ped& p : peopleNearby(35.f, 24)) if (vhgs::talkFits(p) && !PED::IS_PED_USING_ANY_SCENARIO(p, FALSE)) { r.who = p; break; }
            if (g_pedRecords.empty() && g_catalogLogger) g_pedRecords = g_catalogLogger->Snapshot("ped");
            int n = 0, tries = 0;  // one more for the crowd, one for the story; one to talk to when the street is empty
            for (const auto& rec : g_pedRecords) {
                if (n == 3 || tries == 8) break;  // each try loads a model
                if (rec.model_id_kind != "spawn_key64" || rec.model_name.rfind("a_", 0) != 0 || vhperson::ofStory(rec.model_name, rec.model_class)) continue;
                const uint64_t key = parseModelKey(rec.model_hash);
                if (!key || (++tries, false) || !spawnPed(key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(-3.f + 3.f * static_cast<float>(n), 5.f, 0.f)), ENTITY::GET_ENTITY_HEADING(me()) + kHalfTurn, &r.made[n])) continue;
                if (!r.made[n].valid()) break;
                const bool ours = ENTITY::IS_ENTITY_A_MISSION_ENTITY(r.made[n]) != FALSE;
                Entity ref = r.made[n];  // the game takes them for people of the street from now on; the address of a reference, which it clears
                ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
                line(fmt("talk: made %s, held by a script %d, after giving them back %d", rec.model_name.c_str(), ours ? 1 : 0, ENTITY::IS_ENTITY_A_MISSION_ENTITY(r.made[n]) ? 1 : 0));
                ++n;
            }
            line(fmt("talk: %d people made, %d models tried", n, tries));
            return false;
        }
        if (g_phase == 0) {
            if (t < 1200) return false;
            g_phase = 1;
            g_lua.event("washed", "{}");  // on 2026-12-22 they only spoke of the blood on you, and half of this part was left out
            std::string off;  // your own switches may stand otherwise; they come back with your settings
            for (const char* c : {"People answer in whole sentences", "The game's own voices", "Body language", "Others around react", "They may call the police", "Show who they are"})
                if (!modToggle(kChatPage, c, true)) off += std::string(off.empty() ? "" : ", ") + c;
            if (!off.empty()) result(FAIL, "Talk: the part's switches", "not there: " + off);
            g_lua.event("talk_fact", "{\"name\":\"do_not_disturb\",\"value\":true}");  // nobody else speaks to you first meanwhile
            std::string lines;  // a line of the test's own for everything somebody can do
            for (const ChatPose& c : kChatPoses) lines += std::string("@rt_") + c.act + "\\n* | Release test: " + c.act + " | do=" + c.act + "\\n  > Next | -> end\\n";
            for (const char* c : {"follow", "call", "flee", "fight", "crowd", "hands_up", "part", "arrest"}) lines += std::string("@rt_") + c + "\\n* | Release test: " + c + " | do=" + c + " end\\n";
            lines += "@interrupted\\n> Release test: hang up | -> rt_hung\\n@rt_hung\\n* | Release test: they hang up | forgive do=leave end\\n";  // hot-headed people would not
            g_lua.event("talk_lines", "{\"from\":\"the release test\",\"text\":\"" + lines + "\"}");
            return false;
        }
        if (t < 3000) return false;
        if (!alivePed(r.who)) for (const Ped& p : r.made) if (alivePed(p) && vhgs::talkFits(p)) { r.who = p; break; }
        if (!alivePed(r.who)) { result(SKIP, "Talking to people", "nobody of the street is here, and somebody made for it counts as the game's own"); return chatEnd(), true; }
        line("talk: with " + personName(r.who) + ", " + chatKey(r.who) + "; lines: " + modSays(kChatPage, "Lines") + "; left out: " + modSays(kChatPage, "Left out"));
        chatPlace(r.who);
        int n = 0;  // the others wait a few steps away: in the run of 22:41 nobody was left when the bystanders' turn came
        for (const Ped& p : r.made)
            if (alivePed(p) && !(p == r.who)) chatPlace(p, n++ ? 4.5f : -4.5f, 7.f), PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE), TASK::TASK_STAND_STILL(p, 240000);
        return true;
    });
    // ---- the real texts
    add("talk: the right click", 6000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t < 400) return false;
        if (g_phase == 0) {
            g_phase = 1;
            const bool taken = vhgs::talkToMods(g_chat.who);
            result(taken ? PASS : FAIL, "Talk: the click goes to the mod", taken ? "the menu's own ten rows stay away" : "the mod did not take them: " + chatState(g_chat.who));
            return !taken;
        }
        const vhnote::Ask* a = chatAsk();
        if (t < 1600 || (!a && t < 5000)) return false;
        chatRow("hello");
        result(a && !a->text.empty() && a->options.size() >= 5 && a->options.size() <= 9 ? PASS : FAIL, "Talk: they say something and you can answer",
               a ? a->name + ", " + a->side + ": \"" + a->text + fmt("\", %zu answers", a->options.size()) : std::string("no question is open"));
        const float off = chatTurned(g_chat.who);
        result(off < 40.f ? PASS : LOOK, "Talk: they turn to you", fmt("they look %.0f degrees past you, %.1f m away", off, vhgs::talkDistance(g_chat.who)));
        return true;
    });
    shot("talk-hello", [] { return chatOn() && chatAsk(); });
    addChatAnswer("the list of questions", "Ask something", [](const vhnote::Ask& a) { return a.options.size() >= 4; }, FAIL, "talk-ask");
    addChatAnswer("the time", "What time is it?", [](const vhnote::Ask& a) {
        const int h = CLOCK::GET_CLOCK_HOURS(), m = CLOCK::GET_CLOCK_MINUTES();
        for (int d = -4; d <= 1; ++d) {  // the clock goes on while they speak
            const int at = (h * 60 + m + d + 1440) % 1440;
            if (a.text.find(fmt("%d:%02d", at / 60, at % 60)) != std::string::npos || a.text.find(fmt("%d:%02d", (at / 60 + 11) % 12 + 1, at % 60)) != std::string::npos) return true;
        }
        return false;
    }, FAIL);
    addChatAnswer("questions again", "Ask something");
    addChatAnswer("places", "Where can I find ...", [](const vhnote::Ask& a) { return a.options.size() >= 6; }, FAIL);
    addChatAnswer("the way to a meal", "Something to eat", [](const vhnote::Ask& a) { return a.text.find_first_of("0123456789") != std::string::npos; }, LOOK, "talk-way");
    addChatAnswer("the arrow", "Can you show me the way?", nullptr, FAIL, "talk-arrow");
    addChatAnswer("something nice", "Say something nice");
    add("talk: a compliment", 6000, [](ULONGLONG t) {  // which ones there are depends on the person: the first
        static int s_level = 0;
        const vhnote::Ask* a = chatAsk();
        if (!chatOn() || !a) return true;
        if (t == 0) {
            const std::string back = vhlang::tr("Back");
            s_level = a->level;
            return a->options.empty() || a->options[0].text == back || !vhpanels::onKey('1', false);
        }
        if (t < 1800) return false;
        chatRow("a compliment");
        return result(a->level > s_level || a->level >= 4 ? PASS : LOOK, "Talk: a compliment is liked", fmt("feeling %d before, %d after: \"", s_level, a->level) + a->text + "\""), true;
    });
    once("talk: that's enough", [] { chatShut(); chatSave(); });
    wait(1200, "talk: a moment");
    // ---- the body
    for (const ChatPose& c : kChatPoses)
        addChatAct(std::string("body language, ") + c.act, c.act, 3.f, [c](std::string* what) {
            const bool its = PED::IS_PED_USING_SCENARIO_HASH(g_chat.who, c.scenario) != FALSE, any = PED::IS_PED_USING_ANY_SCENARIO(g_chat.who, FALSE) != FALSE;
            *what = fmt("scenario 0x%08X runs %d, any scenario %d, they look %.0f degrees past you", c.scenario, its ? 1 : 0, any ? 1 : 0, chatTurned(g_chat.who));
            return its;
        }, LOOK, std::string("talk-body-") + c.act);
    addChatAct("they raise their hands", "hands_up", 2.f, [](std::string* what) {
        const int s = TASK::GET_SCRIPT_TASK_STATUS(g_chat.who, static_cast<Hash>(vhpeds::T_HANDS_UP), TRUE);  // the number of the task; what each way does is measured in the part "hands"
        *what = fmt("state of the task %d (1 runs, 7 none); the picture shows it", s);
        return s == 1;
    }, LOOK, "talk-hands-up");
    once("talk: saved", chatSave);  // the next step takes their hands down: after eight seconds the mod lets them run
    // ---- what they do with you and to you
    addChatAct("they walk with you", "follow", 1.2f, [](std::string* what) { *what = modSays(kChatPage, "Now"); return what->find(vhlang::tr("walks with you")) != std::string::npos; }, FAIL, "");
    add("talk: they come after you", 16000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) chatShut(), chatPlace(g_chat.who, 1.f, 11.f);
        const float gap = vhgs::talkDistance(g_chat.who);
        if (t < 1500 || (gap > 4.5f && t < 15000)) return false;
        chatRow("they come after you");
        return result(gap <= 4.5f ? PASS : FAIL, "Talk: they come after you", fmt("put 11 m away, %.1f m after %.1f s", gap, static_cast<double>(t) / 1000.0)), true;
    });
    shot("talk-along", chatOn);
    addChatAct("they stop walking with you", "part", 1.f, [](std::string* what) { *what = modSays(kChatPage, "Now"); return what->find(vhlang::tr("walks with you")) == std::string::npos; }, FAIL, "");
    // you are the police: the patrol car is asked, and called off again (the whole way into its back seat is the part "pickup")
    static bool s_letGo = false;
    add("talk: under arrest", 9000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) return s_letGo = false, chatShut(), chatPlace(g_chat.who), false;
        if (g_phase == 0) return t > 500 && (g_phase = 1, chatStart(g_chat.who, "rt_arrest"), false);
        if (t < 4500) return false;
        const std::string says = modSays(kChatPage, "Last arrest");  // the words of arrest.lua
        const bool asked = says == "waits for the patrol car" || says == "the patrol car is coming" || says == "the officer gets out";
        chatRow("under arrest: " + says);
        result(asked ? PASS : says.find("patrol car") != std::string::npos ? LOOK : FAIL, "Talk: under arrest, the patrol car is asked", says);  // LOOK: it cannot come, and why
        return true;
    });
    shot("talk-arrest", chatOn);
    add("talk: let go again", 9000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) return chatShut(), !vhgs::talkToMods(g_chat.who);
        if (g_phase == 0) return (t > 1200 && chatAsk()) || t > 5000 ? (g_phase = static_cast<int>(t), chatRow("they wait for the car"), s_letGo = chatPress("\"You can go\""), false) : false;
        if (t < static_cast<ULONGLONG>(g_phase) + 1500) return false;
        const std::string says = modSays(kChatPage, "Last arrest");
        chatRow("let go: " + says);
        return result(!s_letGo ? SKIP : says == "let go" ? PASS : FAIL, "Talk: you let them go again", s_letGo ? says : "nobody was held: " + says), true;
    });
    const auto phone = [](std::string* what) {
        *what = modSays(kChatPage, "Now") + fmt(", a phone at the ear %d", PED::IS_PED_USING_SCENARIO_HASH(g_chat.who, kChatPhone) ? 1 : 0);
        return what->rfind(vhlang::tr("somebody calls the police"), 0) == 0;
    };
    once("talk: the police can come", [] {  // a star has to be possible for the next two
        if (!chatOn()) return;
        g_chat.lawful = false, g_wish.law.noStars = false, PLAYER::SET_MAX_WANTED_LEVEL(5);
    });
    addChatAct("they ring the police", "call", 3.f, phone, FAIL, "talk-phone");
    add("talk: talked out of it", 9000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) return chatShut(), !vhgs::talkToMods(g_chat.who) && (result(FAIL, "Talk: talked out of it", "the mod did not take them at the phone"), true);
        if (g_phase == 0) return (t > 1500 && chatAsk()) || t > 5000 ? (g_phase = static_cast<int>(t), chatRow("at the phone"), chatPress("Release test: hang up"), false) : false;
        if (t < static_cast<ULONGLONG>(g_phase) + 1500) return false;
        chatRow("talked out of it");
        const std::string now = modSays(kChatPage, "Now");
        return result(now.rfind(vhlang::tr("somebody calls the police"), 0) != 0 ? PASS : FAIL, "Talk: talked out of it", now), true;
    });
    shot("talk-hung-up", [] { return chatOn() && chatAsk(); });
    add("talk: no star after that", 12000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) chatShut();
        if (t < 9500) return false;  // the call would have gone through ten seconds after it began
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        return result(stars == 0 ? PASS : FAIL, "Talk: no star after that", fmt("%d stars", stars)), dropStars(), true;
    });
    addChatAct("they ring again", "call", 1.5f, phone, FAIL, "");
    add("talk: the police know", 15000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        if (t < 14000 && !stars) return false;
        result(stars == 1 ? PASS : stars ? LOOK : FAIL, "Talk: nobody stopped them, one star",  // more with an officer looking on (2026-12-22)
               fmt("%d stars, %.0f s after the call", stars, static_cast<double>(t) / 1000.0 + 1.5));
        chatRow("the police know");
        dropStars();
        g_chat.lawful = true, g_wish.law.noStars = g_chat.never, limitStars();
        return true;
    });
    once("talk: saved", [] { chatShut(); chatSave(); });
    // ---- somebody speaks first, somebody of the story
    add("talk: somebody speaks first", 6000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) return chatPlace(g_chat.who), false;
        if (g_phase == 0) return t > 700 && (g_phase = 1, chatStart(g_chat.who, "first"), false);
        const vhnote::Ask* a = chatAsk();
        if (t < 2300 || (!a && t < 5500)) return false;
        chatRow("somebody speaks first");
        return result(a ? PASS : FAIL, "Talk: somebody speaks first", a ? "\"" + a->text + fmt("\", %zu answers", a->options.size()) : std::string("nothing came")), true;
    });
    shot("talk-first", [] { return chatOn() && chatAsk(); });
    add("talk: the story's people", 4000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) {
            chatShut();
            Ped& p = g_chat.made[0].valid() && !(g_chat.made[0] == g_chat.who) ? g_chat.made[0] : g_chat.made[1];
            if (!alivePed(p) || p == g_chat.who) return result(SKIP, "Talk: the story's people are left alone", "nobody could be made for it"), true;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
            const bool taken = vhgs::talkToMods(p);
            result(!taken && !vhgs::talkFits(p) ? PASS : FAIL, "Talk: the story's people are left alone", fmt("held by a script: the mod takes them %d, the menu %d", taken ? 1 : 0, vhgs::talkFits(p) ? 1 : 0));
        }
        return t > 500;
    });
    // ---- the loud ones last
    add("talk: whoever stands around", 9000, [](ULONGLONG t) {
        if (!chatOn()) return true;
        if (t == 0) {
            chatShut();
            chatPlace(g_chat.who);
            Ped& p = g_chat.made[2];
            if (alivePed(p) && !(p == g_chat.who)) chatPlace(p, -2.f, 4.f);
            for (const Ped& q : g_chat.made) if (alivePed(q) && !(q == g_chat.who)) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(q, FALSE);  // now they may react
            return false;
        }
        if (g_phase == 0) return t > 700 && (g_phase = 1, chatStart(g_chat.who, "rt_crowd"), false);
        if (t < 5500) return false;
        int near_ = 0, film = 0, run = 0;
        for (const Ped& p : peopleNearby(16.f, 16)) {
            if (p == g_chat.who || !vhgs::afoot(p)) continue;
            ++near_, film += PED::IS_PED_USING_SCENARIO_HASH(p, kChatFilm) != FALSE, run += PED::IS_PED_FLEEING(p) != FALSE;
        }
        const vhnote::Ask* a = chatAsk();
        chatRow("whoever stands around");
        const bool says = a && a->options.empty();
        return result(!near_ ? SKIP : film || run || says ? PASS : LOOK, "Talk: whoever stands around reacts", fmt("%d others within 16 m: %d film it, %d run, ", near_, film, run) + (says ? "one says \"" + a->text + "\"" : "nobody says a thing")), true;
    });
    shot("talk-crowd", chatOn);
    addChatAct("they run from you", "flee", 5.f, [](std::string* what) {
        const float gap = vhgs::talkDistance(g_chat.who);
        *what = fmt("%.1f m away after 5 s, %.1f m/s", gap, ENTITY::GET_ENTITY_SPEED(g_chat.who));
        return gap > 6.f && ENTITY::GET_ENTITY_SPEED(g_chat.who) > 2.5f;  // they say a line first and turn round
    }, FAIL, "talk-flee");
    addChatAct("they fight you", "fight", 2.5f, [](std::string* what) {
        const bool fights = PED::IS_PED_IN_COMBAT(g_chat.who, me()) != FALSE;
        *what = fmt("in combat with you %d, %.1f m away", fights ? 1 : 0, vhgs::talkDistance(g_chat.who));
        return fights;
    }, FAIL, "talk-fight");
    once("talk: over", [] {
        if (!g_chat.on) return;
        const bool there = alivePed(g_chat.who), late = clockNow() - g_chat.began >= kChatMost;
        if (!there || late) result(LOOK, "Talk: all of it was tried", late ? "the time was up before the last step" : "the person was gone or dead before the last step");
        line(fmt("talk: %.0f s; the mod's own count: ", static_cast<double>(clockNow() - g_chat.began) / 1000.0) + modSays(kChatPage, "Talks since the start"));
        if (there) TASK::CLEAR_PED_TASKS_IMMEDIATELY(g_chat.who, FALSE, FALSE);
        chatEnd();
        dropStars();
    });
}
}  // namespace vhrt

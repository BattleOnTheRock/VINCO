// Release test, part "panels" (2026-12-22): every kind of notification, prompt and question (menu/notes_core.h) once in the
// game, with a picture each. The keys go in where onKey puts them, so the whole way is tested: who gets the key,
// one answer and no second one, no yes without the player, nothing over the face of the person, no key kept afterwards.
// Part of the release test, which stays for good (menu/release_test.h). Included by release_test.inc.
const char* const kTalkLookRow = "View \xE2\x80\xBA Talk and message windows";
struct PanelRun {
    bool set = false;
    int cards = 0, show = 0, id = 0, times = 0, used = 0;
    std::string option, why;
    vhnote::Box at, face;
    bool seen = false;
    Ped who{};
    int talk = -1;  // the row "Talk menu" as you had it, while the talk menu is tried; -1: not touched
} g_panelRun;
// The talk menu shut and the row as it was. Until 2026-12-26 only the step "talk menu: end" did that: after a stop in the middle the
// menu stayed open over a person who was deleted, and a row you had switched off stayed on.
void talkMenuEnd() {
    using namespace vhgs;
    PanelRun& r = g_panelRun;
    if (r.talk < 0) return;
    talkClose("the release test");
    if (r.who.valid()) talkForget(r.who);
    if (g_tk.along == r.who) g_tk.along = Ped{};
    g_talk = r.talk, r.talk = -1;
}
void panelsEnd() {
    talkMenuEnd();
    if (!g_panelRun.set) return;
    if (g_panelRun.id) vhpanels::close(g_panelRun.id);
    clearAway(g_panelRun.who);
    vhpanels::g_cards = g_panelRun.cards, vhpanels::g_show = g_panelRun.show;
    putBack(kTalkLookRow);
    g_panelRun = PanelRun{};
}
bool panelCovers(const vhnote::Box& a, const vhnote::Box& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }
// One question: open it, take a picture, press KEYS (none: wait for its time), then see what the asker was told.
void addQuestion(const std::string& name, vhnote::Ask a, bool person, std::vector<int> keys, const std::string& option, const std::string& why) {
    add("panels: " + name, 9000, [name, a, person](ULONGLONG t) {
        PanelRun& r = g_panelRun;
        if (t == 0) {
            r.option.clear(), r.why.clear(), r.times = 0, r.seen = false, r.at = {}, r.face = {};
            vhnote::Ask mine = a;
            mine.answer = [](const std::string& o, const std::string& w) { ++g_panelRun.times, g_panelRun.option = o, g_panelRun.why = w; };
            r.id = vhpanels::ask(std::move(mine), person ? r.who : Ped{});
            return false;
        }
        const vhnote::Ask* now = vhpanels::g_notes.current();
        if (t < 900 || !now || now->id != r.id) return t > 8000 && (line("panels: \"" + name + "\" did not open"), true);
        r.at = vhpanels::g_notes.panel();
        r.seen = person && r.who.valid() && vhpanels::personBox(r.who, &r.face);
        return true;
    });
    shot("panel-" + name);
    ULONGLONG at = 0;
    for (const int vk : keys) {
        once("panels: " + name + ", a key", [vk] { line(vhpanels::onKey(vk, false) ? "panels: the key went to the panel" : "panels: the key was NOT taken"); });
        wait(350, "panels: a key");
        at += 350;
    }
    add("panels: " + name + ", the answer", keys.empty() ? 12000 : 2500, [name, option, why](ULONGLONG t) {
        PanelRun& r = g_panelRun;
        if (!r.times && t < (why == "timeout" ? 11000u : 2000u)) return false;
        const bool right = r.times == 1 && r.option == option && r.why == why, clear = !r.seen || !panelCovers(r.at, r.face);
        result(right && clear ? PASS : FAIL, "Panels: " + name,
               fmt("%d answer(s), \"%s\" \"%s\"; box %.0f %.0f %.0f x %.0f", r.times, r.option.c_str(), r.why.c_str(), r.at.x, r.at.y, r.at.w, r.at.h) +
                   (r.seen ? fmt("; face %.0f %.0f %.0f x %.0f, %s", r.face.x, r.face.y, r.face.w, r.face.h, clear ? "free" : "COVERED") : std::string()));
        if (!r.times) vhpanels::close(r.id);
        r.id = 0;
        return true;
    });
    wait(500);
}
// The row "Talk and message windows", changed while a question is open: the same question stays open in both looks, on the screen, never over the
// person's face, and the small one never over yourself. A picture of each.
void addTalkLooks(vhnote::Ask a) {
    once("panels: the look: a question", [a] {
        PanelRun& r = g_panelRun;
        vhnote::Ask mine = a;
        mine.answer = [](const std::string&, const std::string&) { ++g_panelRun.times; };
        r.times = 0, r.id = vhpanels::ask(std::move(mine), r.who);
    });
    for (const int look : {0, 1, 0}) {
        const std::string say = look ? "as before" : "small and see-through";
        once("panels: the look: " + say, [look] { if (g_panelRun.id) press(kTalkLookRow, look); });
        wait(1300, "panels: the look");
        once("panels: the look: " + say + ", where it is", [say, look] {
            PanelRun& r = g_panelRun;
            const vhnote::Ask* const now = vhpanels::g_notes.current();
            if (!now || now->id != r.id) return result(FAIL, "Panels: a question stays open, " + say, r.times ? "it was answered or closed" : "it is not open");
            r.at = vhpanels::g_notes.panel();
            vhnote::Box you;
            const bool face = r.who.valid() && vhpanels::personBox(r.who, &r.face), self = !look && vhpanels::personBox(me(), &you);
            const bool in = r.at.ok() && r.at.x >= 0.f && r.at.y >= 0.f && r.at.x + r.at.w <= 1920.f && r.at.y + r.at.h <= 1080.f;
            const bool right = vhpanels::g_look == look && in && !(face && panelCovers(r.at, r.face)) && !(self && panelCovers(r.at, you));
            result(right ? PASS : FAIL, "Panels: a question stays open, " + say, fmt("box %.0f %.0f %.0f x %.0f; face %.0f %.0f %.0f x %.0f; yourself %.0f %.0f %.0f x %.0f", r.at.x, r.at.y, r.at.w, r.at.h,
                                                                                     face ? r.face.x : 0.f, face ? r.face.y : 0.f, face ? r.face.w : 0.f, face ? r.face.h : 0.f, you.x, you.y, you.w, you.h));
        });
        shot(look ? "panel-look-as-before" : "panel-look-small");
    }
    once("panels: the look: end", [] { vhpanels::close(g_panelRun.id), g_panelRun.id = 0; });
    wait(400, "panels: the look");
}
// The talk menu (menu/talk_menu.inc) with the same person: each act, what it says, how they feel afterwards (-4 to 4).
// "Give $20" is left out: it takes your money for good.
int g_talkMood = 0;
void addTalkAct(const std::string& name, int act, bool ends, std::function<bool(int before, int after)> right, bool pic) {
    using namespace vhgs;
    add("talk menu: " + name, 9000, [name, act, pic](ULONGLONG t) {
        const Ped& p = g_panelRun.who;
        if (!alivePed(p)) return result(SKIP, "Talk menu: " + name, "the test person is gone"), true;
        if (t == 0) {
            if (g_talk == 0) g_talk = 1;
            if (talkDistance(p) > 6.f) ENTITY::SET_ENTITY_COORDS(p, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.6f, 2.4f, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f);
            if (!g_tk.open || !(g_tk.who == p)) talkOpen(p);
            return false;
        }
        if (t < 900) return false;
        const vhnote::Ask* a = g_tk.open ? vhpanels::g_notes.find(g_tk.panel) : nullptr;
        if (!a) return t > 6000 && (result(FAIL, "Talk menu: " + name, "the menu did not stay open"), true);
        if (act < 0) return result(a->options.size() == T_COUNT + (gameRowsFor(p) ? 2 : 0) ? PASS : FAIL, "Talk menu: " + name, fmt("%zu things to do, ", a->options.size()) + a->name + ", " + a->side), true;
        g_talkMood = talkMind(p).mood;
        talkDo(act);
        return true;
    });
    if (pic) shot("talk-menu-" + name);
    if (act < 0) return;
    wait(700, "talk menu: a moment");
    once("talk menu: " + name + ", what came of it", [name, ends, right] {
        const Ped& p = g_panelRun.who;
        if (!alivePed(p)) return;
        const int now = talkMind(p).mood;
        result(right(g_talkMood, now) && !g_tk.said.empty() && g_tk.open == !ends ? PASS : FAIL, "Talk menu: " + name,
               fmt("mood %d before, %d after; menu %s; ", g_talkMood, now, g_tk.open ? "open" : "closed") + g_tk.said);
    });
}
void addTalkMenu() {
    using namespace vhgs;
    once("talk menu: begin", [] { g_panelRun.talk = g_talk; if (g_panelRun.who.valid()) talkMind(g_panelRun.who) = {g_panelRun.who, 0, 0}; });
    const auto up = [](int b, int n) { return n == b + 1; };
    const auto same = [](int b, int n) { return n == b; };
    addTalkAct("opens", -1, false, same, true);
    addTalkAct("greet", T_GREET, false, up, true);
    addTalkAct("compliment", T_PRAISE, false, up, false);
    addTalkAct("small talk", T_CHAT, false, up, false);
    addTalkAct("come along", T_ALONG, true, same, false);
    add("talk menu: they follow", 15000, [](ULONGLONG t) {
        const Ped& p = g_panelRun.who;
        if (!alivePed(p)) return true;
        if (t == 0) ENTITY::SET_ENTITY_COORDS(p, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(1.f, 11.f, 0.f)), FALSE, FALSE, FALSE, FALSE, -1.f);
        const float gap = talkDistance(p);
        if (t < 1500 || (gap > 4.5f && t < 14000)) return false;
        result(g_tk.along == p && gap <= 4.5f ? PASS : FAIL, "Talk menu: they walk with you", fmt("put 11 m away, %.1f m after %.1f s", gap, t / 1000.0));
        return true;
    });
    addTalkAct("send away", T_AWAY, true, [](int b, int n) { return n == b - 1 && !g_tk.along.valid(); }, false);
    addTalkAct("insult", T_INSULT, true, [](int b, int n) { return n == b - 2; }, false);
    addTalkAct("threaten", T_THREAT, true, [](int b, int n) { return n < b; }, true);
    once("talk menu: end", talkMenuEnd);
}
void addPanels() {
    if (rehearsal()) { once("panels", [] { result(SKIP, "Panels", "only in the game"); }); return; }
    using vhnote::Ask;
    add("panels: somebody to talk to", 9000, [](ULONGLONG t) {
        PanelRun& r = g_panelRun;
        if (t == 0) {
            setMenuOpen(false);
            r = PanelRun{};
            r.set = true, r.cards = vhpanels::g_cards, r.show = vhpanels::g_show;
            vhpanels::g_cards = 0, vhpanels::g_show = 0;
            result(press(kTalkLookRow, 0) ? PASS : FAIL, "Panels: the row for their look", "small and see-through, for everything that follows");
            // The list is only filled once the people's library was open, so it is fetched here; else people of the menu's own list.
            if (g_pedRecords.empty() && g_catalogLogger) g_pedRecords = g_catalogLogger->Snapshot("ped");
            std::vector<uint64_t> keys;
            for (const auto& rec : g_pedRecords)
                if (rec.model_id_kind == "spawn_key64" && keys.size() < 8)
                    if (const uint64_t key = parseModelKey(rec.model_hash)) keys.push_back(key);
            const size_t most = keys.size() + 4;
            for (const auto& u : vinco::dresser::uniforms()) if (u.job != vinco::dresser::Job::police && keys.size() < most) keys.push_back(u.key);
            line(fmt("panels: %zu people in the library, %zu models to try", g_pedRecords.size(), keys.size()));
            for (const uint64_t key : keys) {
                if (!spawnPed(key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.6f, 2.4f, 0.f)), ENTITY::GET_ENTITY_HEADING(me()) + kHalfTurn, &r.who)) continue;
                if (r.who.valid()) break;
            }
            if (!r.who.valid()) { result(SKIP, "Panels: beside a person", "the game gave no person"); return true; }
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(r.who, TRUE, TRUE);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.who, TRUE);
        }
        return t > 2000;
    });
    once("panels: notifications", [] {
        { const vhpanels::ByPlayer byYou; notify("Release test: the answer to something you did"); }
        vhnote::Note n;
        n.title = "Wages", n.text = "Release test: news without hurry", n.amount = "+ $250";
        vhpanels::push(n);
        n = {};
        n.kind = vhnote::ALARM, n.title = "Your body", n.text = "Release test: something you should not miss";
        vhpanels::push(n);
    });
    wait(700, "panels: notifications");
    once("panels: notifications", [] {
        const auto& notes = vhpanels::g_notes.notes();
        int kinds = 0;
        for (const auto& n : notes) kinds |= 1 << n.kind;
        result(kinds == 7 ? PASS : FAIL, "Panels: result, news and warning", fmt("%zu shown, kinds %d of 7", notes.size(), kinds));
    });
    shot("panel-notifications");
    add("panels: a job line", 2500, [](ULONGLONG t) {
        vhnote::TaskLine l;
        l.key = "test:line", l.left = "Parcel 1 of 3", l.mid = "1:24", l.right = "$120", l.progress = 0.6f;
        vhpanels::g_notes.task(l);
        return t > 900;
    });
    shot("panel-job-line");
    wait(1500, "panels: the job line goes");
    once("panels: a job line", [] {  // a mod may have a line of its own up there
        bool ours = false;
        for (const auto& l : vhpanels::g_notes.tasks()) ours |= l.key == "test:line";
        result(!ours ? PASS : FAIL, "Panels: a job line ends by itself", fmt("%zu lines of mods stay", vhpanels::g_notes.tasks().size() - (ours ? 1 : 0)));
    });
    // a key for a thing in the world
    add("panels: a prompt", 5000, [](ULONGLONG t) {
        PanelRun& r = g_panelRun;
        if (t == 0) {
            vhnote::Prompt p;
            p.text = "Fill up", p.right = "$42", p.use = [] { ++g_panelRun.used; };
            const Vector3 here = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
            r.used = 0, r.id = vhpanels::prompt(std::move(p), &here, Entity{}, 3.f);
        }
        return t > 900 && (vhpanels::g_notes.activePrompt() != nullptr || t > 4500);
    });
    shot("panel-prompt");
    once("panels: a prompt, its key", [] { vhpanels::onKey(vhpanels::keyOf(vhpanels::kUseKeys, vhpanels::g_use), false); });
    wait(400);
    once("panels: a prompt", [] {
        PanelRun& r = g_panelRun;
        result(r.used == 1 ? PASS : FAIL, "Panels: a prompt and its key", fmt("used %d time(s)", r.used));
        vhpanels::close(r.id), r.id = 0;
    });
    // the questions
    Ask talk;
    talk.kind = vhnote::TALK, talk.name = "Hungry stranger", talk.text = "\"Could you spare something to eat?\"", talk.level = 3;
    talk.options = {{"yes", "Buy a meal", "$15", "", false}, {"rob", "Take their money", "", "", true}, {"no", "Not today", "", "", false}};
    addQuestion("talk", talk, true, {'1'}, "yes", "");
    addQuestion("talk, Esc", talk, true, {VK_ESCAPE}, "", "closed");
    addTalkLooks(talk);
    Ask call;
    call.kind = vhnote::CALL, call.name = "Kim", call.text = "Do you have time? We could meet.", call.yes = "Let's meet", call.no = "Not today", call.seconds = 8.f;
    addQuestion("call, yes", call, false, {vhpanels::keyOf(vhpanels::kYesKeys, vhpanels::g_yes)}, "yes", "");
    addQuestion("call, no", call, false, {vhpanels::keyOf(vhpanels::kNoKeys, vhpanels::g_no)}, "no", "");
    call.seconds = 3.f;
    addQuestion("call, nobody answers", call, false, {}, "", "timeout");
    Ask decide;
    decide.kind = vhnote::DECIDE, decide.name = "Vice City Hospital", decide.text = "Broken leg, bruise", decide.yes = "Treat me", decide.no = "Leave";
    decide.options = {{"all", "Full treatment", "$310", "", false}, {"rest", "Drip and rest: full health", "$100", "", false}};
    addQuestion("decide", decide, false, {'1', VK_RETURN}, "all", "");
    addQuestion("decide, Enter alone", decide, false, {VK_RETURN, VK_ESCAPE}, "", "closed");
    addTalkMenu();
    once("panels: the keys", [] {
        result(vhpanels::g_takes.load() == 0 ? PASS : FAIL, "Panels: the keys are the game's again", fmt("%d kept", vhpanels::g_takes.load()));
        panelsEnd();
    });
}

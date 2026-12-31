// SETTINGS > System > Save protection and MODS > Save states: the menu's side of save_states.h and save_guard.h. Pulled in by
// platform_pages.inc above tickLua. Script thread only. The game's save folder is listed and copied, never written.

namespace vhbuilder { const char* staysOf(const MenuRow& row); }  // save_builder.inc
namespace vhsaves {

// ---- What is kept for the next start, in VINCO_Theme.ini (menu.cpp) -----------------------------------------------------------
int g_level = vhsave::Guard::OFF;  // the row "Save protection". Until 2026-12-29 it asked before the first change; in the middle of a cash machine that only stood in the way
bool g_statesOn = true;            // the row "Mods follow your saves"

vhsave::Keeper g_keeper;
vhsave::Guard g_guard;
vhsave::Held g_held;                // what mods pay in while the question is open, and after a yes until it is booked
std::string g_event;               // save_loaded, waiting for the mods to stand
int g_panel = 0;                   // the question on the screen while you play, 0: none
bool g_panelIsGuards = false;
std::string g_wants;               // what stays, of the change somebody asked for
bool g_wantsAsk = false;
ULONGLONG g_askAt = 0;

std::filesystem::path copiesFolder() { return dataFolder().empty() ? std::filesystem::path() : dataFolder() / vinco::ledger::kCopiesFolder; }
void rebuildPage();

// ---- The account book of all mods (account_book.h) ----------------------------------------------------------------------------
// Its file lies in VINCO's folder; for each save of the game it is kept with the stores of the mods, under a name no folder can have.
std::vector<std::pair<uint32_t, int64_t>> g_came;  // settled while nobody knew yet which save this is: the book of the save hears of it
uint32_t g_bookWritten = 0;
bool g_bookUnread = false;  // the file is there and could not be read: it is not written over in this session
std::filesystem::path bookFile() { return dataFolder().empty() ? std::filesystem::path() : dataFolder() / "account-book.txt"; }
void settled(uint32_t ticket, int64_t came) { g_came.emplace_back(ticket, came); }
void bookedNow(uint32_t ticket, int64_t came) { g_lua.booked(ticket, came); }
void readAccountBook() {
    std::string text;
    const auto got = filecore::readWhole(bookFile(), text, vhbook::kTextMost);
    if (got == filecore::Read::done && !g_lua.book().read(text)) {
        std::filesystem::path bad = bookFile();
        bad += L".bad";
        std::error_code e;
        std::filesystem::rename(bookFile(), bad, e);
        host::logLine("VINCO: account book: the file is damaged and was put aside, the book begins anew");
    } else if (got == filecore::Read::held || got == filecore::Read::tooBig) {
        g_bookUnread = true;
        host::logLine("VINCO: account book: the file cannot be read; it is left alone, and the book of this session is not kept");
    }
    g_bookWritten = g_lua.book().changes();
    host::logLine("VINCO: account book: " + std::to_string(g_lua.book().entries().size()) + " bookings of the mods");
}
void writeAccountBook() {
    g_bookWritten = g_lua.book().changes();
    if (!g_bookUnread && !bookFile().empty() && !filecore::writeSoon(bookFile(), g_lua.book().text())) host::logLine("VINCO: account book: the file could not be written");
}
void tickAccountBook(ULONGLONG now) {
    static ULONGLONG next = 0;
    if (!g_keeper.holds()) for (const auto& [ticket, came] : std::exchange(g_came, {})) g_lua.booked(ticket, came);
    if (g_bookWritten == g_lua.book().changes() || (now < next && !vhgs::worldStands())) return;
    next = now + 5000;
    writeAccountBook();
}

// ---- The question -------------------------------------------------------------------------------------------------------------
void answered(bool yes, bool session) {
    const bool again = std::exchange(g_wantsAsk, false);
    if (yes) g_guard.yes(session); else g_guard.no();
    host::logLine(std::string("VINCO: save protection: ") + (yes ? session ? "yes for this session" : "yes until the next load" : "no"));
    if (yes) {
        if (again && !g_held.any()) notify("Now do it again: changes to your save are allowed");  // what is held is booked by tick()
    } else if (const int64_t lost = g_held.drop(settled)) {
        notify("Not paid in, because it would stay in your save: " + vinco::moneyText(lost));
    }
    rebuildPage();
}
// Somebody wants to change WHAT. False: not now, and WHY; the question comes up by itself.
bool g_givesBack = false;
// The release test puts back what it took itself: nobody has to answer a question for that. "Locked" and a no of the player still count.
struct GivesBack {
    GivesBack() { g_givesBack = true; }
    ~GivesBack() { g_givesBack = false; }
    GivesBack(const GivesBack&) = delete;
    GivesBack& operator=(const GivesBack&) = delete;
};
bool may(const char* what, std::string* why) {
    g_guard.level = g_level, g_guard.tests = vhgs::releaseTestRuns();
    const auto say = g_guard.say();
    if (say == vhsave::Guard::GO || (g_givesBack && say == vhsave::Guard::ASKS)) return true;
    if (why) *why = vhsave::Guard::why(say);
    if (say == vhsave::Guard::ASKS) g_wants = what, g_wantsAsk = true;
    return false;
}
bool ledgerMay(const wchar_t* what, std::string* why) { return may(vhsave::wordsFor(what), why); }
// Money for a mod's pay: while the question is open it is kept, and booked with the yes.
bool payLater(int64_t amount, bool account, uint32_t ticket, std::string* why) {
    if (g_guard.say() != vhsave::Guard::ASKS) return false;
    g_held.add(ticket, amount, account);
    if (why) *why = "waits for your answer: it would stay in your save";
    return true;
}
bool nativeMay(uint64_t id, const uint64_t* cells, int count) {
    const vhsave::SaveNative* const n = vhsave::saveNative(id);
    if (!n || (n->yours && !(count >= 2 && Entity{cells[0], cells[1]} == Entity(me())))) return true;
    std::string why;
    if (may(n->what, &why)) return true;
    static ULONGLONG said = 0;
    if (const ULONGLONG now = GetTickCount64(); now - said > 10000) said = now, host::logLine("VINCO: save protection: a mod's native was not called: " + why);
    return false;
}

// ---- Rows ---------------------------------------------------------------------------------------------------------------------
// What stays in the save when this row runs; nullptr: nothing, or it is about to be switched off.
const char* staysOf(int page, const MenuRow& row) {
    if (page == SAVES_P) return nullptr;  // the list itself
    if (page == BUILDER_P) return vhbuilder::staysOf(row);
    if (row.onOff.at && *row.onOff.at) return nullptr;
    if (const vhsave::Stays* const s = vhsave::staysFor(vhui::stripLab(row.caption))) return s->what;
    if (!row.button.run) return nullptr;
    if (page == WEAPON_GIVE_P) return "The weapons you own.";
    if (!row.held.reach.empty() && page == ITEMS_P) return vhsave::wordsFor(L"items");
    if (!row.held.reach.empty() && page == WEAPON_CUSTOM_P) return vhsave::wordsFor(L"parts");
    return nullptr;
}
const char* backOf(const MenuRow& row) {
    const vhsave::Stays* const s = vhsave::staysFor(vhui::stripLab(row.caption));
    return s ? s->back : vhsave::kOldSave;
}
vhsave::Guard::Say sayNow() { return g_guard.level = g_level, g_guard.tests = vhgs::releaseTestRuns(), g_guard.say(); }
// A key of yours, or a mod with vh.row, wants the row. There is no dialog of the row for them.
bool rowMay(const MenuRow& row, std::string* why) {
    int page = -1, index = -1;
    (void)rdLocate(&row, page, index);
    const char* const what = staysOf(page, row);
    return !what || may(what, why);
}

// ---- The states of the mods' stores -------------------------------------------------------------------------------------------
struct MenuSide : vhsave::Side {
    vhsave::Texts stores() override {
        vhsave::Texts all = g_lua.stores(scriptsFolder().wstring());
        all[vhbook::kStoreName] = g_lua.book().text();
        all[vhstart::kStoreName] = vhback::g_text;
        if (vhwhole::on()) all[vhwhole::kStoreName] = vhwhole::g_text;  // in development: only in the measuring round
        return all;
    }
    void putStores(const vhsave::Texts& texts) override { putStoresFor(texts, "load"); }
    void putStoresFor(const vhsave::Texts& texts, const char* why) override {
        if (std::any_of(texts.begin(), texts.end(), [this](const auto& one) { return !silent(one.first); })) liftLuaDim();
        vhsave::Texts mods = texts;
        if (const auto book = mods.extract(vhbook::kStoreName); !book.empty()) {  // before the mods start again: they may look into it at once
            if (!g_lua.book().read(book.mapped())) log("account book: the one of this save is damaged, the book stays as it is");
            writeAccountBook();
        }
        if (const auto place = mods.extract(vhstart::kStoreName); !place.empty()) vhback::g_text = place.mapped();
        if (const auto whole = mods.extract(vhwhole::kStoreName); !whole.empty()) vhwhole::g_text = whole.mapped();
        if (mods.empty()) return;
        g_lua.putStores(scriptsFolder().wstring(), mods, why);
        if (g_luaLoaded) rebuildLuaModsPage(), rebuildLuaPage();
    }
    bool files(vhsave::Slots& out) override {
        const std::filesystem::path saves = vinco::ledger::savesFolder();
        return !saves.empty() && vhsave::listSaves(saves, out);
    }
    std::filesystem::path fileOf(const std::string& folder, const std::filesystem::path& scripts) override {
        if (silent(folder)) return {};  // it has no file of its own: the next load brings it anew
        return folder == vhbook::kStoreName ? bookFile() : Side::fileOf(folder, scripts);
    }
    bool silent(const std::string& store) const override { return store == vhstart::kStoreName || store == vhwhole::kStoreName; }
    void again() override { vhback::loaded(true); }
    void event(const std::string& json) override {
        g_event = vhback::withStart(json);
        vhback::loaded(json.find("\"matched\":true") != std::string::npos);
    }
    bool ask(const vhsave::Question& q, std::function<void(const std::string&, bool)> answer) override {
        if (g_panel && g_panelIsGuards) return false;
        vhnote::Ask a;
        a.kind = vhnote::DECIDE, a.name = q.title, a.text = q.text, a.note = q.note, a.yes = "Confirm", a.no = "Later";
        for (const auto& [name, value] : q.facts) a.facts.push_back({name, value});
        for (const auto& o : q.options) {
            vhnote::Option one;
            one.id = o.id, one.text = o.text, one.right = o.right;
            a.options.push_back(std::move(one));
        }
        a.answer = [answer](const std::string& option, const std::string&) { g_panel = 0, answer(option, !option.empty()); };
        if (g_panel) vhpanels::close(g_panel);
        g_panel = vhpanels::ask(std::move(a), {}), g_panelIsGuards = false;
        return g_panel != 0;
    }
    void tell(const std::string& text) override { notify(text); }
    void log(const std::string& line) override { host::logLine("VINCO: " + line); }
} g_side;

std::string stateForMods() { return vhback::withStart(g_keeper.answer()); }

int64_t gameMinute() {  // of the game's own clock, counted as stage.lua counts its days
    int y = CLOCK::GET_CLOCK_YEAR();
    const int m = CLOCK::GET_CLOCK_MONTH() + 1, d = CLOCK::GET_CLOCK_DAY_OF_MONTH();
    if (y <= 0 || m < 1 || m > 12 || d < 1 || d > 31) return -1;
    return vhsave::dayOf(y, m, d) * 1440 + CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES();
}
void tick() {
    const ULONGLONG now = GetTickCount64();
    static bool begun = false;
    static ULONGLONG at = 0;
    if (!begun) {
        begun = true;
        vinco::ledger::setGuard(&ledgerMay);
        g_keeper.turn(g_statesOn);
        g_keeper.begin(g_side, dataFolder(), scriptsFolder());
        readAccountBook();
        vinco::ledger::setSettled(&settled);
    }
    if (now - at < 100) return;
    at = now;
    const auto yes = [](uint64_t id) { return vh::invoke<BOOL>(id) != FALSE; };
    vhsave::Look look;
    const Ped you = me();
    look.ms = now, look.screen = yes(0x6F9A64F38E2B40A7ull), look.saving = host::gameIsSaving();                           // GET_IS_LOADING_SCREEN_ACTIVE
    look.loading = look.screen || !you.valid() || yes(0xAD6886E212DF34E0ull) || yes(0x20D007B80AB8D37Full) ||        // IS_PLAYER_SWITCH_IN_PROGRESS, IS_SCREEN_FADED_OUT
                   yes(0x184772FFFD0C6410ull) || yes(0x005D10DBF313339Cull);                                        // IS_SCREEN_FADING_OUT, IS_SCREEN_FADING_IN
    if (you.valid()) {
        look.body = std::to_string(you.a) + ":" + std::to_string(you.b);
        look.now = {host::bodyWho(), gameMinute(), vinco::ledger::cash(), vinco::ledger::accountAndSavings()};
    }
    // The release test sets clocks and money and saves nothing of its own: it is no load and no state.
    const bool rests = vhgs::releaseTestRuns();
    g_keeper.turn(g_statesOn && !rests);
    static bool saving = false;
    if (look.saving && !std::exchange(saving, look.saving) && !rests) vhback::gameSaves(), vhwhole::gameSaves();  // before the keeper takes the stores of this moment
    saving = look.saving;
    // Its question goes with it: it would stay over the picture and its answer would do nothing (a block of the test on 2026-12-26).
    if ((rests || !g_statesOn) && g_panel && !g_panelIsGuards) vhpanels::close(std::exchange(g_panel, 0)), host::logLine("VINCO: save states: the question was put away, it comes with the next load");
    g_keeper.tick(look);
    vinco::ledger::holdMods(g_keeper.holds());
    tickAccountBook(now);
    static uint32_t loads = 0;
    static bool screen = false;
    const bool over = screen && !look.screen && (!g_statesOn || !g_keeper.ready());  // without the states: every loading screen counts
    screen = look.screen;
    if (over || loads != g_keeper.loads()) {
        loads = g_keeper.loads();
        vinco::loadCame();  // the keeper also knows a load by its money
        g_guard.loaded(), g_held.drop(settled), g_wantsAsk = false;
        if (g_panel && g_panelIsGuards) vhpanels::close(std::exchange(g_panel, 0));
    }
    // The question of the protection, when it was not one of a row in the menu.
    if (sayNow() != vhsave::Guard::ASKS) {
        if (g_guard.say() == vhsave::Guard::GO && g_held.any() && !look.loading) {  // answered, or switched off: one after the other
            const int64_t lost = g_held.pay(now, [](const vhsave::Held::One& one, int64_t* amount) {
                const vinco::Answer a = one.account ? vinco::ledger::accountForMod(one.amount, one.ticket) : vinco::ledger::walletForMod(one.amount, vinco::ledger::kModCashIn, one.ticket);
                *amount = a.amount;
                using Said = vhsave::Held;
                return a.outcome == vinco::Outcome::waiting ? Said::waits : a.ok() ? Said::came : a.outcome == vinco::Outcome::busy || a.outcome == vinco::Outcome::unreadable ? Said::busy : Said::refused;
            }, settled);
            if (lost) notify("Could not be paid in: " + vinco::moneyText(lost));
        } else if (g_held.any() && g_guard.say() != vhsave::Guard::GO) {  // locked meanwhile, or a no with a row
            notify("Not paid in, because it would stay in your save: " + vinco::moneyText(g_held.drop(settled)));
        }
        g_wantsAsk = false;
        return;
    }
    if (!g_wantsAsk || look.loading || now < g_askAt || g_confirm.open || g_panel) return;
    g_askAt = now + 5000;
    if (g_open) {
        g_confirm = {true, -1, -1, 0, 0, true};
        InterlockedExchange(&g_confirmEnter, 0);
        return;
    }
    vhnote::Ask a;
    a.kind = vhnote::DECIDE, a.name = "Save protection", a.yes = "Confirm", a.no = "Not now";
    a.text = "This will stay in your save when the game saves next. May it be changed?";
    a.note = g_wants;
    const auto option = [&](const char* id, const char* text) { vhnote::Option o; o.id = id, o.text = text, a.options.push_back(std::move(o)); };
    option("no", "No, leave my save alone"), option("yes", "Yes, until the next load"), option("session", "Yes, for this session");
    a.answer = [](const std::string& choice, const std::string&) {
        g_panel = 0;
        if (choice.empty() && g_open) return;  // the menu came up: it is asked there
        if (choice.empty()) { g_askAt = GetTickCount64() + 60000; return; }
        answered(choice != "no", choice == "session");
    };
    g_panel = vhpanels::ask(std::move(a), {}), g_panelIsGuards = true;
}
void beforeFrame() {
    if (!g_event.empty()) g_lua.event("save_loaded", std::exchange(g_event, {}));
}
bool wait() { return g_keeper.holds(); }

// ---- The page -----------------------------------------------------------------------------------------------------------------
std::string levelWords() {
    if (g_level == vhsave::Guard::OFF) return "Off: nothing asks and nothing is held back";
    if (g_level == vhsave::Guard::LOCKED) return "Locked: nothing that stays in a save is changed";
    return !g_guard.answered() ? "Asks before the first change after a load" : g_guard.forSession() ? "You said yes for this session" : g_guard.say() == vhsave::Guard::NO ? "You said no until the next load" : "You said yes until the next load";
}
void rebuildPage() {
    std::vector<MenuRow> rows;
    rows.push_back(headline("Protection"));
    rows.push_back(captioned(levelWords()).explain("The level is chosen in SETTINGS > System > Save protection."));
    rows.push_back(buttonFor("Ask me again", [] { g_guard.again(), rebuildPage(); notify("The next change to your save asks again"); }).explain(
        "Takes back your last answer. The next change that stays in your save asks first."));
    rows.push_back(headline("Mods follow your saves"));
    rows.push_back(captioned(g_keeper.words()).explain(
        "Whenever the game saves, VINCO keeps the data of all mods as it is at that moment. After you load that save, the same data comes back. "
        "Settings and keys of the mods are never put back."));
    for (const vhsave::KeptLine& k : vhsave::keptLines(g_keeper.book())) {  // what a load of each save brings back, to be seen before the load
        const char* const more = "When you load this save, the mods get back the data they had when the game wrote it. The time of the game's clock and your money at that moment "
                                 "are shown, to know the save again. A save without a line here was written before VINCO kept anything for it: after loading it the mods keep "
                                 "the data they have now.";
        rows.push_back(captioned("Kept for " + k.slot + ": " + k.clock + (k.money < 0 ? "" : ", $" + std::to_string(k.money)) + ", mods: " + std::to_string(k.mods))
                           .explain(k.here ? std::string("The game goes on from this one. ") + more : std::string(more)));
    }
    rows.push_back(buttonFor("Back to the mods' data before the last load", [] {
        notify(g_keeper.undo() ? "The mods have the data back that they had before the last load" : "There is nothing to put back");
        rebuildPage();
    }).explain("For the case that the wrong data came back after a load. Your save itself is not changed."));
    rows.push_back(headline("Where you start"));
    rows.push_back(captioned(vhback::words()).explain("The place, the direction and the car you were driving, kept in the moment the game saves. Chosen in SETTINGS > System > Where you start after loading."));
    rows.push_back(captioned(vhback::g_last).explain("What happened after the last load."));
    rows.push_back(buttonFor("Take me to where I last saved", [] { vhback::goByHand(); }).explain(
        "At once, with a short dark. Not during a mission and not while the police are after you. In testing."));
    std::error_code e;
    struct Copy { std::wstring time; std::filesystem::path path; };
    std::vector<Copy> copies;
    for (std::filesystem::directory_iterator it(copiesFolder(), e), end; !e && it != end; it.increment(e))
        if (const std::wstring time = vhsave::timeIn(it->path().filename().wstring()); !time.empty()) copies.push_back({time, it->path()});
    std::sort(copies.begin(), copies.end(), [](const Copy& a, const Copy& b) { return a.time > b.time; });
    rows.push_back(headline("Copies of your saves (" + std::to_string(copies.size()) + ")"));
    if (copies.empty()) rows.push_back(captioned("No copy yet").explain("One is made by itself before the first change of a session that stays in your save."));
    for (const Copy& c : copies) {
        size_t files = 0;
        const uint64_t bytes = folderBytes(c.path, &files);
        const std::string t = std::filesystem::path(c.time).u8string();
        const std::string when = t.substr(0, 4) + "-" + t.substr(4, 2) + "-" + t.substr(6, 2) + " " + t.substr(9, 2) + ":" + t.substr(11, 2);
        rows.push_back(captioned(when + ", " + std::to_string(files) + " files, " +
                                 std::to_string((bytes + 524288) >> 20) + " MB").explain(utf8Path(c.path.filename())));
    }
    rows.push_back(buttonFor("Open the folder with the copies", [] {
        std::error_code none;
        std::filesystem::create_directories(copiesFolder(), none);
        vhfolders::showFolder(copiesFolder());
    }).explain("To put a copy back by hand: quit the game. Rename the game's folder \"saves\", so that nothing is lost. Copy one of the copies to its place and name it \"saves\". "
               "The file WHERE-THEY-BELONG.txt beside the copies names that place. The newest ten copies are kept. VINCO never writes into the game's save folder."));
    rows.push_back(headline("What stays in your save"));
    for (const vhsave::Stays& s : vhsave::kStays) {
        std::string row = s.row;
        if (!row.empty() && row.back() == '*') row.pop_back();
        rows.push_back(captioned(row).explain(std::string(s.what) + " Way back: " + s.back + (s.sure == vhsave::Sure::seen ? "" : " Nobody has checked yet whether the game really keeps it.")));
    }
    rows.push_back(captioned("Items, weapon parts and single weapons").explain("Every row on Give Items, Customize Weapon and Give Weapon. Way back: Only an older save, or the copy of your saves."));
    rows.push_back(captioned("Not held back: time, place and your car").explain(
        "The game also saves where you stand, the time, the weather, and the car you keep with its paint and parts. Rows that change these do not ask."));
    replacePageItems(SAVES_P, std::move(rows));
    g_book.sheets[SAVES_P].heading = "Saves";
}
void levelChanged() { g_guard.level = g_level, saveTheme(), rebuildPage(); }
void statesChanged() { saveTheme(), rebuildPage(); }

}  // namespace vhsaves

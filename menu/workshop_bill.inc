// The studios at a place of the game (2026-12-27). Included by vehicle_studio.inc, inside vstudio, right before the cards of the workshop.
//
//   begin and end   what the studios had from the menu (their undo list, LIVE, the studio used last) is put aside and comes back.
//   the bill        a price for each part, our own estimates and called that; the repair as one line. Paid is the whole sum out of the wallet,
//                   or out of the account when the wallet has too little, by the bookings of the menu (game/ledger.h) with its question about
//                   the save before it.
//   afterwards      1.5 s after the payment, and once more when you leave, the car is looked at: what did not stay on it is paid back.
//   not paid        when the screen goes, however it goes, the car gets back every part it had. A note in the game's process does that for the
//                   next menu when this one is unloaded in the middle (left_behind.h has the same way for people and vehicles).
// The rules are in onsite_core.h, with their test. Paying, holding and refunding were not seen in the game yet.
constexpr float kBillH = 252.f;
constexpr char kUnpaidNote[] = "VINCO_UNPAID_PARTS";  // in the environment of the game's process: it ends with the game, as the handles in it do
struct Repair { bool ordered = false; onsite::Damage was; int64_t paid = 0; int purse = onsite::NO_PURSE; };
struct {
    bool damaged = false;          // there is something to repair
    onsite::Damage damage;
    Repair repair;
    onsite::Receipts receipts;
    ULONGLONG lookAt = 0;          // did what was paid for stay on
    Vehicle car;                   // what the bill is for
    std::vector<uint32_t> before;  // all the car had when you came, or when you paid last
    onsite::Leaving leaving;
    bool toldHidden = false;       // you were told that the new colour is not seen, and pressed PAY
    size_t noted = 0;              // the note is for so many unpaid parts
    std::vector<Fit> menuVisit;    // put aside from the menu
    Vehicle menuOn;
    bool menuLive = false;
    int menuLast = 0;
} g_bill;
struct { Vehicle v; std::vector<uint32_t> parts; ULONGLONG at = 0, until = 0; int tries = 0; bool told = false; } g_undo;  // unpaid parts on their way off

bool undoRuns() { return g_undo.v.valid(); }
bool forSaleHere(const WsCategory& c, const WsVehiclePart& p) {  // no boost at a place: on some vehicles it brings the game down
    return !atPlace() || (c.place != 0xCF237743u && !boostItem(p.item) && !boostName(p.name));
}
void placeTaken(int slot, uint32_t item) { g_bill.receipts.replaced(slot, item); }
int64_t priceOf(const Fit& f) {
    if (static_cast<uint32_t>(f.slot) == paintkinds::kKindPlace && paintkinds::free(f.item, f.before, newColour())) return 0;
    return onsite::partPrice(static_cast<int>(vinco::carparts::tileOf(vinco::carcare::placeOf(f.item))));
}
int64_t repairSum() { return g_bill.repair.ordered && g_bill.damaged ? onsite::repairPrice(g_bill.damage) : 0; }
int64_t partsSum() {
    int64_t sum = 0;
    for (const Fit& f : g_visit) sum += priceOf(f);
    return sum;
}
int64_t billSum() { return partsSum() + repairSum(); }
bool unpaid() { return !g_visit.empty() || g_try.active || g_check.active; }

// Money for the pictures of the page renderer: "wallet,account". Only in its test run, never with the game.
bool demoMoney(int64_t* cash, int64_t* account) {
    static const std::string demo = [] {
        char v[48] = {};
        return GetEnvironmentVariableA("VINCO_TEST_RUN", v, sizeof(v)) && GetEnvironmentVariableA("VINCO_BILL_DEMO", v, sizeof(v)) ? std::string(v) : std::string();
    }();
    const size_t comma = demo.find(',');
    if (comma == std::string::npos) return false;
    *cash = std::atoll(demo.c_str()), *account = std::atoll(demo.c_str() + comma + 1);
    return true;
}
void balances(int64_t* cash, int64_t* account) {
    if (!demoMoney(cash, account)) *cash = vinco::ledger::cash(), *account = vinco::ledger::account();
}
onsite::Damage damageOf(const Vehicle& v) {
    onsite::Damage d;
    d.engine = VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v), d.body = VEHICLE::GET_VEHICLE_BODY_HEALTH(v), d.tank = VEHICLE::GET_VEHICLE_PETROL_TANK_HEALTH(v);
    for (int tyre = 0; tyre < 8; ++tyre) d.burst += VEHICLE::IS_VEHICLE_TYRE_BURST(v, tyre, FALSE) != FALSE;
    return d;
}

// ---- unpaid parts come off -----------------------------------------------------------------------------------------------
void note(const Vehicle& v) {
    const std::string text = onsite::noteText({v.a, v.b, ENTITY::GET_ENTITY_MODEL(v), g_bill.before});
    SetEnvironmentVariableA(kUnpaidNote, text.c_str());
}
void noteGone() { SetEnvironmentVariableA(kUnpaidNote, nullptr), g_bill.noted = 0; }
void undoEnds(const char* how) {  // how: for the log, null: there was nothing to take off
    if (how) logLine((std::string("VINCO: workshop: unpaid parts: ") + how).c_str());
    g_undo.v = {}, g_undo.parts.clear();
    noteGone();
    if (g_bill.menuOn.valid() && g_bill.menuOn == g_visitOn) g_visit = std::move(g_bill.menuVisit);  // what a last fit added meanwhile is off as well
    g_bill.menuVisit.clear(), g_bill.menuOn = {};
}
void tickUndo() {
    if (!undoRuns()) return;
    const ULONGLONG now = GetTickCount64();
    if (now < g_undo.at) return;
    if (!ENTITY::DOES_ENTITY_EXIST(g_undo.v)) return undoEnds("the vehicle is gone");
    if ((g_check.active || !g_wsPending.empty()) && now < g_undo.until) return;  // the last fit is still being looked at
    g_undo.at = now + 500;
    if (wsPutBack(g_undo.v, g_undo.parts)) {
        if (g_undo.told) notify("Not paid: the car is as it was.");
        g_nextRead = 0;
        return undoEnds("the car is as it was");
    }
    if (++g_undo.tries < 8) return;
    ::vhfault::guard(::vhfault::Guard::carParts);
    notify("Not paid: some of the old parts did not come back. Repair the car.");
    undoEnds("NOT all of the old parts came back");
}
void undoUnpaid(bool told) {
    const bool open = unpaid(), fitting = g_try.active;
    if (fitting) g_try.active = false, wsPutBack(g_try.v, snapList());
    if (visitCar())
        for (size_t i = g_visit.size(); i-- > 0;) restore(g_visit[i]), forget(g_visit[i].item);  // the newest first
    g_visit.clear();
    g_toggleBefore = g_peek = g_isBefore = false, g_backCheck = 0;
    if (!open || !visitCar()) return undoEnds(open ? "the vehicle is gone" : nullptr);
    g_undo.v = g_visitOn, g_undo.parts = g_bill.before, g_undo.tries = 0, g_undo.told = told;
    g_undo.at = GetTickCount64() + 700, g_undo.until = GetTickCount64() + 6000;
}
// The script of this menu died and the natives still work: at once. In a reload they do not, and the note stays for the next menu.
void unpaidOffNow() {
    onsite::Note n;
    char text[8192] = {};
    if (GetEnvironmentVariableA(kUnpaidNote, text, sizeof(text)) && onsite::noteRead(text, &n))
        if (const Vehicle v{n.a, n.b}; ENTITY::DOES_ENTITY_EXIST(v) && ENTITY::GET_ENTITY_MODEL(v) == n.model) wsPutBack(v, n.parts);
    noteGone();
}
void takeUpNote() {  // once, when somebody is there: what the menu before this one had to leave
    static bool done = false;
    if (done || !me().valid()) return;
    done = true;
    onsite::Note n;
    char text[8192] = {};
    if (!GetEnvironmentVariableA(kUnpaidNote, text, sizeof(text))) return;
    if (!onsite::noteRead(text, &n)) return noteGone();
    const Vehicle car{n.a, n.b};
    if (!ENTITY::DOES_ENTITY_EXIST(car) || ENTITY::GET_ENTITY_MODEL(car) != n.model) return noteGone();
    logLine("VINCO: workshop: the menu before this one was unloaded with unpaid parts on a car: they come off now");
    g_undo.v = car, g_undo.parts = n.parts, g_undo.at = g_undo.until = 0, g_undo.tries = 0, g_undo.told = true;
}

// ---- paying ---------------------------------------------------------------------------------------------------------------
bool bookBack(int64_t sum, int purse, std::string* why) {
    const bool account = purse == onsite::ACCOUNT;
    if (!vhsaves::may(vhsave::wordsFor(account ? L"bank" : L"wallet"), why)) return vhsaves::payLater(sum, account, 0, why);
    const vinco::Answer a = account ? vinco::ledger::accountForMod(sum) : vinco::ledger::walletForMod(sum, std::max(sum, vinco::ledger::kModCashIn));
    *why = a.text;
    return a.ok() || a.outcome == vinco::Outcome::waiting;
}
void payBack(int64_t sum, int purse, const std::string& what) {
    std::string why;
    const bool back = bookBack(sum, purse, &why);
    logLine(("VINCO: workshop: " + what + " did not stay on the car: " + onsite::dollars(sum) + (back ? " paid back" : " could NOT be paid back: " + why)).c_str());
    const std::string text = back ? "Did not stay on the car, " + onsite::dollars(sum) + " paid back: " + what : "Did not stay on the car, but " + onsite::dollars(sum) + " could not be paid back: " + what;
    say(text, 3);
    notify(text);
}
void lookAfterPaying() {
    const Vehicle v = g_bill.car;
    g_bill.lookAt = 0;
    Repair& r = g_bill.repair;
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return g_bill.receipts.clear(), void(r.paid = 0);
    std::vector<uint32_t> now;
    const bool readable = wsPartsOf(v, &now);
    const auto lost = g_bill.receipts.lost([&](uint32_t item, int slot) { return readable ? wsWentOn(v, item, slot, {}) : -1; });
    int64_t sum[3] = {};
    std::string names[3];
    for (const onsite::Paid& p : lost) {
        sum[p.purse] += p.price, names[p.purse] += (names[p.purse].empty() ? "" : ", ") + p.name;
        g_bill.before.erase(std::remove(g_bill.before.begin(), g_bill.before.end(), p.item), g_bill.before.end());  // it is not put on for nothing later
    }
    if (r.paid && !onsite::better(r.was, damageOf(v))) sum[r.purse] += r.paid, names[r.purse] += names[r.purse].empty() ? "Repair" : ", repair";
    r.paid = 0;
    for (const int purse : {onsite::WALLET, onsite::ACCOUNT}) if (sum[purse]) payBack(sum[purse], purse, names[purse]);
}
void orderRepair() {
    if (g_site != onsite::WORKSHOP) return;
    if (!g_bill.damaged) return say("Nothing to repair on this car.", 2);
    g_bill.repair.ordered = !g_bill.repair.ordered;
    say(g_bill.repair.ordered ? "The repair is on the bill. It is done when you pay." : "The repair is off the bill.");
}
void pay() {
    const Vehicle v = myVehicle();
    if (g_site != onsite::WORKSHOP || !v.valid() || v != g_visitOn) return;
    if (g_try.active || g_check.active) return say("One moment: a part is still being fitted.", 1);
    if (g_isBefore || g_toggleBefore) return g_toggleBefore = g_peek = false, say("Back to your parts. Pay again to go on.", 1);
    const int64_t sum = billSum();
    if (!sum) return say("Nothing to pay yet: fit a part or order the repair.");
    std::unordered_set<uint32_t> parts;
    if (partsOn(v, parts)) lookAtColour(parts);
    if (g_hider && !std::exchange(g_bill.toldHidden, true)) return say("Not paid yet: the new colour may not show on the car. Look at it in LIVE, or pay again to take it as it is.", 3);
    int64_t cash = 0, account = 0;
    balances(&cash, &account);
    if (cash < 0 && account < 0) return say("Your money cannot be read right now. Nothing was paid.", 3);
    const int purse = onsite::purseFor(sum, cash, account);
    if (!purse) return say("Not enough money. Take something off the bill, or leave: then everything is put back.", 3);
    if (vinco::ledger::busy()) return say("Another payment is still under way. Try again in a moment.", 1);
    std::string why;
    if (!vhsaves::may(vhsave::wordsFor(purse == onsite::WALLET ? L"wallet" : L"bank"), &why)) return say("Not paid: " + why, 3);
    const vinco::Answer a = purse == onsite::WALLET ? vinco::ledger::wallet(-sum) : vinco::ledger::accountForMod(-sum);
    if (!a.ok()) return logLine(("VINCO: workshop: not paid: " + a.text).c_str()), say("Not paid: " + a.text, 3);
    for (const Fit& f : g_visit) g_bill.receipts.add({f.item, f.slot, priceOf(f), purse, f.name}), forget(f.item);
    for (const Fit& f : g_visit)  // what the menu's own undo knew of these places no longer holds
        g_bill.menuVisit.erase(std::remove_if(g_bill.menuVisit.begin(), g_bill.menuVisit.end(), [&f](const Fit& m) { return f.slot && m.slot == f.slot; }), g_bill.menuVisit.end());
    logLine(("VINCO: workshop: " + onsite::dollars(sum) + " paid from the " + (purse == onsite::WALLET ? "wallet" : "account") + " for " + std::to_string(g_visit.size()) + " parts" + (repairSum() ? " and the repair" : "")).c_str());
    g_visit.clear();
    if (g_wsFittedOn == v && g_wsFittedVehicle.empty()) g_wsCarBefore.clear();  // the Workshop page starts from the car as it is now
    if (const int64_t repair = repairSum()) {
        g_bill.repair.was = damageOf(v), g_bill.repair.paid = repair, g_bill.repair.purse = purse, g_bill.repair.ordered = false;
        repairVehicle();
    }
    wsPartsOf(v, &g_bill.before);
    noteGone();
    g_bill.lookAt = GetTickCount64() + 1500, g_nextRead = GetTickCount64() + 400;
    say(purse == onsite::WALLET ? "Paid from your wallet: " + onsite::dollars(sum) : "Paid from your account: " + onsite::dollars(sum), 2);
}
void leaveOrAsk() {
    if (g_site != onsite::WORKSHOP || g_bill.leaving.ask(unpaid(), GetTickCount64())) return close();
    say("Not paid yet. ESC once more: the car gets its old parts back.", 3);
}

// ---- begin and end ----------------------------------------------------------------------------------------------------------
void siteBegin(int place) {
    if (undoRuns()) wsPutBack(g_undo.v, g_undo.parts), undoEnds("put back, the next visit begins");
    g_site = place;
    g_bill.menuLive = place == onsite::WARDROBE ? wstudio::g_live : g_live, g_bill.menuLast = g_last;
    g_groupOf.clear(), g_builtCat = -1;
    if (place == onsite::WARDROBE) return g_live = g_3d = false, wstudio::openAtPlace();
    tickVehicle();
    g_bill.car = g_bill.menuOn = g_visitOn, g_bill.menuVisit = std::move(g_visit);
    g_visit.clear();
    g_bill.receipts.clear(), g_bill.lookAt = 0, g_bill.repair = {}, g_bill.damaged = false, g_bill.toldHidden = false;
    g_bill.leaving.stay();
    if (!wsPartsOf(g_visitOn, &g_bill.before)) g_bill.before.clear();
    buildGroup();
    g_3d = false, g_live = true;  // the picture of the catalogue by itself when the game gives no camera
    say("Pick a part and FIT it. You pay at the end, for what is on the car then.");
}
void siteEnd() {
    const int place = std::exchange(g_site, onsite::NOWHERE);
    g_groupOf.clear(), g_builtCat = -1;
    g_last = g_bill.menuLast;
    if (place == onsite::WARDROBE) return wstudio::g_live = g_bill.menuLive, wstudio::leavePlace();
    g_live = g_bill.menuLive;
    if (!g_bill.lookAt && !g_bill.receipts.empty()) lookAfterPaying();  // the second look; the first one, when it is still to come, comes in its time
    undoUnpaid(true);
}
void tickBill(bool here) {
    takeUpNote();
    tickUndo();
    if (g_bill.lookAt && GetTickCount64() >= g_bill.lookAt) lookAfterPaying();
    if (g_site != onsite::WORKSHOP) return;
    const Vehicle v = myVehicle();
    if (here && (!v.valid() || v != g_visitOn)) return close();
    const ULONGLONG now = GetTickCount64();
    static ULONGLONG look = 0;
    if (now >= look) look = now + 500, g_bill.damage = damageOf(v), g_bill.damaged = vehicleNeedsRepair(v) || g_bill.damage.burst > 0;
    const size_t open = g_visit.size() + (g_try.active || g_check.active);
    if (open != g_bill.noted) open && !g_bill.before.empty() ? note(v) : noteGone(), g_bill.noted = open;
    if (!open) g_bill.leaving.stay();
    if (!g_hider) g_bill.toldHidden = false;
}

// ---- drawn ------------------------------------------------------------------------------------------------------------------
float drawPriceOf(const Fit& f, float right, float y, float h) {  // of a row under "Fitted in this visit"; its width
    const std::string price = onsite::dollars(priceOf(f));
    vhhub::TC(price, right, y, h, 12.5f, vhui::kMuted, 2);
    return tw(price, 12.5f);
}
void drawBill(const vhhub::Rect& b) {
    using namespace vhhub;
    card(b);
    const float x = b.x + 17, right = b.x + b.w - 17, w = right - x;
    vhui::kicker("Bill", x, b.y + 16, vhui::kMuted);
    const float ew = tw("ESTIMATED PRICES", 12.f, true) + 16.f;
    softR({right - ew, b.y + 12, ew, 20}, alpha(vhui::kAmber, 0x30), 5);
    TC("ESTIMATED PRICES", right - ew / 2, b.y + 12, 20, 12, vhui::kAmber, 1);
    const int n = static_cast<int>(g_visit.size());
    const int64_t parts = partsSum(), sum = parts + repairSum();
    TC(n == 1 ? std::string("1 part") : std::to_string(n) + " parts", x, b.y + 42, 24, 13, vhui::kSoft);
    TC(onsite::dollars(parts), right, b.y + 42, 24, 13, vhui::kSoft, 2);
    // The repair: one line for the whole car.
    TC("Repair", x, b.y + 72, 26, 13, g_bill.damaged ? vhui::kSoft : vhui::kDimText);
    if (g_bill.damaged) {
        const std::string price = onsite::dollars(onsite::repairPrice(g_bill.damage));
        const char* const what = g_bill.repair.ordered ? "REMOVE" : "ADD";
        const float pw = tw("$1,600", 13.f) + 10.f, bw = std::max(54.f, tw(what, 12.f, true) + 18.f);
        TC(price, right, b.y + 72, 26, 13, g_bill.repair.ordered ? vhui::kSoft : vhui::kDimText, 2);
        quiet({right - pw - bw, b.y + 72, bw, 26}, what, true, H_REPAIR);
    } else TC("nothing to repair", right, b.y + 72, 26, 13, vhui::kDimText, 2);
    R(x, b.y + 107, w, 1, vhui::kLine);
    TC("Total", x, b.y + 114, 30, 15, vhui::kText);
    TC(onsite::dollars(sum), right, b.y + 114, 30, 19, vhui::kText, 2);
    int64_t cash = 0, account = 0;
    balances(&cash, &account);
    const int purse = onsite::purseFor(sum, cash, account);
    const bool blind = cash < 0 && account < 0, poor = sum > 0 && !purse && !blind;
    const bool ofAccount = purse == onsite::ACCOUNT || (poor && account > cash);
    const vhlang::Shown has = vhlang::shown(blind ? std::string("Your money cannot be read right now") : ofAccount ? "On your account: " + onsite::dollars(account) : "In your wallet: " + onsite::dollars(std::max<int64_t>(cash, 0)));
    T(vhui::cutTo(has, 12.5f, w), x, b.y + 146, 12.5f, poor || blind ? vhui::kAmber : vhui::kMuted);
    const Rect p{x, b.y + 168, w, 34};
    if (purse) vhui::button(p, "PAY", vhui::kPrimary, 13.5f), hitRect(p, HIT_STUDIO, H_PAY);
    else quiet(p, poor ? "NOT ENOUGH MONEY" : "PAY", false, H_PAY);
    const auto lines = wrapTo("Leaving without paying puts everything back.", 12.f, w, 2);
    for (size_t i = 0; i < lines.size(); ++i) T(lines[i], x, b.y + 210 + i * 16.f, 12, vhui::kMuted);
}

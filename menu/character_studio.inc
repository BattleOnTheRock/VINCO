// Character editor (2026-12-22): one screen for everything about the character you play. Included by menu.cpp after
// vehicle_studio.inc; it needs the body, borrow and uniform code of menu.cpp and uniforms.inc before it.
//
//   left    who you are (Jason, Lucia or a borrowed body), the five tabs, six saved looks (body and the clothes put on
//           through the menu together, VINCO_Looks.ini beside the menu) and EVERYTHING BACK TO OWN.
//   middle  LIVE: the menu leaves the middle open. With Labs on a script camera stands in front of the character and
//           goes to the part you change (the calls and the table of views of the wardrobe
//           studio's camera); without Labs the game's own camera stays. DRAWING: a figure that shows which part a slider
//           changes; it is a drawing and says so.
//   right   1 Wardrobe      the wardrobe studio inside this screen once the shell connects it (g_wardrobeEmbed), else
//                           a card that opens it
//           2 Body          the eight sliders of ME > Look (the same values: g_bodyFat, g_bodyMuscle, g_bodyGroup) and
//                           what the game has now, read once a second
//           3 Measurements  the height (character_height.inc, [Lab]) and the 36 body controls one by one, by body part
//           4 Looks         face, hair, skin: future; no controls
//           5 Someone else  the rows of ME > Look > Become someone else and Transform. They run through activateOption, so
//                           each keeps its own question, warning and Lab lock.
//
// Nothing here changes a row, a page or a saved setting of its own. Untested in game on the day it was written.
namespace cstudio {
void close();
extern std::string g_height;  // the last answer of the game

// ---------------------------------------------------------------------------------------------------- what the shell connects
// The wardrobe inside tab 1. Embed draws into the rectangle right of the left column (372, 80, 1532 x 916); Input takes
// the keys and the mouse it wants before this screen's own (NUM 7/9 stay the tabs, ESC and NUM 0 back). The rest is
// optional: Live says whether the game shows in its middle, Hole which part of the rectangle that is, Aim puts this
// screen's camera where the wardrobe's views want it, Hints are its keys for the footer.
void (*g_wardrobeEmbed)(float x, float y, float w, float h) = nullptr;
void (*g_wardrobeInput)() = nullptr;
void (*g_wardrobeLive)(bool on) = nullptr;
vhhub::Rect (*g_wardrobeHole)(float x, float y, float w, float h) = nullptr;
void (*g_wardrobeAim)(int cam) = nullptr;
std::vector<std::pair<std::string, std::string>> (*g_wardrobeHints)() = nullptr;

// ---------------------------------------------------------------------------------------------------- state
extern const int kBase = 400000;  // this screen's share of HIT_STUDIO: menu.cpp hands click() the number without it
enum Tab { T_WARDROBE, T_BODY, T_MEASURE, T_LOOKS, T_OTHER, kTabs };
const char* const kTabName[kTabs] = {"Wardrobe", "Body", "Measurements", "Looks", "Someone else"};
const char* const kTabHint[kTabs] = {"Clothes, uniforms, sets", "Fat, muscle, six body parts", "Height and single values", "Face, hair, skin", "Swap, replacer, transform"};
enum { O_BECOME, O_PHONE, O_RETURN, O_FLAGS, O_JASON, O_LUCIA, O_HULK, O_BACK, kOther };
constexpr int kBodyRows = 8, kLooks = 6, kOwnStep = 2;  // kBodySteps[2] is "Own"

bool g_open = false, g_live = true;
int g_tab = T_BODY, g_row = 0;
enum View { V_WHOLE, V_FOLLOW, V_FREE };
int g_view = V_FOLLOW;
std::string g_status = "Pick a tab on the left. Changes show on the character at once.";
ULONGLONG g_statusAt = 0;
bool g_naming = false;     // a look's name is being typed
int g_pick[2] = {0, 0};    // replacer picked, not set yet
int g_clearAsk = -1;       // the slot whose x was clicked once
ULONGLONG g_clearAt = 0;
float g_panelH[kTabs] = {600, 830, 800, 600, 800};  // the right card is as high as its content (measured while drawing)
bool g_sample = false;     // page renderer only: sample readings, marked SAMPLE on the screen

void say(const std::string& s) { g_status = s; g_statusAt = GetTickCount64(); }
bool isOpen() { return g_open && ::g_open; }
bool embedded() { return g_tab == T_WARDROBE && g_wardrobeEmbed; }

// Slider i: 0 fat, 1 muscle, 2..7 the six body parts. The values are the ones the rows of ME > Look have.
int& body(int i) { return i == 0 ? g_bodyFat : i == 1 ? g_bodyMuscle : g_bodyGroup[std::clamp(i - 2, 0, 5)]; }
const char* bodyName(int i) { return i == 0 ? "Fat" : i == 1 ? "Muscles" : kBodyGroups[std::clamp(i - 2, 0, 5)]; }
std::string stepText(int i, int step) { return step == kOwnStep ? (i < 2 ? "Own" : "0") : kBodySteps[std::clamp(step, 0, 6)]; }

// Who you are, asked every 0.4 s while the screen is open.
struct Who { bool there = false, borrowed = false, male = false; std::string name = "Your character", other; } g_who;
void readWho() {
    const Ped p = me();
    g_who = {};
    if (!p.valid()) return;
    g_who.there = true;
    g_who.borrowed = transformed();
    const int who = bodyWho();  // -1 on a borrowed body: then the hidden story character says it
    g_who.male = who >= 0 ? who == 0 : PED::IS_PED_MALE(g_who.borrowed ? g_bodyOriginal : p) != FALSE;
    g_who.name = g_who.male ? "Jason" : "Lucia";
    if (!g_who.borrowed) return;
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(p);
    if (key == kKyleMonsterKey) g_who.other = "Hulk form";
    for (const auto& m : kReplaceModels) if (m.key && m.key == key) g_who.other = m.label;
    if (g_who.other.empty()) g_who.other = shownPersonName(p);
}

// What the body controls hold in the game now: averages of the fat and the muscle controls, all and per part.
struct Reading { bool ok = false; int n = 0; float all[2] = {}, part[6][2] = {}; int has[6][2] = {}; } g_read;
void readBody() {
    g_read = {};
    if (g_sample) {
        g_read.ok = true, g_read.n = 24, g_read.all[0] = 0.31f, g_read.all[1] = 0.62f;
        for (int g = 0; g < 6; ++g) g_read.has[g][0] = g_read.has[g][1] = 2, g_read.part[g][0] = 0.20f + 0.04f * g, g_read.part[g][1] = 0.55f + 0.03f * g;
        return;
    }
    if (bodyWho() < 0 || !bodyUsable()) return;
    std::map<uint32_t, float> now;
    if (!bodyControls(me(), now)) return;
    float sum[2] = {};
    int count[2] = {};
    for (const BodyControl& c : kBodyControls) {
        const auto more = now.find(c.more);
        if (c.kind == 0 || more == now.end() || !std::isfinite(more->second)) continue;
        float v = more->second;
        if (const auto less = c.less ? now.find(c.less) : now.end(); less != now.end() && std::isfinite(less->second)) v -= less->second;
        const int k = c.kind - 1;
        g_read.part[c.group][k] += v, ++g_read.has[c.group][k];
        sum[k] += v, ++count[k];
    }
    for (int g = 0; g < 6; ++g)
        for (int k = 0; k < 2; ++k) if (g_read.has[g][k]) g_read.part[g][k] /= static_cast<float>(g_read.has[g][k]);
    for (int k = 0; k < 2; ++k) if (count[k]) g_read.all[k] = sum[k] / static_cast<float>(count[k]);
    g_read.n = count[0] + count[1];
    g_read.ok = g_read.n > 0;
}

// The clothes: pieces put on through the menu (the dresser keeps the list; the wardrobe adds to it) and, where the
// game's list can be read, how many clothes are on at all. Once a second.
namespace dresser = vinco::dresser;
std::vector<dresser::Ours> g_on;
int g_wears = -1;  // clothes on the character, -1 = cannot be read
bool readClothes(std::vector<dresser::Piece>* out) {
    const Ped p = me();
    if (!p.valid() || transformed()) return false;
    const auto all = dresser::worn(p);
    if (all) *out = dresser::clothesOf(*all);
    return all.has_value();
}
bool uniformOn() { return dresser::uniformOn().has_value(); }
void readOn() {
    g_on = dresser::ours();
    std::vector<dresser::Piece> now;
    g_wears = readClothes(&now) ? static_cast<int>(now.size()) : -1;
    if (g_wears < 0) return;
    g_on.erase(std::remove_if(g_on.begin(), g_on.end(), [&](const dresser::Ours& o) { return !dresser::isIn(now, o.goods); }),  // replaced or taken off since
               g_on.end());
}
// "Back to your own look" puts on what the dresser noted before the first change. The same note is made here when the editor
// opens and nothing of the menu is on, so that the page can say how far you are from it.
void noteOwnClothes() {
    if (dresser::ours().empty() && !uniformOn() && !dresser::busy() && !transformed()) dresser::noteOwn();
}

int bodyChanges() {
    int n = 0;
    for (int i = 0; i < kBodyRows; ++i) n += body(i) != kOwnStep;
    for (int f : g_bodyFine) n += f != 0;
    return n + (vhheight::g_pick != vhheight::kOwn ? 1 : 0);
}
int measureChanges() {  // the part of them on the Measurements tab
    return static_cast<int>(std::count_if(std::begin(g_bodyFine), std::end(g_bodyFine), [](int f) { return f != 0; })) + (vhheight::g_pick != vhheight::kOwn ? 1 : 0);
}
int otherChanges() { return (g_who.borrowed ? 1 : 0) + (g_replaceWith[0] ? 1 : 0) + (g_replaceWith[1] ? 1 : 0); }
int clothChanges() { return static_cast<int>(g_on.size()) + (uniformOn() ? 1 : 0); }

// ---------------------------------------------------------------------------------------------------- rows of ME > Look
// Runs a row of the menu the way its list does: its question, its warning and its Lab lock stay.
bool runRow(const char* label, int direction = 0, bool confirmed = false, int page = PLAYER_P) {
    MenuRow* it = pageRow(page, label);
    int p = -1, i = -1;
    if (!it || !rdLocate(it, p, i)) { say("This function is not available right now."); return false; }
    if (it->held.locked) { say(it->held.lab ? "Lab feature: turn on SETTINGS > Labs first." : "Not available in this build."); return false; }
    activateOption(p, i, direction, confirmed);
    return true;
}
void stepPick(int who, int direction) { g_pick[who] = (g_pick[who] + direction + kReplaceCount) % kReplaceCount; }
void setPick(int who) {  // a direction that lands on the picked name; Off needs no question
    const int by = (g_pick[who] - g_replaceWith[who] + kReplaceCount) % kReplaceCount;
    if (!by) return say(g_pick[who] ? "This person is set already." : "The replacer is off already.");
    runRow(who ? "Character replacer: Lucia" : "Character replacer: Jason", by, g_pick[who] == 0);
}

// ---------------------------------------------------------------------------------------------------- body and undo
void setBody(int i, int step) {
    step = std::clamp(step, 0, 6);
    if (i < 0 || i >= kBodyRows || body(i) == step) return;
    body(i) = step;
    say(std::string(bodyName(i)) + ": " + stepText(i, step));
    sig(vhsignals::kMenu, std::string("character editor > ") + bodyName(i) + " = " + kBodySteps[step]);
}
// The Measurements tab: the controls of one body part, by themselves.
int g_part = 0;
int fineCount() { return static_cast<int>(std::count_if(std::begin(kBodyControls), std::end(kBodyControls), [](const BodyControl& c) { return c.group == g_part; })); }
int fineAt(int k) {  // the k-th control of the part (they stand together in the table)
    for (int i = 0; i < kBodyControlCount; ++i) if (kBodyControls[i].group == g_part) return std::min(i + std::max(k, 0), kBodyControlCount - 1);
    return 0;
}
void setFine(int k, int pct) {
    if (k < 0 || k >= fineCount()) return;
    if (g_who.borrowed) return say("The sliders work only on Jason or Lucia. You play someone else right now.");
    const int i = fineAt(k), before = g_bodyFine[i];
    bodyFineSet(i, pct);
    if (g_bodyFine[i] != before) say(std::string(kBodyControlName[i]) + ": " + (g_bodyFine[i] > 0 ? "+" : "") + std::to_string(g_bodyFine[i]) + " %");
}
void pickPart(int g) { g_part = std::clamp(g, 0, 5); }
void partBack() {
    for (int k = 0; k < fineCount(); ++k) bodyFineSet(fineAt(k), 0);
    say(std::string(kBodyGroups[g_part]) + ": the single values are back at 0.");
}
void setHeight(int pick) {
    if (!g_labsEnabled) return say("Lab feature: turn on SETTINGS > Labs first.");
    pick = std::clamp(pick, 0, vhheight::kSteps - 1);
    if (vhheight::g_pick == pick) return;
    vhheight::g_pick = pick;
    g_height.clear();
    vhheight::g_next = GetTickCount64() + 250;  // the next tick gives it: a dragged slider does not call for each step
    vhheight::g_again = 0;
    say(pick == vhheight::kOwn ? "Height: your own" : "Height: " + std::to_string(vhheight::percent(pick)) + " %");
}
void setHeightOwn() { vhheight::g_pick = vhheight::kOwn, vhheight::g_next = 0; }  // the next tick gives it back
void partsToZero() {
    for (int i = 2; i < kBodyRows; ++i) body(i) = kOwnStep;
    say("The six body parts are back at 0.");
}

// NUM 0 held: your own body for as long as the key is down. A short tap is "back", as everywhere.
struct Hold { bool on = false, shown = false; ULONGLONG since = 0; int keep[kBodyRows] = {}, fine[kBodyControlCount] = {}; } g_hold;
bool zeroDown() { return keyDownRaw(VK_NUMPAD0) || keyDownRaw(VK_INSERT); }
void endHold() {
    if (g_hold.shown) for (int i = 0; i < kBodyRows; ++i) body(i) = g_hold.keep[i];
    if (g_hold.shown) memcpy(g_bodyFine, g_hold.fine, sizeof(g_bodyFine)), g_bodyFineChanged = GetTickCount64();
    g_hold = {};
}
void showOwn() {
    for (int i = 0; i < kBodyRows; ++i) g_hold.keep[i] = body(i), body(i) = kOwnStep;
    memcpy(g_hold.fine, g_bodyFine, sizeof(g_bodyFine)), memset(g_bodyFine, 0, sizeof(g_bodyFine));  // not through bodyFineSet: nothing to keep
    g_bodyFineChanged = 0;  // and nothing is written meanwhile
    g_hold.shown = true;
}

// Everything back: the body at once, a borrowed body next, the clothes when you are Jason or Lucia again.
struct Undo { bool on = false; ULONGLONG since = 0; } g_undo;
void everythingBack() {
    endHold();
    const bool body = bodyChanges() > 0, other = otherChanges() > 0 || g_bodyPending != 0;
    bodyShapeReset();
    setHeightOwn();
    g_replaceWith[0] = g_replaceWith[1] = g_pick[0] = g_pick[1] = 0;  // Off first: else the replacement comes back after 5 s
    readOn();
    std::vector<dresser::Piece> now;
    bool off = false;  // own clothes taken off in the wardrobe
    if (readClothes(&now)) {
        const auto* const own = dresser::ownClothes(ENTITY::GET_ENTITY_MODEL(me()));
        off = own && now.size() < own->size();
    }
    const bool clothes = clothChanges() > 0 || !dresser::ours().empty() || off;
    if (transformed() || g_bodyPending) backToStoryCharacter(false);  // the first body may still be loading: it is called off
    g_undo.on = clothes;
    g_undo.since = GetTickCount64();
    logLine("VINCO: character editor: everything back to own");
    say(!body && !other && !clothes ? "Nothing is changed: this is your own look."
                                    : clothes ? "Back to your own look: the clothes load for a moment." : "Back to your own look.");
}
void tickUndo() {
    if (!g_undo.on) return;
    const ULONGLONG now = GetTickCount64();
    if (g_bodyPending || transformed() || dresser::busy()) {
        if (now - g_undo.since > 12000) {
            g_undo.on = false;
            say("Your clothes are not back yet: press EVERYTHING BACK TO OWN again.");
        }
        return;
    }
    g_undo.on = false;
    vhuni::ownLook();  // says itself what it does
}

// ---------------------------------------------------------------------------------------------------- saved looks
// Body and the clothes put on through the menu, six places, VINCO_Looks.ini beside the menu.
// OTHER: lines of the look in the file that this version does not read (a key of a later one, a value damaged by hand). They stay with it.
// WHO is empty for a look whose file names nobody: it is not made Lucia's by writing it back.
struct Look { bool used = false; std::string name, who; uint64_t model = 0; int body[kBodyRows] = {2, 2, 2, 2, 2, 2, 2, 2}, height = 100, fine[kBodyControlCount] = {}; std::vector<dresser::Ours> pieces; keptlines::Refused other; };
Look g_looks[kLooks];
KeptFile g_looksFile;
keptlines::Refused g_looksOther;  // lines of the file that belong to no look of ours: a place this version does not have, a line before the first look
void readLookBody(Look& l, std::string_view value) {  // percent numbers with commas: each becomes the nearest step of its row
    int k = 0;
    for (const std::string_view cell : textcore::cells(value, ',')) {
        if (k >= kBodyRows) break;
        int pct = 0;
        if (textcore::wholeNumber(textcore::trimView(cell), pct)) {
            int best = 0;
            for (int i = 1; i < static_cast<int>(std::size(kBodyStepPct)); ++i)
                if (std::abs(static_cast<long long>(kBodyStepPct[i]) - pct) < std::abs(static_cast<long long>(kBodyStepPct[best]) - pct)) best = i;
            l.body[k] = best;
        }
        ++k;
    }
}
bool readLookPiece(Look& l, std::string_view value) {  // item:pack:kit:kit:name, the name may hold more colons. False: no piece
    uint64_t number[4] = {};
    for (uint64_t& n : number) {
        const size_t colon = value.find(':');
        if (!textcore::hexNumber(value.substr(0, colon), n)) return false;
        value = colon == std::string_view::npos ? std::string_view() : value.substr(colon + 1);
    }
    if (!number[0] || number[0] > UINT32_MAX || number[1] > UINT32_MAX || l.pieces.size() >= 48) return false;
    const uint32_t item = static_cast<uint32_t>(number[0]);
    l.pieces.push_back({item, static_cast<uint32_t>(number[1]), {number[2], number[3]}, value.empty() ? wsHex(item) : std::string(value)});
    return true;
}
// What a line of a look says. False: nothing this version reads, so the line stays in the file as it is.
bool readLookLine(Look& l, std::string_view key, std::string_view value) {
    uint64_t hex = 0;
    int n = 0;
    if (key == "name") {
        std::string name = cleanTypedName(std::string(value));
        if (name.empty()) return false;
        l.name = std::move(name);
    } else if (key == "who") {
        l.who = cleanTypedName(std::string(value)).substr(0, 24);
    } else if (key == "model") {
        if (!textcore::hexNumber(value, hex)) return false;
        l.model = hex;
    } else if (key == "body") {
        readLookBody(l, value);
    } else if (key == "height") {
        if (!textcore::wholeNumber(value, n)) return false;
        l.height = std::clamp(n, vhheight::percent(0), vhheight::percent(vhheight::kSteps - 1));
    } else if (key == "single") {
        const size_t colon = value.find(':');
        if (colon == std::string_view::npos || !textcore::hexNumber(value.substr(0, colon), hex) || hex > UINT32_MAX || !textcore::wholeNumber(value.substr(colon + 1), n)) return false;
        const int at = bodyFineIndex(static_cast<uint32_t>(hex));
        if (at < 0 || at >= kBodyControlCount) return false;
        l.fine[at] = std::clamp(n, kFineLow, kFineHigh);
    } else if (key == "piece") {
        return readLookPiece(l, value);
    } else return false;
    return true;
}
void readLooks() {
    static bool done = false;
    if (done) return;
    textcore::Lines file = g_looksFile.read(menuFile(L"VINCO_Looks.ini"));
    done = !g_looksFile.unread();  // held by another program: the next time the editor opens looks again, as the weapon builds do
    if (!done) logLine("VINCO: VINCO_Looks.ini cannot be read just now: no saved looks, and the file is left alone until it was read");
    if (!done) return;
    g_looksOther.clear();
    Look* l = nullptr;  // the look the lines belong to, none after a number we do not have
    for (std::string_view line; file.next(line);) {
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.remove_suffix(1);
        if (line.empty()) continue;
        const keptlines::IniLine in = keptlines::iniLine(line, kLooks);
        if (in.kind == keptlines::IniLine::head) {
            l = &g_looks[in.number - 1];
            *l = Look{}, l->used = true, l->name = "Look " + std::to_string(in.number);
            continue;
        }
        if (in.kind == keptlines::IniLine::foreign) l = nullptr;
        if (!l) g_looksOther.note(line);  // a place this version does not have, with all its lines; a line before the first look
        else if (in.kind != keptlines::IniLine::pair || !readLookLine(*l, in.key, in.value)) l->other.note(line);
    }
}
bool writeLooks() {
    std::string text = "# VINCO looks of the character editor: body and the clothes put on through the menu. Keep this file on an update.\n"
                       "# body = percent of fat, muscle, chest, belly, hips, legs, arms, back. piece = item:pack:kit:kit:name.\n"
                       "# height = percent of your own. single = body control:percent.\n";
    g_looksOther.addTo(text);  // before the looks: a line that belonged to none must not fall into the last one
    char b[96];
    for (int i = 0; i < kLooks; ++i) {
        const Look& l = g_looks[i];
        if (!l.used) continue;
        snprintf(b, sizeof(b), "model=0x%016llX\nbody=", static_cast<unsigned long long>(l.model));
        text += "[" + std::to_string(i + 1) + "]\nname=" + l.name + "\n" + (l.who.empty() ? "" : "who=" + l.who + "\n") + b;
        for (int k = 0; k < kBodyRows; ++k) text += (k ? "," : "") + std::to_string(kBodyStepPct[std::clamp(l.body[k], 0, 6)]);
        text += "\n";
        if (l.height != 100) text += "height=" + std::to_string(l.height) + "\n";
        for (int k = 0; k < kBodyControlCount; ++k)
            if (l.fine[k]) snprintf(b, sizeof(b), "single=%08X:%d\n", kBodyControls[k].more, l.fine[k]), text += b;
        for (const auto& w : l.pieces) {
            snprintf(b, sizeof(b), "piece=%08X:%08X:%llX:%llX:", w.goods, w.variant, static_cast<unsigned long long>(w.model[0]), static_cast<unsigned long long>(w.model[1]));
            text += b + cleanTypedName(w.name) + "\n";
        }
        l.other.addTo(text);
    }
    return g_looksFile.write(menuFile(L"VINCO_Looks.ini"), text);
}
std::string lookText(const Look& l) {
    int n = 0, one = -1;
    for (int i = 0; i < kBodyRows; ++i) if (l.body[i] != kOwnStep) ++n, one = i;
    std::string s = n == 1 ? std::string(bodyName(one)) + ": " + kBodySteps[l.body[one]] : n ? std::to_string(n) + " body values" : "own body";
    const int single = static_cast<int>(std::count_if(std::begin(l.fine), std::end(l.fine), [](int f) { return f != 0; }));
    if (l.height != 100) s = n || single ? s + ", " + std::to_string(l.height) + " %" : "height " + std::to_string(l.height) + " %";
    if (single && !n) s = std::to_string(single) + " single values" + (l.height != 100 ? ", " + std::to_string(l.height) + " %" : "");
    if (!l.pieces.empty()) s += "  \xC2\xB7  " + std::to_string(l.pieces.size()) + (l.pieces.size() == 1 ? " piece" : " pieces");
    if (!l.who.empty() && !g_who.borrowed && l.who != g_who.name) s = l.who + "  \xC2\xB7  " + s;  // the other one's look: its clothes will not go on you
    return s;
}
void putOn(int i) {
    if (i < 0 || i >= kLooks) return;
    const Look l = g_looks[i];
    if (!l.used) return say("Place " + std::to_string(i + 1) + " is empty: SAVE AS A LOOK fills it.");
    if (g_who.borrowed || g_bodyPending) return say("You play someone else: go back to your character first.");
    for (int k = 0; k < kBodyRows; ++k) body(k) = std::clamp(l.body[k], 0, 6);
    for (int k = 0; k < kBodyControlCount; ++k) bodyFineSet(k, l.fine[k]);
    if (g_labsEnabled) setHeight((l.height - vhheight::kLowest) / vhheight::kStep);
    std::string clothes;
    if (!l.pieces.empty()) {
        const Ped p = me();
        if (!p.valid() || static_cast<uint64_t>(ENTITY::GET_ENTITY_MODEL(p)) != l.model) clothes = "its clothes belong to the other character";
        else if (dresser::busy()) clothes = "its clothes wait: the last piece is still loading, try again";
        else {
            const std::vector<dresser::Ours> before = dresser::ours();
            for (const auto& o : before)  // pieces of the menu that are not part of this look come off
                if (std::none_of(l.pieces.begin(), l.pieces.end(), [&](const dresser::Ours& w) { return w.goods == o.goods; })) dresser::takeOff(o.goods);
            if (dresser::wearPieces(l.pieces, true).outcome == vinco::Outcome::waiting)  // one after the other
                clothes = std::to_string(l.pieces.size()) + (l.pieces.size() == 1 ? " piece loading ..." : " pieces loading ...");
            else clothes = dresser::ready() ? "its clothes cannot go on right now, try again" : "its clothes need game build 1.0.2.1 (see the log)";
        }
    }
    say(clothes.empty() ? "The look is on." : "The look is on: " + clothes);
    logLine(("VINCO: character editor: look " + std::to_string(i + 1) + " on, " + std::to_string(l.pieces.size()) + " pieces").c_str());
}
void keepLook(int i, std::string name) {
    Look l;
    l.used = true;
    l.name = cleanTypedName(std::move(name));
    if (l.name.empty()) l.name = "Look " + std::to_string(i + 1);
    l.who = g_who.name;
    l.model = me().valid() ? static_cast<uint64_t>(ENTITY::GET_ENTITY_MODEL(me())) : 0;
    for (int k = 0; k < kBodyRows; ++k) l.body[k] = body(k);
    memcpy(l.fine, g_bodyFine, sizeof(l.fine));
    l.height = vhheight::percent(vhheight::g_pick);
    readOn();
    l.pieces = g_on;
    g_looks[i] = std::move(l);
    say(writeLooks() ? "The look is saved." : "VINCO_Looks.ini could not be written.");
}
void saveLook() {
    if (g_who.borrowed || g_bodyPending) return say("You play someone else: go back to your character first.");
    int slot = 0;
    while (slot < kLooks && g_looks[slot].used) ++slot;
    if (slot == kLooks) return say("All six places are in use: clear one with its x first.");
    // The menu's own name typing. It borrows a row for the text, here the row that opens this screen.
    startTextEdit(WANTED_P, "Open the character editor", [slot](std::string name) { g_naming = false; keepLook(slot, std::move(name)); },
                  [] { g_naming = false; say("Not saved."); });
    g_naming = g_textEdit.load();
    if (!g_naming) keepLook(slot, {});
}
void clearLook(int i) {
    if (i < 0 || i >= kLooks || !g_looks[i].used) return;
    if (g_clearAsk != i || GetTickCount64() - g_clearAt > 4000) {
        g_clearAsk = i, g_clearAt = GetTickCount64();
        return say("Click the x again to forget this look.");
    }
    g_clearAsk = -1;
    g_looks[i] = {};
    say(writeLooks() ? "The look is forgotten." : "VINCO_Looks.ini could not be written.");
}

// ---------------------------------------------------------------------------------------------------- research helpers (Lab, read only)
std::string g_height;  // the last answer
void readHeight() {
    if (!g_labsEnabled) return say("Lab feature: turn on SETTINGS > Labs first.");
    const Ped p = me();
    if (!p.valid()) return say("No character to read right now.");
    const float h = PED::_GET_PED_HEIGHT(p);  // the native's name is a guess of the native list: only a value a person can have is shown
    char b[96];
    snprintf(b, sizeof(b), "VINCO: character editor: 0x8DEE048BE2B6E330 (_GET_PED_HEIGHT) answers %.4f", h);
    logLine(b);
    snprintf(b, sizeof(b), "The game says %.2f m.", h);
    g_height = h > 0.5f && h < 3.f ? b : "no usable answer";
    say(g_height == b ? "The game answered. Not proven to be the height: compare Jason and Lucia." : "The game gave no usable answer (it is in the log).");
}
void logPerson() {  // the parts that are not clothes: head, hair, skin, body layers
    if (!g_labsEnabled) return say("Lab feature: turn on SETTINGS > Labs first.");
    const Ped p = me();
    const auto all = p.valid() ? dresser::worn(p) : std::nullopt;
    if (!all) return say("The parts of your character cannot be read on this game build.");
    int n = 0;
    for (const auto& x : *all) {
        if (x.cover) continue;
        logLine(("VINCO: character editor: person part, category " + wsHex(x.category) + " item " + wsHex(x.goods) + " pack " + wsHex(x.variant)).c_str());
        ++n;
    }
    say(std::to_string(n) + " parts written to the log. Nothing was changed.");
}

// ---------------------------------------------------------------------------------------------------- live camera
// The views are made from the body (studio_view.h): the middle of what is shown, above the character's own middle, and how many metres of
// it fit into the picture.
using studioview::Shot;
const Shot kWholeShot = studioview::shotOf(-0.05f, 2.20f);
const Shot kPartShot[6] = {
    studioview::shotOf(0.33f, 0.85f),         // chest
    studioview::shotOf(0.10f, 0.90f),         // belly and waist
    studioview::shotOf(-0.08f, 1.00f),        // hips and butt
    studioview::shotOf(-0.50f, 1.25f),        // legs
    studioview::shotOf(0.25f, 1.15f),         // arms and shoulders
    studioview::shotOf(0.38f, 1.00f, 180.f),  // back and neck, from behind
};
const Shot kHeadShot = studioview::shotOf(0.66f, 0.60f);
constexpr float kMid = 880.f;  // the middle of the open part, between the cards
int g_cam = -1;
bool g_camOn = false, g_camFailed = false;
Shot g_is = kWholeShot;                               // where the camera is now: it glides to where it should be
float g_turn = 0.f, g_lift = 0.f, g_zoom = 1.f;       // Free turn, by mouse or Q / E
bool g_held = false;                                  // the stage is dragged
float g_heldX = 0.f, g_heldY = 0.f;
ULONGLONG g_openedAt = 0;

// Why there is no camera of ours, nullptr when there can be one.
const char* camBlocked() {
    if (!g_labsEnabled) return "The game's own camera. With Labs on, a camera goes in front of your character.";
    if (g_camMode != CAM_OFF) return "The game's own camera: Freecam is on.";
    if (!g_who.there || !me().valid()) return "No character right now.";
    if (myVehicle().valid()) return "The game's own camera: get out of the vehicle to be looked at.";
    if (g_camFailed) return "The game gave no camera: its own picture stays.";
    return nullptr;
}
void camStop() {
    if (!g_camOn) return;
    releaseCam(g_cam);
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    STREAMING::CLEAR_FOCUS();
    g_camOn = false;
    logLine("VINCO: character editor: live camera off");
}
void camStart() {
    if (g_camOn) return;
    fovRelease();
    g_cam = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
    if (g_cam < 0) { g_camFailed = true; return; }
    g_is = kWholeShot;
    CAM::SET_CAM_ACTIVE(g_cam, TRUE);
    CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    g_camOn = true;
    logLine("VINCO: character editor: live camera on");
}
Shot wantedShot() {
    if (g_view == V_FOLLOW) {
        if (g_tab == T_BODY && g_row >= 2 && g_row < kBodyRows) return kPartShot[g_row - 2];
        if (g_tab == T_MEASURE && g_row >= 1 && g_row < 3 + fineCount()) return kPartShot[g_part];
        if (g_tab == T_LOOKS) return kHeadShot;
    }
    Shot s = kWholeShot;
    if (g_view == V_FREE) s.turn = g_turn, s.up += g_lift, s.dist *= g_zoom;
    return s;
}
float g_dt = 0.016f;  // seconds since the last tick
void camAim() {
    if (embedded() && g_wardrobeAim) return g_wardrobeAim(g_cam);
    const Ped p = me();
    const Shot to = wantedShot();
    studioview::glide(g_is, to, g_dt);
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    // In front of the character: the heading's forward direction is (-sin, cos). The open part is a little left of the
    // screen's middle, so camera and target move to the camera's right by that much: (-cos, -sin).
    const float yaw = (headingDeg(p) + g_is.turn) * 0.0174533f, sn = std::sin(yaw), cs = std::cos(yaw);
    const float side = (1.f - kMid / (vhui::kRefW / 2)) * std::tan(g_is.fov * 0.5f * 0.0174533f) * g_is.dist * vhui::kRefW / vhui::kRefH;
    const float x = c.x - cs * side, y = c.y - sn * side;
    CAM::SET_CAM_COORD(g_cam, vec(x - sn * g_is.dist, y + cs * g_is.dist, c.z + g_is.up), FALSE);
    CAM::POINT_CAM_AT_COORD(g_cam, vec(x, y, c.z + g_is.look));
    CAM::SET_CAM_FOV(g_cam, g_is.fov);
}
void setView(int v) {
    if (v == V_FREE && g_view != V_FREE) g_turn = g_lift = 0.f, g_zoom = 1.f;
    g_view = v;
}

// Every tick of the menu's loop, also while the screen is closed (an undo that still runs, a held key, the camera).
void tick() {
    if (g_open && !::g_open) close();
    if (g_open && vstudio::gameTakesOver()) close(), vstudio::tellTakenOver();
    if (g_hold.on && (!isOpen() || !zeroDown())) endHold();
    tickUndo();
    if (!isOpen()) return;
    const ULONGLONG now = GetTickCount64();
    static ULONGLONG nextWho = 0, nextRead = 0;
    static studioview::Steps steps;
    g_dt = steps.next();
    if (now >= nextWho) nextWho = now + 400, readWho();
    if (now >= nextRead) {
        nextRead = now + 1000;
        readOn();
        if (g_tab == T_BODY) readBody();
    }
    // 0.2 s after opening: the studio before this one has given its own camera back by then.
    if (g_live && now - g_openedAt > 200 && !camBlocked()) {
        camStart();
        if (g_camOn) camAim();
    } else camStop();
}

// ---------------------------------------------------------------------------------------------------- drawing
enum { H_CLOSE = 1, H_DRAWING, H_LIVE, H_OWN, H_BODYOWN, H_ZERO, H_SAVE, H_CLEAN, H_WARDROBE, H_TAKEOFF, H_CLOTHES, H_HEIGHT, H_PERSON, H_PARTZERO,
       H_VIEW = 20, H_TAB = 40, H_PUT = 50, H_CLEAR = 60, H_LESS = 70, H_MORE = 80, H_ACT = 90, H_UNDOHULK = 99, H_ROW = 100, H_PART = 150, H_PIECE = 200,
       H_PARTPICK = 300, H_STEP = 1000 };
constexpr float kBar = 64.f, kBottomY = 1012.f, kLeftX = 16.f, kLeftW = 340.f, kRightX = 1404.f, kRightW = 500.f, kTopY = 80.f;
constexpr float kPX = kRightX + 17.f, kPW = kRightW - 34.f;  // content of the right card
constexpr uint32_t kPink = 0xFF7DB8FF, kGlass = 0x0D0F16E6;
constexpr float kStageMid = kMid;
void hitC(const vhhub::Rect& r, int arg) { hitRect(r, HIT_STUDIO, kBase + arg); }
float wide(const std::string& s, float px, bool caps = false) { return vhui::textW(s, px, caps); }
struct Pt { float x, y; };
void poly(const std::vector<Pt>& p, uint32_t c) {
    float xy[64];
    const int n = static_cast<int>(std::min<size_t>(p.size(), 32));
    for (int i = 0; i < n; ++i) xy[i * 2] = vhhub::fx(p[static_cast<size_t>(i)].x), xy[i * 2 + 1] = vhhub::fy(p[static_cast<size_t>(i)].y);
    vinco::draw::polygon(xy, n, vhtheme::colour(c));
}
void oval(float cx, float cy, float rx, float ry, uint32_t c) {
    std::vector<Pt> p;
    for (int i = 0; i < 30; ++i) p.push_back({cx + rx * std::cos(i * 0.2094395f), cy + ry * std::sin(i * 0.2094395f)});
    poly(p, c);
}
void limb(float x1, float y1, float r1, float x2, float y2, float r2, uint32_t c) {  // two round ends and what is between them
    const float a = std::atan2(y2 - y1, x2 - x1);
    std::vector<Pt> p;
    for (int i = 0; i <= 10; ++i) p.push_back({x1 + r1 * std::cos(a + 1.5708f + i * 0.314159f), y1 + r1 * std::sin(a + 1.5708f + i * 0.314159f)});
    for (int i = 0; i <= 10; ++i) p.push_back({x2 + r2 * std::cos(a - 1.5708f + i * 0.314159f), y2 + r2 * std::sin(a - 1.5708f + i * 0.314159f)});
    poly(p, c);
}
// A card over the live picture: an opaque ground first, so nothing of the game shines through the texts.
void card(const vhhub::Rect& r) {
    vhhub::softR(r, vhui::kBack, 12);
    vhhub::softR(r, vhui::kCard, 12);
    vhhub::softFrame(r, vhui::kLine, 12);
}
float badge(float right, float cy, const std::string& s, uint32_t tone) {  // right-aligned; gives its width
    const float w = wide(s, 12.f, true) + 14.f;
    vhhub::softR({right - w, cy - 11, w, 22}, vhhub::alpha(tone, 0x2E), 5);
    vhhub::TC(s, right - w / 2, cy - 11, 22, 12.f, tone, 1);
    return w;
}
void number(float x, float y, int n, bool on) {
    vhhub::softR({x, y, 24, 24}, on ? vhui::kMint : vhui::kTrack, 12);
    vhhub::TC(std::to_string(n), x + 12, y, 24, 12.5f, on ? vhui::kInk : vhui::kSoft, 1);
}
void focus(const vhhub::Rect& r, int row) { if (g_row == row) vhhub::softRing(r, vhui::kMint, 6); }
void quiet(const vhhub::Rect& r, const std::string& s, int arg, bool usable = true, float px = 12.5f) {
    vhhub::softR(r, usable ? vhui::kTrack : vhui::kCardAlt, 6);
    vhhub::TC(s, r.x + r.w / 2, r.y, r.h, px, usable ? vhui::kText : vhui::kDimText, 1);
    if (usable) hitC(r, arg);
    else vhhub::softFrame(r, vhui::kLine, 6);
}
void risky(const vhhub::Rect& r, const std::string& s, int arg, bool usable) {  // red like in the menu's lists: it asks first
    if (!usable) return quiet(r, s, arg, false);
    vhui::button(r, s, vhui::kDanger, 12.5f);
    hitC(r, arg);
}
void undoButton(const vhhub::Rect& r, const std::string& s, int arg, float px = 14.f) {
    vhhub::softR(r, vhhub::alpha(kPink, 0x34), 8);
    vhhub::softFrame(r, vhhub::alpha(kPink, 0x90), 8);
    vhhub::TC(s, r.x + r.w / 2, r.y, r.h, px, kPink, 1);
    hitC(r, arg);
}
float note(float y, const std::string& s, uint32_t tone, int lines = 3) {  // a framed text; gives the y below it
    const auto text = vhhub::wrapTo(s, 12.5f, kPW - 24.f, static_cast<size_t>(lines));
    const float h = 18.f + static_cast<float>(text.size()) * 18.f;
    vhhub::softR({kPX, y, kPW, h}, vhhub::alpha(tone, 0x1C), 6);
    vhhub::softFrame({kPX, y, kPW, h}, vhhub::alpha(tone, 0x60), 6);
    for (size_t i = 0; i < text.size(); ++i) vhhub::T(text[i], kPX + 12, y + 8 + i * 18.f, 12.5f, tone);
    return y + h;
}
float lines(float x, float y, const std::string& s, size_t most, float px, uint32_t c) {
    for (const auto& l : vhhub::wrapTo(s, px, kPX + kPW - x, most)) vhhub::T(l, x, y, px, c), y += px * 1.42f;
    return y;
}

void drawTop() {
    using namespace vhhub;
    R(0, 0, vhui::kRefW, kBar, vhui::kTop);
    if (vhtheme::modern()) vhui::brandStripe(kBar);
    else for (int i = 0; i < 48; ++i) {  // the coloured line: pink, blue, mint
        const float t = static_cast<float>(i) / 47.f * 2.f, u = t < 1.f ? t : t - 1.f;
        const float a[3] = {t < 1.f ? 255.f : 111.f, t < 1.f ? 94.f : 168.f, t < 1.f ? 168.f : 255.f}, b[3] = {t < 1.f ? 111.f : 79.f, t < 1.f ? 168.f : 240.f, t < 1.f ? 255.f : 192.f};
        uint32_t c = 0;
        for (int k = 0; k < 3; ++k) c = (c << 8) | static_cast<uint32_t>(a[k] + (b[k] - a[k]) * u);
        R(i * 40.f, kBar - 2, 40, 2, (c << 8) | 0xFF);
    }
    softR({20, 14, 36, 36}, vhui::kTrack, 6);
    TC("\xE2\x80\xB9", 38, 14, 36, 20, vhui::kText, 1);
    hitC({20, 14, 36, 36}, H_CLOSE);
    if (const int logo = brandLogoTexture(); logo >= 0) vinco::draw::image(logo, {fx(70), fy(17), fx(52), fy(29.5f)});
    R(138, 18, 1, 28, vhui::kLine);
    TC("Character", 154, 0, kBar, 22, vhui::kText);
    TC(!g_who.there ? "no character right now" : g_who.borrowed ? g_who.name + "  \xC2\xB7  in a borrowed body" : g_who.name + "  \xC2\xB7  your own character",
       154 + wide("Character", 22) + 24, 0, kBar, 13.5f, vhui::kMuted);
    vstudio::studioTabs(4);  // menu.cpp gives their clicks to vstudio::click
    if (const int n = bodyChanges() + clothChanges() + otherChanges()) badge(1524, 32, std::to_string(n) + (n == 1 ? " CHANGE" : " CHANGES"), vhui::kMint);
    softR({1540, 14, 224, 36}, vhui::kCardAlt, 8);
    for (int i = 0; i < 2; ++i) {
        const Rect r{1543.f + i * 110.f, 17, 108, 30};
        const bool on = (g_live && !(embedded() && camBlocked())) == (i == 1);  // the wardrobe shows its pictures while there is no camera
        if (on) softR(r, alpha(vhui::kMint, 0x38), 6);
        TC(i ? "LIVE" : embedded() ? "PICTURES" : "DRAWING", r.x + r.w / 2, r.y, r.h, 12.5f, on ? vhui::kMint : vhui::kSoft, 1);
        hitC(r, i ? H_LIVE : H_DRAWING);
    }
    keycap(1786, 32, "ESC", vhui::kSoft, "closes");
}

// The figure of DRAWING. Its shape follows the sliders a little; the chosen part is mint. A click picks the part.
void drawFigure() {
    using namespace vhhub;
    const float cx = kStageMid;
    for (int i = 0; i < 10; ++i) oval(cx, 918, 330.f - i * 28.f, 60.f - i * 5.f, alpha(vhui::kMint, 0x05));
    auto pct = [](int i) { return static_cast<float>(kBodyStepPct[std::clamp(body(i), 0, 6)]) / 100.f; };
    const float whole = pct(0) * 0.12f + pct(1) * 0.08f;
    auto f = [&](int part) { return 1.f + whole + pct(part) * 0.16f; };
    const int chosen = g_tab == T_BODY && g_row < kBodyRows ? g_row : g_tab == T_MEASURE && g_row >= 1 && g_row < 3 + fineCount() ? g_part + 2 : -1;
    const uint32_t kGrey = 0x3B4B5AFF, kLit = 0x3FBF9CFF;
    auto tone = [&](int part) { return chosen == part || chosen == 0 || chosen == 1 ? kLit : kGrey; };
    const float c = f(2), b = f(3), h = f(4), l = f(5), a = f(6), n = f(7);
    oval(cx, 922, 150, 12, 0x05080CC0);
    for (int s = -1; s <= 1; s += 2) {
        const float side = static_cast<float>(s);
        limb(cx + side * 34, 622, 33 * l, cx + side * 33, 752, 23 * l, tone(5));
        limb(cx + side * 33, 756, 22 * l, cx + side * 31, 886, 13, tone(5));
        limb(cx + side * 32, 902, 11, cx + side * 42, 910, 10, 0x5A6B7BFF);
        limb(cx + side * (74 * c + 10), 324, 21 * a, cx + side * (92 * c + 14), 456, 16 * a, tone(6));
        limb(cx + side * (92 * c + 14), 460, 15 * a, cx + side * (100 * c + 16), 574, 10, tone(6));
        oval(cx + side * (101 * c + 16), 596, 12, 17, kGrey);
    }
    auto trunk = [&](std::vector<Pt> right, uint32_t col) {  // (half width, y) down one side, mirrored
        std::vector<Pt> p;
        for (const auto& q : right) p.push_back({cx + q.x, q.y});
        for (size_t i = right.size(); i-- > 0;) p.push_back({cx - right[i].x, right[i].y});
        poly(p, col);
    };
    limb(cx, 262, 18 * n, cx, 296, 21 * n, tone(7));
    trunk({{19 * n, 280}, {44, 292}, {64 * c, 300}, {64 * c, 306}}, tone(7));
    const float cb = (c + b) / 2, bh = (b + h) / 2;
    trunk({{64 * c, 304}, {78 * c, 318}, {80 * c, 344}, {74 * c, 386}, {64 * cb, 430}}, tone(2));
    trunk({{64 * cb, 433}, {60 * b, 470}, {60 * b, 490}, {63 * bh, 522}}, tone(3));
    trunk({{63 * bh, 525}, {70 * h, 566}, {69 * h, 606}, {64 * h, 630}, {10, 640}}, tone(4));
    oval(cx, 206, 38, 49, kGrey);
    const Rect zone[6] = {{cx - 70, 304, 140, 128}, {cx - 66, 433, 132, 90}, {cx - 72, 525, 144, 106}, {cx - 76, 640, 152, 280}, {0, 0, 0, 0}, {cx - 44, 256, 88, 46}};
    for (int i = 0; i < 6; ++i) if (zone[i].w > 0) hitC(zone[i], H_PART + 2 + i);
    hitC({cx - 150, 300, 72, 310}, H_PART + 6);
    hitC({cx + 78, 300, 72, 310}, H_PART + 6);
    if (chosen >= 0) {
        static const float kY[kBodyRows] = {470, 470, 366, 478, 578, 730, 420, 284}, kX[kBodyRows] = {66, 66, 82, 64, 74, 66, 116, 26};
        const float y = kY[chosen], x = cx + kX[chosen] + 14;
        R(x, y, cx + 178 - x, 1, vhui::kMint);
        const std::string value = stepText(chosen, body(chosen));
        const float w = std::max(wide(bodyName(chosen), 14), wide(value, 13)) + 28;
        softR({cx + 178, y - 27, w, 54}, vhui::kCardAlt, 8);
        T(bodyName(chosen), cx + 192, y - 20, 14, vhui::kText);
        T(value, cx + 192, y + 3, 13, vhui::kMint);
    }
}
void drawStage() {
    using namespace vhhub;
    if (!g_live) drawFigure();
    const std::string tag = g_live ? "LIVE  \xC2\xB7  YOUR CHARACTER" : "DRAWING  \xC2\xB7  PICK A PART";
    const float sx = kLeftX + kLeftW + 16, w = wide(tag, 12.5f, true) + 44;
    softR({sx, 84, w, 30}, kGlass, 15);
    softR({sx + 14, 95, 8, 8}, g_live ? 0xFF4F9EFF : vhui::kMuted, 4);
    TC(tag, sx + 30, 84, 30, 12.5f, vhui::kText);
    const char* why = g_live ? camBlocked() : "A drawing, not your character: it shows which part a slider changes.";
    if (why) {
        const auto text = wrapTo(why, 13, 420.f, 2);
        float most = 0;
        for (const auto& s : text) most = std::max(most, vhui::textW(s, 13));
        softR({sx, 122, most + 24, 14.f + text.size() * 19.f}, kGlass, 8);
        for (size_t i = 0; i < text.size(); ++i) T(text[i], sx + 12, 128 + i * 19.f, 13, vhui::kSoft);
    }
    if (g_live && !why) {
        static const char* const kView[3] = {"Whole body", "Follow the part", "Free turn"};
        float x = kRightX - 16;
        for (int i = 2; i >= 0; --i) {
            const float vw = wide(kView[i], 13) + 30;
            const Rect r{x - vw, 84, vw, 30};
            softR(r, g_view == i ? 0x14513FF0 : kGlass, 15);
            if (g_view == i) softFrame(r, alpha(vhui::kMint, 0xB0), 15);
            TC(kView[i], r.x + vw / 2, r.y, 30, 13, g_view == i ? vhui::kMint : vhui::kSoft, 1);
            hitC(r, H_VIEW + i);
            x -= vw + 8;
        }
        badge(x - 2, 99, "LAB", vhui::kAmber);
    }
}
void drawStatus() {
    using namespace vhhub;
    const std::string s = g_hold.shown ? "Your own body. Let go of NUM 0 and your changes are back." : g_status;
    if (s.empty() || (!g_hold.shown && g_statusAt && GetTickCount64() - g_statusAt > 9000)) return;
    const vhlang::Shown shown = vhui::cutTo(s, 14, kRightX - kLeftX - kLeftW - 40 - 36);
    const float w = vhui::textW(shown, 14) + 36;
    softR({kStageMid - w / 2, kBottomY - 50, w, 34}, g_hold.shown ? 0x14513FF5 : kGlass, 8);
    TC(shown, kStageMid, kBottomY - 50, 34, 14, g_hold.shown ? vhui::kMint : vhui::kText, 1);
}

void drawLeft() {
    using namespace vhhub;
    card({kLeftX, kTopY, kLeftW, kBottomY - kTopY - 16});
    const float x = kLeftX + 17, w = kLeftW - 34;
    softR({x, 96, 60, 60}, vhui::kCardAlt, 12);
    oval(x + 30, 117, 9, 10, g_who.borrowed ? vhui::kAmber : vhui::kMint);
    poly({{x + 13, 148}, {x + 15, 139}, {x + 21, 133}, {x + 30, 131}, {x + 39, 133}, {x + 45, 139}, {x + 47, 148}}, g_who.borrowed ? vhui::kAmber : vhui::kMint);
    T(vhui::cutTo(g_who.borrowed ? g_who.other : g_who.name, 19, w - 74), x + 74, 98, 19, vhui::kText);
    const std::string state = !g_who.there ? "NOT IN THE GAME YET" : g_who.borrowed ? "BORROWED BODY" : "YOUR OWN CHARACTER";
    badge(x + 74 + wide(state, 12, true) + 14, 142, state, !g_who.there ? vhui::kMuted : g_who.borrowed ? vhui::kAmber : vhui::kMint);
    vhui::kicker("Editor  (NUM 7/9)", x, 176);
    for (int t = 0; t < kTabs; ++t) {
        const Rect r{x, 196.f + t * 63.f, w, 57};
        const bool on = t == g_tab;
        softR(r, on ? vhui::kSelected : vhui::kCardAlt, 8);
        if (on) softFrame(r, vhui::kMint, 8);
        number(r.x + 12, r.y + 16, t + 1, on);
        std::string mark;
        uint32_t tone = vhui::kMint;
        const int n = t == T_WARDROBE ? clothChanges() : t == T_BODY ? bodyChanges() - measureChanges() : t == T_MEASURE ? measureChanges() : 0;
        if (t == T_WARDROBE && n) mark = std::to_string(n) + " ON";
        if ((t == T_BODY || t == T_MEASURE) && n) mark = std::to_string(n) + " CHANGED";
        if (t == T_LOOKS) mark = "FUTURE", tone = 0xC79BFFFF;
        if (t == T_OTHER && g_who.borrowed) mark = "BORROWED", tone = vhui::kAmber;
        else if (t == T_OTHER && (g_replaceWith[0] || g_replaceWith[1])) mark = "REPLACER ON", tone = vhui::kAmber;
        const float used = mark.empty() ? 0.f : badge(r.x + r.w - 10, r.y + 20, mark, tone);
        T(vhui::cutTo(kTabName[t], 16, w - 68 - used), r.x + 48, r.y + 8, 16, on ? vhui::kText : vhui::kSoft);
        T(vhui::cutTo(kTabHint[t], 12, r.w - 48 - 8), r.x + 48, r.y + 32, 12, vhui::kMuted);
        hitC(r, H_TAB + t);
    }
    vhui::kicker(embedded() ? "Saved looks" : "Saved looks  (KEYS 1-6)", x, 524);
    for (int i = 0; i < kLooks; ++i) {
        const Look& l = g_looks[i];
        const Rect r{x, 544.f + i * 53.f, w, 48};
        softR(r, i % 2 ? vhui::kCard : vhui::kCardAlt, 6);
        number(r.x + 10, r.y + 12, i + 1, false);
        if (!l.used) {
            TC("empty", r.x + 46, r.y, r.h, 14, vhui::kDimText);
            if (i == 0 || g_looks[i - 1].used) {
                const Rect b{r.x + w - 100, r.y + 9, 92, 30};
                softFrame(b, vhui::kDimText, 6);
                TC("SAVE THIS", b.x + b.w / 2, b.y, b.h, 12, vhui::kText, 1);
                hitC(b, H_SAVE);
            }
            continue;
        }
        const float textMost = r.w - 112 - 46 - 8;  // up to the x
        T(vhui::cutTo(l.name, 14.5f, textMost), r.x + 46, r.y + 6, 14.5f, vhui::kText);
        T(vhui::cutTo(lookText(l), 12, textMost), r.x + 46, r.y + 27, 12, vhui::kMuted);
        quiet({r.x + w - 84, r.y + 9, 76, 30}, "PUT ON", H_PUT + i, true, 12);
        const bool ask = g_clearAsk == i && GetTickCount64() - g_clearAt < 4000;
        const Rect c{r.x + w - 112, r.y + 12, 24, 24};
        softR(c, ask ? alpha(vhui::kRed, 0x50) : vhui::kTrack, 6);
        TC("x", c.x + 12, c.y - 1, 24, 13, ask ? vhui::kRed : vhui::kMuted, 1);
        hitC(c, H_CLEAR + i);
    }
    const Rect all{x, 882, w, 50};
    undoButton(all, "\xE2\x86\xB6  EVERYTHING BACK TO OWN", H_OWN);
    T("Body, clothes and character, in one step.", x, 946, 12.5f, vhui::kMuted);
}

// ---- the right card, one function per tab; each gives the y below its last line
void head(const char* mark, uint32_t tone) {
    number(kPX, kTopY + 16, g_tab + 1, true);
    vhhub::T(kTabName[g_tab], kPX + 36, kTopY + 14, 20, vhui::kText);
    if (mark) badge(kPX + kPW, kTopY + 28, mark, tone);
}
constexpr float kNameMost = 184.f - 12.f - 11.f - 4.f;  // a slider's name ends before the knob in its first place
void slider(float y, int i) {
    using namespace vhhub;
    const Rect r{kPX, y, kPW, 46};
    const bool on = g_row == i;
    softR(r, on ? vhui::kSelected : vhui::kCardAlt, 8);
    if (on) softFrame(r, vhui::kMint, 8);
    hitC(r, H_ROW + i);
    TC(vhui::cutTo(bodyName(i), 15, kNameMost), r.x + 12, y, 46, 15, on ? vhui::kText : vhui::kSoft);
    const float x0 = r.x + 184, x1 = x0 + 204, part = (x1 - x0) / 6, cy = y + 23;
    const int step = std::clamp(body(i), 0, 6);
    softR({x0, cy - 3, x1 - x0, 6}, vhui::kTrack, 3);
    if (step) softR({x0, cy - 3, part * step, 6}, vhui::kMint, 3);
    for (int k = 0; k < 7; ++k) R(x0 + part * k - (k == kOwnStep ? 1 : 0), k == kOwnStep ? cy - 9 : cy + 7, k == kOwnStep ? 2.f : 1.f, k == kOwnStep ? 18.f : 4.f,
                                  k == kOwnStep ? vhui::kSoft : vhui::kDimText);
    const float kx = x0 + part * step;
    softR({kx - 11, cy - 11, 22, 22}, alpha(vhui::kMint, 0x60), 11);
    softR({kx - 8, cy - 8, 16, 16}, vhui::kText, 8);
    TC(stepText(i, step), r.x + r.w - 12, y, 46, 14, step == kOwnStep ? vhui::kMuted : vhui::kText, 2);
    for (int k = 0; k < 7; ++k) hitC({x0 + part * k - part / 2, y + 4, part, 38}, H_STEP + i * 10 + k);
}
float drawBody() {
    using namespace vhhub;
    head("IN TESTING", vhui::kBlue);
    float y = kTopY + 60;
    vhui::kicker("Body shape", kPX, y + 8);
    quiet({kPX + kPW - 146, y, 146, 28}, "\xE2\x86\xB6 BACK TO OWN", H_BODYOWN);
    y += 36;
    slider(y, 0), slider(y + 51, 1);
    T("The long mark is your own value. BACK TO OWN resets all eight sliders.", kPX, y + 105, 12.5f, vhui::kMuted);
    y += 134;
    vhui::kicker("Body parts  (NUM 8/2)", kPX, y + 8);
    quiet({kPX + kPW - 146, y, 146, 28}, "\xE2\x86\xB6 ALL TO 0", H_ZERO);
    y += 36;
    for (int i = 2; i < kBodyRows; ++i) slider(y, i), y += 51;
    y += 10;
    vhui::kicker("Read from the game", kPX, y);
    if (g_sample) badge(kPX + kPW, y + 7, "SAMPLE", vhui::kAmber);
    y += 20;
    char b[96];
    if (g_read.ok) {
        softR({kPX, y, kPW, 60}, vhui::kCardAlt, 6);
        T("Whole body", kPX + 12, y + 7, 14, vhui::kSoft);
        snprintf(b, sizeof(b), "fat %.2f  \xC2\xB7  muscle %.2f", g_read.all[0], g_read.all[1]);
        T(b, kPX + kPW - 12, y + 8, 13, vhui::kMuted, 2);
        const int part = g_row >= 2 && g_row < kBodyRows ? g_row - 2 : 0;
        T(kBodyGroups[part], kPX + 12, y + 33, 14, vhui::kSoft);
        snprintf(b, sizeof(b), "fat %.2f  \xC2\xB7  muscle %.2f", g_read.part[part][0], g_read.part[part][1]);
        T(b, kPX + kPW - 12, y + 34, 13, vhui::kMuted, 2);
        y += 66;
        snprintf(b, sizeof(b), "Averages of %d body controls, read once a second.", g_read.n);
        T(b, kPX, y, 12.5f, vhui::kMuted);
        y += 20;
        if (!g_bodyLetGo.empty()) T("Some controls are set back by the game's own animation: they are left to it.", kPX, y, 12.5f, vhui::kAmber), y += 20;
    } else {
        y = note(y, g_who.borrowed ? "The sliders work only on Jason or Lucia. You play someone else right now." : bodyUsable()
                        ? "Nothing read yet. The sliders show what you set here."
                        : "The body cannot be read or changed on this game build. The sliders show what you set here.", vhui::kAmber) + 6;
    }
    y += 10;
    const Rect save{kPX, y, 306, 44}, clean{kPX + 316, y, kPW - 316, 44};
    vhui::button(save, "SAVE AS A LOOK", vhui::kPrimary, 14);
    hitC(save, H_SAVE);
    focus(save, kBodyRows);
    quiet(clean, "CLEAN PLAYER", H_CLEAN, true, 13);
    focus(clean, kBodyRows + 1);
    return y + 44;
}
std::vector<int> g_show;  // catalogue pieces for the card's pictures: one of each of six categories, for your character
int g_showFor = -1;
unsigned g_showMade = 0;  // the clothes list they were picked from (g_clothesMade)
void pickPictures() {
    const int want = g_who.male ? 1 : 0;
    if (!g_clothesLoaded) loadClothing();
    if (g_showFor == want && g_showMade == g_clothesMade) return;
    g_showFor = want, g_showMade = g_clothesMade;
    g_show.clear();
    const char* who = want ? "Jason" : "Lucia";
    for (const char* cat : {"Hats & caps", "T-shirts & tops", "Jackets", "Glasses", "Pants", "Shoes"})
        for (size_t i = 0; i < g_clothes.size(); ++i) {
            vhthumbs::TileRef tile;
            const auto& c = g_clothes[i];
            if (c.category != cat || !vhclothes::isFor(c.who, who) || !g_thumbIndex.Find("clothing", "native_hash32", clothHash(c.hash), tile)) continue;
            g_show.push_back(static_cast<int>(i));
            break;
        }
}
float drawWardrobe() {
    using namespace vhhub;
    head("IN TESTING", vhui::kBlue);
    pickPictures();
    g_thumbPages.BeginFrame();
    float y = kTopY + 58;
    const float tw = (kPW - 40) / 3, th = tw * 135.f / 240.f;
    softR({kPX, y, kPW, th * 2 + 116}, vhui::kCardAlt, 10);
    for (size_t i = 0; i < g_show.size() && i < 6; ++i) {
        const Rect r{kPX + 12 + (i % 3) * (tw + 8), y + 12 + (i / 3) * (th + 8), tw, th};
        softR(r, 0x0E1723FF, 6);
        drawAtlasTile("clothing", "native_hash32", clothHash(g_clothes[static_cast<size_t>(g_show[i])].hash), r);
    }
    y += th * 2 + 32;
    T(g_clothes.empty() ? clothesWhy() : std::to_string(g_clothes.size()) + " clothes in seven places, as pictures.", kPX + 14, y, 13.5f, vhui::kSoft);
    const Rect open{kPX + 12, y + 28, kPW - 24, 44};
    vhui::button(open, "OPEN THE WARDROBE", vhui::kPrimary, 14);
    hitC(open, H_WARDROBE);
    focus(open, 0);
    y += 104;
    vhui::kicker("What you wear", kPX, y);
    T(g_wears >= 0 ? std::to_string(g_wears) + " pieces of clothing are on, read from the game."
                   : g_who.borrowed ? "Not read while you play someone else." : "What you wear cannot be read on this game build.",
      kPX, y + 20, 13.5f, g_wears >= 0 ? vhui::kSoft : vhui::kAmber);
    y += 56;
    vhui::kicker("Put on through the menu", kPX, y);
    y += 20;
    if (g_on.empty() && !uniformOn()) y = lines(kPX, y, "Nothing. What you try on in the wardrobe is listed here and saved with a look.", 2, 13.5f, vhui::kMuted) + 6;
    if (uniformOn()) {
        softR({kPX, y, kPW, 40}, vhui::kCardAlt, 6);
        TC("A uniform look (ME > Look > Uniforms). A saved look does not keep it.", kPX + 12, y, 40, 13, vhui::kSoft);
        y += 46;
    }
    for (size_t i = 0; i < g_on.size(); ++i) {
        if (i == 5) { T("+" + std::to_string(g_on.size() - 5) + " more", kPX + 12, y + 2, 13, vhui::kMuted); y += 24; break; }
        const Rect r{kPX, y, kPW, 42};
        softR(r, vhui::kCardAlt, 6);
        softR({r.x + 6, r.y + 4, 60, 34}, 0x0E1723FF, 4);
        drawAtlasTile("clothing", "native_hash32", clothHash(g_on[i].goods), Rect{r.x + 6, r.y + 4, 60, 34});
        TC(vhui::cutTo(g_on[i].name, 14, r.w - 78 - 34 - 8), r.x + 78, r.y, r.h, 14, vhui::kText);
        const Rect x{r.x + r.w - 34, r.y + 8, 26, 26};
        softR(x, vhui::kTrack, 6);
        TC("x", x.x + 13, x.y - 1, 26, 13, vhui::kText, 1);
        hitC(x, H_PIECE + static_cast<int>(i));
        y += 47;
    }
    y += 8;
    const Rect off{kPX, y, kPW / 2 - 5, 42}, own{kPX + kPW / 2 + 5, y, kPW / 2 - 5, 42};
    quiet(off, "TAKE THESE OFF", H_TAKEOFF, true, 13);
    focus(off, 1);
    quiet(own, "\xE2\x86\xB6 BACK TO MY CLOTHES", H_CLOTHES, true, 13);
    focus(own, 2);
    return y + 42;
}
// The Measurements tab: height, then one body part's controls one by one. Row 0 the height, row 1 the part, then the
// controls, the last row puts the part back.
constexpr float kFineTop = kTopY + 60.f, kFineY = kFineTop + 226.f, kFineRow = 49.f, kFineX0 = kPX + 184.f, kFineW = 204.f;
void fineSlider(float y, int row, const std::string& name, float at, float own, const std::string& text, bool changed, bool usable) {
    using namespace vhhub;
    const Rect r{kPX, y, kPW, 44};
    const bool on = g_row == row;
    softR(r, on ? vhui::kSelected : vhui::kCardAlt, 8);
    if (on) softFrame(r, vhui::kMint, 8);
    hitC(r, H_ROW + row);
    TC(vhui::cutTo(name, 15, kNameMost), r.x + 12, y, 44, 15, !usable ? vhui::kDimText : on ? vhui::kText : vhui::kSoft);
    const float cy = y + 22;
    softR({kFineX0, cy - 3, kFineW, 6}, vhui::kTrack, 3);
    if (usable && at > 0.01f) softR({kFineX0, cy - 3, kFineW * at, 6}, vhui::kMint, 3);
    R(kFineX0 + kFineW * own - 1, cy - 9, 2.f, 18.f, vhui::kSoft);
    if (usable) {
        const float kx = kFineX0 + kFineW * at;
        softR({kx - 11, cy - 11, 22, 22}, alpha(vhui::kMint, 0x60), 11);
        softR({kx - 8, cy - 8, 16, 16}, vhui::kText, 8);
    }
    TC(text, r.x + r.w - 12, y, 44, 14, usable && changed ? vhui::kText : vhui::kMuted, 2);
}
float drawMeasure() {
    using namespace vhhub;
    head("IN TESTING", vhui::kBlue);
    float y = kFineTop;
    vhui::kicker("Height", kPX, y);
    y += 20;
    const float ownAt = static_cast<float>(vhheight::kOwn) / static_cast<float>(vhheight::kSteps - 1);
    const int pick = std::clamp(vhheight::g_pick, 0, vhheight::kSteps - 1);
    fineSlider(y, 0, "Height", static_cast<float>(pick) / static_cast<float>(vhheight::kSteps - 1), ownAt,
               !g_labsEnabled ? "LAB" : pick == vhheight::kOwn ? "Own" : std::to_string(vhheight::percent(pick)) + " %", pick != vhheight::kOwn, g_labsEnabled);
    y += 54;
    T(!g_labsEnabled ? std::string("The height is a Lab feature: turn on SETTINGS > Labs first.") : g_height.empty() ? std::string("80 to 130 %. Doors and seats fit the normal height.") : g_height,
      kPX, y, 12.5f, !g_labsEnabled ? vhui::kAmber : vhui::kMuted);
    if (g_labsEnabled) quiet({kPX + kPW - 96, y - 6, 96, 28}, "READ", H_HEIGHT);
    y += 38;
    vhui::kicker("One by one  (NUM 8/2)", kPX, y);
    y += 20;
    const Rect chips{kPX, y, kPW, 78};
    const float cw = (kPW - 12) / 3;
    for (int g = 0; g < 6; ++g) {
        const Rect c{kPX + (g % 3) * (cw + 6), y + (g / 3) * 40, cw, 34};
        int changed = 0;
        for (int i = 0; i < kBodyControlCount; ++i) changed += kBodyControls[i].group == g && g_bodyFine[i];
        softR(c, g == g_part ? alpha(vhui::kMint, 0x40) : vhui::kTrack, 6);
        TC(vhui::cutTo(kBodyGroups[g], 12.5f, c.w - (changed ? 28.f : 18.f)), c.x + 10, c.y, 34, 12.5f, g == g_part ? vhui::kText : vhui::kSoft);
        if (changed) softR({c.x + c.w - 14, c.y + 13, 8, 8}, vhui::kMint, 4);
        hitC(c, H_PARTPICK + g);
    }
    focus(chips, 1);
    y = kFineY;
    const int n = fineCount();
    for (int k = 0; k < n; ++k, y += kFineRow) {
        const int i = fineAt(k), v = g_bodyFine[i];
        fineSlider(y, 2 + k, kBodyControlName[i], static_cast<float>(v - kFineLow) / static_cast<float>(kFineHigh - kFineLow),
                   static_cast<float>(-kFineLow) / static_cast<float>(kFineHigh - kFineLow), v ? (v > 0 ? "+" : "") + std::to_string(v) + " %" : "0", v != 0, !g_who.borrowed);
    }
    y += 4;
    T(g_who.borrowed ? "Only on Jason or Lucia. You play someone else right now." : "On top of the sliders of the Body tab.", kPX, y, 12.5f, g_who.borrowed ? vhui::kAmber : vhui::kMuted);
    y += 26;
    const Rect back{kPX, y, kPW / 2 - 5, 42}, save{kPX + kPW / 2 + 5, y, kPW / 2 - 5, 42};
    quiet(back, "\xE2\x86\xB6 THIS PART TO 0", H_PARTZERO, true, 13);
    focus(back, 2 + n);
    vhui::button(save, "SAVE AS A LOOK", vhui::kPrimary, 13);
    hitC(save, H_SAVE);
    focus(save, 3 + n);
    return y + 42;
}
float drawFuture() {
    using namespace vhhub;
    head("FUTURE  \xC2\xB7  NEEDS RESEARCH", 0xC79BFFFF);
    float y = kTopY + 60;
    static const char* const kWhat[3][2] = {{"Face", "Planned: another face for Jason or Lucia"}, {"Hair", "Planned: cut, beard and colour"}, {"Skin", "Planned: tone and tattoos"}};
    for (const auto& w : kWhat) {
        softR({kPX, y, kPW, 58}, vhui::kCardAlt, 8);
        T(w[0], kPX + 14, y + 9, 16, vhui::kMuted);
        T(w[1], kPX + 14, y + 33, 12.5f, vhui::kDimText);
        TC("nothing to set yet", kPX + kPW - 14, y, 58, 13, vhui::kDimText, 2);
        y += 64;
    }
    y = note(y + 8, "No safe way to change these is known on this game build, so there is nothing to press here. The wardrobe and the uniforms "
                    "leave your face, hair and skin alone.", vhui::kBlue, 4) + 20;
    vhui::kicker("Help the research", kPX, y);
    y += 20;
    const Rect r{kPX, y, kPW, 58};
    softR(r, vhui::kCardAlt, 8);
    focus(r, 0);
    badge(kPX + 14 + wide("Parts of your character", 15) + 60, y + 19, "LAB", vhui::kAmber);
    T("Parts of your character", kPX + 14, y + 9, 15, vhui::kSoft);
    T("Writes which head, hair and skin the game has on you.", kPX + 14, y + 33, 12.5f, vhui::kMuted);
    quiet({kPX + kPW - 108, y + 13, 96, 32}, "TO THE LOG", H_PERSON, g_labsEnabled);
    return y + 58;
}
float otherRow(float y, int row, const std::string& label, const std::string& sub, bool lab, float h = 46, bool mark = true) {
    using namespace vhhub;
    const Rect r{kPX, y, kPW, h};
    const bool on = g_row == row;
    softR(r, on ? vhui::kSelected : vhui::kCardAlt, 8);
    if (on) softFrame(r, vhui::kMint, 8);
    hitC(r, H_ROW + row);
    const uint32_t tone = lab && !g_labsEnabled ? vhui::kDimText : on ? vhui::kText : vhui::kSoft;
    if (sub.empty()) TC(label, kPX + 14, y, h, 14.5f, tone);
    else T(label, kPX + 14, y + 8, 14.5f, tone), T(sub, kPX + 14, y + h - 23, 12, vhui::kMuted);
    if (lab && mark) badge(kPX + 14 + wide(label, 14.5f) + 52, sub.empty() ? y + h / 2 : y + 18, "LAB", vhui::kAmber);
    return y + h + 5;
}
float drawOther() {
    using namespace vhhub;
    head("IN TESTING", vhui::kBlue);
    float y = kTopY + 60;
    vhui::kicker("Borrow someone", kPX, y);
    y += 20;
    const auto known = aimedPerson(true);  // the same question as the row's, so that both mean the same person
    float at = y;
    y = otherRow(y, O_BECOME, "Become the person you aim at",
                 known ? "Aimed at " + std::to_string(known.age / 1000) + " s ago: ready" : "Aim at someone, then open the menu: 30 s to press it", false, 54);
    risky({kPX + kPW - 116, at + 11, 104, 32}, "BECOME ...", H_ACT + O_BECOME, true);
    const struct { int row; const char* label; bool on, lab; } sw[3] = {{O_PHONE, "Block the phone while borrowed", g_phoneGuard, false},
                                                                        {O_RETURN, "Return on arrest or death", g_bodyAutoReturn, false},
                                                                        {O_FLAGS, "Use the game's own switch flags", g_bodyGameFlags, true}};
    for (const auto& s : sw) {
        at = y;
        y = otherRow(y, s.row, s.label, {}, s.lab, 42);
        switchGraphic(kPX + kPW - 12, at + 21, s.on, !s.lab || g_labsEnabled);
        hitC({kPX + kPW - 72, at, 72, 42}, H_ACT + s.row);
    }
    y += 12;
    vhui::kicker("Character replacer", kPX, y);
    badge(kPX + kPW, y + 6, "LAB", vhui::kAmber);
    y += 20;
    for (int w = 0; w < 2; ++w) {
        at = y;
        const bool set = g_replaceWith[w] != 0;
        y = otherRow(y, O_JASON + w, w ? "Lucia plays as" : "Jason plays as", set ? std::string("now: ") + kReplaceModels[std::clamp(g_replaceWith[w], 0, kReplaceCount - 1)].label : w ? "now: herself" : "now: himself", true, 54, false);
        const bool usable = g_labsEnabled;
        const float bx = kPX + kPW - 290;
        quiet({bx, at + 11, 30, 32}, "\xE2\x80\xB9", H_LESS + w, usable, 16);
        TC(vhui::cutTo(kReplaceModels[g_pick[w]].label, 13.5f, 148), bx + 108, at, 54, 13.5f, usable ? vhui::kText : vhui::kDimText, 1);
        quiet({bx + 186, at + 11, 30, 32}, "\xE2\x80\xBA", H_MORE + w, usable, 16);
        const Rect b{kPX + kPW - 66, at + 11, 54, 32};
        if (g_pick[w]) risky(b, "SET ...", H_ACT + O_JASON + w, usable && g_pick[w] != g_replaceWith[w]);
        else quiet(b, "SET", H_ACT + O_JASON + w, usable && g_replaceWith[w] != 0);
    }
    y += 12;
    vhui::kicker("Transform", kPX, y);
    y += 20;
    at = y;
    y = otherRow(y, O_HULK, "Hulk form", "Kyle's monster, with his own moves", true, 54);
    risky({kPX + kPW - 212, at + 11, 126, 32}, "TRANSFORM ...", H_ACT + O_HULK, g_labsEnabled);
    quiet({kPX + kPW - 78, at + 11, 66, 32}, "UNDO", H_UNDOHULK, g_who.borrowed);
    y += 12;
    const Rect back{kPX, y, kPW, 46};
    undoButton(back, "\xE2\x86\xB6  BACK TO MY CHARACTER", H_ACT + O_BACK);
    focus(back, O_BACK);
    y = lines(kPX, y + 54, "Ends a borrowed body or a transformation. A replacer that is set comes back after 5 s.", 2, 12, vhui::kMuted);
    y = note(y + 8, "Missions, the save and the phone expect Jason or Lucia: go back before you save or start a mission, and never open the phone.", vhui::kAmber);
    return y;
}

void drawFooter() {
    using namespace vhhub;
    R(0, kBottomY, vhui::kRefW, vhui::kRefH - kBottomY, vhui::kTop);
    R(0, kBottomY, vhui::kRefW, 1, vhui::kLine);
    const float cy = kBottomY + (vhui::kRefH - kBottomY) / 2;
    float x = 24;
    auto key = [&](const char* k, const char* what) {
        keycap(x, cy, k, vhui::kSoft, what);
        x += keycapWidth(k, what) + 24.f;
    };
    key("NUM 7/9", "Tab");
    if (embedded()) {
        if (g_wardrobeHints) for (const auto& h : g_wardrobeHints()) key(h.first.c_str(), h.second.c_str());
        return key("ESC", "Back"), key("F4", "Close the menu"), (void)0;
    }
    key("NUM 8/2", "Row");
    if (g_tab == T_BODY || g_tab == T_MEASURE) key("NUM 4/6", "Less / more"), key("NUM 5", "Row back to own");
    else if (g_tab == T_OTHER) key("NUM 4/6", "Pick"), key("NUM 5", "Do it");
    else key("NUM 5", "Do it");
    if (g_live && g_camOn) key("NUM +", "View"), key("MOUSE / Q / E", "Turn");
    if (g_tab == T_BODY || g_tab == T_MEASURE) key("NUM 0", "Hold: own body");
    key("1-6", "Put on a look");
    key("ESC", "Back");
    key("F4", "Close the menu");
}
void drawNaming() {
    using namespace vhhub;
    R(0, 0, vhui::kRefW, vhui::kRefH, 0x05080CB0);
    hitRect({0, 0, vhui::kRefW, vhui::kRefH}, HIT_STUDIO, kBase);
    const Rect r{660, 400, 600, 214};
    card(r);
    T("Name this look", r.x + 28, r.y + 24, 20, vhui::kText);
    T("Body and the clothes put on through the menu are kept together.", r.x + 28, r.y + 56, 13, vhui::kMuted);
    std::string typed = textEditShown();  // "Name: ..._"
    if (typed.rfind("Name: ", 0) == 0) typed.erase(0, 6);
    softR({r.x + 28, r.y + 88, r.w - 56, 48}, vhui::kCardAlt, 8);
    softFrame({r.x + 28, r.y + 88, r.w - 56, 48}, vhui::kMint, 8);
    TC(vhlang::Shown{typed.empty() ? "_" : typed}, r.x + 44, r.y + 88, 48, 17, vhui::kText);
    const float cy = r.y + 174;
    keycap(r.x + 28, cy, "ENTER", vhui::kSoft, "Save");
    keycap(r.x + 170, cy, "ESC", vhui::kSoft, "Cancel");
}
void draw() {
    using namespace vhhub;
    if (g_live) vinco::draw::fill({0.f, 0.f, 1.f, 1.f}, 0x00000006);  // the middle stays open; a trace of alpha keeps the mouse on the menu
    else vhui::ground();
    hitRect({0, 0, vhui::kRefW, vhui::kRefH}, HIT_STUDIO, kBase);  // nothing under this screen takes a click
    if (embedded()) {
        const Rect e{kLeftX + kLeftW + 16, kTopY, vhui::kRefW - kLeftX * 2 - kLeftW - 16, kBottomY - kTopY - 16};
        const bool live = g_live && g_wardrobeLive && !camBlocked();
        if (g_wardrobeLive) g_wardrobeLive(live);
        if (!live) R(0, kBar, vhui::kRefW, kBottomY - kBar, vhui::kBack);
        else if (g_wardrobeHole) {  // the game only in the wardrobe's middle: the ground is painted round it
            const Rect h = g_wardrobeHole(e.x, e.y, e.w, e.h);
            R(0, kBar, h.x, kBottomY - kBar, vhui::kBack);
            R(h.x + h.w, kBar, vhui::kRefW - h.x - h.w, kBottomY - kBar, vhui::kBack);
            R(h.x, kBar, h.w, h.y - kBar, vhui::kBack);
            R(h.x, h.y + h.h, h.w, kBottomY - h.y - h.h, vhui::kBack);
        }
        g_wardrobeEmbed(e.x, e.y, e.w, e.h);
    } else {
        drawStage();
        card({kRightX, kTopY, kRightW, std::min(g_panelH[g_tab], kBottomY - kTopY - 8)});
        const float end = g_tab == T_WARDROBE ? drawWardrobe() : g_tab == T_BODY ? drawBody() : g_tab == T_MEASURE ? drawMeasure() : g_tab == T_LOOKS ? drawFuture() : drawOther();
        g_panelH[g_tab] = end - kTopY + 16;
        drawStatus();
    }
    drawLeft();
    if (g_row == kOther + 100) softRing({kLeftX + 17, 882, kLeftW - 34, 50}, vhui::kMint, 8);
    drawTop();
    drawFooter();
    if (g_naming) drawNaming();
}

// ---------------------------------------------------------------------------------------------------- input
constexpr int kRowAll = kOther + 100;  // EVERYTHING BACK TO OWN: after the last row of every tab
int rowsOf(int tab) { return tab == T_BODY ? kBodyRows + 2 : tab == T_WARDROBE ? 3 : tab == T_MEASURE ? 4 + fineCount() : tab == T_LOOKS ? 1 : kOther; }
void setTab(int t) {
    g_tab = (t + kTabs) % kTabs;
    g_row = 0;
    if (g_tab == T_BODY) readBody();
}
void moveRow(int by) {
    const int n = rowsOf(g_tab) + 1;
    int at = g_row == kRowAll ? n - 1 : g_row;
    at = ((at + by) % n + n) % n;
    g_row = at == n - 1 ? kRowAll : at;
}
void openWardrobe() {
    close();
    vstudio::openWardrobe();
}
void doOther(int row) {
    g_row = row;
    switch (row) {
        case O_BECOME: runRow("Become the person you aim at"); return;
        case O_PHONE: runRow("Block the phone while borrowed"); return;
        case O_RETURN: runRow("Return on arrest or death"); return;
        case O_FLAGS: runRow("Use the game's own switch flags"); return;
        case O_JASON: case O_LUCIA: setPick(row - O_JASON); return;
        case O_HULK: runRow("Hulk form (Kyle's monster)"); return;
        case O_BACK: runRow("Back to my character"); return;
        default: return;
    }
}
void select() {  // NUM 5
    if (g_row == kRowAll) return everythingBack();
    switch (g_tab) {
        case T_WARDROBE:
            if (g_row == 0) return openWardrobe();
            runRow(g_row == 1 ? "Take off the pieces put on here" : "Back to your own look", 0, false, WANTED_P);
            return;
        case T_BODY:
            if (g_row < kBodyRows) return setBody(g_row, kOwnStep);
            if (g_row == kBodyRows) return saveLook();
            runRow("Clean player (blood, dirt, wet, sweat)");
            return;
        case T_MEASURE:
            if (g_row == 0) return setHeight(vhheight::kOwn);
            if (g_row == 1) return pickPart((g_part + 1) % 6);
            if (g_row < 2 + fineCount()) return setFine(g_row - 2, 0);
            return g_row == 2 + fineCount() ? partBack() : saveLook();
        case T_LOOKS: return logPerson();
        default: return doOther(g_row);
    }
}
void open(int tab) {
    if (!::g_open) return;
    if (miniShown()) setPanelStyle(0);  // the editor needs the whole screen
    g_hubOpen = false;
    g_searchActive = false;
    g_open = true;
    g_openedAt = GetTickCount64();
    g_camFailed = false;
    g_height.clear();
    g_showFor = -1;
    g_pick[0] = std::clamp(g_replaceWith[0], 0, kReplaceCount - 1), g_pick[1] = std::clamp(g_replaceWith[1], 0, kReplaceCount - 1);
    g_sample = GetEnvironmentVariableW(L"VINCO_STUDIO_SAMPLE", nullptr, 0) != 0;  // page renderer only
    say("Pick a tab on the left. Changes show on the character at once.");
    readLooks();
    readWho();
    noteOwnClothes();
    readOn();
    setTab(std::clamp(tab, 0, kTabs - 1));
    sig(vhsignals::kMenu, "character editor");
}
void close() {
    endHold();
    camStop();  // here, not in the next tick: the next screen may start a camera of its own
    if (g_naming) g_textEdit = false, g_naming = false;
    g_held = false;
    g_open = false;
}
void takePiece(int i) {
    if (i < 0 || static_cast<size_t>(i) >= g_on.size() || g_who.borrowed) return;
    if (!dresser::takeOff(g_on[static_cast<size_t>(i)].goods).ok()) return say(dresser::busy() ? "Still busy with the last piece: a moment." : "The piece could not be taken off right now.");
    say("Taken off.");
    readOn();
}
void click(int arg) {
    if (g_naming || g_hold.on || arg <= 0) return;
    if (arg >= H_STEP) { g_row = std::clamp((arg - H_STEP) / 10, 0, kBodyRows - 1); return setBody(g_row, (arg - H_STEP) % 10); }
    if (arg >= H_PARTPICK) { g_row = 1; return pickPart(arg - H_PARTPICK); }
    if (arg >= H_PIECE) return takePiece(arg - H_PIECE);
    if (arg >= H_PART) {  // a part of the drawing
        if (g_tab != T_BODY) setTab(T_BODY);
        g_row = std::clamp(arg - H_PART, 0, kBodyRows - 1);
        return;
    }
    if (arg >= H_ROW) {
        g_row = std::clamp(arg - H_ROW, 0, rowsOf(g_tab) - 1);
        return;
    }
    if (arg == H_UNDOHULK) { g_row = O_HULK; runRow("Hulk form: undo"); return; }
    if (arg >= H_ACT) return doOther(arg - H_ACT);
    if (arg >= H_MORE) { g_row = O_JASON + arg - H_MORE; return stepPick(arg - H_MORE, 1); }
    if (arg >= H_LESS) { g_row = O_JASON + arg - H_LESS; return stepPick(arg - H_LESS, -1); }
    if (arg >= H_CLEAR) return clearLook(arg - H_CLEAR);
    if (arg >= H_PUT) return putOn(arg - H_PUT);
    if (arg >= H_TAB) return setTab(arg - H_TAB);
    if (arg >= H_VIEW) return setView(arg - H_VIEW);
    switch (arg) {
        case H_CLOSE: return close();
        case H_DRAWING: g_live = false; return;
        case H_LIVE:
            g_live = true;
            g_camFailed = false;
            if (const char* why = embedded() ? camBlocked() : nullptr) notify(why);
            return;
        case H_OWN: return everythingBack();
        case H_BODYOWN: runRow("Body shape: back to own"); return say("Your own body is back.");
        case H_ZERO: return partsToZero();
        case H_SAVE: return saveLook();
        case H_CLEAN: runRow("Clean player (blood, dirt, wet, sweat)"); return;
        case H_WARDROBE: return openWardrobe();
        case H_TAKEOFF: runRow("Take off the pieces put on here", 0, false, WANTED_P); return;
        case H_CLOTHES: runRow("Back to your own look", 0, false, WANTED_P); return;
        case H_HEIGHT: return readHeight();
        case H_PERSON: return logPerson();
        case H_PARTZERO: return partBack();
        default: return;
    }
}
// The mouse on the open middle turns the camera, the wheel moves it; over a slider the button drags it.
int g_dragRow = -1;
bool g_mouseWas = false;
void mouse(int wheel) {
    float mx = 0.f, my = 0.f;
    const bool down = keyDownRaw(VK_LBUTTON), pressed = down && !g_mouseWas;
    g_mouseWas = down;
    if (!down) g_held = false, g_dragRow = -1;
    if (!overlayMousePosition(&mx, &my)) { g_held = false; return; }
    mx *= vhui::kRefW, my *= vhui::kRefH;
    if (pressed && g_tab == T_BODY)
        for (int i = 0; i < kBodyRows; ++i) {
            const float y = kTopY + 96.f + (i < 2 ? i * 51.f : 170.f + (i - 2) * 51.f);
            if (mx >= kPX + 172 && mx <= kPX + 400 && my >= y && my <= y + 46) g_dragRow = i, g_row = i;
        }
    if (pressed && g_tab == T_MEASURE && mx >= kFineX0 - 12 && mx <= kFineX0 + kFineW + 12)
        for (int k = -1; k < fineCount(); ++k) {
            const float y = k < 0 ? kFineTop + 20.f : kFineY + kFineRow * static_cast<float>(k);
            if (my >= y && my <= y + 44) g_dragRow = k < 0 ? 0 : k + 2, g_row = g_dragRow;
        }
    if (g_dragRow >= 0 && g_tab == T_MEASURE) {
        const float at = std::clamp((mx - kFineX0) / kFineW, 0.f, 1.f);
        if (g_dragRow == 0) return setHeight(static_cast<int>(std::lround(at * static_cast<float>(vhheight::kSteps - 1))));
        return setFine(g_dragRow - 2, kFineLow + kFineStep * static_cast<int>(std::lround(at * static_cast<float>((kFineHigh - kFineLow) / kFineStep))));
    }
    if (g_dragRow >= 0) return setBody(g_dragRow, static_cast<int>(std::lround((mx - kPX - 184.f) / 34.f)));
    const bool stage = g_live && g_camOn && mx > kLeftX + kLeftW + 10 && mx < kRightX - 10 && my > 124 && my < kBottomY - 56;
    if (pressed && stage) g_held = true, g_heldX = mx, g_heldY = my;
    if (g_held && (mx != g_heldX || my != g_heldY)) {
        setView(V_FREE);
        g_turn = std::fmod(g_turn + (mx - g_heldX) * 0.45f, 360.f);
        g_lift = std::clamp(g_lift + (my - g_heldY) * 0.004f, -0.8f, 1.4f);
        g_heldX = mx, g_heldY = my;
    }
    if (wheel && stage) setView(V_FREE), g_zoom = std::clamp(g_zoom * (wheel > 0 ? 0.90f : 1.11f), 0.40f, 2.2f);
    else if (wheel && mx > kRightX) moveRow(wheel > 0 ? -1 : 1);
}
void input() {
    if (g_naming) {  // the keyboard types the name (platform_pages.inc); nothing else moves
        for (int k = actNone; k < actCount; ++k) if (k != actMenu) take(static_cast<Act>(k));
        overlayTakeMouseWheel();
        if (!g_textEdit) g_naming = false;
        return;
    }
    if (!g_hold.on && (g_tab == T_BODY || g_tab == T_MEASURE) && zeroDown() && take(actBack)) g_hold.on = true, g_hold.since = GetTickCount64();
    if (g_hold.on) {
        for (int k = actNone; k < actCount; ++k) if (k != actMenu) take(static_cast<Act>(k));
        if (zeroDown()) {
            if (!g_hold.shown && GetTickCount64() - g_hold.since >= 300) showOwn();
            return;
        }
        const bool tap = !g_hold.shown;
        endHold();
        if (tap) InterlockedExchange(&g_pressed[actBack], 1);  // a tap is "back": handleInput takes it next
        return;
    }
    if (embedded() && g_wardrobeInput) g_wardrobeInput();
    if (take(actLauncher)) g_live = !g_live, g_camFailed = false;
    if (take(actPageAfter)) return setTab(g_tab + 1);
    if (take(actPageBefore)) return setTab(g_tab - 1);
    if (embedded()) {  // the rest is the wardrobe's; what it left is not for the lists behind
        for (Act k : {actUp, actDown, actLeft, actRight, actChoose, actNextPart, actGroupAfter, actGroupBefore, actSearch, actPin, actRowKey}) take(k);
        overlayTakeMouseWheel();
        return;
    }
    const bool view = take(actNextPart) | take(actPin);
    for (Act k : {actGroupAfter, actGroupBefore, actSearch, actRowKey}) take(k);
    mouse(overlayTakeMouseWheel());
    if (const int by = (take(actDown) ? 1 : 0) - (take(actUp) ? 1 : 0)) moveRow(by);
    if (const int by = (take(actRight) ? 1 : 0) - (take(actLeft) ? 1 : 0)) {
        if (g_tab == T_BODY && g_row < kBodyRows) setBody(g_row, body(g_row) + by);
        else if (g_tab == T_MEASURE && g_row == 0) setHeight(vhheight::g_pick + by);
        else if (g_tab == T_MEASURE && g_row == 1) pickPart((g_part + by + 6) % 6);
        else if (g_tab == T_MEASURE && g_row < 2 + fineCount()) setFine(g_row - 2, g_bodyFine[fineAt(g_row - 2)] + by * kFineStep);
        else if (g_tab == T_OTHER && (g_row == O_JASON || g_row == O_LUCIA) && g_labsEnabled) stepPick(g_row - O_JASON, by);
    }
    if (view && g_live && g_camOn) setView((g_view + 1) % 3);
    if (take(actChoose)) return select();
    static bool was[kLooks] = {};
    for (int i = 0; i < kLooks; ++i) {  // the number row, not the numpad: read raw, they are no menu keys
        const bool is = keyDownRaw('1' + i);
        if (is && !was[i]) putOn(i);
        was[i] = is;
    }
    if (g_live && g_camOn) {
        const float turn = (keyDownRaw('E') ? 1.f : 0.f) - (keyDownRaw('Q') ? 1.f : 0.f);
        if (turn != 0.f) setView(V_FREE), g_turn = std::fmod(g_turn + turn * 130.f * g_dt, 360.f);
        if (keyDownRaw('Z')) setView(V_FREE), g_zoom = std::max(g_zoom * (1.f - 1.5f * g_dt), 0.40f);
        if (keyDownRaw('X')) setView(V_FREE), g_zoom = std::min(g_zoom * (1.f + 1.5f * g_dt), 2.2f);
    }
}
}  // namespace cstudio

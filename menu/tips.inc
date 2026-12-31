// What used to appear in the game's old boxes, in our look (2026-12-28): the tips of the game, the hints of VINCO and its mods, and what your
// training brought. tips_core.h reads the game's tips and is tested without the game; the windows are the notes of notes_core.h.
// Included by menu.cpp after game_bridge.inc; script thread only.
//   Tips of the game   Off: the game's own setting "Tips" is held at off (game_bridge.inc), which is what its scripts ask before they show one.
//                      In our look: each tip is read where it is handed in, shown as a note, and the game's box goes once ours stands. A tip we
//                      cannot read or draw stays the game's. The help texts that explain a control are another setting and are never touched.
//                      In a mission everything is the game's.
//   Hints of VINCO     vh.hud.hint, tip and toast: a note, or the game's box as before. The guides have a row of their own for that.
//   Training results   the game tells them on the phone's list, a window no way is known to hide alone. Ours is told by the values themselves.
// Measured in the game (release tests of 22 to 26 December): with the byte at 0 the game's own question for tips answers no, and yes again after it.
// Not measured: whether the message of a tip is still there when we look, a frame later at most. Until then such a tip simply stays the game's.
#pragma once
#include "tips_core.h"

namespace vhtips {
constexpr int kOursFrom = 0x50000000;  // the numbers of our notes; the game counts its messages from 1
int g_lastOurs = kOursFrom;
Queue g_queue;
Swap g_swap;
int g_trainingTold = 0;   // how often a training was told
bool g_countOwn = false;  // the release test: a tip we handed in ourselves is taken like one of the game
std::vector<uint32_t> g_own;  // the last ones we put into the game's box
struct Waits { Tip tip; ULONGLONG since; };
std::vector<Waits> g_waits;   // their text is a number, and the game has not told us the words yet

std::string oneLine(std::string s) {
    for (char& c : s)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) c = ' ';
    return s;
}
// A note with a number of its own, 0: nothing is shown. English texts are translated when they are drawn.
int tell(const std::string& title, const std::string& body, float seconds) {
    if (body.empty() || g_cleanMode) return 0;
    vhnote::Note n;
    n.title = oneLine(title), n.text = oneLine(body);
    n.seconds = seconds >= 1.f ? std::min(seconds, 60.f) : 0.f;
    n.id = ++g_lastOurs;
    const int id = n.id;
    vhpanels::push(std::move(n));
    return vhpanels::g_cards ? 0 : id;  // the cards as before cannot be taken down again
}
int hint(const std::string& title, const std::string& body, float seconds) { return vhpanels::g_boxes ? vhhud::hint(title, body, seconds) : tell(title, body, seconds); }
int notice(int kind, const std::string& text, float seconds) {
    if (kind != vhhud::TIP && kind != vhhud::TOAST) return 0;
    if (!vhpanels::g_boxes) return tell(kind == vhhud::TIP ? "Good to know" : "", text, seconds);
    const int number = vhhud::notice(kind, text, seconds);
    if (kind == vhhud::TIP && number > 0) {
        if (g_own.size() >= 16) g_own.erase(g_own.begin());
        g_own.push_back(static_cast<uint32_t>(number));
    }
    return number;
}
void drop(int id) {
    {
        std::lock_guard<std::mutex> lock(vhpanels::g_inLock);
        auto& in = vhpanels::g_in;
        in.erase(std::remove_if(in.begin(), in.end(), [id](const vhnote::Note& n) { return n.id == id; }), in.end());
    }
    vhpanels::g_notes.gone(id);
}
void clear(int id) {
    if (id > kOursFrom) drop(id);
    else vhhud::hintClear(id);
}

struct Read { template <class T> bool operator()(uint64_t at, T& out) const { return vhgs::rd(at, out); } };
void logTip(const std::string& s) {
    static int logs = 0;
    if (logs < 60) ++logs, logLine(("VINCO: tips: " + s).c_str());
}
// The words into our window; the game's box goes as soon as it stands. False: this one stays the game's.
bool take(const Tip& tip, const std::string& from) {
    std::string text, title = "Good to know";
    if (!wordsOf(from, text)) return logTip("number " + std::to_string(tip.number) + " stays the game's: it draws a sign in it"), false;
    splitHead(title, text);
    const int ours = tell(title, text, tip.seconds);
    if (!ours) return logTip("number " + std::to_string(tip.number) + " stays the game's: nothing of ours is shown now, or only the cards as before"), false;
    g_swap.begin(tip.number, ours, GetTickCount64());
    return true;
}
void readTips(ULONGLONG now) {
    static uint64_t table = 0;
    static int usable = -1;
    if (usable < 0) {
        usable = vhhud::ready() && vinco::image::at(0x5EA7CF0) && (table = vinco::image::reach(0x237EA62)) != 0;
        if (!usable) logTip("the game's tips stay as they are: its code for them differs");
    }
    if (!usable) return;
    const uint64_t manager = vhhud::managerNow();
    if (!manager) return g_queue.startAnew();
    std::vector<Tip> tips;
    const unsigned lost = g_queue.lost();
    if (!g_queue.look(manager, table, Read{}, tips)) return;
    if (g_queue.lost() != lost) logTip(std::to_string(g_queue.lost()) + " of " + std::to_string(g_queue.seen()) + " were gone before they could be read: the game's own stood there");
    for (Tip& tip : tips) {
        if (!g_countOwn && std::find(g_own.begin(), g_own.end(), tip.number) != g_own.end()) continue;
        if (!tip.text.empty()) take(tip, tip.text);
        else if (g_waits.size() < 8) g_waits.push_back({std::move(tip), now});
    }
    for (size_t i = 0; i < g_waits.size();) {
        const Waits& w = g_waits[i];
        const std::string words = vinco::texts::words(w.tip.label);
        if (words.empty() && now - w.since < 1000 && vinco::texts::waiting(w.tip.label)) { ++i; continue; }
        if (!words.empty()) take(w.tip, words);
        else logTip("number " + std::to_string(w.tip.number) + " stays the game's: no words for its text " + std::to_string(w.tip.label));
        g_waits.erase(g_waits.begin() + static_cast<std::ptrdiff_t>(i));
    }
}
// You play and no mission runs: the only time in which a tip of the game is ours. An activity (training, a game of golf) is no mission.
bool ourTime() {
    static ULONGLONG next = 0;
    static bool free = false;
    if (const ULONGLONG now = GetTickCount64(); now >= next) {
        next = now + 200;
        const int mission = vhports::wfix::missionNow();
        free = mission == 0 || (mission == 1 && vinco::weather::activityNow() == 1);
    }
    return free && vhgs::playing() && !vhgs::screen() && !vhgame::pageOpen();
}
void trainingNews() {
    vinco::training::watch(vhpanels::g_training == 0);
    for (const auto& gained : vinco::training::gained()) {
        const auto told = vinco::training::words(gained);
        vhnote::Note n;
        n.title = told.title, n.text = told.text, n.progress = told.progress, n.before = told.before, n.seconds = 8.f;
        vhpanels::push(std::move(n));
        ++g_trainingTold;
    }
}
void tick() {  // once a frame, before vhgame::bridgeTick
    const ULONGLONG now = GetTickCount64();
    const int way = vhpanels::g_tips;
    const bool ours = way != 2 && ourTime();
    vhgame::holdTips(ours && way == 0);
    if (ours && way == 1) readTips(now);
    else g_queue.startAnew(), g_waits.clear();
    if (g_swap.waiting())
        g_swap.step(now, [](int id) { return vhpanels::g_notes.stands(id); },
                    [](uint32_t number) { vh::invoke<void>(0x028F05B3DB4CB0FAull, static_cast<int>(vhhud::TIP), static_cast<int>(number)); logTip("number " + std::to_string(number) + " stands in our window, the game's box goes"); },
                    [](int id) { drop(id); });
    trainingNews();
}
}  // namespace vhtips

// Notifications and dialogues (2026-12-22): one system for everything the menu and the mods tell or ask the player.
//
//   RECEIPT   the answer to a row or a key ("Car repaired")          bottom centre, about 2 s
//   INFO      news without hurry (wages, a parcel)                   a corner, three at most
//   ALARM     what you have to know now (you are bleeding)           top centre
//   task line a job that goes on and counts (parcel 2/3, 1:24)       top centre, one line that stays in place
//   prompt    one key for a thing in the world (E  Fill up  $40)     beside that thing
//   TALK      somebody talks to you and you choose an answer         beside the person, never over their face
//   CALL      a question from somebody who is not there: yes or no   right side, the game goes on
//   DECIDE    money, contracts, what cannot be undone                centre, a choice and then a confirmation
//
// This file has no Windows, no natives and no globals of the menu: queue, places, choosing and drawing, so tests/notestest.cpp
// can run all of it. menu/notes.inc feeds it with the game (who stands where, which widgets show, the keys).
//
// Rules a question keeps, whatever a mod does:
//   - one question at a time; the others wait a little and are told "unseen" when their moment has passed,
//   - exactly one answer: the option's id, or none with the reason (closed, timeout, unseen, gone, scene, read),
//   - running out of time or Esc is never a yes; a dangerous option is never marked beforehand,
//   - nothing counts in the first quarter of a second.
// Lengths are pixels of a 1920 x 1080 screen; the canvas takes fractions.
#pragma once
#include "lang.h"
#include "launch_ui.h"

#include <deque>
#include <functional>
#include <utility>

namespace vhnote {
using vhlaunchui::Canvas;

struct Box {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    bool ok() const { return w > 0.f && h > 0.f; }
};
inline bool meets(const Box& a, const Box& b, float gap = 0.f) {
    return a.ok() && b.ok() && a.x < b.x + b.w + gap && b.x < a.x + a.w + gap && a.y < b.y + b.h + gap && b.y < a.y + a.h + gap;
}
inline bool holds(const Box& b, float x, float y) { return b.ok() && x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h; }

// ---- colours: the Slate look (menu/slate_tokens.h) ----------------------------------------------------------------
enum Tone { T_PLAIN, T_GOOD, T_WARN, T_BAD, T_QUIET };
inline uint32_t toneOf(int t) {
    return t == T_GOOD ? vhslate::kMint : t == T_WARN ? vhslate::kAmber : t == T_BAD ? vhslate::kRed : t == T_QUIET ? vhslate::kText2 : vhslate::kText;
}
inline uint32_t ink(uint32_t rgb, float a) { return (rgb << 8) | static_cast<uint32_t>(std::clamp(a, 0.f, 1.f) * 255.f + 0.5f); }

// ---- what is shown ------------------------------------------------------------------------------------------------
enum Kind { RECEIPT, INFO, ALARM };
struct Note {
    int kind = INFO;
    bool error = false;  // an alarm in red
    std::string title, text, amount;  // amount: at the right ("+ $250"); a minus sign makes it red
    float seconds = 0.f;              // 0: by the length of the text
    bool plain = false;               // the text is translated already (what notify() was given)
    // the queue's own
    int count = 1;
    float left = 0.f, age = 0.f, waited = 0.f, y = -1.f;
    bool on = false;
};
struct TaskLine {
    std::string key, left, mid, right;
    float progress = -1.f;  // 0 to 1: a thin bar under the line
    bool warn = false;      // the middle in amber (time runs out)
    float age = 0.f, fresh = 0.f;  // fresh: since it was last told; a line nobody tells any more goes by itself
};
struct Prompt {
    int id = 0;
    std::string text, right;
    std::function<void()> use;
    // set every frame by the menu: in reach, and where it is on the screen (px; seen false: in reach, but out of view)
    bool near_ = false, seen = false;
    float sx = 0.f, sy = 0.f, dist = 0.f;
    float age = 0.f;
};
enum AskKind { TALK, CALL, DECIDE };
struct Option {
    std::string id, text, right, why;  // why: it cannot be chosen now, and this is said instead
    bool danger = false;
};
struct Ask {
    int id = 0, kind = TALK;
    std::string name, side, text, note;  // side: at the right of the name; note: an amber line (DECIDE)
    int sideTone = T_QUIET, level = -1;  // level 0 to 4: five small marks, how somebody feels about you
    std::string yes = "Yes", no = "Not now";  // CALL; DECIDE: the two buttons ("Confirm", "Leave")
    std::vector<Option> options;
    float seconds = 0.f;   // CALL and TALK: gone after that; 0: 20 s for a call, none for the others
    bool keep = false;     // stays open after an answer (the talk menu): the owner changes it or closes it
    uint64_t who = 0;      // a question about the same person goes on in the same place
    std::function<void(const std::string& option, const std::string& why)> answer;
    float waited = 0.f;
};

// Keys as the panels know them; menu/notes.inc turns the player's keys into these.
enum Key { K_1 = 1, K_10 = 10, K_UP = 20, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ESC, K_YES, K_NO, K_USE };
struct Input {
    std::vector<int> keys;
    float mx = -1.f, my = -1.f;  // px; below 0: not known
    bool click = false, right = false, walk = false;  // went down in this frame; walk: the player steers away
};
struct Person { bool seen = false; Box face; };  // the face and chest of the one you talk to
struct Scene {
    float dt = 0.016f;
    bool hidden = false;  // a scene, a pause, a loading screen, clean recording mode: nothing of ours
    bool menu = false;    // the menu is open
    bool menuHead = false;     // the answer to a row stands right of the page's title, where the menu writes nothing
    float menuMid = 960.f;     // else its middle: a studio with panels on both sides has its free place elsewhere
    float menuFloor = 1010.f;  // else its lower edge: above the menu's foot line, higher where a studio writes there
    bool moving = false;  // you drive: no talk, no decision
    bool busy = false;    // a fight, the police: calls and decisions wait
    bool quiet = false;   // news wait as well (hud_scene.h): the newest three come afterwards
    bool gamePrompt = false;  // the game itself asks for a key: ours steps aside
    bool still = false;   // no movement ("Widget motion" off)
    float size = 1.f, time = 1.f;  // the player's choice: text size, how long things stay
    int place = 0;        // INFO: 0 bottom left, 1 top left, 2 top centre, 3 top right, 4 bottom right
    int show = 0;         // 0 everything, 1 receipts and alarms, 2 alarms only
    std::vector<Box> taken;  // widgets, minimap: never covered
    Person person;
    Box self;             // your own character: free if possible
    std::string yes = "J", no = "N", use = "E";  // the keys' names
};

// ---- the panels ---------------------------------------------------------------------------------------------------
constexpr float kW = 1920.f, kH = 1080.f, kEdge = 28.f;
constexpr float kInfoFloor = 822.f;   // the corner stacks end above the minimap
constexpr float kLowFloor = 908.f;    // nothing of ours in the subtitles' band below this, except a panel that has no other place
constexpr float kTopLine = 104.f;     // under the game's compass
constexpr float kGuard = 0.25f;

inline std::string say(const std::string& english) { return vhlang::tr(english); }
inline std::string say(const Note& n, const std::string& part) { return n.plain ? part : say(part); }
inline float wide(const std::string& s, float px) { return vhlaunchui::textWidth(s.c_str(), px / kH) * kW; }
inline std::vector<std::string> lines(const std::string& s, float width, float px, size_t most) {
    auto out = vhlaunchui::wrap(s, width / kW, px / kH);
    if (out.size() > most) {
        out.resize(most);
        out.back() = vhfont::cutOpen(out.back(), px / kH * vhlaunchui::kAspect, width / kW);
    }
    return out;
}

class Notes {
public:
    // ---- telling --------------------------------------------------------------------------------------------------
    // False: the same alarm was there less than half a minute ago.
    bool add(Note n) {
        if (n.text.empty() && n.title.empty()) return false;
        if (n.kind == RECEIPT) {  // one at a time: the newest answer counts
            for (size_t i = 0; i < notes_.size();) {
                if (notes_[i].kind == RECEIPT) notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(i));
                else ++i;
            }
        }
        for (Note& o : notes_)
            if (o.kind == n.kind && o.title == n.title && o.text == n.text && o.amount == n.amount) {
                if (n.kind != ALARM) ++o.count;
                o.left = std::max(o.left, stay(n));
                return true;
            }
        if (n.kind == ALARM) {
            const std::string key = n.title + "\n" + n.text;
            for (auto& r : recent_)
                if (r.first == key) {
                    if (r.second > 0.f) return false;
                    r.second = 30.f;
                    return push(std::move(n));
                }
            if (recent_.size() >= 24) recent_.pop_front();
            recent_.emplace_back(key, 30.f);
        }
        return push(std::move(n));
    }
    void task(const TaskLine& t) {
        for (TaskLine& o : tasks_)
            if (o.key == t.key) {
                const float age = o.age;
                o = t, o.age = age;
                return;
            }
        if (tasks_.size() < 6) tasks_.push_back(t);
    }
    bool taskEnd(const std::string& key) {
        const size_t before = tasks_.size();
        tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [&](const TaskLine& t) { return t.key == key; }), tasks_.end());
        return tasks_.size() != before;
    }
    // ---- asking ---------------------------------------------------------------------------------------------------
    int open(Ask a) {
        if (a.options.empty() && a.kind == CALL) a.options = {{"yes", a.yes, "", "", false}, {"no", a.no, "", "", false}};
        if (a.options.size() > 10) a.options.resize(10);
        if (waiting_.size() >= 6) return 0;
        a.id = nextId();
        const int id = a.id;
        waiting_.push_back(std::move(a));
        return id;
    }
    // Takes a question or a prompt away without an answer: the one who asked knows.
    bool close(int id) {
        if (!id) return false;
        if (ask_.id == id) return endAsk(), true;
        for (size_t i = 0; i < waiting_.size(); ++i)
            if (waiting_[i].id == id) return waiting_.erase(waiting_.begin() + static_cast<std::ptrdiff_t>(i)), true;
        for (size_t i = 0; i < prompts_.size(); ++i)
            if (prompts_[i].id == id) return prompts_.erase(prompts_.begin() + static_cast<std::ptrdiff_t>(i)), true;
        return false;
    }
    // Ends the open question with a reason, for the owner of the world ("gone": the person left).
    void end(const char* why) { if (ask_.id) finish("", why); }
    Ask* find(int id) {
        if (ask_.id == id && id) return &ask_;
        for (Ask& a : waiting_) if (a.id == id) return &a;
        return nullptr;
    }
    const Ask* current() const { return ask_.id ? &ask_ : nullptr; }
    int prompt(Prompt p) {
        if (prompts_.size() >= 32) return 0;
        p.id = nextId();
        const int id = p.id;
        prompts_.push_back(std::move(p));
        return id;
    }
    std::vector<Prompt>& prompts() { return prompts_; }
    const std::vector<Note>& notes() const { return notes_; }
    const std::vector<TaskLine>& tasks() const { return tasks_; }
    size_t waiting() const { return waiting_.size(); }
    int nextWaiting() const { return waiting_.empty() ? 0 : waiting_.front().id; }
    bool idle() const { return notes_.empty() && tasks_.empty() && prompts_.empty() && waiting_.empty() && !ask_.id; }
    Box panel() const { return ask_.id && !hiddenNow_ ? at_ : Box{}; }
    int marked() const { return mark_; }
    int chosen() const { return chosen_; }
    // Which keys belong to the panels now: 0 none, 1 all of them (a talk or a decision), 2 yes and no (a call).
    int takes() const { return !ask_.id || hiddenNow_ ? 0 : ask_.kind == CALL ? 2 : ask_.kind == TALK && ask_.options.empty() ? 0 : 1; }
    // The prompt whose key would be used now, or null.
    const Prompt* activePrompt() const { return active_ >= 0 && active_ < static_cast<int>(prompts_.size()) ? &prompts_[static_cast<size_t>(active_)] : nullptr; }

    // ---- one frame: time, keys, places ----------------------------------------------------------------------------
    void tick(const Scene& s, const Input& in) {
        hiddenNow_ = s.hidden || s.menu;
        still_ = s.still;
        time_ = s.time;
        size_ = s.size;
        tickNotes(s);
        for (TaskLine& t : tasks_) t.age += s.dt, t.fresh += s.hidden ? 0.f : s.dt;
        tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [](const TaskLine& t) { return t.fresh > 1.f; }), tasks_.end());
        tickAsk(s, in);
        tickPrompt(s, in);
    }
    void draw(const Canvas& c, const Scene& s) {
        if (s.hidden) return;
        if (!s.menu) {
            if (ask_.id && ask_.kind == DECIDE) c.rect(0.f, 0.f, 1.f, 1.f, ink(0x0B0F12, 0.55f * soft(age_)));
            above_.clear();
            const float below = drawTasks(c, s);
            drawAlarms(c, s, below);
            drawInfos(c, s);  // after them: news make room for a job line or a warning that reaches into their corner
            if (ask_.id) drawAsk(c, s);
            else drawPrompt(c, s);
        }
        drawReceipt(c, s);
    }
    // The size a question's panel has (px), WIDE: the low one with two columns.
    Box sizeOf(const Ask& a, bool wideOne) const {
        const float z = size_, w = a.kind == DECIDE ? 660.f * z : a.kind == CALL ? 440.f * z : wideOne ? 1020.f * z : a.options.empty() ? bubbleWidth(a) : 420.f * z;
        float h = 0.f;
        layout(a, w, wideOne, [](const Part&) {}, &h);
        return {0.f, 0.f, w, h};
    }

private:
    // ---- notes
    bool push(Note n) {
        n.left = stay(n), n.age = n.waited = 0.f, n.y = -1.f, n.on = false, n.count = 1;
        size_t same = 0;
        for (const Note& o : notes_) same += o.kind == n.kind && !o.on;
        if (same >= 5)  // too much waits: the oldest of them is in the activity list anyway
            for (size_t i = 0; i < notes_.size(); ++i)
                if (notes_[i].kind == n.kind && !notes_[i].on) { notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(i)); break; }
        notes_.push_back(std::move(n));
        return true;
    }
    float stay(const Note& n) const {
        if (n.seconds > 0.f) return std::clamp(n.seconds, 1.f, 30.f) * time_;
        const float letters = static_cast<float>(n.title.size() + n.text.size());
        const float s = n.kind == RECEIPT ? std::clamp(1.2f + letters * 0.030f, 2.f, 6.f)
                        : n.kind == INFO  ? std::clamp(3.4f + letters * 0.035f, 4.5f, 9.f)
                                          : std::clamp(4.5f + letters * 0.035f, 6.f, 10.f);
        return s * time_;
    }
    void tickNotes(const Scene& s) {
        for (auto& r : recent_) r.second -= s.dt;
        int shown[3] = {0, 0, 0}, waits[3] = {0, 0, 0};
        for (const Note& n : notes_) (n.on ? shown : waits)[n.kind]++;
        for (size_t i = 0; i < notes_.size();) {
            Note& n = notes_[i];
            const bool off = (s.show >= 1 && n.kind == INFO) || (s.show >= 2 && n.kind == RECEIPT);
            const bool later = s.quiet && !s.menu && n.kind == INFO;
            const bool may = !s.hidden && !(s.menu && n.kind != RECEIPT) && !(later && !n.on);
            if (later && !n.on && waits[INFO] > 3) { --waits[INFO], notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(i)); continue; }  // the oldest
            if (off) { notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
            if (n.on && !may && n.kind != RECEIPT) n.on = false, n.age = 0.f, --shown[n.kind], n.waited = 0.f;  // it comes again afterwards
            if (!n.on && may && shown[n.kind] < (n.kind == INFO ? 3 : n.kind == ALARM ? 2 : 1)) n.on = true, n.age = 0.f, ++shown[n.kind], --waits[n.kind];
            if (n.on) {
                n.age += s.dt;
                n.left -= s.dt * (n.kind == INFO && (waits[INFO] > 0 || later) ? 2.f : 1.f);  // others wait, or it is no time for news: a little faster
            } else {
                if (!s.hidden || n.kind == RECEIPT) n.waited += s.dt;  // a loading screen or a scene does not use up its time
            }
            const float patience = n.kind == RECEIPT ? 2.f : n.kind == INFO ? (s.menu ? 180.f : later ? 120.f : 30.f) : 120.f;
            if (n.left <= 0.f || (!n.on && n.waited > patience)) { notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
            ++i;
        }
    }
    // ---- questions
    int nextId() { return lastId_ = lastId_ >= 0x3FFFFFFF ? 1 : lastId_ + 1; }
    void endAsk() {
        lastWho_ = ask_.who, lastKind_ = ask_.kind, sinceAsk_ = 0.f;
        ask_ = Ask{};
        mark_ = hot_ = chosen_ = -1;
        flash_.clear();
    }
    void finish(std::string option, const char* why) {  // by value: the question it belongs to is gone in a moment
        const auto answer = ask_.answer;
        const bool stays = ask_.keep && !option.empty();
        if (!stays) endAsk();
        else idle_ = 0.f;
        if (answer) answer(option, why);  // last: it may ask the next question
    }
    void start(Ask a, const Scene& s) {
        const bool goesOn = a.who && a.who == lastWho_ && a.kind == lastKind_ && sinceAsk_ < 0.8f && at_.ok();
        ask_ = std::move(a);
        age_ = goesOn ? 1.f : 0.f, idle_ = 0.f, guard_ = kGuard, chosen_ = hot_ = -1, flash_.clear(), badFor_ = 0.f;
        if (!goesOn) at_ = Box{}, side_ = 0;
        mark_ = -1;
        if (ask_.kind != CALL)
            for (size_t i = 0; i < ask_.options.size(); ++i)
                if (!ask_.options[i].danger && ask_.options[i].why.empty()) { mark_ = static_cast<int>(i); break; }
        if (ask_.kind == DECIDE && ask_.options.empty()) mark_ = 0;  // 0: leave, 1: confirm
        place(s, true, false);
    }
    void tickAsk(const Scene& s, const Input& in) {
        sinceAsk_ += s.dt;
        const auto allowed = [&](const Ask& a) { return !s.hidden && !s.menu && !(s.moving && a.kind != CALL) && !(s.busy && a.kind != TALK); };
        if (!ask_.id) {
            for (size_t i = 0; i < waiting_.size(); ++i)
                if (allowed(waiting_[i])) {
                    Ask a = std::move(waiting_[i]);
                    waiting_.erase(waiting_.begin() + static_cast<std::ptrdiff_t>(i));
                    start(std::move(a), s);
                    break;
                }
        }
        // the others get older; the answer may change the list, so one at a time
        for (Ask& a : waiting_) a.waited += s.dt;
        for (size_t i = 0; i < waiting_.size(); ++i)
            if (waiting_[i].waited > (waiting_[i].kind == DECIDE ? 60.f : 30.f)) {
                const auto answer = waiting_[i].answer;
                waiting_.erase(waiting_.begin() + static_cast<std::ptrdiff_t>(i));
                if (answer) answer("", "unseen");  // nobody ignored it: it never came up
                break;
            }
        if (!ask_.id) return;
        if (s.hidden || s.menu) {
            if (ask_.kind == CALL && s.menu && !s.hidden) return;  // it goes on ringing when the menu is closed
            hiddenFor_ += s.dt;
            if (hiddenFor_ > 0.3f || s.menu) finish("", s.menu ? "closed" : "scene");
            return;
        }
        hiddenFor_ = 0.f;
        age_ += s.dt, idle_ += s.dt;
        guard_ = std::max(0.f, guard_ - s.dt);
        flashFor_ = std::max(0.f, flashFor_ - s.dt);
        const bool over = holds(at_, in.mx, in.my);
        place(s, false, over);
        hot_ = -1;
        if (over && ask_.kind != CALL)
            for (const Hit& h : hits_) if (holds(h.at, in.mx - at_.x, in.my - at_.y)) hot_ = h.what;
        const float limit = ask_.seconds > 0.f ? ask_.seconds : ask_.kind == CALL ? 20.f
                            : ask_.kind == TALK && ask_.options.empty() ? std::clamp(1.5f + static_cast<float>(ask_.text.size()) * 0.06f, 2.5f, 12.f) * time_ : 0.f;
        if (limit > 0.f && idle_ >= limit) return finish("", ask_.kind == TALK && ask_.options.empty() ? "read" : "timeout");
        if (guard_ > 0.f) return;
        const int id = ask_.id;
        for (const int k : in.keys) {
            key(k);
            if (ask_.id != id) return;  // answered
        }
        if (ask_.kind == CALL || (ask_.kind == TALK && ask_.options.empty())) return;
        if (in.walk && ask_.kind == TALK) return finish("", "closed");
        if (in.right) return finish("", "closed");
        if (!in.click) return;
        if (hot_ >= 0) return press(hot_);
        if (!over && ask_.kind == TALK) finish("", "closed");  // a click beside a decision does nothing: too much hangs on it
    }
    int rows() const { return static_cast<int>(ask_.options.size()); }
    void pick(int i) {  // a row of the options
        const Option o = ask_.options[static_cast<size_t>(i)];
        mark_ = i;
        if (!o.why.empty()) { flash_ = o.why, flashFor_ = 2.5f; return; }
        if (ask_.kind == DECIDE) { chosen_ = i, mark_ = rows() + 1; return; }
        finish(o.id, "");
    }
    void press(int what) {  // a row, or for a decision: rows() leave, rows() + 1 confirm
        if (what < rows()) return pick(what);
        if (what == rows()) return finish("", "closed");
        if (rows() && chosen_ < 0) { flash_ = "Choose something first", flashFor_ = 2.5f; return; }
        finish(rows() ? ask_.options[static_cast<size_t>(chosen_)].id : "yes", "");
    }
    void key(int k) {
        const int n = rows();
        if (ask_.kind == CALL) {
            if (k == K_YES) finish(ask_.options[0].id, "");
            else if (k == K_NO && ask_.options.size() > 1) finish(ask_.options[1].id, "");
            return;
        }
        if (ask_.kind == TALK && !n) return;
        const int all = n + (ask_.kind == DECIDE ? 2 : 0), step = ask_.kind == TALK && side_ == 3 ? 2 : 1;
        if (k >= K_1 && k <= K_10) { if (k - 1 < n) pick(k - 1); return; }
        if (k == K_ESC) return finish("", "closed");
        if (k == K_ENTER) { if (mark_ >= 0) press(mark_); return; }
        if (all <= 0) return;
        if (k == K_UP || k == K_DOWN) mark_ = mark_ < 0 ? (k == K_DOWN ? 0 : all - 1) : ((mark_ + (k == K_DOWN ? step : -step)) % all + all) % all;
        else if ((k == K_LEFT || k == K_RIGHT) && ask_.kind == DECIDE && mark_ >= n) mark_ = k == K_LEFT ? n : n + 1;
        else if ((k == K_LEFT || k == K_RIGHT) && step == 2 && mark_ >= 0) mark_ = std::clamp(mark_ ^ 1, 0, n - 1);
    }
    // ---- where a question stands. side_: 1 right of the person, 2 left, 3 low and wide, 4 its own fixed place.
    bool blocked(const Scene& s, const Box& b) const {
        if (b.x < kEdge - 1.f || b.x + b.w > kW - kEdge + 1.f || b.y < kEdge - 1.f || b.y + b.h > kH - kEdge + 1.f) return true;
        if (meets(b, s.person.face, 10.f)) return true;
        for (const Box& t : s.taken) if (meets(b, t, 6.f)) return true;
        return false;
    }
    Box beside(const Scene& s, const Box& size, int side) const {
        const Box& f = s.person.face;
        Box b = size;
        b.x = side == 1 ? f.x + f.w + 26.f : f.x - 26.f - b.w;
        b.y = std::clamp(f.y + f.h * 0.5f - b.h * 0.42f, 40.f, std::max(40.f, kLowFloor - b.h));
        const float want = b.y;  // a widget there: a little higher or lower may do
        for (const float d : {0.f, -60.f, 60.f, -120.f, 120.f, -190.f, 190.f, -270.f, 270.f}) {
            b.y = want + d;
            if (b.y >= 40.f && b.y + b.h <= kLowFloor && !blocked(s, b)) return b;
        }
        b.y = want;
        return b;
    }
    Box low(const Scene& s, const Box& size) const {
        Box b = size;
        b.x = (kW - b.w) / 2.f, b.y = kLowFloor + 20.f - b.h;
        if (s.person.seen && meets(b, s.person.face, 8.f)) b.y = std::max(b.y, std::min(s.person.face.y + s.person.face.h + 8.f, kH - kEdge - b.h));  // lower, over the subtitles
        return b;
    }
    void place(const Scene& s, bool first, bool mouseOver) {
        if (ask_.kind != TALK) {
            Box b = sizeOf(ask_, false);
            if (ask_.kind == DECIDE) b.x = (kW - b.w) / 2.f, b.y = std::max(40.f, (kH - b.h) * 0.44f);
            else {
                b.x = kW - kEdge - b.w, b.y = 620.f;
                for (const float y : {620.f, 540.f, 460.f, 380.f, 300.f, 700.f}) {
                    b.y = std::min(y, kLowFloor + 60.f - b.h);
                    if (!blocked(s, b)) break;
                }
                if (!first && at_.ok() && !blocked(s, {at_.x, at_.y, b.w, b.h})) b.y = at_.y;
            }
            at_ = b, side_ = 4;
            return;
        }
        const Box narrow = sizeOf(ask_, false);
        const bool canLow = !ask_.options.empty();
        const auto spot = [&](int side) { return side == 3 ? low(s, canLow ? sizeOf(ask_, true) : narrow) : beside(s, narrow, side); };
        const auto best = [&] {
            if (!s.person.seen) return 3;
            const Box& f = s.person.face;
            const bool rightFirst = kW - (f.x + f.w) >= f.x;
            int good = 0;
            for (const int side : {rightFirst ? 1 : 2, rightFirst ? 2 : 1}) {
                const Box b = beside(s, narrow, side);
                if (blocked(s, b)) continue;
                if (!meets(b, s.self)) return side;  // your own character stays free as well
                if (!good) good = side;
            }
            return good ? good : 3;
        };
        if (first || !at_.ok()) {
            if (!first || !side_) side_ = best();
            const Box b = spot(side_);
            if (!at_.ok()) at_ = b;
            at_.w = b.w, at_.h = b.h;
            return;
        }
        const Box now = spot(side_);
        if (mouseOver && !meets(at_, s.person.face)) { at_.w = now.w, at_.h = now.h; return; }  // you are about to click: it stands still
        const bool bad = side_ == 3 ? s.person.seen && best() != 3 : !s.person.seen || blocked(s, now);
        badFor_ = bad ? badFor_ + s.dt : 0.f;
        if (badFor_ > (side_ == 3 ? 1.5f : 0.5f)) {  // away from the low place only when there is room for a while
            side_ = best(), badFor_ = 0.f;
            const Box b = spot(side_);
            at_ = b, age_ = std::min(age_, 0.06f);  // it appears there anew instead of flying across the person
            return;
        }
        if (bad && side_ != 3) { at_.w = now.w, at_.h = now.h; return; }
        const float k = still_ ? 1.f : 1.f - std::exp(-s.dt * 9.f);
        at_.x += (now.x - at_.x) * k, at_.y += (now.y - at_.y) * k, at_.w = now.w, at_.h = now.h;
        if (std::fabs(now.x - at_.x) < 0.6f) at_.x = now.x;
        if (std::fabs(now.y - at_.y) < 0.6f) at_.y = now.y;
    }
    void tickPrompt(const Scene& s, const Input& in) {
        const int was = activePrompt() ? activePrompt()->id : 0;
        active_ = -1;
        if (s.hidden || s.menu || s.gamePrompt || (ask_.id && ask_.kind != CALL)) return;
        for (size_t i = 0; i < prompts_.size(); ++i)
            if (prompts_[i].near_ && (active_ < 0 || prompts_[i].dist < prompts_[static_cast<size_t>(active_)].dist)) active_ = static_cast<int>(i);
        if (active_ < 0) return;
        Prompt& p = prompts_[static_cast<size_t>(active_)];
        p.age = p.id == was ? p.age + s.dt : 0.f;
        promptGuard_ = std::max(0.f, promptGuard_ - s.dt);
        if (p.age < kGuard || promptGuard_ > 0.f) return;
        for (const int k : in.keys)
            if (k == K_USE) {
                promptGuard_ = 0.6f;
                if (const auto use = p.use) use();  // last: it may take the prompt away
                return;
            }
    }

    // ---- drawing --------------------------------------------------------------------------------------------------
    struct Hit { Box at; int what; };
    struct Part {
        enum { TEXT, RULE, ROW, BUTTON, MARKS, NOTE, BAR } what;
        Box at;
        std::string text, right;
        float px = 0.f;
        uint32_t colour = 0;
        int index = 0, align = 0;
    };
    float soft(float age) const {
        if (still_) return 1.f;
        const float t = std::clamp(age / 0.20f, 0.f, 1.f), r = 1.f - t;
        return 1.f - r * r * r;
    }
    static void box(const Canvas& c, const Box& b, float radius, uint32_t rgba) { vhlaunchui::box(c, b.x / kW, b.y / kH, b.w / kW, b.h / kH, radius / kH, rgba); }
    static void card(const Canvas& c, const Box& b, float radius, uint32_t outline, float a) {
        box(c, {b.x - 2.f, b.y + 2.f, b.w + 4.f, b.h + 4.f}, radius + 2.f, ink(0x000000, 0.26f * a));
        box(c, b, radius, ink(outline, a));
        box(c, {b.x + 1.5f, b.y + 1.5f, b.w - 3.f, b.h - 3.f}, radius - 1.5f, ink(vhslate::kSurface, a));
    }
    // One line, the middle of its capitals on YMID.
    static void text(const Canvas& c, const std::string& s, float x, float yMid, float px, uint32_t rgba, int align = 0, float width = 0.f) {
        vhlaunchui::label(c, s.c_str(), x / kW, yMid / kH, px / kH, rgba, align, width / kW);
    }
    static void line(const Canvas& c, float x1, float y1, float x2, float y2, float thick, uint32_t rgba) {
        vhlaunchui::line(c, x1 / kW, y1 / kH, x2 / kW, y2 / kH, thick / kH, rgba);
    }
    float keycap(const Canvas& c, float x, float yMid, const std::string& key, bool on, float px, float a) const {
        const float h = px * 1.62f, w = std::max(h, wide(key, px) + px * 0.95f);
        const Box b{x, yMid - h / 2, w, h};
        box(c, b, 5.f, ink(on ? vhslate::kMint : vhslate::kLineHot, a));
        if (!on) box(c, {b.x + 1.3f, b.y + 1.3f, b.w - 2.6f, b.h - 2.6f}, 4.f, ink(vhslate::kBg, a));
        text(c, key, x + w / 2, yMid, px, ink(on ? vhslate::kInk : vhslate::kText, a), 1);
        return w;
    }
    static float keyWidth(const std::string& key, float px) { return std::max(px * 1.62f, wide(key, px) + px * 0.95f); }
    static uint32_t amountTone(const std::string& s) { return s.find('-') != std::string::npos || s.find("\xE2\x88\x92") != std::string::npos ? vhslate::kRed : vhslate::kMint; }

    // Pushes B away from the widgets along DIR (1 down, -1 up).
    static void clear(const Scene& s, Box& b, float dir) {
        for (int round = 0; round < 12; ++round) {
            const Box* on = nullptr;
            for (const Box& t : s.taken) if (meets(b, t, 5.f)) { on = &t; break; }
            if (!on) return;
            b.y = dir > 0.f ? on->y + on->h + 9.f : on->y - 9.f - b.h;
        }
    }
    float drawTasks(const Canvas& c, const Scene& s) {
        float y = kTopLine;
        int n = 0;
        for (const TaskLine& t : tasks_) {
            if (++n > 2) break;
            const float z = s.size, px = 20.f * z, a = soft(t.age), pad = 20.f * z;
            const std::string l = say(t.left), m = say(t.mid), r = say(t.right);
            const float side = std::max(wide(l, px * 0.88f), wide(r, px * 0.92f)), mid = wide(m, px);
            const float whole = m.empty() ? wide(l, px * 0.88f) + (r.empty() ? 0.f : wide(r, px * 0.92f) + 30.f * z) : 2.f * side + mid + 52.f * z;
            Box b{0.f, y, std::clamp(whole + 2.f * pad, 250.f * z, 1100.f), 44.f * z};
            b.x = (kW - b.w) / 2.f;
            clear(s, b, 1.f);
            card(c, b, 9.f, vhslate::kLine, a);
            const float cy = b.y + b.h / 2 - (t.progress >= 0.f ? 2.f : 0.f), room = (b.w - mid) / 2.f - pad - 14.f;
            if (!l.empty()) text(c, l, m.empty() && r.empty() ? b.x + b.w / 2 : b.x + pad, cy, px * 0.88f, ink(vhslate::kMint, a), m.empty() && r.empty() ? 1 : 0, m.empty() ? b.w - 2 * pad - (r.empty() ? 0.f : wide(r, px * 0.92f) + 14.f) : room);
            if (!m.empty()) text(c, m, b.x + b.w / 2, cy, px, ink(t.warn ? vhslate::kAmber : vhslate::kText, a), 1);
            if (!r.empty()) text(c, r, b.x + b.w - pad, cy, px * 0.92f, ink(vhslate::kText2, a), 2, m.empty() ? 0.f : room);
            if (t.progress >= 0.f) {
                const Box bar{b.x + pad, b.y + b.h - 8.f * z, b.w - 2 * pad, 3.f * z};
                box(c, bar, 1.5f, ink(vhslate::kLine, a));
                if (t.progress > 0.01f) box(c, {bar.x, bar.y, bar.w * std::min(1.f, t.progress), bar.h}, 1.5f, ink(t.warn ? vhslate::kAmber : vhslate::kMint, a));
            }
            y = b.y + b.h + 8.f;
            above_.push_back(b);
        }
        return y;
    }
    void drawInfos(const Canvas& c, const Scene& s) {
        const bool down = s.place == 0 || s.place == 4, right = s.place >= 3, middle = s.place == 2;
        const float z = s.size, w = 430.f * z, px = 20.f * z, small = 15.5f * z, pad = 17.f * z;
        float edge = down ? kInfoFloor : middle ? 230.f : 64.f;
        for (size_t k = notes_.size(); k-- > 0;) {  // the newest at the edge
            Note& n = notes_[k];
            if (n.kind != INFO || !n.on) continue;
            const float aw = n.amount.empty() ? 0.f : wide(n.amount, px * 1.05f) + 18.f * z;
            const std::string body = say(n, n.text) + (n.count > 1 ? "  \xC3\x97 " + std::to_string(n.count) : "");
            const auto ls = lines(body, w - 2 * pad - aw, px, 7);
            const float head = n.title.empty() ? 0.f : small * 1.5f, h = 2 * 12.f * z + head + static_cast<float>(ls.size()) * px * 1.36f;
            Box b{right ? kW - kEdge - w : middle ? (kW - w) / 2 : kEdge, down ? edge - h : edge, w, h};
            clear(s, b, down ? -1.f : 1.f);
            for (const Box& t : above_) if (meets(b, t, 5.f)) b.y = down ? t.y - 9.f - h : t.y + t.h + 9.f, clear(s, b, down ? -1.f : 1.f);
            if (b.y < 40.f || b.y + b.h > kH - 40.f) b.y = down ? edge - h : edge;  // no room at all: over a widget rather than nowhere
            edge = down ? b.y - 8.f : b.y + h + 8.f;
            if (ask_.id && meets(b, at_, 4.f)) continue;  // a question goes first; it waits under it
            if (n.y < 0.f || still_) n.y = b.y;
            n.y += (b.y - n.y) * (1.f - std::exp(-s.dt * 14.f));
            if (std::fabs(b.y - n.y) < 0.6f) n.y = b.y;
            const float a = soft(n.age) * std::clamp(n.left / 0.35f, 0.f, 1.f);
            b.y = n.y, b.x += (1.f - soft(n.age)) * (right ? 26.f : middle ? 0.f : -26.f);
            card(c, b, 9.f, vhslate::kLine, a);
            float y = b.y + 12.f * z;
            if (head > 0.f) text(c, say(n, n.title), b.x + pad, y + small * 0.62f, small, ink(vhslate::kText3, a), 0, w - 2 * pad - aw), y += head;
            for (const auto& l : ls) text(c, l, b.x + pad, y + px * 0.68f, px, ink(vhslate::kText, a)), y += px * 1.36f;
            if (aw > 0.f) text(c, n.amount, b.x + b.w - pad, b.y + b.h / 2, px * 1.05f, ink(amountTone(n.amount), a), 2);
        }
    }
    void drawAlarms(const Canvas& c, const Scene& s, float y) {
        for (Note& n : notes_) {
            if (n.kind != ALARM || !n.on) continue;
            const float z = s.size, px = 21.f * z, small = 15.5f * z, pad = 18.f * z, icon = 30.f * z;
            const uint32_t tone = n.error ? vhslate::kRed : vhslate::kAmber;
            const auto ls = lines(say(n, n.text), 700.f * z, px, 3);
            float longest = n.title.empty() ? 0.f : wide(say(n, n.title), small);
            for (const auto& l : ls) longest = std::max(longest, wide(l, px));
            const float head = n.title.empty() ? 0.f : small * 1.45f, w = longest + 2 * pad + icon + 14.f * z, h = 2 * 13.f * z + head + static_cast<float>(ls.size()) * px * 1.36f;
            Box b{(kW - w) / 2.f, y, w, h};
            clear(s, b, 1.f);
            y = b.y + h + 8.f;
            if (ask_.id && meets(b, at_, 4.f)) b.y = at_.y - h - 10.f;
            above_.push_back(b);
            const float a = soft(n.age) * std::clamp(n.left / 0.35f, 0.f, 1.f);
            b.y -= (1.f - soft(n.age)) * 16.f;
            card(c, b, 9.f, tone, a);
            const float cx = b.x + pad + icon / 2, cy = b.y + h / 2;
            box(c, {cx - icon / 2, cy - icon / 2, icon, icon}, icon / 2, ink(tone, a));
            text(c, "!", cx, cy, icon * 0.68f, ink(vhslate::kBg, a), 1);
            float ty = b.y + 13.f * z;
            const float tx = b.x + pad + icon + 14.f * z;
            if (head > 0.f) text(c, say(n, n.title), tx, ty + small * 0.62f, small, ink(tone, a)), ty += head;
            for (const auto& l : ls) text(c, l, tx, ty + px * 0.68f, px, ink(vhslate::kText, a)), ty += px * 1.36f;
        }
    }
    void drawReceipt(const Canvas& c, const Scene& s) {
        for (const Note& n : notes_) {
            if (n.kind != RECEIPT || !n.on) continue;
            const float z = s.size, px = 20.f * z;
            const auto ls = lines((n.title.empty() ? "" : say(n, n.title) + ": ") + say(n, n.text), 860.f * z, px, 3);
            float w = 0.f;
            for (const auto& l : ls) w = std::max(w, wide(l, px));
            w += 46.f * z;
            const float h = 20.f * z + static_cast<float>(ls.size()) * px * 1.36f;
            Box b{(kW - w) / 2.f, kLowFloor - h, w, h};
            if (!s.menu) {
                clear(s, b, -1.f);
                if (ask_.id && ask_.kind != CALL && meets(b, at_, 4.f)) b.y = at_.y - h - 12.f;
            } else if (s.menuHead) {  // over the page it covered the end of the list (2026-12-22)
                b.x = kW - 32.f - w, b.y = 90.f;
            } else {
                b.x = s.menuMid - w / 2, b.y = s.menuFloor - h;
            }
            const float a = soft(n.age) * std::clamp(n.left / 0.30f, 0.f, 1.f);
            card(c, b, std::min(h / 2, 22.f * z), n.error ? vhslate::kAmber : vhslate::kLineHot, a);
            float y = b.y + 10.f * z;
            for (const auto& l : ls) text(c, l, b.x + w / 2, y + px * 0.68f, px, ink(vhslate::kText, a), 1), y += px * 1.36f;
        }
    }
    void drawPrompt(const Canvas& c, const Scene& s) {
        const Prompt* p = activePrompt();
        if (!p) return;
        const float z = s.size, px = 20.f * z, a = soft(p->age), cap = keyWidth(s.use, px * 0.86f);
        const std::string t = say(p->text), r = say(p->right);
        Box b{0.f, 0.f, 12.f * z + cap + 13.f * z + wide(t, px) + (r.empty() ? 0.f : wide(r, px) + 20.f * z) + 18.f * z, 50.f * z};
        const bool there = p->seen && p->sx > 60.f && p->sx < kW - 60.f && p->sy > 60.f && p->sy < kH - 60.f;
        bool pointer = false;
        if (there) {
            pointer = p->sx + 24.f + b.w < kW - kEdge;
            b.x = pointer ? p->sx + 24.f : p->sx - 24.f - b.w, b.y = std::clamp(p->sy - b.h / 2, kEdge, kLowFloor - b.h);
            for (const Box& w : s.taken) if (meets(b, w, 4.f)) { pointer = false; clear(s, b, -1.f); break; }
        } else {
            b.x = (kW - b.w) / 2.f, b.y = kLowFloor - b.h;
            for (const Note& n : notes_) if (n.kind == RECEIPT && n.on) b.y -= 62.f * z;
            clear(s, b, -1.f);
        }
        if (pointer && c.poly) {
            const float m = b.y + b.h / 2, tri[6] = {(b.x - 11.f) / kW, m / kH, (b.x + 2.f) / kW, (m - 9.f) / kH, (b.x + 2.f) / kW, (m + 9.f) / kH};
            c.poly(tri, 3, ink(vhslate::kLine, a));
        }
        card(c, b, 9.f, vhslate::kLine, a);
        const float cy = b.y + b.h / 2;
        keycap(c, b.x + 12.f * z, cy, s.use, true, px * 0.86f, a);
        text(c, t, b.x + 12.f * z + cap + 13.f * z, cy, px, ink(vhslate::kText, a));
        if (!r.empty()) text(c, r, b.x + b.w - 18.f * z, cy, px, ink(vhslate::kText2, a), 2);
    }
    float bubbleWidth(const Ask& a) const {  // somebody only says something
        const float px = 20.f * size_;
        return std::clamp(std::max(wide(say(a.text), px), wide(say(a.name), px)) + 40.f * size_, 180.f, 420.f * size_);
    }
    // Everything on a question's panel, in its own coordinates; OUT gets each part, H the height.
    template <typename Out> void layout(const Ask& a, float w, bool wideOne, const Out& out, float* height) const {
        const float z = size_, in = 20.f * z;
        float y = 16.f * z;
        const bool ask = a.kind == DECIDE;
        const float big = ask ? 27.f * z : 21.f * z, px = 19.f * z;
        const auto put = [&](int what, Box at, const std::string& t, float size, uint32_t colour, int align = 0, int index = 0, const std::string& right = "") {
            Part p;
            p.what = static_cast<decltype(p.what)>(what), p.at = at, p.text = t, p.right = right, p.px = size, p.colour = colour, p.align = align, p.index = index;
            out(p);
        };
        float left = in;
        if (a.kind == CALL) {
            put(Part::MARKS, {in, y, 46.f * z, 46.f * z}, a.name.empty() ? "?" : say(a.name).substr(0, firstLetter(say(a.name))), 21.f * z, vhslate::kMint, 1, -2);
            left = in + 60.f * z;
        }
        const float sideW = a.side.empty() ? 0.f : wide(say(a.side), 16.5f * z), marksW = a.level >= 0 ? 5 * 14.f * z + 10.f * z : 0.f;
        if (!a.name.empty()) {
            put(Part::TEXT, {left, y, w - left - in - sideW - marksW - 12.f, big * 1.36f}, say(a.name), big, vhslate::kText);
            if (sideW > 0.f) put(Part::TEXT, {w - in - marksW, y, sideW, big * 1.36f}, say(a.side), 16.5f * z, toneOf(a.sideTone), 2);
            if (a.level >= 0) put(Part::MARKS, {w - in - 5 * 14.f * z, y + big * 0.68f - 4.f * z, 12.f * z, 7.f * z}, "", 0.f, toneOf(a.sideTone), 0, a.level);
            y += big * 1.36f + 4.f * z;
        }
        if (!a.text.empty())
            for (const auto& l : lines(say(a.text), w - left - in, px, ask ? 5 : 4)) put(Part::TEXT, {left, y, w - left - in, px * 1.4f}, l, px, vhslate::kText2), y += px * 1.4f;
        if (a.kind == CALL) {
            y = std::max(y, 16.f * z + 52.f * z) + 14.f * z;
            put(Part::BUTTON, {in, y, 0.f, 34.f * z}, say(a.options.empty() ? a.yes : a.options[0].text), 19.5f * z, vhslate::kText, 0, 0);
            if (a.options.size() > 1) put(Part::BUTTON, {in + (w - 2 * in) * 0.5f, y, 0.f, 34.f * z}, say(a.options[1].text), 19.5f * z, vhslate::kText, 0, 1);
            y += 34.f * z + 15.f * z;
            put(Part::BAR, {in, y, w - 2 * in, 4.f * z}, "", 0.f, vhslate::kMint);
            *height = y + 4.f * z + 13.f * z;
            return;
        }
        if (a.options.empty() && a.kind == TALK) { *height = y + 14.f * z; return; }
        y += 9.f * z;
        if (!a.options.empty()) {
            put(Part::RULE, {in, y, w - 2 * in, 1.4f}, "", 0.f, vhslate::kLine);
            y += 9.f * z;
            const int n = static_cast<int>(a.options.size()), cols = wideOne ? 2 : 1;
            const float rh = (ask ? 48.f : n > 6 && !wideOne ? 33.f : 42.f) * z, cw = (w - 20.f * z) / static_cast<float>(cols);
            for (int i = 0; i < n; ++i) {
                const Option& o = a.options[static_cast<size_t>(i)];
                put(Part::ROW, {10.f * z + cw * static_cast<float>(i % cols), y + rh * static_cast<float>(i / cols), cw, rh}, say(o.text), 19.5f * z,
                    !o.why.empty() ? vhslate::kText3 : o.danger ? vhslate::kRed : vhslate::kText, 0, i, say(o.right));
            }
            y += rh * static_cast<float>((n + cols - 1) / cols) + 8.f * z;
        }
        if (!a.note.empty()) {
            const auto ls = lines(say(a.note), w - 2 * in - 32.f * z, px, 3);
            const float h = 20.f * z + static_cast<float>(ls.size()) * px * 1.4f;
            put(Part::NOTE, {in, y + 4.f * z, w - 2 * in, h}, "", 0.f, vhslate::kAmber);
            float ty = y + 14.f * z;
            for (const auto& l : ls) put(Part::TEXT, {in + 16.f * z, ty, w, px * 1.4f}, l, px, vhslate::kAmber), ty += px * 1.4f;
            y += h + 14.f * z;
        }
        if (ask) {
            const float bh = 52.f * z, px2 = 20.f * z;
            const std::string price = chosen_ >= 0 && chosen_ < static_cast<int>(a.options.size()) ? say(a.options[static_cast<size_t>(chosen_)].right) : "";
            const std::string yes = say(a.yes) + (price.empty() ? "" : "  " + price), no = say(a.no);
            const float yw = std::max(200.f * z, wide(yes, px2) + 48.f * z), nw = std::max(140.f * z, wide(no, px2) + 48.f * z);
            y += 10.f * z;
            const int n = static_cast<int>(a.options.size());
            put(Part::BUTTON, {in, y, nw, bh}, no, px2, vhslate::kText, 0, n);
            put(Part::BUTTON, {w - in - yw, y, yw, bh}, yes, px2, vhslate::kInk, 0, n + 1);
            y += bh + 12.f * z;
        }
        put(Part::TEXT, {w / 2, y, w - 2 * in, 22.f * z}, hint(a), 15.f * z, vhslate::kText3, 1);
        *height = y + 22.f * z + 9.f * z;
    }
    std::string hint(const Ask& a) const {
        if (flashFor_ > 0.f && ask_.id == a.id && !flash_.empty()) return say(flash_);
        const int n = static_cast<int>(a.options.size());
        const std::string keys = n > 9 ? "1-0" : n > 1 ? "1-" + std::to_string(n) : n == 1 ? "1" : "";
        const std::string dot = "   \xC2\xB7   ";
        if (a.kind == DECIDE) return (keys.empty() ? "" : keys + " " + say("or click") + dot) + say("Enter confirms") + dot + say("Esc leaves");
        return keys + " " + say("or click") + dot + say("Esc or walking on closes");
    }
    static size_t firstLetter(const std::string& s) {
        size_t n = s.empty() ? 0 : 1;
        while (n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) ++n;
        return n;
    }
    void drawAsk(const Canvas& c, const Scene& s) {
        const float a = soft(age_), z = size_;
        const bool wideOne = ask_.kind == TALK && side_ == 3 && !ask_.options.empty();
        Box b = at_;
        if (ask_.kind == CALL) b.x += (1.f - a) * 30.f;
        else b.y += (1.f - a) * 12.f;
        hits_.clear();
        if (ask_.kind == TALK && s.person.seen && side_ < 3 && c.poly) {  // the bubble's pointer
            const float py = std::clamp(s.person.face.y + s.person.face.h * 0.3f, b.y + 24.f, b.y + b.h - 24.f);
            const float x = side_ == 1 ? b.x : b.x + b.w, d = side_ == 1 ? -1.f : 1.f;
            const float tri[6] = {(x + d * 14.f) / kW, py / kH, (x - d * 2.f) / kW, (py - 11.f) / kH, (x - d * 2.f) / kW, (py + 11.f) / kH};
            c.poly(tri, 3, ink(vhslate::kLine, a));
        }
        card(c, b, 11.f, vhslate::kLine, a);
        float h = 0.f;
        layout(ask_, b.w, wideOne, [&](const Part& p) {
            const Box r{b.x + p.at.x, b.y + p.at.y, p.at.w, p.at.h};
            const float cy = r.y + r.h / 2;
            switch (p.what) {
                case Part::TEXT: {
                    const bool warn = flashFor_ > 0.f && p.align == 1 && p.px < 16.f * z;
                    text(c, p.text, r.x, cy, warn ? p.px * 1.12f : p.px, ink(warn ? vhslate::kAmber : p.colour, a), p.align, p.at.w);
                    break;
                }
                case Part::RULE: c.rect(r.x / kW, r.y / kH, r.w / kW, r.h / kH, ink(p.colour, a)); break;
                case Part::MARKS:
                    if (p.index == -2) {
                        box(c, r, r.h / 2, ink(vhslate::kBg, a));
                        text(c, p.text, r.x + r.w / 2, cy, p.px, ink(p.colour, a), 1);
                    } else {
                        for (int i = 0; i < 5; ++i) box(c, {r.x + 14.f * z * static_cast<float>(i), r.y, r.w, r.h}, r.h / 2, ink(i <= p.index ? p.colour : vhslate::kLine, a));
                    }
                    break;
                case Part::NOTE:
                    box(c, r, 7.f, ink(vhslate::kAmber, 0.55f * a));
                    box(c, {r.x + 1.4f, r.y + 1.4f, r.w - 2.8f, r.h - 2.8f}, 6.f, ink(vhslate::kSurface, a));
                    break;
                case Part::BAR: {
                    const float limit = ask_.seconds > 0.f ? ask_.seconds : 20.f, left = std::clamp(1.f - idle_ / limit, 0.f, 1.f);
                    box(c, r, r.h / 2, ink(vhslate::kLine, a));
                    if (left > 0.01f) box(c, {r.x, r.y, r.w * left, r.h}, r.h / 2, ink(left < 0.25f ? vhslate::kAmber : p.colour, a));
                    break;
                }
                case Part::ROW: {
                    const bool on = p.index == (hot_ >= 0 && hot_ < rows() ? hot_ : mark_), done = ask_.kind == DECIDE && p.index == chosen_;
                    if (on || done) {
                        const Box f{r.x + 1.f, r.y + 2.f, r.w - 2.f, r.h - 4.f};
                        box(c, f, 7.f, ink(on ? vhslate::kMint : vhslate::kMintDim, a));
                        box(c, {f.x + 1.6f, f.y + 1.6f, f.w - 3.2f, f.h - 3.2f}, 6.f, ink(vhslate::kTint, a));
                    }
                    const float cap = 15.5f * z, kw = keycap(c, r.x + 11.f * z, cy, p.index == 9 ? "0" : std::to_string(p.index + 1), on || done, cap, a);
                    const float rw = p.right.empty() ? 0.f : wide(p.right, p.px * 0.92f) + 14.f * z, tx = r.x + 11.f * z + kw + 13.f * z;
                    text(c, p.text, tx, cy, p.px, ink(p.colour, a), 0, r.x + r.w - 14.f * z - rw - tx);
                    if (rw > 0.f) text(c, p.right, r.x + r.w - 14.f * z, cy, p.px * 0.92f, ink(vhslate::kText2, a), 2);
                    hits_.push_back({p.at, p.index});
                    break;
                }
                case Part::BUTTON: {
                    if (ask_.kind == CALL) {
                        const float kw = keycap(c, r.x, cy, p.index ? s.no : s.yes, p.index == 0, 17.f * z, a);
                        text(c, p.text, r.x + kw + 12.f * z, cy, p.px, ink(p.colour, a), 0, (b.w - 40.f * z) / 2 - kw - 20.f * z);
                        break;
                    }
                    const bool yes = p.index == rows() + 1, on = p.index == hot_ || (hot_ < 0 && p.index == mark_), ready = !yes || !rows() || chosen_ >= 0;
                    if (on) {
                        box(c, {r.x - 4.f, r.y - 4.f, r.w + 8.f, r.h + 8.f}, 11.f, ink(vhslate::kMint, a));
                        box(c, {r.x - 2.f, r.y - 2.f, r.w + 4.f, r.h + 4.f}, 9.5f, ink(vhslate::kSurface, a));
                    }
                    box(c, r, 8.f, ink(yes ? (ready ? vhslate::kMint : vhslate::kMintDim) : vhslate::kLineHot, a));
                    if (!yes) box(c, {r.x + 1.4f, r.y + 1.4f, r.w - 2.8f, r.h - 2.8f}, 7.f, ink(vhslate::kRaised, a));
                    text(c, p.text, r.x + r.w / 2, cy, p.px, ink(p.colour, a), 1);
                    hits_.push_back({p.at, p.index});
                    break;
                }
            }
        }, &h);
    }

    std::vector<Note> notes_;
    std::vector<TaskLine> tasks_;
    std::vector<Box> above_;  // this frame's job lines and warnings
    std::vector<Prompt> prompts_;
    std::deque<Ask> waiting_;
    std::deque<std::pair<std::string, float>> recent_;  // alarms of the last half minute
    Ask ask_;
    Box at_;
    std::vector<Hit> hits_;
    std::string flash_;
    float age_ = 0.f, idle_ = 0.f, guard_ = 0.f, badFor_ = 0.f, flashFor_ = 0.f, hiddenFor_ = 0.f, sinceAsk_ = 99.f, promptGuard_ = 0.f, size_ = 1.f, time_ = 1.f;
    int side_ = 0, mark_ = -1, hot_ = -1, chosen_ = -1, active_ = -1, lastId_ = 0, lastKind_ = 0;
    uint64_t lastWho_ = 0;
    bool still_ = false, hiddenNow_ = false;
};
}  // namespace vhnote

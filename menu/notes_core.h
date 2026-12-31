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
// How much of it stands on the screen at once, in which order and for how long is decided in notes_rules.h (2026-12-31): two notes at a
// time for results, news and warnings together, the rest waits, takes the place of an older one of its subject, or is only read in the list.
//
// Rules a question keeps, whatever a mod does:
//   - one question at a time; the others wait a little and are told "unseen" when their moment has passed,
//   - exactly one answer: the option's id, or none with the reason (closed, timeout, unseen, gone, scene, read),
//   - running out of time or Esc is never a yes; a dangerous option is never marked beforehand,
//   - nothing counts in the first quarter of a second.
// Lengths are pixels of a 1920 x 1080 screen; the canvas takes fractions.
//
// Two looks (row "Talk and message windows"): the small one that lets the game through (notes_small.h draws it, the places are here), and the one
// before it, drawn here and unchanged. Queue, keys and answers are the same for both, and so is the one hint for a key, drawPrompt().
#pragma once
#include "lang.h"
#include "launch_ui.h"
#include "notes_rules.h"
#include "panel_skin.h"

#include <deque>
#include <functional>
#include <utility>

namespace vhnote {

// "$49999 is held" -> "$49,999 is held": the mods write their sums as they come, the bank app and the cards have the comma.
inline std::string withCommas(std::string s) {
    for (size_t at = s.find('$'); at != std::string::npos; at = s.find('$', at + 1)) {
        size_t end = at + 1;
        while (end < s.size() && s[end] >= '0' && s[end] <= '9') ++end;
        for (size_t k = end; k > at + 4; k -= 3) s.insert(k - 3, 1, ',');
    }
    return s;
}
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
static_assert(RECEIPT == rules::kReceipt && INFO == rules::kInfo && ALARM == rules::kAlarm, "notes_rules.h counts the kinds as notes_core.h does");
struct Note {
    int kind = INFO;
    bool error = false;  // an alarm in red
    std::string title, text, amount;  // amount: at the right ("+ $250"); a minus sign makes it red
    float seconds = 0.f;              // 0: by the length of the text
    bool plain = false;               // the text is translated already (what notify() was given)
    int id = 0;                       // so that whoever told it can take it back: gone(), stands()
    float progress = -1.f, before = -1.f;  // 0 to 1: a bar under the text, and where it stood before
    std::string from;                 // who tells it: the folder of a mod, "" the menu. What one of them says about one thing (TITLE) takes one place
    bool background = false;          // its sender says that nobody has to see it now: it is read in the list of past notes
    // the queue's own
    int count = 1, rank = rules::NEWS, joined = 0;  // joined: older ones of its subject whose place it took
    bool cost = false;                // money is named in it: never left out
    float left = 0.f, age = 0.f, waited = 0.f, y = -1.f, x = -1.f;  // x: beside your own character (the small look), -1: not there
    bool on = false;
};
struct TaskLine {
    std::string key, left, mid, right;
    float progress = -1.f;  // 0 to 1: a thin bar under the line
    bool warn = false;      // the middle in amber (time runs out)
    float x = -1.f;         // as for a note
    float age = 0.f, fresh = 0.f;  // fresh: since it was last told; a line nobody tells any more goes by itself
};
struct Prompt {
    int id = 0;
    std::string text, right;
    std::function<void()> use;
    char key = 0;  // a key of its own instead of the use key: it stands below the other hint, and the game's own hint is no reason to hide it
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
struct Fact { std::string name, value; };  // of a decision: what it is about, "Money now   $ 420"
struct Ask {
    int id = 0, kind = TALK;
    std::string name, side, text, note;  // side: at the right of the name; note: an amber line (DECIDE)
    int sideTone = T_QUIET, level = -1;  // level 0 to 4: five small marks, how somebody feels about you
    std::string yes = "Yes", no = "Not now";  // CALL; DECIDE: the two buttons ("Confirm", "Leave")
    std::vector<Option> options;
    std::vector<Fact> facts;  // DECIDE: under the text, over the choice
    float seconds = 0.f;   // CALL and TALK: gone after that; 0: 20 s for a call, none for the others
    bool game = false;     // TALK about somebody of the street: the game's own two answers stand below (menu/notes.inc)
    bool keep = false;     // stays open after an answer (the talk menu): the owner changes it or closes it
    bool unasked = false;  // a mod asks by itself, not as the answer to a key, a row or a click of yours: a little longer nothing counts
    uint64_t who = 0;      // a question about the same person goes on in the same place
    std::function<void(const std::string& option, const std::string& why)> answer;
    float waited = 0.f;
};

constexpr size_t kRowsMost = 12;  // ten with a number, two more for the arrows and the mouse
// What stands in the key of a row, empty: it has none.
inline std::string rowKey(int row) { return row < 9 ? std::to_string(row + 1) : row == 9 ? "0" : ""; }
// Keys as the panels know them; menu/notes.inc turns the player's keys into these.
// The key of the game's phone is an arrow in the layers, and with the arrows one chooses an answer. While somebody only says something, and in the
// moment between two answers, the arrows are the game's, and out came the phone (2026-12-29). So from the first word of a talk until a moment
// after the last one the phone stays in the pocket. One that is out already is left alone.
struct TalkGuard {
    static constexpr uint64_t kAfter = 1500;  // ms
    uint64_t last = 0;
    bool keeps(bool talk, bool phoneOut, uint64_t now) {
        if (phoneOut) return last = 0, false;
        if (talk) last = now;
        return last && now - last <= kAfter;
    }
};
enum Key { K_1 = 1, K_10 = 10, K_UP = 20, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ESC, K_YES, K_NO, K_USE, K_OWN };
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
    Box phone;            // the phone in your hand and our apps, w 0: put away
    int place = 0;        // INFO: 0 bottom left, 1 top left, 2 top centre, 3 top right, 4 bottom right
    int show = 0;         // rules::Amount: 0 everything, 1 normal, 2 little. Never a question, a job line, a hint, a danger or money
    std::vector<Box> taken;  // widgets, minimap: never covered
    Person person;
    Box self;             // your own character: free if possible
    bool talk = false;    // the right click on somebody you look at, and where they are (px)
    float talkX = 0.f, talkY = 0.f;
    std::string yes = "J", no = "N", use = "E";  // the keys' names
    Prompt theirs;        // a hint of the game in our look: only drawn, its key stays the game's. No text: none
    // the small look: its colours and how solid its ground is (wear() sets both), how wide the window is for its height, and how much room there is
    // for a result beside the open window of a shop
    bool small = false;
    vhpanel::Skin skin{};
    float solid = 0.3f, wide = 16.f / 9.f, menuRoom = 860.f;
};
// The small look in the player's colours. SOLID: how solid the ground is, 0 to 1; High contrast keeps it dense.
template <class Colour> void wear(Scene& s, bool dark, Colour&& colour, float solid) {
    const vhpanel::Skin full = vhpanel::panelSkin(dark, colour);
    s.small = true, s.solid = std::clamp(vhpanel::strong(full) ? std::max(solid, vhpanel::kStrong) : solid, 0.f, 1.f), s.skin = vhpanel::seeThrough(full, s.solid);
}

// ---- the panels ---------------------------------------------------------------------------------------------------
constexpr float kW = 1920.f, kH = 1080.f, kEdge = 28.f;
constexpr float kInfoFloor = 822.f;   // the corner stacks end above the minimap
constexpr float kLowFloor = 908.f;    // nothing of ours in the subtitles' band below this, except a panel that has no other place
constexpr float kTopLine = 104.f;     // under the game's compass
constexpr float kGuard = 0.25f;

inline std::string say(const std::string& english) { return vhlang::tr(english); }
inline std::string say(const Note& n, const std::string& part) { return n.plain ? part : say(part); }
// Its small headline; "+2": two older ones of the same subject made room for it and are in the list of past notes.
inline std::string headOf(const Note& n) { return n.title.empty() || n.joined <= 0 ? say(n, n.title) : say(n, n.title) + "  +" + std::to_string(n.joined); }
inline rules::Subject subjectOf(const Note& n) { return {n.kind, &n.from, &n.title, n.cost, n.id != 0 || n.progress >= 0.f}; }
inline float wide(const std::string& s, float px) { return vhlaunchui::textWidth(s.c_str(), px / kH) * kW; }
inline std::vector<std::string> lines(const std::string& s, float width, float px, size_t most) {
    const auto one = [px](const std::string& t) { return vhlaunchui::textWidth(t.c_str(), px / kH); };
    auto out = vhlaunchui::wrap(vhfit::breakWide(s, width / kW, one), width / kW, px / kH);  // a word of a hundred letters ran out of the box (2026-12-25)
    if (out.size() > most) {
        out.resize(most);
        out.back() = vhfont::cutOpen(out.back(), px / kH * vhlaunchui::kAspect, width / kW);
    }
    return out;
}
}  // namespace vhnote
#include "notes_small.h"
namespace vhnote {

class Notes {
public:
    // ---- telling --------------------------------------------------------------------------------------------------
    // False: the same alarm was there less than half a minute ago.
    bool add(Note n) {
        if (n.text.empty() && n.title.empty()) return false;
        n.cost = rules::hasCost(n.title + " " + n.text, n.amount);
        n.rank = rules::rank(n.kind, n.background, false), n.joined = 0;
        if (n.kind == RECEIPT) {  // one at a time: the newest answer counts
            for (size_t i = 0; i < notes_.size();) {
                if (notes_[i].kind == RECEIPT) notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(i));
                else ++i;
            }
        }
        for (Note& o : notes_)
            if (o.kind == n.kind && o.title == n.title && o.text == n.text && o.amount == n.amount) {
                if (n.kind != ALARM) ++o.count;
                if (n.id) o.id = n.id;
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
        if (n.kind == INFO && !n.cost && !n.id && stoodLately(n)) n.rank = rules::BACKGROUND;  // the same words again say nothing new
        if (n.rank == rules::NEWS)  // news of one sender about one thing: the newest takes the turn of the one that still waits
            for (Note& o : notes_)
                if (!o.on && o.rank == rules::NEWS && rules::joins(subjectOf(o), subjectOf(n))) return takeOver(o, n), true;
        return push(std::move(n));
    }
    // One that was told with a number of its own: is it on the screen, and away with it before its time.
    bool stands(int id) const { return id && std::any_of(notes_.begin(), notes_.end(), [id](const Note& n) { return n.id == id && n.on && n.age > 0.f; }); }
    bool gone(int id) {
        const size_t before = notes_.size();
        if (id) notes_.erase(std::remove_if(notes_.begin(), notes_.end(), [id](const Note& n) { return n.id == id; }), notes_.end());
        return notes_.size() != before;
    }
    void task(const TaskLine& t) {
        for (TaskLine& o : tasks_)
            if (o.key == t.key) {
                const float age = o.age, x = o.x;
                o = t, o.age = age, o.x = x;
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
        if (a.options.size() > kRowsMost) a.options.resize(kRowsMost);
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
    Box panel() const { return ask_.id && !hiddenNow_ ? Box{at_.x * kW / wide_, at_.y, at_.w * kW / wide_, at_.h} : Box{}; }
    int marked() const { return mark_; }
    int chosen() const { return chosen_; }
    // Which keys belong to the panels now: 0 none, 1 all of them (a talk or a decision), 2 yes and no (a call).
    int takes() const { return !ask_.id || hiddenNow_ ? 0 : ask_.kind == CALL ? 2 : ask_.kind == TALK && ask_.options.empty() ? 0 : 1; }
    // The prompt whose key would be used now, or null.
    bool tookTheirs() { return std::exchange(theirsDrawn_, false); }  // the game's hint was drawn since the last question
    const Prompt* activePrompt() const { return promptAt(active_); }
    const Prompt* ownPrompt() const { return promptAt(own_); }  // the same of those with a key of their own

    // ---- one frame: time, keys, places ----------------------------------------------------------------------------
    // Where the windows of the small look stood in the last picture (px of a layout as high as 1080): for the tests.
    const std::vector<Box>& shown() const { return shown_; }
    float across() const { return wide_; }
    // Everything of it that stood in the last picture, 1920 wide, and what it is: for the pictures of your cars, which wait only for what lies
    // on the car. Not the question or talk that is open: that is panel().
    struct Lying { Box at; const char* what; std::string text; };
    const std::vector<Lying>& lying() const { return lying_; }
    void nothingDrawn() { lying_.clear(); }
    void tick(const Scene& scene, const Input& input) {
        if (scene.small != small_) {  // the look was changed while something is up: everything finds its place anew
            small_ = scene.small, at_ = Box{}, side_ = 0, badFor_ = 0.f;
            for (Note& n : notes_) n.x = n.y = -1.f;
            for (TaskLine& t : tasks_) t.x = -1.f;
        }
        wide_ = widthOf(scene), yes_ = scene.yes, no_ = scene.no;
        if (wide_ == kW) return step(scene, scene, input, input);
        Input in = input;
        if (in.mx >= 0.f) in.mx *= wide_ / kW;
        step(scene, stretched(scene), input, in);
    }

private:
    // S: as the small look sees it, in a layout as wide as the window is; WHOLE: always 1920 wide, for the hint.
    void step(const Scene& whole, const Scene& s, const Input& given, const Input& in) {
        hiddenNow_ = s.hidden || s.menu;
        still_ = s.still;
        time_ = s.time;
        size_ = s.size;
        tickNotes(s);
        for (TaskLine& t : tasks_) t.age += s.dt, t.fresh += s.hidden ? 0.f : s.dt;
        tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [](const TaskLine& t) { return t.fresh > 1.f; }), tasks_.end());
        tickAsk(s, in);
        tickPrompt(whole, given);
    }

public:
    void draw(const Canvas& c, const Scene& s) {
        lying_.clear();
        if (s.hidden) return;
        if (s.small) return drawSmall(c, s);
        if (!s.menu) {
            if (ask_.id && ask_.kind == DECIDE) c.rect(0.f, 0.f, 1.f, 1.f, ink(0x0B0F12, 0.35f * soft(age_)));
            above_.clear();
            const float below = drawTasks(c, s);
            drawAlarms(c, s, below);
            drawInfos(c, s);  // after them: news make room for a job line or a warning that reaches into their corner
            if (ask_.id) drawAsk(c, s);
            if (!ask_.id || ask_.kind == CALL) drawPrompt(c, s);  // a call takes only its two keys: the hint's key works on, so the hint stays
        }
        drawReceipt(c, s);
    }
    // The size a question's panel has (px), WIDE: the low one with two columns.
    Box sizeOf(const Ask& a, bool wideOne) const {
        if (small_) return small::shapeOf(a, size_, {yes_, no_}, chosen_, flashNow(a)).size;
        const float z = askSize(), w = a.kind == DECIDE ? 660.f * z : a.kind == CALL ? 440.f * z : wideOne ? 1020.f * z : a.options.empty() ? bubbleWidth(a) : 420.f * z;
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
    float stay(const Note& n) const { return rules::seconds(n.rank, n.title.size() + n.text.size(), n.seconds, n.id != 0) * time_; }
    // O goes on with the words of N: its turn, its seat and its place on the screen stay.
    void takeOver(Note& o, const Note& n) {
        o.text = n.text, o.amount = n.amount, o.seconds = n.seconds, o.plain = n.plain, o.error = n.error, o.background = n.background, o.rank = n.rank;
        o.count = 1, o.joined += 1 + n.joined, o.left = stay(o), o.age = 0.f;  // it comes up anew in its place: so one sees that it changed
        if (o.on) stoodNow(o);
    }
    static std::string wordsOf(const Note& n) { return n.title + "\n" + n.text; }
    void stoodNow(const Note& n) {  // these words are on the screen: for two minutes the same ones say nothing new
        if (n.kind != INFO) return;
        if (stood_.size() >= 32) stood_.pop_front();
        stood_.emplace_back(wordsOf(n), rules::kAgain);
    }
    bool stoodLately(const Note& n) const {
        const std::string key = wordsOf(n);
        return std::any_of(stood_.begin(), stood_.end(), [&key](const std::pair<std::string, float>& r) { return r.second > 0.f && r.first == key; });
    }
    Note* standing(const Note& n) {  // one of its subject that is on the screen
        for (Note& o : notes_)
            if (&o != &n && o.on && rules::joins(subjectOf(o), subjectOf(n))) return &o;
        return nullptr;
    }
    // Who stands, who waits and who is only read in the list: notes_rules.h decides, this keeps the times.
    void tickNotes(const Scene& s) {
        for (auto& r : recent_) r.second -= s.dt;
        for (auto& r : stood_) r.second -= s.dt;
        while (!stood_.empty() && stood_.front().second <= 0.f) stood_.pop_front();
        const bool later = s.quiet && !s.menu, question = ask_.id != 0 && !s.hidden && !s.menu;
        const auto waiting = [this] { return std::count_if(notes_.begin(), notes_.end(), [](const Note& n) { return n.kind == INFO && !n.on; }); };
        auto waits = waiting();
        for (size_t i = 0; i < notes_.size();) {
            Note& n = notes_[i];
            bool away = !n.on && !rules::shows(n.rank, s.show, n.cost, n.id != 0);  // not for the screen: the list of past notes has it
            if (!away && later && !n.on && n.kind == INFO && waits > 3) away = true;  // no time for news: the newest three wait
            if (!away && !n.on && n.rank == rules::NEWS)
                if (Note* const o = standing(n); o && o->age >= rules::readTime(o->title.size() + o->text.size()) * time_) takeOver(*o, n), away = true;  // it was read: the newer one in its place
            if (!away) { ++i; continue; }
            waits -= n.kind == INFO && !n.on;
            notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(i));
        }
        std::vector<rules::Seat> seats(notes_.size());
        for (size_t i = 0; i < notes_.size(); ++i) {
            const Note& n = notes_[i];
            seats[i].rank = n.rank, seats[i].on = n.on;
            // a result that stands runs out behind a scene; one of a subject that stands waits until that was read
            seats[i].may = n.kind == RECEIPT && n.on ? true : !s.hidden && !(s.menu && n.kind != RECEIPT) && (n.on || !standing(n));
        }
        rules::seat(seats, s.show, question, later);
        for (size_t i = 0; i < notes_.size(); ++i) {
            Note& n = notes_[i];
            if (n.on && !seats[i].on) {
                n.on = false, n.age = 0.f, n.waited = 0.f;  // it comes again afterwards ...
                if (seats[i].may && n.left < rules::kRead * time_) n.left = 0.f;  // ... unless it made room with nearly all of its time behind it
            } else if (!n.on && seats[i].on) {
                n.on = true, n.age = 0.f;
                stoodNow(n);
            }
        }
        waits = waiting();
        const bool heldBack = later || s.menu || question;
        for (size_t i = 0; i < notes_.size();) {
            Note& n = notes_[i];
            if (n.on) {
                n.age += s.dt;
                // others wait, or it is no time for news: a little faster, once there was time to read it
                n.left -= s.dt * (n.kind == INFO && n.age > rules::kRead && (waits > 0 || later) ? 2.f : 1.f);
            } else {
                if (!s.hidden || n.kind == RECEIPT) n.waited += s.dt;  // a loading screen or a scene does not use up its time
            }
            if (n.left <= 0.f || (!n.on && n.waited > rules::patience(n.rank, heldBack))) { notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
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
        // One that comes up by itself is not answered by the key you were just pressing for the game (notes_rules.h).
        age_ = goesOn ? 1.f : 0.f, idle_ = 0.f, guard_ = rules::guard(!ask_.unasked || goesOn || sinceAsk_ < 1.f || sinceUse_ < 1.f || ask_.kind == CALL), chosen_ = hot_ = -1, flash_.clear(), badFor_ = 0.f;
        if (!goesOn) at_ = Box{}, side_ = 0;
        mark_ = -1;
        if (ask_.kind != CALL)
            for (size_t i = 0; i < ask_.options.size(); ++i)
                if (!ask_.options[i].danger && ask_.options[i].why.empty()) { mark_ = static_cast<int>(i); break; }
        if (ask_.kind == DECIDE && ask_.options.empty()) mark_ = 0;  // 0: leave, 1: confirm
        place(s, true, false);
    }
    void tickAsk(const Scene& s, const Input& in) {
        sinceAsk_ += s.dt, sinceUse_ += s.dt;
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
        const int all = n + (ask_.kind == DECIDE ? 2 : 0), step = ask_.kind == TALK && side_ == 3 && !small_ ? 2 : 1;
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
    static bool nextTo(const Box& face, const Box& b, int side) { return (side == 1 ? b.x - face.x - face.w : face.x - b.x - b.w) < 40.f; }
    Box beside(const Scene& s, const Box& size, int side) const {
        const Box& f = s.person.face;
        Box b = size;
        b.x = side == 1 ? f.x + f.w + 26.f : f.x - 26.f - b.w;
        b.y = std::clamp(f.y + f.h * 0.5f - b.h * 0.42f, 40.f, std::max(40.f, kLowFloor - b.h));
        // You stand there yourself: on the other side of you. It lay on the back of your head (picture 133 of 2026-12-26).
        if (s.self.ok() && meets(b, s.self)) {
            const float past = side == 1 ? s.self.x + s.self.w + 14.f : s.self.x - 14.f - b.w;
            if (past >= kEdge && past + b.w <= kW - kEdge) b.x = past;
        }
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
        if (small_) return placeSmall(s, first, mouseOver);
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
            bool goodFree = false;
            for (const int side : {rightFirst ? 1 : 2, rightFirst ? 2 : 1}) {
                const Box b = beside(s, narrow, side);
                if (blocked(s, b)) continue;
                const bool free = !meets(b, s.self);  // your own character stays free as well
                if (free && nextTo(f, b, side)) return side;
                if (!good || (free && !goodFree)) good = side, goodFree = free;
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
    // ---- the small look: where it stands --------------------------------------------------------------------------------
    // Beside whom it is about, never over their face and never over your own character. The layout is as wide as the window is for its height.
    enum { RIGHT = 1, LEFT = 2, LOW = 3, FIXED = 4, RIGHT_OF_YOU = 5, LEFT_OF_YOU = 6, RIGHT_EDGE = 7, LEFT_EDGE = 8 };
    static float widthOf(const Scene& s) { return s.small ? kW / small::windowScale(s.wide) : kW; }
    static Scene stretched(Scene s) {
        const float k = widthOf(s) / kW;
        for (Box* const b : {&s.phone, &s.person.face, &s.self}) b->x *= k, b->w *= k;
        for (Box& t : s.taken) t.x *= k, t.w *= k;
        s.menuMid *= k, s.menuRoom *= k, s.talkX *= k;
        return s;
    }
    struct Lane { float mid, room; };  // where a line of the middle stands, and how wide it may be
    static Box body(const Scene& s) { return {s.self.x, s.self.y, s.self.w, s.self.h * 2.f}; }  // SELF reaches from the head to the hips
    std::string flashNow(const Ask& a) const { return flashFor_ > 0.f && ask_.id == a.id ? flash_ : std::string(); }
    // How much is in the way there: 0 nothing, 1 a widget, the phone or the rest of the person, 2 your own character, 4 the face, 8 it leaves the picture.
    int inTheWay(const Scene& s, const Box& b) const {
        int bad = 0;
        if (b.x < kEdge - 1.f || b.x + b.w > wide_ - kEdge + 1.f || b.y < kEdge - 1.f || b.y + b.h > kH - kEdge + 1.f) bad |= 8;
        const Box& f = s.person.face;
        if (s.person.seen && meets(b, f, 8.f)) bad |= 4;
        else if (s.person.seen && meets(b, {f.x, f.y, f.w, f.h * 2.f})) bad |= 1;
        if (meets(b, body(s), 6.f)) bad |= 2;
        for (const Box& t : s.taken) if (meets(b, t, 6.f)) bad |= 1;
        return meets(b, s.phone, 6.f) ? bad | 1 : bad;
    }
    // The best place at that side: as high as whom it is about, else a little higher or lower.
    Box spotSmall(const Scene& s, Box b, int side, int* bad) const {
        const Box &f = s.person.face, me = body(s);
        const bool near_ = s.person.seen && ask_.kind != CALL;
        float y = near_ ? f.y + f.h * 0.5f - b.h * 0.42f : ask_.kind == CALL ? 620.f : me.ok() ? me.y + me.h * 0.26f - b.h * 0.3f : kH * 0.44f - b.h / 2;
        switch (side) {
            case RIGHT: b.x = f.x + f.w + 22.f; break;
            case LEFT: b.x = f.x - 22.f - b.w; break;
            case RIGHT_OF_YOU: b.x = me.x + me.w + 18.f; break;
            case LEFT_OF_YOU: b.x = me.x - 18.f - b.w; break;
            case RIGHT_EDGE: b.x = wide_ - kEdge - b.w; break;
            case LEFT_EDGE: b.x = kEdge; break;
            case FIXED: b.x = (wide_ - b.w) / 2.f; break;
            default: b.x = (wide_ - b.w) / 2.f, y = kLowFloor + 20.f - b.h; break;
        }
        const float low = std::max(40.f, (side == LOW ? kLowFloor + 20.f : kH - kEdge) - b.h);
        const Box* const by = side == RIGHT || side == LEFT ? &f : side == RIGHT_OF_YOU || side == LEFT_OF_YOU ? &s.self : nullptr;
        Box best = b;
        int least = 99;
        for (const float d : {0.f, -50.f, 50.f, -100.f, 100.f, -160.f, 160.f, -230.f, 230.f, -310.f, 310.f, -400.f, 400.f, -520.f, 520.f}) {
            b.y = std::clamp(y + d, 40.f, low);
            if (by && (b.y + b.h < by->y + by->h * 0.3f || b.y > by->y + by->h * 1.2f)) continue;  // that would not be beside them any more
            const int is = inTheWay(s, b);
            if (is < least) best = b, least = is;
            if (!is) break;
        }
        if (bad) *bad = least;
        return best;
    }
    int bestSmall(const Scene& s, const Box& size) const {
        const Box &f = s.person.face, me = body(s);
        std::vector<int> sides;
        const auto pair = [&](int right, int left, bool rightFirst) { sides.push_back(rightFirst ? right : left), sides.push_back(rightFirst ? left : right); };
        const bool person = s.person.seen && ask_.kind != CALL;
        const bool youLeft = me.ok() && me.x + me.w / 2 < f.x + f.w / 2;  // the room up to you, or to the edge
        if (person) pair(RIGHT, LEFT, (me.ok() && !youLeft ? me.x : wide_) - f.x - f.w >= f.x - (youLeft ? me.x + me.w : 0.f));
        if (ask_.kind == CALL) sides = {RIGHT_EDGE, LEFT_EDGE};
        else {
            if (me.ok()) pair(RIGHT_OF_YOU, LEFT_OF_YOU, person ? f.x + f.w / 2 >= me.x + me.w / 2 : wide_ - me.x - me.w >= me.x);
            else if (!person) sides.push_back(ask_.kind == DECIDE ? FIXED : LOW);
            pair(RIGHT_EDGE, LEFT_EDGE, person ? f.x + f.w / 2 >= wide_ / 2 : true);
            sides.push_back(LOW);
        }
        int pick = sides[0], least = 99;
        for (const int side : sides) {
            int bad = 0;
            spotSmall(s, size, side, &bad);
            if (bad < least) pick = side, least = bad;
            if (!bad) break;
        }
        return pick;
    }
    void placeSmall(const Scene& s, bool first, bool mouseOver) {
        const Box size = sizeOf(ask_, false);
        if (first || !at_.ok()) {
            if (!first || !side_) side_ = bestSmall(s, size);
            const Box b = spotSmall(s, size, side_, nullptr);
            if (!at_.ok()) at_ = b;
            at_.w = b.w, at_.h = b.h;
            return;
        }
        at_.w = size.w, at_.h = size.h;
        at_.y = std::clamp(at_.y, kEdge, std::max(kEdge, kH - kEdge - at_.h));  // it has grown
        const int here = inTheWay(s, at_);
        if (mouseOver && !(here & ~1)) return;  // you are about to click: it stands still
        const bool person = side_ == RIGHT || side_ == LEFT;
        int bad = 0;
        Box now = spotSmall(s, size, side_, &bad);
        if (!person && !here) now = at_, bad = 0;  // it follows a person, not every step of your own
        const bool lost = person ? !s.person.seen : (side_ == RIGHT_OF_YOU || side_ == LEFT_OF_YOU) && !s.self.ok(), back = !person && s.person.seen && ask_.kind != CALL && bestSmall(s, size) <= LEFT;
        badFor_ = bad || lost || back ? badFor_ + s.dt : 0.f;
        if (badFor_ > (back && !bad && !lost ? 1.5f : 0.5f)) {
            badFor_ = 0.f;
            const int side = bestSmall(s, size);
            if (side != side_) {
                side_ = side, at_ = spotSmall(s, size, side_, nullptr), age_ = std::min(age_, 0.06f);  // it appears there anew instead of flying across the picture
                return;
            }
        }
        if (lost) return;
        const float k = still_ ? 1.f : 1.f - std::exp(-s.dt * 9.f);
        at_.x += (now.x - at_.x) * k, at_.y += (now.y - at_.y) * k;
        if (std::fabs(now.x - at_.x) < 0.6f) at_.x = now.x;
        if (std::fabs(now.y - at_.y) < 0.6f) at_.y = now.y;
    }
    // Something of the middle stands beside your own character instead of across it, and clear of the open question and of what is there already.
    // HELD: the way it stepped aside in the frame before (-1: not at all), so that it does not change its mind with every breath of yours.
    // False: there is no such place at this height.
    bool stepAside(const Scene& s, Box& b, float& held, bool question) const {
        const Box me = body(s), &q = at_;
        const bool ask = question && ask_.id != 0;
        const auto clean = [&](const Box& t) {
            if (t.x < 12.f || t.x + t.w > wide_ - 12.f || t.y < kEdge || t.y + t.h > kH - 8.f) return false;
            if (meets(t, me, 4.f) || meets(t, s.phone, 6.f) || (ask && meets(t, q, 4.f))) return false;
            for (const Box& o : above_) if (meets(t, o, 3.f)) return false;
            return true;
        };
        const bool roomRight = wide_ - me.x - me.w >= me.x;
        const float right = me.x + me.w + 14.f, left = me.x - 14.f - b.w;
        const float xs[] = {held, b.x, roomRight ? right : left, roomRight ? left : right, q.x - 12.f - b.w, q.x + q.w + 12.f};
        const float ys[] = {b.y, q.y - b.h - 10.f, q.y + q.h + 10.f};
        for (int iy = 0; iy < (ask ? 3 : 1); ++iy)
            for (int ix = 0; ix < (ask ? 6 : 4); ++ix) {
                Box t{xs[ix], ys[iy], b.w, b.h};
                if (ix == 0) {  // where it stood, unless its own place is free again with some room to spare
                    if (held < 0.f || clean({b.x - 24.f, t.y, b.w + 48.f, b.h})) continue;
                } else if (ix > 1 && ix < 4 && !me.ok()) continue;
                if (!clean(t)) continue;
                held = ix == 1 ? -1.f : t.x, b = t;
                return true;
            }
        return held = -1.f, false;
    }
    Lane laneSmall(const Scene& s) const {  // the middle, or beside the phone while that is out
        const Box& p = s.phone;
        if (p.w <= 0.f || p.x > wide_ * 0.62f || p.x + p.w < wide_ * 0.38f) return {wide_ / 2.f, wide_ - 2.f * kEdge};
        const float left = p.x - 2.f * kEdge, right = wide_ - p.x - p.w - 2.f * kEdge;
        return left >= right ? Lane{kEdge + left / 2.f, left} : Lane{wide_ - kEdge - right / 2.f, right};
    }
    // ---- and how it is drawn
    void drawSmall(const Canvas& real, const Scene& whole) {
        const bool other = wide_ != kW;
        shown_.clear();
        vhlaunchui::Fit f;
        f.kx = kW / wide_;
        {
            const vhlaunchui::Fitting fit(real, f);
            const Canvas& c = other ? fit.fitted : real;
            const Scene narrow = other ? stretched(whole) : Scene{};
            const Scene& s = other ? narrow : whole;
            if (!s.menu) {
                above_.clear();
                drawTop(c, s);
                drawNews(c, s);
                if (ask_.id) drawQuestion(c, s);
            }
            drawResult(c, s);
        }
        if (!whole.menu && (!ask_.id || ask_.kind == CALL)) drawPrompt(real, whole);  // as above: as long as its key works
    }
    small::Brush brush(const Canvas& c, const Scene& s, float seen) const { return {c, s.skin, s.solid, seen}; }
    float leaving(const Note& n) const { return soft(n.age) * std::clamp(n.left / 0.35f, 0.f, 1.f); }
    void lies(const Box& b, const char* what, const std::string& text, bool stretched_ = false) {  // STRETCHED_: in the layout of the small look
        const float k = stretched_ ? kW / wide_ : 1.f;
        lying_.push_back({{b.x * k, b.y, b.w * k, b.h}, what, text});
    }
    void drawTop(const Canvas& c, const Scene& s) {  // jobs, then warnings
        const float z = s.size;
        const Lane way = laneSmall(s);
        float y = kTopLine;
        const auto stand = [&](Box b, float& held) {
            b.x = way.mid - b.w / 2.f, b.y = y;
            clear(s, b, 1.f);
            stepAside(s, b, held, true);
            y = std::max(y, b.y + b.h + 7.f);
            above_.push_back(b), shown_.push_back(b);
            return b;
        };
        int n = 0;
        for (TaskLine& t : tasks_) {
            if (++n > 2) break;
            const small::Job o = small::jobOf(t, z, std::min(640.f * z, way.room));
            const Box at = stand(o.size, t.x);
            lies(at, "the job line", t.left.empty() ? t.mid : t.left, true);
            small::draw(brush(c, s, soft(t.age)), t, o, at, z);
        }
        for (Note& a : notes_) {
            if (a.kind != ALARM || !a.on) continue;
            const small::Notice o = small::noticeOf(a, z, std::min(500.f * z, way.room));
            Box b = stand(o.size, a.x);
            lies(b, "the warning", a.title.empty() ? a.text : a.title, true);
            b.y -= (1.f - soft(a.age)) * 14.f;
            small::draw(brush(c, s, leaving(a)), a, o, b, z);
        }
    }
    void drawNews(const Canvas& c, const Scene& s) {
        const bool down = s.place == 0 || s.place == 4, right = s.place >= 3, middle = s.place == 2;
        const float z = s.size, dir = down ? -1.f : 1.f;
        float edge = down ? kInfoFloor : middle ? 230.f : 64.f;
        for (size_t i = notes_.size(); i-- > 0;) {  // the newest at the edge
            Note& n = notes_[i];
            if (n.kind != INFO || !n.on) continue;
            const small::Notice o = small::noticeOf(n, z, small::kTalkW * z);
            const float h = o.size.h, w = o.size.w;
            Box b{right ? wide_ - kEdge - w : middle ? (wide_ - w) / 2 : kEdge, down ? edge - h : edge, w, h};
            if (meets(b, s.phone, 6.f)) b.x = right ? s.phone.x - 14.f - w : s.phone.x + s.phone.w + 14.f;
            b.x = std::clamp(b.x, kEdge, wide_ - kEdge - w);
            clear(s, b, dir);
            for (const Box& t : above_) if (meets(b, t, 5.f)) b.y = down ? t.y - 9.f - h : t.y + t.h + 9.f, clear(s, b, dir);
            if (b.y < 40.f || b.y + h > kH - 40.f) b.y = down ? edge - h : edge;  // no room at all: over a widget rather than nowhere
            Box free = b;
            for (int tries = 1; tries < 17 && !stepAside(s, free, n.x, false); ++tries) free.y = b.y + dir * 24.f * static_cast<float>(tries);
            if (meets(free, body(s), 4.f)) continue;  // no place without covering you: it waits, as it does for a question
            b = free;
            edge = down ? b.y - 7.f : b.y + h + 7.f;
            if (ask_.id && meets(b, at_, 4.f)) continue;  // a question goes first; it waits under it
            above_.push_back(b);
            if (n.y < 0.f || still_) n.y = b.y;
            n.y += (b.y - n.y) * (1.f - std::exp(-s.dt * 14.f));
            if (std::fabs(b.y - n.y) < 0.6f) n.y = b.y;
            b.y = n.y, shown_.push_back(b), lies(b, "the message", n.title.empty() ? n.text : n.title, true), b.x += (1.f - soft(n.age)) * (right ? 22.f : middle ? 0.f : -22.f);
            small::draw(brush(c, s, leaving(n)), n, o, b, z);
        }
    }
    void drawResult(const Canvas& c, const Scene& s) {
        for (Note& n : notes_) {
            if (n.kind != RECEIPT || !n.on) continue;
            const float z = s.size;
            const Lane way = laneSmall(s);
            const small::Notice o = small::noticeOf(n, z, std::min(520.f * z, !s.menu ? way.room : s.menuHead ? 860.f : s.menuRoom));
            Box b = o.size;
            if (!s.menu) {
                b.x = way.mid - b.w / 2.f, b.y = kLowFloor - b.h;
                clear(s, b, -1.f);
                stepAside(s, b, n.x, true);
            } else if (s.menuHead) {  // the menu's page: beside its title
                b.x = wide_ - 32.f - b.w, b.y = 90.f;
            } else {  // a studio, or the window of a shop: its free place
                b.x = std::clamp(s.menuMid - b.w / 2, 12.f, std::max(12.f, wide_ - 12.f - b.w)), b.y = s.menuFloor - b.h;
                const Box me = body(s);
                if (me.ok() && meets(b, me, 4.f))  // beside you, as long as that is still in the free place
                    for (const float x : {me.x + me.w + 14.f, me.x - 14.f - b.w})
                        if (x >= std::max(12.f, s.menuMid - s.menuRoom / 2) && x + b.w <= std::min(wide_ - 12.f, s.menuMid + s.menuRoom / 2)) { b.x = x; break; }
            }
            shown_.push_back(b), lies(b, "the message", n.title.empty() ? n.text : n.title, true);
            small::draw(brush(c, s, leaving(n)), n, o, b, z);
        }
    }
    void drawQuestion(const Canvas& c, const Scene& s) {
        const float a = soft(age_), z = size_;
        const small::Keys keys{yes_, no_};
        const small::Shape o = small::shapeOf(ask_, z, keys, chosen_, flashNow(ask_));
        const small::Brush p = brush(c, s, a);
        Box b = at_;
        shown_.push_back(b);
        if (ask_.kind == CALL) b.x += (1.f - a) * 26.f;
        else b.y += (1.f - a) * 10.f;
        if (s.person.seen && (side_ == RIGHT || side_ == LEFT) && c.poly && nextTo(s.person.face, at_, side_)) {  // it points at whom it belongs to
            const float py = std::clamp(s.person.face.y + s.person.face.h * 0.3f, b.y + 20.f, std::max(b.y + 20.f, b.y + b.h - 20.f));
            const float x = side_ == RIGHT ? b.x : b.x + b.w, d = side_ == RIGHT ? -1.f : 1.f;
            const float tri[6] = {(x + d * 11.f) / kW, py / kH, x / kW, (py - 8.f) / kH, x / kW, (py + 8.f) / kH};
            c.poly(tri, 3, p.faint(vhlaunchui::seen(s.skin.bar, 0xD8u)));
        }
        hits_.clear();
        for (const auto* const rows : {&o.rows, &o.buttons}) for (const small::Row& r : *rows) hits_.push_back({r.at, r.what});
        const float limit = small::limitOf(ask_);
        small::draw(p, ask_, o, b, z, keys, {hot_, mark_, chosen_, limit > 0.f ? std::clamp(1.f - idle_ / limit, 0.f, 1.f) : 1.f});
    }

    const Prompt* promptAt(int i) const { return i >= 0 && i < static_cast<int>(prompts_.size()) ? &prompts_[static_cast<size_t>(i)] : nullptr; }
    void tickPrompt(const Scene& s, const Input& in) {
        const int was = activePrompt() ? activePrompt()->id : 0, wasOwn = ownPrompt() ? ownPrompt()->id : 0;
        active_ = own_ = -1;
        if (s.hidden || s.menu || (ask_.id && ask_.kind != CALL)) return;
        for (size_t i = 0; i < prompts_.size(); ++i) {
            if (!prompts_[i].near_ || (!prompts_[i].key && s.gamePrompt)) continue;
            int& best = prompts_[i].key ? own_ : active_;
            if (best < 0 || prompts_[i].dist < prompts_[static_cast<size_t>(best)].dist) best = static_cast<int>(i);
        }
        if (active_ < 0 && own_ < 0) return;
        promptGuard_ = std::max(0.f, promptGuard_ - s.dt);
        const auto pressed = [&](int at, int before, int key) {
            if (at < 0) return false;
            Prompt& p = prompts_[static_cast<size_t>(at)];
            p.age = p.id == before ? p.age + s.dt : 0.f;
            if (p.age < kGuard || promptGuard_ > 0.f || std::find(in.keys.begin(), in.keys.end(), key) == in.keys.end()) return false;
            promptGuard_ = 0.6f, sinceUse_ = 0.f;
            if (const auto use = p.use) use();  // last: it may take the prompt away
            return true;
        };
        if (!pressed(active_, was, K_USE)) pressed(own_, wasOwn, K_OWN);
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
    static float keycap(const Canvas& c, float x, float yMid, const std::string& key, bool on, float px, float a) {
        const float h = px * 1.62f, w = std::max(h, wide(key, px) + px * 0.95f);
        const Box b{x, yMid - h / 2, w, h};
        box(c, b, 5.f, ink(on ? vhslate::kMint : vhslate::kLineHot, a));
        if (!on) box(c, {b.x + 1.3f, b.y + 1.3f, b.w - 2.6f, b.h - 2.6f}, 4.f, ink(vhslate::kBg, a));
        text(c, key, x + w / 2, yMid, px, ink(on ? vhslate::kInk : vhslate::kText, a), 1);
        return w;
    }
    static float keyWidth(const std::string& key, float px) { return std::max(px * 1.62f, wide(key, px) + px * 0.95f); }
    static uint32_t amountTone(const std::string& s) { return s.find('-') != std::string::npos || s.find("\xE2\x88\x92") != std::string::npos ? vhslate::kRed : vhslate::kMint; }

    // Where a line of the middle stands: in the middle of the screen, or beside the phone while that is out (it lay across it, 2026-12-25).
    static Lane lane(const Scene& s) {
        const Box& p = s.phone;
        if (p.w <= 0.f || p.x > kW * 0.62f || p.x + p.w < kW * 0.38f) return {kW / 2.f, kW - 2.f * kEdge};
        const float left = p.x - 2.f * kEdge, right = kW - p.x - p.w - 2.f * kEdge;
        return left >= right ? Lane{kEdge + left / 2.f, left} : Lane{kW - kEdge - right / 2.f, right};
    }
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
            const Lane way = lane(s);
            Box b{0.f, y, std::min(std::clamp(whole + 2.f * pad, 250.f * z, 1100.f), way.room), 44.f * z};
            b.x = way.mid - b.w / 2.f;
            clear(s, b, 1.f);
            lies(b, "the job line", t.left.empty() ? t.mid : t.left);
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
            const auto ls = lines(body, w - 2 * pad - aw, px, rules::rowsMost(INFO));
            const float head = n.title.empty() ? 0.f : small * 1.5f, bar = n.progress >= 0.f ? 12.f * z : 0.f, h = 2 * 12.f * z + head + static_cast<float>(ls.size()) * px * 1.36f + bar;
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
            lies(b, "the message", n.title.empty() ? n.text : n.title);
            card(c, b, 9.f, vhslate::kLine, a);
            float y = b.y + 12.f * z;
            if (head > 0.f) text(c, headOf(n), b.x + pad, y + small * 0.62f, small, ink(vhslate::kText3, a), 0, w - 2 * pad - aw), y += head;
            for (const auto& l : ls) text(c, l, b.x + pad, y + px * 0.68f, px, ink(vhslate::kText, a)), y += px * 1.36f;
            if (aw > 0.f) text(c, n.amount, b.x + b.w - pad, b.y + b.h / 2, px * 1.05f, ink(amountTone(n.amount), a), 2);
            if (bar > 0.f) {
                const Box line{b.x + pad, b.y + b.h - 15.f * z, b.w - 2 * pad, 5.f * z};
                const auto fill = [&](float to, uint32_t rgb) { if (to > 0.01f) c.rect(line.x / kW, line.y / kH, line.w * std::min(1.f, to) / kW, line.h / kH, ink(rgb, a)); };
                fill(1.f, vhslate::kLine), fill(std::max(n.progress, n.before), n.before > n.progress ? vhslate::kRed : vhslate::kMint);
                if (n.before >= 0.f) fill(std::min(n.progress, n.before), vhslate::kText2);
            }
        }
    }
    void drawAlarms(const Canvas& c, const Scene& s, float y) {
        for (Note& n : notes_) {
            if (n.kind != ALARM || !n.on) continue;
            const float z = s.size, px = 21.f * z, small = 15.5f * z, pad = 18.f * z, icon = 30.f * z;
            const uint32_t tone = n.error ? vhslate::kRed : vhslate::kAmber;
            const Lane way = lane(s);
            const auto ls = lines(say(n, n.text), std::min(700.f * z, way.room - 2 * pad - icon - 14.f * z), px, 3);
            float longest = n.title.empty() ? 0.f : wide(say(n, n.title), small);
            for (const auto& l : ls) longest = std::max(longest, wide(l, px));
            const float head = n.title.empty() ? 0.f : small * 1.45f, w = longest + 2 * pad + icon + 14.f * z, h = 2 * 13.f * z + head + static_cast<float>(ls.size()) * px * 1.36f;
            Box b{way.mid - w / 2.f, y, w, h};
            clear(s, b, 1.f);
            y = b.y + h + 8.f;
            if (ask_.id && meets(b, at_, 4.f)) b.y = at_.y - h - 10.f;
            above_.push_back(b);
            const float a = soft(n.age) * std::clamp(n.left / 0.35f, 0.f, 1.f);
            b.y -= (1.f - soft(n.age)) * 16.f;
            lies(b, "the warning", n.title.empty() ? n.text : n.title);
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
            const Lane way = lane(s);
            const auto ls = lines((n.title.empty() ? "" : say(n, n.title) + ": ") + say(n, n.text), std::min(860.f * z, way.room - 46.f * z), px, 3);
            float w = 0.f;
            for (const auto& l : ls) w = std::max(w, wide(l, px));
            w += 46.f * z;
            const float h = 20.f * z + static_cast<float>(ls.size()) * px * 1.36f;
            Box b{way.mid - w / 2.f, kLowFloor - h, w, h};
            if (!s.menu) {
                clear(s, b, -1.f);
                if (ask_.id && ask_.kind != CALL && meets(b, at_, 4.f)) b.y = at_.y - h - 12.f;
            } else if (s.menuHead) {  // over the page it covered the end of the list (2026-12-22)
                b.x = kW - 32.f - w, b.y = 90.f;
            } else {
                b.x = std::clamp(s.menuMid - w / 2, 12.f, std::max(12.f, kW - 12.f - w)), b.y = s.menuFloor - h;
            }
            const float a = soft(n.age) * std::clamp(n.left / 0.30f, 0.f, 1.f);
            lies(b, "the message", n.title.empty() ? n.text : n.title);
            card(c, b, std::min(h / 2, 22.f * z), n.error ? vhslate::kAmber : vhslate::kLineHot, a);
            float y = b.y + 10.f * z;
            for (const auto& l : ls) text(c, l, b.x + w / 2, y + px * 0.68f, px, ink(vhslate::kText, a), 1), y += px * 1.36f;
        }
    }
public:
    // How a hint looks, wherever it stands: a small dark pill with a small key in it, or with a mouse, its right button lit, when KEY is empty.
    struct Pill { std::string key, text, right; float z = 1.f, a = 1.f; int news = 0; };  // news: a red number at its end
    static float pillKey(const Pill& h) { return h.key.empty() ? 11.f * h.z : keyWidth(h.key, 11.f * h.z); }
    static float pillNews(const Pill& h) { return h.news > 0 ? std::max(16.f * h.z, wide(std::to_string(h.news), 10.5f * h.z) + 9.f * h.z) : 0.f; }
    static Box pillSize(const Pill& h) {
        const float z = h.z, px = 13.5f * z;
        return {0.f, 0.f, 7.f * z + pillKey(h) + 8.f * z + wide(h.text, px) + (h.right.empty() ? 0.f : wide(h.right, px) + 11.f * z) + (h.news > 0 ? pillNews(h) + 8.f * z : 0.f) + 12.f * z, 26.f * z};
    }
    static void pill(const Canvas& c, const Pill& h, const Box& b) {
        const float z = h.z, a = h.a, px = 13.5f * z, cy = b.y + b.h / 2, kx = b.x + 7.f * z;
        box(c, {b.x - 1.f, b.y + 1.f, b.w + 2.f, b.h + 2.f}, b.h / 2 + 1.f, ink(0x000000, 0.22f * a));
        box(c, b, b.h / 2, ink(vhslate::kSurface, 0.86f * a));
        if (!h.key.empty()) keycap(c, kx, cy, h.key, true, 11.f * z, a);
        else {
            const Box m{kx, cy - 8.f * z, 11.f * z, 16.f * z};
            box(c, m, 5.f * z, ink(vhslate::kText2, a));
            box(c, {m.x + 1.2f, m.y + 1.2f, m.w - 2.4f, m.h - 2.4f}, 4.f * z, ink(vhslate::kSurface, a));
            box(c, {m.x + m.w / 2 + 0.4f, m.y + 1.2f, m.w / 2 - 1.6f, m.h * 0.42f}, 2.f * z, ink(vhslate::kMint, a));
        }
        text(c, h.text, kx + pillKey(h) + 8.f * z, cy, px, ink(vhslate::kText, a));
        const float news = pillNews(h), end = b.x + b.w - 12.f * z - (news > 0.f ? news + 8.f * z : 0.f);
        if (!h.right.empty()) text(c, h.right, end, cy, px, ink(vhslate::kText2, a), 2);
        if (news <= 0.f) return;
        box(c, {b.x + b.w - 7.f * z - news, cy - 8.f * z, news, 16.f * z}, 8.f * z, ink(vhslate::kRed, a));
        text(c, std::to_string(h.news), b.x + b.w - 7.f * z - news / 2, cy, 10.5f * z, ink(vhslate::kBg, a), 1);
    }

private:
    // The one hint. Whatever offers a single key looks like this: a door, a counter, a car, the right click on somebody. Small, one line, beside
    // the thing and never across your own character (the user, 2026-12-26: there were three sizes in three places). Nothing else may draw a key.
    void drawPrompt(const Canvas& c, const Scene& s) {
        const Prompt* const own = ownPrompt();
        const Prompt* const p = activePrompt() ? activePrompt() : own ? own : !s.talk && !s.theirs.text.empty() ? &s.theirs : nullptr;
        const auto keyOf = [&s](const Prompt* of) { return of->key ? std::string(1, of->key) : s.use; };
        theirsDrawn_ = p == &s.theirs;
        if (!p && !s.talk) { hintOf_ = 0; return; }  // both at once would be two hints for one person: the key goes first
        const float z = s.size;
        const Pill look{p ? keyOf(p) : std::string(), p ? say(p->text) : say("Talk"), p ? say(p->right) : std::string(), z, p ? soft(p->age) : 1.f};
        Box b = pillSize(look);
        const float sx = p ? p->sx : s.talkX, sy = p ? p->sy : s.talkY;
        const bool there = (!p || p->seen) && sx > 60.f && sx < kW - 60.f && sy > 60.f && sy < kH - 60.f;
        Box body = s.self;
        body.h *= 2.f;  // SELF reaches from the head to the hips
        const auto beside = [&] {  // you: on the side the thing is on
            const float mid = body.x + body.w / 2;
            if (std::fabs(sx - mid) > 40.f) hintRight_ = sx > mid;
            if (!there || body.x - 12.f - b.w < kEdge) hintRight_ = true;
            b.x = hintRight_ ? body.x + body.w + 12.f : body.x - 12.f - b.w;
        };
        if (there) {
            b.x = sx + 26.f * z, b.y = std::clamp(sy - 22.f * z - b.h, kEdge, kLowFloor - b.h);
            if (b.x + b.w > kW - kEdge) b.x = sx - 26.f * z - b.w;
            // The place of a door or a counter lies on the ground, so right in front of it the hint stood at your hip (the user, 2026-12-26):
            // from close by it is never lower than your shoulders.
            if (body.ok() && (!p || p->dist < 4.f)) b.y = std::clamp(std::min(b.y, body.y + body.h * 0.24f), kEdge, kLowFloor - b.h);
            if (body.ok() && meets(b, body, 4.f)) beside();
        } else if (body.ok()) {
            beside(), b.y = std::clamp(body.y + body.h * 0.24f, kEdge, kLowFloor - b.h);
        } else {  // at the wheel
            b.x = (kW - b.w) / 2.f, b.y = kLowFloor - b.h;
            for (const Note& n : notes_) if (n.kind == RECEIPT && n.on) b.y -= 62.f * z;
        }
        b.x = std::clamp(b.x, kEdge, kW - kEdge - b.w);
        clear(s, b, -1.f);
        // It slides to the other side instead of jumping. Only its distance to the thing is slowed, so it does not lag behind the camera.
        const int of = p ? p->id : -1;
        const float ox = there ? sx : body.ok() ? body.x : 0.f, oy = there ? sy : body.ok() ? body.y : 0.f;
        const int kind = there ? 1 : body.ok() ? 2 : 3;
        const float k = of != hintOf_ || kind != hintKind_ || still_ ? 1.f : 1.f - std::exp(-s.dt * 14.f);
        hintOf_ = of, hintKind_ = kind;
        hintX_ += (b.x - ox - hintX_) * k, hintY_ += (b.y - oy - hintY_) * k;
        b.x = ox + hintX_, b.y = oy + hintY_;
        lies(b, "the hint", p ? p->text : "Talk");
        pill(c, look, b);
        if (!own || own == p) return;  // the one with its own key right below, or above where no room is left
        const Pill second{keyOf(own), say(own->text), say(own->right), z, soft(own->age)};
        Box under = pillSize(second);
        under.x = std::clamp(kind == 3 ? b.x + (b.w - under.w) / 2.f : there || hintRight_ ? b.x : b.x + b.w - under.w, kEdge, kW - kEdge - under.w);
        under.y = b.y + b.h + 8.f * z;
        if (under.y + under.h > kLowFloor) under.y = b.y - 8.f * z - under.h;
        lies(under, "the hint", own->text);
        pill(c, second, under);
    }
    // Questions are read from close by, beside the person: they take as little of the picture as the hint that led to them (2026-12-26).
    static constexpr float kAskSize = 0.78f;
    float askSize() const { return size_ * kAskSize; }
    float bubbleWidth(const Ask& a) const {  // somebody only says something
        const float z = askSize(), px = 20.f * z;
        return std::clamp(std::max(wide(say(a.text), px), wide(say(a.name), px)) + 40.f * z, 140.f, 420.f * z);
    }
    // Everything on a question's panel, in its own coordinates; OUT gets each part, H the height.
    template <typename Out> void layout(const Ask& a, float w, bool wideOne, const Out& out, float* height) const {
        const float z = askSize(), in = 20.f * z;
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
        if (ask && !a.facts.empty()) {
            y += 6.f * z;
            for (const Fact& f : a.facts) {
                const std::string value = say(f.value);
                const float vw = std::min(wide(value, px), (w - 2 * in) * 0.6f);
                put(Part::TEXT, {in, y, w - 2 * in - vw - 14.f * z, px * 1.5f}, say(f.name), px, vhslate::kText3);
                put(Part::TEXT, {w - in, y, vw, px * 1.5f}, value, px, vhslate::kText, 2);
                y += px * 1.5f;
            }
        }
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
        const float a = soft(age_), z = askSize();
        const bool wideOne = ask_.kind == TALK && side_ == 3 && !ask_.options.empty();
        Box b = at_;
        if (ask_.kind == CALL) b.x += (1.f - a) * 30.f;
        else b.y += (1.f - a) * 12.f;
        hits_.clear();
        if (ask_.kind == TALK && s.person.seen && side_ < 3 && c.poly && nextTo(s.person.face, at_, side_)) {  // the bubble's pointer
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
                    const float cap = 15.5f * z, kw = p.index < 10 ? keycap(c, r.x + 11.f * z, cy, rowKey(p.index), on || done, cap, a) : keyWidth("0", cap);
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
    bool theirsDrawn_ = false;
    std::deque<Ask> waiting_;
    std::deque<std::pair<std::string, float>> recent_;  // alarms of the last half minute
    std::deque<std::pair<std::string, float>> stood_;   // messages that stood on the screen in the last two minutes
    Ask ask_;
    Box at_;
    std::vector<Hit> hits_;
    std::string flash_;
    float age_ = 0.f, idle_ = 0.f, guard_ = 0.f, badFor_ = 0.f, flashFor_ = 0.f, hiddenFor_ = 0.f, sinceAsk_ = 99.f, sinceUse_ = 99.f, promptGuard_ = 0.f, size_ = 1.f, time_ = 1.f;
    float hintX_ = 0.f, hintY_ = 0.f;  // the hint, from the thing it belongs to
    int hintOf_ = 0, hintKind_ = 0;
    bool hintRight_ = true;
    int side_ = 0, mark_ = -1, hot_ = -1, chosen_ = -1, active_ = -1, own_ = -1, lastId_ = 0, lastKind_ = 0;
    uint64_t lastWho_ = 0;
    bool still_ = false, hiddenNow_ = false, small_ = false;
    float wide_ = kW;            // the layout's width: 1920, or for the small look as much as the window is wide for its height
    std::vector<Box> shown_;
    std::vector<Lying> lying_;
    std::string yes_, no_;       // the keys of a call, as they stand on it
};
}  // namespace vhnote

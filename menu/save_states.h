// Keeps the stores of all mods for each save of the game and brings the right ones back after a load (docs/lua-api.md, "Files, JSON,
// storage"). save_core.h decides, this one does it: the files in VINCO's own folder, the steps, the question. The game's save folder is
// only ever listed. No window, no native: what it needs of the menu stands in Side; tests/savestatestest.cpp plays the menu.
//
//   <VINCO>\save-states\states.txt       which state belongs to which save; written last, whole or not at all
//   <VINCO>\save-states\<digest>-<size>  one store each; the same text lies there once
//   <VINCO>\save-states\going-back.txt   there only while stores are put back: found at a start, that is done to the end first
#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "file_core.h"
#include "save_core.h"

namespace vhsave {

struct Question {
    std::string title, text, note;
    std::vector<std::pair<std::string, std::string>> facts;  // name and value: what the loaded game has
    struct Option { std::string id, text, right; };
    std::vector<Option> options;
};
struct Side {
    virtual ~Side() = default;
    virtual Texts stores() = 0;                       // of every mod that is there, on or off, as they are now. One that cannot be read is left out
    virtual void putStores(const Texts& texts) = 0;   // these mods end without a word more into their stores, get the texts, and start again
    // The same, with the reason their vh.on_stop is told: "load" a save was loaded, "undo" the load was taken back, "fresh" a new game.
    virtual void putStoresFor(const Texts& texts, const char* why) { (void)why, putStores(texts); }
    // A store that is no mod's: it goes back with its save like the others, but nobody is told of it, and nothing is put aside for it alone.
    virtual bool silent(const std::string& store) const { (void)store; return false; }
    // The save the game goes on from was loaded again, before the clock went on: saved and loaded in one pause. The stores are right as they are.
    virtual void again() {}
    virtual bool files(Slots& out) = 0;               // the saves there are; false: their folder is not known
    // Where the text of a store lies, for a way back that was broken off; empty: nowhere any more
    virtual std::filesystem::path fileOf(const std::string& folder, const std::filesystem::path& scripts) {
        std::error_code none;
        if (!filecore::oneStep(folder)) return {};  // the name comes out of a file: "..", a drive or a path would lead out of the mods' folder
        const std::filesystem::path home = scripts / std::filesystem::u8path(folder);
        return std::filesystem::is_directory(home, none) ? home / "store.json" : std::filesystem::path();
    }
    virtual void event(const std::string& json) = 0;  // save_loaded, to every mod
    virtual bool ask(const Question& q, std::function<void(const std::string& option, bool seen)> answer) = 0;  // false: not now
    virtual void tell(const std::string& text) = 0;   // the player
    virtual void log(const std::string& line) = 0;
};
struct Look {               // one look at the game
    uint64_t ms = 0;        // a clock that never stands
    bool saving = false;    // the game says that it saves
    bool loading = false;   // its loading screen, a change of the character, a black screen
    bool screen = false;    // the loading screen itself
    std::string body;       // whom you are, as a number that another body does not have
    World now;              // what cannot be read now stays at -1
};

class Keeper {
public:
    // FOLDER: VINCO's own, where save-states lies. SCRIPTS: where the mods are, for a way back that was broken off.
    void begin(Side& side, const std::filesystem::path& folder, const std::filesystem::path& scripts);
    void tick(const Look& look);
    bool holds() const { return step_ == START || step_ == LOOK; }  // the mods wait: it is not clear yet which save this is
    bool on() const { return on_; }
    bool ready() const { return ready_; }
    uint32_t loads() const { return loads_; }  // how many loads it has seen, the one at the start too
    void turn(bool on);          // the player's switch. Off: nothing is kept and nothing comes back
    std::string answer() const;  // for vh.save_state, as JSON; "": not known yet
    bool canUndo() const;
    bool undo();                 // back to the stores as they were before the last load
    std::string words() const;   // for the page: how many are kept, and what the last load brought
    const Book& book() const { return book_; }

private:
    enum Step { NONE, START, LOOK, CALM } step_ = NONE;
    bool laterSave(const World& now, const World& last);  // the clock went on, but only a load explains where it stands
    void decide(const World& now, const World& last);  // LAST: before the load
    void bring(const State& state, bool matched, bool older, const char* how);
    void fresh(bool older);
    bool replace(const std::function<std::string(const std::string& folder)>& then, int* changed, const char* why);
    void over(bool matched, bool older, bool asked, const std::string& from, const World& now);
    void question(const Found& found, bool older);
    void keep(const Look& look);
    void files(const Look& look);
    std::map<std::string, std::string> store(const Texts& texts, bool now);
    bool readTexts(const State& s, Texts& out);
    void writeIndex(bool now);
    void thin();
    void sweep();

    Side* side_ = nullptr;
    std::filesystem::path dir_, scripts_;
    bool on_ = true, ready_ = false, saving_ = false, known_ = false, asking_ = false, wantsAsk_ = false;
    bool held_ = false;  // the list could not be read at the start: not ready, and the words say why
    Book book_;
    Slots slots_;                 // when last looked at
    std::set<std::string> have_;  // texts that lie in the folder
    World last_, first_, seen_;   // the last calm look; the first one after a load began; the one before
    std::string body_, bodyThen_;  // the one you are; the one you were when the loading screen came
    uint64_t began_ = 0, calm_ = 0, screenAt_ = 0, askAt_ = 0;
    int tries_ = 0;
    uint32_t loads_ = 0;
    uint64_t otherAt_ = 0, fellAt_ = 0;  // another body, an earlier clock
    World fellFrom_;
    uint32_t asks_ = 0;
    uint32_t askNo_ = 0;          // the last number when the question came up
    Found found_;
    bool foundOlder_ = false;
    // a save that is under way
    bool open_ = false, saved_ = false;
    State fresh_;
    uint64_t lookAt_ = 0, lookEnd_ = 0;
    Slots before_, twice_;
    struct { bool any = false, matched = false, older = false, asked = false; int64_t day = 0; std::string from = "unknown"; } told_;
};

// The saves in the game's folder of saves: which there are, and what their files look like. Lists only.
bool listSaves(const std::filesystem::path& saves, Slots& out);

}  // namespace vhsave

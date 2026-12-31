// The menu's names for the borrowed body, for who you are and for the shape of the body. The work is in menu/features/body.
}  // namespace
#include "../features/body.h"
#include "../body_save.h"
#include "../game_parts.h"
namespace {
bool g_bodyAutoReturn = true;   // the row "Return on arrest or death"
bool g_bodyGameFlags = false;   // the row "Use the game's own switch flags"
const Ped& g_bodyOriginal = vinco::body::ownPerson();
struct BodyPending {
    operator int() const { return vinco::body::changing() ? 1 : 0; }
} g_bodyPending;
vinco::body::Tries g_replaceTries;  // of the character replacer
vinco::body::Options bodyOptions() { return {g_bodyAutoReturn, g_bodyGameFlags}; }
bool transformed() { return vinco::body::borrowed(); }
int bodyWho() { return vinco::body::who(GetTickCount64()); }
void deletePed(Ped p) { vinco::body::remove(p); }
vinco::Answer tryModel(uint64_t key, const char* what) {
    const vinco::Answer a = vinco::body::become(key, what, GetTickCount64());
    tellAnswer(a);
    cameraNames();  // a change ends the free camera
    return a;
}
void becomeModel(uint64_t key, const char* what) { tryModel(key, what); }
void backToStoryCharacter(bool quiet) {
    const vinco::Answer a = vinco::body::back(bodyOptions(), GetTickCount64());
    if (!quiet || a.outcome == vinco::Outcome::failed) tellAnswer(a);
    cameraNames();
}

// The borrowed body and the save (menu/body_save.h). The page is watched and closed by the thread in esc_menu.inc, the rest is done in
// tickBodyChange. The page is a part of the game's display with a name of its own; that it is that part has not been seen in the game yet.
namespace vhgs { int hudShown(uint32_t hash); bool playing(); }  // game_state.inc
bool gameIsSaving();                                             // platform_pages.inc
struct BodySave {
    enum Came { NONE, CLOSED, STAYED, WARNED };
    std::atomic<bool> foreign{false}, canReturn{true};  // for the thread
    std::atomic<bool> pretend{false};                   // the release test: the game's pause menu counts as the page for saving
    std::atomic<int> came{NONE};                        // from the thread
    vhbodysave::Wish wish;                              // these on the script only
    vhbodysave::Pause pause;
    vhbodysave::Saves saves;
    bool backFailed = false;
    std::string said;                                   // the last sentence, for the release test
} g_bodySave;
bool savePageUp() {  // any thread
    static constexpr uint32_t kPage = 0xB16658E1;  // "saveload_menu" in game_parts.h
    return vhgs::hudShown(kPage) == 1 || (g_bodySave.pretend && vhgs::hudShown(vhstate::kHudPauseMenu) == 1);
}
bool bodySaveRests(uint64_t now) {  // the replacer keeps its hands off
    const bool page = savePageUp();
    return g_bodySave.pause.rests(now, page, page || vhgs::hudShown(vhstate::kHudPauseMenu) == 1, gameIsSaving());
}

// The shape. The rows' places are g_bodyFat, g_bodyMuscle and g_bodyGroup.
using BodyControl = vinco::body::shape::Control;
constexpr int kBodyControlCount = vinco::body::shape::kControls;
const BodyControl (&kBodyControls)[kBodyControlCount] = vinco::body::shape::kList;
struct {
    const char* operator[](int i) const { return kBodyControls[i].name; }
} const kBodyControlName;
constexpr const int (&kBodyStepPct)[vinco::body::shape::kSteps] = vinco::body::shape::kStepPct;
constexpr int kFineLow = vinco::body::shape::kLowest, kFineHigh = vinco::body::shape::kHighest, kFineStep = vinco::body::shape::kStep;
constexpr float kBodyMin = vinco::body::shape::kMin, kBodyMax = vinco::body::shape::kMax;
int (&g_bodyFine)[kBodyControlCount] = vinco::body::shape::single();
ULONGLONG& g_bodyFineChanged = vinco::body::shape::singleChanged();
void bodyFineSet(int i, int pct) { vinco::body::shape::setSingle(i, pct); }
int bodyFineIndex(uint32_t id) { return vinco::body::shape::find(id); }
void bodyFineKeep() { vinco::body::shape::keepSingle(GetTickCount64()); }
struct {
    bool empty() const { return !vinco::body::shape::leftToGame(); }
    std::size_t size() const { return static_cast<std::size_t>(vinco::body::shape::leftToGame()); }
} g_bodyLetGo;
bool bodyUsable() { return vinco::body::shape::usable(); }
void tickBodyShape(bool force = false) {
    vinco::body::shape::Rows rows{g_bodyFat, g_bodyMuscle, {}};
    std::copy(std::begin(g_bodyGroup), std::end(g_bodyGroup), rows.group);
    vinco::body::shape::tick(rows, GetTickCount64(), force);
}
void bodyShapeReset() {
    g_bodyFat = g_bodyMuscle = vinco::body::shape::kOwnStep;
    std::fill(std::begin(g_bodyGroup), std::end(g_bodyGroup), vinco::body::shape::kOwnStep);
    for (int i = 0; i < kBodyControlCount; ++i) bodyFineSet(i, 0);
}
// The values of somebody, by the ids of the controls. false: this body has none, or they cannot be read now.
bool bodyControls(const Ped& p, std::map<uint32_t, float>& out) {
    out.clear();
    vinco::body::shape::Values v;
    if (!vinco::body::shape::read(p, v)) return false;
    for (int i = 0; i < kBodyControlCount; ++i) {
        if (v.has[i * 2]) out[kBodyControls[i].more] = v.value[i * 2];
        if (v.has[i * 2 + 1]) out[kBodyControls[i].less] = v.value[i * 2 + 1];
    }
    return true;
}

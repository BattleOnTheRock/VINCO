// The real guide card (menu/guide_card.inc) and the guides of the mods (menu/forward/L-F.guides.inc) over a small stand-in for the menu
// that keeps what is drawn as text. Pulled into the namespace of a test, after its g_lua, menuFile, readPatiently, keyLabel, logLine
// and vhmodlib::pathNow; the test has <deque>, <functional>, <map>, <set>, menu/events_core.h, file_core.h, hud_scene.h and mod_text.h already.
std::string g_drawn;
int g_keyDown = 0;
bool g_open = false;
bool keyHeld(int vk) { return vk == g_keyDown; }
Entity myVehicle() { return {}; }
namespace vhgs { bool playing() { return true; } const char* screen() { return nullptr; } vhscene::Director g_scene; float underWidgets(float, float y, float, float) { return y; } }
namespace vhlang {
std::string tr(std::string text) { return text; }
struct Shown { std::string text; };
struct AsItIs { AsItIs() {} };
}  // namespace vhlang
namespace vhui { constexpr uint32_t kMint = 1, kText = 2, kAmber = 3, kMuted = 4, kGreen = 5, kTrack = 6, kRed = 7; }
namespace vhhub {
struct Rect { float x = 0, y = 0, w = 0, h = 0; };
uint32_t alpha(uint32_t c, uint32_t) { return c; }
void softR(const Rect&, uint32_t, float) {}
void T(const std::string& text, float, float, float, uint32_t, int = 0) { g_drawn += text + "|"; }
void T(const vhlang::Shown& text, float, float, float, uint32_t, int = 0) { g_drawn += text.text + "|"; }
void TC(const std::string& text, float, float, float, float, uint32_t, int = 0) { g_drawn += text + "|"; }
}  // namespace vhhub
namespace vhhud { void hintClear(int) {} }
namespace vhpanels {  // the look of the notices (menu/notes.inc): 0 the small one, 1 the one before
int g_look = 0;
using Drawing = vhlang::AsItIs;
void wear(vhnote::Scene& s) { vhnote::wear(s, true, [](uint32_t c) { return c; }, 0.3f); }
vhnote::Canvas canvas() {
    return {[](float, float, float, float, uint32_t) {}, [](const float*, int, uint32_t) {}, [](const char* text, float, float, float, uint32_t c, int) {
        if (c >> 8) g_drawn += std::string(text) + "|";  // black is the shadow under a word
    }, nullptr};
}
}  // namespace vhpanels
namespace vhguide {
struct Step { std::string title, body; float seconds; };
std::deque<Step> g_queue;
ULONGLONG g_next = 0, g_shownUntil = 0;
int g_shown = 0;
bool g_auto = true, g_seenRead = false;
std::set<std::string> g_seen;
float secondsFor(const std::string&) { return 6.f; }
constexpr int kGuideNextKey = VK_DECIMAL;
}  // namespace vhguide
#include "../../menu/guide_card.inc"
namespace vhguide {
#include "../../menu/forward/L-F.guides.inc"
}  // namespace vhguide
std::string onCard() { return g_drawn.clear(), vhguide::drawCard(), std::exchange(g_drawn, {}); }

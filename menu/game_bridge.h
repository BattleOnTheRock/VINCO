// The game's own menu, seen from ours (2026-12-22): its settings, its pages (map, save, load), its idle camera.
// menu/game_bridge.inc fills this in; the page over the pause menu (menu/esc_menu.inc) only talks to it through here.
// A thing that cannot be read or set in this build says so: known() false, or a reason in *why. Nothing is guessed.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace vhgame {
enum Kind { TOGGLE, CHOICE, SLIDER };
enum Group { GENERAL, DISPLAY, HUD, NAVIGATION, SUBTITLES, AUDIO, CAMERA, CONTROLS, GROUPS };
struct Setting {
    uint32_t key = 0;      // joaat of the game's own name, as in its settings file
    int group = GENERAL, kind = TOGGLE;
    std::string name, help;             // ours, English; lang/*.txt translate them
    std::vector<std::string> choices;   // CHOICE: one text for each value, from 0
    double lo = 0, hi = 1, step = 1;    // SLIDER
    bool live = false;                  // can be changed while the game runs
};
const std::vector<Setting>& settings();               // only those whose meaning is known; empty until the game is ready
bool get(uint32_t key, double* value);                // the value the game uses right now
bool set(uint32_t key, double value, std::string* why);  // as if it had been changed in the game's own menu; it is read back

enum Page { PAGE_PAUSE, PAGE_MAP, PAGE_SETTINGS, PAGE_SAVE, PAGE_LOAD, PAGE_PROGRESS, PAGE_HELP, PAGES };
const char* pageOpen();                               // the game's page that is up right now, nullptr when none is
bool canOpen(int page, std::string* why);
bool open(int page, std::string* why);                // asks the game for its own page; pageOpen() says when it is there
bool leaf(int page, std::string* why);                // from the game's own pause menu, which has to be up, on to one of its other pages; leafed() says what came of it
int leafed();                                         // 0 on its way, 1 that page is there, 2 it did not come
int keyNamed(int button);                              // the key of a button of the pad in the layer's key file, 0: none. 0 = B, 1 = Y. Read again after ten seconds
bool close(std::string* why);                         // back into the game

struct Slot { int id = 0; bool automatic = false; std::string name, when, detail; };
std::vector<Slot> slots(std::string* why);            // the saves as the game lists them; read only

int idleCamera();                                     // 1 the game may start its idle camera, 0 it is held off, -1 not possible here
bool setIdleCamera(bool allowed, std::string* why);
void bridgeTick();                                    // once a frame on the script fiber
}  // namespace vhgame

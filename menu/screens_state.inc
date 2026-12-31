// Screens of the mods (2026-12-24): the settings and the screens, for everything before menu/screens.inc (the rows, the Lua mods, the keys).
namespace vhscreens {
bool g_all = true;                                         // the row for all of them
bool g_on[vhscreen::kKinds] = {true, true, true};          // shops, cash machines, other places
int g_windows = vhscreen::W_DESIGNED;                       // how large their windows are
int g_solid = 3;                                           // how solid the ground of the small ones is, in tenths; the notices and conversations have it too
vhscreen::Screens g_screens;                               // script thread only
std::atomic<bool> g_up{false};                             // one of them lies over the picture, for the other threads
bool up() { return g_up; }
int g_keyNow = 0;                            // the key whose press the mods or a row are hearing right now
struct ByKey {
    explicit ByKey(int vk) { g_keyNow = vk; }
    ~ByKey() { g_keyNow = 0; }
    ByKey(const ByKey&) = delete;
    ByKey& operator=(const ByKey&) = delete;
};
bool open(const std::string& key, const std::string& path, bool alone, std::string* why);  // screens.inc, as all below
bool onKey(int vk, bool repeat, DWORD code = 0, BYTE scan = 0);
void frame();
void watch();
void shutdown();
bool partsNow(std::vector<std::string>* names);
void noteSpot(float* mid, float* floor, float* room);
}  // namespace vhscreens

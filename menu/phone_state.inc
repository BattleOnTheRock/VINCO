// Phone apps (2026-12-22): the settings and the apps, for everything before menu/phone.inc (the rows, the Lua mods).
namespace vhphoneui {
const std::vector<std::string> kKeys = {"K", "O", "P", "L", "U"};
bool g_on = true;
int g_key = 0, g_size = 1;  // the size: as the phone, larger, very large
int g_look = 0;             // "Phone size": 0 the larger one with fifteen apps and tabs (2026-12-30), 1 as before, 2 the larger one of 2026-12-26, each app by itself; g_size counts for 1 only
vhphone::Phone g_phone;     // script thread only
vhphone::Held g_held;       // questions that wait until it is away
struct Past { std::string at; vhnote::Note note; };
std::vector<Past> g_past;   // what the mods said, the newest first: the page "Past notes" of the phone. Of this session only
void remember(const std::string& at, const vhnote::Note& n) {
    if (n.text.empty() && n.title.empty()) return;
    if (!g_past.empty() && g_past.front().note.text == n.text && g_past.front().note.title == n.title) return;
    g_past.insert(g_past.begin(), {at, n});
    if (g_past.size() > 60) g_past.pop_back();  // 30 until the panels showed less at once (notes_rules.h): what is not on the screen is read here
}
}  // namespace vhphoneui

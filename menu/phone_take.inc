// Our phone straight from the pocket (2026-12-26, the user's order: the game's own must not flash up when ours opens).
// Until then ours opened only while the game's phone was out already, so that one was always seen first, for two seconds in the
// test. Now a tap on our key takes the phone out with the game's own key, and the handset is out of sight from its first frame.
// When ours shuts, the phone goes back into the pocket the same way. The game's key still brings the game's phone.
// The rules without the game: Fetch in phone_core.h. Included by menu.cpp before phone.inc.
namespace vhphoneui {
vhphone::Fetch g_fetch;
struct Way { ULONGLONG asked = 0, opened = 0, found = 0; int glimpses = 0, looks = 0, after = 0, stowed = 0; } g_way;  // of the last time it came from the pocket, for the log and the test
// The game says "put away" when the hand only begins to lower the phone (its display goes 0.13 to 0.18 s later, the hand takes longer).
// Until 2026-12-28 the handset was shown again at that word, and so it was seen after ours had gone. Now: when it has left the hand.
ULONGLONG g_stow = 0;  // since when it is on its way into the pocket, 0: it is not
constexpr ULONGLONG kStow = 3000;

// Its object comes about 0.1 s after the state and was in sight until the next tick. So its model is kept out of sight round you
// from the tap on, before there is an object, and until the object itself has been hidden.
struct Veil { uint64_t model = 0; Vector3 at{}; } g_veil;
constexpr float kVeil = 4.f;
void veil(uint64_t model, const Vector3& at) {  // 0: away with it
    const bool same = model == g_veil.model && (!model || distanceBetween(at, g_veil.at) < 1.f);
    if (same) return;
    if (g_veil.model) ENTITY::REMOVE_MODEL_HIDE(g_veil.at, kVeil, static_cast<Any>(g_veil.model), FALSE);
    g_veil = Veil{model, at};
    if (model) ENTITY::CREATE_MODEL_HIDE(at, kVeil, static_cast<Any>(model), FALSE, FALSE);
}

void sendKey(int vk, bool up) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = static_cast<WORD>(vk), in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
    in.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0u) | ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0u);
    SendInput(1, &in, sizeof(in));
}
// The key that is pressed for the game just now. Our own parts do not hear it (onKey in menu.cpp).
std::atomic<int> g_sentKey{0};
std::atomic<ULONGLONG> g_sentUntil{0};
bool sentByUs(int vk) { return vk && vk == g_sentKey.load() && GetTickCount64() < g_sentUntil.load(); }

// The keys that are the pad's B, the way back in the game's phone, from the key file of the layer (see readPhoneKeys in menu.cpp). Until
// 2026-12-29 every key this menu listens to was left out. In the file of a player stands "B = E, R": E is our key for prompts too, so R was
// pressed, the game put its phone away after three seconds or not at all, and its empty phone was seen. Now only the key that opens ours.
std::vector<int> backKeys(std::string* written = nullptr) {
    std::ifstream in(vhlayers::keyFile().file);
    std::string text, keys;
    for (vhkeywords::Line one; std::getline(in, text);)
        if (vhkeywords::lineOf(text, one) && one.action == "b") keys = one.keys;
    using namespace vhpanels;
    const int ours[] = {keyOf(kKeys, g_key), VK_LBUTTON, VK_RBUTTON, VK_XBUTTON1, VK_XBUTTON2, VK_MBUTTON};
    std::vector<int> out;
    for (const auto& key : vhkeywords::keysOf(keys)) if (std::find(std::begin(ours), std::end(ours), key.code) == std::end(ours)) out.push_back(key.code);
    if (written) *written = keys;
    if (out.empty()) out.push_back(VK_BACK);
    return out;
}
int outKey() {
    if (!g_phoneKeysRead) readPhoneKeys();
    return g_phoneKeys.empty() ? 0 : g_phoneKeys.front();
}
// What Fetch wants pressed. One key at a time, and never while another window is in front.
void press(vhphone::Fetch::Do what) {
    static int held = 0;
    if (what == vhphone::Fetch::KEY_UP) {
        if (held) sendKey(std::exchange(held, 0), true);
        g_sentUntil = GetTickCount64() + 100;  // what is still on its way
        return;
    }
    if (what != vhphone::Fetch::PHONE_DOWN && what != vhphone::Fetch::BACK_DOWN) return;
    static std::vector<int> back;
    if (what == vhphone::Fetch::BACK_DOWN) back = backKeys();
    held = what == vhphone::Fetch::PHONE_DOWN ? outKey() : back[g_fetch.presses == 3 && back.size() > 1 ? 1 : 0];  // the first one is the game's own way; another only when that did nothing twice
    if (held) g_sentKey = held, g_sentUntil = GetTickCount64() + 400, sendKey(held, false);
}
// Our key with the phone in the pocket: a tap. Held down it stays the game's; in some layouts it looks down (LookDown = K).
bool tapped(int vk, bool may, ULONGLONG now) {
    static ULONGLONG down = 0;
    static bool clear = false;  // seen up since it may: the press that shut ours does not open it again
    const bool is = may && gameInFront() && keyDownRaw(vk);
    const bool tap = may && !is && down && now - down < 300;
    if (!is) down = 0, clear = may;
    else if (clear && !down) down = now;
    return tap;
}
}  // namespace vhphoneui

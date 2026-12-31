// Notifications and dialogues (2026-12-22), the front door: what everything before menu/notes.inc needs to tell or ask the
// player something. The panels themselves are in notes_core.h, the game's side (places, keys, drawing) in notes.inc.
// Included by menu.cpp right before notify().
namespace vhpanels {
int g_cards = 0;     // ME > View > Notification style: 0 the panels, 1 the cards as before (VINCOHook.dll's own)
int g_look = 0;      // ME > View > Talk and message windows: 0 small and see-through, 1 as before
int g_textSize = 1;  // Small, Normal, Large, Very large
int g_timePick = 1;  // Short, Normal, Long
int g_tips = 0;      // ME > View > Tips of the game: 0 off, 1 in our look, 2 the game's own (menu/tips.inc)
int g_boxes = 0;     // ME > View > Hints of VINCO and its mods: 0 in our look, 1 the game's own box
int g_training = 0;  // ME > View > Training results: 0 also in our look, 1 only the game's own
int g_show = 1;      // ME > View > Amount of messages (notes_rules.h): everything, normal, little. Never a question, a hint, a danger or money
int g_yes = 0, g_no = 0, g_use = 0;  // indices into the lists below
const std::vector<std::string> kYesKeys = {"J", "Y", "H", "K", "U"}, kNoKeys = {"N", "O", "L", "P"}, kUseKeys = {"E", "G", "T", "Z"};
int keyOf(const std::vector<std::string>& keys, int i) { return keys[static_cast<size_t>(std::clamp(i, 0, static_cast<int>(keys.size()) - 1))][0]; }

vhnote::Notes g_notes;                 // script thread only
std::mutex g_inLock;
std::vector<vhnote::Note> g_in;        // told by any thread, shown from the script tick on
std::atomic<int> g_byPlayer{0};        // above 0: a row or a key of the player runs, so what is told now is its answer
struct ByPlayer {
    ByPlayer() { ++g_byPlayer; }
    ~ByPlayer() { --g_byPlayer; }
};
void push(vhnote::Note n) {
    if (g_cleanMode) return;
    if (g_cards) return showNotification((n.title.empty() ? n.text : n.title + ": " + n.text + (n.amount.empty() ? "" : "  " + n.amount)).c_str());
    std::lock_guard<std::mutex> lock(g_inLock);
    if (g_in.size() < 64) g_in.push_back(std::move(n));
}
void tell(const std::string& text, const std::string& from = std::string()) {  // notify(): the answer to something the player did, else a message. FROM: the mod that says it
    vhnote::Note n;
    n.kind = g_byPlayer > 0 ? vhnote::RECEIPT : vhnote::INFO;
    n.text = text, n.plain = true, n.from = from;
    push(std::move(n));
}
// A question. WHO valid: about that person - the panel stands beside them, and it ends when they are gone.
int ask(vhnote::Ask a, Ped who);
int prompt(vhnote::Prompt p, const Vector3* at, Entity on, float radius);
bool close(int id);  // without an answer
void sample(const vhnote::Ask& a);  // the page renderer (tests)
}  // namespace vhpanels

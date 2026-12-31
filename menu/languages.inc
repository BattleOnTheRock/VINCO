// The languages from files while the game runs (lang_list.h says what such a file is). Pulled in by launch_screen.inc.
//
// Every two seconds the folder VINCO\lang is looked at from outside (names, sizes, times). When something in it changed, a thread of its own
// reads the new files and makes the table of the chosen language; the script only takes over what is ready, so a file of 27,000 lines costs
// no frame. A language that goes while it is chosen leaves English; when its file comes back, so does the language.
// New on 2026-12-25, not yet seen in the game. Its lines in the log begin with "languages:".
namespace vhtongues {

std::mutex g_lock;
vhlang::Languages::News g_news;         // found by the thread, not told yet
struct Ready { int lang = 0; size_t texts = 0; vhlang::Words words; };
std::vector<Ready> g_ready;             // tables for the script to take over
std::atomic<bool> g_busy{false};        // the thread is at work
std::atomic<int> g_wants{0};            // the table of this language, please
bool g_lookNow = false;                 // not at the next two seconds: now (the rehearsal of the release test)
std::string g_code;                     // chosen by you, as VINCO_Launch.ini has it; its file may be gone just now
std::vector<int> g_choices{vhlang::EN, vhlang::DE, vhlang::ES};  // the choices of the row, by number

void logTo(const std::string& text) { logLine(("languages: " + text).c_str()); }
std::filesystem::path folder() { return vhlaunch::besideMenu(L"lang"); }

void found(vhlang::Languages::News&& news) {
    for (const std::string& n : news.notes) logTo(n);
    for (const std::string& f : news.faults) logTo(f);
    if (news.faults.empty() && news.changed.empty()) return;
    const std::lock_guard<std::mutex> lock(g_lock);
    g_news.faults.insert(g_news.faults.end(), news.faults.begin(), news.faults.end());
    g_news.changed.insert(g_news.changed.end(), news.changed.begin(), news.changed.end());
}
// Reads the folder now, on the thread that asks: at the start, where nothing is on the screen yet that could stand still.
void look() {
    if (const auto dir = folder(); !dir.empty()) found(vhlang::languages().look(dir));
}
DWORD WINAPI work(LPVOID) {
    HMODULE self = nullptr;  // the menu stays loaded until this thread is out of it
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&work), &self);
    try {
        look();
        if (const int lang = g_wants.exchange(0); lang >= vhlang::kCount) {
            Ready r;
            r.lang = lang, r.words = vhlang::wordsOf(dataFolder(), lang), r.texts = r.words.table.size();
            const std::lock_guard<std::mutex> lock(g_lock);
            g_ready.push_back(std::move(r));
        }
    } catch (const std::exception& e) {
        logTo(std::string("the thread stopped: ") + e.what());
    }
    g_busy = false;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
void begin() {
    if (g_busy.exchange(true)) return;
    if (const HANDLE t = CreateThread(nullptr, 0, work, nullptr, 0, nullptr)) CloseHandle(t);
    else g_busy = false;
}
void shutdown() {
    for (int i = 0; i < 200 && g_busy; ++i) Sleep(10);
}

// What the pages of the launch screen and of the licence offer.
std::vector<vhlaunchui::Tongue> choicesNow() {
    std::vector<vhlaunchui::Tongue> out;
    for (const int i : vhlang::languages().choices()) {
        const auto built = vhlaunchui::builtInTongues();
        if (i < vhlang::kCount) out.push_back(built[static_cast<size_t>(i)]);
        else out.push_back({i, vhlang::nameOf(i), vhlang::detail::capitals(vhlang::codeOf(i)), vhlang::languages().go(i)});
    }
    return out;
}
// The language before anybody has chosen one: the one Windows speaks, if the menu has it.
int ofWindows() {
    const LANGID id = GetUserDefaultUILanguage();
    if (const int lang = vhlicence::languageOf(id); lang != vhlang::EN) return lang;
    wchar_t name[LOCALE_NAME_MAX_LENGTH] = {};
    if (!LCIDToLocaleName(MAKELCID(id, SORT_DEFAULT), name, LOCALE_NAME_MAX_LENGTH, 0)) return vhlang::EN;
    std::string code;
    for (const wchar_t* c = name; *c && *c < 0x80; ++c) code += static_cast<char>(*c);
    code = textcore::lower(code);  // pl-pl
    const int whole = vhlang::fromCode(code), first = vhlang::fromCode(code.substr(0, code.find('-')));
    return whole >= 0 ? whole : std::max<int>(first, vhlang::EN);
}

// ---- in the script ------------------------------------------------------------------------------------------------
std::vector<std::string> options() {  // the texts of the row "Language"
    g_choices = vhlang::languages().choices();
    std::vector<std::string> out;
    for (const int i : g_choices) out.push_back(vhlang::nameOf(i));
    return out;
}
int placeOf(int lang) {  // in the row
    const auto at = std::find(g_choices.begin(), g_choices.end(), lang);
    return at == g_choices.end() ? 0 : static_cast<int>(at - g_choices.begin());
}
void use(int lang) {  // at once; the table of one from a file follows a moment later
    vhlang::current() = lang;
    if (lang >= vhlang::kCount && !vhlang::entries(lang)) g_wants = lang, begin();
}
void startOver() {  // the rows are built now, with everything that was found: no news any more
    const std::lock_guard<std::mutex> lock(g_lock);
    g_news.changed.clear();
}
// Every tick. True: the choices of the row are others now.
bool tick(uint32_t n) {
    static std::string sign;
    static bool first = true;
    if (first || g_lookNow || n % 120 == 60) {
        g_lookNow = false;
        if (std::string now = vhlang::Languages::sign(folder()); now != sign && !g_busy) {
            sign = std::move(now);
            if (!first) begin();
        }
        first = false;
    }
    if (g_wants && !g_busy) begin();  // it was at work when somebody asked
    std::vector<Ready> ready;
    vhlang::Languages::News news;
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        ready.swap(g_ready), std::swap(news, g_news);
    }
    for (Ready& r : ready) {
        logTo(vhlang::nameOf(r.lang) + " is there: " + std::to_string(r.texts) + " texts");
        vhlang::install(r.lang, std::move(r.words));
    }
    for (const std::string& f : news.faults) notify("Languages: " + f);
    for (const int lang : news.changed) {
        const int now = vhlang::current().load();
        const bool there = vhlang::languages().there(lang), chosen = g_code == vhlang::codeOf(lang);
        if (!there && now == lang) {
            vhlang::current() = vhlang::EN;
            notify("Language: the file " + vhlang::codeOf(lang) + ".txt is gone, texts are English until it is back");
        } else if (there && (now == lang || (chosen && now == vhlang::EN))) {
            vhlang::current() = lang, g_wants = lang, begin();  // written anew, or back
        } else if (vhlang::entries(lang)) {
            vhlang::install(lang, {});  // read again when it is chosen
        }
    }
    return !news.changed.empty();
}
}  // namespace vhtongues

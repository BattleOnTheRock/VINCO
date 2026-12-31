// VH_RENDER_SCRIPT=<file> (2026-12-22): the page renderer walks where a text file says, for tools/make_gallery.py. One step
// a line, cells separated by tabs, UTF-8, lines with # are notes:
//   native <hash> <cell> [cell ...]   that native answers with these cells from the start (a number, or f:<float>)
//   answer <hash> <cell> [cell ...]   the same from this step on
//   key <name or 0x..> [times]        NUM0..NUM9 NUM+ NUM- NUM* NUM/ NUM. PGUP PGDN ENTER ESC F4 TAB, or one letter
//   type <text>                       a key per letter (capitals)
//   longest <clothes, weapon or vehicle> [n]  types what finds the longest name of that list (n: the one that has n longer ones)
//   uniform [n]                       the row "Uniform look" has the keys and n times NUM 6 behind it: goes on to the uniform whose pieces are
//                                     in the lists, and to that look of it with "No." beside it
//   click <text>                      the first text of the frame that reads so
//   click? <text>                     the same, but it may be missing
//   clickin <x0> <y0> <x1> <y1> <text>  the same inside a rectangle (pixels of 1920 x 1080)
//   right <text>                      a click just right of that text (the switch or button of a row): <text> <pixels>
//   at <x> <y>                        a click (pixels of 1920 x 1080)
//   drag <x0> <y0> <x1> <y1> [name.png]  the mouse held from one point to the other; the picture is taken before it lets go
//   wheel <turned>                    the mouse wheel, 120 a notch, up is positive; counts only while the menu has the mouse
//   front <0 or 1>                    another window is in front / the game's again
//   slow <frames> <ms>                frames that far apart, a script that hardly gets a turn
//   settle <frames>
//   until <file> [seconds]            frames until that file is there: whoever started the renderer says when it goes on. Not done after
//                                     that time (five minutes when none is given), so that nobody runs on for ever
//   weapon <hash>                     the stand-in inventory of VH_RENDER_WEAPON holds this weapon
//   fault                             the next native the menu calls faults, as a wrong address in the game does: its script dies
//   natives <frames> <label>          so many frames, and into render.log how many natives the menu called in them and which ones most often
//                                     ("script: natives <label>: <calls> calls in <frames> frames, ..."): what a frame costs the game.
//                                     The same line says in how many of the frames something else was drawn than in the frame before:
//                                     the overlay paints only then, so with nothing moving it should be none
//   seen <text>, unseen <text>        a text of the frame reads so / none does (not done otherwise)
//   shot <name.png>
// Included by pagerender_hook.cpp. Nothing here says how the game behaves: natives that no line names answer zero.
namespace renderscript {
std::vector<std::vector<std::string>> g_steps;
std::map<uint64_t, std::vector<uint64_t>> g_answers;
bool g_fault = false;
std::map<uint64_t, uint32_t> g_asked;  // while a step "natives" counts: each native the menu called, and how often
bool g_counts = false;

std::vector<std::vector<std::string>> read(const wchar_t* file) {
    std::vector<std::vector<std::string>> out;
    FILE* f = _wfopen(file, L"rb");
    if (!f) return out;
    char line[2048];
    while (fgets(line, sizeof(line), f)) {
        std::string s = line;
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (s.empty() || s[0] == '#') continue;
        std::vector<std::string> cells(1);
        for (const char c : s) if (c == '\t') cells.emplace_back(); else cells.back() += c;
        out.push_back(std::move(cells));
    }
    fclose(f);
    return out;
}

uint64_t cell(const std::string& s) {
    if (s.rfind("f:", 0) != 0) return strtoull(s.c_str(), nullptr, 0);
    const float v = static_cast<float>(atof(s.c_str() + 2));
    uint32_t bits = 0;
    memcpy(&bits, &v, 4);
    return bits;
}

void answerWith(const std::vector<std::string>& s) {  // a step "native" or "answer"
    auto& to = g_answers[strtoull(s[1].c_str(), nullptr, 0)];
    to.clear();
    for (size_t i = 2; i < s.size(); ++i) to.push_back(cell(s[i]));
}

bool load() {  // once, at the first native call: the menu asks for the player before the first page is open
    static const bool on = [] {
        wchar_t file[MAX_PATH] = {};
        if (!GetEnvironmentVariableW(L"VH_RENDER_SCRIPT", file, MAX_PATH)) return false;
        g_steps = read(file);
        for (const auto& s : g_steps)
            if (s[0] == "native" && s.size() > 2) answerWith(s);
        return true;
    }();
    return on;
}

void answer(uint64_t native, uint64_t* cells) {
    if (!load()) return;
    const auto it = g_answers.find(native);
    if (it == g_answers.end()) return;
    for (size_t i = 0; i < it->second.size() && i < 8; ++i) cells[i] = it->second[i];
}

DWORD keyOf(const std::string& s) {
    static const std::map<std::string, DWORD> names{
        {"NUM0", VK_NUMPAD0}, {"NUM1", VK_NUMPAD1}, {"NUM2", VK_NUMPAD2}, {"NUM3", VK_NUMPAD3}, {"NUM4", VK_NUMPAD4},
        {"NUM5", VK_NUMPAD5}, {"NUM6", VK_NUMPAD6}, {"NUM7", VK_NUMPAD7}, {"NUM8", VK_NUMPAD8}, {"NUM9", VK_NUMPAD9},
        {"NUM+", VK_ADD}, {"NUM-", VK_SUBTRACT}, {"NUM*", VK_MULTIPLY}, {"NUM/", VK_DIVIDE}, {"NUM.", VK_DECIMAL},
        {"PGUP", VK_PRIOR}, {"PGDN", VK_NEXT}, {"ENTER", VK_RETURN}, {"ESC", VK_ESCAPE}, {"F4", VK_F4}, {"TAB", VK_TAB}};
    const auto it = names.find(s);
    if (it != names.end()) return it->second;
    return s.size() == 1 ? static_cast<DWORD>(s[0]) : static_cast<DWORD>(strtoul(s.c_str(), nullptr, 0));
}

// A click on the first text that reads so, `dx` pixels right of its start, inside x0..y1 (pixels).
bool clickIn(const std::string& text, float dx, float x0 = 0, float y0 = 0, float x1 = 1920, float y1 = 1080) {
    const std::wstring want = wide(text.c_str());
    for (const auto& it : g_frame) {
        const float x = it.x * 1920.f, y = it.y * 1080.f;
        if (it.kind != TEXT_ || it.str != want || x < x0 || x > x1 || y < y0 || y > y1) continue;
        clickAt(x + dx, y + 4.f);
        return true;
    }
    return false;
}

bool toUniformWithPieces(int pressed) {
    const vinco::sample::UniformRow row = g_game ? vinco::sample::uniformRow(g_game->lists) : vinco::sample::UniformRow{};
    if (row.pieces.empty()) return false;
    const size_t many = row.uniforms.size(), from = static_cast<size_t>(std::max(pressed, 0)) % many;
    for (size_t i = (row.at + many - from) % many; i > 0; --i) press(VK_NUMPAD6);
    settle(20);
    if (row.look) press(VK_DECIMAL), settle(5);
    for (int i = 0; i < row.look; ++i) press(VK_NUMPAD6);
    settle(20);
    const std::string title = row.uniforms[row.at].name, look = "Look " + std::to_string(row.look + 1);
    const auto there = [](const std::string& text) { return frameHas(translated(text).c_str()); };
    logf("script: the uniform with pieces is %s, %s", title.c_str(), look.c_str());
    return there(title) && there(look);
}

template <typename Shot>
int run(const Shot& shot) {  // how many steps did not find their text or picture
    int bad = 0;
    load();
    for (const auto& s : g_steps) {
        const std::string& what = s[0];
        const auto num = [&](size_t i, float other = 0.f) { return s.size() > i ? static_cast<float>(atof(s[i].c_str())) : other; };
        const std::string one = s.size() > 1 ? s[1] : "";
        bool ok = true;
        if (what == "native") continue;
        if (what == "answer") {
            if ((ok = s.size() > 2)) answerWith(s);
        } else if (what == "key") {
            for (int i = 0, n = static_cast<int>(num(2, 1.f)); i < n; ++i) press(keyOf(one));
        } else if (what == "type") {
            for (const char c : one) press(static_cast<DWORD>(static_cast<unsigned char>(c)));
        } else if (what == "longest") {
            const std::string name = longestName(one, static_cast<size_t>(num(2)));
            for (const char c : name) press(static_cast<DWORD>(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c));
            logf("script: typed %s", name.c_str());
            ok = !name.empty();
        } else if (what == "uniform") {
            ok = toUniformWithPieces(static_cast<int>(num(1)));
        } else if (what == "click") {
            ok = clickText(wide(one.c_str()).c_str());
        } else if (what == "click?") {
            clickText(wide(one.c_str()).c_str());
        } else if (what == "clickin") {
            ok = s.size() > 5 && clickIn(s[5], 0.f, num(1), num(2), num(3), num(4));
        } else if (what == "right") {
            ok = clickIn(one, num(2));
        } else if (what == "at") {
            clickAt(num(1), num(2));
        } else if (what == "drag") {
            g_mouseX = num(1) / 1920.f, g_mouseY = num(2) / 1080.f, g_leftDown = true;
            settle(3);
            for (int i = 1; i <= 12; ++i) {
                g_mouseX = (num(1) + (num(3) - num(1)) * static_cast<float>(i) / 12.f) / 1920.f;
                g_mouseY = (num(2) + (num(4) - num(2)) * static_cast<float>(i) / 12.f) / 1080.f;
                settle(1);
            }
            settle(3);
            if (s.size() > 5) ok = shot(wide(s[5].c_str()).c_str());
            g_leftDown = false;
            settle(5);
        } else if (what == "wheel") {
            if (g_mouseMode) g_wheel += static_cast<int>(num(1));
        } else if (what == "front") {
            g_front = num(1) != 0.f;
        } else if (what == "slow") {
            for (int i = 0; i < static_cast<int>(num(1)); ++i) runFrame(), Sleep(static_cast<DWORD>(num(2)));
        } else if (what == "settle") {
            settle(static_cast<int>(num(1, 10.f)));
        } else if (what == "until") {
            const std::wstring file = wide(one.c_str());
            const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(num(2, 300.f) * 1000.f);
            while (!(ok = GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES) && GetTickCount64() < end) settle(1);
        } else if (what == "weapon") {
            weaponrig::build(static_cast<uint32_t>(strtoul(one.c_str(), nullptr, 0)));
        } else if (what == "fault") {
            g_fault = true;
            settle(2);
            ok = !g_fault;
        } else if (what == "natives") {
            const int frames = std::max(1, static_cast<int>(num(1, 120.f)));
            const std::string label = s.size() > 2 ? s[2] : "";
            g_asked.clear(), g_counts = true;
            vinco::List before;
            int changed = 0;
            const ULONGLONG began = GetTickCount64();
            for (int f = 0; f < frames; ++f) {  // as settle() does it, and each frame compared with the one before, as the overlay does
                runFrame();
                Sleep(16);
                if (f && g_drawn != before && ++changed <= 4) {
                    const auto& now = g_drawn.items();
                    const auto& was = before.items();
                    int told = 0;
                    if (now.size() != was.size()) logf("script: natives %s: frame %d has %zu things, the one before had %zu", label.c_str(), f, now.size(), was.size());
                    for (size_t i = 0; i < now.size() && i < was.size() && told < 5; ++i) {
                        if (vinco::sameItem(g_drawn, now[i], before, was[i])) continue;
                        const bool text = now[i].kind == vinco::Kind::text, shape = now[i].kind == vinco::Kind::shape && was[i].kind == vinco::Kind::shape;
                        const float* const a = shape ? g_drawn.corners(now[i]) : now[i].n;
                        const float* const b = shape ? before.corners(was[i]) : was[i].n;
                        std::string near_;  // the text drawn before it says whose it is
                        for (size_t t = i; t-- > 0 && near_.empty();)
                            if (now[t].kind == vinco::Kind::text) near_ = narrow(std::wstring(g_drawn.letters(now[t]), now[t].count));
                        logf("script: natives %s: frame %d, thing %zu is another one: kind %d, %.6f %.6f %.6f %.6f colour %08X, before %.6f %.6f %.6f %.6f colour %08X, %s%s", label.c_str(), f, i,
                             static_cast<int>(now[i].kind), a[0], a[1], a[2], a[3], now[i].colour, b[0], b[1], b[2], b[3], was[i].colour,
                             text ? "text " : "after the text ", text ? narrow(std::wstring(g_drawn.letters(now[i]), now[i].count)).c_str() : near_.c_str());
                        ++told;
                    }
                }
                before = g_drawn;
            }
            g_counts = false;
            uint64_t all = 0;
            std::vector<std::pair<uint32_t, uint64_t>> most;
            for (const auto& [id, times] : g_asked) all += times, most.push_back({times, id});
            std::sort(most.begin(), most.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
            logf("script: natives %s: %llu calls in %d frames, %zu different, %zu things drawn in the last frame, %d frames drawn other than the one before, took %llu ms", label.c_str(),
                 static_cast<unsigned long long>(all), frames, most.size(), g_frame.size(), changed, static_cast<unsigned long long>(GetTickCount64() - began));
            for (size_t i = 0; i < most.size() && i < 60; ++i)
                logf("script: natives %s: 0x%016llX %u", label.c_str(), static_cast<unsigned long long>(most[i].second), most[i].first);
        } else if (what == "seen" || what == "unseen") {
            const std::wstring text = wide(one.c_str());
            bool there = false;
            for (const auto& it : g_frame) there = there || (it.kind == TEXT_ && it.str == text);
            ok = there == (what == "seen");
        } else if (what == "shot") {
            ok = shot(wide(one.c_str()).c_str());
        } else {
            ok = false;
        }
        if (!ok) ++bad, logf("script: NOT DONE: %s %s", what.c_str(), one.c_str());
    }
    logf("script: %zu steps, %d not done", g_steps.size(), bad);
    return bad;
}
}  // namespace renderscript

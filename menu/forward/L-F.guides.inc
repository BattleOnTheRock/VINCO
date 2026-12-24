bool readFile(const std::wstring& dir, const std::string& name, std::string* title, std::vector<std::string>* lines) {
    *title = name;
    lines->clear();
    std::string text;
    if (filecore::readWhole(std::filesystem::path(dir) / L"guide.txt", text, size_t{4} << 20) != filecore::Read::done) return false;
    vhmods::guideSteps(text, title, lines);
    for (std::string& step : *lines) step = vhmodlib::pathNow(std::move(step));
    return !lines->empty();
}

// VINCO_Guides.ini: the settings of the guide card, and the folders of the mods whose guide was shown already ("pet=seen").
struct Setting { const char* key; bool* flag; int* place; int most; };  // a switch, or a choice with places 0 to MOST
const Setting kSettings[] = {{"auto", &g_auto, nullptr, 0}, {"side", nullptr, &g_cardSide, 2}, {"text", nullptr, &g_cardText, 2}, {"style", nullptr, &g_style, 1}, {"advance", &g_cardAuto, nullptr, 0}};
int valueOf(const Setting& s) { return s.flag ? *s.flag : *s.place; }
std::vector<int> g_beforeFile;  // the values at the first look: what differs from them when the file comes at last is the player's choice

// Once a session, and again only as long as another program holds the file. Until then the player's file counts as unknown: it is not
// written, and no guide plays by itself. What was set meanwhile wins over the file and goes into it.
void readSeen() {
    if (g_seenRead) return;
    const bool first = g_beforeFile.empty();
    if (first) for (const Setting& s : kSettings) g_beforeFile.push_back(valueOf(s));
    std::string text;
    const std::filesystem::path path = menuFile(L"VINCO_Guides.ini");
    if ((first ? readPatiently(path, text) : filecore::readWhole(path, text)) == filecore::Read::held) {
        if (first) logLine("VINCO: guides: another program holds VINCO_Guides.ini: no guide plays by itself until it can be read, and the file stays as it is");
        return;
    }
    g_seenRead = true;
    bool chosen[std::size(kSettings)] = {}, any = false;
    for (size_t i = 0; i < std::size(kSettings); ++i) chosen[i] = valueOf(kSettings[i]) != g_beforeFile[i], any |= chosen[i];
    for (const std::string& line : vhmods::lines(text)) {
        const size_t equals = line.rfind('=');
        if (line.empty() || line[0] == '#' || equals == std::string::npos) continue;
        const std::string key = line.substr(0, equals), value = vhmods::trim(line.substr(equals + 1));
        if (value == "seen") {
            g_seen.insert(key);
            continue;
        }
        for (size_t i = 0; i < std::size(kSettings); ++i) {
            const Setting& s = kSettings[i];
            if (key != s.key || chosen[i]) continue;
            if (!s.flag) *s.place = static_cast<int>(std::clamp(std::strtol(value.c_str(), nullptr, 10), 0l, static_cast<long>(s.most)));
            else if (value == "on" || value == "off") *s.flag = value == "on";
        }
    }
    if (any) writeSeen();
}
void writeSeen() {
    if (!g_seenRead) return readSeen();  // it writes as soon as it can read
    std::string text = "# VINCO: guides already shown (folder=seen); auto=off shows none by itself\n";
    for (const Setting& s : kSettings) text += std::string(s.key) + "=" + (s.flag ? *s.flag ? "on" : "off" : std::to_string(*s.place)) + "\n";
    for (const std::string& folder : g_seen) text += folder + "=seen\n";
    filecore::writeSoon(menuFile(L"VINCO_Guides.ini"), text);
}

bool playMod(const lh::Mod& m) {
    std::string title;
    std::vector<std::string> lines;
    if (!readFile(m.dir, m.name, &title, &lines)) return false;
    play(title, lines, m.folder);
    return true;
}
// Something is on the card, or in the hint box, or waits for it.
bool guideOn() { return cardOn() || !g_queue.empty() || (g_shown > 0 && GetTickCount64() < g_shownUntil); }
// Switched on for the first time: its guide once. The mod has to run already: a step names keys, which are rows of its pages.
void firstTime(const lh::Mod& m) {
    readSeen();
    if (!g_seenRead || !g_auto || g_seen.count(m.folder)) return;
    if (playMod(m)) {
        g_seen.insert(m.folder);
        writeSeen();
    }
}

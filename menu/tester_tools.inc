// =====================================================================================================================
// Tester tools (2026-12-20): SETTINGS > About > Test list.
//  - The test list: every row of the tabs that is not confirmed in game yet (maturity Released, Testing or Lab; Stable
//    and Known gap rows are left out), with what to check (the feature spec's preconditions and failure behaviour, else
//    the row's own text) and a result per row: Not tested / Works / Does not work / Skipped. Results are kept in
//    VINCO_TestResults.ini beside the menu (written on each change, never at start).
//  - Live proof: when the list is opened or the report is written, this session's VINCOHook log is read once (no loop,
//    the last 16 MB at most) and searched for lines that only appear when the game did what a row asks (the rules of
//    tools/log_evidence.py, plus the new rows). A row with such a line is marked [log proof] and listed first.
//  - The test report: a Markdown file VINCO-Test-<date>_<time>.md in VINCO/logs in the shape of the beta report form
//    (version, layer, game build, results, the proving log lines, the diagnostic report), also put on the clipboard.
//    Paths and the Windows user name are replaced before anything is written. No network: the tester attaches the file.
// Included by platform_pages.inc (after the diagnostic centre).
// =====================================================================================================================

namespace vhtest {
struct Row {
    std::string tab, name, key, maturity, criteria, spec, proof;
    bool lab = false, risky = false;
};
struct Rule { const char* row; const char* needle; const char* pattern; };
// row as the test list names it, a literal part of the log line (cheap filter), the full pattern (empty: the needle is enough)
const Rule kRules[] = {
    {"Map waypoint \xE2\x80\xBA TELEPORT", "Teleported to the waypoint at", R"(teleport: Teleported to the waypoint at .* after \d+ ms)"},
    {"Teleport on map click", "teleport on map click: new waypoint", ""},
    {"Fast run \xE2\x80\xBA ON", "fast run: sprint at x", R"(fast run: sprint at x[0-9.]+ reaches (1\d|[2-9]\d)\.\d m/s)"},
    {"Recruit as bodyguard", "bodyguard recruited: ", R"(bodyguard recruited: .*\(in your group\))"},
    {"Warn when the game saves with mods on", "save warning: the game finished saving", ""},
    {"Recording", "Signals: recording ON", ""},
    {"Saved settings \xE2\x80\xBA SAVE", "Settings saved: ", R"(Settings saved: \d+ switches and choices)"},
    {"Saved settings \xE2\x80\xBA LOAD", "Saved settings put back: ", R"(Saved settings put back: \d+ changed)"},
    {"All garages: 10 spots", "Garages: 10 with 10 spots", R"(Garages: 10 with 10 spots .*the game counts \d+ spots)"},
    {"Hold both criminal statuses at the targets", "criminal hold ", R"(criminal hold \w+: .*\(held\))"},
    {"Freeze world AI \xE2\x80\xBA ON", "Freeze world AI: OFF, ", R"(Freeze world AI: OFF, \d+ people released)"},
    {"Navigation widget", "GPS slot 0: ", R"(GPS slot 0: \d+ points, length \d+ m, last point \d+ m from the waypoint)"},
    {"Story meters widget", "Story: relationship tier ", R"(Story: relationship tier \d+; Jason 0x[0-9A-F]+ tier \d+)"},
    // rows of 2026-12-20
    {"Car alarms off", "car alarm switched off (Car alarms off)", ""},
    {"Vehicle jump key", "vehicle jump (key)", ""},
    {"Clean recording mode", "clean recording mode ON", ""},
    {"Clean recording key", "clean recording mode ON (key)", ""},
};
const char* const kStates[] = {"Not tested", "Works", "Does not work", "Skipped"};
const char* const kShow[] = {"Still to test", "All", "Works", "Does not work", "Skipped", "With log proof"};

std::vector<Row> g_rows;
std::deque<int> g_state;  // one per row; a deque so the pointers of the page's choice rows stay valid while it grows
std::map<std::string, std::pair<int, std::string>> g_saved;  // key -> result, date
KeptFile g_savedFile;
bool g_rebuild = false;
int g_show = 0;
size_t g_logLines = 0;
std::vector<std::string> g_proofLines;  // matching log lines of this session, scrubbed, at most 3 per rule

std::string today() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char b[24];
    snprintf(b, sizeof(b), "%04u-%02u-%02u", t.wYear, t.wMonth, t.wDay);
    return b;
}

// Paths and the user name never leave the PC: the game folder, the profile folder and the user name are replaced.
std::string scrub(std::string s) {
    auto replaceAll = [&s](std::string from, const std::string& to) {
        if (from.size() < 3) return;
        for (int pass = 0; pass < 2; ++pass) {  // with backslashes and with forward slashes
            for (size_t at = 0; (at = s.find(from, at)) != std::string::npos; at += to.size()) s.replace(at, from.size(), to);
            std::replace(from.begin(), from.end(), '\\', '/');
        }
    };
    // As UTF-8 and in the code page of Windows: logs have both, and a name with an umlaut differs between them.
    auto hide = [&replaceAll](const std::filesystem::path& p, const char* to) {
        replaceAll(p.u8string(), to);
        std::string old(p.native().size() * 4, '\0');
        old.resize(static_cast<size_t>(std::max(0, WideCharToMultiByte(CP_ACP, 0, p.c_str(), static_cast<int>(p.native().size()), old.data(), static_cast<int>(old.size()), nullptr, nullptr))));
        replaceAll(old, to);
    };
    for (const auto& folder : {layerFolder(), vhfolders::programFolder()}) hide(vhfolders::plain(folder), "<game folder>");
    hide(vhfolders::setting(L"USERPROFILE"), "<user folder>");
    hide(vhfolders::setting(L"USERNAME"), "<user>");
    return s;
}

bool readSaved() {  // false: another program holds the file, so nobody knows the results in it
    return g_savedFile.read(menuFile(L"VINCO_TestResults.ini"), [](std::string_view line) {
        const auto f = textcore::splitTabs(line);
        if (f.size() < 2 || g_saved.size() >= 4000) return;
        const int state = std::atoi(f[1].c_str());
        if (state > 0 && state < 4) g_saved[f[0]] = {state, f.size() > 2 ? f[2] : std::string()};
    });
}
bool mayChangeSaved() {  // false: the player was told
    if (readSaved()) return true;
    notify("Test list: VINCO_TestResults.ini is in use by another program, so nothing is changed");
    return false;
}
bool writeSaved() {  // false: the player was told
    std::string text = "# VINCO test results: row<TAB>result (1 works, 2 does not work, 3 skipped)<TAB>date\n";
    for (const auto& [key, v] : g_saved) text += key + "\t" + std::to_string(v.first) + "\t" + v.second + "\n";
    if (g_savedFile.write(menuFile(L"VINCO_TestResults.ini"), text)) return true;
    notify("Test list: writing VINCO_TestResults.ini failed");
    return false;
}

std::string firstSentences(const std::string& d, size_t most) {
    size_t end = 0;
    for (int n = 0; n < 2; ++n) {
        const size_t dot = d.find(". ", end);
        if (dot == std::string::npos) { end = d.size(); break; }
        end = dot + 1;
    }
    std::string s = d.substr(0, std::min(end, most));
    if (end > most) s += "...";
    return s;
}

// Every row of the tabs that is not confirmed in game yet; a row shown in two tabs counts once.
void collect() {
    g_rows.clear();
    std::set<const MenuRow*> seen;
    for (const RdTab& t : g_rdTabs) {
        if (t.page < 0 || static_cast<size_t>(t.page) >= g_book.sheets.size()) continue;
        for (const MenuRow& it : g_book.sheets[static_cast<size_t>(t.page)].rows) {
            if (it.read.heading) continue;
            auto add = [&](const MenuRow* leaf, const std::string& name) {
                if (!leaf || leaf->read.heading || leaf->read.details || (leaf->held.locked && !leaf->held.lab)) return;
                if (!leaf->onOff.at && !leaf->oneOf.at && !leaf->button.run) return;
                if (!seen.insert(leaf).second) return;
                const std::string m = rdMaturity(*leaf, t.name, name);
                if (m == "Stable" || m == "Known gap") return;
                Row r;
                r.tab = t.name;
                r.name = name;
                r.key = t.name + " \xE2\x80\xBA " + name;
                r.maturity = m;
                r.lab = leaf->held.lab;
                r.risky = !leaf->held.reach.empty();
                if (const RdSpec* s = rdSpecFor(t.name, name)) {
                    r.spec = s->id;
                    r.criteria = std::string("Needs: ") + s->pre + " If it cannot work: " + s->failure;
                } else {
                    r.criteria = firstSentences(leaf->help, 320);
                    if (r.criteria.empty()) r.criteria = "Does what the row says, and nothing else changes.";
                }
                if (r.lab) r.criteria += " (Lab row: SETTINGS > Labs > Experimental features must be ON.)";
                if (r.risky) r.criteria += " Careful: " + leaf->held.reach;
                g_rows.push_back(std::move(r));
            };
            if (!it.stands.parts.empty()) {
                for (const RdPart& p : it.stands.parts)
                    if (p.kind == 0 || p.kind == 2) add(rdPartTarget(p), it.caption + " \xE2\x80\xBA " + (p.text.empty() ? p.label : p.text));
            } else if (it.stands.page >= 0) {
                add(rdRefTarget(it), it.caption);
            }
        }
    }
}

// This session's VINCOHook log, read once (the last 16 MB at most), searched with the rules above.
void readLogProof() {
    g_proofLines.clear();
    g_logLines = 0;
    for (Row& r : g_rows) r.proof.clear();
    const std::filesystem::path log = runLogPath("VINCOHook");
    if (log.empty()) return;
    std::ifstream in(log, std::ios::binary);
    if (!in) return;
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    const std::streamoff from = size > (16 << 20) ? size - (16 << 20) : 0;
    in.seekg(from);
    std::vector<std::string> found(std::size(kRules));
    std::vector<int> count(std::size(kRules), 0);
    std::string line;
    if (from) std::getline(in, line);  // a cut line
    while (std::getline(in, line)) {
        ++g_logLines;
        for (size_t k = 0; k < std::size(kRules); ++k) {
            if (count[k] >= 3 || line.find(kRules[k].needle) == std::string::npos) continue;
            if (*kRules[k].pattern && !std::regex_search(line, std::regex(kRules[k].pattern))) continue;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const std::string clean = scrub(line.substr(0, 400));
            if (found[k].empty()) found[k] = clean;
            g_proofLines.push_back(std::string(kRules[k].row) + ": " + clean);
            ++count[k];
        }
    }
    for (Row& r : g_rows)
        for (size_t k = 0; k < std::size(kRules); ++k)
            if (!found[k].empty() && r.name == kRules[k].row) r.proof = found[k];
}

std::string reportText() {
    readSaved();
    if (g_rows.empty()) collect();
    readLogProof();
    SYSTEMTIME t;
    GetLocalTime(&t);
    char when[40];
    snprintf(when, sizeof(when), "%04u-%02u-%02u %02u:%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    int n[4] = {};
    for (const Row& r : g_rows) {
        const auto it = g_saved.find(r.key);
        ++n[it == g_saved.end() ? 0 : it->second.first];
    }
    std::string s = "# VINCO test report\n\n";
    s += std::string("- **VINCO version:** ") + vhcompat::kVersion + " " + vhcompat::kReleaseStage + "\n";
    s += "- **Layer:** " + layerName() + "\n";
    s += "- **Game build:** " + std::to_string(getGameVersion()) + (vhcompat::known() ? " (supported)" : " (not supported)") + "\n";
    s += std::string("- **Written:** ") + when + "\n";
    s += "- **Rows to test:** " + std::to_string(g_rows.size()) + " - works " + std::to_string(n[1]) + ", does not work " +
         std::to_string(n[2]) + ", skipped " + std::to_string(n[3]) + ", not tested " + std::to_string(n[0]) + "\n\n";
    s += "Paste this into a *Beta test result* issue (one issue per report is fine) and attach the VINCOHook log of the "
         "session if you can. Paths and the user name were replaced; check the text before you post it.\n\n";
    s += "## Results\n\n| Feature id or row | Result | Maturity | Log proof | Date |\n|---|---|---|---|---|\n";
    for (int pass = 0; pass < 2; ++pass)  // tested rows first
        for (const Row& r : g_rows) {
            const auto it = g_saved.find(r.key);
            const int st = it == g_saved.end() ? 0 : it->second.first;
            if ((pass == 0) != (st != 0)) continue;
            if (st == 0 && r.proof.empty()) continue;  // untested rows without proof: only counted above
            const char* result = st == 1 ? "Works as the spec says" : st == 2 ? "Does not work" : st == 3 ? "Skipped" : "Not tested";
            s += "| " + (r.spec.empty() ? r.key : r.spec + " (" + r.key + ")") + " | " + result + " | " + r.maturity + " | " +
                 (r.proof.empty() ? "" : "yes") + " | " + (it == g_saved.end() ? "" : it->second.second) + " |\n";
        }
    s += "\n## Log lines that prove a row (this session, " + std::to_string(g_logLines) + " lines read)\n\n```text\n";
    if (g_proofLines.empty()) s += "(none)\n";
    for (const auto& l : g_proofLines) s += l + "\n";
    s += "```\n\n## Diagnostic report\n\n```text\n" + scrub(g_diagReport + "\n" + aboutText()) + "\n```\n";
    return s;
}

void writeReport() {
    buildDiagPage();  // fresh checks for the report
    const std::string text = reportText();
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[64];
    swprintf(name, 64, L"VINCO-Test-%04u-%02u-%02u_%02u-%02u-%02u.md", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    std::filesystem::path dir = runLogPath("VINCOHook").parent_path();
    if (dir.empty()) dir = logsFolder();
    const bool written = writeFileAtomic(dir / name, text);
    const bool copied = copyToClipboard(text);
    char b[200];
    snprintf(b, sizeof(b), "VINCO: test report %ls %s, %s", name, written ? "written to VINCO/logs" : "NOT written",
             copied ? "copied to the clipboard" : "clipboard refused");
    logLine(b);
    const std::string w = utf8Path(name);
    notify(std::string(written ? "Test report VINCO/logs/" + w + " written" : std::string("Test report could not be written")) +
           (copied ? " and copied - paste it into a Beta test result issue" : ""));
}

void buildPage() {
    readSaved();
    collect();
    readLogProof();
    std::stable_sort(g_rows.begin(), g_rows.end(), [](const Row& a, const Row& b) { return !a.proof.empty() && b.proof.empty(); });
    g_state.clear();
    int n[4] = {}, proofs = 0;
    for (const Row& r : g_rows) {
        const auto it = g_saved.find(r.key);
        g_state.push_back(it == g_saved.end() ? 0 : it->second.first);
        ++n[g_state.back()];
        proofs += !r.proof.empty();
    }
    std::vector<MenuRow> items;
    items.push_back(headline(std::to_string(g_rows.size()) + " rows not confirmed in game yet - " + std::to_string(n[1]) +
                            " work, " + std::to_string(n[2]) + " do not, " + std::to_string(n[3]) + " skipped"));
    items.push_back(buttonFor("How to test", [] {}).explain(
        "Pick a row below, do what it says in the game (its text says what to check), then set Works, Does not work or "
        "Skipped with left / right or a click. Results are kept in VINCO_TestResults.ini. Rows marked [log proof] did "
        "something in this session that only shows when they work - check them first. Then write the report: it goes to "
        "VINCO/logs and onto the clipboard. Nothing is sent anywhere."));
    items.push_back(oneOf("Show", &g_show, std::vector<std::string>(std::begin(kShow), std::end(kShow)),
                                     [](int) { g_rebuild = true; }).explain(
        "Which rows the list shows. 'With log proof': " + std::to_string(proofs) + " row(s) this session."));
    items.push_back(buttonFor("Write the test report", [] { writeReport(); }).explain(
        "Writes VINCO-Test-<date>_<time>.md to VINCO/logs (version, layer, game build, your results, the proving log lines "
        "and the diagnostic report, in the shape of the Beta test result form) and copies it to the clipboard. Paths and "
        "the Windows user name are replaced. No network: attach or paste it yourself."));
    items.push_back(confirmed(buttonFor("Clear all test results", [] {
        if (!mayChangeSaved()) return;
        g_saved.clear();
        const bool saved = writeSaved();
        g_rebuild = true;
        if (saved) notify("Test list: all results cleared");
    }), "Clear every result of the test list?", true));
    std::string tab;
    size_t shown = 0;
    for (size_t i = 0; i < g_rows.size(); ++i) {
        const Row& r = g_rows[i];
        const int st = g_state[i];
        const bool show = g_show == 1 || (g_show == 0 && st == 0) || (g_show >= 2 && g_show <= 4 && st == g_show - 1) ||
                          (g_show == 5 && !r.proof.empty());
        if (!show) continue;
        const std::string head = r.proof.empty() ? r.tab : "Log proof this session";
        if (head != tab) items.push_back(headline(tab = head));
        std::string d = "Tab: " + r.tab + ". Maturity: " + r.maturity + ". What to check: " + r.criteria;
        if (!r.proof.empty()) d += " Log proof: " + r.proof;
        items.push_back(oneOf(r.name + (r.proof.empty() ? "" : "  [log proof]"), &g_state[i],
                                         std::vector<std::string>(std::begin(kStates), std::end(kStates)),
                                         [i](int v) {
                                             if (i >= g_rows.size()) return;
                                             if (!mayChangeSaved()) { g_rebuild = true; return; }  // the row shows the old result again
                                             if (v <= 0) g_saved.erase(g_rows[i].key);
                                             else g_saved[g_rows[i].key] = {v, today()};
                                             writeSaved();
                                         }).explain(
                                  std::move(d)));
        ++shown;
    }
    if (!shown) items.push_back(buttonFor("Nothing to show with this filter", [] {}).explain("Pick another filter in Show."));
    replacePageItems(TEST_P, std::move(items));
    g_book.sheets[TEST_P].heading = "Test list";
}

void tick() {
    static bool wasOpen = false;
    const bool open = g_open && !g_book.way.empty() && g_book.way.back() == TEST_P;
    if ((open && !wasOpen) || (open && g_rebuild)) buildPage();
    g_rebuild = false;
    wasOpen = open;
}
}  // namespace vhtest

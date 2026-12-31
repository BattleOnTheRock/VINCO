// SETTINGS > System > Test reports: the text a yes agrees to, the switch, what would be sent and what was sent. Pulled in by
// platform_pages.inc. The page and the row that leads to it are only there when this version has an address for the reports.
// The switch asks first. That also keeps it from the mods: vh.row takes no row that asks, nor does a row key.
namespace vhreports {
bool g_switch = false;  // what the row shows; the answer itself is in g_reports

void rebuildPage() {
    const Seen seen = reports().seen();
    g_switch = seen.agreed;  // also when the seven days are over: the answer is kept for the next version
    std::vector<MenuRow> rows;
    if (!reports().offered()) rows.push_back(captioned("This version sends no test reports"));
    else {
        rows.push_back(headline("What you agree to"));
        for (const char* text : vhlaunchui::kReportsText) rows.push_back(luaNote(text));
        rows.push_back(headline("The details"));
        for (const char* text : vhlaunchui::kReportsMore) rows.push_back(luaNote(text));
        rows.push_back(captioned(std::string("Contact: ") + vhlaunchui::kContact).explain("For questions. Nothing is sent from here: write to it yourself."));
        rows.push_back(buttonFor("Show what would be sent", [] {
            notify(showWhatGoes() ? "Test reports: writing what would be sent..." : "Test reports: this does not work right now");
        }).explain("Writes the report into the folder reports-preview and opens it: word for word the text our server would get, and beside it a file that says what each code means. The second one is only for you. When nothing waits, a fault of this session or your last crash is shown as an example. Nothing is sent by this, and it asks no server."));
        rows.push_back(headline("Your answer"));
        if (seen.lock != Lock::open)
            rows.push_back(captioned(seen.lock == Lock::over ? "The 7 days for this version are over" : seen.lock == Lock::clock ? "Locked: the clock of your PC is behind" : seen.lock == Lock::held ? "Locked: another program holds the file with your answer" : "Locked: this build has no release time")
                               .explain("Nothing is sent. Reports are only taken during the first 7 days after a release. Your answer is kept for the next version."));
        rows.push_back(confirmed(onOff("Send test reports", &g_switch, [](bool on) {
            if (on && (g_book.way.empty() || g_book.way.back() != REPORTS_P)) return void(g_switch = false), notify("Test reports: read the text first, in SETTINGS > System > Test reports");
            const bool good = reports().answer(on ? Answer::yes : Answer::no);
            if (on && good && !reports().on()) notify("Your answer is kept for the next version. This one sends nothing");
            else if (on) notify(good ? "Thank you. From the next session on a fault is reported to us" : "Test reports: your answer could not be written, nothing is sent");
            else notify(good ? "Test reports are off. Nothing is sent any more" : "Test reports are off now, but a file could not be changed: look here again at the next start");
            rebuildPage();
        }), "Do you agree to the text on this page?").explain("Changes at once, in the mod folder and in the copy of your answer in the temp folder. OFF stops a report that is on its way and deletes those that wait."));
        if (seen.waiting && seen.on)
            rows.push_back(captioned("Reports that wait: " + std::to_string(seen.waiting))
                               .explain(seen.again ? "The limit for today is reached. The menu sends them by itself, at a start of the game after " + clockText(seen.again) + "." : std::string("The menu sends them by itself at the next start of the game.")));
        rows.push_back(headline("What was sent"));
        rows.push_back(captioned("Reports sent: " + std::to_string(seen.sent)).explain("Each one held the faults of one session. Nothing on the server says which ones are yours, so they cannot be shown or deleted there."));
        rows.push_back(buttonFor("Show what was sent", [] {
            const auto folder = dataFolder() / L"sent-reports";
            std::error_code ec;
            if (!std::filesystem::exists(folder, ec)) return notify("Nothing was sent yet");
            vhfolders::showFolder(folder);
        }).explain("Opens the folder with the last ten reports, word for word as they were sent. They stay on your PC until you delete them."));
    }
    replacePageItems(REPORTS_P, std::move(rows));
    g_book.sheets[REPORTS_P].heading = "Test reports";
}
void tickPage() {
    static bool was = false;
    const bool open = g_open && !g_book.way.empty() && g_book.way.back() == REPORTS_P;
    const int shown = g_shown.exchange(-2);
    if (shown == -1) notify("Test reports: the folder reports-preview could not be written");
    else if (shown == 0) notify("Test reports: there was no fault yet, so there is nothing to show");
    else if (shown > 0) vhfolders::showFolder(dataFolder() / L"reports-preview"), notify("Test reports: written, nothing was sent. Reports in reports-preview: " + std::to_string(shown));
    if (open && !was) rebuildPage();
    was = open;
}
}  // namespace vhreports

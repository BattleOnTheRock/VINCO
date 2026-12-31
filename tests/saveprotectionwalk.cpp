// The save protection in the real menu (VINCO.asi in the page renderer, without the game), three times:
//   locked  the row is refused and says why
//   asks    the question comes first: Cancel changes nothing, and it comes again; the other rows still run
//   yes     a Yes for this session, and the row runs
//   saveprotectionwalk <pagerender.exe> <VINCO.asi> <work folder>
#include "support/live_menu.h"

#include "support/check.h"

namespace fs = std::filesystem;
using namespace vtest;

namespace {
const char* const kOpen = "settle\t60\nclick\tME\nsettle\t10\nclick\tVitals\nsettle\t10\n";
const char* const kRow = "VINCO: Training: ";  // the row has run: what it answers in this made-up world
}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return std::puts("usage: saveprotectionwalk <pagerender.exe> <VINCO.asi> <work folder>"), 2;
    LiveMenu locked(fs::path(argv[3]) / "locked", argv[2]), asks(fs::path(argv[3]) / "asks", argv[2]), yes(fs::path(argv[3]) / "yes", argv[2]);
    put(locked.menu / "VINCO_Theme.ini", "theme=0\nstyle=0\nprotection=2\n");  // as an older version wrote it
    for (LiveMenu* m : {&asks, &yes}) put(m->menu / "VINCO_Theme.ini", "theme=0\nstyle=0\nsavelock=1\n");
    const std::string open = kOpen, max = "click\tMAX\nsettle\t20\n";
    if (!locked.start(argv[1], open + max + "shot\tlocked.png\nright\tFast health regeneration\t1\nsettle\t4\nkey\tNUM5\nsettle\t10\n" + locked.end()) ||
        !asks.start(argv[1], open + max + "shot\tasks.png\nclick\tCANCEL\nsettle\t10\n" + max + "shot\tagain.png\nclick\tCANCEL\nsettle\t10\nright\tFast health regeneration\t1\nsettle\t4\nkey\tNUM5\nsettle\t10\n" + asks.end()) ||
        !yes.start(argv[1], open + max + "click\tYES, THIS SESSION\nsettle\t20\n" + max + "shot\tyes.png\nclick\tSETTINGS\nsettle\t10\nclick\tSystem\nsettle\t10\nshot\tsystem.png\nclick\tSaves: copies and what stays in them\nsettle\t20\nshot\tpage.png\n" + yes.end()))
        return 1;
    if (!locked.says(kMost, "VINCO ready on game build") && locked.noDirect2D()) return vtest::skip("saveprotectionwalk", "Direct2D is missing");
    for (LiveMenu* m : {&locked, &asks}) check("another row runs as ever", m->wait(kMost, [&] { return readAll(m->menu / "VINCO_Settings.ini").find("\tFast health regeneration\t1") != std::string::npos; }));
    check("locked: the row says why, and has not run", !locked.seen("NOT DONE") && locked.seen("Save protection is on Locked: nothing that stays in your save is changed") && !locked.seen(kRow));
    check("asks: Cancel twice, and it has not run", !asks.seen("NOT DONE") && !asks.seen("VINCO: save protection: ") && !asks.seen(kRow));
    check("yes: it runs, and is not asked about again", yes.says(kMost, kRow, 2) && yes.seen("VINCO: save protection: yes for this session") && !yes.seen("VINCO: save protection: yes", 2));
    check("yes: the page Saves opens", yes.says(kMost, "page.png written") && !yes.seen("NOT DONE"));
    if (vtest::failed)
        for (const LiveMenu* m : {&locked, &asks, &yes}) std::puts((m->work.filename().string() + ":\n" + m->log().substr(0, 6000)).c_str());
    return vtest::finish("saveprotectionwalk");
}

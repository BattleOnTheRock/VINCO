#include "../drive_line.h"
// The menu's names for auto-drive. The work is in menu/features/autodrive.
vinco::autodrive::Gear driveGear() {
    return {g_driveStyle, static_cast<float>(kDriveMph[std::clamp(g_driveSpeed, 0, static_cast<int>(std::size(kDriveMph)) - 1)]), g_driveIndicators, g_drivePark};
}
void driveRetune() { vinco::autodrive::retune(driveGear()); }
void driveStop(const char* why) { host::tell(vinco::autodrive::stop(why)); }
void driveStart(int mode) {  // 1 to the waypoint, 2 around
    host::tell(vinco::autodrive::start(mode == 2 ? vinco::autodrive::Way::cruise : vinco::autodrive::Way::waypoint, driveGear()));
}
// The row "Auto-drive now" (2026-12-26): what a drive does, read from what it knows anyway (drive_line.h). It stands under "Stop auto-drive"
// on the page TRAVEL > Go to and is put there from here, as the rows of the launch screen are: the pages may have been built anew.
const std::shared_ptr<std::string> g_driveLine = std::make_shared<std::string>("Off");
void driveLineRow() {
    auto& rows = g_book.sheets[GO_TO_P].rows;
    size_t at = rows.size();
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].read.live == g_driveLine) return;  // already there
        if (rows[i].stands.caption == "Stop auto-drive") at = i + 1;
    }
    if (at == rows.size() && (rows.empty() || rows.back().stands.caption != "Stop auto-drive")) return;  // no such row on this page: nothing is added
    MenuRow now = captioned("Auto-drive now").explain(
        "What auto-drive does right now: how far it still is to the waypoint, how fast it drives (less than chosen before the goal), and "
        "whether it is looking for a way round because the car got stuck. In testing.");
    now.read.live = g_driveLine;
    rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(at), std::move(now));
}
void tickAutoDrive() {
    const uint64_t now = GetTickCount64();
    vinco::autodrive::tick(now);
    static uint64_t next = 0, row = 0;
    if (now < next) return;
    next = now + 500;
    *g_driveLine = vhdrive::line(vinco::autodrive::shown());
    if (now >= row) row = now + 2000, driveLineRow();
}

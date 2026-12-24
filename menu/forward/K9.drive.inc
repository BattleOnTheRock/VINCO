// The menu's names for auto-drive. The work is in menu/features/autodrive.
vinco::autodrive::Gear driveGear() {
    return {g_driveStyle, static_cast<float>(kDriveMph[std::clamp(g_driveSpeed, 0, static_cast<int>(std::size(kDriveMph)) - 1)])};
}
void driveRetune() { vinco::autodrive::retune(driveGear()); }
void driveStop(const char* why) { host::tell(vinco::autodrive::stop(why)); }
void driveStart(int mode) {  // 1 to the waypoint, 2 around
    host::tell(vinco::autodrive::start(mode == 2 ? vinco::autodrive::Way::cruise : vinco::autodrive::Way::waypoint, driveGear()));
}
void tickAutoDrive() { vinco::autodrive::tick(GetTickCount64()); }

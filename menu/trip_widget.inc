// The Trip computer widget (2026-12-26, in testing): what NUM 3 steps through in the speedometer as a display of its own beside it, small
// (one value) or large (all four). The speedometer leaves its trip line out then (vhlayout::homes). Counted by tickTrip in game_state.inc;
// drawn by bare_looks.inc. Only at the wheel. Included by game_state.inc inside vhgs, after radio_widget.inc.
vhlayout::Size tripSize() { return vhlayout::kTripSizes[g_tripWidget == 1 ? 0 : 1]; }
void tripBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_TRIP);
    w = tripSize().w * s, h = tripSize().h * s;
    standAt(W_TRIP, w, h, x, y);
}
void drawTrip(bool preview) {
    if (!preview && (!g_tripWidget || g_open || screen() || g_widgetsHidden || !playing())) return;
    const Vehicle v = preview ? Vehicle{} : wheelNow();
    const bool drives = preview || (v.valid() && seatedNow());
    if (!appear(W_TRIP, drives)) return;
    g_wheelDrawn += !preview;
    if (!preview && drives) gaugesOf(v);  // the range needs the tank, also without the speedometer
    Trip sample;
    if (preview) sample.dist = 12400, sample.moveS = 1080, sample.fuelDist = 12400, sample.fuelStart = 0.70f;
    const Trip& from = preview ? sample : g_trip;
    const ULONGLONG now = GetTickCount64();
    bare::Trip t;
    static const char* const kNames[4] = {"Distance", "Average", "Driving time", "Range"};
    const float fuel = preview ? 0.62f : g_speedoCar.fuel;
    for (int i = 0; i < 4; ++i) t.name[i] = kNames[i], t.value[i] = tripValue(from, i, fuel);
    t.page = from.page;
    if (!preview && from.newAt && now - from.newAt < 2500) t.note = "New trip";
    else if (!preview && g_tripWidget == 2 && from.askedAt && now - from.askedAt < 2500) t.note = "Hold NUM 3: new trip";
    if (!t.note.empty()) stir(W_TRIP);
    stirOn(W_TRIP, W_TRIP, static_cast<double>(from.page), 0.5);
    float x, y, w, h;
    tripBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_TRIP), W_TRIP);
    const vhlayout::Size size = tripSize();
    if (g_tripWidget == 1) bare::tripSmall(x, y, size.w, size.h, t);
    else bare::tripLarge(x, y, size.w, size.h, t);
}
const int kSceneTrip = vhscene::add({"trip", 45, 1, false, false, {1, 2, 0, 2, 2, 0}, "00022222222212", W_TRIP});  // as the speedometer

// After a load every number of a person or vehicle may name another one. The features that keep something under such numbers have said so
// (features/small.h, forgetAtLoad): when the game's loading screen has gone, each of them forgets it.
void tickThingNumbers() {
    static vinco::LoadWatch watch;
    if (watch.over(DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE)) vinco::loadCame();
}
// Closes the circle of body_save.h: takes what the thread did with the game's page, goes back to your own body, and says one sentence, in the
// place of the one that A would have said.
vinco::Answer bodySaveStep(vinco::Answer a) {
    BodySave& s = g_bodySave;
    const ULONGLONG now = GetTickCount64();
    const bool foreign = vinco::body::borrowed() || vinco::body::changing();
    if (foreign != s.foreign && foreign && vhgs::hudShown(vhstate::kHudPauseMenu) < 0)
        logLine("VINCO: borrowed body: the game's pages cannot be read in this build, so its page for saving is not closed");
    const auto say = [&](const char* text) { a.text = s.said = text; };
    switch (s.came.exchange(BodySave::NONE)) {
    case BodySave::CLOSED: s.wish.begin(now), s.pause.closed(now), s.backFailed = false; break;
    case BodySave::STAYED: say("You are in a borrowed body, and the game's page for saving could not be closed. Do not save now: use Back to my character first."); break;
    case BodySave::WARNED: say("You are in a borrowed body and the way back did not work, so the game's page for saving stayed open. A save now keeps the borrowed body: better load your last one."); break;
    default: break;
    }
    const bool calm = vhgs::playing() && !savePageUp() && !CAM::IS_SCREEN_FADED_OUT();
    switch (s.wish.step(now, foreign, calm, s.backFailed || a.outcome == vinco::Outcome::failed)) {
    case vhbodysave::Wish::Now::go: s.backFailed = vinco::body::back(bodyOptions(), now).outcome == vinco::Outcome::failed; break;
    case vhbodysave::Wish::Now::there: say("You were in a borrowed body, so the game's page for saving and loading was closed. You are your own character again: open it once more."); break;
    case vhbodysave::Wish::Now::failed: s.backFailed = true, say("The game's page for saving was closed because you are in a borrowed body, but the way back did not work. Do not save: try Back to my character."); break;
    case vhbodysave::Wish::Now::nothing: break;
    }
    if (!foreign) s.backFailed = false;
    s.canReturn = !s.backFailed && (!vinco::body::borrowed() || vinco::body::ownPerson().valid());
    s.foreign = foreign;
    if (s.saves.tell(now, foreign && gameIsSaving(), foreign, foreign && (savePageUp() || vhgs::hudShown(vhstate::kHudPauseMenu) == 1))) {
        logLine("VINCO: borrowed body: the game saves now, with the borrowed body");
        say("The game has just saved while you are in a borrowed body. Before you stop playing, go back to your own character and save again.");
    }
    return a;
}
void tickBodyChange() {
    tickThingNumbers();  // from here, because this tick runs always, also with Labs off
    const bool away = transformed() || g_bodyPending;
    const vinco::Answer a = vinco::body::tick(bodyOptions(), GetTickCount64());
    tellAnswer(bodySaveStep(a));
    g_replaceTries.seen(a, vinco::body::changing(), GetTickCount64());
    if (away) cameraNames();  // the change ends the free camera
}

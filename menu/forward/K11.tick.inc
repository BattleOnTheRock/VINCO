void tickBodyChange() {
    const bool away = transformed() || g_bodyPending;
    const vinco::Answer a = vinco::body::tick(bodyOptions(), GetTickCount64());
    tellAnswer(a);
    g_replaceTries.seen(a, vinco::body::changing(), GetTickCount64());
    if (away) cameraNames();  // the change ends the free camera
}

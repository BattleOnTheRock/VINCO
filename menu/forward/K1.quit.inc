void quitGame() {
    const vinco::Answer a = vinco::quitGame(10000, vhlaunch::keepAtTheEnd);  // the rows you have just changed go first
    if (!a.text.empty()) notify(a.text);
}

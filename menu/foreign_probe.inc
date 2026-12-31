// Release test: mods made for other loaders, on what really lies in the player's mods folder. Nothing is switched on by the test: that is the
// player's yes. Lines begin with "release test: foreign mods:". Included by release_new.inc.
void addForeignMods() {
    once("foreign mods: looked through", [] { vhforeign::lookAgain(); });
    add("foreign mods: the look ends", 15000, [](ULONGLONG t) { return t > 1500 && !vhforeign::looking(); });
    once("foreign mods: the list", [] {
        const std::vector<vhforeign::Row> rows = vhforeign::list();
        std::string silent;
        for (const vhforeign::Row& r : rows) {
            line("foreign mods: " + r.id + ": " + r.kind + ", " + r.state + (r.why.empty() ? "" : ": " + r.why));
            if (!r.can && (r.why.empty() || r.todo.empty())) silent += " " + r.id;
        }
        result(vhforeign::looking() || !silent.empty() ? FAIL : PASS, "Mods for other loaders: each file has a kind, and a reason when it cannot run",
               vhforeign::looking() ? "it still looks" : silent.empty() ? fmt("%zu files", rows.size()) : "nothing is said about:" + silent);
        for (const vhforeign::Row& r : rows)
            if (r.on && r.state != "Asks again" && r.state != "Waits") result(r.state == "On" ? PASS : FAIL, "Mods for other loaders: " + r.name + " runs", r.state + " " + r.why + fmt(" %zu rows of its own", vhforeign::rowsOf(r.id).size()));
    });
    look("Menu" VH_IN "Mods for other loaders", -1, -1, 1500, [] { setMenuOpen(true), selectMenuPage(MODS_LIBRARY_P), vhmodlib::g_screen = vhmodlib::S_FOREIGN; });
    once("foreign mods: back to the list", [] { vhmodlib::g_screen = vhmodlib::S_LIST; setMenuOpen(false); });
}

// MODS > Library > Profiles: the list in the middle, the chosen one beside it. Pulled in by mod_library.inc where the lists are drawn.
int g_setFirst = 0;  // the first row on screen
void useShelf(int index) {
    const auto& all = shelf();
    if (index < 0) return;
    if (static_cast<size_t>(index) >= all.size()) return activateOption(MODS_LIBRARY_P, ROW_SAVE_PROFILE);
    const Shelf& s = all[static_cast<size_t>(index)];
    const ShelfChanges& changes = changesNow(s);
    if (changes.list.empty()) return notify("Nothing changes: your mods are already like this");
    const std::string words = changesInWords(changes);
    if (s.kind == Shelf::OLD_READY || s.kind == Shelf::OLD_MINE) {
        g_pendingSet.clear(), g_pendingName = s.profile.name;
        for (const auto& [folder, m] : s.profile.mods) g_pendingSet[folder] = m.on;
        ask(ROW_APPLY_SET, "Apply \"" + g_pendingName + "\"? " + words);
    } else {
        g_pendingProfile = s.profile;
        ask(ROW_APPLY_PROFILE, "Use \"" + s.profile.name + "\"? " + words);
    }
}
void changeShelf(int code, int index) {
    const auto& all = shelf();
    if (code == C_PROFILE_ORDER && index == static_cast<int>(all.size())) return void(g_profileOrder = !newProfileKeepsOrder());
    if (index < 0 || static_cast<size_t>(index) >= all.size()) return;
    const Shelf& s = all[static_cast<size_t>(index)];
    if (s.kind == Shelf::OLD_MINE && code == C_SET_DELETE) {
        g_pendingDelete = static_cast<int>(s.index);
        return ask(ROW_DELETE_SET, "Delete \"" + s.profile.name + "\"? No mod is switched by it.");
    }
    if (s.kind != Shelf::MINE) return;
    if (code == C_PROFILE_ORDER) return switchProfileOrder(std::string(s.profile.file));
    g_pendingFile = s.profile.file;
    if (code == C_PROFILE_NAME) activateOption(MODS_LIBRARY_P, ROW_RENAME_PROFILE);
    else if (code == C_PROFILE_OVER) ask(ROW_OVER_PROFILE, "Save your mods as they are now over \"" + s.profile.name + "\"? What it held is gone then.");
    else ask(ROW_DELETE_PROFILE, "Delete \"" + s.profile.name + "\"? Its file is deleted, no mod is switched by it.");
}
void drawOrderChoice(float x, float y, float w, bool on, int index) {  // an own choice: whether a profile holds the order of loading
    const Rect r{x, y, w, 40};
    softR(r, mouseIn(r) ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
    TC(fit("Keeps the order of loading", w - 90, 13), x + 14, y, r.h, 13, vhui::kText);
    vhhub::switchGraphic(x + w - 12, y + r.h / 2, on);
    hit(r, C_PROFILE_ORDER, index);
}
void drawSets() {
    const auto& all = shelf();
    const int n = static_cast<int>(all.size()) + 1;
    g_setSel = std::clamp(g_setSel, 0, n - 1);
    T("Profiles", kMidX + 4, kY + 4, 20, vhui::kText);
    const bool undo = canUndoProfile();
    T(fit("Mods, parts and settings in one step. It asks first and says what changes.", kMidW - (undo ? 250.f : 20.f), 12.5f), kMidX + 4, kY + 32, 12.5f, vhui::kMuted);
    if (undo) {
        const Rect b{kMidX + kMidW - 232, kY + 2, 220, 36};
        vhui::button(b, "UNDO THE LAST ONE", vhui::kOutline, 11.5f);
        hit(b, C_PROFILE_UNDO);
    }
    const float top = kY + kStripH + 8, w = kMidW - 12;
    const int rows = std::max(1, static_cast<int>((kY + kH - top) / 66.f));
    g_setFirst = std::clamp(g_setFirst, std::max(0, g_setSel - rows + 1), g_setSel);
    g_setFirst = std::min(g_setFirst, std::max(0, n - rows));
    const bool typing = textEditPage() == MODS_LIBRARY_P;
    for (int i = g_setFirst; i < n && i < g_setFirst + rows; ++i) {
        const Rect r{kMidX, top + static_cast<float>(i - g_setFirst) * 66.f, w, 60};
        const bool chosen = i == g_setSel;
        softR(r, chosen ? vhui::kSelected : mouseIn(r) ? vhui::kCardAlt : vhui::kCard, vhui::kRadCard);
        if (chosen) softFrame(r, vhhub::alpha(vhui::kMint, 0xB0), vhui::kRadCard);
        if (i == n - 1) {
            T("Save what is on now as a profile", r.x + 18, r.y + 10, 14.5f, vhui::kText);
            T(std::to_string(g_profileFiles.size()) + " of " + std::to_string(vhmods::kMaxProfiles) + " of your own profiles are used", r.x + 18, r.y + 33, 12, vhui::kMuted);
        } else {
            const Shelf& s = all[static_cast<size_t>(i)];
            const bool mine = s.kind == Shelf::MINE || s.kind == Shelf::OLD_MINE;
            int on = 0;
            for (const auto& [folder, m] : s.profile.mods) on += m.on && modNumber(folder) != SIZE_MAX;
            if (mine) T(vhui::cutTo(vhlang::Shown{s.profile.name}, 14.5f, r.w - 220), r.x + 18, r.y + 10, 14.5f, vhui::kText);
            else T(fit(s.profile.name, r.w - 220, 14.5f), r.x + 18, r.y + 10, 14.5f, vhui::kText);
            T(fit(s.profile.about, r.w - 220, 12), r.x + 18, r.y + 33, 12, vhui::kMuted);
            chipLeft(r.x + r.w - 16, r.y + 18, 24, mine ? vhui::kMint : vhui::kBlue, mine ? "Yours" : "Ready-made");
            TC(std::to_string(on) + (on == 1 ? " mod" : " mods"), r.x + r.w - 130, r.y, r.h, 12, vhui::kDimText, 2);
        }
        hit(r, C_SET, i);
    }
    scrollBar({kMidX, top, kMidW, static_cast<float>(rows) * 66.f - 6}, static_cast<float>(g_setFirst) * 66.f, static_cast<float>(n) * 66.f - 6);

    const Rect c{kRightX, kY, kRightW, kH};
    column(c);
    const float x = c.x + 22, cw = c.w - 44;
    const auto words = [&](const std::string& text, float y, float px, uint32_t colour, size_t most) {
        for (const auto& line : wrap(text, cw, px, most)) T(line, x, y, px, colour), y += px * 1.55f;
        return y;
    };
    if (g_setSel >= n - 1) {
        T("A profile of your own", x, c.y + 24, 20, vhui::kText);
        float y = words("Keeps which mods and parts are switched on right now, and their settings. Later one click brings exactly these back. Your keys and what you reached in a mod "
                        "(money, records, homes) are not in it: they stay as they are.", c.y + 60, 13.5f, vhui::kSoft, 8);
        drawOrderChoice(x, y + 10, cw, newProfileKeepsOrder(), g_setSel);
        y += 48;
        const Rect b{x, y + 14, 260, 42};
        vhui::button(b, "SAVE AS A PROFILE", g_profileFiles.size() < vhmods::kMaxProfiles ? vhui::kPrimary : vhui::kLocked, 12.5f);
        hit(b, C_SET_SAVE);
        y += 80;
        vhui::kicker("To others and from others", x, y);
        y = words("Each profile is a file in the folder VINCO_ModProfiles beside the menu. Copy it to give it away. A file that somebody gave you shows up here as soon as it lies in that folder. "
                  "What a mod may do is never in it: that stays your answer.", y + 24, 13, vhui::kMuted, 8);
        for (const auto& [file, one] : g_profileFiles)
            if (!one.good && y + 60 < c.y + c.h) y = words(file + ": " + one.why, y + 12, 12.5f, vhui::kAmber, 2);
        return;
    }
    const Shelf& s = all[static_cast<size_t>(g_setSel)];
    const ShelfChanges& changes = changesNow(s);
    const bool mine = s.kind == Shelf::MINE;
    if (typing) T(vhlang::Shown{textEditShown()}, x, c.y + 24, 20, vhui::kMint);
    else T(vhui::cutTo(mine ? vhlang::Shown{s.profile.name} : vhlang::Shown{say(s.profile.name)}, 20, cw), x, c.y + 24, 20, vhui::kText);
    float y = words(s.profile.about, c.y + 58, 13.5f, vhui::kSoft, 3) + 14;
    vhui::kicker("What it would change now", x, y);
    y += 24;
    if (changes.list.empty()) T("Nothing: your mods are already like this.", x, y, 13.5f, vhui::kMuted), y += 26;
    const float by = c.y + c.h - 126, room = by - (mine ? 50.f : 0.f);
    if (mine) drawOrderChoice(x, by - 50, cw, s.profile.hasOrder, g_setSel);
    size_t shownRows = 0;
    for (const vhmods::ProfileChange& ch : changes.list) {
        if (y + 56 > room) {
            T("and " + std::to_string(changes.list.size() - shownRows) + " more", x, y, 12.5f, vhui::kDimText);
            break;
        }
        const bool on = ch.what == vhmods::ProfileChange::SWITCH_ON, off = ch.what == vhmods::ProfileChange::SWITCH_OFF;
        softR({x, y, cw, 26}, vhui::kCardAlt, vhui::kRadSmall);
        if (ch.what == vhmods::ProfileChange::ORDER) {
            TC(fit("Order of loading", cw - 150, 13), x + 12, y, 26, 13, vhui::kText);
            TC("CHANGED", x + cw - 12, y, 26, 11, vhui::kBlue, 2);
            y += 30, ++shownRows;
            continue;
        }
        TC(vhui::cutTo(vhlang::Shown{nameOfMod(ch.folder)}, 13, cw - 150), x + 12, y, 26, 13, vhui::kText);
        TC(on ? std::string("SWITCHED ON") : off ? std::string("SWITCHED OFF") : std::to_string(ch.count) + (ch.what == vhmods::ProfileChange::PARTS ? (ch.count == 1 ? " PART" : " PARTS") : (ch.count == 1 ? " SETTING" : " SETTINGS")),
           x + cw - 12, y, 26, 11, on ? vhui::kGreen : off ? vhui::kAmber : vhui::kBlue, 2);
        y += 30, ++shownRows;
    }
    if (changes.missing) T(std::to_string(changes.missing) + (changes.missing == 1 ? " of its mods is not here" : " of its mods are not here"), x, room - 24, 12.5f, vhui::kAmber);
    const Rect apply{x, by, cw, 42};
    vhui::button(apply, "USE THIS PROFILE", changes.list.empty() ? vhui::kQuiet : vhui::kPrimary, 12.5f);
    if (!changes.list.empty()) hit(apply, C_SET_APPLY, g_setSel);
    const float bw = (cw - 16) / 3;
    const auto small = [&](int at, const char* label, int code) {
        const Rect b{x + static_cast<float>(at) * (bw + 8), by + 50, bw, 34};
        vhui::button(b, label, vhui::kQuiet, 11);
        hit(b, code, g_setSel);
    };
    if (mine) small(0, "RENAME", C_PROFILE_NAME), small(1, "SAVE OVER IT", C_PROFILE_OVER), small(2, "DELETE", C_SET_DELETE);
    else if (s.kind == Shelf::OLD_MINE) small(0, "DELETE", C_SET_DELETE);
    const std::string note = mine ? "VINCO_ModProfiles: " + s.profile.file : s.kind == Shelf::READY || s.kind == Shelf::OLD_READY ? (s.profile.restOff ? "Mods of others go off as well." : "Mods of others are left as they are.")
                                                                                                       : "One of your own sets: it only says which mods run.";
    T(fit(note, cw, 12), x, by + 96, 12, vhui::kDimText);
}

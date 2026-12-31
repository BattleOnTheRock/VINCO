// Rows that got another label. Settings, pins, recent rows and row keys of players are stored under the label a row had then;
// this table finds the row of today. No game and no Windows in here; tests/rownamestest.cpp checks the table against the source.
// A row gets a new label: add its line here. Labels are compared as a whole, with two blanks before "[Lab]".
// No label of today may stand on the left side: one look is enough, and a row must never lose its own values to another one.
#pragma once
#include <string>
#include <string_view>

#include "text_core.h"

namespace rownames {

struct Renamed {
    std::string_view before, now;
    // How a saved number changes, "" = it stays: "0>1 1>2 *>0" makes 1 out of 0, 2 out of 1 and 0 out of anything else.
    std::string_view values = {};
};

inline constexpr Renamed kRenamed[] = {
    // Out of the Labs, and spelled the British way since 2026-12-13.
    {"Allow six stars  [Lab]", "Allow six stars"},
    {"Auto-drive speed  [Lab]", "Auto-drive speed"},
    {"Auto-drive style  [Lab]", "Auto-drive style"},
    {"Body fat  [Lab]", "Body fat"},
    {"Body muscle  [Lab]", "Body muscle"},
    {"Field of view (game camera)  [Lab]", "Field of view (game camera)"},
    {"Freeze world AI  [Lab]", "Freeze world AI"},
    {"Freeze world AI radius  [Lab]", "Freeze world AI radius"},
    {"Infinite body armor  [Lab]", "Infinite body armour"},
    {"Infinite body armour  [Lab]", "Infinite body armour"},
    {"Infinite fuel  [Lab]", "Keep the tank full (refill)"},
    {"Infinite fuel (tank never drops)  [Lab]", "Infinite fuel (tank never drops)"},
    {"Infinite nitro (needs a nitro kit)  [Lab]", "Infinite nitro (needs a nitro kit)"},
    {"Interior color  [Lab]", "Interior colour  [Lab]"},
    {"Keep the tank full (refill)  [Lab]", "Keep the tank full (refill)"},
    {"Nitrous capacity  [Lab]", "Nitrous capacity"},
    {"Panel colors", "Panel colours"},
    {"Run indoors (apartments)  [Lab]", "Run indoors (apartments)"},
    {"Shape: Arms and shoulders  [Lab]", "Shape: Arms and shoulders"},
    {"Shape: Back and neck  [Lab]", "Shape: Back and neck"},
    {"Shape: Belly and waist  [Lab]", "Shape: Belly and waist"},
    {"Shape: Chest  [Lab]", "Shape: Chest"},
    {"Shape: Hips and butt  [Lab]", "Shape: Hips and butt"},
    {"Shape: Legs  [Lab]", "Shape: Legs"},
    {"Stomp on landing  [Lab]", "Stomp on landing"},
    {"Vision filter  [Lab]", "Vision filter"},
    // 2026-12-22: a third glass, the wide one, came to the front of the list.
    {"Real mirror: glass", "Real mirror: model", "0>1 1>2 *>0"},
    // 1.0.0 (old names on purpose): files have other names, and the page of landmarks holds more than mission starts.
    {"Import settings (ViceMenu_Import.ini)", "Import settings (VINCO_Import.ini)"},
    {"Landmarks list (149 mission starts)", "Landmarks list"},
    {"Reload ViceHook_NameGuesses.txt", "Reload VINCO_NameGuesses.txt"},
    // 1.0.0: the number is the one of the running game now and stands beside the label. Not in the specification's list, which is older.
    {"Clothing catalogue (4,831 items)", "Clothing catalogue"},
    // 1.0.0: weapons (menu/weaponlist.h): the class is no part of the name any more.
    {"Binoculars (default)", "Classic Binoculars"},
    {"Binoculars (hightech)", "Modern Binoculars"},
    {"Claw Hammer (Hammer) 1", "Claw Hammer 1"},
    {"Claw Hammer (Hammer) 2", "Claw Hammer 3"},
    {"Claw Hammer (Hammer) 3", "Claw Hammer 2"},
    {"Deever Tech DSG SMG", "Deever Tech DSG"},
    {"Duke 1922 Pistol", "Duke 1922"},
    {"Duke 556 Assault Rifle", "Duke 556"},
    {"Duke Mustang .357 Revolver", "Duke Mustang .357"},
    {"Easter Egg", "Easter Egg Ball"},
    {"Girardi AZ1200 Shotgun", "Girardi AZ1200"},
    {"Girardi ES18 Pistol", "Girardi ES18 Burst"},
    {"Girardi ES9 Pistol", "Girardi ES9"},
    {"Girardi Super400 Shotgun", "Girardi Super400"},
    {"Girardi Verro Shotgun", "Girardi Verro"},
    {"Golf Club", "Small Golf Putter"},
    {"Golf Club (Driver)", "Golf Driver"},
    {"Golf Club (Iron)", "Golf Iron"},
    {"Golf Club (Putter)", "Golf Putter"},
    {"Golf Club (Wedge)", "Golf Wedge"},
    {"Hauners H-AT (H-AT Launcher) 1", "Hauners H-AT 1"},
    {"Hauners H-AT (H-AT Launcher) 2", "Hauners H-AT 2"},
    {"Klose K17 MCD Pistol", "Klose K17 MCD"},
    {"Klose K17 Pistol", "Klose K17"},
    {"Kozlov Hind Assault Rifle", "Kozlov Hind"},
    {"Mini Football", "Small Football"},
    {"Pipe Wrench (Wrench) 1", "Pipe Wrench 2"},
    {"Pipe Wrench (Wrench) 2", "Pipe Wrench 1"},
    {"Schlamm DRX Pistol", "Schlamm DRX"},
    {"Schlamm DW-9 SMG", "Schlamm DW-9"},
    {"Scorpio Akulus Revolver", "Scorpio Akulus"},
    {"Shovel (01a)", "Shovel 3"},
    {"Shovel (02a) 1", "Shovel 1"},
    {"Shovel (02a) 2", "Shovel 2"},
    {"Shrewsbury Drifter Shotgun", "Shrewsbury Drifter"},
    {"Shrewsbury Hobo Shotgun", "Shrewsbury Hobo"},
    // 1.0.0: the rows of the first pages say what they do for you; keys and remarks stand in their help. The last three are what the tabs called
    // three of them: pins and row keys are kept under that name.
    {"Heal and restore vitals", "Heal completely"},
    {"Launch up", "Catapult into the air"},
    {"Freeze in place", "Hold your position"},
    {"Bring the other character here", "Fetch the other character"},
    {"Wanted level to set", "Number of stars"},
    {"Set wanted level", "Get that many stars"},
    {"No random police", "No police patrols"},
    {"Infinite ammo (no reload)", "Never reload"},
    {"Explosive bullets (aimed target)", "Exploding shots"},
    {"One-shot kills (aimed target)", "One shot is enough"},
    {"Flip upright", "Back on its wheels"},
    {"Seatbelt (never fall off)", "Always strapped in"},
    {"Lights normal", "Lights by the game"},
    {"To map waypoint", "Go to your waypoint"},
    {"Into the nearest vehicle", "Get into the closest vehicle"},
    {"To the other character", "Visit the other character"},
    {"Forward 5 m", "Five metres ahead"},
    {"Up 5 m", "Five metres up"},
    {"Down 5 m", "Five metres down"},
    {"No-clip (W/S, Space/Ctrl, Shift)", "Fly through everything"},
    {"Hour +1", "One hour later"},
    {"Hour -1", "One hour earlier"},
    {"Morning (07:00)", "Clock to morning"},
    {"Noon (12:00)", "Clock to midday"},
    {"Evening (19:00)", "Clock to evening"},
    {"Midnight (00:00)", "Clock to midnight"},
    {"Freeze clock", "Stop the clock"},
    {"Follow PC clock", "Same time as your PC"},
    {"Keep this weather", "Weather stays like this"},
    {"Back to normal weather", "Let the game choose the weather"},
    {"No random trains", "Rails without trains"},
    {"No random boats", "Water without boats"},
    {"Pedestrians flee", "People run away"},
    {"Show position", "Coordinates on screen"},
    {"Log position", "Note your position"},
    {"Clear screen effects", "Remove the screen filter"},
    {"Apply", "Set this weather"},
    {"Infinite ammo", "Never reload"},
    {"Explosive bullets", "Exploding shots"},
    {"One-shot kills", "One shot is enough"},
    // 1.0.0: the headings of the weapon page. "Give all Other" has no row any more: its five things stand under their own headings,
    // and the second "Wrench" is the row "Wrench 2" (the first one kept its name, so there can be no pair).
    {"Give all Melee", "Give all Melee weapons"},
    {"Give all SMGs", "Give all Submachine guns"},
    {"Give all Special", "Give all Flare and stun guns"},
    {"Give all Sports", "Give all Sports and games"},
    {"Give all Thrown", "Give all Grenades and bombs"},
    {"Give all Tools", "Give all Tools and gadgets"},
    // 2026-12-31: one row for how much is told on the screen (notes_rules.h). "All" was what everybody had and is "Normal" now; the two
    // that showed less are "Little".
    {"Panels shown", "Amount of messages", "0>1 *>2"},
};

// The number that stands for `value` after a change like "0>1 1>2 *>0". The first part that fits counts; none fits: it stays.
inline int changedValue(std::string_view rule, int value) {
    for (const std::string_view part : textcore::cells(rule, ' ')) {
        const std::size_t arrow = part.find('>');
        if (arrow == std::string_view::npos) continue;
        int from = 0, to = 0;
        const bool any = part.substr(0, arrow) == "*";
        if (!textcore::wholeNumber(part.substr(arrow + 1), to) || (!any && !textcore::wholeNumber(part.substr(0, arrow), from))) continue;
        if (any || from == value) return to;
    }
    return value;
}

// The label a row has today; one that was never changed, or that nobody knows, comes back as it is.
// `value`, when given, is the number that was saved with it: it becomes the one that means the same today.
inline std::string newRowLabel(const std::string& old, int* value = nullptr) {
    for (const Renamed& r : kRenamed)
        if (r.before == old) {
            if (value) *value = changedValue(r.values, *value);
            return std::string(r.now);
        }
    return old;
}

// The same row on the other side of the Labs: "  [Lab]" says only that a row is locked, and it comes and goes with the versions.
// LABEL is one of today. For switches alone: ON stays ON, but the choices of a row may have been put in another order on the way.
inline std::string acrossLabs(const std::string& label, int* value = nullptr) {
    constexpr std::string_view kLab = "  [Lab]";
    if (label.size() <= kLab.size() || label.compare(label.size() - kLab.size(), kLab.size(), kLab) != 0) return label + std::string(kLab);
    return newRowLabel(label.substr(0, label.size() - kLab.size()), value);
}

}  // namespace rownames
using rownames::newRowLabel;

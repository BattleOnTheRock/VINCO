// The interface in VINCO_Launch.ini (menu/interface_file.h): what the setup assistant writes and the menu reads. No game.
#include "../menu/interface_now.h"

#include "support/check.h"

using namespace vhlayout;
using vtest::check;

int main() {
    using vhiface::Ini;
    // nothing there
    {
        const vhiface::Interface i = vhiface::read({});
        check("an empty file: nothing known, Standard proposed, nothing to take over", !i.known && i.choice == choiceOf(STANDARD) && !vhiface::pending(i));
        const vhiface::Interface old = vhiface::read({{"lang", "de"}, {"setup", "1"}, {"apply", "0"}, {"hud_apply", "3"}});
        check("an older file without hud_set: left alone, even with a counter", !old.known && !vhiface::pending(old));
    }
    // every set, written and read
    for (int set = 0; set < OWN; ++set) {
        vhiface::Interface out;
        out.choice = choiceOf(set), out.apply = 1;
        const Ini ini = vhiface::written(out);
        const vhiface::Interface in = vhiface::read(ini);
        check(std::string("set ") + kSets[set].key + ": its key, its parts, no places", ini.at("hud_set") == kSets[set].key && in.known && in.set == set && in.choice == out.choice && ini.at("hud_places").empty());
    }
    {
        const Ini ini = vhiface::written(vhiface::Interface{});
        check("Standard: the game's displays away is a part of the bundle", ini.at("hud_bundle") == "gamehud" && vhiface::needsMod(choiceOf(STANDARD), "better-life"));
        check("Standard: the status does not force its mods", !vhiface::needsMod(choiceOf(STANDARD), "needs") && ini.at("hud_bundle").find("needs") == std::string::npos);
        vhiface::Interface all;
        all.choice = choiceOf(ALL);
        check("Everything: all five parts of the bundle, each once", vhiface::written(all).at("hud_bundle") == "route-arrows map-markers threat-arrows enemy-bars gamehud");
        vhiface::Interface game;
        game.choice = choiceOf(GAME);
        check("Only the game's own: no part, no mod", vhiface::written(game).at("hud_bundle").empty() && vhiface::written(game).at("hud_parts").empty() && !vhiface::needsMod(game.choice, "better-life"));
    }
    // places
    {
        vhiface::Interface out;
        out.choice = choiceOf(HELP);
        out.spots[COMPASS] = {0.35f, 0.01f, true}, out.moved[COMPASS] = true;
        out.spots[MONEY] = {0.88f, 0.021f, false}, out.moved[MONEY] = true;
        out.spots[MIRROR] = {0.2f, 0.2f, false}, out.moved[MIRROR] = true;  // not on in this set: not written
        out.apply = 7;
        const Ini ini = vhiface::written(out);
        check("places: only what was moved and is on, a centred one as \"mid\"", ini.at("hud_places") == "money:0.8800,0.0210 compass:mid,0.0100", ini.at("hud_places"));
        vhiface::Interface in = vhiface::read(ini);
        check("places: read back", in.moved[COMPASS] && in.spots[COMPASS].mid && in.moved[MONEY] && !in.spots[MONEY].mid && std::fabs(in.spots[MONEY].x - 0.88f) < 0.0001f && !in.moved[MIRROR] && !in.moved[STATUS]);
        check("counter: 7 saved, none taken over: pending", vhiface::pending(in));
        Ini taken = ini;
        taken["hud_applied"] = "7";
        check("counter: taken over: not pending", !vhiface::pending(vhiface::read(taken)));
        taken["hud_apply"] = "8";
        check("counter: saved again: pending again", vhiface::pending(vhiface::read(taken)));
    }
    // a file somebody wrote by hand
    {
        const vhiface::Interface i = vhiface::read({{"hud_set", "help"},
                                                    {"hud_parts", "status  nonsense compass minimap"},
                                                    {"hud_places", "compass:mid,0.5 nonsense:0.1,0.1 status:1.5,0.2 minimap:0,1 arrows:0.1,0.1 weapon:0.1 money:0,3;0,4 :, status:0.25,0.75"},
                                                    {"hud_apply", "x"}});
        check("by hand: unknown keys are passed over, the parts decide the set", i.known && i.set == OWN && i.choice[static_cast<size_t>(partOf("minimap"))] && !i.choice[static_cast<size_t>(partOf("wanted"))]);
        check("by hand: a place out of the screen, without a display or half written is passed over",
              i.moved[COMPASS] && i.moved[MINIMAP] && i.moved[STATUS] && std::fabs(i.spots[STATUS].x - 0.25f) < 0.0001f && !i.moved[WEAPON] && !i.moved[MONEY]);
        check("by hand: a counter that is no number counts as none", i.apply == 0 && !vhiface::pending(i));
        const vhiface::Interface only = vhiface::read({{"hud_set", "all"}});
        check("by hand: a set without its parts means the set", only.choice == choiceOf(ALL) && only.set == ALL);
    }
    // the interface that is there already, from the menu's own files
    {
        using textcore::Lines;
        const auto on = [](const vhiface::Present& p, const char* key) { return p.is.choice[static_cast<size_t>(partOf(key))]; };
        const vhiface::Interface none;
        const vhiface::Present fresh = vhiface::present(Lines::of(""), Lines::of(""), false, "", none);
        check("now: a new player has none", !fresh.there && !fresh.is.kept);
        const std::string untouched = "choice\tDisplay\tNavigation widget\t1\nchoice\tDisplay\tRadio widget\t1\ntoggle\tDisplay\tStatus widget\t0\nchoice\tWeather\tWidget position\t0\n";
        check("now: rows as they come are none either", !vhiface::present(Lines::of(untouched), Lines::of(""), true, "", none).there);

        const std::string rows = "# saved\ntoggle\tDisplay\tStatus widget\t1\nchoice\tDisplay\tCompass widget\t2\nchoice\tDisplay\tNavigation widget\t0\nchoice\tDisplay\tStory meters widget\t2\n"
                                 "choice\tDisplay\tStatus widget: story values\t5\nchoice\tDisplay\tSpeedometer position\t1\nchoice\tWeather\tWeather widget\t3\nchoice\tWeather\tWidget position\t2\n";
        const std::string places = "[places]\nstatus=0.0000,0.8205\ncompass=0.3254,0.0000\nmeters=0.0000,0.7416\nmirror=0.7000,0.3000\n[sizes]\nstatus_size=80\n";
        const vhiface::Present p = vhiface::present(Lines::of(rows), Lines::of(places), true, "{\"on.route-arrows\":true,\"on.gamehud\":false,\"on.needs\":true}", none);
        check("now: the rows say what is on", p.there && p.is.kept && on(p, "status") && on(p, "compass") && !on(p, "navigation") && on(p, "radio") && on(p, "weather") && !on(p, "money"));
        check("now: Better Life's own list says which of its parts are on, and what it does not name is as it comes", on(p, "arrows") && !on(p, "gamehud") && on(p, "threats") && !on(p, "markers"));
        const vhiface::Present off = vhiface::present(Lines::of(rows), Lines::of(places), false, "{\"on.route-arrows\":true}", none);
        check("now: with the mod off none of them is", !on(off, "arrows") && !on(off, "threats") && !on(off, "bars"));
        check("now: places and sizes are the player's", p.is.moved[STATUS] && vhiface::samePlace(p.is.spots[STATUS], {0.f, .8205f}) && std::fabs(p.size[STATUS].h - kFull[STATUS].h * .8f) < 1e-6f && p.size[MONEY].h == kFull[MONEY].h);
        check("now: what the menu is about to centre is centred", p.is.spots[COMPASS].mid && !vhiface::present(Lines::of(rows), Lines::of(places + "[known]\ncentred=1\n"), true, "", none).is.spots[COMPASS].mid);
        check("now: one that is off keeps its place", !on(p, "mirror") && p.is.moved[MIRROR]);
        check("now: the weather in its corner is a place like any other", p.is.moved[WEATHER] && p.is.spots[WEATHER].x > .8f && p.is.spots[WEATHER].y > .5f);
        check("now: the story values stand beside what there is to choose", p.dial == DIAL_MIDDLE && p.put[STORY] && vhiface::beside(p, p.is.choice)[STORY] && !vhiface::beside(p, choiceOf(GAME))[STORY]);

        check("now: files from before the trip computer and the looks of the navigation: off, and the banner", !p.trip && p.nav == NAV_BANNER && !vhiface::beside(p, p.is.choice)[TRIP] && p.size[NAV].w == kFull[NAV].w);
        const vhiface::Present newer = vhiface::present(Lines::of(rows + "choice\tDisplay\tTrip computer widget\t1\nchoice\tDisplay\tNavigation look\t2\n"), Lines::of(places), true, "", none);
        check("now: the trip computer stands beside what there is to choose, the navigation has the size of its look",
              newer.trip && vhiface::beside(newer, newer.is.choice)[TRIP] && !vhiface::beside(newer, choiceOf(GAME))[TRIP] && newer.nav == NAV_CARD &&
                  std::fabs(newer.size[NAV].w - kNavSizes[NAV_CARD].w) < 1e-6f && std::fabs(newer.size[TRIP].h - kTripSizes[0].h) < 1e-6f);

        vhiface::Interface waits;
        waits.known = true, waits.choice = choiceOf(HELP), waits.apply = 2, waits.applied = 1;
        const vhiface::Present next = vhiface::present(Lines::of(rows), Lines::of(places), true, "", waits);
        check("now: an answer the menu has not taken over yet counts more", next.there && next.is.choice == choiceOf(HELP) && !next.is.kept);
        vhiface::Interface other = p.is;
        check("the same interface is the same", vhiface::sameInterface(p.is, other));
        other.spots[MIRROR].x = .1f;
        check("... also when one that is off would stand elsewhere", vhiface::sameInterface(p.is, other));
        other.spots[STATUS].x = .1f;
        check("... but not when one that is on does", !vhiface::sameInterface(p.is, other));
        vhiface::Interface kept = p.is;
        kept.apply = 1;
        check("file: it says what it was put together from", vhiface::read(vhiface::written(kept)).kept && !vhiface::read(vhiface::written(none)).kept);
    }
    // numbers
    {
        float v = 0;
        check("numbers: a point, never a comma", vhiface::frac(0.5f) == "0.5000" && vhiface::frac(1.f) == "1.0000" && vhiface::frac(-1.f) == "0.0000" && vhiface::frac(0.01234f) == "0.0123");
        check("numbers: read", vhiface::fracOf("0.25", v) && std::fabs(v - 0.25f) < 1e-6f && vhiface::fracOf("1", v) && v == 1.f && !vhiface::fracOf("0,25", v) && !vhiface::fracOf("", v) && !vhiface::fracOf("-0.1", v) && !vhiface::fracOf("2", v));
    }
    {
        bool each = true;
        for (int k = 0; k < kCount; ++k) {
            const int part = vhiface::partOfWidget(k);
            each = each && (part < 0 ? (k == STORY || k == MOD_METERS || k == TRIP) : kParts[part].widget == k);
        }
        check("every display but the story values, the mod meters and the trip computer is a part to choose", each);
    }
    return vtest::finish("interfacefiletest");
}

// The menu goes, for a reload or because its script died, while it holds, hides or protects somebody. Pulled in after everything it asks.
// In a reload no native works any more, so nothing here may call one before g_gameOutOfReach has been looked at: what is found is noted,
// and the menu that is loaded next gives it back (left_behind.h, NextGuards in lent_guards.inc). A new part of the menu that holds
// somebody between two ticks belongs into heldNow(), and one that changes the whole world or drives you into leaveWhatIsHeld().
vinco::Left modsHold(const Entity& e) { return g_modsHeld.of(e); }
bool heldInHand(const Entity& e) {
    const vinco::viewing::Held camera = vinco::viewing::held();
    if (g_noclipHeld.valid() && g_noclipHeld == e) return true;
    if (camera.thing.valid() && camera.thing == e) return true;
    if (g_arrival.since && g_arrival.who == e) return true;
    return listed(g_aiFrozenPeds, Ped(e)) || listed(g_aiFrozenCars, Vehicle(e));
}
std::vector<vinco::Left> heldNow() {
    std::vector<vinco::Left> all;
    const auto add = [&all](const Entity& who) -> vinco::Left& {
        all.emplace_back();
        all.back().who = who;
        return all.back();
    };
    // Your own person first: only when the menu knows again who you are, the rest finds the right one.
    if (vinco::body::borrowed()) add(vinco::body::ownPerson()).own = true;
    add(vinco::body::onTheWay()).away = true;

    // The rows of the player. They are on again when they were saved; when not, nothing of them may stay.
    vinco::Left& you = add(g_lastYou);
    you.row = true;
    you.still = g_wish.you.rooted, you.unseen = g_wish.you.unseen, you.whole = g_wish.you.unharmed, you.unhurt = g_more.zeroDamage;
    you.ignored = g_wish.law.blindPolice || g_wish.law.blindPeople;  // the ghost switches them on, too, and they are not saved then
    if (g_proofsSaved.valid) add(g_proofsSaved.ped).proofs = g_proofsSaved.mask;
    if (g_vehProofsSaved.valid) add(g_vehProofsSaved.veh).proofs = g_vehProofsSaved.mask;
    if (vinco::Left& l = add(g_noclipHeld); true) l.still = l.ghost = l.row = true;
    if (vinco::Left& l = add(g_vehGodApplied); true) l.whole = l.row = true;
    if (vinco::Left& l = add(g_vehInvisApplied); true) l.unseen = l.row = true;
    const auto frozen = [&add](const Entity& who) {
        vinco::Left& l = add(who);
        l.still = l.row = true;
    };
    for (const Ped& p : g_aiFrozenPeds) frozen(p);
    for (const Vehicle& v : g_aiFrozenCars) frozen(v);

    // What only lasts a while.
    if (const auto trip = vinco::moving::held(); trip.thing.valid()) {
        vinco::Left& l = add(trip.thing);
        l.still = true, l.onward = trip.onward, l.goal = trip.goal;
    }
    if (const auto camera = vinco::viewing::held(); camera.thing.valid()) {
        vinco::Left& l = add(camera.thing);
        l.still = true, l.ghost = l.onward = camera.flown, l.goal = camera.home;
    }
    add(vhphoneui::g_hidden).unseen = true;
    for (const Vehicle& v : vinco::fleet::helpers()) add(v).away = true;
    for (const Ped& p : vinco::dresser::helpers()) add(p).away = true;
    add(istudio::g_ent).away = true;
    add(vhgs::g_rm.glass).away = true;
    if (vinco::people::guards::kHealth[std::clamp(g_guardHealth, 0, static_cast<int>(std::size(vinco::people::guards::kHealth)) - 1)].invincible)
        for (const Ped& p : g_guards) add(p).whole = true;  // the next menu does not know them as guards
    for (const vinco::Left& l : g_modsHeld.all()) all.push_back(l);
    vhwhole::heldBy(all);
#if VINCO_RELEASE_TEST
    vhrt::heldBy(all, g_lastYou);
#endif
    all.erase(std::remove_if(all.begin(), all.end(), [](const vinco::Left& l) { return !l.who.valid() || !l.any(); }), all.end());
    return all;
}

// The script died of a fault, but natives still work: everything goes back now, and no switch of this menu counts any more.
struct LastGuards : NextGuards {
    bool wantsStill(const Entity&) const { return false; }
    bool wantsGhost(const Entity&) const { return false; }
    bool wantsUnseen(const Entity&) const { return false; }
    bool wantsWhole(const Entity&) const { return false; }
    void noticed(const Entity& e) const { noticedBut(e, false, false); }
    bool goOn(const Entity& e, const Vector3&) const { return settle(e), false; }  // nobody would set him down there
    void settle(const Entity& e) const {
        if (!(e == mover())) return NextGuards::settle(e);
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        float ground = 0.f;
        if (groundUnder(at, &ground) && at.z - ground < 3.f) return;
        if (groundZ(at, &ground)) placeAt(e, vec(at.x, at.y, ground + 1.f));
        else if (g_undoValid) placeAt(e, g_undoSpot);
    }
    void takeAway(const Entity& e) const {
        if (e == me() || e == mover()) solid(e), seen(e, true), whole(e, false), still(e, false);
        else removeEntity(e);
    }
};
bool g_whatWasHeldIsLeft = false;  // the script died and vincoStop comes later: given back once
void leaveWhatIsHeld() {
    if (std::exchange(g_whatWasHeldIsLeft, true)) return;
    // The two density getters read a number that this menu keeps up to date: back to the game's own (memory only, no native), or the number
    // stands still from now on and the menu that comes next takes it for the game's.
    for (int i = 0; i < 2; ++i) vhgs::densityUnpatch(i);
    vhgs::scaleStreets({1.f, 1.f, 1.f, 1.f});
    if (!g_gameOutOfReach) vinco::weather::lendBack();  // the sky of the snow
    // The picture, the pace of the world and the wheel.
    if (vinco::viewing::freeCameraHandle() >= 0 || vinco::viewing::wideViewHandle() >= 0 || host::cameraTaken()) g_gameOutOfReach ? vinco::leftbehind::leaveCamera() : gamesOwnCamera();
    if (g_wish.clock.pace > 0 || g_modsHeld.otherPace() || vinco::viewing::worldPaced()) g_gameOutOfReach ? vinco::leftbehind::leaveTime() : MISC::SET_TIME_SCALE(1.f);
    if (const int before = vhx::g_sunset.before()) {
        if (g_gameOutOfReach) vinco::leftbehind::leaveClock(before, vhx::g_sunset.ours());
        else if (CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE() == vhx::g_sunset.ours()) CLOCK::_SET_MILLISECONDS_PER_GAME_MINUTE(before);
        vhx::g_sunset.forget();
    }
    if (const Vehicle car = vhx::drivesOwnWay(); car.valid()) g_gameOutOfReach ? vinco::leftbehind::leavePower(car) : ownPower(car);
    if (!g_gameOutOfReach) vinco::autodrive::stop(nullptr), vhx::driveLamps(true);
    vinco::autodrive::Held drive = vinco::autodrive::held();  // also after the stop: in the game's pause it could not be taken back
#if VINCO_RELEASE_TEST
    if (!drive.you.valid() && vhrt::g_on) drive.you = g_lastYou;  // its scenes let the game drive you, in cars of their own
#endif
    if (drive.you.valid()) vinco::leftbehind::leaveDrive(drive.you, drive.car);
    if (!g_gameOutOfReach) vstudio::unpaidOffNow();  // else its note stays for the next menu
    vhback::g_hold.giveBack(), vhwhole::letGo();  // you, on the way back to where you saved

    const MenuGuards next;
    LastGuards last;
    for (vinco::Left& l : heldNow()) {
        // Your own person can only come back to somebody who can change bodies: the next menu, also after a fault.
        if (g_gameOutOfReach || l.own) next.leave(l);
        else vinco::giveLeftBack(last, l, true, true);
    }
}

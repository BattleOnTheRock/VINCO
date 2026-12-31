-- Test of inquiry.lua (docs/mod-tests.md): the officer from inside, the three answers, the days without duty. test.lua runs it as it runs scene_test.lua.
return function(T, C)
  local I, X, U, warp, shot
  local function town()
    C.town()
    I, X, U, warp, shot = T.need("H").inquiry, T.need("X"), C.U(), 0, {}
    local my = U.my
    my.off = nil
    T.later(function() I.over("the test is over") my.off = nil end)
    T.toggle("An inquiry after a shot", true) T.toggle("Calls with a witness", false)
    local ticks, after = vh.ticks, vh.after
    T.fakeVh("ticks", function() return ticks() + warp end)
    T.fakeVh("after", function(ms, fn) return after(ms > 0 and ms < 20000 and 1 or ms, fn) end)
    T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return C.day end) C.day = 10
    T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", function(p) return shot[tostring(p)] == true end)
  end
  local function comes()                          -- they come, and stand before you
    warp = warp + 26000 I.tick(vh.ticks()) T.till(300, function() return T.need("file", "=inquiry").q ~= nil end)
    local q = T.need("file", "=inquiry").q
    if q then C.put(q.ped, C.at(C.me()).x + 2, C.at(C.me()).y) end
    warp = warp + 2000 I.tick(vh.ticks()) return q
  end
  local function text() return T.panel() and T.panel().text or "no question" end
  local function answers(a, b, c) C.say(a) C.say(b) C.say(c) end

  C.outside("an inquiry after a shot", function()
    town()
    T.slide("Armed suspects", 100) local c = C.radio() local s = c.suspect shot[tostring(s)] = true C.dead(s) C.put(C.me(), C.at(s).x + 9, C.at(s).y) T.set("nextTick", 0) T.wait(20)
    T.ok("an armed one, dead by your shot: a file is open", C.call() == nil and I.busy() and T.panel() == nil, T.notices())
    local q = comes() T.ok("an officer comes to you and asks", q ~= nil and T.told("an officer from inside is on the way") and text():find("Who began?", 1, true), text())
    local was = U.my.standing answers("yes", "yes", "no") T.ok("justified, and told as it was", not I.busy() and U.my.standing == was and T.told("Nothing is noted") and I.off() == nil, T.notices())
    I.note{dead = true, armed = true, began = true} comes() if T.panel() then T.need("I", "=inquiry").over("again") end
    I.note{dead = true, armed = false} local file = T.need("file", "=inquiry") file.state, file.since = "comes", vh.ticks() - 5000 warp = warp + 3600000 T.set("call", {suspect = C.me(), kind = {}}) I.tick(vh.ticks()) T.set("call", nil)
    T.ok("you were never free for them: decided without you", not I.busy(), T.notices()) U.my.off = nil
    I.note{dead = true, armed = true, began = true} comes() was = U.my.standing answers("no", "yes", "yes") T.ok("justified, but two answers do not fit", U.my.standing == was - 6 and T.told("does not fit"), U.my.standing)
    I.note{armed = false, warned = true} comes() T.set("onDuty", true) was = U.my.standing answers("no", "no", "yes") T.ok("somebody unarmed is hurt, and you say so: half of it, and the shift is over", U.my.standing == was - 4 and T.get("onDuty") == false and I.off() == nil and T.told("You said how it was"), U.my.standing)
    I.note{armed = false, warned = false} comes() was = U.my.standing answers("yes", "yes", "yes") T.ok("three lies: all of it", U.my.standing == was - 8, U.my.standing)
    I.note{armed = true, up = true, dead = true, began = true} comes() was = U.my.standing answers(nil, nil, nil) T.ok("they had given up, and you say nothing", U.my.standing == was - 12 and I.off() == nil, U.my.standing)
  end)

  C.outside("days without duty, and the way back", function()
    town()
    I.note{dead = true, armed = false} comes() answers("no", "no", "no")
    T.ok("dead and unarmed: two days", I.off() and I.off():find("2 days to go", 1, true) and T.told("2 days to go"), I.off())
    T.press("Call me now") T.ok("no call", C.call() == nil and T.told("You are off duty because of a shot"), T.notices())
    T.toggle("On duty", true) T.ok("nor the row", T.get("onDuty") == false and T.row("On duty", "toggle").on == false)
    U.begin() T.ok("nor a shift", U.shift() == nil and T.told("No shift for you"), T.notices())
    T.toggle("Offer a shift at every station", true) T.toggle("The desk inside the station", false)
    local s = U.stations[3] C.put(C.me(), s.x + 5, s.y) U.tick(vh.ticks()) C.use("Talk about what happened") U.tick(vh.ticks()) U.tick(vh.ticks()) T.ok("while you talk no key lies over the question", text():find("What would you do another time", 1, true) ~= nil, text()) C.say("same") T.ok("the wrong answer changes nothing", I.off():find("2 days", 1, true) ~= nil and I.canTalk())
    U.tick(vh.ticks()) U.tick(vh.ticks()) I.desk() C.say("talk") T.ok("the right one takes a day", I.off() and I.off():find("one day to go", 1, true) and not I.canTalk(), I.off())
    C.day = 11 T.ok("and then you are back", I.off() == nil and U.unclean() == nil)
    U.my.off = {till = T.need("S").day() + 90} T.ok("an older save: not for ninety days", I.off() == nil)
  end)

  C.outside("every other end of an inquiry", function()
    town()
    local by = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 3, y = 3, z = 5}, 0) C.put(by, 3, 3) T.fakeVh("nearby_people", function() return {by} end)
    I.call({kind = {}, suspect = nil, shot = true}, "off") T.ok("nobody was hit", not I.busy())
    shot[tostring(by)] = true I.call({kind = {}, suspect = nil, shot = true}, "off") T.ok("a passer-by was hit", I.busy() and T.need("file", "=inquiry").facts.other == "hurt")
    C.sit(C.me(), 99) warp = warp + 26000 I.tick(vh.ticks()) T.ok("nobody stops your car for it", T.panel() == nil and T.need("file", "=inquiry").state == "waits") C.sit(C.me(), nil)
    local was = U.my.standing warp = warp + 600000 I.tick(vh.ticks()) T.ok("ten minutes, and it is decided without you", not I.busy() and U.my.standing == was - 12, U.my.standing)
    local tick = I.tick I.tick = function() end T.later(function() I.tick = tick end)      -- its look once a second takes the file out of the store again: not within these 20 ms
    I.note{dead = true, armed = false} T.emit("player_spawned", {}) T.wait(20) I.tick = tick T.ok("a load: the officer and the question are gone", not I.busy() and T.panel() == nil)
    T.ok("but the file lies in the store", type(vh.store.get("duty", {}).ask) == "table" and vh.store.get("duty", {}).ask.dead == true, tostring(vh.store.get("duty", {}).ask))
    I.tick(vh.ticks()) T.ok("the same game goes on: so does the inquiry", I.busy() and T.need("file", "=inquiry").state == "waits" and T.need("file", "=inquiry").facts.dead == true)
    was = U.my.standing warp = warp + 601000 I.tick(vh.ticks()) T.ok("and it is decided as every other one", not I.busy() and U.my.standing < was and vh.store.get("duty", {}).ask == nil, U.my.standing)
    U.my.off = nil I.note{dead = true, armed = false} T.emit("player_spawned", {}) T.wait(20) U.my.ask = nil I.tick(vh.ticks())
    T.ok("a save from before the shot has no file, and nobody asks", not I.busy())
    I.note{armed = false} I.tick = function() end T.emit("custody", {on = true, place = "x"}) T.wait(20) I.tick = tick T.ok("a cell: nobody comes there", not I.busy()) T.emit("custody", {on = false}) I.tick(vh.ticks()) T.ok("afterwards it is asked", I.busy()) I.over("done")
    I.note{dead = true, armed = false} comes() T.ok("without a free place they ask by radio", T.panel() ~= nil) T.toggle("An inquiry after a shot", false) T.ok("switched off in the middle", not I.busy() and T.panel() == nil)
    T.ok("and the file is closed for good", vh.store.get("duty", {}).ask == nil)
    I.note{dead = true} T.ok("and nobody asks", not I.busy())
  end)
end

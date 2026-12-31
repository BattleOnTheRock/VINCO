-- Test of city.lua (docs/mod-tests.md): what needs more than one service. City services is played here: its "incident_state" comes from T.emit.
-- test.lua runs it as it runs scene_test.lua.
return function(T, C)
  local M, U, S, warp, people, objects
  local function town()
    C.town()
    M, U, S, warp, people, objects = T.need("H").city, C.U(), T.need("S"), 0, {}, 0
    M.halt("again")
    T.later(function() M.halt("the test is over") end)
    T.toggle("Incidents with the other services", true) T.toggle("Calls with a witness", false)
    local ticks, after = vh.ticks, vh.after
    T.fakeVh("ticks", function() return ticks() + warp end)
    T.fakeVh("after", function(ms, fn) return after(ms > 0 and ms < 200000 and 1 or ms, fn) end)
    T.fakeVh("nearby_people", function() return people end) T.fakeVh("outfit", function() return {} end)
    T.fakeVh("spawn_object", function() objects = objects + 1 return nil end)
    T.set("onDuty", true) T.set("nextCall", 0)
  end
  local function state(id, o) local v = {id = id, kind = "crash", at = {x = 120, y = 0, z = 5}, state = "open", danger = true, fire = false, hurt = 1, trapped = 0, text = "Two cars have hit each other", police = "you"} for k, x in pairs(o or {}) do v[k] = x end T.emit("incident_state", v) T.wait(20) end
  local function tick() warp = warp + 1000 M.tick(vh.ticks()) T.wait(20) end
  local function text() return T.panel() and T.panel().text or "no question" end
  local function one(x, y) local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = y, z = 5}, 0) C.put(e, x, y) return e end
  local function take(id, o) C.put(C.me(), 0, 0) state(id, o) C.say("yes") C.put(C.me(), 118, 0) tick() end

  T.case("how far the incident is, in the units of the player", function()
    town()
    C.put(C.me(), 0, 0) state("units") C.say("yes") tick()
    T.ok("metres", tostring(T.task("incident")):find("120 m", 1, true) ~= nil, tostring(T.task("incident")))
    T.fakeVh("units", function() return "imperial" end) tick()
    T.ok("yards for whoever counts in miles", tostring(T.task("incident")):find("131 yd", 1, true) ~= nil, tostring(T.task("incident")))
    T.fakeVh("units", function() return "metric" end)
  end)

  T.case("an incident with the other services", function()
    town()
    T.till(4000, function() return T.sent("duty_role") > 0 end) local n, r = T.sent("duty_role") T.ok("the city knows who the police is", n > 0 and r.role == "police" and r.on == true)
    state("a", {police = "coming"}) T.ok("somebody else has it: no word", T.panel() == nil)
    T.mark() state("a") T.ok("offered as a call", text():find("Two cars have hit each other. The others are on their way", 1, true), text())
    C.say("yes") n, r = T.sent("incident_take") T.ok("taken, and the city hears it", n == 1 and r.id == "a" and r.role == "police" and r.on == true and M.on() and T.says("Call") == "Drive to the incident" and not U.free())
    T.ok("no other call meanwhile", C.radio() == nil and T.told("finish the current call first"))
    C.put(C.me(), 118, 0) tick() T.ok("what comes first", text():find("What comes first?", 1, true), text())
    T.mark() local was = U.my.standing C.say("road") n, r = T.sent("incident_done") T.ok("the road, and the danger is over", n == 1 and r.what == "danger" and U.my.standing == was + 1 and T.till(3000, function() return objects >= 3 end), objects)
    local j, a, b = T.need("job", "=city"), one(119, 1), one(121, 1)
    people = {a} tick() C.use("Ask what they saw") local first = text() C.say("ok") tick() T.ok("nobody is asked twice", j.near == "look", tostring(j.near))
    people = {b} tick() C.use("Ask what they saw") T.ok("the second one says something else", text() ~= first and #j.heard == 2, text()) C.say("ok")
    people = {} tick() C.use("Look at the place") T.ok("the place fits one of them", text() == j.causes[j.true_].clue and (first == j.causes[j.true_].said or true), text()) C.say("ok")
    tick() T.mark() C.say(tostring(j.true_)) n, r = T.sent("incident_done")
    T.ok("the right cause: paid, and the others hear it", n == 1 and r.what == "cause" and r.text == j.causes[j.true_].text and C.paid() == 220 and U.my.standing == was + 5, T.notices())
    tick() T.ok("somebody is still hurt: the road stays closed", j.near == nil and T.says("Call") == "Open the road when it is clear")
    state("a", {state = "clear", danger = false, hurt = 0}) T.mark() tick() C.use("Open the road") n, r = T.sent("incident_done") T.ok("open again, and over", n == 1 and r.what == "road" and not M.on() and T.task("incident") == nil and C.marks() == 0, T.notices())
    state("a") T.ok("never offered twice", T.panel() == nil)
  end)

  C.outside("every other way through an incident", function()
    town()
    take("b") local was = U.my.standing C.say("ask") T.ok("people before the road: nearly run over", U.my.standing == was - 2 and T.told("missed you both"), T.notices())
    local j = T.need("job", "=city") tick() C.use("Look at the place") C.say("ok") warp = warp + 91000 tick() T.ok("nobody walks past: the place has to do", text():find("What was it?", 1, true), text())
    was = U.my.standing C.say(tostring(j.true_ % 3 + 1)) T.ok("the wrong cause", U.my.standing == was - 5 and T.told("the insurance sends it back"), T.notices())
    state("b", {state = "over"}) T.ok("the city ends it: over", not M.on())
    state("c") T.mark() C.say("no") T.ok("not yours", not M.on() and T.sent("incident_take") == 0)
    state("d") C.say(nil) T.ok("no answer: the city sends its own", not M.on() and T.sent("incident_take") == 0)
    take("e", {kind = "rescue", danger = false}) C.say("wait") T.ok("nothing to ask about: only the road", T.need("job", "=city").step == "road" and T.told("nobody has closed the road"), T.notices())
    T.mark() T.press("Give up this call") local n, r = T.sent("incident_take") T.ok("given back", not M.on() and n == 1 and r.on == false)
    take("f") C.put(C.me(), 900, 0) T.mark() C.say("road") tick() T.wait(50) T.ok("too far away: given back", not M.on() and T.sent("incident_take") == 1 and T.told("another unit takes over"), tostring(M.on()) .. T.sent("incident_take") .. " " .. T.notices())
    take("g") T.mark() C.W().mission = true U.tick(vh.ticks()) T.ok("a mission: given back", not M.on() and T.sent("incident_take") == 1) C.W().mission = nil
    take("h") T.emit("player_spawned", {}) T.wait(20) T.ok("a load", not M.on() and T.panel() == nil and C.marks() == 0) T.set("onDuty", true) T.set("nextCall", 0)
    take("i") T.toggle("Incidents with the other services", false) T.ok("switched off in the middle", not M.on()) state("k") T.ok("and nothing is offered", T.panel() == nil) T.toggle("Incidents with the other services", true)
    T.set("onDuty", false) T.mark() T.till(4000, function() return T.sent("duty_role") > 0 end) n, r = T.sent("duty_role") T.ok("off duty: said once", r and r.on == false) state("l") T.ok("and nothing is offered either", T.panel() == nil)
  end)

  C.outside("forensics after an act of violence", function()
    town()
    local function scene(id, what, why) T.emit("crime_scene", {id = id, from = "crime-scene", kind = "assault", at = {x = 120, y = 0, z = 5}, state = what, why = why}) T.wait(20) end
    local function there(id, o) o = o or {} o.kind = o.kind or "violence" take(id, o) C.say("road") local j = T.need("job", "=city") j.step = "road" return j end
    local j = there("s", {hurt = 2}) state("s", {kind = "violence", danger = false, hurt = 0}) T.mark() tick() T.ok("the place can be closed off", j.near == "close", tostring(j.near))
    C.use("Close the place off and call forensics") local n, r = T.sent("crime_scene_ask") T.ok("asked for, with the most that were hurt", n == 1 and r.kind == "assault" and r.hurt == 2 and r.id == "s" and r.from == "police-duty", r and r.hurt)
    scene("s", "closing") tick() T.ok("while they work the road is not yours to open", j.near == nil and T.says("Call") == "Forensics is at work: the road stays closed", T.says("Call"))
    state("s", {kind = "violence", state = "over", danger = false, hurt = 0}) T.ok("the others are gone, you stay", M.on())
    T.mark() scene("s", "opening") n, r = T.sent("incident_done") T.ok("then it is over, and paid", not M.on() and r and r.what == "road" and C.paid() == 260, C.paid())
    j = there("t", {hurt = 1, danger = false}) tick() C.use("Close the place off and call forensics") T.mark() scene("t", "none", "it is switched off") tick() T.ok("nobody can: you hear why, and open the road", T.told("nobody can close it off") and j.near == nil and M.on(), T.notices()) M.over("enough")
    j = there("u", {hurt = 1, danger = false}) tick() C.use("Close the place off and call forensics") T.mark() warp = warp + 5000 tick() T.ok("no answer at all: it goes on without them", T.told("nobody is free for that today") and j.asked == nil, T.notices()) M.over("enough")
    there("v", {hurt = 0, danger = false}) tick() T.ok("nobody hurt: no forensics", T.need("job", "=city").near == "road", tostring(T.need("job", "=city").near)) M.over("enough")
    j = there("o", {hurt = 1, danger = false}) j.own = true tick() C.use("Close the place off and call forensics") scene("o", "closing") T.mark() scene("o", "opening") T.ok("your own shots on duty: not told before the end", T.sent("crime_scene_result") == 0) scene("o", "over") scene("o", "over")
    n, r = T.sent("crime_scene_result") T.ok("then it is known who fired, once", n == 1 and r.id == "o" and r.state == "known" and r.from == "police-duty", n)
    scene("x", "closed") objects = 0 take("w") C.say("road") T.wait(60) T.ok("barriers stand there already: no cones of ours", objects < 3 and T.need("job", "=city").set == nil, objects)
  end)

  C.outside("a chase and shots that need the others", function()
    town()
    local dead = one(3, 3) C.dead(dead)
    local c = {suspect = one(1, 1), car = one(2, 2), kind = {}} T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return C.engine end) C.engine = 1.0
    T.fake("ENTITY::GET_ENTITY_HEALTH", function(p) return p == people[1] and 40 or 200 end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
    T.mark() M.crash(c) T.ok("a car that only stands there needs nobody", T.sent("incident_open") == 0)
    C.engine = 0.1 M.crash(c) local n, r = T.sent("incident_open") T.ok("a wreck does", n == 1 and r.kind == "crash" and r.danger == true and r.mine == true and r.hurt == 0 and r.from == "police-duty") M.crash(c) T.ok("once", T.sent("incident_open") == 1)
    M.ended(c, "arrest") local k, d = T.sent("incident_done") T.ok("the driver is caught: no danger any more", k == 1 and d.id == r.id and d.what == "danger")
    state(r.id) T.ok("and the place is yours without a question", M.on() and T.panel() == nil and T.sent("incident_take") == 0) M.over("enough")
    T.mark() M.ended({suspect = c.suspect, kind = {}}, "dead") T.ok("no shots: nothing", T.sent("incident_open") == 0)
    people = {dead} M.ended({suspect = c.suspect, kind = {}}, "arrest", {one(4, 4)}) T.ok("your backup is well: nothing", T.sent("incident_open") == 0)
    M.ended({suspect = c.suspect, kind = {}}, "arrest", {dead}) n, r = T.sent("incident_open") T.ok("one of your backup fell, and you never fired: the others come", n == 1 and r.kind == "violence", n) T.mark()
    people = {one(5, 5), dead} M.ended({suspect = c.suspect, shot = true, kind = {}}, "arrest") n, r = T.sent("incident_open") T.ok("shots, and somebody else is hurt", n == 1 and r.kind == "violence" and r.hurt == 1, r and r.hurt)
    T.mark() M.halt("a load") n, r = T.sent("incident_over") T.ok("a load: what we opened is called off, once", n >= 1 and r.from == "police-duty") T.mark() M.halt("again") T.ok("and not again", T.sent("incident_over") == 0)
  end)
end

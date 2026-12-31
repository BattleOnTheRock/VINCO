-- Test of order.lua (docs/mod-tests.md): an arrest from a distance, step after step. test.lua runs it.
return function(T, C)
  local U, H, O, W, did, kneels, lies
  local function town()
    C.town(1) U, H, W = C.U(), T.need("H"), C.W() O, did = H.order, {}
    T.toggle("Orders from a distance", true) T.toggle("Cars that fit a description", false) T.toggle("Search whoever you arrest", false) T.toggle("A report after an arrest", false) T.toggle("Calls that turn out differently", false) T.set("onDuty", true)
    for _, t in ipairs({"TASK_HANDS_UP", "TASK_LEAVE_ANY_VEHICLE", "TASK_ACHIEVE_HEADING", "TASK_FLEE_PED", "TASK_START_SCENARIO_IN_PLACE_HASH"}) do T.fake("TASK::" .. t, function(p, ...) did[#did + 1] = {t, C.id(p), ...} end) end
    T.fake("VEHICLE::SET_VEHICLE_ENGINE_ON", function(c, on, _, stays) did[#did + 1] = {"engine", C.id(c), on, stays} end) T.fake("VEHICLE::BRING_VEHICLE_TO_HALT", function(c) did[#did + 1] = {"halt", C.id(c)} end)
    T.fake("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", function(c) did[#did + 1] = {"free", C.id(c)} end) T.fake("PED::GET_PED_BONE_COORDS", function(_, b) return {x = 0, y = 0, z = b == vh.joaat("skel_head") and (kneels and 0.9 or 1.6) or 0.1} end) T.fakeVh("adopt", function() return true end)
    local S = T.need("S") T.keep(S) S.runs = function() return lies == true end
    T.later(function() O.over("the test is over") if C.call() then T.need("close")() end T.set("onDuty", false) end)
  end
  local function times(what) local k, last = 0, nil for _, d in ipairs(did) do if d[1] == what then k, last = k + 1, d end end return k, last end
  local function stands(nature)                   -- a chase, and their car stands 15 m from you
    if C.call() then T.need("close")() end
    O.over("the next one") T.need("arrest").stop() did, kneels, lies = {}, false, false C.sit(C.me(), nil) C.put(C.me(), 0, 0)
    local s = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 1, y = 1, z = 5}, 0) local car = C.car() C.put(s, 15, 0) C.put(car, 15, 0) C.sit(s, car)
    H.chase(s, car, {text = "a stolen car refusing to stop", pay = 900, act = "cartheft", nature = nature or "gives"}) C.pace(0) did = {} T.mark()
    local c = C.call() c.stuck = 8 O.holds(c, s, C.me(), 15, vh.ticks()) T.wait(20)
    return s, c, car
  end
  local function now_() local r = T.get("run", "=order") if r and r.doing then r.doing.at = 0 end end
  local function step(s, c, id, d) if not T.panel() or T.panel().kind == "prompt" then if not T.panel() then O.holds(c, s, C.me(), d or 15, vh.ticks()) end C.use("Give them orders") end C.say(id) now_() if c.state == "driving" then O.holds(c, s, C.me(), d or 15, vh.ticks()) else O.tick(c, s, C.me(), d or 15, vh.ticks()) end end
  local function out(s, c) C.sit(s, nil) O.out(c, s, C.me(), vh.ticks()) end

  C.outside("patrol: from a distance, step after step", function()
    town() C.luck(0)
    local s, c, car = stands() T.ok("their car is held, and a key is there", O.on() and times("halt") == 1 and times("TASK_LEAVE_ANY_VEHICLE") == 0 and T.panel() and T.panel().kind == "prompt", T.effects())
    C.use("Give them orders") local p = T.panel() T.ok("in the car: engine and out", p and #p.options == 2 and p.options[1].text == "Engine off!", p and #p.options)
    C.say("engine") T.ok("not at once", times("engine") == 0 and T.get("run", "=order").doing ~= nil) now_() O.holds(c, s, C.me(), 15, vh.ticks()) local _, e = times("engine") T.ok("then the engine is off", e and e[3] == false and T.told("the engine is off"), T.notices())
    step(s, c, "out") T.ok("they get out", times("TASK_LEAVE_ANY_VEHICLE") == 1) out(s, c) T.ok("hands up, and nobody runs", c.state == "hands up" and times("TASK_FLEE_PED") == 0 and times("TASK_HANDS_UP") == 1 and times("free") == 1 and T.told("they are out, hands up"), T.notices())
    T.ok("their car can be started again", select(2, times("engine"))[4] == false and select(2, times("engine"))[3] == false)
    step(s, c, "turn") local r = T.get("run", "=order") local _, h = times("TASK_ACHIEVE_HEADING") T.near("their back to you", math.abs(h[3]), math.pi / 2, .05) r.upAt = 0 O.tick(c, s, C.me(), 15, vh.ticks()) _, h = times("TASK_HANDS_UP") T.ok("hands up again, and they do not turn to you", h[4] == nil, tostring(h[4]))
    r.handsAt = vh.ticks() - 15000 local was = times("TASK_HANDS_UP") O.tick(c, s, C.me(), 15, vh.ticks()) T.ok("said again before the game ends it", times("TASK_HANDS_UP") == was + 1)
    kneels = true step(s, c, "ground") if r.look then r.look.at = 0 end O.tick(c, s, C.me(), 15, vh.ticks()) T.ok("the game lets them kneel: said", r.down == "kneel" and T.told("they kneel"), T.notices())
    C.use("Give them orders") p = T.panel() T.ok("only your last word is left", p and #p.options == 1 and p.options[1].id == "come") C.say("come") O.tick(c, s, C.me(), 15, vh.ticks()) T.ok("no key after it", T.panel() == nil, T.panel() and T.panel().text)
    C.luck(0.5) c.covered = 0 O.tick(c, s, C.me(), 3, vh.ticks()) T.ok("you come: up again for the cuffs", r.down == nil and c.covered > 0 and c.state == "hands up") T.ok("and it stands in the book", O.how(c) == "distance")
    C.arrest() local l = H.book.my.list T.ok("arrested from a distance", l[#l].how == "distance" and not O.on(), l[#l].how)
  end)

  C.outside("patrol: from a distance, the bad ways", function()
    town() C.luck(0)
    local s, c = stands() step(s, c, "out") out(s, c) step(s, c, "ground") local r = T.get("run", "=order") r.look.at = 0 O.tick(c, s, C.me(), 15, vh.ticks()) T.ok("no kneeling: they lie down instead", times("TASK_START_SCENARIO_IN_PLACE_HASH") == 2 and r.look and r.look.how == "lie")
    r.look.at = 0 O.tick(c, s, C.me(), 15, vh.ticks()) T.ok("nor that: standing, hands up, and the arrest goes on", r.look == nil and r.down == nil and T.told("they stay where they are, hands up") and c.state == "hands up", T.notices())
    s, c = stands("runs") C.luck(0.99) step(s, c, "out") T.ok("somebody who wants to run, runs here", not O.on() and T.told("they do not listen") and times("free") == 1 and O.holds(c, s, C.me(), 15, vh.ticks()) == false, T.notices())
    s, c = stands("runs") c.kind.armed = "weapon_pistol" step(s, c, "out") T.ok("armed: nobody tells you that they only want to get away", T.told("Careful, they are armed") and not T.told("they try to get away"), T.notices())
    s, c = stands("gives") for _ = 1, 2 do step(s, c, "engine") end T.ok("no, and no again", O.on() and T.told("Say it again"), T.notices()) step(s, c, "engine") T.ok("a third time: they are off", not O.on())
    C.luck(0) s, c = stands("runs") step(s, c, "out") out(s, c) O.tick(c, s, C.me(), 5, vh.ticks()) T.ok("much left out: they run when you come", c.state == "running" and T.told("saw their chance") and times("TASK_FLEE_PED") == 1, T.notices())
    T.ok("each step makes it less likely", O.risk("runs", {}) == 35 and O.risk("runs", {turn = true}) < 22 and O.risk("runs", {engine = true, turn = true, ground = true}) < 6)
    s, c = stands() T.get("run", "=order").wordAt = vh.ticks() - 7000 T.ok("no word in six seconds: as ever", O.holds(c, s, C.me(), 15, vh.ticks()) == false and not O.on() and times("free") == 1) T.ok("and not once more", O.holds(c, s, C.me(), 15, vh.ticks()) == false and not O.on())
    s, c = stands() step(s, c, "out") T.get("run", "=order").leaves = vh.ticks() - 8000 T.ok("the door is stuck: as ever", O.holds(c, s, C.me(), 15, vh.ticks()) == false and not O.on())
    s, c = stands() T.ok("you walk up without a word: as ever", O.holds(c, s, C.me(), 4, vh.ticks()) == false and not O.on())
    s, c = stands() C.pace(12) T.ok("the car moves on: the chase goes on", O.holds(c, s, C.me(), 15, vh.ticks()) == false and not O.on()) C.pace(0)
    s, c = stands() C.sit(s, nil) T.ok("out without a word: they run as ever", O.out(c, s, C.me(), vh.ticks()) == false and not O.on())
    for _, e in ipairs({{"a load", function() T.emit("player_spawned", {}) end}, {"a mission", function() W.mission = true T.wait(400) W.mission = nil end}, {"the call is handed back", function() T.press("Give up this call") end}, {"they die", function() C.dead(s) T.wait(400) end}}) do
      T.set("onDuty", true) s, c = stands() C.use("Give them orders") e[2]() T.wait(80) O.look() T.ok(e[1] .. ": key, question and brake are given back", not O.on() and C.call() == nil and times("free") == 1, T.notices())
    end
    T.toggle("Orders from a distance", false) T.set("onDuty", true) s, c = stands() T.ok("switched off: as before", not O.on() and times("halt") == 0)
  end)
end

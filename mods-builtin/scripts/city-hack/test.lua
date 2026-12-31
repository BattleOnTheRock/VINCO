-- Test of City hack (docs/mod-tests.md): what is in front of you, the signal, what each hack does and leaves behind, battery and trace by
-- the clock of the game, the ranks, what is never touched. The cars are made up. The last case asks real cars near you.
local ENGINE, ALARM, RAISE = "VEHICLE::SET_VEHICLE_ENGINE_ON", "VEHICLE::SET_VEHICLE_ALARM", "PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"
local HALT, FREE = "VEHICLE::BRING_VEHICLE_TO_HALT", "VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT"
local my = T.need("my")
local w
local KEY = {sultan = 11, boat = 12, train = 13, policeb = 14}
local ONE = {__eq = function(a, b) return a.id == b.id end, __tostring = function(a) return "car " .. a.id end}
local function car(id, x, more) local c = {id = id, x = x, y = 10, z = 0, model = "sultan", driver = true} for k, v in pairs(more or {}) do c[k] = v end w.cars[id] = c return c end
local function of(e) return type(e) == "table" and e.id and (w.cars[e.id] or {gone = true, x = 0, y = 0, z = 0}) or nil end
local real = vh.native
local function stage(done)
  T.set("held", {})
  w = {cars = {}, did = {}, minute = 720000, stars = 0, at = {x = 0, y = 0, z = 0}, luck = 1}
  T.keep(my) my.done, my.battery, my.trace, my.earned, my.at, my.machines = done or 0, 4, 0, 0, nil, {}
  T.fakeVh("native", function(name, ...)
    local c = of((...))
    if not c then return real(name, ...) end
    local on = select(2, ...)
    local short = name:match("::(.*)")
    if short == "DOES_ENTITY_EXIST" then return not c.gone end
    if short == "IS_ENTITY_DEAD" then return c.dead == true end
    if short == "GET_ENTITY_COORDS" then return {x = c.x, y = c.y, z = c.z} end
    if short == "IS_ENTITY_A_MISSION_ENTITY" then return c.mission == true end
    if short == "GET_ENTITY_HEIGHT_ABOVE_GROUND" then return c.high or 0.5 end
    if short == "GET_PED_IN_VEHICLE_SEAT" then return c.driver and 1 or nil end
    if short == "IS_VEHICLE_ALARM_ACTIVATED" then return c.alarm == true end
    if short == "SET_VEHICLE_ALARM" then c.alarm = on end
    if short == "GET_ENTITY_SPEED" then return c.speed or 0 end
    if short == "BRING_VEHICLE_TO_HALT" then c.speed = (c.speed or 0) * 0.5 c.braked = true end
    if short == "STOP_BRINGING_VEHICLE_TO_HALT" then c.braked = false end
    if short == "SET_VEHICLE_ENGINE_ON" then c.off = not on c.times = (c.times or 0) + 1 c.blocked = select(4, ...) == true end
    return nil
  end)
  T.fakeVh("adopt", function(e) local c = of(e) c.asked = (c.asked or 0) + 1 if c.gone then return false, "gone" elseif c.no or c.mission then return false, c.no or "mission" end c.mission, c.ours = true, true return true end)
  T.fakeVh("release", function(e) local c = of(e) c.given = (c.given or 0) + 1 if not c.ours then return false, "not yours" end c.mission, c.ours = false, nil if c.gone then return false, "gone" end return true end)
  T.fakeVh("mission", function() return w.story == true end)
  T.fakeVh("story_person", function(e) return e == 1 and w.lead == true end)      -- the driver of every made-up car is "1"
  T.fakeVh("world_to_screen", function(x) return 0.5 + x / 100, 0.5 end)
  T.fakeVh("aimed_entity", function() return w.aimed end)
  T.fakeVh("model_key", function(e) local c = of(e) return c and KEY[c.model] or 1 end)
  T.fakeVh("model_name", function(k) for name, key in pairs(KEY) do if key == k then return name, "vehicle" end end return "sultan", "vehicle" end)
  T.fakeVh("nearby_vehicles", function(r) local out = {} for id, c in pairs(w.cars) do if not c.gone and math.sqrt((c.x - w.at.x) ^ 2 + (c.y - w.at.y) ^ 2) <= r then out[#out + 1] = setmetatable({id = id}, ONE) end end table.sort(out, function(a, b) return a.id < b.id end) return out end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = w.at.x, y = w.at.y, z = w.at.z} end)
  T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.mine end)
  T.fake("VEHICLE::IS_THIS_MODEL_A_BOAT", function(k) return k == KEY.boat end) T.fake("VEHICLE::IS_THIS_MODEL_A_TRAIN", function(k) return k == KEY.train end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end) T.fake(RAISE, function(_, k) w.stars = k end)
  local S = T.need("S") T.keep(S) S.minute = function() return w.minute end S.day = function() return w.minute // 1440 end S.area = function() return "Test Beach" end
  local luck = math.random
  T.later(function() math.random = luck T.need("letAllGo")() T.set("busy", false) T.set("asking", nil) T.set("quietTill", 0) end)
  T.set("busy", false) T.set("asking", nil) T.set("quietTill", 0)
  T.toggle("Remember the signal", false) T.toggle("Car alarms (in testing)", true) T.purse(0, 0) T.mark()
end
local function press() T.set("quietTill", 0) T.press("Look for a signal") return T.panel() end
local function has(id) local p = T.panel() for _, o in ipairs(p and p.options or {}) do if o.id == id then return true end end return false end
local function hack(id) press() if not has(id) then return false end T.answer(id) T.wait(100) return true end

T.case("the machines", function()
  local m = T.need("MACHINES") T.ok("170 real ones", #m == 170, #m)
end)
T.case("what is in front of you", function()
  stage() press() T.ok("nothing", T.panel() == nil and T.told("nothing in front"), T.notices())
  car(1, 20) car(2, 2) press() T.ok("the car in the middle", has("stall") and has("alarm") and not has("machine") and not has("all"))
  T.answer("stall") T.wait(100) T.ok("that one, not the other", w.cars[2].off == true and not w.cars[1].off)
  stage() car(1, 20) car(2, 2) w.aimed = setmetatable({id = 1}, ONE) hack("stall") T.ok("what you aim at comes first", w.cars[1].off == true and not w.cars[2].off)
  stage() car(1, 2) w.story = true press() T.ok("not in a mission", T.panel() == nil and T.told("no signal now"), T.notices())
end)
T.case("a car stands still, and goes on", function()
  stage() local c = car(1, 2, {speed = 22}) hack("stall") T.wait(2000) T.ok("it brakes until it stands", c.braked == true and c.speed <= 0.5, tostring(c.speed))
  T.ok("held off again and again", c.off and c.times >= 5, c.times)
  T.wait(6000) T.ok("after seven seconds the driver has it back", c.off == false, tostring(c.off))
  local p = car(2, 1, {driver = false}) hack("stall") T.wait(8000) T.ok("a parked one is not started", p.off == true) T.ok("but it starts for whoever gets in", p.blocked == false)
  stage() c = car(1, 2) hack("stall") w.story = true T.wait(700) T.ok("a mission begins: at once", c.off == false)
  stage() c = car(1, 2, {speed = 10}) hack("stall") T.wait(700) w.mine = setmetatable({id = 1}, ONE) T.wait(700)
  T.ok("you get into it: yours now, it runs again at once", c.off == false and c.braked == false and #T.get("held") == 0, tostring(c.off))
  stage() c = car(1, 2, {speed = 10}) hack("stall") T.wait(700) T.emit("player_spawned", {}) T.wait(100)
  T.ok("you went down beside it and are back: it is let go", c.off == false and c.braked == false and #T.get("held") == 0, tostring(c.off))
  stage() c = car(1, 2, {speed = 10}) hack("stall") T.wait(700) T.ok("held again", c.off == true and #T.get("held") == 1, tostring(c.off)) T.need("letAllGo")() T.need("save")()
  T.ok("the mod is switched off: the car runs again, the battery it cost stays used", c.off == false and c.braked == false and #T.get("held") == 0 and vh.store.get("my").battery == my.battery, tostring(c.off))
end)
T.case("a car is ours only as long as it is held", function()
  local ENDS = {
    {"the time is over", function() T.wait(8000) end}, {"a mission begins", function() w.story = true T.wait(700) end}, {"you get into it", function() w.mine = setmetatable({id = 1}, ONE) T.wait(700) end},
    {"it is no longer there", function(c) c.gone = true T.wait(700) end}, {"you went down and are back", function() T.emit("player_spawned", {}) T.wait(100) end}, {"the mod is switched off", function() T.need("letAllGo")() end}}
  for _, e in ipairs(ENDS) do
    stage() local c = car(1, 2, {speed = 10}) hack("stall") T.ok("ours, the game does not clear it away: " .. e[1], c.ours == true and c.asked == 1, tostring(c.asked))
    e[2](c) T.ok("the game's again: " .. e[1], not c.ours and c.given == 1 and #T.get("held") == 0, tostring(c.given))
  end
  stage() local c = car(1, 2, {speed = 10}) hack("stall") hack("alarm") T.ok("the engine and the alarm of one car: taken over once", c.asked == 1 and #T.get("held") == 2 and c.alarm == true, tostring(c.asked) .. " " .. T.notices())
  T.wait(8000) T.ok("the engine runs again, the alarm goes on: still ours", c.off == false and c.ours == true and not c.given) T.wait(14000) T.ok("the alarm is over: the game's again", not c.ours and c.given == 1 and c.alarm == false, tostring(c.given))
  hack("stall") hack("alarm") T.need("letAllGo")() T.ok("both at once: given back once", not c.ours and c.given == 2 and c.off == false and c.alarm == false, tostring(c.given))
  for _, x in ipairs({{"story", "it is protected"}, {"mission", "it is protected"}, {"taken", "it is protected"}, {"full", "it is protected"}, {"gone", "it is gone"}}) do
    for _, id in ipairs({"stall", "alarm"}) do
      stage() c = car(1, 2, {no = x[1]}) hack(id) T.ok("the menu says no (" .. x[1] .. "), " .. id .. ": nothing is done, it says why, the battery is back", not c.off and not c.alarm and T.told(x[2]) and my.battery == 4 and #T.get("held") == 0, T.notices())
    end
  end
  stage(60) car(1, 2, {no = "story"}) c = car(2, 4) hack("all") T.ok("every car at once: the one that is refused is left alone", not w.cars[1].off and c.off == true and T.told("1 cars stand still"), T.notices())
end)
T.case("the alarm", function()
  stage() local c = car(1, 2, {driver = false}) hack("alarm") T.ok("it goes off", c.alarm == true and T.told("alarm goes off"), T.notices())
  T.wait(21000) T.ok("20 seconds", c.alarm == false)
  T.toggle("Car alarms (in testing)", false) press() T.ok("switched off: not offered", has("stall") and not has("alarm"))
end)
T.case("never touched", function()
  for _, x in ipairs({{"a car of a mission", {mission = true}, "protected"}, {"a train", {model = "train"}, "no signal"}, {"a boat", {model = "boat"}, "no signal"}, {"something in the air", {high = 30}, "no signal"}, {"a police car, at first", {model = "policeb"}, "guarded"}}) do
    stage() local c = car(1, 2, x[2]) w.aimed = setmetatable({id = 1}, ONE) hack("stall") T.ok(x[1], not c.off and T.told(x[3]) and my.battery == 4, T.notices())
  end
  stage(25) local c = car(1, 2, {model = "policeb"}) hack("stall") T.ok("from the third rank on also the police", c.off == true, T.notices())
  stage() c = car(1, 2) w.lead = true hack("stall") T.ok("somebody of the story drives it", not c.off and T.told("protected") and my.battery == 4, T.notices())
  w.lead = false c.driver = false hack("stall") T.ok("the same car without them", c.off == true, T.notices())
end)
T.case("a cash machine", function()
  stage() local m = T.need("MACHINES")[1] w.at = {x = m.x + 2, y = m.y, z = m.z} press()
  T.ok("beside you", has("machine")) T.answer("machine") T.wait(100)
  local sum = vh.cash() T.ok("a few notes", sum >= 40 and sum <= 120 and my.earned == sum and T.sent("income") == 1, sum)
  hack("machine") T.ok("then it is out of order", vh.cash() == sum and T.told("out of order") and my.battery == 2, T.notices())
  w.minute = w.minute + 2880 hack("machine") T.ok("two days later again", vh.cash() > sum, vh.cash())
end)
T.case("battery and trace", function()
  stage() car(1, 2) T.toggle("The trace leads the police to you", false)
  for _ = 1, 4 do hack("stall") end T.ok("four, then it is empty", my.battery == 0 and my.done == 4) T.mark() hack("stall") T.ok("it says so", T.told("battery is too low") and my.done == 4, T.notices())
  T.near("12 for each", my.trace, 48, 0.1)
  w.minute = w.minute + 240 press() T.ok("four hours: two are back", my.battery == 2, my.battery) T.near("and 24 are gone", my.trace, 24, 0.1)
  w.minute = w.minute - 5000 T.wait(100) press() T.ok("an older save changes nothing", my.battery == 2)
end)
T.case("traced", function()
  stage() car(1, 2) T.toggle("The trace leads the police to you", true)
  math.random = function(a, b) return a and 1 or 0 end
  my.trace = 30 hack("stall") T.ok("below 60 never", w.stars == 0, my.trace)
  my.trace = 70 T.mark() hack("stall")
  T.ok("above it: a star, and it is written down", w.stars == 1 and T.sent("offence") == 1 and T.sent("police_called") == 1 and my.trace == 25, T.notices())
  w.stars = 3 my.trace = 70 my.battery = 4 hack("stall") T.ok("you have stars: none are taken or added", w.stars == 3)
end)
T.case("remember the signal", function()
  stage() local c = car(1, 2) T.toggle("Remember the signal", true)
  hack("stall") T.wait(300) local _, line = T.task("city-hack") local shown = line and line.mid
  T.ok("four digits are shown", shown ~= nil and #shown == 7, shown) T.wait(2800)
  local p = T.panel() local right, two = nil, {} for _, o in ipairs(p and p.options or {}) do if o.text == shown then right = o.id end two[o.text] = true end
  local kinds = 0 for _ in pairs(two) do kinds = kinds + 1 end T.ok("three different ones, one is right", right ~= nil and kinds == 3, kinds)
  T.answer(right) T.wait(200) T.ok("right: it works", c.off == true)
  hack("stall") T.wait(3100) T.mark() T.answer("a") T.wait(200) T.ok("wrong: battery gone, more trace", my.battery == 2 and math.abs(my.trace - 34) < 0.1 and T.told("wrong signal") and my.done == 1, my.trace)
  hack("stall") T.wait(3100) T.answer(nil, "timeout") T.wait(200) T.ok("too slow is wrong, too", my.battery == 1 and my.done == 1 and T.get("busy") == false)
  my.battery, my.trace = 4, 0 T.mark() hack("stall") T.wait(3100) T.answer(nil, "scene") T.wait(200)
  T.ok("the game takes the question away: no mistake of yours, the battery is back", my.battery == 4 and my.trace == 0 and not T.told("wrong signal") and T.get("busy") == false, my.battery .. ", " .. my.trace .. " " .. T.notices())
  local talk = vh.talk T.fakeVh("talk", function(t) if t.name == "Signal" then return nil end return talk(t) end)
  T.mark() hack("stall") T.wait(3100) T.fakeVh("talk", talk)
  T.ok("the question cannot be put: the same", my.battery == 4 and my.trace == 0 and not T.told("wrong signal") and T.get("busy") == false, my.battery .. ", " .. my.trace)
  hack("stall") T.wait(1000) w.story = true T.wait(2200) w.story = false
  T.ok("a mission begins while the signal shows: the battery is back", my.battery == 4 and my.trace == 0 and T.get("asking") == nil and T.get("busy") == false, my.battery .. ", " .. my.trace)
end)
T.case("a load in the middle of the signal", function()
  local function signal() local p = T.panel() return p ~= nil and p.name == "Signal" end
  stage() local c = car(1, 2) T.toggle("Remember the signal", true) hack("stall") T.wait(500) T.emit("player_spawned", {}) T.wait(3200)
  T.ok("no question from before it, and no line", not signal() and T.task("city-hack") == nil) T.ok("and no trace", my.trace == 0, my.trace)
  my.battery = 4 hack("stall") T.wait(3100) T.ok("the question stands", signal()) T.emit("player_spawned", {}) T.wait(100) T.ok("it goes with a load", not signal())
end)
T.case("locked up: no phone, no hack", function()
  stage() local c = car(1, 2) T.later(function() T.emit("custody", {on = false}) end)
  T.emit("custody", {on = true, place = "station"}) T.wait(60) T.mark() press()
  T.ok("in a cell nothing is offered, and it says why", not c.off and T.told("your phone is with your things while you are locked up"), T.notices())
  T.ok("no battery is used and no trace left", my.battery == T.need("FULL") and my.trace == 0, my.battery)
  T.emit("custody", "x") T.wait(60) T.mark() press() T.ok("a word that is no table changes nothing", T.told("while you are locked up"), T.notices())
  T.emit("custody", {on = false}) T.wait(60) T.ok("out again: the hack works", hack("stall") and c.off == true, tostring(c.off))
end)
T.case("ranks, and every car at once", function()
  stage(59) for i = 1, 5 do car(i, i * 2) end car(9, 1, {mission = true}) press() T.ok("not yet", not has("all")) T.answer("stall") T.wait(100)
  T.ok("the fourth rank", T.told("Ghost"), T.notices()) my.battery = 4 T.toggle("The trace leads the police to you", false) hack("all")
  local c = 0 for i = 1, 5 do if w.cars[i].off then c = c + 1 end end T.ok("all but the one of the mission", c == 5 and not w.cars[9].off, c)
end)

-- In the game: does a real car obey? Two cars near you, one with a driver and one without; both are as before afterwards.
T.case("real cars", function()
  if T.rehearsal then return T.skip("real cars", "only in the game") end
  local n = vh.native
  if vh.mission() ~= false then return T.skip("real cars", "not in a mission") end
  local driven, parked
  T.till(20000, function()
    for _, c in ipairs(vh.nearby_vehicles(90, 32) or {}) do
      local key, d = vh.model_key(c) or 0, n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", c, -1)
      if not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", c) and not n("VEHICLE::IS_THIS_MODEL_A_BOAT", key) and d ~= n("PLAYER::PLAYER_PED_ID") then
        if d ~= nil and d ~= 0 then if n("ENTITY::GET_ENTITY_SPEED", c) > 3 then driven = driven or c end else parked = parked or c end
      end
    end
    return driven and parked
  end)
  if not driven then T.skip("a car that drives", "none near you") else
    local before = n("ENTITY::GET_ENTITY_SPEED", driven)
    local till, low = vh.ticks() + 8000, 1e9
    while vh.ticks() < till and n("ENTITY::DOES_ENTITY_EXIST", driven) do n(ENGINE, driven, false, true, true) if low > 0.5 then n(HALT, driven, math.max(5.0, math.min(low, before) * 1.5), 1, false, false) end T.wait(300) low = math.min(low, n("ENTITY::DOES_ENTITY_EXIST", driven) and n("ENTITY::GET_ENTITY_SPEED", driven) or low) end
    T.value("speed before, and the least in 8 s with the engine off, m/s", string.format("%.1f, %.1f", before, low))
    T.look(low < before * 0.4 and "a car that drives: it rolls to a stop" or "a car that drives: it did not slow down", "engine held off, and the brakes")
    T.shot("stalled car")
    if n("ENTITY::DOES_ENTITY_EXIST", driven) then
      n(FREE, driven) n(ENGINE, driven, true, false, false)
      T.value("it drives on after, ms", T.till(10000, function() return n("ENTITY::DOES_ENTITY_EXIST", driven) and n("ENTITY::GET_ENTITY_SPEED", driven) > 3 end) and "yes" or "not within 10 s")
    end
  end
  if not parked then return T.skip("a parked car", "none near you") end
  T.value("alarm of a parked car before", tostring(n("VEHICLE::IS_VEHICLE_ALARM_ACTIVATED", parked)))
  T.value("its doors", tostring(n("VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS", parked)))
  n(ALARM, parked, true) T.wait(1500)
  local on = n("VEHICLE::IS_VEHICLE_ALARM_ACTIVATED", parked)
  T.value("after it was asked for", tostring(on)) T.look(on and "a parked car: the alarm goes off, listen for it" or "a parked car: the game says no alarm", "SET_VEHICLE_ALARM alone")
  T.wait(4000) n(ALARM, parked, false) T.wait(800)
  T.value("and switched off", tostring(n("VEHICLE::IS_VEHICLE_ALARM_ACTIVATED", parked)))
end)

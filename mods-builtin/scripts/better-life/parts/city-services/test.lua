-- Test of City services (docs/mod-tests.md): ambulance, fire service, bus and rail, offices. You are not moved and pay with the test's
-- money only. The crews are pretended here: nothing is spawned and nothing burns.
-- A real ride and a real ambulance are the release test "Documents and City services" (menu/city_probe.inc).
local MOVE, HEAL = "ENTITY::SET_ENTITY_COORDS", "ENTITY::SET_ENTITY_HEALTH"
local s                                          -- the situation
local function begin()
  local cfg = T.need("cfg")                       -- the short way, unless a case wants a crew
  cfg.real, cfg.fire, cfg.ask, cfg.patrol, cfg.crews, cfg.report, cfg.counter, cfg.bus = false, false, false, true, true, false, false, false
  T.later(function() for k in pairs(cfg) do cfg[k] = nil end end)
  s = {at = {x = 10, y = 0, z = 5}, health = 80, stars = 0, clock = 603, road = true}      -- 10:03
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return s.at end)
  T.fake(MOVE, function(_, p) s.at = {x = p.x, y = p.y, z = p.z} end)
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) s.frozen = on end)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
  T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil)
  T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("ENTITY::GET_ENTITY_SPEED", 0.0)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return s.health end)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.fake(HEAL, function(_, v) s.health = v end)
  T.fake("PED::IS_PED_ON_FOOT", true)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return s.stars end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return s.clock // 60 end)
  T.fake("CLOCK::GET_CLOCK_MINUTES", function() return s.clock % 60 end)
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", function(h, m) s.clock = (s.clock + h * 60 + m) % 1440 end)
  T.fakeVh("mission", function() return s.mission == true end)
  T.fakeVh("road_near", function(p) if not s.road then return nil end return {x = p.x + 20, y = p.y, z = 3}, 90 end)
  T.fakeVh("dim", function(v) s.dark = v end)
  for _, k in ipairs({"pass", "change", "rides"}) do local was = T.get(k) T.later(function() T.set(k, was) vh.store.set(k, was) end) end
  T.later(function() T.need("endTrip")(false) T.need("endAmbulance")() T.need("fire").stop() end)
  T.set("pass", nil) T.set("change", 0) T.set("rides", 0) T.set("economyAt", -99999) T.set("woundsAt", -99999)
  T.emit("place_found", {["for"] = "city-services.rail", list = {{name = "North Station", x = 0, y = 0, ground = 5}, {name = "South Station", x = 2000, y = 0, ground = 5}}})
  T.wait(100)
  T.purse(1000, 0)
  T.mark()
end
local function row(path, text)
  local page = T.phone("city", path)
  for _, i in ipairs(page) do if type(i) == "table" and i.text == text then return i end end
end
local function call() begin() T.press("Call an ambulance") return T.get("amb") end
local function ride() row("rail", "South Station").on() return T.till(8000, function() return T.get("trip") == nil end) end

T.case("the ambulance helps and is paid", function()
  local amb = call()
  if not T.ok("it is on its way", amb ~= nil and T.told("an ambulance is on its way"), T.notices()) then return end
  T.ok("15 to 30 seconds", amb.at - amb.start >= 15000 and amb.at - amb.start <= 30000, (amb.at - amb.start) // 1000 .. " s")
  T.wait(400)
  T.ok("the line at the top, nothing paid yet", (T.task("ambulance") or ""):find("Ambulance", 1, true) ~= nil and vh.cash() == 1000, tostring(T.task("ambulance")))
  amb.at = vh.ticks()
  T.till(8000, function() return T.get("amb") == nil end)
  T.wait(200)
  T.near("your health is full", s.health, 200, 0)
  T.near("$220 from the wallet", 1000 - vh.cash(), 220, 0)
  T.ok("no line and no dark screen left", T.task("ambulance") == nil and s.dark == 0, tostring(s.dark))
end)
T.case("the ambulance and Economy", function()
  local amb = call()
  T.emit("economy", {owe = 0})
  amb.at = vh.ticks()
  T.till(8000, function() return T.get("amb") == nil end)
  T.wait(200)
  local _, b = T.sent("bill")
  T.ok("a medical bill, nothing from the wallet", b and b.amount == 220 and b.kind == "medical" and vh.cash() == 1000, tostring(b and b.amount))
end)
T.case("why no ambulance comes", function()
  begin() s.health = 200 T.press("Call an ambulance")
  T.ok("you are not hurt", T.get("amb") == nil and T.told("You are not hurt"), T.notices())
  begin() s.stars = 1 T.press("Call an ambulance")
  T.ok("not with stars", T.get("amb") == nil and T.told("police are after you"), T.notices())
  call() s.stars = 1 T.wait(400)
  T.ok("stars on the way: it turns back, free of charge", T.get("amb") == nil and T.told("turns back") and vh.cash() == 1000, T.notices())
  local amb = call() s.at = {x = 500, y = 0, z = 5} amb.at = vh.ticks() T.wait(400)
  T.ok("you went away: it looks for you", T.get("amb") ~= nil and s.health == 80 and (T.task("ambulance") or ""):find("Go back", 1, true) ~= nil, tostring(T.task("ambulance")))
  amb.gone = vh.ticks() T.wait(400)
  T.ok("and leaves, free of charge", T.get("amb") == nil and T.told("did not find you") and vh.cash() == 1000, T.notices())
end)
T.case("a ride between two stations", function()
  begin()
  T.ok("$3.50 for 2 km", row("rail", "South Station").right == "$3.50", row("rail", "South Station").right)
  T.ok("it ends", ride())
  T.ok("beside the road at the other station", math.abs(s.at.x - 2000) < 30 and s.at.z > 3 and s.at.z < 4, string.format("%.0f %.0f %.1f", s.at.x, s.at.y, s.at.z))
  T.ok("you can move, and it is bright", s.frozen == false and s.dark == 0)
  T.near("$4 from the wallet", 1000 - vh.cash(), 4, 0)
  T.near("and 50 cents on the travel card", T.need("change"), 1, 0) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 4 or e.sum == 3, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.near("7 minutes to wait and 7 to ride", s.clock, 617, 0)
  s.at = {x = 10, y = 0, z = 5}
  ride()
  T.near("the next one takes the change: $3", 996 - vh.cash(), 3, 0)
end)
T.case("a ride that fails, and a day pass", function()
  begin() s.road = false
  T.ok("it ends", ride())
  T.wait(100)
  T.ok("no road there: back where you were, with your money", s.at.x == 10 and s.frozen == false and s.dark == 0 and vh.cash() == 1000 and T.need("change") == 0, vh.cash() .. " in the wallet")
  T.ok("and the clock stands where it stood", s.clock == 603, tostring(s.clock))
  s.road = true
  T.press("Buy a day pass")
  T.ok("$10, until midnight", vh.cash() == 990 and T.says("Day pass") == "until midnight", T.says("Day pass")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 10, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.press("Buy a day pass")
  T.ok("not a second one", vh.cash() == 990)
  ride()
  T.ok("a ride with it costs nothing", vh.cash() == 990 and T.need("rides") == 1, vh.cash() .. " in the wallet")
  s.at = {x = 700, y = 0, z = 5}
  T.ok("away from a station nobody gets on", row("rail", "No station here") ~= nil and row("rail", "South Station").right == "lead me")
end)
T.case("the day pass in the wallet, and where the licences are kept", function()
  begin()
  local function card() T.mark() T.emit("docs_ask", {}) T.wait(60) local k, v = T.sent("docs") return k == 1 and v.from == "city-services" and v.list or nil end
  local list = card()
  T.ok("no pass: an empty list, so that an old card goes", list and #list == 0)
  T.press("Buy a day pass")
  list = card() local d = list and list[1] or {}
  T.ok("the pass is a card among the tickets", d.id == "daypass" and d.group == "Tickets" and d.items[1].kind == "card" and d.items[1].right == "valid" and d.items[1].fields[1][2] == "midnight", vh.json.encode(list or {}))
  T.set("pass", "0-0") list = card() T.ok("after midnight it is gone", list and #list == 0)
  local on, off, opened = true, false, {}
  T.fakeVh("better", {running = function(id) return on and id == "licence" end, level = function() end})
  T.fakeVh("phone_open", function(app, path) if off and app == "licence.wallet" then return false end opened[#opened + 1] = app .. ":" .. path return true end)
  local function links()                                     -- the office, the points, the suspension
    opened = {}
    T.emit("economy", {owe = 0, points = 9, papers = {suspended = true}}) T.wait(60)
    row("office:mvo", "Licences and papers").on()
    for _, t in ipairs({"Licence points", "Licence suspended"}) do local r = row("notices", t) if r and r.on then r.on() end end
    return table.concat(opened, " ")
  end
  local got = links() T.ok("the part Licence and wallet is on: all three lead there", got == "licence.wallet: licence.wallet:points licence.wallet:points", got)
  off = true got = links() T.ok("its app is switched off: Economy's papers", got == "economy.papers: economy.papers:licence:car economy.papers:licence:car", got)
  on, off = false, false got = links() T.ok("without the part as before", got == "economy.papers: economy.papers:licence:car economy.papers:licence:car", got)
end)
T.case("offices", function()
  begin()
  T.ok("the town hall is open at 10", row("offices", "Town hall").sub == "open until 17:00", row("offices", "Town hall").sub)
  s.clock = 17 * 60
  T.ok("closed at 17", row("offices", "Town hall").sub == "closed, opens at 08:00", row("offices", "Town hall").sub)
  T.ok("the police never closes", row("offices", "Police station").sub == "open day and night", row("offices", "Police station").sub)
end)

-- ---------------------------------------------------------------- the crews, all pretended
local CAR, DRIVER, ONE, TWO = 900001, 900002, 900003, 900004
local DRIVE, WALK, GO, ENTER, OUT = "TASK::TASK_VEHICLE_DRIVE_TO_COORD", "TASK::TASK_GO_TO_ENTITY", "TASK::TASK_GO_TO_COORD_ANY_MEANS", "TASK::TASK_ENTER_VEHICLE", "TASK::TASK_LEAVE_ANY_VEHICLE"
local STOPFIRE, COUNT, ONFIRE = "FIRE::STOP_FIRE_IN_RANGE", "FIRE::GET_NUMBER_OF_FIRES_IN_RANGE", "FIRE::IS_ENTITY_ON_FIRE"
local w                                          -- the pretended world: where they are, who sits in the vehicle, what burns
local function crewWorld()
  begin()
  local cfg = T.need("cfg")
  cfg.real = true
  w = {at = {[CAR] = {x = 0, y = 200, z = 5}}, inside = {}, spawned = 0, released = 0, calls = {}}
  local mine = {}
  local function own(name, fn) mine[name] = fn end
  own("ENTITY::GET_ENTITY_COORDS", function(e) if e == CAR or w.inside[e] then return w.at[CAR] end return w.at[e] or s.at end)
  own("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= CAR or not w.gone end)
  own("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead == e end)
  own("ENTITY::GET_ENTITY_SPEED", function(e) return e == CAR and 0.0 or w.speed or 0.0 end)
  own("PED::GET_VEHICLE_PED_IS_USING", function(e) return w.inside[e] and CAR or nil end)
  own("PED::SET_PED_INTO_VEHICLE", function(e) w.inside[e] = true end)
  own("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) if e == CAR then w.fixed = on if on then w.stood = (w.stood or 0) + 1 end end end)
  own("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function(e, o) local c = w.at[e] return {x = c.x + o.x, y = c.y + o.y, z = c.z + o.z} end)
  own("VEHICLE::IS_VEHICLE_SEAT_FREE", function() return true end)
  own("TASK::TASK_OPEN_VEHICLE_DOOR", function(e, _, _, seat) w.doorBy, w.doorSeat, w.door = e, seat, not w.jammed end)
  own("VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN", function(_, d) return w.door == true and d == w.doorSeat + 1 end)
  own("VEHICLE::SET_VEHICLE_DOOR_OPEN", function(_, d) w.door, w.doorUs, w.doorSeat = true, true, d - 1 end)
  own("VEHICLE::SET_VEHICLE_DOOR_SHUT", function() w.shut, w.door = w.door == true, false end)
  own("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", function() end)
  own("PED::SET_PED_MOVE_RATE_OVERRIDE", function(e, v) w.rate = w.rate or {} w.rate[e] = v end)
  own("TASK::TASK_STAND_STILL", function() end)
  own("PED::SET_PED_MAX_MOVE_BLEND_RATIO", function(e, v) w.pace = w.pace or {} w.pace[e] = v end)
  own("TASK::SET_PED_DESIRED_MOVE_BLEND_RATIO", function() end)
  own("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", function() return 3 end)
  own(DRIVE, function(_, _, to) if not w.stuck then w.at[CAR] = {x = to.x, y = to.y + 8, z = to.z} end end)
  own(OUT, function(e) w.inside[e] = nil w.at[e] = {x = w.at[CAR].x, y = w.at[CAR].y, z = 5} end)
  own(WALK, function(e) w.at[e] = {x = s.at.x + 1, y = s.at.y, z = 5} end)
  own(GO, function(e, to) w.at[e] = to w.went = w.went or {} w.went[#w.went + 1] = e end)
  own(ENTER, function(e) w.inside[e] = true end)
  own(COUNT, function(p, r) local f = w.fire return f and math.sqrt((p.x - f.x) ^ 2 + (p.y - f.y) ^ 2) <= r and f.n or 0 end)
  own(STOPFIRE, function(p, r) local f = w.fire if f and not f.forever and r > 4 then f.n = 0 end end)
  own("FIRE::START_SCRIPT_FIRE", function(at) w.lit = (w.lit or 0) + 1 w.fire = {x = at.x, y = at.y, n = 3} end)
  own(ONFIRE, function(e) return w.burning == e end)
  own("PED::IS_PED_USING_SCENARIO_HASH", function(_, h) return w.pose == h end)
  own("PED::IS_PED_USING_ANY_SCENARIO", function() return w.pose ~= nil end)
  own("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function(e, h) w.pose, w.poser = h, e end)
  own("PED::IS_PED_SHOOTING", function(e) return w.shoots == e end)
  own("PED::IS_PED_IN_MELEE_COMBAT", function(e) return w.fights ~= nil and w.fights[e] == true end)
  own("PED::_WARP_PED_OUT_OF_VEHICLE", function(e) w.inside[e] = nil end)
  own("PED::SET_PED_KEEP_TASK", function() end)
  own("ENTITY::IS_ENTITY_ON_SCREEN", function() return false end)
  own(MOVE, function(e, p) if e == CAR then w.put = p w.puts = (w.puts or 0) + 1 end if w.moves and e ~= CAR then s.at = {x = p.x, y = p.y, z = p.z} end end)
  own("ENTITY::GET_ENTITY_HEALTH", function() return s.health end)
  own("ENTITY::GET_ENTITY_MAX_HEALTH", function() return 200 end)
  own("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", function(_, on) w.muted = on end)
  own("ENTITY::SET_ENTITY_HEADING", function(e, h) if e == CAR then w.turned = h end end)
  own("FIRE::STOP_ENTITY_FIRE", function() w.burning = nil end)
  for _, k in ipairs({"ENTITY::SET_ENTITY_PROOFS", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY",
      "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "PED::SET_DRIVER_ABILITY", "PED::SET_DRIVER_AGGRESSIVENESS", "TASK::CLEAR_PED_TASKS", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_VEHICLE_DRIVE_WANDER",
      "TASK::SET_DRIVE_TASK_CRUISE_SPEED", "TASK::SET_DRIVE_TASK_DRIVING_STYLE", "TASK::TASK_TURN_PED_TO_FACE_ENTITY", "VEHICLE::BRING_VEHICLE_TO_HALT",
      "VEHICLE::SET_VEHICLE_ENGINE_ON", "VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "TASK::TASK_TURN_PED_TO_FACE_COORD", "VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", "VEHICLE::_0xBF8DB1700AE93DC1",
      "VEHICLE::_0x1B9107B9A2DDFF65", "AUDIO::SET_SIREN_WITH_NO_DRIVER", "VEHICLE::IS_VEHICLE_SIREN_ON", "VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON", "_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH"}) do own(k, function() end) end
  local function answer(real)
    return function(name, ...)
      local f = mine[name]
      if not f then return real(name, ...) end
      w.calls[name] = (w.calls[name] or 0) + 1
      return f(...)
    end
  end
  for _, from in ipairs({"@better-life/main.lua", "=crew", "=fire", "=patrol", "=ownarrest", "=service", "=report", "=counter", "=bus", "=stage"}) do
    local part = from:sub(1, 1) == "="
    local real = part and T.need("n", from) or T.need("n")
    if part then T.set("n", answer(real), from) else T.set("n", answer(real)) end
    T.later(function() if part then T.set("n", real, from) else T.set("n", real) end end)
  end
  T.fakeVh("every", function(ms, fn) return vh.every(math.max(50, ms // 4), fn) end)      -- the crews look four times as often: nobody waits for them
  T.fakeVh("find_model", function() return 1 end)
  T.fakeVh("story_person", function() return false end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("nearby_vehicles", function() return w.burning and {w.burning} or {} end)
  T.fakeVh("nearby_people", function() return {} end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 5}, 90 end)
  T.fakeVh("spawn_vehicle", function() if w.none then return nil end w.spawned = w.spawned + 1 return CAR end)
  T.fakeVh("spawn_ped", function() w.spawned = w.spawned + 1 return ({0, DRIVER, ONE, TWO})[w.spawned] end)
  T.fakeVh("release", function() w.released = w.released + 1 return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "friendly") end)
  T.fakeVh("decide", function(o) w.asked = o return 900005 end)
  T.set("seen", nil, "=fire") T.set("nextAuto", 0, "=fire") T.set("jobTill", 0, "=fire")
  local never = T.need("never", "=fire") for i = #never, 1, -1 do never[i] = nil end
  T.later(function() T.need("endAmbulance")() T.need("fire").stop() T.need("patrol").stop() T.need("report").stop() T.need("service").stop() T.need("counter").stop() T.need("crews").stop() local asked = T.need("asked", "=stage") for i = #asked, 1, -1 do asked[i] = nil end end)      -- before the natives come back
end
local function ledTo(e, cop)                       -- he stepped behind them, then both set off in the same moment, told once each
  local at = {} for k, v in ipairs(w.went or {}) do if v == e then at[#at + 1] = k end end
  return #at == 1 and w.went[at[1] - 1] == cop and w.went[at[1] + 1] == cop
end
local function unit() local a = T.get("amb") return a and a.unit end
local function callReal() crewWorld() T.press("Call an ambulance") return T.till(6000, function() return unit() and unit().state == "working" end) end
local function job() return T.need("fire").job() end

T.case("a real ambulance", function()
  if not T.ok("it drives to you and the paramedics get out", callReal(), unit() and unit().state or "no crew") then return end
  T.ok("four things were made: the vehicle, a driver and two paramedics", w.spawned == 4, tostring(w.spawned))
  T.ok("the siren is silent at the place", w.muted == true)
  T.wait(300)                                     -- the line is written anew four times a second
  T.ok("the line at the top, nothing paid yet", (T.task("ambulance") or ""):find("look after you", 1, true) ~= nil and vh.cash() == 1000, tostring(T.task("ambulance")))
  w.speed = 3.0 T.wait(600)
  T.ok("you walk about: stand still", (T.task("ambulance") or ""):find("Stand still", 1, true) ~= nil, tostring(T.task("ambulance")))
  w.speed = 0.0
  T.till(14000, function() return T.get("amb") == nil end)
  T.near("your health is full", s.health, 200, 0)
  T.near("$220 from the wallet", 1000 - vh.cash(), 220, 0)
  T.ok("it never got dark", s.dark == nil, tostring(s.dark))
  T.till(9000, function() return w.released == 4 end)
  T.ok("the crew gets back in and all of it is handed back to the game", w.released == 4 and w.inside[ONE] and w.inside[TWO], w.released .. " handed back")
end)
T.case("a road in two halves: the lane has to lead to you", function()
  -- the half at y = -6 leads east, the one at y = 6 leads west; you stand beside the first
  local function halves(p) if p.y >= 0 then return {x = p.x, y = 6, z = 5}, 90 end return {x = p.x, y = -6, z = 5}, 270 end
  local function eastward(h) return math.abs(h - math.rad(270)) < .01 end
  crewWorld() s.at = {x = 0, y = -9, z = 5} w.stuck = true w.at[CAR] = {x = -190, y = -6, z = 5}
  T.fakeVh("road_near", halves)
  local at, way T.fakeVh("spawn_vehicle", function(_, p, h) w.spawned = w.spawned + 1 at, way = p, h return CAR end)
  T.press("Call an ambulance") T.till(6000, function() return unit() and unit().state == "driving" end)
  T.ok("the first try begins on your half, behind you, and drives towards you", at and at.y == -6 and at.x < -60 and eastward(way), at and string.format("%.0f, %.0f, %.0f degrees", at.x, at.y, math.deg(way)) or "nothing was made")
  local u = unit() if not u then return end
  T.ok("the crew keeps what that try got", type(u.way) == "table" and u.way.leads > .15, vh.json.encode(u.way or {}))
  local first = u.way
  u.best, u.bestAt = 190, vh.ticks() - 9100 T.till(1500, function() return u.again end) T.ok("no nearer for nine seconds: the same way once more", u.again == true and w.puts == nil)
  u.bestAt = vh.ticks() - 9100 T.till(1500, function() return w.puts end)
  T.ok("the second try begins on the other half and leads to you, too", w.put and w.put.y == 6 and w.put.x > 10 and w.turned and math.abs(w.turned - math.rad(90)) < .01, w.put and string.format("%.0f, %.0f, %.0f degrees", w.put.x, w.put.y, math.deg(w.turned or 0)) or "not moved")
  T.ok("and is kept in its turn", u.way ~= first and u.way.leads > .15)
  local start = T.need("start", "=crew")
  local function next_(from) return (start({goal = function() return s.at end, way = first, wayTo = from}, 120, 200)) end
  local near, far = next_({x = 100, y = -9, z = 5}), next_({x = 900, y = -9, z = 5})
  T.ok("where the first try began counts only within 300 m: further on it is another road", near and near.y == 6 and far and far.y == -6)
  crewWorld() s.at = {x = 0, y = 9, z = 5} T.fakeVh("road_near", halves)
  at = nil T.fakeVh("spawn_vehicle", function(_, p, h) w.spawned = w.spawned + 1 at, way = p, h return CAR end)
  T.need("crews").send{name = "Tow truck", cars = {{"towtruck"}}, people = {"s_m_x_aa_genmechanic_00"}, count = 1, siren = "off", goal = function() return s.at end, place = function() return s.at end, work = function() return true end}
  T.till(4000, function() return at end) T.ok("an ordinary vehicle, you on the other side: from there", at and at.y == 6 and at.x > 60 and math.abs(way - math.rad(90)) < .01, at and string.format("%.0f, %.0f, %.0f degrees", at.x, at.y, math.deg(way)) or "nothing")
end)
T.case("the paramedics follow you", function()
  if not callReal() then return T.ok("a crew came", false) end
  s.at = {x = 40, y = 0, z = 5}
  T.ok("they get up", T.till(400, function() return unit() and unit().state == "walking" end), unit() and unit().state or "none")
  T.ok("and are with you again", T.till(4000, function() return unit() and unit().state == "working" end))
  s.stars = 1 T.wait(400)
  T.ok("stars: they leave, free of charge", T.get("amb") == nil and T.told("turns back") and vh.cash() == 1000, T.notices())
end)
T.case("no real ambulance: the short way", function()
  crewWorld() w.none = true T.press("Call an ambulance")
  T.till(9000, function() return T.get("amb") and not T.get("amb").unit end)
  local amb = T.get("amb")
  T.ok("nothing can be placed: they still come", amb ~= nil and amb.real ~= nil, amb and tostring(amb.real) or "none")
  if amb then amb.at = vh.ticks() end
  T.till(8000, function() return T.get("amb") == nil end)
  T.near("your health is full", s.health, 200, 0)
  T.till(1000, function() return vh.cash() == 780 end)
  T.near("paid once", 1000 - vh.cash(), 220, 0)
  crewWorld() T.press("Call an ambulance")
  T.till(6000, function() return unit() and unit().state ~= "making" end)
  w.dead = DRIVER T.wait(600)
  T.ok("the driver is hurt: handed back, and the short way", T.get("amb") ~= nil and not unit() and w.released == 4, w.released .. " handed back")
end)
T.case("on to the clinic", function()
  crewWorld()
  T.need("offerClinic")(1) T.wait(2700)
  T.ok("they ask", w.asked ~= nil and #w.asked.options == 2, w.asked and w.asked.text or "no question")
  if not w.asked then return end
  w.asked.on_answer("go")
  local _, v = T.sent("clinic_take")
  T.ok("Injuries is told, with the price of the way", v and v.fee == 120, v and tostring(v.fee))
  T.emit("clinic_done", {ok = true, name = "Vice City Hospital", price = 570}) T.wait(200)
  T.near("an hour and a half later", s.clock, 603 + 90, 1)
  T.ok("it says so", T.told("You have been treated"), T.notices())
  w.asked = nil
  T.need("offerClinic")(0) T.wait(2700)
  T.ok("no question when nothing needs a clinic", w.asked == nil)
end)
T.case("badly hurt: one key", function()
  crewWorld()
  local shown
  T.fakeVh("prompt", function(o) shown = o return 900006 end)
  T.set("nextOffer", 0) T.set("offer", nil) T.need("cfg").ask = true
  T.wait(1200)
  T.ok("not at 40 % of your health", shown == nil)
  s.health = 30 T.wait(1300)
  if T.ok("below a fifth it is offered", shown ~= nil and shown.price == "$220", shown and shown.text or "nothing") then shown.on_use() end
  T.ok("the key calls it", T.get("amb") ~= nil and T.get("offer") == nil)
end)
T.case("the fire service", function()
  crewWorld()
  T.phone("city", "emergency") T.wait(100)
  T.press("Call the fire service")
  T.ok("nothing burns: nobody comes", job() == nil and T.told("Nothing burns near you"), T.notices())
  w.fire = {x = 30, y = 20, n = 6}
  T.press("Call the fire service")
  if not T.ok("it is on its way", job() ~= nil and T.told("on its way"), T.notices()) then return end
  T.ok("it knows where it burns", math.abs(job().at.x - 30) < 6 and math.abs(job().at.y - 20) < 6, string.format("%.0f, %.0f", job().at.x, job().at.y))
  T.till(9000, function() return job() and job().unit.state == "working" end)
  T.ok("the crew stands beside the fire, not in it", w.at[ONE] and math.abs(math.sqrt((w.at[ONE].x - job().at.x) ^ 2 + (w.at[ONE].y - job().at.y) ^ 2) - 4.5) < 1)
  T.till(20000, function() return job() == nil end)
  T.ok("it is out, free of charge", w.fire.n == 0 and T.told("The fire is out") and vh.cash() == 1000, T.notices())
  T.till(9000, function() return w.released == 4 end)
  T.ok("the engine drives off", w.released == 4, w.released .. " handed back")
end)
T.case("the fire service comes by itself", function()
  crewWorld()
  w.burning = 900010 w.at[900010] = {x = 20, y = 0, z = 5}
  T.need("cfg").fire = true
  T.ok("a burning car: somebody calls it", T.till(16000, function() return job() ~= nil end) and T.told("somebody called"), T.notices())
  T.till(30000, function() return job() == nil end)
  T.ok("the car is put out", w.burning == nil)
  crewWorld()
  w.burning = 900010 w.at[900010] = {x = 20, y = 0, z = 5}
  T.need("cfg").fire = true
  for _ = 1, 5 do T.emit("fire_job", {on = true}) T.wait(2000) end
  T.ok("a fire of City jobs is yours: it stays away", job() == nil and w.spawned == 0)
end)
T.case("the fire of the test burns until the crew is there", function()
  crewWorld()
  w.stuck = true                                 -- the engine takes its time
  local function lit() return w.lit or 0 end
  T.press("Test: a small fire and the fire service") T.wait(500)
  if not T.ok("a fire burns, an engine is on its way", job() ~= nil and lit() == 1, lit() .. " times, " .. T.notices()) then return end
  local j = job()
  T.wait(2800)
  T.ok("it burns: nothing is lit again", lit() == 1, lit() .. " times")
  for _ = 1, 2 do w.fire.n = 0 j.nextLight = 0 T.wait(700) end                  -- a wet road
  T.ok("it goes out: it is lit again, and the engine comes on", job() == j and lit() == 3 and w.fire.n > 0, lit() .. " times")
  w.stuck = nil w.at[CAR] = {x = j.at.x, y = j.at.y + 8, z = 5}
  T.ok("the crew gets there", T.till(20000, function() return j.unit.state == "working" end), j.unit.state)
  local before = lit()
  T.till(30000, function() return job() == nil end)
  T.ok("the crew puts it out, and nobody lights it again", job() == nil and lit() == before and w.fire.n == 0 and T.told("The fire is out"), lit() - before .. " times, " .. T.notices())
  crewWorld()
  w.stuck = true
  T.press("Test: a small fire and the fire service") T.wait(500)
  if not job() then return T.ok("a second one", false, T.notices()) end
  job().start = job().start - 181000 w.fire.n = 0
  T.wait(1100)
  T.ok("for three minutes at most", job() == nil and lit() == 1 and T.told("out already"), lit() .. " times, " .. T.notices())
  crewWorld()
  w.fire, w.stuck = {x = 30, y = 0, n = 2}, true
  T.press("Call the fire service") T.wait(500)
  if job() then job().start = job().start - 6500 end
  w.fire.n = 0 T.wait(1200)
  T.ok("a real fire that goes out by itself: the engine turns back", job() == nil and lit() == 0 and T.told("out already"), T.notices())
end)
T.case("a fire that does not go out", function()
  crewWorld()
  w.fire = {x = 30, y = 0, n = 2, forever = true}
  T.press("Call the fire service")
  if T.till(12000, function() return job() and job().work > 6 end) then job().work = 40 end      -- they give up after 45 s of work
  T.ok("the crew gives up", T.till(70000, function() return job() == nil end) and T.told("burns on"), T.notices())
  T.press("Call the fire service")
  T.ok("and does not come to it again", job() == nil and T.told("Nothing burns near you"), T.notices())
end)

-- ---------------------------------------------------------------- the patrol car
local THIEF, SECOND = 900020, 900021
local CUFF, ASIDE = "TASK::CUFF_PED", "PED::_WARP_PED_OUT_OF_VEHICLE"
local function patrolWorld()
  T.need("patrol").stop()
  crewWorld()
  w.at[THIEF], w.at[SECOND] = {x = 6, y = 3, z = 5}, {x = 12, y = 3, z = 5}
  w.near, w.cuffed, w.story, w.seen, w.free = {THIEF, SECOND}, {}, {}, true, {}
  T.fakeVh("nearby_people", function() return w.near end)
  local base = T.need("n", "=patrol")
  local mine = {
    [CUFF] = function(e) w.cuffed[e] = true end,
    ["TASK::UNCUFF_PED"] = function(e) w.cuffed[e] = nil w.free[e] = true end,
    ["TASK::IS_PED_CUFFED"] = function(e) return w.cuffed[e] == true end,
    ["TASK::TASK_HANDS_UP"] = function() end, ["PED::SET_PED_KEEP_TASK"] = function() end,
    ["VEHICLE::IS_VEHICLE_SEAT_FREE"] = function() return true end,
    ["ENTITY::IS_ENTITY_A_MISSION_ENTITY"] = function(e) return w.story[e] == true end,
    ["ENTITY::IS_ENTITY_ON_SCREEN"] = function() return w.seen end,
    ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e ~= w.vanished and base("ENTITY::DOES_ENTITY_EXIST", e) end,
    [ASIDE] = function(e) w.inside[e] = nil w.at[e] = {x = w.at[CAR].x, y = w.at[CAR].y, z = 5} end,
    [WALK] = function(e, to) w.at[e] = {x = w.at[to].x + 1, y = w.at[to].y, z = 5} end,
    [ENTER] = function(e) if not w.stubborn or e ~= THIEF then w.inside[e] = true end end}
  for _, from in ipairs({"=patrol", "=crew"}) do
    local real = T.need("n", from)
    T.set("n", function(name, ...) local f = mine[name] if f then w.calls[name] = (w.calls[name] or 0) + 1 return f(...) end return real(name, ...) end, from)
    T.later(function() T.set("n", real, from) end)
  end
  T.fakeVh("spawn_ped", function() w.spawned = w.spawned + 1 return ({0, DRIVER, ONE})[w.spawned] or 900030 + w.spawned end)
  w.states = {}
  T.mark()
end
local function told(who) local _, v = T.sent("suspect_state") return v and v.who == tostring(who) and v.state or nil, v and v.text end
local function ready(who, more) local v = {who = tostring(who), from = "a test"} for k, x in pairs(more or {}) do v[k] = x end T.emit("suspect_ready", v) T.wait(100) end
local function patrolJob() return T.get("job", "=patrol") end
local function handed() return T.till(9000, function() return w.released == 3 end) end

T.case("the patrol car fetches somebody", function()
  patrolWorld() ready(THIEF)
  T.ok("it is coming", told(THIEF) == "coming" and T.says("Patrol car"):find("on its way", 1, true) ~= nil, T.says("Patrol car"))
  T.ok("the officer has them", T.till(20000, function() return told(THIEF) == "here" end), T.says("Patrol car"))
  T.ok("a car, a driver and one officer", w.spawned == 3, tostring(w.spawned))
  T.ok("lights, no loud siren", w.muted == true)
  T.ok("cuffed, on the back seat, and it drives off", T.till(15000, function() return told(THIEF) == "taken" end) and w.cuffed[THIEF] and w.inside[THIEF], T.says("Patrol car"))
  T.ok("the officer walked behind them, opened the back door and shut it", ledTo(THIEF, ONE) and w.doorBy == ONE and w.doorSeat == 2 and w.shut == true and not w.doorUs)
  T.ok("the car stood fixed meanwhile and is loose again", (w.stood or 0) >= 1 and w.fixed == false, tostring(w.stood) .. ", fixed " .. tostring(w.fixed))
  T.ok("car and crew are handed back, the officer sits in it", handed() and w.inside[ONE], w.released .. " handed back")
  w.at[CAR] = {x = 100, y = 0, z = 5} T.wait(1000)
  T.ok("in sight they stay in the car", w.inside[THIEF] == true and not w.free[THIEF])
  w.seen = false T.wait(1000)
  T.ok("out of sight they are put down, without cuffs", not w.inside[THIEF] and w.free[THIEF] == true and #T.get("riders", "=patrol") == 0)
  T.ok("and nothing runs on", T.till(2000, function() return T.get("timer", "=patrol") == nil end) and T.says("Patrol car") == "somebody was taken away", T.says("Patrol car"))
end)
T.case("one patrol car at a time", function()
  patrolWorld() ready(THIEF) ready(THIEF) ready(SECOND)
  T.ok("the second one waits", told(SECOND) == "waiting" and #T.get("queue", "=patrol") == 1 and T.says("Patrol car"):find("1 waiting", 1, true) ~= nil, T.says("Patrol car"))
  T.till(30000, function() local j = patrolJob() return j and j.who == tostring(SECOND) end)
  T.ok("then it is their turn", patrolJob() ~= nil and patrolJob().who == tostring(SECOND) and w.released == 3, w.released .. " handed back")
  T.emit("suspect_drop", {who = tostring(SECOND)}) T.wait(100)
  T.ok("called off", T.says("Patrol car") ~= nil and T.till(9000, function() return patrolJob() == nil end), T.says("Patrol car"))
  patrolWorld() ready(THIEF) ready(SECOND) T.get("queue", "=patrol")[1].asked = -1e9 // 1
  local state, text
  T.till(2000, function() state, text = told(SECOND) return state == "refused" end)      -- the car already there speaks up in between
  T.ok("nobody waits for ever", state == "refused" and text:find("busy too long", 1, true) ~= nil, tostring(text))
end)
T.case("why no patrol car comes", function()
  local function no(what, text) local state, why = told(THIEF) T.ok(what, state == "refused" and tostring(why):find(text, 1, true) ~= nil and T.till(3000, function() return patrolJob() == nil end), tostring(why)) end
  patrolWorld() T.need("cfg").patrol = false ready(THIEF) no("switched off", "switched off")
  patrolWorld() s.stars = 1 ready(THIEF) no("not with stars", "after you")
  patrolWorld() s.mission = true ready(THIEF) no("not in a mission", "a mission runs")
  patrolWorld() w.story[THIEF] = true ready(THIEF) no("nobody of a mission", "somebody else")
  ready(THIEF, {mine = true}) T.ok("but somebody a mod made itself", told(THIEF) == "coming", tostring(told(THIEF)))
  patrolWorld() w.near = {} ready(THIEF) no("nobody there by that name", "they are gone")
  patrolWorld() w.inside[THIEF] = true ready(THIEF) no("in a vehicle", "in a vehicle")
  patrolWorld() w.none = true ready(THIEF) T.till(12000, function() return told(THIEF) == "refused" end) no("experimental spawning is off", "no vehicle could be placed")
  patrolWorld() T.fakeVh("road_near", function() return {x = 70, y = 0, z = 5}, 90 end) ready(THIEF)
  T.ok("one road only, in the country: it comes from there", T.till(3000, function() return told(THIEF) == "coming" end) and w.spawned > 0, tostring(told(THIEF)) .. ", " .. tostring(w.spawned))
  patrolWorld() T.fakeVh("road_near", function() return nil end) ready(THIEF) T.till(3000, function() return told(THIEF) == "refused" end) no("no road", "no road")
  T.ok("nothing was made", w.spawned == 0, tostring(w.spawned))
end)
T.case("the patrol car is stopped in the middle", function()
  local function coming() patrolWorld() ready(THIEF) return T.till(6000, function() local j = patrolJob() return j and j.unit and j.unit.state ~= "making" end) end
  local function back(what, text) local _, why = told(THIEF) T.ok(what, told(THIEF) == "refused" and tostring(why):find(text, 1, true) ~= nil and handed(), tostring(why) .. ", " .. w.released .. " handed back") end
  coming() s.mission = true T.wait(600) back("a mission begins", "a mission runs")
  coming() s.stars = 2 T.wait(600) back("the police are after you", "after you")
  coming() w.dead = THIEF T.wait(600) back("they die", "they are gone")
  coming() w.vanished = THIEF T.wait(600) back("they are gone", "they are gone")
  coming() patrolJob().start = -1e9 // 1 T.wait(600) back("it takes too long", "too long")
  coming() T.emit("player_spawned", {}) T.wait(300) back("a load", "loaded")
  coming() T.need("patrol").stop("City services was switched off") T.wait(100) back("switched off", "switched off")
  patrolWorld() w.stubborn = true ready(THIEF)
  T.till(20000, function() return told(THIEF) == "here" end)
  if T.till(9000, function() local j = patrolJob() return j and j.way and j.way.step == "in" end) then patrolJob().way.since = vh.ticks() - 7100 end
  T.ok("they do not get in: put onto the seat", T.till(30000, function() return told(THIEF) == "taken" end) and w.inside[THIEF] == true, T.says("Patrol car"))
  T.need("patrol").stop() T.wait(100)
  T.ok("switched off while they ride: put down at once, without cuffs", not w.inside[THIEF] and w.free[THIEF] == true)
end)
T.case("the test of the patrol car", function()
  patrolWorld()
  T.fakeVh("spawn_ped", function() w.spawned = w.spawned + 1 local e = ({THIEF, DRIVER, ONE})[w.spawned == 1 and 1 or w.spawned - 1] if w.spawned == 1 then w.at[THIEF] = {x = 10, y = 5, z = 5} end return e end)
  T.fakeVh("spawn_vehicle", function() w.spawned = w.spawned + 1 return CAR end)
  T.press("Test: a patrol car fetches somebody") T.wait(300)
  T.ok("somebody stands there with their hands up, and it comes", w.calls["TASK::TASK_HANDS_UP"] == 1 and told(THIEF) == "coming", T.says("Patrol car"))
  T.ok("taken away", T.till(30000, function() return told(THIEF) == "taken" end), T.says("Patrol car"))
  T.ok("the menu removes them with the car", T.till(9000, function() return w.released == 4 end) and T.get("probe", "=patrol") == nil and #T.get("riders", "=patrol") == 0, w.released .. " handed back")
  patrolWorld() T.fakeVh("spawn_ped", function() return nil end) T.press("Test: a patrol car fetches somebody") T.wait(300)
  T.ok("without experimental spawning it says so", T.told("experimental spawning is off") and patrolJob() == nil, T.notices())
end)

-- ---------------------------------------------------------------- your own arrest
local YOU, SAW = 900100, 900101                  -- you, and the officer who saw you
local HALL = {x = -2654.6, y = -3530.5, z = 10.4}
local function dot(p) return p and string.format("%.0f %.0f %.1f", p.x, p.y, p.z) or "nowhere" end
local function off(p, q) return math.sqrt((p.x - q.x) ^ 2 + (p.y - q.y) ^ 2) end
local function own() return T.get("a", "=ownarrest") end
local function arrestWorld(more)
  T.need("own").stop("the next case")
  T.set("owed", nil, "=ownarrest") T.set("fine", nil, "=ownarrest")
  T.need("patrol").stop()
  crewWorld()
  w.at[YOU], w.at[SAW] = {x = 0, y = 0, z = 5}, {x = 9, y = 0, z = 5}
  w.near, w.cuffed, w.told, w.rows, w.hurt, w.said = {SAW}, {}, {}, {["Never wanted"] = false, ["Police ignore you"] = false}, {}, {}
  s.stars, w.speed = 0, 0.0
  for k, v in pairs(more or {}) do w[k] = v end
  T.fakeVh("nearby_people", function() return w.near end)
  T.fakeVh("better", {running = function(id) return id == "prison" and w.prison == true end, level = function() end})
  T.fakeVh("row_state", function(_, r) if w.noRows then return nil, "no row" end return true, w.rows[r] end)
  T.fakeVh("row", function(tab, r, v) if tab ~= "Wanted" or w.rows[r] == nil then return nil, "no row" end w.rows[r] = v return true, v end)
  T.fakeVh("weapon", function() return w.gun or 0x5595784F end)
  T.fakeVh("talk", function(o) w.said[#w.said + 1] = o.text return 900007 end)
  T.fakeVh("prompt", function(o) w.prompt = o return 900008 end)
  T.fakeVh("note_close", function(id) if id == 900008 then w.prompt = nil end return true end)
  T.fakeVh("emit", function(name, v) if name == "own_arrest_state" then w.told[#w.told + 1] = v end return vh.emit(name, v) end)
  T.fakeVh("mission", function() return s.mission == true end)
  T.fakeVh("wait", function(ms) return vh.wait(math.min(ms, 60)) end)
  T.fakeVh("road_near", function(p) return {x = off(p, HALL) < 5 and p.x - 20 or p.x, y = p.y, z = 5}, 90 end)
  local base = T.need("n", "=ownarrest")
  local mine = {
    ["PLAYER::PLAYER_PED_ID"] = function() return w.other or YOU end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) if e == CAR or w.inside[e] then return w.at[CAR] end return w.at[e] or w.at[YOU] end,
    ["ENTITY::GET_ENTITY_SPEED"] = function(e) return e == CAR and (w.rolls and 12.0 or 0.0) or w.speed end,
    ["ENTITY::GET_ENTITY_HEADING"] = function() return 1.25 end,
    ["ENTITY::IS_ENTITY_DEAD"] = function(e) return w.dead == e end,
    ["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY"] = function(e) return w.hurt[e] == true end,
    ["ENTITY::IS_ENTITY_A_MISSION_ENTITY"] = function() return false end,
    ["ENTITY::IS_ENTITY_IN_WATER"] = function() return w.wet == true end, ["PED::IS_PED_SWIMMING"] = function() return false end,
    ["ENTITY::IS_ENTITY_IN_AIR"] = function() return w.air == true end, ["PED::IS_PED_FALLING"] = function() return false end, ["PED::IS_PED_CLIMBING"] = function() return w.climbs == true end,
    ["INTERIOR::GET_INTERIOR_FROM_ENTITY"] = function() return w.house or 0 end,
    ["PED::IS_PED_ON_FOOT"] = function(e) return not w.inside[e] end,
    ["PED::IS_PED_SHOOTING"] = function() return w.shoots == true end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function(e) if e == YOU and w.ownCar then return 900102 end return w.inside[e] and CAR or nil end,
    ["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function(_, seat) return seat == 2 and w.inside[YOU] and YOU or nil end,
    ["VEHICLE::IS_VEHICLE_SEAT_FREE"] = function() return true end,
    ["VEHICLE::SET_VEHICLE_DOORS_SHUT"] = function() end,
    ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return s.stars end,
    ["PLAYER::IS_PLAYER_BEING_ARRESTED"] = function() return w.arrested == true end,
    ["PLAYER::RESET_PLAYER_ARREST_STATE"] = function() w.reset = (w.reset or 0) + 1 if not w.stays then w.arrested = false end end,
    ["CAM::IS_SCREEN_FADED_OUT"] = function() return w.black == true end, ["CAM::IS_SCREEN_FADING_OUT"] = function() return false end, ["DLC::GET_IS_LOADING_SCREEN_ACTIVE"] = function() return false end,
    ["TASK::CUFF_PED"] = function(e) w.cuffed[e] = true end,
    ["TASK::UNCUFF_PED"] = function(e) if w.sticky and w.sticky > 0 then w.sticky = w.sticky - 1 else w.cuffed[e] = nil end end,
    ["TASK::IS_PED_CUFFED"] = function(e) return w.cuffed[e] == true end,
    ["TASK::TASK_HANDS_UP"] = function() w.hands = true end,
    ["TASK::CLEAR_PED_TASKS"] = function(e) if e == YOU then w.hands = false end end,
    ["PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"] = function(e, on) if e == SAW then w.held = on end end,
    ["PED::_WARP_PED_OUT_OF_VEHICLE"] = function(e) w.inside[e] = nil w.at[e] = {x = w.at[CAR].x + 2, y = w.at[CAR].y, z = 5} end,
    ["PED::SET_PED_INTO_VEHICLE"] = function(e) if not (w.never and e == YOU) then w.inside[e] = true end end,
    ["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = function(e, p) w.at[e] = {x = p.x, y = p.y, z = p.z} end,
    ["ENTITY::FREEZE_ENTITY_POSITION"] = function(e, on) if e == CAR then w.fixed = on if on then w.stood = (w.stood or 0) + 1 end else w.frozen = on end end,
    ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end,
    ["STREAMING::REQUEST_COLLISION_AT_COORD"] = function() end,
    [WALK] = function(e, to) if e == SAW and w.lazy then return end w.at[e] = {x = w.at[to].x + 1, y = w.at[to].y, z = 5} end,
    [OUT] = function(e) if w.sits and e == YOU then return end w.inside[e] = nil w.at[e] = {x = w.at[CAR].x + 2, y = w.at[CAR].y, z = 5} end,
    [ENTER] = function(e) if not (w.stubborn and e == YOU) then w.inside[e] = true end end,
    [DRIVE] = function(_, _, to) if off(to, w.at[YOU]) > 300 then w.goal = to elseif not w.stuck then w.at[CAR] = {x = to.x, y = to.y + 8, z = to.z} end end}
  for _, from in ipairs({"=ownarrest", "=crew"}) do
    local real = from == "=crew" and T.need("n", from) or base
    T.set("n", function(name, ...) local f = mine[name] if f then w.calls[name] = (w.calls[name] or 0) + 1 return f(...) end return real(name, ...) end, from)
    T.later(function() T.set("n", real, from) end)
  end
  T.later(function() T.need("own").stop("the test is over") T.set("owed", nil, "=ownarrest") end)
  T.mark()
end
local function said() local v = w.told[#w.told] return v and v.state, v and v.how, v and tostring(v.text) end
local function heard(state) for _, v in ipairs(w.told) do if v.state == state then return v end end end
local function ask(more)
  local v = {from = "a test", level = 1, fine = 250, ride = "whole", officer = tostring(SAW)}
  for k, x in pairs(more or {}) do v[k] = x end
  T.emit("own_arrest", v) T.till(200, function() return own() ~= nil or said() == "refused" end)
end
local function reach(state, more, asked)         -- the course up to a step
  arrestWorld(more) ask(asked)
  return T.till(15000, function()
    local x = own()
    if x and x.cuffed and state ~= "cuffed" and not x.quick then x.quick, x.cuffed = true, x.cuffed - 1800 end      -- the first case waits for all of it
    if x and x.way and x.way.step == "close" and not x.nearer then x.nearer, x.way.since = true, x.way.since - 900 end
    if x and x.unit and x.unit.state == "back" and not x.sooner then x.sooner, x.unit.since = true, x.unit.since - 1000 end
    return x and x.state == state
  end)
end
local function roll(metres, times)               -- the car drives towards the station
  w.rolls = true
  for _ = 1, times do
    local c, d = w.at[CAR], math.max(1, off(w.at[CAR], w.goal))
    w.at[CAR] = {x = c.x + (w.goal.x - c.x) / d * math.min(d, metres), y = c.y + (w.goal.y - c.y) / d * math.min(d, metres), z = c.z}
    T.wait(260)
  end
  w.rolls = false
end
-- Whatever the end was: no cuffs, no car, no ice, no dark, both rows as they were, car and officers gone, the line and the key gone.
local function given(what, how, text)
  T.till(400, function() return own() == nil and said() == "over" end)
  local state, why, words = said()
  local left = {}
  local function look(bad, name) if bad then left[#left + 1] = name end end
  look(own() ~= nil, "it still runs") look(w.cuffed[YOU], "cuffs") look(w.inside[YOU], "in the car") look(w.frozen, "frozen") look(w.hands, "hands up")
  look(w.rows["Never wanted"] ~= (w.never0 or false) or w.rows["Police ignore you"], "the rows") look((s.dark or 0) ~= 0, "dark") look(T.task("own_arrest") ~= nil, "the line") look(w.prompt, "the key")
  look(w.fixed, "the car is fixed") look(w.held, "the officer who saw you") look(w.spawned > 0 and w.released ~= (w.gone and 2 or 3), w.released .. " handed back") look(state ~= "over" or why ~= how, "said " .. tostring(state) .. " " .. tostring(why))
  T.ok(what, #left == 0 and (not text or words:find(text, 1, true) ~= nil), #left == 0 and words or table.concat(left, ", "))
end

T.case("your own arrest, the whole way", function()
  arrestWorld() ask()
  T.ok("the car is called, nothing has happened to you", said() == "calling" and not w.hands and not w.rows["Never wanted"], tostring(said()))
  T.ok("hands up, and the officer who saw you comes", T.till(5000, function() return heard("coming") ~= nil end) and w.hands == true and w.held == true, tostring(said()))
  T.ok("nobody shoots meanwhile: both rows are on", w.rows["Never wanted"] and w.rows["Police ignore you"])
  T.ok("he cuffs you", T.till(4000, function() return heard("cuffed") ~= nil end) and w.cuffed[YOU] == true and w.said[1]:find("Hands behind", 1, true) ~= nil, tostring(w.said[1]))
  T.wait(300)
  T.ok("the line at the top", (T.task("own_arrest") or ""):find("Under arrest", 1, true) ~= nil, tostring(T.task("own_arrest")))
  T.ok("you are led to the car, and he goes back to work", T.till(15000, function() return heard("led") ~= nil end) and w.held == false, tostring(said()))
  T.ok("he steps behind you", T.till(600, function() return own().way.step == "close" end) and off(w.at[ONE], w.at[YOU]) > 0.5 and off(w.at[ONE], w.at[YOU]) < 1.2, dot(w.at[ONE]))
  T.ok("both set off at once, at a walk", T.till(2000, function() return own().way.step == "walk" end) and ledTo(YOU, ONE))
  T.ok("on the back seat", T.till(4000, function() return heard("seated") ~= nil end) and w.inside[YOU] == true)
  T.ok("he opened the back door and shut it behind you", w.doorBy == ONE and w.doorSeat == 2 and w.shut == true and not w.doorUs)
  T.ok("the car is fixed to its place until everybody sits", w.fixed == true and not w.inside[ONE], "fixed " .. tostring(w.fixed))
  T.ok("the officer gets in, and it drives to Hamlet", T.till(8000, function() return heard("riding") ~= nil end) and w.inside[ONE] and w.goal and off(w.goal, HALL) < 30, dot(w.goal))
  T.ok("and only now may it roll", w.fixed == false, "fixed " .. tostring(w.fixed))
  T.ok("one key skips it", w.prompt ~= nil and w.prompt.text == "Skip the ride")
  T.ok("an ambulance is not for you now", (T.need("busy")() or ""):find("under arrest", 1, true) ~= nil, tostring(T.need("busy")()))
  roll(30, 4)
  T.ok("where to, and how far", (T.task("own_arrest") or ""):find("To the Hamlet police station", 1, true) ~= nil and heard("moving") ~= nil and own().driven > 80, tostring(T.task("own_arrest")))
  w.at[CAR] = {x = w.goal.x + 3, y = w.goal.y, z = 5} T.wait(600)
  T.ok("there you get out", T.till(3000, function() return heard("station") ~= nil end) and not w.inside[YOU] and heard("station").place == "street" and s.dark == nil, dot(w.at[YOU]))
  T.ok("cuffs off and all is yours before anybody asks for money", not w.cuffed[YOU] and not w.rows["Never wanted"] and not w.rows["Police ignore you"] and w.released == 3, w.released .. " of 3 handed back")
  T.emit("own_arrest_end", {how = "fine"})
  given("and that is it", "done", "free to go")
  T.ok("nothing runs on", T.till(3000, function() return T.get("timer", "=ownarrest") == nil end) and T.says("Your own arrest"):find("free to go", 1, true) ~= nil, T.says("Your own arrest"))
end)
T.case("your own arrest, with Prison", function()
  T.ok("a short part of the ride", reach("riding", {prison = true}, {ride = "part"}))
  roll(20, 2) own().moved = vh.ticks() - 41000 T.wait(300)
  T.ok("then the picture goes dark", T.till(1500, function() return s.dark == 1 end) or heard("station") ~= nil)
  T.ok("you stand in the hall, without cuffs", T.till(6000, function() return heard("station") ~= nil and s.dark == 0 end) and heard("station").place == "hall" and off(w.at[YOU], HALL) < 1 and not w.cuffed[YOU] and w.frozen == false, dot(w.at[YOU]))
  T.emit("own_arrest_end", {how = "prison"})
  given("a sentence: Prison has you, you stay there", "done", "Prison")
  T.ok("in the hall", off(w.at[YOU], HALL) < 1, dot(w.at[YOU]))
  T.ok("no ride wanted", reach("riding", {prison = true}, {ride = "skip", talk = false}))
  roll(20, 1) own().moved = vh.ticks() - 3100
  T.ok("three seconds are enough", T.till(6000, function() return heard("station") ~= nil and s.dark == 0 end))
  T.ok("a silent officer", #w.said == 0, tostring(w.said[1]))
  T.emit("own_arrest_end", {how = "fine"})
  T.ok("the fine: out to the road in front of it", T.till(6000, function() return own() == nil end) and off(w.at[YOU], HALL) > 10 and off(w.at[YOU], HALL) < 40, dot(w.at[YOU]))
  given("and free", "done", "free to go")
  reach("riding", {prison = true}) w.prompt.on_use()
  T.ok("the key skips the rest", T.till(6000, function() return heard("station") ~= nil and s.dark == 0 end))
  own().since = vh.ticks() - 76000
  T.ok("nobody says what became of it: you are let go", T.till(6000, function() return own() == nil end) and off(w.at[YOU], HALL) > 10, dot(w.at[YOU]))
  given("all of it", "done")
end)
T.case("your own arrest: the way in", function()
  T.ok("nobody saw you up close: the officer of the car cuffs you", reach("led", {near = {}}) and heard("cuffed") ~= nil and w.said[1]:find("Hands behind", 1, true) ~= nil, tostring(w.said[1]))
  T.ok("he does not get to you: the same", reach("led", {lazy = true}) and w.held == false)
  arrestWorld({stubborn = true}) ask()
  local function atDoor() return T.till(15000, function() return own() and own().way and own().way.step == "in" end) end
  if atDoor() then own().way.since = vh.ticks() - 7100 end
  T.ok("you do not get in: put onto the seat", T.till(6000, function() return heard("riding") ~= nil end) and own().helped == true)
  arrestWorld({stubborn = true, never = true}) ask()
  if atDoor() then own().way.since = vh.ticks() - 14100 T.wait(400) end
  given("not even that: the old way", "broken", "did not get into the car")
  T.ok("the car is not left fixed", w.fixed == false, tostring(w.fixed))
  reach("led", {jammed = true}) T.till(1500, function() return own() and own().way.step == "door" end) own().way.since = vh.ticks() - 3600
  T.ok("the door does not open for him: opened all the same", T.till(1500, function() return heard("seated") ~= nil end) and w.doorUs == true)
end)
T.case("the game arrests you in the same moment", function()
  T.ok("begun after our cuffs: called off, the scene goes on", reach("cuffed", {stuck = true}) and (function() w.arrested = true return T.till(1200, function() return w.reset == 1 and not w.arrested end) end)() and own() ~= nil)
  reach("cuffed", {stuck = true}) w.arrested, w.stays = true, true
  T.ok("it stays: tried a few times, then its dark screen ends the scene", T.till(6000, function() return (w.reset or 0) >= 3 end))
  w.black = true T.till(1000, function() return own() == nil end) w.black, w.arrested = false, false
  T.ok("that is its business", select(2, said()) == "game", tostring(select(2, said())))
  T.get("owed", "=ownarrest").at = vh.ticks() - 12100 T.till(3000, function() return not w.cuffed[YOU] end)
end)
T.case("the game takes money for an arrest that was called off", function()
  local bank, added = 50000, {}
  T.purse(700) T.fakeVh("bank", function() return bank end)
  T.fakeVh("bank_add", function(v) added[#added + 1] = v bank = bank + v return true, "booked" end)
  local function fine() return T.get("fine", "=ownarrest") end
  reach("cuffed", {stuck = true}) w.arrested = true T.till(1200, function() return w.reset == 1 end)
  bank = bank - 15000
  T.ok("its price comes back, once", T.till(6000, function() return bank == 50000 end) and #added == 1 and added[1] == 15000, #added .. " payments, " .. bank)
  T.ok("and that is the end of it", T.till(2000, function() return fine() == nil end) and own() ~= nil)
  bank = bank - 250 T.till(1800, function() return false end)
  T.ok("what you pay yourself afterwards stays paid", bank == 49750 and #added == 1, bank)
  bank = 50000
  reach("cuffed", {stuck = true}) bank = bank - 400 T.till(1800, function() return false end)
  T.ok("no arrest of the game: nothing is paid back", bank == 49600 and #added == 1, bank)
  bank = 50000
  reach("cuffed", {stuck = true}) w.arrested = true T.till(1200, function() return w.reset == 1 end)
  T.need("own").stop("switched off") bank = bank - 15000 T.till(6000, function() return fine() == nil end)
  T.ok("the scene is over before it is booked: back all the same", bank == 50000 and #added == 2, bank)
  reach("cuffed", {stuck = true}) w.arrested = true T.till(1200, function() return w.reset == 1 end)
  T.need("own").stop("a load", true) bank = 1000 T.till(1800, function() return false end)
  T.ok("a load: the save has its own money", bank == 1000 and #added == 2 and fine() == nil, bank)
end)
T.case("why your arrest is no scene", function()
  local function no(what, text, more, before)
    arrestWorld(more) if before then before() end ask()
    T.till(9000, function() return said() == "refused" end)
    local state, _, why = said()
    T.ok(what, state == "refused" and why:find(text, 1, true) ~= nil and own() == nil and not w.hands and not w.cuffed[YOU] and w.rows["Never wanted"] == false and w.released == w.spawned, tostring(state) .. ", " .. tostring(why))
  end
  no("in a mission", "mission", nil, function() s.mission = true end)
  s.mission = false
  no("in a vehicle, on a boat", "not on foot", {ownCar = true})
  no("in the water", "in the water", {wet = true})
  no("in the air", "not on the ground", {air = true})
  no("on a ladder", "not on the ground", {climbs = true})
  no("in a building", "in a building", {house = 470785})
  no("far from any road", "no road", nil, function() T.fakeVh("road_near", function() return nil end) end)
  no("a road only high above", "no road", nil, function() T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z + 30}, 90 end) end)
  no("dead", "not now", {dead = YOU})
  no("experimental spawning is off", "no vehicle could be placed", {none = true})
  no("the menu's rows cannot be used", "rows", {noRows = true})
end)
T.case("your own arrest ends in the middle", function()
  for _, e in ipairs({
    {"you run before he is there", "coming", "ran", "you ran", function() w.lazy = true w.at[YOU] = {x = 0, y = 14, z = 5} end},
    {"you run in cuffs", "cuffed", "ran", "you ran", function() w.at[YOU] = {x = -14, y = 0, z = 5} end},
    {"you shoot", "coming", "ran", "opened fire", function() w.shoots = true end},
    {"you draw a weapon", "cuffed", "ran", "drew a weapon", function() w.gun = 5 end},
    {"you hit an officer", "coming", "ran", "hurt an officer", function() w.hurt[SAW] = true end},
    {"you hit the driver", "led", "ran", "hurt an officer", function() w.hurt[DRIVER] = true end},
    {"you get into another car", "cuffed", "ran", "got into a car", function() w.ownCar = true end},
    {"you get out on the way", "riding", "ran", "got out of the car", function() w.inside[YOU] = nil end},
    {"you die", "cuffed", "off", "you are down", function() w.dead = YOU T.wait(300) w.dead, w.hands = nil, false end},
    {"you die on the way", "riding", "off", "you are down", function() w.dead = YOU T.wait(300) w.dead, w.hands = nil, false end},
    {"a mission begins", "cuffed", "off", "a mission began", function() s.mission = true end},
    {"somebody else is played", "coming", "off", "somebody else", function() w.other = 900103 end},
    {"a load", "riding", "off", "the game was loaded", function() T.emit("player_spawned", {}) end},
    {"stars again", "cuffed", "off", "after you again", function() s.stars = 2 own().stars = vh.ticks() - 2900 end},
    {"the game arrests you itself", "coming", "game", "arrests you itself", function() w.lazy = true w.arrested = true T.wait(300) w.hands = false end},
    {"Police Supremacy is switched off", "coming", "off", "called off", function() T.emit("own_arrest_stop", {}) end},
    {"City services is switched off", "riding", "off", "switched off", function() T.need("own").stop("City services was switched off") end},
    {"switched off in cuffs", "cuffed", "off", "switched off", function() T.need("own").stop("City services was switched off") end},
    {"the car does not get through", "coming", "broken", "did not get through", function() w.lazy = true own().start = vh.ticks() - 76000 end, {stuck = true}},
    {"the driver is shot by somebody", "riding", "broken", "driver is hurt", function() w.dead = DRIVER end},
    {"the car is gone", "riding", "broken", "vehicle is gone", function() w.gone = true w.inside[YOU] = nil end},
  }) do
    local more = {} for k, v in pairs(e[6] or {}) do more[k] = v end
    if e[2] == "coming" then more.lazy = true more.stuck = true elseif e[2] == "cuffed" then more.stuck = true end
    if reach(e[2], more) then
      e[5]() T.till(1500, function() return own() == nil end)
      if w.dead == nil and (e[1]:find("you die", 1, true)) then T.till(3000, function() return not w.cuffed[YOU] end) end
      given(e[1], e[3], e[4])
    else T.fail(e[1], "not even " .. e[2] .. ": " .. tostring(own() and own().state) .. ", " .. tostring(select(3, said()))) end
    s.mission, s.stars = false, 0
  end
end)
T.case("your own arrest ends in the dark, or at the station", function()
  local function dark(more) reach("riding", more) w.prompt.on_use() return T.till(3000, function() return w.frozen == true end) end
  T.ok("on the way in the dark", dark({prison = true}))
  T.need("own").stop("City services was switched off")
  given("switched off: back to where you gave up", "off", "switched off")
  T.ok("there", off(w.at[YOU], {x = 0, y = 0}) < 1, dot(w.at[YOU]))
  dark() own().since = vh.ticks() - 61000 T.wait(300)
  given("the way there breaks off: the same", "broken", "broke off")
  dark({prison = true})
  T.till(6000, function() return heard("station") ~= nil and s.dark == 0 end)
  T.need("own").stop("City services was switched off")
  given("switched off in the hall: back to where you gave up", "off", "switched off")
  T.ok("there", off(w.at[YOU], {x = 0, y = 0}) < 1, dot(w.at[YOU]))
  dark({prison = true}) T.emit("own_arrest_end", {how = "fine"})       -- too early: nobody has asked yet
  T.till(6000, function() return heard("station") ~= nil end) T.emit("own_arrest_end", {how = "fine"})
  T.ok("Prison does not ask at all: straight on to the road", T.till(6000, function() return own() == nil end) and off(w.at[YOU], HALL) > 10, dot(w.at[YOU]))
  given("and free", "done")
  for _, p in ipairs({true, false}) do
    dark({prison = p}) T.emit("own_arrest_stop", {}) T.till(9000, function() return own() == nil end)
    given("called off in the dark, Prison " .. (p and "on" or "off") .. ": to its end, then free", "done", "free to go")
    T.ok("outside", off(w.at[YOU], HALL) > 10 and off(w.at[YOU], HALL) < 40, dot(w.at[YOU]))
  end
  dark({prison = true}) T.till(6000, function() return heard("station") ~= nil and s.dark == 0 end) s.stars = 1 T.wait(300)
  given("stars at the station", "done", "after you again")
  s.stars = 0
end)
T.case("the cuffs come off", function()
  reach("cuffed", {stuck = true, sticky = 3}) w.at[YOU] = {x = -14, y = 0, z = 5} T.till(1000, function() return own() == nil end)
  T.ok("still on after the first try: looked at until they are off", T.till(6000, function() return not w.cuffed[YOU] end) and T.till(2000, function() return T.get("owed", "=ownarrest") == nil end), tostring(w.sticky))
  reach("riding", {prison = true}) w.sticky = 1 w.prompt.on_use() T.till(6000, function() return heard("station") ~= nil and s.dark == 0 end)
  T.ok("still on at the station: they come off while you are asked", T.till(3000, function() return not w.cuffed[YOU] and T.get("owed", "=ownarrest") == nil end) and own() ~= nil and T.get("timer", "=ownarrest") ~= nil, tostring(w.sticky))
  T.emit("own_arrest_end", {how = "prison"}) T.wait(100)
  reach("cuffed", {stuck = true}) w.black = true T.wait(300) w.black = false
  T.ok("the game went dark: its cuffs are left alone for a while", select(2, said()) == "game" and w.cuffed[YOU] == true, tostring(select(2, said())))
  T.get("owed", "=ownarrest").at = vh.ticks() - 12100
  T.ok("what is left after that is ours", T.till(3000, function() return not w.cuffed[YOU] end))
end)

-- ---------------------------------------------------------------- vehicles with a crew, for whoever asks
local PLACE = {x = 24, y = 6, z = 5}
local function heardService(id) local list = {} for _, v in ipairs(w.service or {}) do if v.id == id then list[#list + 1] = v.state end end return table.concat(list, " ") end
local function serviceWorld()
  T.need("service").stop()
  crewWorld()
  T.set("SOON", 100, "=service") T.later(function() T.set("SOON", 1200, "=service") end)
  w.service = {}
  T.fakeVh("emit", function(name, v) if name == "service_state" then w.service[#w.service + 1] = v end return vh.emit(name, v) end)
  T.emit("stage_people", {from = "a test", n = 0})
end
local function askFor(kind, id) T.emit("service_ask", {id = id or kind, from = "a test", kind = kind, at = PLACE}) T.wait(100) end
T.case("a vehicle with a crew for another mod", function()
  for _, kind in ipairs({"tow", "mechanic", "delivery", "collector", "patrol", "ambulance"}) do
    serviceWorld()
    askFor(kind)
    T.ok(kind .. ": it answers at once", heardService(kind) == "coming", heardService(kind))
    T.till(15000, function() return heardService(kind):find("working", 1, true) ~= nil end)
    local v = w.service[#w.service]
    T.ok(kind .. ": the person comes to the place and works", heardService(kind) == "coming near here working" and v.ped == tostring(ONE) and w.poser == ONE and off(w.at[ONE], PLACE) < 3, heardService(kind) .. ", " .. tostring(v.ped))
    T.ok(kind .. ": a driver and one more, no siren but for the ambulance", w.spawned == 3 and (kind ~= "tow" or not w.calls["VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS"]), tostring(w.spawned))
    T.emit("service_done", {id = kind})
    T.ok(kind .. ": gone when it is told so", T.till(9000, function() return w.released == 3 end) and heardService(kind) == "coming near here working gone", heardService(kind) .. ", " .. w.released)
  end
end)
T.case("why no vehicle comes", function()
  local function no(what, text) local v = w.service[#w.service] or {} T.ok(what, v.state == "none" and tostring(v.text):find(text, 1, true) ~= nil and w.spawned == 0, tostring(v.state) .. ", " .. tostring(v.text)) end
  serviceWorld() T.need("cfg").crews = false askFor("tow") no("switched off", "switched off")
  serviceWorld() s.mission = true askFor("tow") no("not in a mission", "mission")
  serviceWorld() s.stars = 1 askFor("tow") no("not with stars", "after you")
  serviceWorld() askFor("dragon") no("nobody does that", "nobody does")
  serviceWorld() T.emit("stage_people", {from = "a test", n = 2}) T.wait(50) askFor("tow") no("too many people already", "too many")
  T.emit("stage_people", {from = "a test", n = 0})
  serviceWorld() w.none = true askFor("tow") T.till(4000, function() return heardService("tow"):find("none", 1, true) ~= nil end) no("experimental spawning is off", "no vehicle")
  serviceWorld() askFor("tow") askFor("delivery")
  T.ok("one ordinary vehicle at a time", heardService("delivery") == "none" and heardService("tow") == "coming", heardService("delivery"))
  serviceWorld() askFor("tow") T.till(4000, function() return w.spawned == 3 end) s.mission = true
  T.ok("a mission begins: it goes", T.till(4000, function() return heardService("tow"):find("gone", 1, true) ~= nil end) and T.till(4000, function() return w.released == 3 end), heardService("tow"))
end)
T.case("nobody sends them home", function()
  serviceWorld() askFor("delivery")
  T.till(15000, function() return heardService("delivery"):find("working", 1, true) ~= nil end)
  T.get("out", "=service").ordinary.here = -1e9 // 1
  T.ok("they go by themselves", T.till(9000, function() return heardService("delivery"):find("gone", 1, true) ~= nil end) and w.released == 3, heardService("delivery"))
end)
T.case("the ambulance hands somebody on to the hospital", function()
  local PATIENT = 900020
  serviceWorld()
  w.at[PATIENT] = {x = PLACE.x + 1, y = PLACE.y, z = 5} s.health = 20
  T.fakeVh("nearby_people", function() return {PATIENT} end)
  askFor("ambulance")
  T.till(15000, function() return heardService("ambulance"):find("working", 1, true) ~= nil end)
  T.get("out", "=service").urgent.here = vh.ticks() - 6100 T.wait(500)
  local _, v = T.sent("hospital_ask")
  T.ok("the hospital is asked for the person who lies there", v and v.who == "person" and v.ped == tostring(PATIENT) and v.hurt == 90, v and tostring(v.hurt) or "nothing asked")
  T.emit("hospital_state", {id = v and v.id, state = "coming"})
  T.ok("it takes them: our people go", T.till(9000, function() return heardService("ambulance"):find("gone", 1, true) ~= nil end), heardService("ambulance"))
  crewWorld() s.health = 100
  T.fakeVh("better", {running = function(id) return id == "hospital" end, level = function() end})
  T.need("offerClinic")(1) T.wait(2700) if w.asked then w.asked.on_answer("go") end
  _, v = T.sent("hospital_ask")
  T.ok("you: the hospital is asked first", v and v.who == "player" and v.hurt == 50 and T.sent("clinic_take") == 0, v and tostring(v.hurt))
  T.wait(1300)
  T.ok("no answer within a second: the clinic, as before", T.sent("clinic_take") == 1)
end)

-- ---------------------------------------------------------------- reporting a crime
local function reports() return T.get("reports", "=report") end
local function reportWorld()
  serviceWorld()
  T.need("cfg").report = true
  T.need("report").stop()
  local list = reports()
  local was = {} for i, r in ipairs(list) do was[i] = r end
  for i = #list, 1, -1 do list[i] = nil end
  T.later(function() for i = #list, 1, -1 do list[i] = nil end for i, r in ipairs(was) do list[i] = r end vh.store.set("reports", list) T.set("readyAt", 0, "=report") end)
  T.set("readyAt", 0, "=report")
  local saw = T.get("saw", "=report") for i = #saw, 1, -1 do saw[i] = nil end
  s.day = 10
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return s.day end)
  w.talks = {}
  T.fakeVh("talk", function(o) w.talks[#w.talks + 1] = o return 900011 end)
  T.fakeVh("better", {running = function(id) return w.on ~= nil and w.on[id] == true end, level = function() end})
end
local function reported(answer)                  -- the officer asks, and you say this
  T.till(15000, function() return #w.talks > 0 end)
  if w.talks[1] then w.talks[1].on_answer(answer) end
  T.wait(100)
end
T.case("four reports", function()
  local FIGHTER = 900020
  reportWorld() w.on = {phone = true}
  w.at[FIGHTER] = {x = 20, y = 0, z = 5} w.fights = {[FIGHTER] = true}
  T.fakeVh("nearby_people", function() return {FIGHTER} end)
  T.wait(4200)
  T.need("report").send("fight", "well")
  T.ok("a patrol car comes to you", heardService(T.need("report").case().id) == "" and T.says("Your reports"):find("patrol car", 1, true) ~= nil or T.need("report").case() ~= nil, T.says("Your reports"))
  reported("yes")
  T.ok("the officer asked beside you", w.talks[1] ~= nil and w.talks[1].ped == ONE and w.talks[1].text:find("traces", 1, true) ~= nil, w.talks[1] and w.talks[1].text or "nobody asked")
  local r = reports()[1]
  T.ok("a true report is taken, and costs nothing", r and (r.how == "caught" or r.how == "open") and vh.cash() == 1000 and T.sent("offence") == 0, r and r.how)
  if r then r.how = "caught" end
  s.day, s.clock = 11, 600 T.need("report").letters()
  local _, m = T.sent("mail")
  T.ok("the next day the result is in the mail", m and m.sender == "Police" and m.text:find("caught", 1, true) ~= nil, m and m.text or "no mail")
  T.need("report").letters()
  T.ok("one letter only", T.sent("mail") == 1)

  reportWorld() T.need("report").send("shots", "nobody") reported("yes")
  T.ok("nothing happened: a false report costs $150", reports()[1].how == "false" and vh.cash() == 850 and T.told("made-up report"), vh.cash() .. ", " .. T.notices())
  reportWorld() w.on = {["police-supremacy"] = true} T.need("report").send("shots", "nobody") reported("yes")
  local _, o = T.sent("offence")
  T.ok("with Police Supremacy it is an offence, not two fines", o and o.what == "false_report" and o.grade == 1 and o.fine == 150 and vh.cash() == 1000, o and tostring(o.fine))
  reportWorld() T.need("report").send("shots", "nobody") reported("no")
  T.ok("taken back: free", reports()[1].how == "back" and vh.cash() == 1000)
  T.ok("the next one has to wait", T.need("report").why() ~= nil, tostring(T.need("report").why()))
end)
T.case("a report by phone, and what you did yourself", function()
  reportWorld() w.none = true
  T.need("report").send("theft", "well") reported("no")
  T.ok("no patrol car: the police ask on the phone", w.talks[1] ~= nil and w.talks[1].ped == nil and reports()[1].how == "back")
  reportWorld() w.shoots = 900020 w.at[900020] = {x = 12, y = 0, z = 5}
  T.fakeVh("nearby_people", function() return {900020} end)
  T.wait(4200)
  T.ok("shots near you are seen", #T.get("saw", "=report") == 1 and T.get("saw", "=report")[1].what == "shots")
  local saw = T.get("saw", "=report") for i = #saw, 1, -1 do saw[i] = nil end
  T.need("report").note("own", {x = 10, y = 0}, true)
  T.ok("your own fight is no crime to report", T.need("truth", "=report")(T.need("report").WHAT[2], {x = 10, y = 0}) == "own")
  T.ok("the page of the app", row("report", "Report it") ~= nil and row("report", "A theft") ~= nil and row("reports", "A theft") == nil)
end)

-- ---------------------------------------------------------------- the counters and lost property
local CLERK = 900040
local function counterWorld()
  serviceWorld()
  T.need("counter").stop()
  T.set("SERVE", 700, "=counter") T.later(function() T.set("SERVE", 6000, "=counter") end)
  T.set("tryAt", 0, "=counter")
  local lost = T.get("lost", "=counter") for i = #lost, 1, -1 do lost[i] = nil end
  T.later(function() for i = #lost, 1, -1 do lost[i] = nil end vh.store.set("lost", lost) end)
  w.at[CLERK] = {x = 22, y = 0, z = 3} w.talks = {}
  T.fakeVh("delete", function() w.released = w.released + 1 return true end)
  T.fakeVh("spawn_ped", function(_, at) w.spawned = w.spawned + 1 w.at[CLERK] = {x = at.x, y = at.y, z = at.z} return CLERK end)
  T.fakeVh("prompt", function(o) w.prompt = o return 900012 end)
  T.fakeVh("talk", function(o) w.talks[#w.talks + 1] = o return 900011 end)
  T.fakeVh("better", {running = function() return false end, level = function() end})
  s.day = 10 T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return s.day end)
  T.emit("place_found", {["for"] = "city-services.office", list = {{name = "Vice City Hall", x = 22, y = 0, ground = 5}}})
  T.need("cfg").counter = true
end
local function called() T.till(3000, function() return w.prompt ~= nil and w.prompt.text == "Take a number" end) if w.prompt then w.prompt.on_use() end return T.till(30000, function() return #w.talks > 0 end) end
T.case("the counter of an office", function()
  counterWorld()
  T.ok("somebody comes to stand outside the open town hall", T.till(4000, function() return T.get("clerk", "=counter") ~= nil end) and w.spawned == 1, T.says("Counter"))
  if w.prompt then w.prompt.on_use() end T.wait(700)
  T.ok("you have a number", (T.task("counter") or ""):find("Your number is", 1, true) ~= nil, tostring(T.task("counter")))
  T.ok("and it is called", called(), T.says("Counter"))
  w.talks[1].on_answer("pass")
  T.ok("the day pass costs $7 here", vh.cash() == 993 and T.need("hasPass")(), vh.cash() .. " in the wallet")
  s.at = {x = 400, y = 0, z = 5}
  T.ok("you are gone: so is the clerk", T.till(4000, function() return T.get("clerk", "=counter") == nil end))
  counterWorld() s.clock = 20 * 60 T.wait(2500)
  T.ok("nobody after closing time", T.get("clerk", "=counter") == nil and w.spawned == 0)
end)
T.case("lost property", function()
  counterWorld()
  local lost = T.get("lost", "=counter")
  T.fakeVh("goods", function(group) return group == "valuables" and {{hash = 0x1234, name = "Gold watch", kind = ""}} or {} end)
  T.fakeVh("take_item", function(h) w.took = h return true end)
  T.fakeVh("give_item", function(h) w.gave = h return true end)
  T.need("n", "=counter")
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 5) T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", 2)
  if not T.ok("your number is called", called()) then return end
  w.talks[1].on_answer("hand") T.wait(500)
  T.ok("what is in your bag", w.talks[2] ~= nil and w.talks[2].options[1].text == "Gold watch" and w.talks[2].options[1].right == "x 2")
  if not w.talks[2] then return end
  w.talks[2].on_answer("1")
  T.ok("handed in", w.took == 0x1234 and #lost == 1 and T.told("handed in"), T.notices())
  if not lost[1] then return end
  lost[1].out, s.day = "owner", 11 T.need("counter").letters()
  local page = row("lost", "Gold watch")
  T.ok("the next day a reward waits", T.told("left a reward") and page and page.right == "have it sent", page and page.right)
  local sum = lost[1] and lost[1].reward or 0
  page.on() T.wait(100)
  local _, inc = T.sent("income")
  T.ok("sent to you for $5", vh.cash() == 1000 + sum - 5 and inc and inc.sum == sum - 5 and inc.kind == "prize" and #lost == 0, vh.cash() .. " in the wallet")
  lost[1] = {no = 9, id = "0x1234", name = "Gold watch", day = T.need("S").day(), out = "nobody"}
  s.day = 13 T.ok("nobody asks: it lies there for three days", row("lost", "Gold watch").right == "nobody yet", row("lost", "Gold watch").right)
  s.day = 14 T.ok("then it is yours", row("lost", "Gold watch").right == "yours")
end)

-- ---------------------------------------------------------------- the bus you can see
local function busWorld()
  serviceWorld()
  T.need("cfg").bus = true
  w.moves = true
  w.at[CAR] = {x = 0, y = 200, z = 5}
  T.fakeVh("spawn_ped", function() w.spawned = w.spawned + 1 return DRIVER end)
  T.fakeVh("prompt", function(o) w.prompt = o return 900012 end)
  local base = T.need("n", "=crew")
  T.later(function() T.set("n", base, "=crew") end)
  T.set("n", function(name, ...)                  -- on the way it does not jump to the goal
    if name == DRIVE and T.get("b", "=bus") and T.get("b", "=bus").step ~= "coming" then w.goal = select(3, ...) return end
    return base(name, ...)
  end, "=crew")
  row("rail", "South Station").on()
end
T.case("a real bus", function()
  busWorld()
  T.ok("the fare is paid and it comes", T.get("trip") ~= nil and T.get("trip").bus == true and vh.cash() == 996 and T.till(12000, function() return w.prompt ~= nil and w.prompt.text == "Get on the bus" end), T.says("Bus"))
  if not w.prompt then return end
  w.prompt.on_use() T.wait(1200)
  T.ok("you sit in it and it drives to the other station", T.get("b", "=bus") ~= nil and T.get("b", "=bus").step == "rides" and w.goal ~= nil and w.goal.x > 1900, T.says("Bus"))
  T.wait(700)
  T.ok("the line at the top", (T.task("bus") or ""):find("South Station", 1, true) ~= nil, tostring(T.task("bus")))
  if not w.goal then return end
  w.at[CAR] = {x = w.goal.x + 5, y = w.goal.y, z = 5}
  T.ok("there you get off, nothing went dark", T.till(4000, function() return T.get("trip") == nil end) and s.dark == nil and T.told("Mind the gap") and vh.cash() == 996, T.notices())
  T.ok("bus and driver are handed back", w.released == 2, tostring(w.released))
end)
T.case("a real bus that does not work out", function()
  busWorld() T.till(12000, function() return w.prompt ~= nil end) if w.prompt then w.prompt.on_use() end T.wait(1200)
  T.ok("one key skips the rest", w.prompt ~= nil and w.prompt.text == "Skip the ride") if w.prompt then w.prompt.on_use() end
  T.ok("then it is dark for a moment, and you are there", T.till(9000, function() return T.get("trip") == nil end) and math.abs(s.at.x - 2000) < 30 and s.dark == 0 and vh.cash() == 996, string.format("%.0f", s.at.x))
  busWorld() T.till(12000, function() return w.prompt ~= nil end) T.need("bus").stop("a mission runs") T.wait(100)
  T.ok("called off: the money is back, you stay where you are", T.get("trip") == nil and vh.cash() == 1000 and s.at.x == 10, vh.cash() .. " in the wallet")
  crewWorld() w.none, w.moves = true, true T.need("cfg").bus = true row("rail", "South Station").on()
  T.ok("none can be placed: the short way at once", T.till(9000, function() return T.get("trip") == nil end) and math.abs(s.at.x - 2000) < 30 and vh.cash() == 996, string.format("%.0f", s.at.x))
end)

-- ---------------------------------------------------------------- one real vehicle, only in the game: a tow truck comes, somebody gets out and kneels
T.case("a real tow truck", function()
  local cfg = T.need("cfg") cfg.crews, cfg.fire, cfg.counter, cfg.report, cfg.ask = true, false, false, false, false
  T.later(function() T.need("service").stop() for k in pairs(cfg) do cfg[k] = nil end end)
  local me = vh.native("PLAYER::PLAYER_PED_ID")
  local seen, why = {}, nil
  local at = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me, {x = 0.0, y = 5.0, z = 0.0})
  T.need("service").send({id = "real", from = "the test", kind = "tow", at = at}, function(state, text) seen[#seen + 1] = state why = text end)
  T.till(60000, function() return seen[#seen] ~= "coming" and seen[#seen] ~= "near" and seen[#seen] ~= "here" end)
  T.value("a tow truck: its steps", table.concat(seen, " ") .. (why and ", " .. why or ""))
  if seen[#seen] ~= "working" then return T.skip("a real tow truck", why or "it did not get here in 60 s: " .. table.concat(seen, " ")) end
  T.wait(3000) T.shot("tow-truck")
  T.look("a tow truck and somebody beside you", "in the picture")
  T.need("service").done("real")
  T.game("they drive off", T.till(25000, function() return seen[#seen] == "gone" end), table.concat(seen, " "))
end)

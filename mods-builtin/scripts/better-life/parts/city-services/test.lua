-- Test of City services (docs/mod-tests.md): ambulance, fire service, bus and rail, offices. You are not moved and pay with the test's
-- money only. The crews are pretended here: nothing is spawned and nothing burns.
-- A real ride and a real ambulance are the release test "Documents and City services" (menu/city_probe.inc).
local MOVE, HEAL = "ENTITY::SET_ENTITY_COORDS", "ENTITY::SET_ENTITY_HEALTH"
local s                                          -- the situation
local function begin()
  local cfg = T.need("cfg")                       -- the short way, unless a case wants a crew
  cfg.inside = false
  cfg.real, cfg.fire, cfg.ask, cfg.patrol, cfg.crews, cfg.report, cfg.counter, cfg.bus, cfg.meeting, cfg.incident, cfg.helpcall, cfg.bystander = false, false, false, true, true, false, false, false, false, false, false, false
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
  T.fakeVh("wait", function(ms) return vh.wait((ms or 0) // 3) end)      -- the dark moments are a third as long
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
T.case("the ambulance bill: the account, too little money, and a payment the game refuses", function()
  begin()
  local B, charge = T.need("bills"), T.need("chargeAmbulance") local store = T.need("_ENV").vh.store
  T.later(function() local l = B.list() for i = #l, 1, -1 do l[i] = nil end store.set("bills", nil) end)
  -- The bank of this case books at once: how long the real one takes, and that it books only once, is shown where bills.lua is tested whole (Injuries).
  T.fakeVh("bank_take", function(sum) local wallet, bank = T.purse() T.purse(wallet, bank - sum) return true end)
  local cfg = T.need("cfg")
  T.purse(100, 5000) local text = charge() B.tick(vh.ticks())
  T.ok("the account holds it, but its switch is off (as it is at first): the account is left alone", cfg.account == false and vh.cash() == 0 and vh.bank() == 5000 and text == "$100 paid, the rest is written off.", text .. " $" .. vh.cash() .. " and $" .. vh.bank())
  cfg.account = true T.later(function() cfg.account = false end)
  T.purse(100, 5000) text = charge() B.tick(vh.ticks())
  T.ok("the wallet does not hold it: from the account", vh.cash() == 100 and vh.bank() == 4780 and B.open() == 0 and text == "$220 paid from your account.", text .. " $" .. vh.cash() .. " and $" .. vh.bank())
  T.purse(100, 50) text = charge()
  T.ok("neither holds it: what the wallet has, the rest is written off, as it was", vh.cash() == 0 and vh.bank() == 50 and B.open() == 0 and text == "$100 paid, the rest is written off.", text)
  local refuse = true
  T.fakeVh("cash_take", function(...) if refuse then return false, "the save is protected" end return vh.cash_take(...) end)
  T.purse(1000, 0) text = charge()
  local kept = store.get("bills", {})
  T.ok("the game refuses the payment: nothing is written off, the bill waits", vh.cash() == 1000 and B.open() == 1 and #kept == 1 and kept[1].sum == 220 and text == "The bill of $220 waits: the save is protected.", text .. " " .. vh.json.encode(kept))
  T.ok("the page shows it", T.says("Bills that wait (in testing)") == "1, $220: the save is protected", T.says("Bills that wait (in testing)"))
  refuse = false B.tick(vh.ticks() + 61000)
  T.ok("the page: none again", T.says("Bills that wait (in testing)") == "none", T.says("Bills that wait (in testing)"))
  T.ok("a minute later it is paid, once", vh.cash() == 780 and B.open() == 0 and #store.get("bills", {}) == 0, "$" .. vh.cash())
  B.tick(vh.ticks() + 130000) T.ok("and not again", vh.cash() == 780, "$" .. vh.cash())
  -- Since 2026-12-26 the menu undoes a booking of which only a half went through, and says no: then nothing was taken, so nothing is written off.
  refuse = true T.purse(100, 0) text = charge() kept = store.get("bills", {})
  T.ok("the part the wallet has is refused: nothing taken, the whole bill waits", vh.cash() == 100 and #kept == 1 and kept[1].sum == 220 and text == "The bill of $220 waits: the save is protected.", text .. " " .. vh.json.encode(kept))
  refuse = false B.tick(vh.ticks() + 400000) T.ok("the wallet is still short: it waits on, and no part of it is taken", vh.cash() == 100 and B.open() == 1, "$" .. vh.cash())
  T.purse(500, 0) B.tick(vh.ticks() + 800000) T.ok("enough: paid whole, once", vh.cash() == 280 and B.open() == 0, "$" .. vh.cash())
end)
T.case("why no ambulance comes", function()
  begin() T.emit("bleeding_out", {guard = true, floor = 20, down = true, left = 60}) T.wait(50) T.press("Call an ambulance")
  T.ok("you lie on the ground (Bleeding out): its own help is on the way, no second one", T.get("amb") == nil and T.told("somebody else has to call"), T.notices())
  T.emit("bleeding_out", {guard = true, floor = 20, down = false}) T.wait(50)
  T.mark() s.health = 200 T.press("Call an ambulance")
  T.ok("you are not hurt", T.get("amb") == nil and T.told("You are not hurt"), T.notices())
  begin() s.stars = 1 T.press("Call an ambulance")
  T.ok("not with stars", T.get("amb") == nil and T.told("police are after you"), T.notices())
  begin() T.emit("custody", {on = true, place = "cell"}) T.wait(60) T.press("Call an ambulance")
  T.ok("you serve a sentence (Prison says so): nobody of the city is called from a cell, and it says why", T.get("amb") == nil and T.told("Not while you serve a sentence"), T.notices())
  if T.has("cellAt") then T.set("cellAt", vh.ticks() - 6000) end
  T.ok("Prison fell silent without saying that it is over: after five seconds the word no longer holds", (T.need("busy")()) == nil, tostring((T.need("busy")())))
  T.emit("custody", {on = true}) T.wait(60) T.emit("custody", {on = false}) T.wait(60)
  T.ok("free again: nothing stands in the way", (T.need("busy")()) == nil, tostring((T.need("busy")())))
  call() s.stars = 1 T.wait(400)
  T.ok("stars on the way: it turns back, free of charge", T.get("amb") == nil and T.told("turns back") and vh.cash() == 1000, T.notices())
  local amb = call() s.at = {x = 500, y = 0, z = 5} amb.at = vh.ticks() T.wait(400)
  T.ok("you went away: it looks for you", T.get("amb") ~= nil and s.health == 80 and (T.task("ambulance") or ""):find("Go back", 1, true) ~= nil, tostring(T.task("ambulance")))
  amb.gone = vh.ticks() T.wait(400)
  T.ok("and leaves, free of charge", T.get("amb") == nil and T.told("did not find you") and vh.cash() == 1000, T.notices())
end)
T.case("an ambulance on its way, and the ways it ends", function()      -- every end goes through stopAll() or the look four times a second
  for _, e in ipairs({{"you die", function() T.emit("player_died", {}) end}, {"a mission begins", function() s.mission = true end}}) do
    local amb = call()
    if not T.ok(e[1] .. ": it was on its way", amb ~= nil) then return end
    e[2]() T.wait(300)
    T.ok(e[1] .. ": over, nothing paid, no line and no dark screen", T.get("amb") == nil and vh.cash() == 1000 and T.task("ambulance") == nil and (s.dark or 0) == 0 and s.health == 80,
      "$" .. vh.cash() .. ", line " .. tostring(T.task("ambulance")) .. ", dark " .. tostring(s.dark))
    s.mission = false
  end
  call() T.need("treat")() T.emit("player_spawned", {}) T.wait(300)      -- they begin, and the load comes before the first step of the treatment
  T.ok("a load in the moment they begin to treat you: bright, and nothing paid", T.get("amb") == nil and (s.dark or 0) == 0 and vh.cash() == 1000, "dark " .. tostring(s.dark) .. ", $" .. vh.cash())
end)
T.case("a ride between two stations", function()
  begin()
  T.ok("$3.50 for 2 km", row("rail", "South Station").right == "$3.50", row("rail", "South Station").right)
  T.ok("it ends", ride())
  T.ok("beside the road at the other station", math.abs(s.at.x - 2000) < 30 and s.at.z > 3 and s.at.z < 5, string.format("%.0f %.0f %.1f", s.at.x, s.at.y, s.at.z))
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
  do                                                          -- an older save: how a load is told and asked about: parts/car-trade/test.lua
    local R = T.need("receipts") local e = R.list[#R.list] T.ok("written down", e and e.kind == "pass" and e.sum == 10, tostring(e and e.what))
    for i = #R.list - 1, 1, -1 do table.remove(R.list, i) end e.open, e.unpaid = true, true T.emit("purchases_answer", {how = "undo"}) T.wait(100) T.ok("undone: no pass", T.says("Day pass") == "none" and #R.list == 0, T.says("Day pass"))
    T.purse(1000) T.press("Buy a day pass")
  end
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
local function lapse(k)                            -- the clock of the mod runs k times as fast, with every wait of it: the same steps in less time
  local from = vh.ticks()
  T.fakeVh("ticks", function() return k * vh.ticks() - (k - 1) * from end)
  T.fakeVh("wait", function(ms) return vh.wait((ms or 0) // k) end) T.fakeVh("after", function(ms, fn) return vh.after(ms // k, fn) end)
end
local function crewWorld(k)
  begin()
  local cfg = T.need("cfg")
  cfg.real = true
  w = {at = {[CAR] = {x = 0, y = 200, z = 5}}, inside = {}, spawned = 0, released = 0, calls = {}}
  local mine = {}
  local function own(name, fn) mine[name] = fn if name == GO then mine[GO .. "_EXTRA_PARAMS"] = fn end end
  w.own = own
  own("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return 1.0 end) own("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", function() end)
  own("ENTITY::GET_ENTITY_COORDS", function(e) if e == CAR or w.inside[e] then return w.at[CAR] end return w.at[e] or s.at end)
  own("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= CAR or not w.gone end)
  own("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead == e end)
  own("ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION", function() return not w.bare end)
  own("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", function() return true end)
  own("PHYSICS::ACTIVATE_PHYSICS", function() w.woken = (w.woken or 0) + 1 end)
  own("ENTITY::GET_ENTITY_SPEED", function(e) return e == CAR and 0.0 or w.speed or 0.0 end)
  own("PED::GET_VEHICLE_PED_IS_USING", function(e) return w.inside[e] and CAR or nil end)
  own("PED::SET_PED_INTO_VEHICLE", function(e) w.inside[e] = true end)
  own("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) if e == CAR then w.fixed = on if on then w.stood = (w.stood or 0) + 1 end end end)
  own("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", function(e, p) local c = w.at[e] or {x = 0, y = 0, z = 0} return {x = p.x - c.x, y = p.y - c.y, z = p.z - c.z} end)
  own("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function(e, o) local c = w.at[e] return {x = c.x + o.x, y = c.y + o.y, z = c.z + o.z} end)
  own("VEHICLE::IS_VEHICLE_SEAT_FREE", function() return true end)
  own("VEHICLE::SET_VEHICLE_DOORS_LOCKED", function(e, v) w.locks = w.locks or {} w.locks[e] = v end) own("VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS", function() return 1 end)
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
  own("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", function(_, on) w.muted = on if on == false then w.loud = true end end)      -- loud: it was heard at least once
  own("ENTITY::SET_ENTITY_HEADING", function(e, h) if e == CAR then w.turned = h end end)
  own("FIRE::STOP_ENTITY_FIRE", function() w.burning = nil end)
  for _, k in ipairs({"ENTITY::SET_ENTITY_PROOFS", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY",
      "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "PED::SET_DRIVER_ABILITY", "PED::SET_DRIVER_AGGRESSIVENESS", "TASK::CLEAR_PED_TASKS", "TASK::CLEAR_PED_TASKS_IMMEDIATELY", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_VEHICLE_DRIVE_WANDER",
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
  for _, from in ipairs({"@better-life/main.lua", "=crew", "=fire", "=patrol", "=ownarrest", "=service", "=report", "=counter", "=bus", "=stage", "=incident", "=emergency", "=carhelp", "=bystander", "=hook", "=truck", "=tow"}) do
    local part = from:sub(1, 1) == "="
    local real = part and T.need("n", from) or T.need("n")
    if part then T.set("n", answer(real), from) else T.set("n", answer(real)) end
    T.later(function() if part then T.set("n", real, from) else T.set("n", real) end end)
  end
  T.fakeVh("every", function(ms, fn) return vh.every(math.max(50, ms // 4), fn) end)      -- the crews look four times as often: nobody waits for them
  lapse(k or 3)
  T.fakeVh("find_model", function() return 1 end)
  T.fakeVh("story_person", function() return false end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("nearby_vehicles", function() return w.burning and {w.burning} or {} end)
  T.fakeVh("nearby_people", function() return {} end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 5}, 90 end)
  T.fakeVh("spawn_vehicle", function() if w.none then return nil end w.spawned = w.spawned + 1 return CAR end)
  T.fakeVh("spawn_ped", function() w.spawned = w.spawned + 1 return ({0, DRIVER, ONE, TWO})[w.spawned] end)
  T.fakeVh("delete", function() return true end)
  T.fakeVh("release", function() w.released = w.released + 1 return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "friendly") end)
  T.fakeVh("decide", function(o) w.asked = o return 900005 end)
  T.set("LEAST", 1, "=fire") T.set("CLEAR", 200, "=fire") T.later(function() T.set("LEAST", 5, "=fire") T.set("CLEAR", 2500, "=fire") end)
  T.set("seen", nil, "=fire") T.set("nextAuto", 0, "=fire") T.set("jobTill", 0, "=fire")
  local never = T.need("never", "=fire") for i = #never, 1, -1 do never[i] = nil end
  T.later(function() T.need("endAmbulance")() T.need("fire").stop() T.need("patrol").stop() T.need("report").stop() T.need("service").stop() T.need("counter").stop() T.need("sos").stop() T.need("incident").stop() T.need("crews").stop() local asked = T.need("asked", "=stage") for i = #asked, 1, -1 do asked[i] = nil end end)      -- before the natives come back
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
-- 2026-12-28, 00:34 in the game: a tow truck stood for 120 s at 0.0 m/s, on two more roads as well.
T.case("a vehicle that does not roll", function()
  local NEW = CAR + 11
  local said, ended, cars, gone, now, models
  local function send()
    crewWorld() w.stuck = true s.at = {x = 0, y = 0, z = 5}
    said, ended, cars, gone, now, models = {}, nil, {}, {}, nil, {}
    T.fakeVh("find_model", function(name) return name end)
    local log = T.need("log", "=crew") T.set("log", function(f, ...) said[#said + 1] = string.format(f, ...) end, "=crew") T.later(function() T.set("log", log, "=crew") end)
    T.fakeVh("delete", function(e) gone[#gone + 1] = e return true end)
    T.fakeVh("spawn_vehicle", function(key, p) now = CAR + #cars * 11 models[#models + 1] = key cars[#cars + 1] = now w.at[now] = {x = p.x, y = p.y, z = p.z} return now end)
    T.fakeVh("spawn_ped", function() w.spawned = w.spawned + 1 return ({DRIVER, ONE})[w.spawned] end)
    w.own("ENTITY::GET_ENTITY_COORDS", function(e) return w.inside[e] and w.at[w.inside[e]] or w.at[e] or s.at end)
    w.own("PED::GET_VEHICLE_PED_IS_USING", function(e) return w.inside[e] end)
    w.own("PED::SET_PED_INTO_VEHICLE", function(e, c) w.inside[e] = c end)
    return T.need("crews").send{name = "Tow truck", cars = {{"towtruck"}, {"bison3800"}}, people = {"s_m_x_aa_genmechanic_00"}, count = 1, siren = "off", goal = function() return s.at end, place = function() return s.at end,
      work = function() return true end, ended = function(_, why) ended = why end}
  end
  local function has(text) return table.concat(said, "|"):find(text, 1, true) ~= nil end
  local u = send()
  T.ok("it stands for five seconds: woken, and told to drive once more", T.till(6000, function() return has("has not moved: woken") end) and w.calls[DRIVE] == 2 and w.woken >= 2 and #cars == 1, (w.calls[DRIVE] or 0) .. " tasks")
  T.ok("the log says how it stands", has("frozen ") and has("asleep ") and has("ground loaded ") and has("the driver's task "), said[#said])
  T.ok("still nothing: another one, with the same two in it, and the old one is gone", T.till(9000, function() return has("does not roll: another") end) and u.car == NEW and gone[1] == CAR and #gone == 1 and w.inside[DRIVER] == NEW and w.inside[ONE] == NEW and w.spawned == 2, said[#said])
  T.ok("before that it was tried in steps, each with its line", has("driveable ") and has("now: undriveable off") and has("now: handbrake off") and has("now: a push of 3 m/s"), table.concat(said, " | "))
  T.ok("the third one is another model", T.till(30000, function() return has("another bison3800") end) and #cars == 3 and u.model == "bison3800" and models[2] == "towtruck", table.concat(models, " "))
  T.wait(1000) T.ok("three at most", #cars == 3, #cars)
  T.need("crews").stop()
  local places, H = {{x = 100, y = 0, z = 5}, {x = 60, y = 30, z = 5}}, T.need("H", "=crew")
  local was, asked = H.approach, 0
  T.later(function() H.approach = was end)
  local stood = T.need("stood", "=crew")
  for i = #stood, 1, -1 do stood[i] = nil end
  H.approach = function(_, near) asked = asked + 1 local p = near == 40 and places[2] or places[1] return p, 0, false, {at = p, way = 0, leads = 1} end
  stood[1] = {x = 110, y = 5}
  u = send() T.till(4000, function() return #cars > 0 end)
  T.ok("a road where one of ours stood is not taken again that day", asked == 2 and w.at[cars[1]].x == 60, asked .. " asked")
  T.need("crews").stop()
  stood[1] = {x = 300, y = 0, heavy = true}
  local real = {{"towtruck", heavy = true}, {"bison3800"}}
  local function tow() said, cars, gone, models, w.spawned = {}, {}, {}, {}, 0 return T.need("crews").send{name = "Tow truck", cars = real, people = {"s_m_x_aa_genmechanic_00"}, count = 1, siren = "off", goal = function() return s.at end, place = function() return s.at end, work = function() return true end, ended = function() end} end
  tow() T.till(4000, function() return #cars > 0 end) T.ok("where a heavy one stood that day a pickup comes at once", models[1] == "bison3800", table.concat(models, " ")) T.need("crews").stop()
  stood[1] = nil tow() T.till(30000, function() return #cars > 1 end) T.ok("a heavy one that does not roll: the next is the pickup, and it is kept in mind", models[1] == "towtruck" and models[2] == "bison3800" and stood[1] ~= nil and stood[1].heavy == true, table.concat(models, " ")) T.need("crews").stop()
  H.approach = was for i = #stood, 1, -1 do stood[i] = nil end
  u = send() T.till(4000, function() return u.rolls ~= nil end) w.at[CAR] = {x = w.at[CAR].x + 5, y = w.at[CAR].y, z = 5} T.wait(400)
  T.till(6500, function() return false end)
  T.ok("it has rolled, and now stands in a jam: neither woken nor another one", not has("woken") and #cars == 1, table.concat(said, " | "))
  T.need("crews").stop()
  u = send() T.till(9000, function() return has("now: undriveable off") end) w.at[CAR] = {x = w.at[CAR].x + 5, y = w.at[CAR].y, z = 5}
  T.ok("it rolls after one of the steps: the log names it", T.till(2000, function() return has("it rolls, 5 m by now; the last thing tried: undriveable off") end) and not has("handbrake off"), said[#said])
  T.need("crews").stop()
  u = send() T.fakeVh("world_to_screen", function() return 0.5, 0.5 end) T.till(4000, function() return u.state == "driving" end) w.at[CAR] = {x = 60, y = 0, z = 5}
  T.till(6500, function() return false end)
  T.ok("before your eyes no other one appears", #cars == 1 and #gone == 0, #cars)
  T.need("crews").stop()
end)
T.case("the ground is not loaded yet", function()
  local far = false
  local function send() return T.need("crews").send{name = "Tow truck", cars = {{"towtruck"}}, people = {"s_m_x_aa_genmechanic_00"}, count = 1, siren = "off", near = far and 150 or 60, away = far and 220 or 90, goal = function() return s.at end, place = function() return s.at end, work = function() return true end} end
  crewWorld() w.bare = true send() T.wait(700)
  T.ok("nothing is made while it is not there", w.spawned == 0, w.spawned)
  w.bare = false
  T.ok("it is there: the truck is made", T.till(3000, function() return w.spawned >= 1 end), w.spawned)
  T.need("crews").stop()
  crewWorld() w.bare = true send()
  T.ok("it never comes: made all the same, after a few seconds", T.till(6000, function() return w.spawned >= 1 end), w.spawned)
  T.need("crews").stop()
  crewWorld() w.bare = true local u = send() T.wait(400) T.need("crews").over(u, "called off") T.wait(2600)
  T.ok("called off meanwhile: nothing is made", w.spawned == 0, w.spawned)
  far = true crewWorld() w.bare = true send()
  T.ok("150 m away the game never says yes: it is not waited for", T.till(1500, function() return w.spawned >= 1 end), w.spawned)
  T.need("crews").stop()
end)
T.case("the people fit what stands on the car", function()
  local asked, missing = {}, false
  local function world()
    crewWorld() asked = {}
    T.fakeVh("find_model", function(name) asked[#asked + 1] = name return not (missing and name:find("_lx_")) and 1 or nil end)
    T.need("service").send({id = "fit", from = "test", kind = "patrol", at = {x = 0, y = 0, z = 5}}, function() end)
    T.till(4000, function() return w.spawned >= 3 end)
  end
  world() local words = table.concat(asked, " ")
  T.ok("the car of the county: officers of the county", words:find("stanierg2", 1, true) ~= nil and words:find("s_m_x_lx_policeambient_00", 1, true) ~= nil and not words:find("_ca_", 1, true), words)
  T.need("service").stop() T.need("crews").stop()
  missing = true world() words = table.concat(asked, " ")
  T.ok("a game without them: the officers of before", w.spawned >= 3 and words:find("s_m_x_ca_policeambient_00", 1, true) ~= nil, words)
end)
T.case("a long way on foot", function()
  crewWorld() s.at = {x = 0, y = 0, z = 5} T.fakeVh("road_near", function(p) return {x = 134, y = p.y, z = 5}, 90 end)
  local paces, said, log = {}, {}, T.need("log", "=crew")
  T.set("log", function(...) said[#said + 1] = string.format(...) end, "=crew") T.later(function() T.set("log", log, "=crew") end)
  w.own(GO, function(_, _, pace) paces[#paces + 1] = pace end)      -- on the way, and not there at once
  T.need("service").send({id = "far", from = "test", kind = "tow", at = {x = 0, y = 0, z = 5}}, function() end)
  T.till(9000, function() return #paces > 0 end)
  T.ok("134 m, no siren: they run", paces[1] == 3.0, tostring(paces[1]))
  T.ok("and the log follows them", T.till(9000, function() return table.concat(said, "|"):find("the crew is on foot, %d+ m to go") ~= nil end), said[#said])
  T.need("service").stop() T.need("crews").stop()
end)
T.case("far from a road", function()
  local function away(d) return function(p) return {x = d, y = p.y, z = 5}, 90 end end
  crewWorld() s.at = {x = 0, y = 0, z = 5} T.fakeVh("road_near", away(150))
  T.press("Call an ambulance")
  T.ok("150 m from a road: it drives there, and the paramedics walk over", T.till(9000, function() return unit() and unit().state == "working" end) and w.spawned == 4, unit() and unit().state or "no crew")
  T.need("endAmbulance")() T.need("crews").stop()
  crewWorld() s.at = {x = 0, y = 0, z = 5} T.fakeVh("road_near", away(250))
  T.press("Call an ambulance") T.till(3000, function() local a = T.get("amb") return a and a.real end)
  T.ok("250 m: nothing is made, and they come the short way", w.spawned == 0 and T.get("amb") and T.get("amb").real == "no road near you", w.spawned .. ", " .. tostring(T.get("amb") and T.get("amb").real))
  T.need("endAmbulance")()
  T.mark() T.need("fire").test() T.wait(200)
  T.ok("the fire service says so at once, and nothing is lit", job() == nil and w.spawned == 0 and T.told("no fire engine gets through") and not T.told("on its way"), T.notices())
  local ok, why = T.need("fire").incident({id = "far", at = {x = 0, y = 0, z = 5}, fire = false, trapped = 1}, function() end)
  T.ok("and the shared scene hears it", ok == false and why == "no road leads there", tostring(why))
  local heard = {} T.need("service").send({id = "far", from = "test", kind = "mechanic", at = {x = 0, y = 0, z = 5}}, function(state) heard[#heard + 1] = state end)
  T.ok("the mechanic is never announced", table.concat(heard, " ") == "none" and w.spawned == 0, table.concat(heard, " "))
end)
T.case("the place is gone while the crew is made", function()
  crewWorld() local asked, why = 0, nil
  T.need("crews").send{name = "Tow truck", cars = {{"towtruck"}}, people = {"s_m_x_aa_genmechanic_00"}, count = 1, siren = "off", place = function() end, work = function() end,
    goal = function() asked = asked + 1 if asked <= 2 then return s.at end end, ended = function(_, w_) why = w_ end}
  T.ok("called off, no error", T.till(9000, function() return why ~= nil end) and why == "called off", tostring(why))
end)

T.case("the paramedics follow you", function()
  if not callReal() then return T.ok("a crew came", false) end
  s.at = {x = 40, y = 0, z = 5}
  T.ok("they get up", T.till(6000, function() return unit() and unit().state == "walking" end), unit() and unit().state or "none")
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
  if T.till(2000, function() return T.get("seen", "=fire") ~= nil end) then T.get("seen", "=fire").wait = 1000 end      -- else five to ten seconds
  T.ok("a burning car: somebody calls it", T.till(16000, function() return job() ~= nil end) and T.told("somebody called"), T.notices())
  local health = 0.0                             -- an engine that is quite broken lights the car again
  w.own("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return health end) w.own("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", function(_, v) health = v end)
  T.till(30000, function() return job() == nil end)
  T.ok("the car is put out", w.burning == nil)
  T.ok("and its engine does not light it again, but is not mended", health == 0.3, tostring(health))
  crewWorld()                                    -- two cars side by side: the crew goes on to the second one, and the first is cooled as well
  local of, A, B = {[900010] = 0.0, [900011] = 0.0}, 900010, 900011
  w.burning = A w.at[A] = {x = 20, y = 0, z = 5} w.at[B] = {x = 26, y = 0, z = 5}
  w.own("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function(e) return of[e] or 1.0 end) w.own("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", function(e, v) of[e] = v end)
  T.press("Call the fire service")
  T.till(20000, function() return job() == nil or w.burning == nil end) w.burning = B
  T.ok("they go on to the car beside it", T.till(20000, function() return job() ~= nil and job().car == B end), T.notices())
  T.till(30000, function() return job() == nil end)
  T.ok("and neither of the two is lit again by its engine", w.burning == nil and of[A] == 0.3 and of[B] == 0.3, of[A] .. ", " .. of[B])
  crewWorld()
  w.burning = 900010 w.at[900010] = {x = 20, y = 0, z = 5}
  T.need("cfg").fire = true
  for _ = 1, 2 do T.emit("fire_job", {on = true}) T.wait(100) T.set("seen", {since = vh.ticks() - 20000, wait = 5000, at = {x = 20, y = 0, z = 5}}, "=fire") T.wait(800) end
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
  crewWorld()                                    -- a tow truck waits for them: they come all the same, and it only comes after them
  w.fire, w.stuck = {x = 30, y = 0, n = 2}, true
  T.press("Call the fire service") T.wait(500)
  local k = job()
  if not k then return T.ok("one the tow truck waits for", false, T.notices()) end
  k.called, k.waited, k.start = false, true, k.start - 6500
  w.fire.n = 0 T.wait(1200)
  T.ok("the tow truck waits: they come though the fire is out", job() == k and k.look == true, T.notices())
  w.stuck = nil w.at[CAR] = {x = k.at.x, y = k.at.y + 8, z = 5}
  T.ok("they get there, look, and are done", T.till(20000, function() return k.unit.state == "working" end) and T.till(20000, function() return job() == nil end) and T.told("made sure"), k.unit.state .. ", " .. T.notices())
end)
T.case("a fire that does not go out", function()
  crewWorld()
  w.fire = {x = 30, y = 0, n = 2, forever = true}
  T.press("Call the fire service")
  if T.till(12000, function() return job() and job().work > 6 end) then job().work = 44.5 end      -- they give up after 45 s of work
  T.ok("the crew gives up", T.till(70000, function() return job() == nil end) and T.told("burns on"), T.notices())
  T.press("Call the fire service")
  T.ok("and does not come to it again", job() == nil and T.told("Nothing burns near you"), T.notices())
end)

-- ---------------------------------------------------------------- the patrol car
local THIEF, SECOND = 900020, 900021
local CUFF, ASIDE = "TASK::CUFF_PED", "PED::_WARP_PED_OUT_OF_VEHICLE"
local function patrolWorld()
  T.need("patrol").stop()
  crewWorld(2)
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
  w.states = {} T.fakeVh("emit", function(name, v) if name == "suspect_state" then w.states[#w.states + 1] = v end return vh.emit(name, v) end)
  T.mark()
end
local function told(who) local _, v = T.sent("suspect_state") return v and v.who == tostring(who) and v.state or nil, v and v.text end
local function everTold(who, state) for _, v in ipairs(w.states or {}) do if v.who == tostring(who) and v.state == state then return true, v.text end end return false end      -- the car for the other one speaks up in between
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
T.case("riding along: the one in the back gets out again", function()
  local PUT = "PED::SET_PED_INTO_VEHICLE"
  local function boarding(slow)                              -- they sit, and the officer still gets in
    patrolWorld() local real = T.need("n", "=crew") w.slow = slow
    T.set("n", function(name, ...) if name == ENTER and ... == ONE and w.slow then return end return real(name, ...) end, "=crew") T.later(function() T.set("n", real, "=crew") end)
    ready(THIEF) return T.till(40000, function() local j = patrolJob() return j and j.inside and j.unit.state == (slow and "back" or "leaving") end) and patrolJob()
  end
  local function out(x) w.inside[THIEF] = nil w.at[THIEF] = {x = w.at[CAR].x + (x or 2), y = w.at[CAR].y, z = 5} end
  local j = boarding(true) if not T.ok("the officer is getting in", j, tostring(told(THIEF))) then return end
  out() T.wait(900) T.ok("out while he gets in: put back once", w.inside[THIEF] == true and j.again == true and told(THIEF) == "here", tostring(told(THIEF)))
  w.slow = false w.inside[ONE] = true T.ok("then it drives off with them", T.till(9000, function() return told(THIEF) == "taken" end) and handed(), tostring(told(THIEF)))
  j = boarding(true) out() T.wait(900) out() T.wait(2600) T.ok("out a second time: whoever asked has them again, and the car goes", told(THIEF) == "refused" and select(2, told(THIEF)):find("got out", 1, true) ~= nil and handed(), tostring(told(THIEF)))
  T.ok("only one answer", (function() local c = 0 for _, v in ipairs(w.states) do if v.state == "refused" or v.state == "taken" then c = c + 1 end end return c end)() == 1)
  j = boarding(true) out(30) T.wait(1200) T.ok("thirty metres away already: not pulled back", told(THIEF) == "refused" and not w.inside[THIEF], tostring(told(THIEF)))
  j = boarding() T.ok("driving off: nobody says 'taken' yet", j and told(THIEF) == "here", tostring(told(THIEF)))
  out() T.wait(900) T.ok("out just after it drove off: it stops, and they are put back", w.inside[THIEF] == true and j.unit.state == "leaving", j.unit.state)
  T.ok("and on it goes", T.till(9000, function() return told(THIEF) == "taken" end) and handed() and w.fixed == false)
  j = boarding() local u = j.unit T.need("crews").over(u, "the vehicle is gone") T.wait(100) T.ok("the car is lost on the way: one end, everything handed back", told(THIEF) ~= nil and told(THIEF) ~= "here" and patrolJob() == nil and w.released == 3, tostring(told(THIEF)))
  j = boarding() s.mission = true T.wait(1500) T.ok("a mission on the way: refused, and it ends", told(THIEF) == "refused" and T.till(4000, function() return patrolJob() == nil end), tostring(told(THIEF)))
end)
T.case("one patrol car at a time", function()
  patrolWorld() ready(THIEF) ready(THIEF) ready(SECOND)
  T.ok("the second one waits", T.till(1500, function() return everTold(SECOND, "waiting") end) and #T.get("queue", "=patrol") == 1 and T.says("Patrol car"):find("1 waiting", 1, true) ~= nil, T.says("Patrol car"))
  T.till(30000, function() local j = patrolJob() return j and j.who == tostring(SECOND) end)
  T.ok("then it is their turn", patrolJob() ~= nil and patrolJob().who == tostring(SECOND) and w.released == 3, w.released .. " handed back")
  T.emit("suspect_drop", {who = tostring(SECOND)}) T.wait(100)
  T.ok("called off", T.says("Patrol car") ~= nil and T.till(9000, function() return patrolJob() == nil end), T.says("Patrol car"))
  patrolWorld() ready(THIEF) ready(SECOND) T.get("queue", "=patrol")[1].asked = -1e9 // 1
  local state, text
  T.till(2000, function() state, text = everTold(SECOND, "refused") return state end)
  T.ok("nobody waits for ever", state and text:find("busy too long", 1, true) ~= nil, tostring(text))
end)
T.case("two vehicles at once never begin on one point", function()      -- 27 December 2026: a patrol car and an ambulance, one on top of the other
  local S = T.need("S")
  local goal = {x = 5000, y = 5000, z = 5}
  T.fakeVh("road_near", function(p) return {x = p.x, y = 5000, z = 5}, 90 end) T.fakeVh("nearby_vehicles", function() return {} end)
  local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local a, b, c = S.approach(goal, 90, 180), S.approach(goal, 90, 180), S.approach(goal, 90, 180)
  T.ok("three for the same place, each with room", a and b and c and far(a, b) > 9 and far(a, c) > 9 and far(b, c) > 9, string.format("%.0f, %.0f, %.0f m apart", far(a, b), far(a, c), far(b, c)))
  local begun = T.need("begun", "=stage") local function later() for _, x in ipairs(begun) do x.t = x.t - 20500 end end
  later() T.ok("twenty seconds later it is free again", far(S.approach(goal, 90, 180), a) < 1)
  later() T.emit("stage_begins", {from = "another mod", at = a}) T.wait(60)
  T.ok("one of another mod counts too", far(S.approach(goal, 90, 180), a) > 9)
  later() T.fakeVh("nearby_vehicles", function() return {vh.native("PLAYER::PLAYER_PED_ID")} end) T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = a.x + 2, y = a.y, z = 5} end)
  T.ok("and a car that stands there", far(S.approach(goal, 90, 180), a) > 9)
end)
T.case("the patrol car on a road in two halves", function()      -- 24 December 2026, US-82: 186 m off, 240 m nine seconds later, stuck twice, given up
  local function halves(p) if p.y >= 0 then return {x = p.x, y = 6, z = 5}, 90 end return {x = p.x, y = -6, z = 5}, 270 end
  patrolWorld() w.stuck = true w.at[THIEF] = {x = 0, y = -9, z = 5} T.fakeVh("road_near", halves)
  local at T.fakeVh("spawn_vehicle", function(_, p) w.spawned = w.spawned + 1 at = p w.at[CAR] = {x = p.x, y = p.y, z = 5} return CAR end)
  ready(THIEF) T.till(6000, function() local j = patrolJob() return j and j.unit and j.unit.state == "driving" end)
  local u = patrolJob() and patrolJob().unit if not T.ok("it is on its way", u ~= nil and at ~= nil, T.says("Patrol car")) then return end
  local far = math.sqrt(at.x ^ 2 + (at.y + 9) ^ 2) T.ok("it begins as near as yours does, 60 to 130 m", far >= 40 and far <= 140, string.format("%.0f m", far))
  T.wait(400) w.at[CAR] = {x = at.x * 1.0 + (at.x < 0 and -70 or 70), y = at.y, z = 5} u.bestAt = vh.ticks() - 9100
  T.till(1500, function() return w.puts end) T.ok("it only gets further away: put closer at once, not the same way once more", w.puts == 1 and not u.again, tostring(w.puts) .. ", again " .. tostring(u.again))
  local d = w.put and math.sqrt(w.put.x ^ 2 + (w.put.y + 9) ^ 2) or 0 T.ok("within a walk of them", d > 20 and d < 100, string.format("%.0f m", d))
  -- a long way on foot: up to 84 m, at a walk more than a minute
  w.at[CAR], w.stuck = {x = 80, y = -6, z = 5}, false u.park, u.state, u.since, u.walkAt = 84, "out", vh.ticks(), {}
  local walk = T.need("n", "=crew") T.set("n", function(name, ...) if name == WALK then return end return walk(name, ...) end, "=crew") T.later(function() T.set("n", walk, "=crew") end)
  w.inside[ONE] = true T.till(3000, function() return u.state == "walking" end) T.wait(300) u.since = vh.ticks() - 60000 T.wait(400)
  T.ok("80 m on foot: a minute is not too long", u.state == "walking" and patrolJob() ~= nil, u.state) u.since = vh.ticks() - 120000 T.wait(600)
  T.ok("two minutes are: it ends, and whoever asked is told", told(THIEF) == "refused" and patrolJob() == nil, tostring(told(THIEF)))
end)
T.case("nobody stands about in cuffs for ever", function()
  local bound = function() return T.need("bound", "=patrol") end
  patrolWorld() ready(THIEF)                     -- as if the officer had just put them in cuffs, and then it comes to nothing
  local j = patrolJob() if not T.ok("asked for", j ~= nil, tostring(told(THIEF))) then return end
  j.cuffed, w.cuffed[THIEF], j.start = vh.ticks(), true, -1e9 // 1 T.till(3000, function() return told(THIEF) == "refused" end)
  T.ok("it ends with them in cuffs: whoever asked is told, and we remember them", told(THIEF) == "refused" and w.cuffed[THIEF] and #bound() == 1, tostring(told(THIEF)) .. ", " .. #bound())
  T.wait(600) T.ok("first the one who asked has them", w.cuffed[THIEF] == true and T.get("timer", "=patrol") ~= nil, "")
  if bound()[1] then bound()[1].since = vh.ticks() - 121000 end T.wait(600) T.ok("two minutes later they still stand there: let go", not w.cuffed[THIEF] and w.free[THIEF] == true and #bound() == 0, #bound() .. " left")
  T.ok("and nothing runs on", T.till(3000, function() return T.get("timer", "=patrol") == nil end), "")
  local tick = T.need("tick", "=patrol")          -- the same once more, by hand: the way there takes long
  local function again() w.cuffed[THIEF], w.free[THIEF] = true, nil bound()[1] = {ped = THIEF, who = tostring(THIEF), at = {x = w.at[THIEF].x, y = w.at[THIEF].y, z = 5}, since = vh.ticks() - 121000} end
  again() w.at[THIEF] = {x = w.at[THIEF].x + 20, y = w.at[THIEF].y, z = 5} tick() T.ok("led away by somebody: not touched", w.cuffed[THIEF] == true and #bound() == 1, "")
  again() w.cuffed[THIEF] = nil tick() T.ok("freed by the one who asked: forgotten", #bound() == 0 and w.free[THIEF] == nil, "")
  again() T.need("patrol").stop() T.ok("switched off: nothing is left of it", #bound() == 0 and T.get("timer", "=patrol") == nil, "")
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
  patrolWorld() T.fakeVh("road_near", function() return {x = 120, y = 0, z = 5}, 90 end) ready(THIEF)
  T.ok("120 m to walk in cuffs is too far: refused at once", told(THIEF) == "refused" and w.spawned == 0, tostring(told(THIEF)))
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
  T.press("Test: a patrol car fetches somebody")
  T.ok("somebody stands there with their hands up, and it comes", T.till(1500, function() return told(THIEF) ~= nil end) and w.calls["TASK::TASK_HANDS_UP"] == 1 and (told(THIEF) == "coming" or told(THIEF) == "near"), T.says("Patrol car"))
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
  crewWorld(4)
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
    ["PED::IS_PED_SHOOTING"] = function() return w.shoots == true end, ["PED::IS_PED_RAGDOLL"] = function() return w.lies == true end,
    ["VEHICLE::SET_VEHICLE_FORWARD_SPEED"] = function() w.pushed = true end,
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
    ["TASK::CLEAR_PED_TASKS"] = function(e) if e == YOU then w.hands, w.knees = false, false w.pose = not w.cuffed[YOU] and "ended" or w.pose end end,
    ["TASK::CLEAR_PED_TASKS_IMMEDIATELY"] = function(e) if e == YOU then w.hands = false w.pose = not w.cuffed[YOU] and "ended" or w.pose end end,
    ["PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS"] = function(e, on) if e == YOU then w.rest = on end end, ["PED::SET_PED_CAN_PLAY_AMBIENT_BASE_ANIMS"] = function() end,
    ["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] = function(e) if e == YOU then w.asked = (w.asked or "") .. "kneel " w.knees = w.kneels == "kneel" end end,
    ["PED::GET_PED_BONE_COORDS"] = function(e, b) if e == YOU and w.kneels and b ~= vh.joaat("skel_l_hand") and b ~= vh.joaat("skel_r_hand") then return {x = 0, y = 0, z = b == vh.joaat("skel_head") and (w.knees and 4.9 or 5.6) or 4.1} end if e ~= YOU or not w.arms then return nil end local c, back = w.at[YOU], w.cuffed[YOU] and (w.arms == "good" or w.tight and w.arms ~= "never") return {x = c.x + (b == vh.joaat("skel_l_hand") and 0.08 or -0.08), y = c.y + (back and -0.2 or 0.2), z = 6} end,
    ["ENTITY::GET_ENTITY_FORWARD_VECTOR"] = function() return {x = 0, y = 1, z = 0} end,
    ["PED::SET_ENABLE_HANDCUFFS"] = function(e, on) if e == YOU then w.tight = on == true w.turns = (w.turns or 0) + 1 end end,
    ["PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"] = function(e, on) if e == SAW then w.held = on end end,
    ["PED::_WARP_PED_OUT_OF_VEHICLE"] = function(e) w.inside[e] = nil w.at[e] = {x = w.at[CAR].x + 2, y = w.at[CAR].y, z = 5} end,
    ["PED::SET_PED_INTO_VEHICLE"] = function(e) if not (w.never and e == YOU) then w.inside[e] = true end end,
    ["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = function(e, p) w.at[e] = {x = p.x, y = p.y, z = p.z} end,
    ["ENTITY::FREEZE_ENTITY_POSITION"] = function(e, on) if e == CAR then w.fixed = on if on then w.stood = (w.stood or 0) + 1 end else w.frozen = on end end,
    ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end,
    ["STREAMING::REQUEST_COLLISION_AT_COORD"] = function() end,
    [WALK] = function(e, to) if e == SAW and w.lazy then return end w.at[e] = {x = w.at[to].x + 1, y = w.at[to].y, z = 5} end,
    [OUT] = function(e) if w.sits and e == YOU then return end w.inside[e] = nil w.at[e] = {x = w.at[CAR].x + 2, y = w.at[CAR].y, z = 5} end,
    [ENTER] = function(e) if not (w.stubborn and e == YOU) then w.inside[e] = true w.boarded = w.boarded or {} w.boarded[e] = w.fixed == true end end,
    [DRIVE] = function(_, _, to) if off(to, w.at[YOU]) > 300 then w.goal = to elseif not w.stuck then w.at[CAR] = {x = to.x, y = to.y + 8, z = to.z} end end}
  for _, from in ipairs({"=ownarrest", "=crew", "=kneel"}) do
    local real = from ~= "=ownarrest" and T.need("n", from) or base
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
  look(own() ~= nil, "it still runs") look(w.cuffed[YOU], "cuffs") look(w.tight, "the second cuffs") look(w.inside[YOU], "in the car") look(w.frozen, "frozen") look(w.hands, "hands up")
  look(w.rows["Never wanted"] ~= (w.never0 or false) or w.rows["Police ignore you"], "the rows") look((s.dark or 0) ~= 0, "dark") look(T.task("own_arrest") ~= nil, "the line") look(w.prompt, "the key")
  look(w.fixed, "the car is fixed") look(w.held, "the officer who saw you") look(w.spawned > 0 and w.released ~= (w.gone and 2 or 3), w.released .. " handed back") look(state ~= "over" or why ~= how, "said " .. tostring(state) .. " " .. tostring(why))
  T.ok(what, #left == 0 and (not text or words:find(text, 1, true) ~= nil), #left == 0 and words or table.concat(left, ", "))
end

T.case("your own arrest, the whole way", function()
  arrestWorld() T.fakeVh("ticks", function() return vh.ticks() end) ask()      -- every step is looked at: at its own pace
  T.ok("the car is called, nothing has happened to you", said() == "calling" and not w.hands and not w.rows["Never wanted"], tostring(said()))
  T.ok("hands up, and the officer who saw you comes", T.till(5000, function() return heard("coming") ~= nil end) and ((w.hands == true and w.held == true) or said() == "cuffed"), tostring(said()))
  T.ok("nobody shoots meanwhile: both rows are on", w.rows["Never wanted"] and w.rows["Police ignore you"])
  T.ok("he cuffs you", T.till(4000, function() return heard("cuffed") ~= nil end) and w.cuffed[YOU] == true and w.said[1]:find("Hands behind", 1, true) ~= nil, tostring(w.said[1]))
  T.wait(300)
  T.ok("the line at the top", (T.task("own_arrest") or ""):find("Under arrest", 1, true) ~= nil, tostring(T.task("own_arrest")))
  T.ok("he stays with you until the other one is there", T.till(9000, function() return own() and own().gaveAt ~= nil end) and w.held == true and off(w.at[SAW], w.at[YOU]) < 3, tostring(said()))
  T.ok("you are led to the car, and he goes back to work", T.till(15000, function() return heard("led") ~= nil end) and w.held == false, tostring(said()))
  T.ok("handed over in words", w.said[2]:find("All yours", 1, true) ~= nil and w.said[3]:find("take it from here", 1, true) ~= nil, table.concat(w.said, " | "))
  T.ok("he steps behind you", T.till(600, function() return own().way.step == "close" end) and off(w.at[ONE], w.at[YOU]) > 0.5 and off(w.at[ONE], w.at[YOU]) < 1.2, dot(w.at[ONE]))
  T.ok("both set off at once, at a walk", T.till(2000, function() local x = own() return x and x.way and x.way.step ~= "close" end) and ledTo(YOU, ONE))
  T.ok("on the back seat", T.till(4000, function() return heard("seated") ~= nil end) and w.inside[YOU] == true)
  T.ok("he opened the back door and shut it behind you", w.doorBy == ONE and w.doorSeat == 2 and w.shut == true and not w.doorUs)
  T.ok("the car is fixed to its place until everybody sits", T.till(3000, function() return (w.boarded or {})[ONE] ~= nil end) and w.boarded[YOU] == true and w.boarded[ONE] == true,
    "you " .. tostring((w.boarded or {})[YOU]) .. ", he " .. tostring((w.boarded or {})[ONE]))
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
T.case("your own arrest: on your knees", function()
  local WAYS = T.need("WAYS", "=kneel") T.keep(WAYS) WAYS[1].wait = 300
  T.keep(T.need("failed", "=kneel"))
  local function goes(kneels, more) arrestWorld({kneels = kneels, lazy = true}) ask(more or {kneel = true}) return T.till(6000, function() return heard("coming") ~= nil end) end
  T.ok("you go down while he comes over, and no hands up on top of it", goes("kneel") and T.till(2000, function() return w.knees end) and not w.hands and w.asked == "kneel ", tostring(w.asked))
  w.lazy = false T.ok("he is there: up first, then the cuffs", T.till(9000, function() return heard("cuffed") ~= nil end) and not w.knees and w.cuffed[YOU] == true, tostring(said()))
  T.ok("the game does not play along: hands up as before", goes("never") and T.till(5000, function() return (w.calls["TASK::TASK_HANDS_UP"] or 0) == 1 end) and w.asked == "kneel " and not w.knees, tostring(w.asked))
  T.need("own").stop("switched off") given("called off: nothing stays", "off")
  T.ok("nobody asked for it: hands up as ever", goes("kneel", {}) and (w.calls["TASK::TASK_HANDS_UP"] or 0) == 1 and w.asked == nil)
end)
T.case("your own arrest: brought out of the hospital by officers", function()
  arrestWorld() w.cuffed[YOU] = true ask({cuffed = true, lent = true, waiting = true})
  T.ok("in cuffs already: no hands up, no second time", T.till(5000, function() return heard("cuffed") ~= nil end) and own().brought == true and w.cuffed[YOU] == true)
  local c = w.at[CAR]
  T.ok("the car stands there, it does not have to come", own() and own().unit.parked ~= nil and own().unit.state ~= "driving", own() and own().unit.state)
  T.ok("handed over and led to it", T.till(15000, function() return heard("led") ~= nil end), tostring(said()))
  T.ok("and off", T.till(15000, function() return heard("riding") ~= nil end), tostring(said()))
  T.ok("the officer of the hospital stays the hospital's", w.held == true) w.held = false
  T.emit("own_arrest_stop", {}) given("called off: free again", "off")
end)
T.case("your own arrest, with Prison", function()
  T.ok("a short part of the ride", reach("riding", {prison = true}, {ride = "part"}))
  roll(20, 2) own().moved = vh.ticks() - 41000 T.wait(300)
  T.ok("then the picture goes dark", T.till(1500, function() return s.dark == 1 end) or heard("station") ~= nil)
  T.ok("you stand in the hall, still in cuffs", T.till(6000, function() return heard("station") ~= nil and s.dark == 0 end) and heard("station").place == "hall" and off(w.at[YOU], HALL) < 1 and w.cuffed[YOU] == true and w.frozen == false, dot(w.at[YOU]))
  T.emit("own_arrest_fetch", {})
  T.ok("a sentence: fetched, and the cuffs come off in the dark", T.till(6000, function() return heard("fetched") ~= nil end) and s.dark == 1 and not w.cuffed[YOU], tostring(said()))
  T.emit("own_arrest_end", {how = "prison"}) T.wait(100)
  T.ok("Prison goes on in the dark", own() == nil and s.dark == 1 and said() == "over", s.dark)
  T.ok("our dark ends soon, so that Prison can make it light", T.till(3000, function() return s.dark == 0 end), s.dark)
  given("Prison has you, you stay there", "done", "Prison")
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
T.case("your own arrest: a jam on the way", function()
  if not T.ok("on the way", reach("riding", {prison = true})) then return end
  roll(20, 1) w.at[CAR] = {x = w.at[CAR].x, y = w.at[CAR].y, z = 5}
  T.till(3000, function() return own().stood ~= nil end)
  local here = {x = w.at[CAR].x, y = w.at[CAR].y}
  T.ok("a red light is no jam", off(w.at[CAR], here) < 1 and not own().jumps)
  T.fakeVh("nearby_vehicles", function() return {} end)
  T.set("n", (function(real) return function(name, e, p, ...) if name == "ENTITY::SET_ENTITY_COORDS" and e == CAR then w.at[CAR] = {x = p.x, y = p.y, z = p.z} return end return real(name, e, p, ...) end end)(T.need("n", "=ownarrest")), "=ownarrest")
  own().moved = own().moved or vh.ticks() own().stood = vh.ticks() - 16000
  -- The nearest lane leads back, the one 7 m beside it leads on: it is put into that one.
  local goal, turned = own().to, nil
  local on = math.atan(-(goal.x - here.x), goal.y - here.y)
  T.fakeVh("road_near", function(p) local side = p.x * math.cos(on) + p.y * math.sin(on) - (here.x * math.cos(on) + here.y * math.sin(on)) return {x = p.x, y = p.y, z = 5}, math.deg(side > 3 and on or on + math.pi) end)
  w.own("ENTITY::SET_ENTITY_HEADING", function(e, h) if e == CAR then turned = h end end)
  local slow = 0 w.own("ENTITY::GET_ENTITY_SPEED", function() return slow end)
  T.ok("fifteen seconds without a metre: further along the road", T.till(6000, function() return off(w.at[CAR], here) > 40 end), dot(w.at[CAR]))
  T.ok("in the lane that leads on", turned ~= nil and math.cos(turned - on) > 0.99, tostring(turned) .. " / " .. on)
  T.wait(900) T.ok("it stays dark until it drives", own() ~= nil and own().jumping == true and s.dark == 1, string.format("%s, jumping %s, jumps %s, %s", s.dark, tostring(own() and own().jumping), tostring(own() and own().jumps), tostring(said())))
  own().ride, own().moved = "short", vh.ticks() - 39900      -- the short part of the ride is nearly over, most of it was the jam
  slow = 8 w.at[CAR] = {x = w.at[CAR].x - math.sin(on) * 20, y = w.at[CAR].y + math.cos(on) * 20, z = 5}
  T.ok("it rolls straight on: light again", T.till(3000, function() return own() and own().jumps == 1 and not own().jumping end) and s.dark == 0, s.dark)
  T.wait(1200)
  T.ok("and the ride goes on, not dark again at once", s.dark == 0 and own() ~= nil and own().state == "riding" and w.inside[YOU] == true, string.format("%s, dark %s, %s, inside %s", tostring(said()), s.dark, tostring(own() and own().state), tostring(w.inside[YOU])))
end)
T.case("your own arrest: brought down by an officer", function()
  arrestWorld({lies = true}) ask({taken = true})
  T.ok("in cuffs in that moment, before any car is there", w.cuffed[YOU] == true and own() ~= nil and own().state == "calling", tostring(own() and own().state))
  T.ok("he stays with you, no hands up", T.till(6000, function() return heard("cuffed") ~= nil end) and heard("coming") == nil and w.held == true and not w.hands, tostring(said()))
  T.emit("own_arrest_stop", {}) T.till(2000, function() return own() == nil end)
  T.ok("no scene possible: the cuffs of that moment come off", (function() arrestWorld({wet = true}) w.cuffed[YOU] = true ask({taken = true}) return T.till(2000, function() return not w.cuffed[YOU] end) end)() and own() == nil)
end)
T.case("your own arrest: walked to the station", function()
  reach("riding", {prison = true})
  T.ok("the pace is yours again once you sat in the car", w.pace and w.pace[YOU] == 3.0, tostring(w.pace and w.pace[YOU]))
  local seen
  w.goal = w.goal or HALL
  T.ok("the whole way there", T.till(20000, function() if own() and own().state == "riding" then own().moved = own().moved or vh.ticks() w.at[CAR] = {x = own().to.x + 6, y = own().to.y, z = 5} end return heard("escort") ~= nil end), tostring(said()))
  T.ok("out of the car, and on foot to the house", T.till(12000, function() seen = seen or own() and own().go and own().go.step == "walk" return heard("station") ~= nil end) and seen == true, tostring(said()))
  T.ok("in cuffs in the hall", T.till(3000, function() return s.dark == 0 end) and w.cuffed[YOU] == true and own().kept == true)
  T.emit("own_arrest_end", {how = "fine"})
  T.ok("settled: the cuffs come off, then out to the road", T.till(5000, function() return not w.cuffed[YOU] end) and T.till(6000, function() return own() == nil end) and off(w.at[YOU], HALL) > 10, dot(w.at[YOU]))
  T.ok("and you can run", w.pace[YOU] == 3.0, tostring(w.pace[YOU]))
  -- broken free on the way to the car: until 2026-12-31 the most of the walk stayed, and you fled from the police at a walk
  if reach("led") then
    T.ok("led to the car you are held at a walk", T.till(3000, function() return w.pace and w.pace[YOU] and w.pace[YOU] < 2 end), tostring(w.pace and w.pace[YOU]))
    w.shoots = true T.till(1500, function() return own() == nil end)
    T.ok("you break free: you can run", own() == nil and w.pace[YOU] == 3.0, tostring(w.pace[YOU]))
  else T.fail("led to the car", tostring(own() and own().state)) end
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
  arrestWorld({jammed = true}) local tried, first = {}, nil
  w.own("VEHICLE::SET_VEHICLE_DOOR_OPEN", function(_, d) tried[#tried + 1] = d first = first or d if d ~= first then w.door, w.doorUs, w.doorSeat = true, true, d - 1 end end)
  ask()
  T.ok("a door that stays shut: tried twice, then the other side, and you get in there", T.till(40000, function() return heard("seated") ~= nil end) and #tried >= 3 and tried[2] == first and tried[#tried] ~= first and not own().helped, table.concat(tried, " "))
  T.ok("its doors are not locked", w.locks ~= nil and w.locks[CAR] == 1)
  T.ok("the way there is on foot: a strange car counts from 9999 m on", (function() local far T.fake("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", function() end) arrestWorld() w.own("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", function(e, to, _, _, _, _, _, least) far = least w.at[e] = to end) ask() T.till(20000, function() return far ~= nil end) return far end)() == 9999.0)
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
T.case("led round a wall: away from the car at first, and that is no running", function()
  if not reach("led", {}) then return T.fail("led", "not even that: " .. tostring(own() and own().state)) end
  local x = own()
  local cop, car = x.unit.crew[1], x.unit.car
  local c = w.at[car] or {x = 0, y = 0, z = 5}
  local far = {x = c.x, y = c.y + x.far + 20, z = 5}
  w.lazy = true
  w.at[YOU], w.at[cop] = {x = far.x, y = far.y, z = 5}, {x = far.x + 1, y = far.y, z = 5} T.wait(600)
  T.ok("with the officer beside you it goes on", own() == x and x.state == "led", tostring(select(3, said())))
  w.at[YOU], w.at[cop] = {x = far.x, y = far.y + 10, z = 5}, {x = c.x + 2, y = c.y, z = 5} T.till(1500, function() return own() == nil end)
  given("away from the car and the officer", "ran", "you ran")
end)
T.case("your own arrest ends in the dark, or at the station", function()
  local function dark(more) reach("riding", more) w.prompt.on_use() return T.till(3000, function() return w.frozen == true end) end
  T.ok("on the way in the dark", dark({prison = true}))
  T.need("own").stop("City services was switched off")
  given("switched off: back to where you gave up", "off", "switched off")
  T.ok("there", off(w.at[YOU], {x = 0, y = 0}) < 1, dot(w.at[YOU]))
  dark() own().since = vh.ticks() - 61000 T.wait(300)
  given("the way there breaks off: the same", "broken", "broke off")
  reach("riding", {prison = true}) w.prompt.on_use() T.till(3000, function() return own() and own().state == "dark" end)
  local early = w.frozen ~= true w.dead = DRIVER T.wait(600)
  T.ok("the car is lost while it gets dark: you are taken to the station all the same", early and T.till(6000, function() return heard("station") ~= nil end), tostring(early) .. ", " .. tostring(select(3, said())))
  w.dead = nil T.need("own").stop("City services was switched off") T.wait(100)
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
  reach("riding", {prison = true}) w.prompt.on_use() T.till(6000, function() return heard("station") ~= nil and s.dark == 0 end)
  w.sticky = 1 T.emit("own_arrest_end", {how = "fine"})
  T.ok("still on after it is settled at the station: tried again until they are off", T.till(6000, function() return not w.cuffed[YOU] and T.get("owed", "=ownarrest") == nil end) and own() ~= nil and T.get("timer", "=ownarrest") ~= nil, tostring(w.sticky))
  T.till(6000, function() return own() == nil end)
  reach("cuffed", {stuck = true}) w.black = true T.wait(300) w.black = false
  T.ok("the game went dark: its cuffs are left alone for a while", select(2, said()) == "game" and w.cuffed[YOU] == true, tostring(select(2, said())))
  T.get("owed", "=ownarrest").at = vh.ticks() - 12100
  T.ok("what is left after that is ours", T.till(3000, function() return not w.cuffed[YOU] end))
end)

T.case("your hands go behind your back", function()
  local function late() local o = T.get("owed", "=ownarrest") if o and o.look then o.look = vh.ticks() end T.wait(300) end
  reach("cuffed", {stuck = true, arms = "good"}) T.ok("the pose is ended before the cuffs", w.pose == "ended" and w.cuffed[YOU] == true, tostring(w.pose)) T.ok("no pose of rest while you are bound", w.rest == false)
  late() T.ok("they are there: nothing more is done", not w.turns and T.get("owed", "=ownarrest").look == nil, tostring(w.turns))
  T.emit("own_arrest_stop", {}) T.till(1000, function() return own() == nil end)
  reach("cuffed", {stuck = true, arms = "front"}) late() T.ok("still in front: the game's other way", w.tight == true and w.turns == 1, tostring(w.turns)) late() T.ok("once", w.turns == 1 and T.get("owed", "=ownarrest").look == nil, tostring(w.turns))
  w.at[YOU] = {x = -14, y = 0, z = 5} given("you run: both ways are given back", "ran") T.ok("and off", w.tight == false)
  reach("cuffed", {stuck = true, arms = "never"}) late() late() T.ok("neither way helps: the scene goes on", own() ~= nil and w.turns == 1)
  T.need("own").stop("the game was loaded", true) T.ok("a load gives them back", w.tight == false and not w.cuffed[YOU])
  reach("cuffed", {stuck = true, arms = "front"}) late() w.dead = YOU T.till(1000, function() return own() == nil end) T.ok("you die: left alone until you are back", w.tight == true) w.dead = nil
  T.ok("then they come off", T.till(3000, function() return w.tight == false and not w.cuffed[YOU] end))
  reach("cuffed", {stuck = true, arms = "front"}) late() w.dead = YOU T.till(1000, function() return own() == nil end) w.dead = nil T.need("own").stop("City services was switched off") T.ok("switched off before that: at once", w.tight == false and not w.cuffed[YOU])
  reach("cuffed", {stuck = true}) late() T.ok("hands that cannot be read: left as they are", not w.turns) T.need("handsFree", "=ownarrest")(YOU) T.ok("and allowed again afterwards", w.rest == true)
end)
T.case("in the game: your own hands in cuffs", function()
  if T.rehearsal then return T.skip("in the game: your own hands in cuffs", "only in the game") end
  local N, ped = vh.native, vh.native("PLAYER::PLAYER_PED_ID")
  if N("PED::GET_VEHICLE_PED_IS_USING", ped, false) or N("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) > 0 then return T.skip("in the game: your own hands in cuffs", "you must stand on foot, without stars") end
  local bind, text, hands, free = T.need("bind", "=ownarrest"), T.need("handsText", "=ownarrest"), T.need("hands", "=ownarrest"), T.need("handsFree", "=ownarrest")
  local function owe(key, v) local o = T.get("owed", "=ownarrest") if o then o[key] = v end end
  local function off_() if T.get("owed", "=ownarrest") then free(ped) T.set("owed", nil, "=ownarrest") end end
  T.later(off_)
  local function good() local gap, front = hands(ped) return gap ~= nil and gap <= 0.26 and not front end
  local cam
  local function picture(name)                    -- a camera close behind you, on your wrists
    local c, f = N("ENTITY::GET_ENTITY_COORDS", ped, true), N("ENTITY::GET_ENTITY_FORWARD_VECTOR", ped)
    local _, front = hands(ped)
    local way = front and 1.1 or -1.1
    cam = cam or N("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    N("CAM::SET_CAM_ACTIVE", cam, true) N("CAM::SET_CAM_FOV", cam, 45.0)
    N("CAM::SET_CAM_COORD", cam, {x = c.x + f.x * way + f.y * 0.3, y = c.y + f.y * way - f.x * 0.3, z = c.z + 0.35}, false) N("CAM::POINT_CAM_AT_COORD", cam, {x = c.x, y = c.y, z = c.z})
    N("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    T.wait(250) T.shot(name)
  end
  T.later(function() if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) end end)
  T.value("your hands before", text(ped))
  bind(ped) owe("look", nil) local first = T.till(4000, good)
  T.value("the pose ended, then CUFF_PED", text(ped)) picture("own-hands-1")
  local second
  if not first then
    owe("tight", true) N("PED::SET_ENABLE_HANDCUFFS", ped, true, false) second = T.till(4000, good)
    T.value("then SET_ENABLE_HANDCUFFS(true, false)", text(ped)) picture("own-hands-2")
  end
  local third
  if not first and not second then               -- in a real arrest your hands are up before the cuffs come: no pose of rest then
    N("PED::SET_ENABLE_HANDCUFFS", ped, false, false) N("TASK::UNCUFF_PED", ped) N("TASK::TASK_HANDS_UP", ped, 1500, ped, -1, 0) T.wait(1200)
    N("TASK::CUFF_PED", ped) third = T.till(4000, good)
    T.value("hands up first, then CUFF_PED", text(ped)) picture("own-hands-up-first")
  end
  T.game("your hands are behind your back", first or second or third, first and "by the first way" or second and "by the second way" or third and "with the hands up first" or text(ped))
  off_() T.game("and free again", T.till(4000, function() return N("TASK::IS_PED_CUFFED", ped) ~= true end), text(ped))
  T.wait(1500) T.value("your hands afterwards", text(ped)) picture("own-hands-3")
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
    T.ok(kind .. ": it answers at once", heardService(kind):find("^coming") ~= nil, heardService(kind))
    T.till(15000, function() return heardService(kind):find("working", 1, true) ~= nil end)
    local v = w.service[#w.service]
    T.ok(kind .. ": the person comes to the place and works", heardService(kind) == "coming near here working" and v.ped == tostring(ONE) and w.poser == ONE and off(w.at[ONE], PLACE) < 3, heardService(kind) .. ", " .. tostring(v.ped))
    T.ok(kind .. ": a driver and one more", w.spawned == 3, tostring(w.spawned))
    local asked, want = w.calls["VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS"], kind == "ambulance" and "loud on the way, lights only at the place" or kind == "patrol" and "lights only, never loud" or "none at all"
    local is = not asked and "none at all" or w.loud and w.muted == true and "loud on the way, lights only at the place" or w.loud and "loud, also at the place" or "lights only, never loud"
    T.ok(kind .. ": its siren: " .. want, is == want, is)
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
  T.ok("one ordinary vehicle at a time", heardService("delivery") == "none" and heardService("tow"):find("^coming") ~= nil and not heardService("tow"):find("none"), heardService("tow") .. "; " .. heardService("delivery"))
  serviceWorld() askFor("tow") T.till(4000, function() return w.spawned == 3 end) s.mission = true
  T.ok("a mission begins: it goes", T.till(4000, function() return heardService("tow"):find("gone", 1, true) ~= nil end) and T.till(4000, function() return w.released == 3 end), heardService("tow"))
end)
T.case("nobody sends them home", function()
  serviceWorld() askFor("delivery")
  T.till(15000, function() return heardService("delivery"):find("working", 1, true) ~= nil end)
  T.get("out", "=service").ordinary.here = -1e9 // 1
  T.ok("they go by themselves", T.till(9000, function() return heardService("delivery"):find("gone", 1, true) ~= nil end) and w.released == 3, heardService("delivery"))
end)
T.case("police and medics come at the same time", function()
  serviceWorld()
  local S = T.need("service")
  local out = T.get("out", "=service") out.patrol = {id = "p", kind = {}, state = "coming"} T.later(function() out.patrol = nil end)
  askFor("ambulance") T.ok("a patrol car is out: the ambulance comes all the same", out.ambulance ~= nil and heardService("ambulance") ~= "", heardService("ambulance"))
  out.patrol = nil S.stop()
end)
T.case("free again in Hamlet: the way back", function()
  arrestWorld()
  local H = T.need("H", "=ownarrest") local was, free = H.runs, H.S.free H.runs, H.S.free = function(id) return id == "rides" or id == "map-markers" end, function() return true end
  T.later(function() H.runs, H.S.free = was, free end)
  T.set("back", nil, "=ownarrest") T.set("backPanel", nil, "=ownarrest") w.asked = nil
  local goal = {name = "Your car", x = 5000, y = 0, z = 5, at = vh.ticks() - 9000, tries = 0, ped = YOU} T.set("back", goal, "=ownarrest")
  w.at[YOU] = {x = HALL.x, y = HALL.y, z = 10} T.need("offerBack", "=ownarrest")(goal) T.ok("how do you get back?", w.asked ~= nil and #w.asked.options == 2 and w.asked.note == "Your car", w.asked and w.asked.text)
  T.mark() if w.asked then w.asked.on_answer("cab") end T.wait(60) T.ok("a cab", T.sent("ride_ask") == 1 and select(2, T.sent("ride_ask")).x == 5000)
  w.asked = nil goal = {name = "x", x = HALL.x + 100, y = HALL.y, z = 5, at = vh.ticks() - 9000, tries = 0, ped = YOU} T.set("back", goal, "=ownarrest") T.need("offerBack", "=ownarrest")(goal)
  T.ok("near enough: nobody asks", w.asked == nil and T.get("back", "=ownarrest") == nil)
end)
T.case("the ambulance hands somebody on to the hospital", function()
  local PATIENT = 900020
  serviceWorld()
  w.at[PATIENT] = {x = PLACE.x + 1, y = PLACE.y, z = 5} s.health = 20
  T.fakeVh("nearby_people", function() return {PATIENT} end)
  askFor("ambulance")
  T.till(15000, function() return heardService("ambulance"):find("working", 1, true) ~= nil end)
  T.get("out", "=service").ambulance.here = vh.ticks() - 6100 T.till(3000, function() return T.sent("hospital_ask") > 0 end)      -- its answer has to come within a second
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

T.case("officers who close a place off, forensics and the press", function()
  serviceWorld()
  local at, got = PLACE, {}
  T.emit("stage_people", {from = "a test", n = 3}) T.wait(50)
  T.emit("service_ask", {id = "c", from = "a test", kind = "cordon", at = at, stay = 800, park = 20}) T.wait(100)
  T.ok("they come, however many people are about", heardService("c") == "coming", heardService("c"))
  T.ok("both get out, and the driver too", T.till(9000, function() return heardService("c") == "coming near here working" end) and not w.inside[DRIVER] and not w.inside[ONE], heardService("c"))
  local v = w.service[#w.service]
  T.ok("the asker hears who they are", type(v.crew) == "table" and v.crew[1] == tostring(ONE) and v.crew[2] == tostring(DRIVER), v.crew and table.concat(v.crew, " ") or "none")
  T.ok("they may stay longer than others", T.get("out", "=service").scene.stay == 800)
  local spot = {x = at.x + 9, y = at.y + 4, z = 5}
  T.emit("service_order", {id = "c", n = 2, to = spot, look = at, pose = "flagger", key = 7})
  T.ok("sent to a place: there, and the posture", T.till(6000, function() return T.sent("service_at") > 0 end) and w.at[DRIVER].x == spot.x and w.poser == DRIVER, tostring(w.poser))
  local _, back = T.sent("service_at")
  T.ok("the answer names who and which order", back and back.ok == true and back.key == 7 and back.n == 2 and back.ped == tostring(DRIVER))
  T.mark() T.emit("service_order", {id = "c", n = 5, to = spot, key = 8}) T.wait(60) _, back = T.sent("service_at")
  T.ok("nobody of that number: said at once", back and back.ok == false and back.key == 8)
  T.emit("service_done", {id = "c"})
  T.ok("the driver takes the wheel again, and they are gone", T.till(6000, function() return heardService("c"):find("gone", 1, true) ~= nil end) and w.inside[DRIVER] == true, heardService("c"))
  for _, kind in ipairs({"forensics", "press"}) do
    serviceWorld()
    T.emit("service_ask", {id = kind, from = "a test", kind = kind, at = at}) T.wait(100)
    T.ok(kind .. ": two people at work", T.till(9000, function() return heardService(kind) == "coming near here working" end) and #w.service[#w.service].crew == 2, heardService(kind))
  end
end)
T.case("the officers of an incident stay for the crime scene", function()
  serviceWorld()
  local heard = {}
  T.need("service").send({id = "i", from = "City services", kind = "patrol", at = PLACE}, function(what) heard[#heard + 1] = what end)
  T.till(9000, function() return heard[#heard] == "working" end)
  local before = w.spawned
  T.emit("service_ask", {id = "c", from = "a test", kind = "cordon", at = PLACE}) T.wait(200)
  T.ok("no second car", w.spawned == before and heardService("c") == "here working", heardService("c") .. ", " .. w.spawned)
  T.ok("the incident lets go of them", heard[#heard] == "handed", table.concat(heard, " "))
  T.ok("the one at the wheel helps as well", T.till(3000, function() return not w.inside[DRIVER] end) and #T.get("out", "=service").scene.unit.crew == 2)
  T.ok("another patrol car can still come", T.need("service").whyNot("patrol") == nil, tostring((T.need("service").whyNot("patrol"))))
  T.need("service").done("i") T.wait(100) T.ok("the old number does nothing any more", not T.get("out", "=service").scene.over)
  T.emit("service_done", {id = "c"}) T.ok("and in the end they drive off", T.till(6000, function() return heardService("c"):find("gone", 1, true) ~= nil end), heardService("c"))
end)
T.case("a crew that stands there already", function()
  serviceWorld()
  local put
  T.fakeVh("spawn_vehicle", function(_, p, h) put = {p = p, h = h} w.spawned = w.spawned + 1 w.at[CAR] = {x = p.x, y = p.y, z = 5} return CAR end)
  T.emit("service_ask", {id = "c", from = "a test", kind = "cordon", at = PLACE, parked = {x = PLACE.x + 18, y = PLACE.y, z = 5, h = 90}})
  T.ok("it does not drive up", T.till(6000, function() return heardService("c") == "coming near here working" end) and put and put.p.x == PLACE.x + 18 and (w.calls[DRIVE] or 0) == 0, heardService("c"))
  T.near("turned as it was told", put and put.h or 0, math.pi / 2, .01)
end)
-- In there as well, with a question of their own (the rounds look for the name here): T.case("a real scene: somebody ...")
load(vh.read_file("parts/city-services/scene_test.lua"), "=scene_test")()(T, {crews = function() serviceWorld() end, state = function() return w, s end, own = function(...) return w.own(...) end, CAR = CAR, ONE = ONE})
load(vh.read_file("parts/city-services/tow_test.lua"), "=tow_test")()(T, {crews = function() serviceWorld() end, state = function() return w, s end, own = function(...) return w.own(...) end, heard = heardService, ME = function() return vh.native("PLAYER::PLAYER_PED_ID") end, CAR = CAR, DRIVER = DRIVER, ONE = ONE})
load(vh.read_file("parts/city-services/fire_test.lua"), "=fire_test")()(T, {crews = function() crewWorld() end, state = function() return w, s end, own = function(...) return w.own(...) end, CAR = CAR, ONE = ONE, TWO = TWO})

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
  T.need("report").look()                                    -- its look of every four seconds, now
  T.need("report").send("fight", "well")
  T.ok("a patrol car comes to you", T.need("report").case() ~= nil and (T.says("Your reports"):find("patrol car", 1, true) ~= nil or T.says("Your reports"):find("police", 1, true) ~= nil), T.says("Your reports"))
  T.wait(1200) T.ok("the line at the top says that they come", (T.task("report") or ""):find("Your report", 1, true) ~= nil or #w.talks > 0, tostring(T.task("report")))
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
  -- who vouches for you: the register, a permit or the court asks ("vouch_ask"), and the station answers after two tips that led to an arrest
  reportWorld()
  local list, today, cfg = reports(), T.need("S").day(), T.need("cfg")
  local function asks() T.mark() T.emit("vouch_ask", {id = "a test", ["for"] = "a permit", n = 3}) T.wait(60) local k, v = T.sent("vouch") return k, v end
  T.ok("no report yet: the station does not know you", asks() == 0)
  list[1] = {no = 1, what = "fight", area = "Hamlet", day = today - 3, how = "caught", told = true}
  T.ok("one tip that led to an arrest is not enough", asks() == 0)
  list[2] = {no = 2, what = "theft", area = "Hamlet", day = today - 10, how = "caught", told = true}
  local k, v = asks()
  T.ok("two of them: the police station gives its word", k == 1 and v.id == "a test" and v.list[1].name == "The police station" and v.list[1].from == "city-services" and v.list[1].trust == 70, k .. ": " .. vh.json.encode(v or {}))
  T.ok("and the page says so", tostring(T.says("Your reports")):find("gives its word", 1, true) ~= nil, tostring(T.says("Your reports")))
  cfg.vouch = false T.later(function() cfg.vouch = nil end) T.ok("its switch is off: no word", asks() == 0) cfg.vouch = nil
  list[2].day = today - 40 T.ok("an arrest of 40 days ago no longer counts", asks() == 0) list[2].day = today - 10
  list[3] = {no = 3, what = "shots", area = "Hamlet", day = today - 1, how = "false", told = true}
  T.ok("a made-up report meanwhile: no word", asks() == 0)
end)
T.case("a report inside the station", function()
  local OFFICER, HAMLET = 900050, {x = -2646.4, y = -3529.6, z = 8}
  local F, R = T.need("report"), T.need("report").room
  local o
  local function there(p) return p and p.z > 14 and p.z < 17 and math.abs(p.x + 2651.6) < 3 and math.abs(p.y + 3536.7) < 3 end
  local function step(what) return T.till(5000, function() return #w.talks > 0 and w.talks[#w.talks].text:find(what, 1, true) ~= nil and w.talks[#w.talks].done == nil end) end
  local function say(id) local q = w.talks[#w.talks] q.done = true q.on_answer(id) end
  local function out() return T.till(6000, function() return R.here() == nil and s.dark == 0 and s.frozen == false end) and math.abs(s.at.x - s.door.x) < 1 and math.abs(s.at.y - s.door.y) < 1 and s.pinned ~= true end
  local function world(how)
    o = how or {}
    reportWorld() lapse(4)
    T.need("cfg").inside = true R.stop() R.settled() R.failed = nil
    s.door = {x = -2640, y = -3525, z = 9} s.at, s.dark, s.frozen, s.stars, s.pinned = s.door, 0, false, 0, nil
    T.fake("ENTITY::GET_ENTITY_COORDS", function(e) if e == OFFICER then return w.at[OFFICER] end return s.at end)
    T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) local q = {x = p.x, y = p.y, z = p.z} if e == OFFICER then w.at[OFFICER] = q else s.at = q if o.stars and there(q) then s.stars = 2 end end end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) if e ~= OFFICER then s.frozen = on end end) T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", false)
    T.fake("ENTITY::GET_ENTITY_HEADING", 1.5) T.fake("ENTITY::SET_ENTITY_HEADING", nil) T.fake("ENTITY::DOES_ENTITY_EXIST", true)
    T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("PED::IS_PED_SHOOTING", function(e) return e ~= OFFICER and o.shoot == true end) T.fake("PED::IS_PED_IN_MELEE_COMBAT", false) T.fake("PLAYER::IS_PLAYER_FREE_AIMING", false)
    T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() s.stars = o.insist and 2 or 0 s.cleared = true end)
    T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 7) T.fake("INTERIOR::IS_INTERIOR_READY", true)
    T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", function() s.pinned = true end) T.fake("INTERIOR::UNPIN_INTERIOR", function() s.pinned = false end)
    T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function(e) if e == OFFICER then return not o.falls and there(w.at[OFFICER]) and 7 or 0 end return not o.shut and there(s.at) and 7 or 0 end)
    local his = {["ENTITY::GET_ENTITY_COORDS"] = function() return w.at[OFFICER] end, ["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = function(_, p) w.at[OFFICER] = {x = p.x, y = p.y, z = p.z} end,
      ["ENTITY::DOES_ENTITY_EXIST"] = function() return true end, ["ENTITY::IS_ENTITY_DEAD"] = function() return false end, ["INTERIOR::GET_INTERIOR_FROM_ENTITY"] = function() return not o.falls and there(w.at[OFFICER]) and 7 or 0 end}
    T.fakeVh("native", function(name, ...)      -- the officer is a number, which the game would not take
      if (...) == OFFICER then if his[name] then return his[name](...) end return nil end
      return vh.native(name, ...)
    end)
    T.fakeVh("spawn_ped", function(_, at) w.spawned = w.spawned + 1 w.at[OFFICER] = {x = at.x, y = at.y, z = at.z} return OFFICER end)
    T.fakeVh("delete", function(e) if e == OFFICER then w.deleted = (w.deleted or 0) + 1 end return true end) T.fakeVh("note_close", function() return true end)
    s.cleared = nil
  end
  world() F.start(HAMLET)
  T.ok("you are taken in, and an officer asks", step("What happened?") and there(s.at) and s.dark == 0 and s.frozen == false and w.talks[1].ped == OFFICER, dot(s.at))
  say("shots") T.ok("who it was", step("see who it was")) say("nobody")
  T.ok("and once more: do you stand by it", step("Nobody else has called so far"), w.talks[#w.talks].text) say("no")
  T.ok("taken back: outside again, no patrol car, nothing to pay", out() and reports()[1].how == "back" and vh.cash() == 1000 and w.deleted == 1 and w.spawned == 1, dot(s.at))
  world{stars = true} F.start(HAMLET) step("What happened?")
  T.ok("stars that came with the move are taken back", s.cleared == true and s.stars == 0) o.stars = nil
  o.insist = true s.stars = 2 T.ok("the game insists: out again, and not a second time", out() and R.at(HAMLET) == false, tostring(R.failed))
  world() F.start(HAMLET) step("What happened?") o.shoot = true T.wait(300) o.shoot = nil s.stars = 3
  T.ok("stars you earned stay yours: only out", out() and s.stars == 3 and s.cleared == nil, s.stars .. " stars")
  s.stars = 0 F.start(HAMLET) T.wait(200) T.ok("and not in again right after it", R.here() == nil and w.asked ~= nil)
  for _, e in ipairs({{"the room does not answer", {shut = true}}, {"the officer does not stand there", {falls = true}}}) do
    world(e[2]) F.start(HAMLET) T.ok(e[1] .. ": as everywhere", T.till(16000, function() return w.asked ~= nil end) and out() and w.asked.title == "Report a crime", dot(s.at))
  end
  world() F.start(HAMLET) step("What happened?") say("fight") step("see who it was") F.halt()
  T.ok("switched off inside: outside at once", R.here() == nil and s.dark == 0 and math.abs(s.at.x - s.door.x) < 1 and s.pinned == false, dot(s.at))
  world() F.start(HAMLET) step("What happened?") local x = s.at.x F.halt(true)
  T.ok("another save was loaded: nobody moves you", R.here() == nil and s.dark == 0 and s.at.x == x and s.pinned == false, dot(s.at))
  world() T.need("cfg").inside = false F.start(HAMLET) T.ok("the switch off: as before", w.asked ~= nil and R.here() == nil)
end)
T.case("a report by phone, and what you did yourself", function()
  reportWorld() w.none = true
  T.need("report").send("theft", "well") reported("no")
  T.ok("no patrol car: the police ask on the phone", w.talks[1] ~= nil and w.talks[1].ped == nil and reports()[1].how == "back")
  reportWorld() w.shoots = 900020 w.at[900020] = {x = 12, y = 0, z = 5}
  T.fakeVh("nearby_people", function() return {900020} end)
  T.need("report").look()                                    -- its look of every four seconds, now
  T.ok("shots near you are seen", #T.get("saw", "=report") == 1 and T.get("saw", "=report")[1].what == "shots")
  local saw = T.get("saw", "=report") for i = #saw, 1, -1 do saw[i] = nil end
  T.need("report").note("own", {x = 10, y = 0}, true)
  T.ok("your own fight is no crime to report", T.need("truth", "=report")(T.need("report").WHAT[2], {x = 10, y = 0}) == "own")
  T.need("report").stop() T.set("readyAt", 0, "=report")
  T.ok("two pages of the app: what happened, then who it was", row("report", "A theft") ~= nil and row("report", "A theft").open == "report:theft" and row("report:theft", "I saw nobody") ~= nil and row("reports", "A theft") == nil)
  T.mark() row("report:theft", "I saw nobody").on() local c = T.need("report").case() T.ok("the last answer sends it", c ~= nil and c.what.id == "theft" and c.who.id == "nobody" and row("report", "A theft").why ~= nil) T.need("report").stop()
end)

-- ---------------------------------------------------------------- the counters and lost property
local CLERK = 900040
local function counterWorld()
  serviceWorld() lapse(1)
  T.need("counter").stop()
  T.set("SERVE", 300, "=counter") T.later(function() T.set("SERVE", 6000, "=counter") end)
  T.set("tryAt", 0, "=counter")
  local lost = T.get("lost", "=counter") for i = #lost, 1, -1 do lost[i] = nil end
  T.later(function() for i = #lost, 1, -1 do lost[i] = nil end vh.store.set("lost", lost) end)
  w.at[CLERK] = {x = 22, y = 0, z = 3} w.talks = {}
  T.fakeVh("delete", function() w.released = w.released + 1 return true end)
  T.fakeVh("spawn_ped", function(_, at) w.spawned = w.spawned + 1 w.at[CLERK] = {x = at.x, y = at.y, z = at.z} return CLERK end)
  T.fakeVh("prompt", function(o) w.prompt = o return 900012 end)
  T.fakeVh("talk", function(o) w.talks[#w.talks + 1] = o return 900011 end)
  T.fakeVh("road_near", function(p) return {x = 22, y = 40, z = 5}, 90 end)
  T.fakeVh("ray", function(a) return {x = a.x, y = a.y, z = a.y < 10 and 17 or 5} end)      -- the building reaches ten metres towards the road
  T.fakeVh("better", {running = function() return false end, level = function() end})
  s.day = 10 T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return s.day end)
  T.emit("place_found", {["for"] = "city-services.office", list = {{name = "Vice City Hall", x = 22, y = 0, ground = 5}}})
  T.need("cfg").counter = true
end
local function called() T.till(3000, function() return w.prompt ~= nil and w.prompt.text == "Take a number" end) if w.prompt then w.prompt.on_use() end return T.till(30000, function() return #w.talks > 0 end) end
T.case("the counter of an office", function()
  counterWorld()
  T.ok("somebody comes to stand outside the open town hall", T.till(4000, function() return T.get("clerk", "=counter") ~= nil end) and w.spawned == 1, T.says("Counter"))
  T.ok("in front of the building itself, not beside the road", w.at[CLERK].y > 10 and w.at[CLERK].y < 14, w.at[CLERK].y)
  T.till(3000, function() return w.prompt ~= nil and w.prompt.text == "Take a number" end)
  T.set("SERVE", 800, "=counter")                                           -- long enough to see the number, whichever it is
  if w.prompt then w.prompt.on_use() end T.till(1200, function() return T.task("counter") ~= nil end)
  T.ok("you have a number", (T.task("counter") or ""):find("Your number is", 1, true) ~= nil, tostring(T.task("counter")))
  T.set("SERVE", 200, "=counter") T.get("queue", "=counter").nextAt = 0
  T.ok("and it is called", called(), T.says("Counter"))
  w.talks[1].on_answer("pass")
  T.ok("the day pass costs $7 here", vh.cash() == 993 and T.need("hasPass")(), vh.cash() .. " in the wallet")
  s.at = {x = 400, y = 0, z = 5}
  T.ok("you are gone: so is the clerk", T.till(4000, function() return T.get("clerk", "=counter") == nil end))
  counterWorld() s.clock = 20 * 60 T.wait(2200)
  T.ok("nobody after closing time", T.get("clerk", "=counter") == nil and w.spawned == 0)
end)
T.case("the town hall: an address, a pass, a permit, and what others need it for", function()
  counterWorld()
  local town = T.need("town")
  local all = T.get("all", "=townhall") local old = vh.json.encode(all) for k in pairs(all) do all[k] = nil end
  T.later(function() for k in pairs(all) do all[k] = nil end for k, v in pairs(vh.json.decode(old) or {}) do all[k] = v end vh.store.set("town", all) end)
  local cases = T.get("cases", "=townhall") T.later(function() for k in pairs(cases) do cases[k] = nil end end)
  T.emit("places", {from = "Homes", list = {{name = "Beach flat"}, {name = "For sale: Villa"}}})
  local function last() return w.talks[#w.talks] end
  local function has(text) for _, o in ipairs(last().options) do if o.text == text then return o end end end
  local function say(text) local o = has(text) if not o then return T.ok("you can say: " .. text, false, vh.json.encode(last().options)) end last().on_answer(o.id) T.wait(60) return o end
  if not T.ok("your number is called", called()) then return end
  T.emit("office_case", {from = "business", id = "reg:1", office = "town", title = "Register Corner shop", text = "It needs a licence.", acts = {{act = "register", text = "Register it", right = "$100"}, {act = "no", text = "Not possible", why = "Later"}}, due = T.need("S").day() + 1})
  T.emit("office_case", "rubbish") T.emit("office_case", {from = "x", id = 1, office = "town", title = "Nothing to do", acts = {}}) T.emit("office_case", {from = "x", id = 2, office = "police", title = "A ticket", acts = {{act = "a", text = "b"}}}) T.wait(60)
  local who = last().name T.ok("the clerk has a name and says good day", who ~= "Town hall" and last().text:find("What can I do for you", 1, true) ~= nil, who .. ": " .. last().text)
  say("It must be a long day for you") T.ok("a friendly word is heard, once", town.clerk({id = "hall"}).known == 1 and not has("It must be a long day for you"), last().text)
  T.ok("four matters: the most urgent first, the rest behind it", last().options[1].text == "Register Corner shop" and last().options[1].right == "until tomorrow" and has("Other matters").right == "3" and #last().options <= 9, vh.json.encode(last().options))
  say("Register Corner shop") T.ok("what it is about, what can be done, and why not", last().text:find("It needs a licence", 1, true) ~= nil and last().options[2].why == "Later" and has("Another time") ~= nil, last().text)
  T.mark() say("Register it") local k, go = T.sent("office_do") T.ok("the part decides, and hears that you were friendly", k == 1 and go.from == "business" and go.id == "reg:1" and go.act == "register" and go.clerk == who and go.kind == true, vh.json.encode(go or {}))
  T.emit("office_said", {from = "someone", id = "reg:1", text = "no"}) T.emit("office_said", {from = "business", id = "reg:1", text = "Registered.", ok = true}) T.wait(60) T.ok("its answer is what the clerk says", last().text == "Registered.", last().text)
  T.emit("office_case_drop", {from = "business", id = "reg:1"}) T.wait(60) say("There is something else") T.ok("done: it is gone", has("Register Corner shop") == nil)
  T.ok("a week pass is for residents", town.act("week", "buy") == "First register your address." and not town.hasPass())
  say("Register your address") T.ok("a home you own, not one for sale", has("Beach flat").right == "free" and has("For sale: Villa") == nil and has("A rented flat") ~= nil) say("Beach flat") T.wait(60)
  T.ok("you live there now, for nothing", last().text:find("Registered: Beach flat", 1, true) ~= nil and vh.cash() == 1000, last().text)
  T.mark() say("There is something else") say("Week pass for residents") say("I take it") T.wait(60) local _, e = T.sent("expense")
  T.ok("a week pass: $25, and it counts as a pass", vh.cash() == 975 and town.hasPass() and T.need("hasPass")() and e and e.sum == 25 and e.t == T.need("S").minute(), vh.cash())
  T.mark() say("There is something else") say("Permit for camping") say("I take it") T.wait(60) local _, p = T.sent("city_permit") T.ok("a camping permit: the rangers hear of it", vh.cash() == 945 and town.mayCamp() and p and p.kind == "camping" and p.till == T.need("S").day() + 3, vh.cash())
  T.mark() T.emit("docs_ask", {}) T.wait(60) local _, d = T.sent("docs") T.ok("three papers in your Documents", #d.list == 3 and d.list[1].id == "address" and d.list[1].sub == "Beach flat", #d.list)
  T.mark() T.emit("city_permit_ask", {}) T.wait(60) T.ok("and whoever asks later is told", T.sent("city_permit") == 1)
  T.emit("places", {from = "Homes", list = {{name = "Villa"}}}) T.wait(60) T.ok("moved: the old address counts no more", town.moved(town.my())) T.emit("places", {from = "Homes", list = {}}) T.wait(60) T.ok("Homes switched off: it does", not town.moved(town.my()))
  s.day = 20 T.ok("a week later both are over", not town.hasPass() and not town.mayCamp())
  T.mark() local n = #w.talks town.go({from = "gone", id = 1}, "x", town.clerk({id = "hall"}), function(text, ok) w.late = text w.ok = ok end) T.wait(1300) T.ok("a part that does not answer", w.late:find("cannot find that", 1, true) ~= nil and w.ok == false, tostring(w.late))
end)
T.case("the town hall by phone, an objection, and clerks who remember", function()
  begin()
  local town = T.need("town")
  local all = T.get("all", "=townhall") local old = vh.json.encode(all) for k in pairs(all) do all[k] = nil end
  T.later(function() for k in pairs(all) do all[k] = nil end for k, v in pairs(vh.json.decode(old) or {}) do all[k] = v end vh.store.set("town", all) end)
  T.fakeVh("better", {running = function() return false end, level = function() end})
  T.emit("places", {from = "Homes", list = {}}) T.wait(60) T.purse(1000)
  T.ok("no pass without an address", row("office:hall", "Week pass for residents").why == "First register your address") row("office:hall", "A rented flat").on() T.ok("an address by phone: $12", vh.cash() == 988 and row("office:hall", "Your address").right == "a rented flat", vh.cash())
  if vh.has("phone_call") then local field = row("office:hall", "Change your name") T.ok("a new name is written in the phone, with its price", field.kind == "input" and field.sub:find("$85", 1, true) ~= nil and field.max == 28, field.sub) end
  row("office:hall", "Week pass for residents").on() row("office:hall", "Permit for camping").on() T.ok("dearer than at the counter", vh.cash() == 988 - 32 - 45 and row("office:hall", "Permit for camping").why == "You have one", vh.cash())
  T.purse(10) town.my().week = nil T.ok("too little money: nothing is given", select(2, town.act("week", "buy")) == false and not town.hasPass() and vh.cash() == 10)
  T.purse(1000) T.set("economy", nil) T.need("H", "=report").charge("False report", 150) T.wait(60) T.ok("a bill of the city can be objected to", vh.cash() == 850 and row("office:hall", "Object to a bill").sub:find("$150", 1, true) ~= nil, vh.cash())
  local roll = math.random T.later(function() math.random = roll end)
  math.random = function() return 50 end local text, ok = town.act("object", "facts", true) math.random = roll
  T.ok("a friendly clerk finds for you: all of it back", ok and vh.cash() == 1000 and text:find("$150", 1, true) ~= nil and row("office:hall", "Object to a bill") == nil, text)
  T.need("H", "=report").charge("False report", 100) math.random = function() return 90 end text = town.act("object", "facts", true) math.random = roll T.ok("or not", vh.cash() == 900 and text:find("it stays as it is", 1, true) ~= nil, text)
  T.purse(10000, 0) T.need("H", "=report").charge("False report", 6000) math.random = function() return 50 end text = town.act("object", "facts", true) math.random = roll T.ok("a large bill: what is said is what you get", vh.cash() + vh.bank() == 10000 and text:find("$6000", 1, true) ~= nil, text .. " / " .. vh.cash() + vh.bank())
  -- what was not paid cannot come back
  T.purse(40, 0) T.need("H", "=report").charge("False report", 150) math.random = function() return 1 end text = town.act("object", "facts", true) math.random = roll
  T.ok("the wallet held $40 of a bill of $150: an objection gives $40 back, not $150", vh.cash() == 40 and text:find("$40", 1, true) ~= nil, text .. " / $" .. vh.cash())
  local no = town.my().no T.purse(0, 0) T.need("H", "=report").charge("False report", 150)
  T.ok("nothing was paid: nothing to object to", town.my().no == no and vh.cash() == 0, town.my().no - no)
  T.fakeVh("bank_take", function(sum) local wallet, bank = T.purse() T.purse(wallet, bank - sum) return true end)      -- a bank that books at once
  T.need("cfg").account = true T.later(function() T.need("cfg").account = false end)
  T.purse(40, 5000) T.need("H", "=report").charge("False report", 150) T.need("bills").tick(vh.ticks())
  T.ok("the account pays a bill the wallet does not hold, and then it can be objected to", vh.cash() == 40 and vh.bank() == 4850 and town.my().no == no + 1 and town.my().decisions[1].sum == 150, "$" .. vh.cash() .. " and $" .. vh.bank())
  do local bank, change = vh.bank(), T.need("change") T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.need("fareBack")({dollars = 12, change = change}) T.ok("a ticket, money back, with a full wallet: into the account", vh.bank() == bank + 12, vh.bank() - bank) T.fakeVh("cash_add", nil) end T.purse(900)
  T.need("H", "=report").charge("False report", 100) s.day = (s.day or 10) T.ok("nothing is decided twice", select(2, town.act("object", "facts")) == true and select(2, town.act("object", "facts")) == false)
  local c = town.clerk({id = "tax"}) T.ok("a stranger at first", c.known == 0 and town.numbers(c) == nil and town.greet(c):find("What can I do", 1, true) ~= nil)
  for i = 1, 3 do town.friendly(town.clerk({id = "tax"})) end c = town.clerk({id = "tax"}) T.ok("who knows you calls you sooner", c.known == 3 and town.numbers(c) == 1 and town.greet(c):find("it is you again", 1, true) ~= nil, town.greet(c))
  for i = 1, 6 do town.annoy(town.clerk({id = "tax"})) end c = town.clerk({id = "tax"}) T.ok("and who was left standing lets you wait", c.known == -3 and town.numbers(c) == 3)
  T.ok("somewhere without a tax office its matters are taken in the town hall", town.taxOffice() == false)
end)
-- One person at the town hall, all by itself: the days are counted here, the other parts are stand-ins.
local function errands()
  begin()
  local e, S, town = {day = 500, parts = {}, hour = 12}, T.need("S"), T.need("town")
  local all, meet = T.get("all", "=townhall"), T.get("st", "=meeting")
  local old, oldMeet = vh.json.encode(all), vh.json.encode(meet) for k in pairs(all) do all[k] = nil end for k in pairs(meet) do meet[k] = nil end
  local day, hour = S.day, S.hour S.day = function() return e.day end S.hour = function() return e.hour end
  T.later(function() S.day, S.hour = day, hour for k in pairs(all) do all[k] = nil end for k, v in pairs(vh.json.decode(old) or {}) do all[k] = v end vh.store.set("town", all)
    for k in pairs(meet) do meet[k] = nil end for k, v in pairs(vh.json.decode(oldMeet) or {}) do meet[k] = v end vh.store.set("meeting", meet) town.post.forget() T.emit("town_rule", {}) end)
  T.fakeVh("better", {running = function(id) return e.parts[id] == true end, level = function() end}) T.purse(5000, 5000) T.need("cfg").meeting = true T.wait(60)
  return e, town
end
local function mails() local n, v = T.sent("mail") return n, v end
T.case("a name, a stall and a letter: at the counter and by phone", function()
  local e, town = errands() e.parts.phone, e.parts.business = true, true local my, desk, post = town.my(), town.desk, town.post
  T.ok("no name without an address", select(2, desk.name("Kit Moreno")) == false) my.address = "a rented flat" T.mark()
  local text, ok = town.act("name", "some1") T.wait(60) local _, n = T.sent("name_set") T.ok("at the counter it counts at once: $60", ok and n and n.name == my.name and vh.cash() == 4940, text) T.ok("once in ten days", select(2, town.act("name", "some2")) == false)
  e.day = 511 text, ok = desk.name("  Ana   Fields ", true) T.ok("by phone from tomorrow, and dearer: $85", ok and my.newname == "Ana Fields" and vh.cash() == 4855, text) T.mark() e.day = 512 town.tell() T.wait(60) _, n = T.sent("name_set") T.ok("and then it does", my.name == "Ana Fields" and n and n.name == "Ana Fields")
  T.emit("register", {from = "court", entries = {}, open = 1, worst = 0}) T.wait(60) e.day = 530 T.ok("not while something is open", select(2, desk.name("Somebody Else")) == false) T.emit("register", {from = "court", entries = {}, open = 0, worst = 0}) T.wait(60)
  T.mark() text, ok = town.act("stall", "buy") T.wait(60) local _, p = T.sent("city_permit") T.ok("a permit for a stall, seven days", ok and p and p.kind == "stall" and p.till == 536 and vh.cash() == 4810, text) T.ok("not twice", select(2, town.act("stall", "buy")) == false) e.day = 537 T.ok("then it is over", not desk.stall(my))
  T.mark() T.emit("letter", {from = "home", id = "a", sender = "Landlord", subject = "The deposit", text = "We keep it.", due = 540, answers = {{id = "yes", text = "Fine"}, {id = "no", text = "I object"}}}) T.wait(60)
  local _, m = mails() T.ok("a letter comes with the mail, and a day in the planner", T.sent("letter_kept") == 1 and T.sent("letter_read") == 1 and m and #m.replies == 2 and T.sent("date_add") == 1, m and m.text)
  T.mark() T.emit("mail_reply", {from = "city-services", id = m.id, reply = "no"}) T.wait(60) local k, a = T.sent("letter_answer") T.ok("the answer goes back, once", k == 1 and a.from == "home" and a.id == "a" and a.answer == "no" and #post.open() == 0) T.emit("mail_reply", {from = "city-services", id = m.id, reply = "yes"}) T.wait(60) T.ok("not twice", T.sent("letter_answer") == 1)
  local function registered(id) T.emit("letter", {from = "home", id = id, sender = "Landlord", subject = "Notice", text = "You have to go.", registered = true}) T.wait(60) return post.waiting()[1] end
  T.mark() local l = registered("b") T.ok("registered: only a slip", l ~= nil and T.sent("letter_read") == 0 and l.back == 542) text, ok = town.act("post:" .. l.no, "fetch") T.wait(60) T.ok("fetched at the counter for nothing", ok and vh.cash() == 4810 and T.sent("letter_read") == 1, text)
  l = registered("c") text, ok = post.fetch(l.no, true) T.ok("read out on the phone: $9", ok and vh.cash() == 4801, text) T.ok("nothing left to fetch", select(2, post.fetch(l.no)) == false) l = registered("d") T.mark() e.day = 542 post.day() T.wait(60) T.ok("after five days it is put through the door", T.sent("letter_read") == 1 and #post.waiting() == 0)
  T.emit("letter", {from = "home", id = "e", subject = "Until tomorrow", text = "Say something.", due = 543, answers = {{id = "ok", text = "Yes"}}}) T.wait(60) T.mark() e.day = 544 post.day() T.wait(60) T.ok("too late: who wrote it hears that", T.sent("letter_late") == 1 and #post.open() == 0)
end)
T.case("a pardon, asked for at the court office", function()
  local e, town = errands() local asked = nil
  local entry = {id = "robbery:1", what = "a robbery", level = "conviction", grade = 3}
  local open_ = false vh.on("register_ask", function() if asked ~= "off" then vh.emit("register", {from = "court", entries = {entry}, worst = 3, open = 0}) end end) T.later(function() asked = "off" end)
  vh.on("doc_do", function(_, v) if v.from == "court" then if v.act == "back" then open_ = false elseif v.act:find("^entry:") then open_ = true elseif v.act == "way:pardon" and open_ then asked = "yes" end end end)
  vh.on("docs_ask", function() if asked ~= "off" then vh.emit("docs", {from = "court", list = {{id = "register", items = open_ and {{kind = "card", text = "a robbery", sub = "A conviction"}, {text = "Ask for a pardon", act = "way:pardon", right = "$300", why = asked and "It is asked for" or nil}} or {}}}}) end end)
  T.emit("register_ask", {}) T.wait(60) town.desk.look() T.wait(700) T.mark() town.tell() T.wait(60) local cases = T.get("cases", "=townhall") local found for _, c in pairs(cases) do if c.title == "Ask for a pardon" then found = c end end T.ok("the clerk knows the way out", found ~= nil and found.acts[1].right == "$300", found and found.text)
  local text, ok town.act("pardon", "pardon", nil, false, function(t, o) text, ok = t, o end) T.till(3000, function() return text ~= nil end) T.ok("and passes it on", ok == true and asked == "yes" and text:find("three days", 1, true) ~= nil, text)
end)
T.case("sixty days: meetings, letters, a holiday, two characters, saving and loading", function()
  local e, town = errands() e.parts.phone = true local meet, post = town.meeting, town.post local key, first = town.key, town.key() local who = "A" T.fakeVh("model_key", function() return who == "A" and 0xA1 or 0xB2 end)
  T.emit("city_day", {day = 500, holiday = "Founders' Day"}) T.wait(60) local office for _, o in ipairs(T.need("OFFICES")) do if o.id == "hall" then office = o end end
  local text, open = T.need("hours")(office) T.ok("closed on a holiday, and it says when it opens", not open and text:find("Founders' Day", 1, true) ~= nil and text:find("tomorrow", 1, true) ~= nil, text) T.emit("city_day", {day = 500}) T.wait(60)
  local calls, held, rules, days, topics, stray = 0, 0, 0, {}, {}, nil T.emit("town_rule_obey", {from = "home", ids = {"rents"}}) T.emit("town_rule_obey", {from = "business", ids = {"stalls"}})
  T.fakeVh("ticks", (function() local real = T.need("_ENV").vh.ticks local base = 60000 return function() return real() + base end end)())
  vh.on("town_meeting", function() held = held + 1 end) vh.on("date_add", function(_, v) if v.visit and v.id == "meeting" then days[v.day] = true end end)
  for d = 501, 560 do
    e.day, who = d, d % 2 == 0 and "A" or "B" e.hour = 12 meet.tick() post.tick() if d % 7 == 0 then T.emit("letter", {from = "home", id = "n" .. d, subject = "Letter " .. d, text = "Hello", due = d + 2, answers = {{id = "ok", text = "Yes"}}, registered = d % 14 == 0}) end
    T.wait(16) if d == 530 then vh.store.set("town", vh.json.decode(vh.json.encode(T.get("all", "=townhall")))) vh.store.set("meeting", vh.json.decode(vh.json.encode(T.get("st", "=meeting")))) meet.reload() town.reload() meet.tick() end
    e.hour = 21 meet.tick() T.wait(16) if meet.rule("fares") or meet.rule("rents") or meet.rule("stalls") then rules = rules + 1 end
    local topic = T.get("st", "=meeting").topic if topic then topics[topic] = (topics[topic] or 0) + 1 end
    for _, id in ipairs({"quiet", "cars", "patrols", "tax"}) do if meet.rule(id) then stray = id end end
  end
  local n = 0 for _ in pairs(days) do n = n + 1 end T.value("meetings in sixty days", held .. ", a rule on " .. rules .. " days") T.ok("one meeting every ten to twelve days", held >= 5 and held <= 6 and n >= held, held) do
    local names, others = {}, 0 for id in pairs(topics) do names[#names + 1] = id if id ~= "fares" and id ~= "rents" and id ~= "stalls" then others = others + 1 end end table.sort(names)
    T.ok("only what a part obeys is voted on: fares, rents, stalls, and never the four nobody obeys", #names >= 2 and others == 0 and stray == nil, table.concat(names, " ") .. (stray and ", but a rule held: " .. stray or ""))
  end
  who = "A" local a = #post.list() who = "B" T.ok("each has letters of their own, and none is left open for ever", a > 0 and #post.list() > 0 and #post.open() + #post.waiting() <= 2, a .. " and " .. #post.list())
end)
T.case("what the town hall gave is still there after the game was loaded", function()
  local e, town = errands() local store = T.need("vh", "=townhall").store town.act("address", "flat") town.act("week", "buy") town.act("camp", "buy") local cash = vh.cash()
  T.set("all", store.get("town"), "=townhall")                       -- as after a start: the table of the store itself, not a copy
  town.reload() T.ok("the address, the week pass and the permit", town.hasPass() and town.mayCamp() and town.my().address == "a rented flat", vh.json.encode(town.my())) T.ok("and nothing is paid again", vh.cash() == cash, vh.cash())
  store.set("town", {}) town.reload() T.ok("from an earlier save they are gone", not town.my().address and not town.mayCamp(), vh.json.encode(town.my()))
end)
T.case("the town meeting: a speech that turns the vote, and in writing", function()
  local e, town = errands() local meet = town.meeting local st = T.get("st", "=meeting") e.hour = 18 T.set("obey", {fares = {["city-services"] = 1e18}}, "=meeting")
  T.set("M", meet, "=meeting") local at = meet.at meet.at = function() return HALL, 5 end T.later(function() meet.at = at end) local said T.fakeVh("talk", function(o) said = o return 900011 end)
  local function set(seats) st = T.get("st", "=meeting") st.topic, st.seats, st.day, st.side, st.vote = "fares", seats, e.day, nil, nil end
  local function say(id) local o = said said = nil o.on_answer(id) T.wait(350) end
  set({-1, -1, -1, 1, -1}) T.mark() meet.go() say("yes") say("facts") T.wait(60) local _, r = T.sent("town_rule") T.ok("the numbers turn two of them", r and r.id == "fares" and r.till == e.day + 10 and meet.rule("fares"), vh.json.encode({r or {}, st.rule or {}, st.last or {}, e.day}))
  set({-2, 0, 0, 1, -2}) meet.go() say("yes") say("loud") T.ok("not enough: five days, perhaps", said ~= nil and said.options[1].id == "half", said and said.text) say("half") T.wait(60)
  do local now = T.get("st", "=meeting") T.ok("you take the five days: the two who were undecided come over, and the rule holds for five days, not ten", now.last ~= nil and now.last.yes == true and now.last.votes == 3 and now.rule ~= nil and now.rule.id == "fares" and now.rule.till == e.day + 5, vh.json.encode({now.rule or {}, now.last or {}, e.day})) end
  set({0, -1, -2, 1, 1}) st.vote = "yes" meet.result() T.wait(60) T.ok("a vote in writing moves the nearest", T.get("st", "=meeting").last.yes == true, T.get("st", "=meeting").last.votes) set({1, 1, -1, -1, 0}) meet.result() T.wait(60) T.ok("without you they decide alone", T.get("st", "=meeting").last.yes == false and not meet.rule("fares"))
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
  -- Your real figure stays where it stands: on 2026-12-27 being set down beside this made-up bus put it into the sea, and every test after it ran there.
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function() end)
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
  local put
  w.at[CAR] = {x = 500, y = 500, z = 5}
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(_, p) put = p end)
  local aisle, down = T.need("aisle", "=bus"), T.need("setDown", "=bus") local me = vh.native("PLAYER::PLAYER_PED_ID") local at = s.at
  T.later(function() s.at = at end)
  s.at = {x = 500.4, y = 498.0, z = 5.8} T.ok("in the aisle is not out", aisle(me, CAR) == true)
  s.at = {x = 503.0, y = 498.0, z = 5.0} T.ok("beside the bus is", aisle(me, CAR) == false) s.at = {x = 500.9, y = 507.5, z = 6.4} T.ok("thrown out in front of it is not", aisle(me, CAR) == true)
  down(me, CAR) T.ok("set down on the side of the kerb", put and math.abs(put.x - 500) > 1.4, put and put.x)
end)
T.case("the part ends while you travel", function()
  for _, w in ipairs({{"load", 3, 996}, {"off", 10, 1000}}) do
    begin() row("rail", "South Station").on() local t = T.till(3000, function() return T.get("trip") end) and T.get("trip")
    s.at = {x = 3, y = 0, z = 5} T.need("ended")(w[1])
    T.ok(w[1] .. (w[1] == "load" and ": you stay where the save has you, and the fare is not paid back into it" or ": back where it began, with the fare"), t and T.get("trip") == nil and s.at.x == (w[1] == "load" and 3 or t.back.x) and vh.cash() == w[3] and s.dark == 0, s.at.x .. ", $" .. vh.cash())
  end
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

-- ---------------------------------------------------------------- only in the game: up from the seat of a real bus, are you out of it?
T.case("out of a real bus", function()
  if T.rehearsal then return T.skip("out of a real bus", "only in the game") end
  local N, me = vh.native, vh.native("PLAYER::PLAYER_PED_ID")
  local key = vh.find_model("bus2")
  if not key then return T.skip("out of a real bus", "the game has no bus2") end
  local car = vh.spawn_vehicle(key, N("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me, {x = 0.0, y = 9.0, z = 0.5}), 0.0)
  if not car then return T.skip("out of a real bus", "no bus could be placed here") end
  T.later(function() if N("PED::GET_VEHICLE_PED_IS_USING", me, false) then N("PED::_WARP_PED_OUT_OF_VEHICLE", me) end vh.delete(car) end)
  T.wait(1500)
  for _, seat in ipairs({1, 0, 2, 3}) do if not N("PED::GET_VEHICLE_PED_IS_USING", me, false) then N("PED::SET_PED_INTO_VEHICLE", me, car, seat) T.wait(1500) end end
  if not N("PED::GET_VEHICLE_PED_IS_USING", me, false) then return T.skip("out of a real bus", "you did not get a seat") end
  T.shot("bus-seat")
  local function where() local o = N("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", car, N("ENTITY::GET_ENTITY_COORDS", me, true)) return string.format("%.1f to the side, %.1f along, %.1f up", o.x, o.y, o.z) end
  N("TASK::TASK_LEAVE_ANY_VEHICLE", me, 0, 0)
  T.till(8000, function() return not N("PED::GET_VEHICLE_PED_IS_USING", me, false) end) T.wait(3000)
  local aisle, down = T.need("aisle", "=bus"), T.need("setDown", "=bus")
  T.value("three seconds after getting up", where() .. (aisle(me, car) and ", still in the bus" or ", outside"))
  T.shot("bus-left")
  if aisle(me, car) then down(me, car) T.wait(1500) end
  T.game("then you stand beside the bus", not aisle(me, car), where())
  T.shot("bus-beside")
end)

-- ---------------------------------------------------------------- only in the game: is it the model? The same place, the same driver, 10 s each
-- 2026-12-28: the tow truck 0 m, the pickup 65 m, the ambulance 68 m. All three were driveable with a whole engine; only the tow truck kept its
-- handbrake on and slept. So a fourth drive releases it before the order. Red is only the vehicle that the service sends.
T.case("a real drive: which vehicle rolls", function()
  local TITLE = "a real drive: which vehicle rolls"
  if T.rehearsal then return T.skip(TITLE, "only in the game") end
  local N, me = vh.native, vh.native("PLAYER::PLAYER_PED_ID")
  local wheels, start, drive = T.need("wheels", "=crew"), T.need("start", "=crew"), T.need("drive", "=crew")
  local home = N("ENTITY::GET_ENTITY_COORDS", me, true)
  local at, way = start({goal = function() return home end}, 50, 100)
  if not at then return T.skip(TITLE, "no road near you") end
  local made = {}
  T.later(function() for _, e in ipairs(made) do if N("ENTITY::DOES_ENTITY_EXIST", e) then vh.delete(e) end end end)
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function run(model, look, person, name, first)
    name = name or model
    local key, who = vh.find_model(model), vh.find_model(person)
    local car = key and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, way)
    if not car or car == 0 then T.value("drove: " .. name, "it could not be made") return nil end
    made[#made + 1] = car
    N("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
    if look then pcall(N, "_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", car, look) end
    T.wait(150)
    local p = who and vh.spawn_ped(who, {x = at.x + 2, y = at.y + 2, z = at.z + 0.6}, way)
    if not p or p == 0 then T.value("drove: " .. name, "no driver could be made") vh.delete(car) return nil end
    made[#made + 1] = p
    N("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", p, true, true)
    N("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
    N("PED::SET_PED_INTO_VEHICLE", p, car, -1)
    wheels.down(car, at, way)
    if first then first(car) T.wait(150) end
    T.value("before the order: " .. name, wheels.ready(car, p))
    local from, far, top = N("ENTITY::GET_ENTITY_COORDS", car, true), 0, 0
    local told = drive({goal = function() return home end, driver = p, car = car, speed = 15.0})
    T.till(10000, function()
      far = math.max(far, flat(N("ENTITY::GET_ENTITY_COORDS", car, true), from))
      top = math.max(top, N("ENTITY::GET_ENTITY_SPEED", car) or 0)
      return false
    end)
    T.value("drove: " .. name, string.format("%.1f m in 10 s, at most %.1f m/s, driver %s%s; %s; %s", far, top, person, told and "" or ", no road to drive to", wheels.ready(car, p), wheels.state(car, p)))
    vh.delete(p) vh.delete(car) T.wait(1000)
    return far
  end
  local TOW = "s_m_x_aa_towtruckdriver_00"
  local truck, pickup, amb = run("towtruck", nil, TOW), run("bison3800", nil, TOW), run("ambulance", 0x7F996E99, TOW)
  -- Nothing rolled: is it that driver, or the place?
  if (truck or 0) < 3 and (pickup or 0) < 3 and (amb or 0) < 3 then run("ambulance", 0x7F996E99, "s_m_x_aa_emt_00") end
  local freed = run("towtruck", nil, TOW, "towtruck, engine whole and on, handbrake off", function(car)
    N("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", car, 1.0)          -- 1 is whole in this game, not 1000
    N("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
    N("VEHICLE::SET_VEHICLE_HANDBRAKE", car, false)
  end)
  local function m(v) return v and string.format("%.0f m", v) or "not made" end
  T.value("does a tow truck roll", string.format("as it is made %s, with the handbrake off first %s", m(truck), m(freed)))
  if not pickup then return T.skip(TITLE, "the pickup could not be made") end
  T.game("the service's vehicle drives (bison3800)", pickup > 3, string.format("pickup %s, tow truck %s, with the handbrake off first %s, ambulance %s; %.0f m from you", m(pickup), m(truck), m(freed), m(amb), flat(at, home)))
end)

-- ---------------------------------------------------------------- hurt at your arrest: first aid first (wounded.lua)
local h                                          -- the pretended world: SAW and two more are officers of the street, whoever is sent somewhere is there at once
local C2, C3 = 900111, 900112
local ME = vh.native("PLAYER::PLAYER_PED_ID")   -- the other files of the mod ask about you, too: they get somebody the game knows
local function hurtWorld(more)
  local W = T.get("H", "=ownarrest").wounded
  W.stop("the next case", true)
  h = {hp = 60, stars = 0, near = {SAW, C2, C3}, at = {[ME] = {x = 0, y = 0, z = 5}, [SAW] = {x = 6, y = 0, z = 5}, [C2] = {x = 12, y = 3, z = 5}, [C3] = {x = 9, y = -8, z = 5}}, pose = {}, claimed = {}, blocked = {}, kept = {}, sent = {}, part = {hospital = true, injuries = true}, mission = false}
  for k, v in pairs(more or {}) do h[k] = v end
  local mine = {
    ["PLAYER::PLAYER_PED_ID"] = function() if h.other then return nil end return ME end, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return h.stars end,
    ["ENTITY::GET_ENTITY_HEALTH"] = function(e) return e == ME and h.hp or 200 end, ["ENTITY::GET_ENTITY_MAX_HEALTH"] = function() return 200 end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) return h.at[e] end, ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return h.at[e] ~= nil end,
    ["ENTITY::IS_ENTITY_DEAD"] = function(e) return h.dead == e or e == ME and h.hp <= 0 end, ["ENTITY::IS_ENTITY_A_MISSION_ENTITY"] = function(e) return h.theirs == e end,
    ["PED::GET_PED_RELATIONSHIP_GROUP_HASH"] = function(e) return e == h.civil and 1 or vh.joaat("COP") end, ["PED::GET_VEHICLE_PED_IS_USING"] = function() return nil end,
    ["PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS"] = function(e, on) h.blocked[e] = on or nil end,
    ["PED::IS_PED_USING_SCENARIO_HASH"] = function(e, k) return h.pose[e] == k end, ["PED::IS_PED_USING_ANY_SCENARIO"] = function(e) return h.pose[e] ~= nil end,
    ["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] = function(e, k) if not h.stiff then h.pose[e] = k end end, ["TASK::CLEAR_PED_TASKS"] = function(e) h.pose[e] = nil if e == 900113 then h.calmed = e end end, ["TASK::CLEAR_PED_TASKS_IMMEDIATELY"] = function(e) h.pose[e] = nil end,
    ["TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS"] = function(e, to) if h.lazy ~= e then h.at[e] = {x = to.x, y = to.y, z = to.z} end end, ["ENTITY::SET_ENTITY_HEADING"] = function() end,
    ["CAM::IS_SCREEN_FADED_OUT"] = function() return h.dark == true end, ["PAD::DISABLE_CONTROL_ACTION"] = function() h.held = (h.held or 0) + 1 end, ["PED::DROP_AMBIENT_PROP"] = function() end,
    ["PLAYER::CLEAR_PLAYER_WANTED_LEVEL"] = function() h.stars = 0 end, ["PED::IS_PED_IN_COMBAT"] = function(e) return e == 900113 end,
    ["PLAYER::SET_POLICE_IGNORE_PLAYER"] = function(_, on) h.unseen = on end,
    ["PED::GET_PED_BONE_COORDS"] = function(e, bone) if not h.tall then return nil end return {x = 0, y = 0, z = bone == vh.joaat("skel_head") and (h.pose[e] == vh.joaat("kneel_inspect_ground") and not h.tall[e] and .8 or 1.55) or 0} end}
  for _, part in ipairs({"=wounded", "=stage"}) do
    local from = part
    local real = T.need("n", from)
    T.set("n", function(name, ...) local f = mine[name] if f then return f(...) end if math.type((...)) == "integer" and (...) > 900000 then return nil end return real(name, ...) end, from)
    T.later(function() T.set("n", real, from) end)
  end
  T.fakeVh("nearby_people", function(far, most) return (far == 40 or far == 60) and most == 48 and h.near or {} end) T.fakeVh("mission", function() return h.mission end) T.fakeVh("story_person", function() return false end)
  T.fakeVh("prompt", function(o) h.prompt = o return 900008 end) T.fakeVh("note_close", function() h.prompt = nil return true end) T.fakeVh("key_down", function() return h.shift == true end)
  T.fakeVh("better", {running = function(id) return h.part[id] == true end, level = function() end}) T.fakeVh("model_key", function() return 7 end) T.fakeVh("model_name", function() return "x" end)
  T.fakeVh("adopt", function(p) h.kept[p] = true return true end) T.fakeVh("release", function(p) h.kept[p] = nil return true end) T.fakeVh("row_state", function() return true, h.row == true end)
  T.set("lastAt", -9e9, "=wounded")
  T.emit("wounds", {count = 1, bleed = h.bleed or 1.0, kind = "shot", name = "Gunshot wound, left thigh", heavy = false})
  T.later(function() W.stop("the test is over", true) T.set("lastAt", -9e9, "=wounded") T.emit("wounds", {count = 0, bleed = 0}) end)
  T.wait(60) T.mark()
  h.W = W return h
end
local function lay(more) local x = hurtWorld(more) x.ok, x.why = x.W.begin(ME, {from = "police-supremacy", level = 2, waits = true}, SAW) local r = T.get("w", "=wounded") if r then r.since = r.since - 3000 end return x end      -- three seconds later already: the call for the ambulance is due
local function freed(what, how)                       -- whatever the end was: nobody is held, no key, no line, no first aid
  T.wait(100)
  local left = {}
  if h.W.on() then left[1] = "it runs" end
  for _, p in ipairs({SAW, C2, C3}) do if h.at[p] and p ~= h.dead and h.blocked[p] then left[#left + 1] = "held " .. p end if h.at[p] and h.pose[p] and p ~= h.dead then left[#left + 1] = "posed " .. p end end
  for p in pairs(h.kept) do if h.at[p] then left[#left + 1] = "still ours " .. p end end if h.unseen ~= false and not how then left[#left + 1] = "unseen by the police" end
  if h.prompt then left[#left + 1] = "the key" end if T.task("first_aid") then left[#left + 1] = "the line" end
  local k, v = T.sent("first_aid") if k > 0 and v.on ~= false then left[#left + 1] = "first aid goes on" end
  local _, a = T.sent("apart") if not a or a.on ~= false then left[#left + 1] = "apart" end
  T.ok(what, #left == 0, table.concat(left, ", "))
end
local KNEEL, GUARD, LIE = vh.joaat("kneel_inspect_ground"), vh.joaat("stand_guard_unarmed"), vh.joaat("lying_ground_onback")
T.case("your own arrest, hurt: laid down, two kneel, one keeps watch, and the hospital takes over", function()
  local x = lay() T.ok("it takes over", x.ok == true, tostring(x.why))
  T.till(6000, function() return T.sent("first_aid") > 0 end) T.wait(900)
  T.ok("you lie on your back and cannot walk about", x.pose[ME] == LIE and (x.held or 0) > 0)
  local kneel, guard = 0, 0 for _, p in ipairs({SAW, C2, C3}) do if x.pose[p] == KNEEL then kneel = kneel + 1 elseif x.pose[p] == GUARD then guard = guard + 1 end end
  T.ok("two kneel, one stands", kneel == 2 and guard == 1 and x.pose[SAW] == KNEEL, kneel .. " and " .. guard)
  local _, f = T.sent("first_aid") T.ok("Injuries hears of it", f.who == "player" and f.skill == "officer" and f.people == 3)
  T.ok("Police Supremacy waits", select(2, T.sent("apart")).on == true)
  T.till(4000, function() return T.sent("hospital_ask") > 0 end) local k, a = T.sent("hospital_ask")
  T.ok("the ambulance is asked for once, for somebody who lies", k == 1 and a.lying == true and a.who == "player" and a.hurt >= 60, k)
  T.emit("hospital_state", {id = a.id, state = "coming", who = "player"}) T.emit("first_aid_state", {who = "player", state = "held", chance = .8}) T.wait(700)
  T.ok("the line says it", (T.task("first_aid") or ""):find("hold the bleeding", 1, true) and T.task("first_aid"):find("on its way", 1, true), tostring(T.task("first_aid")))
  T.emit("hospital_state", {id = a.id, state = "loading", who = "player"}) T.wait(700)
  T.ok("the medics kneel now, the officers make room", x.W.on() and not x.blocked[SAW] and x.pose[SAW] == nil and x.pose[C2] == nil and select(2, T.sent("first_aid")).skill == "medic")
  T.emit("hospital_state", {id = a.id, state = "lifting", who = "player"}) freed("lifted in: all is given back")
  T.ok("and the ambulance is not sent away", T.sent("hospital_stop") == 0 and T.sent("officer_aid") == 0)
end)
T.case("your own arrest, hurt: over before the second officer is sent for", function()
  local x = lay() local r, second = T.get("w", "=wounded"), T.need("second", "=wounded")
  T.keep(T.need("S", "=wounded")).room = function() return 3 end r.people = {} second() x.W.stop("you got up", true)
  local ok = pcall(T.wait, 200) T.ok("nobody comes, and nothing breaks off", ok and r.sent == true and not x.W.on() and T.get("w", "=wounded") == nil, tostring(ok))
end)
T.case("your own arrest, hurt: through the arrest itself, and only when you are hurt", function()
  arrestWorld() hurtWorld() w.other = ME local real = T.need("whyNot", "=ownarrest") T.set("whyNot", function() end, "=ownarrest") T.later(function() T.set("whyNot", real, "=ownarrest") end)
  T.fakeVh("emit", function(name, v) if name == "own_arrest_state" then w.told[#w.told + 1] = v end return vh.emit(name, v) end)
  T.emit("own_arrest", {from = "police-supremacy", level = 2, fine = 250, officer = tostring(SAW), waits = true}) T.till(1500, function() return w.told[#w.told] ~= nil end)
  local v = w.told[#w.told] T.ok("the arrest ends at once, hurt", v and v.state == "over" and v.hurt == true and v.how == "off" and own() == nil and h.W.on(), v and tostring(v.state))
  h.W.stop("done", true)
  local W = h.W local function no(v) return W.whyNot(ME, v) end local ask = {from = "police-supremacy", waits = true}
  T.ok("not twice within ten minutes: then the cuffs", no(ask) ~= nil, tostring(no(ask))) T.set("lastAt", -9e9, "=wounded")
  T.ok("Traffic stop knows no hospital", no({from = "traffic-stop"}) ~= nil) T.ok("nor when nobody waits there", no({from = "police-supremacy", waits = false}) ~= nil) T.ok("nor from the hospital's hall", no({from = "police-supremacy", cuffed = true}) ~= nil)
  T.emit("wounds", {count = 1, bleed = 0.3, kind = "graze"}) T.wait(50) h.hp = 180 T.ok("a graze", no(ask) == "not badly hurt", tostring(no(ask))) h.hp = 80 T.ok("under half your health it is one", no(ask) == nil)
  T.keep(T.need("cfg")).wounded = false T.ok("switched off", no(ask) == "switched off", tostring(no(ask)))
end)
T.case("your own arrest, hurt: no ambulance comes, or it does not get through", function()
  local x = lay({part = {}}) T.set("ALONE", 10000, "=wounded") T.later(function() T.set("ALONE", 60000, "=wounded") end)
  T.till(15000, function() local k, v = T.sent("service_ask") if k > 0 and v.id ~= x.id then x.id = v.id T.emit("service_state", {id = v.id, state = "none", text = "nobody can come"}) end return not x.W.on() end)
  T.ok("the officers dress it and take you along", not x.W.on() and T.sent("officer_aid") == 1 and T.sent("service_ask") >= 2, T.sent("service_ask") .. " asked") freed("nothing stays")
  x = lay() T.set("COMES", 3000, "=wounded") T.later(function() T.set("COMES", 130000, "=wounded") end)
  T.till(6000, function() return T.sent("hospital_ask") > 0 end) local _, a = T.sent("hospital_ask") T.emit("hospital_state", {id = a.id, state = "coming", who = "player"})
  T.till(9000, function() return not x.W.on() end) T.ok("it said it comes and never did: called off, dressed", T.sent("hospital_stop") == 1 and T.sent("officer_aid") == 1) freed("nothing stays here either")
end)
T.case("your own arrest, hurt: every way out gives everything back", function()
  local function run(more) local x = lay(more) T.till(6000, function() return T.sent("first_aid") > 0 and T.sent("hospital_ask") > 0 end) return x end
  local x = run() x.dead = SAW T.wait(1000) T.ok("an officer dies: the others go on, and somebody still kneels", x.W.on() and (x.pose[C2] == KNEEL or x.pose[C3] == KNEEL))
  x.near = {} for _, p in ipairs({C2, C3}) do x.at[p] = nil end T.wait(600) T.get("w", "=wounded").alone = vh.ticks() - 9500 T.till(3000, function() return not x.W.on() end) T.ok("nobody is left: it ends, the ambulance turns back", not x.W.on() and T.sent("hospital_stop") == 1) freed("all given back, nobody there")
  x = run() x.mission = true T.wait(700) freed("a mission begins")
  x = run() x.other = true T.wait(700) freed("somebody else is played")
  x = run() x.at[900113] = {x = 15, y = 0, z = 5} x.near[#x.near + 1] = 900113 x.stars = 2 T.wait(1200) T.wait(3000) T.ok("stars that come back: taken away, and it goes on", x.W.on() and x.stars == 0 and x.calmed == 900113) x.stars = 4 T.wait(4300) freed("four stars: it is over")
  x = run() x.shift = true T.wait(1700) x.shift = false freed("you hold Shift and get up") T.ok("you stand again", x.pose[ME] == nil)
  x = run() T.need("stopAll")("the game was loaded", false, true) T.ok("a load: nobody is touched, nothing runs", not x.W.on() and T.task("first_aid") == nil and T.sent("hospital_stop") == 0)
  x = run() x.hp = 0 T.wait(700) freed("you die")
  x = run() local _, a = T.sent("hospital_ask") T.emit("hospital_state", {id = a.id, state = "coming", who = "player"}) T.emit("bleeding_out", {down = true, guard = true, floor = 20}) T.wait(60)
  local k, o = T.sent("aid_handover") T.ok("you go down: the ambulance is handed over, not called off", k == 1 and o.id == a.id and o.way == "hospital" and T.sent("hospital_stop") == 0) freed("and the officers with it", "Bleeding out hides you from here") T.ok("the police still leave you alone", x.unseen == true)
  x = run() T.ok("the key", x.prompt ~= nil and x.prompt.text == "Be at a clinic at once") x.prompt.on_use() T.wait(50) T.ok("skipped: a clinic takes you", T.sent("clinic_take") == 1) freed("skipped, nothing stays")
end)
T.case("your own arrest, hurt: the officers of the street are held, and who does not kneel keeps watch", function()
  T.set("KNEELS", 700, "=wounded") T.later(function() T.set("KNEELS", 5500, "=wounded") end)
  local function kneeling(x) return T.till(12000, function() for _, p in ipairs({SAW, C2, C3}) do if x.pose[p] == KNEEL and not x.tall[p] then return true end end end) == true end
  local x = lay({tall = {}}) T.ok("held, and the police leave you alone", x.kept[SAW] and x.kept[C2] and x.kept[C3] and x.unseen == true) T.ok("they kneel", kneeling(x)) T.wait(1800) T.ok("nobody is asked again", T.get("w", "=wounded").people[1].asks == 1)
  x.W.stop("done") freed("given back")
  x = lay({tall = {[SAW] = true}, near = {SAW, C2}}) local people = T.get("w", "=wounded").people
  T.ok("one stands although the game says they kneel: the other one takes over", T.till(12000, function() return people[1].stands and people[1].role == "watch" and people[2].role == "treat" and x.pose[C2] == KNEEL end) == true, people[1].role .. ", " .. tostring(people[1].asks))
  T.till(4000, function() return x.pose[SAW] == GUARD end) T.ok("and they keep watch", x.pose[SAW] == GUARD and T.get("w", "=wounded").hands == true) x.W.stop("done") freed("given back as well")
  x = lay({row = true}) x.W.stop("done") T.ok("your own switch of the menu stays on", x.unseen == true)
end)
T.case("your own arrest, hurt: the postures and the people the game refuses", function()
  local x = lay({stiff = true}) T.wait(3000) T.ok("no posture starts: it goes on", x.W.on()) x.W.stop("done", true)
  x = lay({near = {}}) T.ok("only the one who has hold of you: they kneel", x.ok and T.till(6000, function() return x.pose[SAW] == KNEEL end)) x.W.stop("done", true)
  x = hurtWorld({near = {C2}, theirs = C2}) local S = T.need("S") local room = S.room S.room = function() return 0 end T.later(function() S.room = room end)
  T.ok("nobody of the street and no room for one of ours: no scene, the cuffs as ever", x.W.begin(ME, {from = "police-supremacy", waits = true}, nil) == false and not x.W.on())
end)

-- ---------------------------------------------------------------- one real vehicle, only in the game: a tow truck comes, somebody gets out and kneels
T.case("a real tow truck", function()
  local cfg = T.need("cfg") cfg.crews, cfg.fire, cfg.counter, cfg.report, cfg.ask = true, false, false, false, false
  T.later(function() T.need("service").stop() for k in pairs(cfg) do cfg[k] = nil end end)
  local me = vh.native("PLAYER::PLAYER_PED_ID")
  local seen, why = {}, nil
  local at = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me, {x = 0.0, y = 5.0, z = 0.0})
  T.need("service").send({id = "real", from = "the test", kind = "tow", at = at}, function(state, text) seen[#seen + 1] = state why = text end)
  -- 120 s on the road are its own, and then the way on foot: 60 s were too few on 2026-12-27, where the road was 146 m away
  T.till(170000, function() return seen[#seen] ~= "coming" and seen[#seen] ~= "near" and seen[#seen] ~= "here" end)
  T.value("a tow truck: its steps", table.concat(seen, " ") .. (why and ", " .. why or ""))
  if seen[#seen] ~= "working" then return T.skip("a real tow truck", why or "it did not get here in 170 s: " .. table.concat(seen, " ")) end
  T.wait(3000) T.shot("tow-truck")
  T.look("a tow truck and somebody beside you", "in the picture")
  T.need("service").done("real")
  T.game("they drive off", T.till(25000, function() return seen[#seen] == "gone" end), table.concat(seen, " "))
end)

-- Large rooms that the game has furnished itself: candidates for a town hall, a court and offices instead of the small backdrops (the user, 2026-12-30:
-- larger rooms). Read from the map, nobody stood in them yet. Does the floor hold, is it lit, does it stay calm, who is there, is a door open? The pictures decide.
local LARGE = {
  ["the courthouse and the lawyers"] = {
    {"court-hall", {-695.4, 793.0, 3.4, -2.43}, {-695.8, 787.0, 3.4, -0.44}, {-691.7, 786.5, 3.4, 0.77}},
    {"court-wait", {-710.5, 785.9, 3.4, 0.00}, {-704.5, 786.1, 3.4, 0.00}},
    {"court-stairs", {-678.3, 765.6, 2.3, 0.00}, {-703.2, 763.6, 2.3, 0.00}},
    {"court-up", {-707.8, 786.3, 6.9, 0.00}, {-703.8, 785.2, 6.9, 0.00}},
    {"law-lucretia", {-546.9, 205.3, 1.6, 0.67}, {-548.4, 194.1, 1.6, 0.76}},
    {"law-hs", {-1479.8, 888.9, 2.7, -1.80}, {-1479.4, 884.8, 2.7, -0.97}},
    {"city-hall", {-948.2, -2180.5, 0.6, 1.99}, {-949.9, -2184.4, 0.6, 1.14}},
    {"airport-office", {-1852.2, -985.3, 7.5, -0.86}, {-1853.3, -990.4, 7.5, 2.36}},
  },
  ["the offices"] = {
    {"office-harrelson", {-885.8, 309.6, 2.0, -2.86}, {-880.7, 307.3, 2.0, 1.80}},
    {"office-limit", {-882.5, -134.3, 2.1, 1.73}, {-889.0, -134.7, 2.1, -1.56}},
    {"office-urban", {1502.0, 1344.4, 2.8, 2.17}, {1501.4, 1340.3, 2.8, 0.33}},
    {"office-cospace", {-760.0, -173.0, 2.0, 1.15}, {-749.4, -157.3, 2.0, 0.71}},
    {"office-quay", {-481.2, -145.6, 1.9, -0.71}, {-478.9, -168.0, 1.9, -2.33}},
    {"office-524", {1534.7, 1763.5, 11.8, -1.02}, {1539.4, 1749.8, 11.8, 0.17}},
    {"office-hamlet", {-2682.5, -3484.9, 7.0, -0.65}, {-2672.2, -3480.0, 7.0, 1.54}},
    {"office-hogstars", {-2777.6, 4058.0, 22.7, 2.30}, {-2782.8, 4056.8, 22.7, -2.12}},
  },
}
local function largeRooms(title)
  local source = vh.read_file("parts/city-services/inside.lua") T.ok("large rooms: the helper is there", source ~= nil)
  if T.rehearsal then
    for _, r in ipairs(LARGE[title]) do T.ok(r[1] .. ": two places to stand", #r >= 3 and #r[2] == 4 and #r[3] == 4) end
    return T.skip("large rooms: " .. title, "only in the game")
  end
  local n = vh.native
  local me = n("PLAYER::PLAYER_PED_ID")
  if n("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("large rooms: " .. title, "you are not on foot") end
  local back, turn = n("ENTITY::GET_ENTITY_COORDS", me, true), n("ENTITY::GET_ENTITY_HEADING", me)
  local I = load(source, "=inside")()(vh, {n = n, log = function(t) T.log("large room", t) end})
  local function on(ms) T.wait(ms) return true end
  -- Held until a floor is really under the place (on 2026-12-30 three were not there yet: through the ground, and a black picture).
  local function floor(p)
    local from = vh.ticks()
    repeat
      local r = vh.ray({x = p.x, y = p.y, z = p.z + 1.0}, {x = p.x, y = p.y, z = p.z - 1.5}, {what = "world"})
      if r then return vh.ticks() - from end
      T.wait(250)
    until vh.ticks() - from > 12000
  end
  T.later(function() I.leave(me, {x = back.x, y = back.y, z = back.z - 1.0, h = turn}, function(ms) vh.wait(ms) return true end) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end)
  for _, r in ipairs(LARGE[title]) do
    local held, stars, room, why = 0, 0, nil, nil
    for i = 2, #r do
      local p = {x = r[i][1], y = r[i][2], z = r[i][3], h = r[i][4]}
      n("ENTITY::FREEZE_ENTITY_POSITION", me, true) I.put(me, p, p.h) I.ground(me, on, 5000)
      room, why = I.load(p, on)
      local took = floor(p)
      I.put(me, p, p.h) I.face(me, p.h) T.wait(4500)                -- the fine pictures of walls and things come after the floor
      if took then n("ENTITY::FREEZE_ENTITY_POSITION", me, false) T.wait(700) end
      T.value(string.format("%s, place %d, floor", r[1], i - 1), took and took .. " ms" or "none within 12 s, held there")
      local q, inside = n("ENTITY::GET_ENTITY_COORDS", me, true), I.room(me)
      local ok = inside ~= 0 and math.abs(q.z - 1.0 - p.z) < 0.6
      if ok then held = held + 1 end
      stars = math.max(stars, n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0)
      T.value(string.format("%s, place %d", r[1], i - 1), string.format("%s, at %.1f %.1f %.2f, asked for %.1f %.1f %.2f, room %s%s", ok and "holds" or "does not hold", q.x, q.y, q.z, p.x, p.y, p.z + 1.0, tostring(inside), room and "" or ", " .. tostring(why)))
      if took then T.shot("large-" .. r[1] .. "-" .. (i - 1)) end
      if ok then I.face(me, p.h + math.pi) T.wait(2500) T.shot("large-" .. r[1] .. "-" .. (i - 1) .. "-back") end
    end
    for _ = 1, 6 do T.wait(500) stars = math.max(stars, n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) end
    local p, doors, open = r[2], vh.has("doors_near") and vh.doors_near(r[2][1], r[2][2], r[2][3], 25) or {}, 0
    for _, d in ipairs(doors) do if d.locked == false then open = open + 1 end end
    T.value(r[1], string.format("%d of %d places hold, %d stars, %d people within 25 m, %d of %d doors not locked", held, #r - 1, stars, #(vh.nearby_people(25) or {}), open, #doors))
    if stars > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) T.wait(1500) end
  end
  T.look("the large rooms: " .. title, "pictures large-...: is it whole, lit and tidy, and what would it be good for?")
end
T.case("large rooms of the game, for real: the courthouse and the lawyers", function() largeRooms("the courthouse and the lawyers") end)
T.case("large rooms of the game, for real: the offices", function() largeRooms("the offices") end)

-- Lifts of the game, and the storeys above (the user, 2026-12-30: they look as if they worked). Read from the map: where a door is, which storeys have a
-- floor and furniture. Measured here: does the game show a key, does a door move or open while somebody stands before it, is there a cabin behind it?
-- Nothing is pressed. id, where you stand (floor), the lift door (x, y; the height is the floor's), its model
local LIFTS = {
  {"court-a-0", {-694.3, 763.3, 2.3}, {-694.9, 761.8}, "mint_elevator_door_modern_02b"},
  {"court-b-0", {-677.1, 767.4, 2.3}, {-676.6, 768.9}, "mint_elevator_door_modern_02b"},
  {"court-c-0", {-703.7, 787.4, 3.4}, {-704.3, 788.9}, "mint_elevator_door_modern_02b"},
  {"court-a-1", {-694.3, 763.3, 7.0}, {-694.9, 761.8}, "mint_elevator_door_modern_02d"},
  {"harrelson-0", {-900.5, 301.4, 2.0}, {-901.1, 300.0}, "mint_elevator_door_modern_02b"},
  {"harrelson-1", {-873.1, 323.0, 7.0}, {-872.5, 324.4}, "mint_elevator_door_modern_02b"},
  {"limit-0", {-876.3, -133.0, 2.1}, {-876.9, -131.5}, "mint_elevator_door_modern_01d"},
  {"limit-1", {-876.3, -133.0, 6.1}, {-876.9, -131.5}, "mint_elevator_door_modern_01d"},
  {"harper-0", {-1474.9, 880.9, 2.7}, {-1473.3, 880.6}, "mint_elevator_door_modern_02c"},
}
-- id, where you stand (floor), what you look at
local STOREYS = {
  {"court-1", {-694.3, 765.5, 7.0}, {-685.0, 767.0}},
  {"harrelson-1-hall", {-880.5, 318.0, 7.0}, {-890.0, 310.0}},
  {"harrelson-1-doors", {-889.5, 307.5, 7.0}, {-897.0, 316.0}},
  {"harrelson-2-north", {-884.5, 335.0, 14.0}, {-885.0, 320.0}},
  {"harrelson-2-south", {-883.8, 300.3, 14.0}, {-890.8, 305.0}},
  {"limit-gallery", {-887.0, -131.7, 6.1}, {-895.0, -134.0}},
  {"limit-high", {-853.4, -103.5, 52.1}, {-853.4, -95.0}},
}
local function upstairs(list, each)               -- goes to each place, waits for the floor and the pictures as largeRooms does, and calls each(entry, me, z)
  local source = vh.read_file("parts/city-services/inside.lua") T.ok("the helper is there", source ~= nil)
  if T.rehearsal then
    local seen, bad = {}, nil
    for _, r in ipairs(list) do if seen[r[1]] or #r[2] ~= 3 or #r[3] ~= 2 or r[4] and math.sqrt((r[2][1] - r[3][1]) ^ 2 + (r[2][2] - r[3][2]) ^ 2) > 2 then bad = r[1] end seen[r[1]] = true end
    T.ok("every place once, and before its door", bad == nil, tostring(bad))
    return T.skip("lifts and storeys", "only in the game")
  end
  local n = vh.native
  local me = n("PLAYER::PLAYER_PED_ID")
  if n("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("lifts and storeys", "you are not on foot") end
  local back, turn = n("ENTITY::GET_ENTITY_COORDS", me, true), n("ENTITY::GET_ENTITY_HEADING", me)
  local I = load(source, "=inside")()(vh, {n = n, log = function(t) T.log("storey", t) end})
  T.later(function() n("ENTITY::FREEZE_ENTITY_POSITION", me, false) I.leave(me, {x = back.x, y = back.y, z = back.z - 1.0, h = turn}, function(ms) vh.wait(ms) return true end) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end)
  for _, r in ipairs(list) do
    local p = {x = r[2][1], y = r[2][2], z = r[2][3]}
    p.h = math.atan(-(r[3][1] - p.x), r[3][2] - p.y)
    n("ENTITY::FREEZE_ENTITY_POSITION", me, true) I.put(me, p, p.h)
    I.load(p, function(ms) T.wait(ms) return true end)
    local floor = T.till(12000, function() return vh.ray({x = p.x, y = p.y, z = p.z + 1.0}, {x = p.x, y = p.y, z = p.z - 1.5}, {what = "world"}) ~= nil end)
    I.put(me, p, p.h) I.face(me, p.h) T.wait(4500)
    if floor then n("ENTITY::FREEZE_ENTITY_POSITION", me, false) T.wait(700) end
    local q, stars = n("ENTITY::GET_ENTITY_COORDS", me, true), n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0
    local holds = floor and math.abs(q.z - 1.0 - p.z) < 0.6
    T.value(r[1], string.format("%s, %.2f above the floor asked for, room %s, %d stars, %d people within 20 m", holds and "holds" or floor and "does not hold" or "no floor within 12 s", q.z - 1.0 - p.z, tostring(I.room(me)), stars, #(vh.nearby_people(20) or {})))
    if holds then each(r, me, p, I) end
    if stars > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) T.wait(1500) end
  end
end
T.case("lifts of the game, for real", function()
  local n = vh.native
  upstairs(LIFTS, function(r, me, p, I)
    local d = {x = r[3][1], y = r[3][2], z = p.z + 1.0}
    local function door() local e = n("OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", d, 3.0, vh.joaat(r[4]), false, false, false) return e and e ~= 0 and e or nil end
    local function ahead()                        -- what is in the way, at the height of the chest: nothing within 4 m means the door is open
      local x, y = -math.sin(p.h), math.cos(p.h)
      local hit = vh.ray({x = p.x, y = p.y, z = p.z + 1.2}, {x = p.x + x * 4, y = p.y + y * 4, z = p.z + 1.2}, {ignore = me})
      return hit and hit.far or 99
    end
    local e, before = door(), ahead()
    local from = e and n("ENTITY::GET_ENTITY_COORDS", e, true)
    T.shot("lift-" .. r[1])
    local moved, most = 0, before
    for _ = 1, 16 do                              -- eight seconds before it
      T.wait(500) most = math.max(most, ahead())
      local now = e and n("ENTITY::DOES_ENTITY_EXIST", e) == true and n("ENTITY::GET_ENTITY_COORDS", e, true)
      if from and now then moved = math.max(moved, math.sqrt((now.x - from.x) ^ 2 + (now.y - from.y) ^ 2 + (now.z - from.z) ^ 2)) end
    end
    local known = "is none the game knows as a door"
    for _, o in ipairs(vh.has("doors_near") and vh.doors_near(d.x, d.y, p.z, 2.0) or {}) do
      known = string.format("a door of the game %.1f m away: locked %s, open %s, fixed %s", o.far or -1, tostring(o.locked), tostring(o.open), tostring(o.fixed)) break
    end
    local x, y = p.x + (d.x - p.x) * 2, p.y + (d.y - p.y) * 2      -- as far behind the door as you stand before it
    local cabin = vh.ray({x = x, y = y, z = p.z + 1.0}, {x = x, y = y, z = p.z - 1.5}, {})
    T.value("lift " .. r[1], string.format("model %s, moved %.2f m, free ahead %.1f m, at most %.1f m; %s; behind it %s", e and "found" or "not found as a thing", moved, before, most, known, cabin and string.format("a floor at %.2f m%s", cabin.z - p.z, cabin.entity and ", of a thing" or "") or "no floor"))
    T.shot("lift-" .. r[1] .. "-after")
  end)
  if T.rehearsal then return end
  T.look("the lifts", "pictures lift-...: does the game show a key or a hint, is a door open, does the display over it change?")
end)
T.case("the storeys above, for real", function()
  upstairs(STOREYS, function(r, me, p, I)
    T.shot("storey-" .. r[1]) I.face(me, p.h + math.pi) T.wait(2500) T.shot("storey-" .. r[1] .. "-back")
  end)
  if T.rehearsal then return end
  T.look("the storeys above", "pictures storey-...: whole, lit and furnished? What would it be good for?")
end)
-- Cases of real_test.lua, only in the real game; named here because the menu looks for their names in this file:
--   T.case("for real: your knees and then the cuffs")
--   T.case("for real: hurt, officers round you and the ambulance")
--   T.case("for real: your arrest, you run away")
--   T.case("for real: your arrest, a car in the way")
--   T.case("for real: your arrest, Esc and the phone and the menu")
-- And those of tow_test.lua and tow_real_test.lua:
--   T.case("towing: where")
--   T.case("for real: a small car on the hook")
--   T.case("for real: a large car on the hook")
--   T.case("for real: an overturned car on the hook")
--   T.case("for real: a car on the bed")
--   T.case("for real: the body of the tow truck")
--   T.case("for real: does a truck with a changed body drive")
--   T.case("for real: what keeps a heavy truck standing")
--   T.case("for real: somebody's broken car is taken away")
--   T.case("for real: the police have the road cleared")
--   T.case("for real: it burns: first the fire service, then the tow truck")
--   T.case("for real: fetched when nobody looks")
--   T.case("for real: the carrier under the real tow truck")
load(vh.read_file("better-life/parts/city-services/tow_real_test.lua") or vh.read_file("parts/city-services/tow_real_test.lua") or vh.read_file("tow_real_test.lua"), "=tow_real_test.lua")()(T)
load(vh.read_file("better-life/parts/city-services/real_test.lua") or vh.read_file("parts/city-services/real_test.lua") or vh.read_file("real_test.lua"), "=real_test.lua")()(T)

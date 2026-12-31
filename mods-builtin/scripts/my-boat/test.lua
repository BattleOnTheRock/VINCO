-- Test of My boat (docs/mod-tests.md): bought, left and found again, the berth, knocks, repairs, sunk and raised, sold, one each for Jason
-- and Lucia. The boat is a real car of which the test says that it swims. The last cases measure in the game: which boats swim, whether
-- the anchor holds, and what the sea does to the numbers. For those stand at a marina, and they end as they began.
local ANCHOR, FIXED = "VEHICLE::SET_BOAT_ANCHOR", "VEHICLE::SET_VEHICLE_FIXED"
local w, car
local spawn, delete, name = vh.spawn_vehicle, vh.delete, vh.model_name       -- the menu's own, not the ones of a case
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function boat() return T.need("get")() end
local function at(x, y) w.x, w.y = x, y end
local KEYS = {"deal", "boat", "boat_jason", "boat_lucia", "boat_taken", "receipts"}
local function stage()
  w = {x = 0, y = 0, z = 0, day = 100, body = 1.0, engine = 1.0, sub = 0.1, speed = 0, seat = false, wet = true, spawns = {}, deleted = 0, player = "player_jason"}
  local real = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local kept = {} for _, k in ipairs(KEYS) do kept[k] = vh.store.get(k) if k ~= "receipts" then vh.store.delete(k) end end
  car = spawn(vh.find_model("sultan"), {x = real.x + 8, y = real.y + 4, z = real.z + .5}, 0)
  local own = car
  T.later(function()
    T.set("car", nil) T.set("busy", false) T.set("seat", false) T.set("mark", nil) if own then delete(own) end
    for _, k in ipairs(KEYS) do vh.store.set(k, kept[k]) end
  end)
  T.set("car", nil) T.set("busy", false) T.set("tryAt", 0) T.set("deal", nil, "=purse")
  T.fakeVh("mission", function() return w.story == true end) T.fakeVh("units", function() return "metric" end)
  T.fakeVh("model_name", function(key) if key == vh.model_key(me()) then return w.player, "ped" end return name(key) end)
  T.fakeVh("road_near", function() return nil end) T.fakeVh("nearby_vehicles", function() return {} end)
  T.fakeVh("street", function() return nil, nil, "Test Beach", nil end)
  T.fakeVh("spawn_vehicle", function(_, p, h) if w.refuse then return nil end w.spawns[#w.spawns + 1] = p w.boat = {x = p.x, y = p.y, z = p.z} w.body, w.engine, w.gone = 1.0, 1.0, false return car end)
  T.fakeVh("delete", function() w.deleted = w.deleted + 1 w.gone = true return true end) T.fakeVh("release", function() w.gone = true return true end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil and not (e == car and w.gone) end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return e == car and w.wreck == true end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) if e == car and w.boat then return {x = w.boat.x, y = w.boat.y, z = w.boat.z} end return {x = w.x, y = w.y, z = w.z} end)
  T.fake("ENTITY::GET_ENTITY_HEADING", 1.5) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed end)
  T.fake("ENTITY::IS_ENTITY_IN_WATER", function() return w.wet end) T.fake("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", function() return w.sub end)
  T.fake("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", nil) T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.seat and car or nil end) T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return w.seat and me() or nil end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.body end) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return w.engine end)
  T.fake("VEHICLE::SET_VEHICLE_BODY_HEALTH", function(_, v) w.body = 0.2 + 0.8 * v end) T.fake("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", function(_, v) w.engine = math.max(0, 5 * v - 4) end)
  for _, k in ipairs({ANCHOR, FIXED, "VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER", "VEHICLE::SET_VEHICLE_IS_STOLEN"}) do T.fake(k, nil) end
  local S = T.need("S") T.keep(S) S.day = function() return w.day end S.cost = function(v) return math.floor(v) end
  T.need("whose").check()
  T.purse(1000, 500000) T.mark()
end
local function marina(i) local q = T.need("QUAYS")[i or 1] at(q.x + 5, q.y) return q end
local function asks(id) for _, o in ipairs((T.panel() or {options = {}}).options) do if o.id == id then return true end end end      -- not some other question that is still open
local function buy(name) marina() T.press("Buy the " .. (name or "Squalo")) T.wait(100) if asks("yes") then T.answer("yes") end T.till(3000, function() return boat() ~= nil and T.get("car") ~= nil end) T.wait(100) return boat() end

T.case("real marinas", function()
  local q = T.need("QUAYS") T.ok("26: 24 at the sea, two at a lake", #q == 26, #q)
  local bad = 0 for _, x in ipairs(q) do if x.z > 6 and not (x.water and x.water.z > 6) or x.name == "" then bad = bad + 1 end end T.ok("all of them usable", bad == 0, bad)
  local deep, far = 0, 0 for _, x in ipairs(q) do if x.water then deep = deep + 1 if math.sqrt((x.water.x - x.x) ^ 2 + (x.water.y - x.y) ^ 2) > 60 then far = far + 1 end end end
  T.ok("the water was measured at all of them, close by", deep == #q and far == 0, deep .. " " .. far)
end)
T.case("the measured water comes first", function()
  stage() local q = marina(1) buy() local p = w.spawns[1]
  T.ok("the boat goes there at the first try", q.water and p and #w.spawns == 1 and p.x == q.water.x and p.y == q.water.y, #w.spawns)
end)
T.case("buy one", function()
  stage()
  T.press("Buy the Squalo") T.wait(200) T.ok("only at a marina", T.panel() == nil and T.told("go to a marina"), T.notices())
  marina() w.story = true T.mark() T.press("Buy the Squalo") T.wait(200) T.ok("not in a mission, and it says so", T.panel() == nil and T.told("not during a mission"), T.notices()) w.story = false
  T.later(function() T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky") T.set("stormSaid", false) end) T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(100) T.mark() T.press("Buy the Squalo") T.wait(100) T.ok("no boat is handed over in a storm", T.panel() == nil and boat() == nil and T.told("no boat is handed over in a storm"), T.notices()) T.emit("storm_state", {state = "over"}) T.wait(100)
  T.purse(100, 200) marina() T.mark() T.press("Buy the Marquis") T.wait(200) T.ok("not without the money", T.panel() == nil and T.told("costs $265,000"), T.notices())
  T.purse(1000, 500000) local b = buy()
  T.ok("it is yours, and lies in the water", b ~= nil and b.model == "squalo" and T.get("car") ~= nil and b.anchor == true, T.notices())
  T.ok("paid once, from the account", vh.bank() == 454000 and vh.cash() == 1000, vh.bank())
  T.mark() T.press("Buy the Azure") T.wait(200) T.ok("one is enough", T.panel() == nil and T.told("one already"), T.notices())
  stage() w.wet = false T.mark() b = buy() T.till(16000, function() return not T.get("busy") end) T.wait(100)
  T.ok("no water: nothing is paid, nothing stays behind", boat() == nil and vh.bank() == 500000 and w.deleted == #w.spawns and T.told("no room in the water"), w.deleted .. " of " .. #w.spawns .. ", $" .. vh.bank())
  stage() w.refuse = true T.mark() buy() T.ok("spawning is off: it says so", boat() == nil and vh.bank() == 500000 and T.told("experimental spawning"), T.notices())
end)
T.case("fuel", function()
  local ENGINE = "VEHICLE::SET_VEHICLE_ENGINE_ON" local running local function sec(k) for _ = 1, k do T.need("tick")() end T.wait(30) end
  stage() T.fake(ENGINE, function(_, on) running = on end) T.later(function() T.need("F").rest() T.toggle("Fuel for my boat", false) end) buy() w.seat = true
  sec(2) T.ok("off: nothing is counted", boat().fuel == nil and T.says("Fuel") == "not counted" and T.called(ENGINE) == 0, T.says("Fuel"))
  T.toggle("Fuel for my boat", true) T.ok("a full tank to begin with", T.says("Fuel") == "100 %")
  w.story, w.speed = true, 10 sec(60) T.ok("in a mission: nothing is used up", (boat().fuel or 1) == 1, tostring(boat().fuel)) w.story, w.speed = false, 0
  local F = T.need("F") local t = {fuel = 1} w.speed = 10 for _ = 1, 1200 do F.step(t, car, "boat") end T.near("20 minutes under way: half of it", t.fuel, .5, .001)
  w.speed = .9 for _ = 1, 1200 do F.step(t, car, "boat") end T.near("lying still: a quarter of that", t.fuel, .375, .001) w.speed = 10 t = {fuel = 1} for _ = 1, 900 do F.step(t, car, "heli") end T.near("a helicopter: half an hour", t.fuel, .5, .001) t = {fuel = 1} for _ = 1, 1350 do F.step(t, car, "plane") end T.near("a plane: 45 minutes", t.fuel, .5, .001)
  local function at_(v) local b = boat() b.fuel = v T.need("put")(b) T.set("savedAt", -1e9, "=tank") T.mark() sec(1) end
  T.need("anchor")(false) at_(.1003) T.ok("under 10 %: a word", T.told("fuel for a few more minutes"), T.notices()) T.mark() sec(1) T.ok("once", not T.told("fuel for a few")) at_(.0001) T.ok("empty: it drifts", running == false and T.told("The boat drifts") and T.says("Fuel") == "empty", T.notices())
  w.speed = 0 w.boat.x, w.boat.y = 90000, 90000 at(90000, 90000) local had = vh.bank() + vh.cash() T.press("Refuel") T.wait(300) T.ok("out there: a quarter for $150", had - vh.bank() - vh.cash() == 150 and math.abs(boat().fuel - .25) < .002 and running == true, had - vh.bank() - vh.cash())
  T.mark() T.press("Refuel") T.ok("only when it is empty", T.told("only when the tank is empty"), T.notices())
  local q = marina() w.boat.x, w.boat.y = q.x + 5, q.y at_(.5) had = vh.bank() + vh.cash() T.press("Refuel") T.wait(300) local sum = had - vh.bank() - vh.cash() T.ok("at a marina by what is missing", sum == 150 or sum == 151, sum) T.ok("full", boat().fuel > .99) T.mark() T.press("Refuel") T.ok("not twice", T.told("the tank is full"), T.notices())
  at_(.0001) w.seat = false sec(1) T.ok("you get out: the engine is not held any longer", running == true) w.seat = true sec(1) T.ok("back at the wheel: still empty", running == false) T.toggle("Fuel for my boat", false) sec(1) T.ok("switched off: it runs", running == true)
end)
T.case("it stays where you leave it", function()
  stage() buy()
  w.seat = true T.wait(1100) T.need("anchor")(false) w.boat, w.body, w.engine = {x = 3000, y = 4000, z = 0.4}, 0.7, 0.9 at(3000, 4000) T.wait(1100)
  T.mark() w.seat = false T.wait(1200)
  local b = boat() T.ok("you get out: the anchor drops", b.anchor == true and T.last(ANCHOR) == 1, tostring(b.anchor))
  T.ok("its place and damage are kept", b.x == 3000 and b.y == 4000 and b.body == 0.7 and b.engine == 0.9, b.x .. " " .. tostring(b.body))
  at(3500, 4000) T.wait(1200) T.ok("500 m away it is out of the world", T.get("car") == nil and w.gone)
  local n = #w.spawns T.wait(3000) T.ok("and stays so", #w.spawns == n)
  at(3100, 4000) T.wait(3000) local p = w.spawns[#w.spawns]
  T.ok("back at the place: there it lies", #w.spawns == n + 1 and p.x == 3000 and p.y == 4000 and T.get("car") ~= nil, #w.spawns - n)
  T.ok("as damaged as before", w.body == 0.7 and math.abs(w.engine - 0.9) < 1e-6, w.body)
  w.gone = true T.wait(4000) T.ok("the game took it: it comes back", #w.spawns == n + 2 and T.get("car") ~= nil, #w.spawns - n)
  T.emit("player_spawned", {}) T.set("car", nil) w.gone = true w.story = true T.wait(8000) n = #w.spawns T.ok("in a mission nothing appears", T.get("car") == nil)
  w.story = false T.wait(3000) T.ok("after it, it does", #w.spawns == n + 1, #w.spawns - n)
end)
T.case("you die beside it: the same boat, not a second one in it", function()
  stage() buy()
  local key, S = vh.model_key, T.need("S")
  T.fakeVh("model_key", function(e) if e == car then return S.model("squalo") end return key(e) end)      -- the test's car has the model of the boat
  local n, lies = #w.spawns, T.get("car")
  T.emit("player_spawned", {}) T.wait(100) T.set("tryAt", 0) T.wait(1500)      -- the hospital: nothing was loaded, the boat still lies in the water
  T.ok("it is still the one boat", T.get("car") == lies and #w.spawns == n and not w.gone, (#w.spawns - n) .. " more")
  w.seat = true T.need("tick")() w.boat = {x = 3000, y = 4000, z = 0.4} at(3000, 4000) w.seat = false T.need("tick")() T.wait(100)
  T.ok("and it is still kept as yours", boat().x == 3000 and boat().y == 4000, boat().x)
  T.emit("player_spawned", {}) w.gone = true T.wait(100) T.set("tryAt", 0) T.till(2800, function() return T.get("car") ~= nil end) T.wait(300)      -- a load: the game took everything away
  T.ok("after a load it is put there again, once", T.get("car") ~= nil and #w.spawns == n + 1, #w.spawns - n)
  T.fakeVh("model_key", function(e) return key(e) end) T.emit("player_spawned", {}) T.wait(300)
  T.ok("something else with its number is not taken for it", T.get("car") == nil)
end)
T.case("the anchor by hand", function()
  stage() buy() local p = T.get("car") at(w.boat.x, w.boat.y)
  T.press("Drop or weigh the anchor") T.ok("up", boat().anchor == false and T.last(ANCHOR) == 0 and T.says("Anchor") == "up", T.says("Anchor"))
  w.speed = 9 T.mark() T.press("Drop or weigh the anchor") T.ok("not at full speed", boat().anchor == false and T.told("slow down"), T.notices())
  w.speed = 1 T.press("Drop or weigh the anchor") T.ok("dropped", boat().anchor == true and p ~= nil)
  T.later(function() T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky") T.set("stormSaid", false) end) T.mark() T.need("stormWord")("warning", nil) T.ok("a storm warning: where it lies, and that it is at anchor", T.told("a storm is coming. Your boat lies at anchor: "), T.notices())
  T.need("anchor")(false) T.mark() T.need("stormWord")("on", nil) T.ok("or that it is not", T.told("Your boat is not at anchor"), T.notices()) T.need("anchor")(true)
  T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(100) T.set("seat", false) w.seat = true T.mark() T.need("tick")() T.need("tick")() T.set("seat", false) T.need("tick")()
  T.ok("at the wheel in a storm: said once, not forbidden", select(2, T.notices():gsub("a storm is on", "")) == 1 and T.get("car") == p, T.notices())
  T.ok("and the mod does nothing to the boat", T.called("VEHICLE::SET_VEHICLE_BODY_HEALTH") == 0 and T.called("VEHICLE::SET_VEHICLE_ENGINE_HEALTH") == 0 and T.called(ANCHOR) == 0 and boat().body == 1 and not boat().sunk, T.effects())
  w.seat = false T.emit("storm_state", {state = "over"}) T.wait(100) T.set("stormSaid", false)
  at(w.boat.x + 60, w.boat.y) T.mark() T.press("Drop or weigh the anchor") T.ok("not from the shore", boat().anchor == true and T.told("on board"), T.notices())
  -- Let go and back before the game took it away: the same boat, not a second one (with the same boat, to stay within the 300 s)
  local lies, n, key, S = T.get("car"), #w.spawns, vh.model_key, T.need("S")
  T.fakeVh("model_key", function(e) if e == car then return S.model("squalo") end return key(e) end)      -- the test's car has the model of the boat
  -- Let go, and still there: nobody has looked away yet. As the menu keeps it: what the mod let go of can only be deleted when it was taken back.
  local owns, waits, taken = true, false, 0
  T.fakeVh("release", function(e) if not owns then return false, "not yours" end owns, waits = false, true return true end)
  T.fakeVh("take_back", function(e) taken = taken + 1 if e ~= lies or not waits then return false, "not yours" end owns, waits = true, false return true end)
  T.fakeVh("delete", function(e) if e == lies and not owns then return false end w.deleted = w.deleted + 1 w.gone = true return true end)
  T.later(function() T.set("let", nil) T.set("leftId", nil) vh.store.delete("left") end)
  at(w.boat.x + 20, w.boat.y) T.need("drop")() T.ok("let go", T.get("car") == nil)
  T.ok("back at it: the same boat is taken again", T.need("bring")(true) == true and T.get("car") == lies and #w.spawns == n, #w.spawns - n)
  T.ok("and it is the mod's again, for the menu too", owns and not waits and taken == 1, taken)
  local was = w.deleted T.need("drop")(true) T.ok("so it can be taken away at once, and is not remembered", w.deleted == was + 1 and w.gone == true and T.get("let") == nil and T.get("car") == nil, w.deleted - was)
  w.gone, owns, waits = false, true, false T.set("car", lies)
  T.need("over")() local kept = vh.store.get("left")
  T.ok("the mod ends: its number is kept for the next start", type(kept) == "table" and kept.id == tostring(lies) and kept.who == "jason" and T.get("car") == nil, vh.json.encode(kept or {}))
  waits = false                                  -- the next start: what the one before let go of is not on its list
  T.set("let", nil) T.set("leftId", kept) T.fakeVh("nearby_vehicles", function() return {lies} end)
  T.ok("the next start finds it by that number, and makes none", T.need("bring")(true) == true and T.get("car") == lies and #w.spawns == n, #w.spawns - n)
  T.ok("the menu keeps that one, and the mod goes on with it", not owns and taken == 2, taken)
  T.fakeVh("has", function(name) return name ~= "take_back" end) T.need("drop")() T.ok("a menu that cannot give it back: as before", T.need("bring")(true) == true and T.get("car") == lies and taken == 2, taken)
  T.need("drop")() T.fakeVh("model_key", function(e) return key(e) end) T.need("bring")(true)
  T.ok("something else with its number is not taken for it: then a boat is made", #w.spawns == n + 1, #w.spawns - n)
end)
T.case("the berth, and knocks outside", function()
  stage() local luck = math.random math.random = function(a) return a and 1 or 0 end T.later(function() math.random = luck end)
  buy() T.press("Rent a berth here") T.ok("rented", boat().berth ~= nil and vh.cash() == 850, vh.cash())
  at(9000, 9000) T.wait(1200) w.day = 105 T.wait(1200) T.ok("in the berth nothing happens", boat().body == 1.0, boat().body)
  w.day = 107 T.wait(1200) T.ok("a week later the rent goes off the account", vh.bank() == 454000 - 150 and boat().berth.paid == 114, vh.bank())
  T.purse(0, 10) w.day = 115 T.mark() T.wait(1200) T.ok("no money: the berth is gone", boat().berth == nil and T.told("no longer yours"), T.notices())
  local before = boat().body w.day = 117 T.wait(1200) T.ok("outside there are knocks", boat().body < before, boat().body)
  w.day = 300 T.wait(1200) T.ok("but they never sink it", boat().body >= 0.3 and not boat().sunk, boat().body)
  local b = boat().body T.toggle("Marks outside a berth", false) w.day = 310 T.wait(1200) T.ok("switched off", boat().body == b)
  w.day = 90 T.wait(1200) w.day = 91 T.wait(1200) T.ok("an older save: nothing breaks", boat().day == 91, boat().day)
end)
T.case("repairs", function()
  stage() buy() T.mark() T.press("Repair it") T.ok("nothing is broken", T.told("nothing is broken"), T.notices())
  w.body, w.engine = 0.5, 0.8 T.purse(0, 100000) T.press("Repair it")
  T.ok("half the body: 20 % of half the price", vh.bank() == 100000 - 4600 and T.called(FIXED) == 1 and boat().body == 1 and w.body == 1.0, vh.bank())
  w.boat = {x = 9000, y = 9000, z = 0} w.body = 0.5 T.mark() T.press("Repair it") T.ok("it has to be here", T.told("bring it here"), T.notices())
end)
T.case("sunk, and raised", function()
  stage() buy() T.press("Rent a berth here") local q = T.need("QUAYS")[1]
  T.mark() w.sub = 1.0 T.wait(1200) T.ok("under water", boat().sunk == true and T.get("car") == nil and T.told("raise it"), T.notices())
  local k, v = T.sent("news") T.ok("and the paper hears of it", k == 1 and v.text == "A boat went down near Test Beach" and v.kind == "traffic" and v.area == "Test Beach", vh.json.encode(v or {}))
  w.sub = 0.1 local n = #w.spawns T.wait(3000) T.ok("it does not come back by itself", #w.spawns == n) T.purse(0, 100000)
  T.later(function() T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky") T.set("stormSaid", false) end) T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(100) T.mark() T.press("Have it raised") T.ok("in a storm nobody raises it, and nothing is paid", boat().sunk == true and vh.bank() == 100000 and T.told("nobody raises a boat in a storm"), T.notices()) T.emit("storm_state", {state = "over"}) T.wait(100)
  T.press("Have it raised") T.ok("8 % with a berth", vh.bank() == 100000 - 3680 and not boat().sunk, vh.bank())
  T.wait(4000) T.ok("it waits at the berth, half broken", T.get("car") ~= nil and math.abs(w.boat.x - q.x) < 120 and boat().body == 0.5 and w.body == 0.5, tostring(boat().body))
  T.press("Give the berth up") w.wreck = true T.wait(1200) w.wreck = false T.purse(0, 100000) T.press("Have it raised") T.ok("12 % without", vh.bank() == 100000 - 5520, vh.bank())
end)
T.case("sell it", function()
  stage() buy() w.body = 0.5 T.wait(11000) T.purse(0, 0) T.press("Sell it") T.wait(100) T.answer("yes") T.wait(300)
  T.ok("less for a broken one", vh.bank() == math.floor(46000 * 0.55 * 0.7) and boat() == nil and T.get("car") == nil, vh.bank())
end)
T.case("one for each of the two", function()
  stage() buy()
  w.player = "player_lucia" T.need("whose").check() T.ok("hers is none, his is gone from the water", boat() == nil and T.get("car") == nil)
  T.purse(0, 500000) buy("Seashark") T.ok("she buys her own", boat() and boat().model == "seashark")
  w.player = "player_jason" T.need("whose").check() T.ok("his is still his", boat() and boat().model == "squalo") T.wait(3000) T.ok("and lies there again", T.get("car") ~= nil)
end)

-- Docks of your own: the part Home and sleep is played by sent events only.
local GUESTS, PLACES = "estate_guests", "estate_places"
local function dock(o) local d = {id = "pier", kind = "dock", name = "Heron Pier", x = 9000, y = 9000, z = 0, h = 0.5, r = 60, spots = {{x = 9010, y = 9000, z = 0, h = 0.5, size = "medium"}}, free = true} for k, v in pairs(o or {}) do d[k] = v end return d end
local function places(list, who) T.emit(PLACES, {from = "home", who = who or "jason", list = list}) T.wait(60) end
local function atDock(x)                        -- his boat lies at x, 9000 and nobody is near
  stage() T.later(function() T.need("forget")() T.set("toldKey", nil) end) T.need("forget")() T.set("toldKey", nil)
  local luck = math.random math.random = function(a) return a and 1 or 0 end T.later(function() math.random = luck end)
  buy() T.press("Rent a berth here") w.boat = {x = x or 9000, y = 9000, z = 0} T.need("note")(boat()) at(0, 0) T.wait(1200)
end
T.case("others hear who has a boat", function()
  stage() T.mark() T.emit("craft_ask", {}) T.wait(60) local c, v = T.sent("craft") T.ok("nobody has one", c == 1 and v.kind == "boat" and #v.list == 0, vh.json.encode(v))
  marina() buy() T.mark() T.wait(1200) T.emit("craft_ask", {}) T.wait(60) c, v = T.sent("craft") T.ok("one, with its name", c >= 1 and #v.list == 1 and v.list[1].name == "Squalo", vh.json.encode(v))
end)
T.case("a dock of your own: free and safe", function()
  atDock() T.ok("it asks for your places", (T.sent("estate_places_ask") or 0) > 0) T.wait(3000)
  T.mark() places({dock()}) local c, v = T.sent(GUESTS)
  T.ok("the property hears what lies there", c == 1 and v.from == "my-boat" and #v.list == 1 and v.list[1].place == "pier" and v.list[1].name == "Squalo" and v.list[1].x == 9000 and v.list[1].y == 9000, vh.json.encode(v))
  T.ok("the page says so", T.says("Berth") == "Heron Pier, your own, free", T.says("Berth"))
  local bank = vh.bank() w.day = 120 T.wait(1200) T.ok("no rent, though the week is over", vh.bank() == bank and boat().berth ~= nil and boat().day == 120, vh.bank())
  T.ok("no marks", boat().body == 1.0, boat().body)
  T.need("forget")() T.wait(1200) w.day = 121 T.wait(1200) T.ok("no answer yet: nothing is decided", vh.bank() == bank and boat().day == 120, boat().day)
  places({dock()}) T.wait(1200) T.ok("then it is", vh.bank() == bank and boat().day == 121 and boat().body == 1.0, boat().day)
  T.need("forget")() T.wait(1200) w.day = 122 T.wait(4500) T.ok("nobody answers: rent and marks as before", vh.bank() == bank - 150 and boat().body < 1.0, vh.bank())
end)
T.case("outside the dock all is as before", function()
  atDock(9061) T.wait(3000) T.mark() places({dock()}) T.ok("one metre too far: no guest", (T.sent(GUESTS) or 0) == 0)
  local bank = vh.bank() w.day = 120 T.wait(1200) T.ok("the rent is due", vh.bank() == bank - 150, vh.bank()) T.ok("and there are marks", boat().body < 1.0, boat().body)
  T.ok("the berth is the one at the marina", T.says("Berth"):find("paid for 7 more days", 1, true) ~= nil, T.says("Berth"))
end)
T.case("a list that makes no sense", function()
  atDock() T.wait(3000) T.mark()
  for _, v in ipairs({"rubbish", {}, {list = "none"}, {who = {}, list = {dock()}}}) do T.emit(PLACES, v) end T.wait(60) T.ok("no list at all", not T.need("known")())
  places({"rubbish", 7, dock({kind = "airstrip"}), dock({kind = 3}), dock({id = 5}), dock({id = ""}), dock({x = "9000"}), dock({y = {}}), dock({r = "60"}), dock({r = -1}), dock({r = 1e9}), dock({free = false})})
  T.ok("nothing of it is taken", T.need("known")() and #T.get("docks") == 0 and (T.sent(GUESTS) or 0) == 0, #T.get("docks"))
  places({dock({name = 5, z = "low", h = {}, spots = {"here", {x = 1}, {x = 1, y = 1, z = 0}, {x = 9001, y = 9001, z = 0, h = "north"}}})}) local k = T.get("docks")[1]
  T.ok("what is wrong in a good one is left out", k and k.name == "Your dock" and k.z == 0 and #k.spots == 1 and k.spots[1].h == 0, vh.json.encode(k))
  places({dock({spots = "many"})}) T.ok("no places in it", #T.get("docks")[1].spots == 0)
end)
T.case("the dock is sold", function()
  atDock() T.wait(3000) places({dock()}) T.mark() places({}) local c, v = T.sent(GUESTS)
  T.ok("one word", T.told("Heron Pier no longer takes your boat. It stays there, in the open") and boat().dock == nil, T.notices())
  T.ok("no guest any more", c == 1 and #v.list == 0, tostring(c)) T.ok("the boat stays", boat().x == 9000 and boat().y == 9000)
  T.mark() places({}) T.wait(1200) T.ok("said once", not T.told("no longer"), T.notices())
  local bank = vh.bank() w.day = 120 T.wait(1200) T.ok("from now on rent and marks", vh.bank() == bank - 150 and boat().body < 1.0, vh.bank())
end)
T.case("the guests are told once for each change", function()
  atDock() T.wait(3000) T.mark() places({dock()}) T.wait(5000) T.ok("once", T.sent(GUESTS) == 1, T.sent(GUESTS))
  T.set("askAt", 0) T.wait(1200) places({dock()}) T.wait(1200) T.ok("not again for each answer", T.sent(GUESTS) == 1, T.sent(GUESTS))
  places({dock()}) T.ok("again when the property speaks by itself", T.sent(GUESTS) == 2, T.sent(GUESTS))
  T.mark() at(9000, 9000) T.wait(4000) w.seat = true T.wait(1200) local c, v = T.sent(GUESTS) T.ok("you take the wheel: it lies there no more", c == 1 and #v.list == 0, tostring(c))
  w.boat = {x = 9900, y = 9000, z = 0} at(9900, 9000) T.wait(1200) w.seat = false T.wait(1200) T.ok("left somewhere else: nothing new", T.sent(GUESTS) == 1 and boat().dock == nil, T.sent(GUESTS))
end)
T.case("the dock as your berth", function()
  atDock(8000) T.wait(3000) places({dock()}) at(9005, 9000) local bank, cash = vh.bank(), vh.cash() T.mark() T.press("Rent a berth here")
  T.ok("free, in place of the rented one", boat().berth.own == "pier" and vh.bank() == bank and vh.cash() == cash and T.told("Heron Pier is your berth now"), T.notices())
  T.mark() T.press("Rent a berth here") T.ok("yours already", T.told("yours already"), T.notices())
  w.day = 120 at(0, 0) T.wait(1200) T.ok("never a rent", vh.bank() == bank and boat().berth ~= nil, vh.bank())
  local b = boat() b.sunk = true T.need("put")(b) T.purse(0, 100000) T.press("Have it raised") T.ok("raised to it, 8 %", vh.bank() == 100000 - 3680 and boat().x == 9000, vh.bank())
  at(9005, 9000) T.wait(4000) T.ok("it lies at the place of the dock", T.get("car") ~= nil and w.boat.x == 9010 and w.boat.y == 9000, w.boat.x)
  T.mark() places({}) T.ok("sold: the berth is gone, too", boat().berth == nil and T.told("no longer takes your boat"), T.notices())
end)
T.case("the dock of the other one", function()
  atDock() T.wait(3000) T.mark() places({dock()}, "lucia") T.ok("hers is not his", not T.need("known")() and (T.sent(GUESTS) or 0) == 0)
  places({dock()}) T.ok("his is", T.sent(GUESTS) == 1) T.mark()
  w.player = "player_lucia" T.need("whose").check() T.wait(1200) T.ok("she is played: it asks again", (T.sent("estate_places_ask") or 0) > 0 and not T.need("known")())
  T.mark() places({}, "lucia") local c, v = T.sent(GUESTS) T.ok("nothing of hers lies there, and no word about his", c == 1 and #v.list == 0 and T.notices() == "", T.notices())
  w.player = "player_jason" T.need("whose").check() T.wait(1200) T.mark() places({dock()}) c, v = T.sent(GUESTS) T.ok("his boat is still there", c == 1 and #v.list == 1 and boat().dock.id == "pier", tostring(c))
end)
-- As unkind as the game: a load, another one played, the end of the mod or a mission, just while the boat is put into the water.
T.case("broken off while it is put into the water", function()
  local others = {}
  local function two()                            -- each boat that is made is one of its own
    stage() local real = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true) others = {car}
    for i = 1, 3 do local e = spawn(vh.find_model("sultan"), {x = real.x + 8 * i, y = real.y + 12, z = real.z + .5}, 0) others[i + 1] = e T.later(function() delete(e) end) end
    local there, next_ = {}, 0
    T.fakeVh("spawn_vehicle", function(_, p) next_ = next_ + 1 local e = others[next_] if not e then return nil end w.spawns[#w.spawns + 1] = p w.boat = {x = p.x, y = p.y, z = p.z} there[tostring(e)] = true return e end)
    local function gone(e) there[tostring(e)] = nil return true end T.fakeVh("delete", gone) T.fakeVh("release", gone)
    T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) if e == nil then return false end for _, o in ipairs(others) do if o == e then return there[tostring(e)] == true end end return true end)
    T.fake("ENTITY::GET_ENTITY_COORDS", function(e) for _, o in ipairs(others) do if o == e and w.boat then return {x = w.boat.x, y = w.boat.y, z = w.boat.z} end end return {x = w.x, y = w.y, z = w.z} end)
    return function() local c = 0 for _ in pairs(there) do c = c + 1 end return c end, there
  end
  local function begun() return T.till(4000, function() return #w.spawns > 0 end) end
  local count = two() marina() T.press("Buy the Squalo") T.wait(100) T.answer("yes") begun() T.need("over")()
  T.ok("the mod ends: no boat without an owner stays behind", count() == 0 and boat() == nil and vh.bank() == 500000, count() .. " " .. vh.bank())
  count = two() marina() T.press("Buy the Squalo") T.wait(100) T.answer("yes") begun() T.emit("player_spawned", {}) T.wait(4000)
  T.ok("a load: nothing is bought in the game that was loaded", boat() == nil and vh.bank() == 500000 and count() == 0, vh.bank() .. " " .. count())
  local there count, there = two() T.need("put")({model = "squalo", x = 3000, y = 4000, z = 0, h = 0, body = 1, engine = 1, anchor = true, day = 100}) at(3100, 4000) begun() T.emit("player_spawned", {}) for k in pairs(there) do there[k] = nil end T.wait(9000)
  T.ok("a load while it comes back: one boat, not two", count() == 1 and T.get("car") ~= nil, count())
end)
-- The account as the game keeps it: one booking at a time, and it shows a moment later. A save in between may still hold the old balance.
local function slowBank(bank)
  w.bank, w.way, w.took = bank, nil, 0
  T.purse(0, 0) T.fakeVh("cash", function() return 0 end) T.fakeVh("bank", function() return w.bank end)
  local function book(sum) if w.way then return false, "Bank: the last booking is still being processed" end if w.bank + sum < 1 then return false, "Bank: not enough money" end
    w.took = w.took + 1 local way = {} w.way = way vh.after(1200, function() if w.way == way then w.bank, w.way = w.bank + sum, nil end end) return true, "" end
  T.fakeVh("bank_take", function(sum) return book(-sum) end) T.fakeVh("bank_add", function(sum) return book(sum) end)
end
local function shut() while T.panel() do T.answer(nil, "closed") end end      -- the question of an older save, left by a case before
local function order() local was = w.took marina() shut() T.press("Buy the Squalo") T.wait(100) T.answer("yes") T.till(9000, function() return w.took > was end) T.wait(200) end
T.case("the account books later: nothing is yours before", function()
  stage() slowBank(500000) T.mark() order() T.ok("the boat lies there, but it is not yours yet", boat() == nil and #w.spawns == 1 and w.gone == false, #w.spawns) T.ok("and nobody hears of an expense yet", T.sent("expense") == 0, T.sent("expense")) shut() T.press("Buy the Squalo") T.wait(300) T.ok("no second one meanwhile", T.panel() == nil, T.panel() and T.panel().text)
  T.wait(2300) T.ok("the account shows it: that boat, paid once", boat() ~= nil and T.need("car") == car and #w.spawns == 1 and w.took == 1 and w.bank == 454000, w.bank) if not boat() then return end
  local n, spent = T.sent("expense") T.ok("now the expense is told, once", n == 1 and spent.sum == 46000 and spent.kind == "boat", n)
  T.press("Rent a berth here") T.wait(300) T.ok("no berth yet", boat().berth == nil) T.till(2300, function() return boat().berth end) T.ok("a berth", boat().berth ~= nil and w.took == 2)
  vh.bank_take(5) w.day = 107 T.mark() T.till(5000, function() return w.took == 4 and boat().berth and boat().berth.paid == 114 end) T.wait(200) T.ok("a week later somebody else's booking comes first: it waits its turn", boat().berth ~= nil and boat().berth.paid == 114 and w.took == 4 and not T.told("no longer yours"), T.notices())
  w.body = 0.5 T.press("Repair it") T.wait(300) T.ok("not whole yet", w.body == 0.5) T.till(2300, function() return w.body == 1.0 end) T.ok("whole", w.body == 1.0 and w.took == 5, w.body)
  shut() T.press("Sell it") T.wait(100) T.answer("yes") T.wait(300) T.ok("not sold before the money is there", boat() ~= nil) T.till(2300, function() return boat() == nil end) T.ok("sold, paid once", boat() == nil and w.took == 6, w.took)
end)
T.case("paid, but there is a boat already: the money comes back, and it says so", function()
  stage() slowBank(500000) order() T.need("put")({model = "marquis", x = 1, y = 1, z = 0, h = 0, body = 1, engine = 1, day = 100}) T.mark()
  T.till(4000, function() return T.told("not bought") end) T.ok("it says that the money comes back, not that the account did not book it", T.told("you get the money back") and not T.told("did not book"), T.notices())
  T.till(4000, function() return w.bank == 500000 end) T.ok("and it comes back", w.bank == 500000 and w.took == 2 and boat() ~= nil and boat().model == "marquis", w.bank)
end)
T.case("paid out of the wallet", function()
  stage() T.purse(15000, 0) T.mark() local b = buy("Seashark") T.ok("yours at once", b ~= nil and b.model == "seashark" and vh.cash() == 6000 and T.told("the Seashark is yours"), T.notices())
end)
T.case("a load before the account shows it", function()
  stage() slowBank(500000) T.mark() order() w.way = nil T.emit("player_spawned", {}) T.wait(5000) T.ok("the save had neither: no boat, not yours and not left behind", boat() == nil and w.gone == true and w.bank == 500000, w.bank)
  T.ok("and no expense was told for money that never left", T.sent("expense") == 0, T.sent("expense"))
  order() w.way, w.bank = nil, 454000 T.emit("player_spawned", {}) T.till(3000, function() return boat() ~= nil end) T.ok("the save had the new balance: the boat is yours", boat() ~= nil and boat().model == "squalo", T.notices())
end)
T.case("the answer comes late", function()
  stage() buy() T.press("Sell it") T.wait(100) w.player = "player_lucia" T.need("whose").check() T.need("put")({model = "marquis", x = 1, y = 1, z = 0, h = 0, body = 1, engine = 1, day = 100}) T.purse(0, 0) T.answer("yes") T.wait(100)
  T.ok("another one is played: hers is not sold for his", boat() ~= nil and vh.bank() == 0, vh.bank())
end)
T.case("sunk while it was being sold", function()
  stage() buy() T.press("Sell it") T.wait(100) boat().sunk = true T.purse(0, 0) T.answer("yes") T.wait(100) T.ok("sunk in the meantime: nobody pays for it", boat() ~= nil and vh.bank() == 0, vh.bank())
end)
T.case("another one is played at the wheel", function()
  stage() buy() w.seat = true T.wait(1100) w.boat, w.body = {x = 3300, y = 4400, z = 0}, 0.6 w.seat, w.player = false, "player_lucia" T.need("whose").check()
  w.player = "player_jason" T.need("whose").check() T.ok("his boat lies where he left it", boat().x == 3300 and boat().body == 0.6, boat().x .. " " .. boat().body)
end)
T.case("left on the beach", function()
  stage() T.need("put")({model = "squalo", x = 3000, y = 4000, z = 2, h = 0, body = 1, engine = 1, anchor = true, day = 100}) at(3050, 4000)
  T.fake("ENTITY::IS_ENTITY_IN_WATER", function() return w.boat ~= nil and w.boat.x < 2990 end)
  T.ok("the water beside it takes it", T.till(30000, function() return T.get("car") ~= nil end) and boat().x < 2990, tostring(boat().x))
  stage() T.need("put")({model = "squalo", x = 3000, y = 4000, z = 2, h = 0, body = 1, engine = 1, anchor = true, day = 100}) at(3050, 4000) w.wet = false
  T.ok("no water far and wide: there is a way back", T.till(60000, function() T.set("tryAt", 0) return boat().sunk == true end) and T.told("raise it"), T.notices())
end)
T.case("it cannot be put there: said once, not every minute", function()
  stage() T.set("saidWhy", nil) T.need("put")({model = "squalo", x = 3000, y = 4000, z = 0, h = 0, body = 1, engine = 1, anchor = true, day = 100}) w.refuse = true at(3100, 4000)
  T.ok("the reason is said", T.till(5000, function() return T.told("experimental spawning") end), T.notices())
  T.mark() local tries = 0 for _ = 1, 2 do T.set("tryAt", 0) T.wait(1200) tries = tries + 1 end
  T.ok("two more tries, not a word more", not T.told("experimental spawning") and T.get("car") == nil, T.notices())
  w.refuse = false T.set("tryAt", 0) T.ok("spawning is on again: there it lies", T.till(6000, function() return T.get("car") ~= nil end))
  T.set("car", nil) w.gone, w.refuse = true, true T.mark() T.set("tryAt", 0)
  T.ok("and the next time it fails it is said again", T.till(6000, function() return T.told("experimental spawning") end), T.notices())
end)

-- In the game, at a marina: 300 s at most with everything above.
T.case("real boats", function()
  if T.rehearsal then return T.skip("real boats", "only in the game") end
  local n, p = vh.native, vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  if vh.mission() ~= false then return T.skip("real boats", "not in a mission") end
  local q, d = T.need("quayNear")(p, 400)
  if not q then return T.skip("real boats", "stand at a marina for this") end
  T.value("the marina", string.format("%s, %.0f m, ground here %.1f", q.name, d, p.z))
  -- the picture must show the boat, not whoever stands ashore: eighteen metres off, five above the water
  local cam
  local function noCam() if cam then n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) n("CAM::DESTROY_CAM", cam, false) cam = nil end end
  local function lookAt(at)
    noCam()
    cam = n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    n("CAM::SET_CAM_COORD", cam, {x = at.x + 13, y = at.y + 13, z = at.z + 5}, false) n("CAM::POINT_CAM_AT_COORD", cam, {x = at.x, y = at.y, z = at.z})
    n("CAM::SET_CAM_ACTIVE", cam, true) n("CAM::SET_CAM_FOV", cam, 50.0) n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    T.wait(500)
  end
  T.later(noCam)
  local spot
  for i, k in ipairs(T.need("BOATS")) do
    local key, t = vh.find_model(k.model), vh.clock()
    if not key then T.value(k.name, "no such model") else
      local e, tries, boatKind
      for a = 0, 11 do
        local x = spot or {x = q.x + math.cos(a * 0.9) * (20 + a * 7), y = q.y + math.sin(a * 0.9) * (20 + a * 7), z = 1.0}
        e, tries = vh.spawn_vehicle(key, x, 0), a + 1
        if not e then break end
        T.later(function() if n("ENTITY::DOES_ENTITY_EXIST", e) then vh.delete(e) end end)
        T.wait(1500)
        if n("ENTITY::IS_ENTITY_IN_WATER", e) == true then spot = x break end
        vh.delete(e) e, spot = nil, nil
      end
      if not e then T.value(k.name, "did not swim or was not made, tries " .. tostring(tries)) else
        boatKind = n("VEHICLE::IS_THIS_MODEL_A_BOAT", key)
        local a = n("ENTITY::GET_ENTITY_COORDS", e, true)
        n(ANCHOR, e, true) T.wait(i <= 2 and 8000 or 3000)
        local b = n("ENTITY::GET_ENTITY_COORDS", e, true)
        T.value(k.name, string.format("a boat %s, tries %d, %.0f ms, at %.1f %.1f %.2f, drift at anchor %.2f m, seats %s, body %s, engine %s, under water %s", tostring(boatKind), tries, vh.clock() - t, a.x, a.y, a.z,
          math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2), tostring(n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", e)), tostring(n("VEHICLE::GET_VEHICLE_BODY_HEALTH", e)), tostring(n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e)),
          tostring(n("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", e))))
        if i == 1 then
          local worst = 0
          for _, v in ipairs({0.9, 0.7, 0.5}) do      -- what is kept must come back: the engine counts damage five times when it is set
            n(FIXED, e) T.wait(400) T.need("S").body(e, v) T.need("S").engine(e, v) T.wait(600)
            local body, engine = n("VEHICLE::GET_VEHICLE_BODY_HEALTH", e), n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e)
            worst = math.max(worst, math.abs(engine - v), math.abs(body - v))
            T.value(string.format("given %.1f, read back", v), string.format("body %.3f, engine %.3f", body, engine))
          end
          T.game("body and engine read what they were given", worst < 0.06, string.format("%.3f off", worst))
          n(FIXED, e) T.wait(600)
          T.value("after the repair", tostring(n("VEHICLE::GET_VEHICLE_BODY_HEALTH", e)) .. ", " .. tostring(n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e)))
          T.game("a boat swims beside the marina", true)
        end
        lookAt(b) T.shot("boat " .. k.model) noCam()
        vh.delete(e) T.wait(300)
      end
    end
  end
  if not spot then T.game("a boat swims beside the marina", false, q.name) end
end)

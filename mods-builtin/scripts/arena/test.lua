-- Test of Arena (docs/mod-tests.md): three waves in a moment. The test says who has how much health; nobody has to be hit.
local S = T.need("S")
local HEALTH, MOST, WANTED, STARS = "ENTITY::GET_ENTITY_HEALTH", "ENTITY::GET_ENTITY_MAX_HEALTH", "PLAYER::GET_PLAYER_WANTED_LEVEL", "PLAYER::GET_MAX_WANTED_LEVEL"
local health, most, made, at
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function run() return T.get("run") end
local function world()
  T.real("ENTITY::GET_ENTITY_COORDS")
  local h = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local home = {x = h.x, y = h.y, z = h.z}
  health, made, at, most = {}, {}, {}, 5
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) local a = at[tostring(e)] or home return {x = a.x, y = a.y, z = a.z} end)
  T.fake(HEALTH, function(e) return health[tostring(e)] or 200 end) T.fake(MOST, 200)
  T.fake("ENTITY::SET_ENTITY_HEALTH", function(e, v) health[tostring(e)] = v end)
  T.fake(WANTED, 0) T.fake(STARS, function() return most end)
  T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(v) most = v end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 0) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0)
  T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fakeVh("mission", function() return false end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("nearby_people", function() return {} end)
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function(...) local e = spawn(...) if e then made[#made + 1] = e end return e end)
  T.later(function() if run() then T.press("Stop") end T.set("best", {wave = 0, beaten = 0, seconds = 0}) vh.store.set("best", nil) end)
  T.mark()
  return home
end
local function go() T.press("Start here") T.wait(200) return run() end
local function arrive(k) T.till(15000, function() local r = run() return r and r.phase == "fight" and r.left == 0 and #r.foes == k end) return run() and #run().foes or 0 end
local function beat() local r = run() for _, f in ipairs(r and r.foes or {}) do health[tostring(f.q.ped)] = 20 end T.wait(1200) end

T.case("three waves, a help between them, and everything back", function()
  world()
  health[tostring(me())] = 180
  T.choose("Waves", "3")
  local r = go()
  T.ok("it starts", r ~= nil)
  T.ok("no police while it runs", most == 0, most)
  T.ok("the other mods stay quiet", T.sent("event_running") >= 1)
  T.ok("three come", arrive(3) == 3, #run().foes)
  T.ok("they attack", T.called("TASK::TASK_COMBAT_PED") >= 3)
  local line = T.task("arena") T.ok("the line", line == "Arena | Wave 1 | 3 left", line)
  T.shot("wave")
  beat()
  T.ok("the first wave is done, a panel asks", r.done == 1 and r.phase == "break" and T.panel() ~= nil and r.beaten == 3, r.beaten)
  health[tostring(me())] = 90
  T.answer("health") T.wait(100)
  T.ok("full health", health[tostring(me())] == 200, health[tostring(me())])
  T.ok("four seconds later the second wave", arrive(3) == 3 and r.wave == 2, r.wave)
  beat() T.answer(nil, "timeout") r.breakTill = 0
  T.ok("no help picked: it goes on all the same", arrive(3) == 3 and r.wave == 3, r.wave)
  health[tostring(me())] = 100
  beat()
  T.ok("after three waves it is over", run() == nil and r.done == 3 and r.beaten == 9, r.done .. ", " .. r.beaten)
  T.ok("your health is what it was", health[tostring(me())] == 180, health[tostring(me())])
  T.ok("the police count as before", most == 5, most)
  T.ok("nobody is left", S.room() == 3 and #made == 9, S.room())
  T.ok("the best mark", T.says("Best mark"):find("^3 waves, 9 opponents") ~= nil and vh.store.get("best").wave == 3, T.says("Best mark"))
  T.wait(1200) T.ok("the line is gone", T.task("arena") == nil)
end)
T.case("the helps", function()
  world() T.choose("Waves", "3")
  local clip
  T.fake("WEAPON::SET_PED_INFINITE_AMMO_CLIP", function(_, on) clip = on end)
  local r = go()
  local function to(help)                          -- the next break, with this help
    r.phase, r.left, r.breakTill, r.help = "break", 0, vh.ticks() + 100, help
    T.wait(700)
  end
  to("fewer") T.ok("one fewer", r.wave == 1 and r.left + #r.foes == 2, r.left + #r.foes)
  T.ok("two come", arrive(2) == 2) beat()
  to("clip") T.ok("the magazine does not run empty", clip == true, tostring(clip))
  arrive(3) beat()
  to("aim") T.ok("half the aim, and the magazine empties again", r.aim == 15 and clip == false, r.aim .. " " .. tostring(clip))
end)
T.case("how it ends too soon", function()
  local home = world()
  for _, c in ipairs({
    {"nearly beaten", function() health[tostring(me())] = 40 end, "You are beaten"},
    {"walked away", function() at[tostring(me())] = {x = home.x + 90, y = home.y, z = home.z} end, "You left the place"},
    {"you go down", function() T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return e == me() end) end, "You went down"},
    {"stars", function() T.fake(WANTED, 1) end, "The police are coming"},
    {"a mission", function() T.fakeVh("mission", function() return true end) end, "A mission begins"},
  }) do
    local r = go()
    if not r then return T.fail("it did not start: " .. c[1]) end
    r.breakTill = 0 arrive(1) T.mark() c[2]() T.wait(700)
    T.ok(c[1], run() == nil and T.told(c[3]), T.notices())
    T.ok(c[1] .. ": nobody left, stars as before", S.room() == 3 and most == 5, S.room() .. ", " .. most)
    health[tostring(me())], at[tostring(me())] = nil, nil T.fake(WANTED, 0) T.fakeVh("mission", function() return false end) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  end
end)
T.case("the stake while a fight is on: a load, an arrest, the mod off", function()
  world() T.choose("Stake", "$500") T.need("cfg").police = false
  local away = T.need("away") T.keep(away) T.later(function() vh.store.set("away", {}) end)
  local function begin() T.purse(1000) local r = go() if r then r.phase, r.breakTill = "break", vh.ticks() + 1e9 end return r end
  local k = T.need("who")()
  T.ok("it is taken, and the store knows it", begin() ~= nil and T.purse() == 500 and away[k] and away[k].sum == 500 and away[k].cash == 500, "$" .. T.purse())
  T.emit("player_spawned", {}) T.mark() T.wait(3300)
  T.ok("another body, the same wallet: it comes back, once", run() == nil and T.purse() == 1000 and T.told("Your stake is back") and away[k] == nil, "$" .. T.purse())
  T.need("lookBack")(1) T.wait(100) T.ok("not twice", T.purse() == 1000, "$" .. T.purse())
  begin() T.emit("player_spawned", {}) T.purse(1000) T.wait(3300) T.ok("an older save has it in the wallet already", T.purse() == 1000 and away[k] == nil, "$" .. T.purse())
  begin() T.need("finish")("off") T.wait(200) T.ok("the mod goes off: nothing is paid at that moment, it may be a load", T.purse() == 500 and away[k].off == true, "$" .. T.purse())
  T.purse(700) T.need("lookBack")(1) T.wait(100) T.ok("on again: it comes back", T.purse() == 1200 and away[k] == nil, "$" .. T.purse())
  begin() T.purse(450) T.wait(700) T.ok("you spend something meanwhile: the store follows", away[k].cash == 450, away[k].cash)
  T.press("Stop") T.wait(100) T.ok("you stop: gone, and nothing waits", T.purse() == 450 and away[k] == nil, "$" .. T.purse())
end)

T.case("the mod ends: switched off, or with a save that was loaded", function()
  world() T.choose("Stake", "$500") T.need("cfg").police = false
  local away = T.need("away") T.keep(away) T.later(function() vh.store.set("away", {}) T.choose("Stake", "none") end)
  local k = T.need("who")()
  for _, w in ipairs({{"off", 180}, {"reload", 180}, {"load", 90}, {"undo", 90}, {"fresh", 90}}) do
    away[k] = nil T.purse(1000) health[tostring(me())] = 180
    local r = go() if not T.ok(w[1] .. ": it runs", r ~= nil, T.notices()) then return end
    r.phase, r.breakTill = "break", vh.ticks() + 1e9 health[tostring(me())] = 90
    T.need("ended")(w[1])
    T.ok(w[1] .. (w[2] == 90 and ": the body of the loaded save keeps its own health" or ": your health is what it was"), run() == nil and health[tostring(me())] == w[2], health[tostring(me())])
    T.ok(w[1] .. ": nothing is paid at that moment", T.purse() == 500, "$" .. T.purse())
    T.ok(w[1] .. (w[2] == 90 and ": no stake is noted as yours for that save" or ": the stake waits for the next start"), (away[k] and away[k].off == true) == (w[2] == 180), away[k] and vh.json.encode(away[k]) or "nothing")
  end
end)
T.case("a medal with a full wallet, and no gun permit asked for", function()
  world() T.choose("Kind of fight", "hold the place") T.choose("Stake", "$500") T.purse(1000) T.need("cfg").police = false
  local away = T.need("away") T.keep(away) T.later(function() vh.store.set("away", {}) T.choose("Kind of fight", "waves") T.choose("Stake", "none") end)
  local k = T.need("who")()
  T.later(function() T.set("company", {}) end)
  T.mark() local r = go() if not T.ok("it starts", r ~= nil and T.purse() == 500, T.notices()) then return end
  T.ok("who is with you is asked for", T.sent("with_ask") == 1 and r.helped == 0, T.sent("with_ask"))
  T.emit("with", "x") T.emit("with", {from = "taxi", kind = "fare", n = 1}) T.emit("with", {from = "partner", kind = "partner", n = 1, names = {"Mia"}}) T.emit("with", {from = "crew", kind = "crew", n = 2})
  T.wait(4500) T.ok("Gun permits hears every few seconds that this fight is wanted", T.sent("guns_free") >= 2 and select(2, T.sent("guns_free")).from == "arena", T.sent("guns_free"))
  local add = vh.cash_add T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  r.breakTill = 0 T.till(5000, function() return r.phase == "fight" end) r.held = 179.9 r.beaten = 4 T.emit("with", {from = "crew", kind = "crew", n = 0}) T.mark() T.wait(1500)
  do local c, v = T.sent("news") T.ok("gold with somebody beaten: a line for the paper, sport", c == 1 and v.kind == "sport" and v.big == true and v.from == "arena" and v.text:find("4 of them had enough", 1, true) ~= nil, c) end
  T.ok("three fought along at the most: the card says so, a passenger of the taxi is nobody", r.helped == 3 and T.told("With you: 3."), tostring(r.helped) .. " " .. T.notices())
  T.ok("gold, but the wallet takes nothing: said, and the money waits", run() == nil and T.told("medal in gold") and T.told("Not paid: the wallet is full") and T.purse() == 500 and away[k] and away[k].sum == 1200 and away[k].off == true, "$" .. T.purse() .. " " .. T.notices())
  T.need("lookBack")(5) T.wait(100) T.ok("still full: it goes on waiting", T.purse() == 500 and away[k] and away[k].sum == 1200, "$" .. T.purse())
  T.mark() T.wait(3300) T.ok("after the fight nothing is said to Gun permits", T.sent("guns_free") == 0, T.sent("guns_free"))
  T.fakeVh("cash_add", add) T.mark() T.need("lookBack")(5) T.wait(100)
  local n, v = T.sent("income")
  T.ok("room again: it is paid, once, and counted as a prize", T.purse() == 1700 and away[k] == nil and T.told("your money is here now") and n == 1 and v.sum == 1200, "$" .. T.purse() .. " " .. T.notices())
  T.need("lookBack")(5) T.wait(100) T.ok("not twice", T.purse() == 1700, "$" .. T.purse())
end)
T.case("where it does not start", function()
  world()
  local crowd = {} for i = 1, 7 do crowd[i] = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 0, y = 0, z = 0}, 0) end
  T.fakeVh("nearby_people", function() return crowd end) T.fake("PED::IS_PED_HUMAN", true)
  T.ok("too many people", go() == nil and T.told("too many people here"), T.notices())
  T.fakeVh("nearby_people", function() return {} end)
  for _, p in ipairs(crowd) do vh.delete(p) end
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 12) T.ok("inside a building", go() == nil and T.told("not in here"))
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0) T.fake("PED::GET_VEHICLE_PED_IS_USING", me()) T.ok("in a car", go() == nil and T.told("get out of the car"))
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 0) T.fake(WANTED, 2) T.ok("with stars", go() == nil and T.told("not during a mission"))
  T.fake(WANTED, 0) T.later(function() T.emit("custody", {on = false}) end) T.emit("custody", {on = true, place = "prison"}) T.wait(60) T.mark()
  T.ok("locked up: no fight in a prison yard, and it says why", go() == nil and T.told("Arena: not while you are locked up"), T.notices())
  T.emit("custody", {on = false}) T.wait(60) local r = go() T.ok("out again it starts", r ~= nil, T.notices()) if r then T.need("finish")("stop", "Stopped.") end
end)
T.case("up to six, and a place of your own", function()
  world()
  local size = T.need("size")
  T.ok("three at once, however far it goes", size(1) == 3 and size(9) == 3)
  T.toggle("Up to six at once", true)
  T.ok("with the switch: 3, 4, 5, 6 and no more", size(1) == 3 and size(3) == 4 and size(5) == 5 and size(7) == 6 and size(20) == 6)
  local r = go() r.wave, r.breakTill = 6, 0
  T.ok("six are there", arrive(6) == 6, #run().foes)
  T.shot("six")
  T.press("Stop") T.wait(100) T.ok("all six gone", run() == nil and S.room() == 3)
  T.press("Remember this place") T.mark() T.press("Show me the way there") T.wait(100)
  T.ok("the way to your place", T.sent("guide_to") == 1 and T.says("Remembered") ~= "none yet", T.says("Remembered"))
  vh.store.set("place", nil) T.set("spot", nil)
end)

-- ---------------------------------------------------------------- 0.3.0: kinds, champions, rules, stake, places
local function clean()
  for _, k in ipairs({"marks", "medals", "places", "place"}) do local v = vh.store.get(k) T.later(function() vh.store.set(k, v) end) end
  T.set("marks", {}) T.set("medals", {}) T.set("places", {}) T.set("spot", nil)
  T.later(function() T.set("marks", {}) T.set("medals", {}) T.set("places", {}) T.set("spot", nil) end)
end
T.case("hold the place", function()
  local home = world() clean() T.choose("Kind of fight", "hold the place") T.choose("Stake", "$100") T.purse(1000)
  local r = go() if not T.ok("it starts, the stake is taken", r and r.kind == "hold" and T.purse() == 900, T.notices()) then return end
  r.breakTill = 0 T.till(15000, function() return #r.foes == 3 end) T.ok("three at most, one after the other", #r.foes == 3, #r.foes)
  local was = r.held T.wait(2000) T.ok("inside: the clock runs", r.held > was + 1, r.held) T.shot("hold")
  at[tostring(me())] = {x = home.x + 20, y = home.y, z = home.z} T.wait(600) was = r.held T.wait(1500)
  T.ok("outside it stands, and the line says how far", r.held == was and T.task("arena"):find("Back into the circle | 0:0%d / 3:00 | [89] [my]") ~= nil, T.task("arena"))
  at[tostring(me())] = nil r.held = 179.5 T.mark() T.wait(1700)
  T.ok("three minutes: gold, 2.4 times the stake", run() == nil and T.purse() == 1140 and T.told("medal in gold"), "$" .. T.purse() .. " " .. T.notices())
  T.ok("the page", T.says("Hold the place") == "3:00" and T.says("Medals"):find("gold") ~= nil and S.room() == 3, T.says("Medals"))
end)
T.case("against the clock", function()
  world() clean() T.choose("Kind of fight", "against the clock") T.choose("Stake", "$100") T.purse(1000)
  local r = go() r.breakTill = 0 T.till(15000, function() return #r.foes == 3 end) beat() T.ok("three beaten, the next come", r.beaten == 3 and run() == r, r.beaten)
  r.fought = 100 T.wait(700) T.ok("harder with the time", r.wave == 3 and r.aim == 30, r.wave .. ", " .. r.aim)
  r.fought, r.beaten = 179.8, 7 T.wait(1200) T.ok("the time is up: bronze, the stake is back", run() == nil and T.purse() == 1000 and T.says("Against the clock") == "Opponents: 7", "$" .. T.purse() .. ", " .. T.says("Against the clock"))
  r = go() r.breakTill = 0 T.wait(700) T.press("Stop") T.ok("no medal: the stake is gone", T.purse() == 900 and T.told("The stake is gone"), "$" .. T.purse())
  r = go() r.breakTill = 0 T.wait(700) r.fought, r.beaten = 100, 7 do local on = true T.fakeVh("mission", function() return on end) T.mark() T.wait(700) on = false end
  T.ok("a mission after a medal: the medal counts", run() == nil and T.told("medal in") and T.purse() >= 900 and not T.told("The stake is gone"), "$" .. T.purse() .. " " .. T.notices()) T.purse(900)
  r = go() T.fakeVh("mission", function() return true end) T.wait(700) T.ok("a mission: it comes back", T.purse() == 900 and T.told("Your stake is back"), "$" .. T.purse())
end)
T.case("rules and the champion", function()
  world() clean() local top = {} T.fake("ENTITY::SET_ENTITY_MAX_HEALTH", function(e, v) top[tostring(e)] = v end)
  T.choose("Waves", "10") T.toggle("Fists only", true) T.toggle("No helps", true) T.choose("Stake", "$100") T.purse(1000)
  local armed = false T.fake("WEAPON::IS_PED_ARMED", function() return armed end)
  local r = go() r.wave, r.breakTill = 4, 0 T.ok("the fifth wave", arrive(3) == 3, #r.foes)
  local k, who = 0, nil for _, f in ipairs(r.foes) do if f.champion then k, who = k + 1, f end end
  T.ok("one champion with twice the health", k == 1 and top[tostring(who.q.ped)] == 400, k)
  beat() T.ok("no helps: no panel, eight seconds", r.panel == nil and r.phase == "break" and r.breakTill - vh.ticks() <= 8000, r.phase)
  r.done = 5 T.press("Stop") T.ok("silver and both rules: 2.1 times", T.purse() == 1110, "$" .. T.purse())
  r = go() r.breakTill = 0 T.wait(700) armed = true T.mark() T.wait(700) T.ok("a weapon in your hand: the rule is off, the fight goes on", r.fists == false and run() == r and T.told("counts no more"), T.notices())
  T.press("Stop") T.purse(50) T.mark() T.ok("not enough money: it does not start", go() == nil and T.told("the stake was not taken"), T.notices())
end)
T.case("five places, each with its best mark", function()
  local home = world() clean()
  for i = 1, 6 do at[tostring(me())] = {x = home.x + i * 100, y = home.y, z = home.z} T.mark() T.press("Remember this place") end
  T.ok("five, not six", #T.need("places") == 5 and T.told("five places at most") and T.says("Remembered"):find("^5 of 5") ~= nil, T.says("Remembered"))
  T.press("Next place") T.ok("round again", T.says("Remembered"):find("^1 of 5") ~= nil, T.says("Remembered"))
  at[tostring(me())] = {x = home.x + 110, y = home.y, z = home.z} local r = go() r.done, r.beaten = 4, 12 T.press("Stop")
  T.ok("the mark stays with the place", T.says("Best marks there") == "Waves: 4", T.says("Best marks there"))
  T.press("Next place") T.ok("not with the next one", T.says("Best marks there") == "none yet") T.press("Forget this place") T.ok("forgotten", #T.need("places") == 4)
end)
T.case("in the game: is a weapon in your hand", function()
  T.real("WEAPON::IS_PED_ARMED") T.value("armed, asked with 7", tostring(vh.native("WEAPON::IS_PED_ARMED", me(), 7)))
  T.value("most health, asked", tostring(vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", me(), false))) T.ok("the game answers", type(vh.native("WEAPON::IS_PED_ARMED", me(), 7)) == "boolean")
end)

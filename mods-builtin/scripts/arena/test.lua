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
    {"stars", function() T.fake(WANTED, 1) end, "The police are coming"},
    {"a mission", function() T.fakeVh("mission", function() return true end) end, "A mission begins"},
  }) do
    local r = go()
    if not r then return T.fail("it did not start: " .. c[1]) end
    r.breakTill = 0 arrive(1) T.mark() c[2]() T.wait(700)
    T.ok(c[1], run() == nil and T.told(c[3]), T.notices())
    T.ok(c[1] .. ": nobody left, stars as before", S.room() == 3 and most == 5, S.room() .. ", " .. most)
    health[tostring(me())], at[tostring(me())] = nil, nil T.fake(WANTED, 0) T.fakeVh("mission", function() return false end)
  end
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

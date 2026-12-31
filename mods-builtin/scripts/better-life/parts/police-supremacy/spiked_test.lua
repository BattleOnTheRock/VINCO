-- Test of spiked.lua (docs/mod-tests.md): a spike strip ahead of you at three stars. test.lua runs it.
return function(T, C)
  local A, M, P, w, W
  local function look(ms) w.warp = w.warp + (ms or 250) M.tick(vh.ticks() + w.warp) T.wait(5) end
  local function run(stars, age)                  -- you drive along x with 20 m/s, three stars since two minutes
    C.street() W = C.W()
    A = T.need("aft") M = A.spiked P = M.P
    w = {warp = 0, things = {}, gone = 0, half = 4, base = {x = W.at.x, y = W.at.y, z = W.at.z}}
    T.fakeVh("road_near", function(p) return {x = p.x, y = w.base.y, z = w.base.z}, 90 end)
    T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) return math.abs(p.y - w.base.y) <= w.half end)
    T.fakeVh("nearby_vehicles", function() return w.cars or {} end)
    T.fakeVh("world_to_screen", function() return nil end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", true) T.fake("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", true)
    T.keep(P)
    P.flat = function() return w.flat and 1 or 0 end
    P.lay = function(place, cones) if w.none then return nil, "it was not made" end w.cones, w.place, w.lies = cones, place, true place.since = vh.ticks() + w.warp return true end
    P.lift = function(place) if place and w.lies then w.lies = false w.gone = w.gone + 1 end end
    T.toggle("No witness, no stars", false) T.toggle("Spike strips on your way", true)
    C.drive(20, {heading = -math.pi / 2, at = {x = W.at.x, y = W.at.y, z = W.at.z}}) W.stars = stars or 3 C.tick()
    T.set("x", nil, "=spiked") T.set("nextAt", 0, "=spiked") T.set("chaseFrom", vh.ticks() - (age or 120000))
  end
  local function to(x) W.at.x = w.base.x + x W.car.at = {x = W.at.x, y = W.at.y, z = W.at.z} look() end
  local function search() look() T.till(1500, function() return M.on() ~= "search" end) return M.on() end
  local function place() local o = T.get("x", "=spiked") return o and o.place and o.place.at.x - w.base.x or 0 end
  local case = T.case

  case("spiked: late, with lights and a gap, and gone behind you", function()
    run() T.ok("a place along the road", search() == "way", M.on())
    local x = place() T.ok("more than 120 m ahead", x >= 115, x)
    to(x - 150) T.ok("seven seconds before it nothing lies there", not w.lies)
    to(x - 90) T.till(1000, function() return M.on() == "down" end) T.ok("then it does, with two lights", w.lies and w.cones == true)
    T.ok("three metres or more stay open", w.place.wide - w.place.strips * P.ONE >= 3, w.place.wide)
    T.mark() w.flat = true to(x + 1) T.ok("over it: a flat tyre, and it is said", T.told("flat tyre"), T.notices()) to(x + 8) look() T.ok("past it: gone", w.gone == 1 and M.on() == nil)
    look(60000) T.ok("the next one not before six minutes", M.on() == nil) T.ok("then again", (function() look(300000) return M.on() ~= nil end)())
  end)
  case("spiked: never", function()
    for _, stars in ipairs({0, 1, 2, 4, 5}) do run(stars) look() look() T.ok(stars .. " stars: never", M.on() == nil) end
    run(3, 20000) look() T.ok("not in the first minute", M.on() == nil)
    run() W.speed = 5 look() T.ok("not while you crawl", M.on() == nil)
    run() T.toggle("Spike strips on your way", false) look() T.ok("switched off", M.on() == nil)
    run() w.half = 1.9 search() T.ok("a road without room for a gap: none", M.on() == nil)
    run() T.fakeVh("mission", function() return true end) look() T.ok("not in a mission", M.on() == nil)
  end)
  case("spiked: every end", function()
    for _, e in ipairs({{"a fourth star", function() W.stars = 4 look() end}, {"no star any more", function() W.stars = 0 look() end}, {"a mission", function() T.fakeVh("mission", function() return true end) look() T.fakeVh("mission", function() return false end) end},
      {"you get out", function() W.car = nil look() end}, {"you die", function() T.emit("player_died", {}) T.wait(30) end}, {"a load", function() T.emit("player_spawned", {why = "load"}) T.wait(30) end}, {"twenty seconds", function() look(21000) end}}) do
      run() search() to(place() - 90) T.till(1000, function() return M.on() == "down" end) T.ok(e[1] .. ": it lies there", w.lies == true) e[2]() T.ok(e[1] .. ": gone", w.lies == false and M.on() == nil, M.on())
    end
  end)
end

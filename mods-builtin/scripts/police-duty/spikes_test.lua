-- Test of strip.lua and spikes.lua (docs/mod-tests.md): the way along a road, and the spike strip in a car chase. test.lua runs it.
return function(T, C)
  local H, M, P, w, c, s, mine
  local HEAD = -math.pi / 2                       -- they drive along x
  local function street()
    C.town()
    H = T.need("H") M = H.spikes P = M.P
    w = {warp = 0, burst = {}, things = {}, gone = 0, half = 4}
    local ticks = vh.ticks
    T.fakeVh("ticks", function() return ticks() + w.warp end)
    T.fakeVh("road_near", function(p) if w.road then return w.road(p) end return {x = p.x, y = 0, z = 5}, 90 end)      -- the direction it is told is the other one: it counts both ways
    T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) return math.abs(p.y) <= w.half end)
    T.fake("ENTITY::GET_ENTITY_HEADING", function(e) return w.turn and w.turn[C.id(e)] or HEAD end)
    T.fake("ENTITY::GET_ENTITY_SPEED", function(e) return w.speed and w.speed[C.id(e)] or 20 end)
    T.fake("VEHICLE::IS_VEHICLE_TYRE_BURST", function(car, wheel) return w.burst[C.id(car)] == wheel end)
    T.fake("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", function(e) w.order[#w.order + 1] = "ground" return true end)
    w.order = {} T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) if on then w.order[#w.order + 1] = "freeze" end end)
    T.fakeVh("nearby_vehicles", function() return w.cars or {} end)
    T.fakeVh("world_to_screen", function(x) if w.seen then return 0.5, 0.5 end end) T.fakeVh("ray", function() return nil end)
    local del = vh.delete
    T.fakeVh("spawn_object", function(_, at) if w.none then return nil end local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), at, 0) w.things[#w.things + 1] = e C.put(e, at.x, at.y, at.z) return e end)
    T.fakeVh("delete", function(e) for _, t in ipairs(w.things) do if t == e then w.gone = w.gone + 1 end end return del(e) end)
    T.toggle("Spike strips in a car chase", true) T.slide("Car chases", 100)
    T.later(function() if T.need("call") then T.need("close")() end end)
  end
  local function look() T.set("nextTick", 0) T.till(2000, function() return T.get("nextTick") > 0 end) T.wait(30) end
  local function chase(age)
    if T.need("call") then T.need("close")() end
    if T.need("arrest") then T.need("arrest").stop() end
    w.things, w.gone, w.burst, w.cars, w.seen, w.none, w.turn, w.speed, w.road = {}, 0, {}, {}, nil, nil, nil, nil, nil
    mine = mine or C.car() C.sit(C.me(), mine) C.put(C.me(), 0, 0) C.put(mine, 0, 0)
    C.luck(0) T.press("Call me now") c = T.need("call") s = c and c.suspect
    if not (c and c.car) then return T.fail("a car chase", T.notices()) end
    C.put(s, 30, 0) C.put(c.car, 30, 0) c.started = vh.ticks() - (age or 61000) return c
  end
  local function at(x) C.put(s, x, 0) C.put(c.car, x, 0) C.put(C.me(), x - 30, 0) C.put(mine, x - 30, 0) look() end
  local function placed() return T.get("x", "=spikes") end
  local function begin() M.begin() T.till(1500, function() local o = placed() return not o or o.state ~= "search" end) return placed() end
  local case = C.outside

  case("spikes: a place along the road", function()
    street()
    local way = {x = 1, y = 0}
    local p = P.find({x = 0, y = 0, z = 5}, way, {})
    T.ok("straight on: a place 100 to 200 m ahead", p ~= nil and p.on >= 100 and p.on <= 200 and p.at.x >= 100, p and p.on)
    T.ok("on the right half, two strips, and more than three metres stay open", p and p.strips == 2 and p.at.y < 0 and p.at.y > -4 and p.wide - 2 * P.ONE > 3, p and string.format("%.1f of %.1f", p.at.y, p.wide))
    w.half = 2 local q = P.find({x = 0, y = 0, z = 5}, way, {}) T.ok("a narrow road: only one strip", q and q.strips == 1) T.ok("and none at all where three metres have to stay open", P.find({x = 0, y = 0, z = 5}, way, {free = 3}) == nil)
    w.half = 10 T.ok("a broad square is no road for it", P.find({x = 0, y = 0, z = 5}, way, {}) == nil) w.half = 4
    -- A quarter of a circle, radius 80 m, then straight on north: the old way looked straight ahead and found nothing there.
    local on = math.pi / 2 * 80
    w.road = function(v)
      if v.x > 60 and v.y > 78 then return {x = 140, y = math.max(80, v.y), z = 5}, 0 end
      if v.x > 60 then local a = math.atan(v.x - 60, 80 - v.y) return {x = 60 + math.sin(a) * 80, y = 80 - math.cos(a) * 80, z = 5}, -90 + math.deg(a) end
      return {x = v.x, y = 0, z = 5}, 90
    end
    T.fake("PATHFIND::IS_POINT_ON_ROAD", function(v) local r = w.road(v) return C.far(r, v) <= 4 end)
    q = P.find({x = 0, y = 0, z = 5}, way, {}) T.ok("round a bend: along the road, not straight ahead", #P.path > 5 and P.path[#P.path].y > 20, #P.path .. " points, y " .. (P.path[#P.path] and P.path[#P.path].y // 1))
    T.ok("in the bend itself nothing is laid, unless it is nearly straight", q == nil or q.on < 60 or q.on > 60 + on - 30, q and q.on)
    w.road = function(v) return {x = v.x, y = 0, z = v.x > 60 and 12 or 5}, 90 end local none, why = P.find({x = 0, y = 0, z = 5}, way, {}) T.ok("a bridge seven metres higher is another road", none == nil and why == "another height", why)
    -- a road that crosses at 125 m: the place before it, although the middle of the range lies behind it
    w.road = function(v) return {x = v.x, y = 0, z = 5}, math.abs(v.x - 125) < 1 and 0 or 90 end q = P.find({x = 0, y = 0, z = 5}, way, {least = 90}) T.ok("a crossing: rather the place before it", q ~= nil and q.on <= 101, q and q.on)
    w.road = function(v) if v.x > 70 then return nil end return {x = v.x, y = 0, z = 5}, 90 end T.ok("the road ends", P.find({x = 0, y = 0, z = 5}, way, {}) == nil)
  end)

  case("spikes: the wheels that go over it", function()
    street()
    local way, flat, ways = {x = 1, y = 0}, {}, {}
    T.fake("VEHICLE::IS_VEHICLE_TYRE_BURST", function(car, wheel) return flat[C.id(car) .. " " .. wheel] == true end) T.fake("VEHICLE::GET_VEHICLE_TYRES_CAN_BURST", function() return w.hard ~= true end)
    T.fake("VEHICLE::SET_VEHICLE_TYRE_BURST", function(car, wheel, rim) ways[#ways + 1] = wheel if rim or not w.rim then flat[C.id(car) .. " " .. wheel] = true end end)
    T.fakeVh("model_size", function() return {x = -1.0, y = -2.4, z = -0.7}, {x = 1.0, y = 2.4, z = 0.7} end)
    local p = P.find({x = 0, y = 0, z = 5}, way, {}) if not p then return T.fail("a place", "none") end
    local b = P.beyond(p) T.ok("the goal lies forty metres behind it, in the same lane", math.abs(b.x - p.at.x - 40) < 1 and math.abs(b.y - p.at.y) < 0.1, string.format("%.1f, %.1f", b.x, b.y))
    local car, wheels = C.car(), {}
    C.put(car, 0, -1.0) for _, q in ipairs(P.wheels(car)) do wheels[q.id] = q end
    T.ok("four wheels: front and back, left and right", wheels[0].x > 1 and wheels[1].x > 1 and wheels[4].x < -1 and wheels[5].x < -1 and wheels[0].y > -0.5 and wheels[1].y < -1.5 and wheels[4].y > -0.5 and wheels[5].y < -1.5)
    w.order, w.things = {}, {} local own = P.find({x = 0, y = 0, z = 5}, way, {}) own.strips = 1 local laid vh.after(0, function() laid = P.lay(own) end) T.till(2000, function() return laid end)
    T.ok("made 0.3 m above the road, onto the ground, and frozen last", #w.things == 1 and math.abs(C.at(w.things[1]).z - own.at.z - 0.3) < 0.01 and table.concat(w.order, " ") == "ground freeze", table.concat(w.order, " ")) P.lift(own)
    C.put(car, 0, -1.2) P.aim(p, car) T.ok("it is laid in the lane they drive in", math.abs(p.at.y + 1.2) < 0.01, p.at.y) C.put(car, 0, 2.5) P.aim(p, car) T.ok("not on the other half", math.abs(p.at.y + 1.2) < 0.01, p.at.y)
    p.free = 3 C.put(car, 0, -0.6) P.aim(p, car) T.ok("and not where no gap would stay", math.abs(p.at.y + 1.2) < 0.01, p.at.y)
    -- y: beside the road's middle; who: the cars it is meant for; back: they come from the other side; self: the strip pierces by itself
    local function over(y, o)
      o = o or {} flat, ways = {}, {}
      local q = P.find({x = 0, y = 0, z = 5}, way, {}) q.strips = 1 local s = o.back and -1 or 1
      C.put(car, q.at.x - 8 * s, y)
      local done vh.after(0, function() done = P.lay(q, false, o.nobody and {C.car()} or {car}) end) T.till(2000, function() return done end)
      for m = -8, 8 do C.put(car, q.at.x + m * s, y) if o.self and m == -1 then flat[C.id(car) .. " 1"] = true end T.wait(45) if o.lift and m == 4 then P.lift(q) end end
      T.wait(500) P.lift(q) table.sort(ways) return table.concat(ways, " ")
    end
    T.ok("straight over one strip: all four", over(-2) == "0 1 4 5", table.concat(ways, " ")) T.ok("half beside it: only the wheels that touch it", over(-0.4) == "1 5", table.concat(ways, " ")) T.ok("beside it: none", over(1.5) == "")
    T.ok("from the other side as well", over(-2, {back = true}) == "0 1 4 5", table.concat(ways, " ")) T.ok("somebody it is not meant for: none", over(-2, {nobody = true}) == "") T.ok("a tyre is flat already, by the strip itself: nothing is added", over(-2, {self = true}) == "", table.concat(ways, " "))
    T.ok("taken away behind them: what went over it still counts", over(-2, {lift = true}) == "0 1 4 5", table.concat(ways, " "))
    w.hard = true T.ok("tyres that cannot burst are left alone", over(-2) == "") w.hard = nil w.rim = true T.ok("the first way does nothing: down to the rim", over(-0.4) == "1 1 5 5", table.concat(ways, " "))
  end)

  case("spikes: laid late, hit, gone", function()
    street() chase(20000)
    look() T.ok("twenty seconds of a chase: no offer", T.get("ask", "=spikes") == nil) T.mark() T.press("Spike strip ahead") T.ok("and the row says why", T.told("after a minute") and placed() == nil, T.notices())
    c.started = vh.ticks() - 61000 look() T.ok("after a minute there is a key", T.get("ask", "=spikes") ~= nil)
    T.mark() local o = begin() T.ok("a point behind the place is their goal", o and o.state == "way" and T.called("TASK::TASK_VEHICLE_DRIVE_TO_COORD") == 1 and #w.things == 0, T.notices())
    if not o then return end
    local x = o.place.at.x
    at(x - 125) T.ok("six and a quarter seconds away: nothing lies there yet", #w.things == 0 and o.state == "way")
    at(x - 85) T.till(1500, function() return o.state == "down" end) T.ok("four seconds away: two strips", o.state == "down" and #w.things == 2 and c.spiked == true, o.state)
    T.mark() w.burst[C.id(c.car)] = 1 at(x + 1) T.ok("hit: said, and the strip is gone at once", T.told("a tyre is flat") and w.gone == 2 and placed() == nil and T.called("TASK::TASK_VEHICLE_DRIVE_WANDER") == 1, T.notices())
    T.mark() M.begin() T.ok("once in a chase", T.told("once in a chase"), T.notices())
    chase() o = begin() x = o.place.at.x at(x - 85) T.till(1500, function() return o.state == "down" end) T.mark() at(x + 8) T.ok("past it: taken away", w.gone == 2) w.warp = w.warp + 6500 look()
    T.ok("no tyre flat: missed, and the chase goes on", T.told("got past the strip") and T.need("call") == c and c.state == "driving", T.notices())
  end)

  case("spikes: when it is not laid, and who is protected", function()
    street() local o, x
    local function ready() chase() o = begin() x = o and o.place.at.x end
    local function not_laid(what, set, away) ready() T.mark() set() at(x - (away or 85)) T.wait(500) T.ok(what .. ": not laid, and the radio says so", #w.things == 0 and placed() == nil and T.told("no spike strip") and not c.spiked, T.notices()) end
    not_laid("you look right at it", function() w.seen = true w.speed = {[C.id(c.car)] = 9} end, 45)
    not_laid("somebody else is nearer", function() local o2 = C.car() C.put(o2, x + 40, 2) w.turn = {[C.id(o2)] = math.pi / 2} w.cars = {o2} end)
    not_laid("they are too near already", function() end, 40)
    not_laid("the things cannot be made", function() w.none = true end)
    T.mark() M.begin() T.ok("not at once again", T.told("a moment, please")) w.warp = w.warp + 21000 M.begin() T.ok("twenty seconds later there may be another try", placed() ~= nil)
    ready() local far = C.car() C.put(far, x + 60, 2) w.turn = {[C.id(far)] = -math.pi / 2} w.cars = {far} at(x - 85) T.till(1500, function() return o.state == "down" end) T.ok("somebody who drives away from it does not count", o.state == "down")
    T.mark() C.put(far, x + 25, 2) w.turn[C.id(far)] = math.pi / 2 at(x - 60) T.ok("a stranger comes near: gone at once", w.gone == 2 and T.told("somebody else came near"), T.notices())
    ready() at(x - 85) T.till(1500, function() return o.state == "down" end) w.warp = w.warp + 20500 T.mark() at(x - 80) T.ok("twenty seconds: gone", w.gone == 2 and placed() == nil)
  end)

  case("spikes: every end in the middle of it", function()
    street() local W = C.W()
    for _, e in ipairs({{"you die", function() C.dead(C.me()) look() C.dead(C.me(), true) end}, {"a mission begins", function() W.mission = true look() W.mission = nil end}, {"they get out", function() C.sit(s, nil) look() end},
      {"handed back", function() T.press("Give up this call") end}, {"a load", function() T.emit("player_spawned", {why = "load"}) end}, {"the mod stops", function() T.need("halt")("the mod stops") end}, {"switched off", function() T.toggle("Spike strips in a car chase", false) look() T.toggle("Spike strips in a car chase", true) end}}) do
      chase() local o = begin() at(o.place.at.x - 85) T.till(1500, function() return o.state == "down" end)
      T.ok(e[1] .. ": it lies there", #w.things == 2, #w.things) e[2]() T.wait(60) T.ok(e[1] .. ": gone", w.gone == 2 and placed() == nil, w.gone)
      chase() o = begin() C.put(C.me(), 0, 0) e[2]() T.wait(60) T.ok(e[1] .. ": also on the way there", placed() == nil and #w.things == 0)
    end
    chase() begin() T.fakeVh("mission", function() return false end) T.toggle("Spike strips in a car chase", false) T.mark() M.tick(c, s, C.me(), 30, vh.ticks())
    T.ok("switched off on the way there: they drive on", placed() == nil and T.called("TASK::TASK_VEHICLE_DRIVE_WANDER") == 1) T.toggle("Spike strips in a car chase", true)
  end)
end

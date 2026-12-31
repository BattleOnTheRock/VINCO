-- Test of block.lua (docs/mod-tests.md): half a roadblock ahead of the car you chase. test.lua runs it.
return function(T, C)
  local H, M, P, w, c, s, mine
  local HEAD = -math.pi / 2                       -- they drive along x
  local case = C.outside
  local function street()
    C.town()
    H = T.need("H") M = H.block P = H.spikes.P
    w = {warp = 0, burst = {}, things = {}, cars = {}, mine = {}, gone = {}, half = 4, drives = {}, froze = {}}
    local ticks = vh.ticks
    T.fakeVh("ticks", function() return ticks() + w.warp end)
    T.fakeVh("road_near", function(p) return {x = p.x, y = 0, z = 5}, 90 end)
    T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) return math.abs(p.y) <= w.half end)
    T.fake("ENTITY::GET_ENTITY_HEADING", function(e) return w.turn and w.turn[C.id(e)] or HEAD end)
    T.fake("ENTITY::GET_ENTITY_SPEED", function(e) return w.speed and w.speed[C.id(e)] or 20 end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) w.froze[C.id(e)] = on end)
    T.fake("VEHICLE::IS_VEHICLE_TYRE_BURST", function(car, wheel) return w.burst[C.id(car)] == wheel end)
    T.fake("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", true)
    T.fake("TASK::TASK_VEHICLE_DRIVE_TO_COORD", function(who, car, to, v) w.drives[C.id(who)] = {to = to, v = v} end)
    T.fake("TASK::TASK_VEHICLE_DRIVE_WANDER", function(who) w.drives[C.id(who)] = "wanders" end)
    T.fake("VEHICLE::BRING_VEHICLE_TO_HALT", function(car) w.halted = C.id(car) end)
    T.fakeVh("nearby_vehicles", function() return w.cars end)
    T.fakeVh("world_to_screen", function(x) if w.seen then return 0.5, 0.5 end end) T.fakeVh("ray", function() return nil end)
    local del, free = vh.delete, vh.release
    T.fakeVh("spawn_object", function(_, at) if w.none then return nil end local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), at, 0) w.things[#w.things + 1] = {e = e, at = at} return e end)
    local make = vh.spawn_vehicle
    T.fakeVh("spawn_vehicle", function(key, at, h) if w.nocar then return nil end local e = make(key, at, h) if e then w.unit, w.unitAt, w.unitWay = e, at, h end return e end)
    T.fakeVh("delete", function(e) w.gone[C.id(e)] = "deleted" return del(e) end)
    T.fakeVh("release", function(e) w.gone[C.id(e)] = w.gone[C.id(e)] or "released" return free(e) end)
    T.toggle("Roadblocks in a car chase", true) T.toggle("Spike strips in a car chase", true) T.slide("Car chases", 100)
    T.later(function() M.over("the test is over", true) if T.need("call") then T.need("close")() end end)
  end
  local function look() T.set("nextTick", 0) T.till(2000, function() return T.get("nextTick") > 0 end) T.wait(30) end
  local function chase(age)
    if T.need("call") then T.need("close")() end
    if T.need("arrest") then T.need("arrest").stop() end
    w.things, w.cars, w.gone, w.drives, w.burst, w.froze, w.seen, w.none, w.nocar, w.turn, w.speed, w.halted, w.unit = {}, {}, {}, {}, {}, {}, nil, nil, nil, nil, nil, nil, nil
    mine = mine or C.car() C.sit(C.me(), mine) C.put(C.me(), 0, 0) C.put(mine, 0, 0)
    C.luck(0) T.press("Call me now") c = T.need("call") s = c and c.suspect
    if not (c and c.car) then return T.fail("a car chase", T.notices()) end
    C.put(s, 30, 0) C.put(c.car, 30, 0) c.started = vh.ticks() - (age or 20000) return c
  end
  local function at(x) C.put(s, x, 0) C.put(c.car, x, 0) C.put(C.me(), x - 30, 0) C.put(mine, x - 30, 0) look() end
  local function placed() return T.get("x", "=block") end
  local function begin() w.unit = nil T.mark() T.set("log", function(t, ...) w.log = string.format(t, ...) end, "=block") M.begin() T.till(4000, function() local o = placed() return not o or o.state == "up" end) return placed() end
  local function dice(v) C.luck(v / 100) end

  case("block: what stands where", function()
    street()
    local place = P.find({x = 0, y = 0, z = 5}, {x = 1, y = 0}, {least = 120, most = 200, free = 5.4})
    T.ok("a place 120 to 200 m ahead", place ~= nil and place.on >= 120 and place.on <= 200, place and place.on) if not place then return end
    local f = M.shape(place)
    T.ok("the car on the right half, slanted", f.car.y < -1.5 and math.abs(math.deg(f.heading) + 90 - 22) < 1, string.format("%.1f, %.0f degrees", f.car.y, math.deg(f.heading)))
    T.ok("more than three metres stay open, and their way leads through the middle of it", f.free >= 3.2 and f.open.y > 0.5 and f.open.y < 4, string.format("%.1f m, middle %.1f", f.free, f.open.y))
    local bad = 0 for _, p in ipairs(f.cones) do if p.y > -place.right + 3.8 + 0.3 or p.y < -place.right - 0.1 then bad = bad + 1 end end
    T.ok("six cones, and none of them on the open half", #f.cones == 6 and bad == 0, #f.cones .. ", " .. bad .. " wrong")
    w.half = 3 T.ok("a road of six metres is too narrow: none", P.find({x = 0, y = 0, z = 5}, {x = 1, y = 0}, {least = 120, most = 200, free = 5.4}) == nil)
  end)

  case("block: built, passed, gone", function()
    street() chase()
    local o = begin() T.ok("up: one patrol car and six cones", o and o.state == "up" and #w.things == 6 and w.unit ~= nil, tostring(w.log) .. " " .. T.notices()) if not o then return end
    local unit = C.id(w.unit)
    T.ok("the car is held fast, and an officer sits in it", w.froze[unit] == true and o.who ~= nil) T.ok("once in a chase", M.why(c, vh.ticks()) ~= nil and c.blocked == true)
    T.ok("no spike strip of its own meanwhile", H.spikes.why({state = "driving", car = c.car, started = vh.ticks() - 90000}, vh.ticks()) == "it is on its way")
    local x = o.place.at.x
    dice(50) at(x - 60)
    local d = w.drives[C.id(s)] T.ok("they brake, and the open half is their goal", o.does == "brakes" and type(d) == "table" and d.v == 9.0 and d.to.y > 0.5 and T.told("slow down"), tostring(o.does))
    at(x + 10) T.ok("through: they drive on as before", o.state == "through" and w.drives[C.id(s)] == "wanders")
    w.warp = w.warp + 8000 look() T.ok("eight seconds later it still stands", placed() ~= nil and next(w.gone) == nil)
    w.warp = w.warp + 3000 look()
    local left = 0 for _, t in ipairs(w.things) do if w.gone[C.id(t.e)] ~= "deleted" then left = left + 1 end end
    T.ok("after ten seconds: every cone is gone", placed() == nil and left == 0, left .. " left")
    T.ok("the car is set free first, then its officer drives it away", w.froze[unit] == false and w.gone[unit] == "released" and w.drives[C.id(o.unit or w.unit)] == nil, tostring(w.gone[unit]))
  end)

  case("block: they give up, swerve, or never come", function()
    street() chase() local o = begin() if not o then return T.fail("no roadblock", T.notices()) end
    local x = o.place.at.x dice(10) at(x - 60) T.ok("they give up: the car is brought to a halt", o.does == "gives" and w.halted == C.id(c.car)) w.speed = {[C.id(c.car)] = 0.5}
    local called = T.called("TASK::TASK_LEAVE_ANY_VEHICLE") look() look() T.ok("and get out", T.called("TASK::TASK_LEAVE_ANY_VEHICLE") > called)
    C.sit(s, nil) look() T.ok("out of the car: the roadblock goes, the chase goes on on foot", placed() == nil and T.need("call") and T.need("call").state == "running")
    chase() o = begin() if not o then return T.fail("no second roadblock", T.notices()) end
    dice(90) at(o.place.at.x - 60) T.ok("they swerve past it fast", o.does == "swerves" and w.drives[C.id(s)].v == 18.0)
    chase() o = begin() if not o then return T.fail("no third roadblock", T.notices()) end
    w.warp = w.warp + 61000 look() T.ok("a minute, and they never came: gone", placed() == nil and w.unit and w.gone[C.id(w.unit)] ~= nil)
  end)

  case("block: the others are led past", function()
    street() chase() local o = begin() if not o then return T.fail("no roadblock", T.notices()) end
    local x, people = o.place.at.x, {}
    for i = 1, 8 do local car, who = C.traffic(x - 10 - i * 5, -2) people[i] = {car = car, who = who} w.cars[i] = car end
    local back, driver = C.traffic(x - 20, 2) w.cars[9] = back w.turn = {[C.id(back)] = -HEAD}
    local story, one = C.traffic(x - 12, -2) w.cars[10] = story T.fakeVh("story_person", function(p) return p == one end)
    at(x - 120) w.warp = w.warp + 1100 look()
    local led = 0 for _, p in ipairs(people) do local d = w.drives[C.id(p.who)] if type(d) == "table" and d.v == 6.0 and d.to.y > 0.5 then led = led + 1 end end
    T.ok("six at the most, slowly and over the open half", led == 6, led) T.ok("who comes the other way drives as they like", w.drives[C.id(driver)] == nil) T.ok("nobody of the story is touched", w.drives[C.id(one)] == nil)
    local first for _, p in ipairs(people) do if type(w.drives[C.id(p.who)]) == "table" then first = p break end end
    C.put(first.car, x + 20, 0) w.warp = w.warp + 1100 look() T.ok("past it: free again", w.drives[C.id(first.who)] == "wanders")
    M.over("the test") local held = 0 for _, p in ipairs(people) do if type(w.drives[C.id(p.who)]) == "table" then held = held + 1 end end T.ok("and with the end everybody is", held == 0, held)
  end)

  case("block: the strip on the open half", function()
    street() chase(61000) local o = begin() if not o then return T.fail("no roadblock", T.notices()) end
    local x = o.place.at.x dice(90) at(x - 65) at(x - 62) T.till(1500, function() return o.strip and o.strip.set end)
    T.ok("a minute into the chase, nobody else near: one strip on the open half", o.strip ~= nil and #w.things == 7 and o.strip.at.y > 0 and c.spiked == true, o.strip and #w.things)
    w.burst[C.id(c.car)] = 0 look() T.ok("a tyre is flat: said, and it is gone at once", o.hit == true and o.strip.over == true and T.told("a tyre is flat"), T.notices())
    chase(61000) o = begin() if not o then return T.fail("no second roadblock", T.notices()) end
    x = o.place.at.x local other = C.traffic(x - 25, 3) w.cars[1] = other w.turn = {[C.id(other)] = HEAD} dice(90) at(x - 65) look() T.ok("somebody else near: no strip", o.strip == nil and #w.things == 6)
    chase(20000) o = begin() if not o then return T.fail("no third roadblock", T.notices()) end
    dice(90) at(o.place.at.x - 65) look() T.ok("twenty seconds into the chase: no strip either", o.strip == nil and c.spiked ~= true)
  end)

  case("block: when not, and everything that ends it", function()
    street() chase() w.seen = true T.ok("you look right at it: none", (function() C.put(C.me(), 130, 0) C.put(mine, 130, 0) begin() return placed() == nil and #w.things == 0 and w.unit == nil end)(), T.notices())
    chase() T.fakeVh("nearby_vehicles", function() return w.cars end) local there = C.traffic(150, -2) for x = 120, 200, 5 do w.cars[#w.cars + 1] = C.traffic(x, -2) end
    w.speed = {} for _, v in ipairs(w.cars) do w.speed[C.id(v)] = 0 end
    begin() T.ok("somebody stands there: none, nothing left behind", placed() == nil and w.unit == nil and T.told("does not suit"), T.notices()) T.ok("another try later", M.why(c, vh.ticks()) == "a moment, please")
    chase() for x = 120, 200, 5 do w.cars[#w.cars + 1] = C.traffic(x, -2) end local passing = w.cars vh.after(1500, function() if w.cars == passing then w.cars = {} end end)
    local parked = C.traffic(0, 0) w.speed = {[C.id(parked)] = 0} local look_ = M.shape M.shape = function(place) local f = look_(place) C.put(parked, f.car.x + 1, f.car.y - 4) return f end T.later(function() M.shape = look_ end)
    w.cars[#w.cars + 1] = parked vh.after(1600, function() if #w.cars == 0 then w.cars = {parked} end end)
    local built = begin() T.ok("cars that only drive past: waited for, then it is built", built ~= nil and built.state == "up", T.notices()) M.over("the test")
    chase() T.set("PATIENCE", 1200, "=block") for x = 120, 200, 5 do w.cars[#w.cars + 1] = C.traffic(x, -2) end begin() T.ok("no gap in the traffic: none", placed() == nil and w.unit == nil and T.told("does not suit"), T.notices()) T.set("PATIENCE", 6000, "=block")
    chase() w.nocar = true begin() T.ok("no car can be made: none", placed() == nil and #w.things == 0, T.notices())
    chase() w.none = true local o = begin() T.ok("without cones the car still stands", o ~= nil and w.unit ~= nil) M.over("the test")
    for _, e in ipairs({{"player_died", {}}, {"player_spawned", {}}}) do
      chase() o = begin() if o then T.emit(e[1], e[2]) T.wait(60) T.ok(e[1] .. ": all gone at once, nobody drives away", placed() == nil and w.gone[C.id(w.unit)] == "deleted", tostring(w.gone[C.id(w.unit)])) else T.fail("no roadblock", T.notices()) end
      T.set("onDuty", true)
    end
    chase() o = begin() if o then T.fakeVh("mission", function() return true end) M.tick(c, s, C.me(), 30, vh.ticks()) T.ok("a mission begins: gone", placed() == nil) T.fakeVh("mission", function() return false end) end
    chase() o = begin() if o then T.need("close")() T.ok("the end of the call takes it away", placed() == nil and T.need("call") == nil) end
    for _, e in ipairs({{"far away", function() C.put(C.me(), -300, 0) end}, {"switched off", function() T.toggle("Roadblocks in a car chase", false) end}}) do
      chase() o = begin() if o then e[2]() M.tick(c, s, C.me(), 30, vh.ticks()) T.ok(e[1] .. ": gone, and they drive on instead of stopping there", placed() == nil and w.drives[C.id(s)] == "wanders", tostring(w.drives[C.id(s)])) else T.fail("no roadblock", T.notices()) end
      T.toggle("Roadblocks in a car chase", true)
    end
    chase() o = begin() if o then
      local unit = w.unit C.sit(o.who.ped, nil) C.sit(C.me(), unit) M.over("the test")
      T.ok("you sit in its patrol car: it stays yours and can drive", placed() == nil and w.gone[C.id(unit)] == "released" and w.froze[C.id(unit)] == false, tostring(w.gone[C.id(unit)]))
      C.sit(C.me(), mine) vh.delete(unit)
    end
    chase() T.toggle("Roadblocks in a car chase", false) T.mark() M.begin() T.ok("switched off", placed() == nil and T.told("switched off"), T.notices()) T.toggle("Roadblocks in a car chase", true)
    C.sit(s, nil) look() T.mark() M.begin() T.ok("on foot: only in a car chase", placed() == nil and T.told("only in a car chase"), T.notices())
  end)
end

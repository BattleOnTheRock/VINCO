-- City services in the real game, the tow service (questions 945 and 971 to 979 of the rounds). They measure and do not only look: distance and height of a car on
-- the hook, each second for a minute, and which way the game's own tow truck drives, if any. Nothing is paid, everything that was made is deleted.
-- What they find belongs into hook.lua (GAP, LIFT) and truck.lua (BED).
return function(T)
  local function file(name) return vh.read_file("better-life/parts/city-services/" .. name) or vh.read_file("parts/city-services/" .. name) or vh.read_file(name) end
  local K = load(file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  local n = K.n
  local DRIVER, TOWTRUCK = "s_m_x_aa_towtruckdriver_00", 0x3F0D910B190DB6FC
  local CALM = 786603
  local function H() return T.need("H", "=tow") end
  local function try(name, ...) local ok, v = pcall(n, name, ...) if ok then return v end end
  local function num(v) return type(v) == "number" and string.format("%.2f", v) or "?" end
  local function word(v) if v == nil then return "?" end return v and "yes" or "no" end
  local function speed(e) return tonumber(try("ENTITY::GET_ENTITY_SPEED", e)) or 0 end
  local function height(e) return tonumber(try("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", e, false)) end
  local function wheel(car) return T.need("wheels", "=crew").ready(car, nil) end

  -- A picture of a whole vehicle from the side, 11 m away, or from behind.
  local cam
  local function side(e, name, behind)
    if not K.there(e) then return end
    local c, h = K.pos(e), n("ENTITY::GET_ENTITY_HEADING", e) or 0
    local a = behind and h - math.pi / 2 or h
    if not cam then
      cam = n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
      T.later(function() if cam then n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) n("CAM::DESTROY_CAM", cam, false) cam = nil end end)
    end
    n("CAM::SET_CAM_ACTIVE", cam, true) n("CAM::SET_CAM_FOV", cam, 55.0)
    n("CAM::SET_CAM_COORD", cam, {x = c.x + math.cos(a) * 11 + math.sin(h) * 3, y = c.y + math.sin(a) * 11 - math.cos(h) * 3, z = c.z + 1.6}, false)
    n("CAM::POINT_CAM_AT_COORD", cam, {x = c.x + math.sin(h) * 3, y = c.y - math.cos(h) * 3, z = c.z})
    n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    T.wait(200) T.shot(name)
    n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0)
  end
  local function road(near, far)                 -- a lane near you, and which way it runs
    local home = K.pos(K.me())
    local at, way = T.need("start", "=crew")({goal = function() return home end}, near, far)
    return at, way, home
  end
  local function ahead(at, way, m) return {x = at.x - math.sin(way) * m, y = at.y + math.cos(way) * m, z = at.z} end
  local function kept(e) if e and e ~= 0 then T.later(function() if K.there(e) then vh.delete(e) end end) return e end end
  local function vehicle(model, at, way, up)
    local key = type(model) == "number" and model or vh.find_model(model)
    local car = key and kept(vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + (up or 0.6)}, way))
    if car then n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true) end
    return car
  end
  local function driver(at, car, way)
    local who = vh.find_model(DRIVER)
    local p = who and kept(vh.spawn_ped(who, {x = at.x + 3, y = at.y + 3, z = at.z + 0.6}, way or 0.0))
    if not p then return end
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", p, true, true)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
    if car then n("PED::SET_PED_INTO_VEHICLE", p, car, -1) end
    return p
  end
  local function wander(p, car, v) n("TASK::TASK_VEHICLE_DRIVE_WANDER", p, car, v or 12.0, CALM, false) end

  -- ---------------------------------------------------------------- 971 to 973: a minute with a car on the hook
  local function minute(name, model, lies)
    K.real("for real: " .. name, function(me)
      local hook, truckOf = H().hook, H().truck
      local at, way = road(8, 60)
      if not at then return T.skip(name, "no road near you") end
      local look = truckOf.way().cars[1]
      local truck = vehicle(look[1], at, way)
      if not truck then return T.skip(name, "the truck could not be made") end
      if look[2] then try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", truck, look[2]) end
      T.need("wheels", "=crew").down(truck, at, way)
      truckOf.bed(truck)
      local back = ahead(at, way, -13)
      local car = vehicle(model, back, way)
      if not car then return T.skip(name, "no " .. model) end
      n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false) T.wait(600)
      if lies then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", car, {x = back.x, y = back.y, z = back.z + 1.4}, false, false, false, 0.0) n("ENTITY::SET_ENTITY_ROTATION", car, {x = 0.0, y = math.pi * 0.95, z = way}, 2, true) T.wait(2500) end
      T.value(name .. ": sizes", string.format("%s %.1f m long, its middle %s m over the road, upright %s; the truck's middle %s m", model, hook.box(car).high.y - hook.box(car).low.y, num(height(car)), num(try("ENTITY::GET_ENTITY_UPRIGHT_VALUE", car)), num(height(truck))))
      local p = driver(at, nil, way)
      if not p then return T.skip(name, "no driver") end
      side(car, "tow-" .. model .. (lies and "-over" or "") .. "-before")
      local side_, far = hook.side(truck, car)
      T.value(name .. ": where it lies", string.format("%s, %.1f m", side_, far))
      local deck = truckOf.deck(truck)
      local ok, why = hook.draw(truck, car, {deck = deck, on = function() return K.there(truck) end})
      if not ok then return T.game(name .. ": pulled to the hook", false, tostring(why)) end
      local h h, why = hook.on(truck, car, {deck = deck})
      if not h then return T.game(name .. ": it can be fastened", false, tostring(why)) end
      T.later(function() hook.off(h) end)
      T.wait(500)
      local m = hook.measure(h)
      T.game(name .. ": it hangs there", m.on == true, string.format("%.2f m off its place", m.off))
      side(truck, "tow-" .. model .. (lies and "-over" or "") .. "-hooked") side(car, "tow-" .. model .. (lies and "-over" or "") .. "-behind", true)
      -- You ride along: what is far from you is not moved by the game as it is near you.
      n("PED::SET_PED_INTO_VEHICLE", p, truck, -1) n("PED::SET_PED_INTO_VEHICLE", me, truck, 0)
      T.later(function() if n("PED::GET_VEHICLE_PED_IS_USING", me, false) then n("PED::_WARP_PED_OUT_OF_VEHICLE", me) end end)
      T.wait(500) wander(p, truck)
      local rest, from, driven, worst, high, low, lost, bends, bad = height(truck) or 0, K.pos(truck), 0, 0, -9, 9, 0, 0, nil
      local lines = {}
      for s = 1, 60 do
        T.wait(1000)
        if not K.there(truck) or not K.there(car) then bad = "one of them is gone" break end
        m = hook.measure(h)
        local c = K.pos(truck) driven, from = driven + K.far(c, from), c
        worst, high, low = math.max(worst, m.off), math.max(high, (m.tall or rest) - rest), math.min(low, m.car or 9)
        bends = math.max(bends, math.deg(math.abs(h.turn))) if not m.on then lost = lost + 1 end
        lines[#lines + 1] = string.format("%d: %.1f m/s, %.2f off, truck %s, car %s, upright %s, bend %.0f", s, m.speed, m.off, num(m.tall), num(m.car), num(m.up), math.deg(h.turn))
        if s % 10 == 0 then T.value(name .. ": seconds " .. s - 9 .. " to " .. s, table.concat(lines, "; ")) lines = {} end
        if s == 8 or s == 25 or s == 45 then side(truck, "tow-" .. model .. (lies and "-over" or "") .. "-" .. s) end
        bad = hook.look(h, vh.ticks()) if bad then break end
      end
      T.value(name .. ": the minute", string.format("%.0f m driven, furthest off its place %.2f m, the truck rose %.2f m at most, the car's middle %.2f m over the road at the lowest, widest bend %.0f degrees, fastened anew %d times", driven, worst, high, low, bends, h.turns))
      T.game(name .. ": it drives with it", driven > 60, string.format("%.0f m", driven))
      T.game(name .. ": it hangs still for a minute", bad == nil and lost == 0 and worst < 0.6 and high < 0.8, bad or string.format("%.2f m off at most", worst))
      n("VEHICLE::BRING_VEHICLE_TO_HALT", truck, 5.0, 2, false, false) T.wait(3000)
      hook.off(h) T.wait(1500)
      T.game(name .. ": let go, it stands on its wheels", (tonumber(try("ENTITY::GET_ENTITY_UPRIGHT_VALUE", car)) or 0) > 0.8 and math.abs((height(car) or 9) - hook.box(car).tall) < 0.4, "upright " .. num(try("ENTITY::GET_ENTITY_UPRIGHT_VALUE", car)) .. ", " .. num(height(car)) .. " m")
      side(car, "tow-" .. model .. (lies and "-over" or "") .. "-down")
      T.look(name, "pictures tow-" .. model .. (lies and "-over" or "") .. "-...: one end up, the other wheels on the road, not in the truck, not in the air?")
    end, function() T.ok(name .. ": the hook can be asked", H().hook.on ~= nil and T.need("start", "=crew") ~= nil and T.need("wheels", "=crew") ~= nil) end)
  end
  minute("a small car on the hook", "sultan")
  minute("a large car on the hook", "bison3800")
  minute("an overturned car on the hook", "sultan", true)

  -- ---------------------------------------------------------------- 976 to 978: the whole way, as you see it
  local function follow(id)                      -- what was said about it
    local seen = {}
    local on = vh.on("service_state", function(_, v) if type(v) == "table" and tostring(v.id):sub(1, #id) == id then seen[#seen + 1] = tostring(v.id):sub(#id + 1) .. v.state .. (v.text and " (" .. tostring(v.text) .. ")" or "") seen[v.id .. v.state] = true end end)
    T.later(function() vh.off(on) end)
    return seen
  end
  local function ready()
    local cfg = T.need("cfg") cfg.crews, cfg.towing, cfg.roadclear = true, true, true
    T.later(function() H().tow.stop("the test is over", false, true) T.need("service").stop() for k in pairs(cfg) do cfg[k] = nil end end)
  end
  local function broken(model, metres)           -- a car that does not go on, in the lane
    local at, way = road(metres or 8, 70)
    local car = at and vehicle(model, at, way)
    if not car then return end
    local stands = T.need("wheels", "=crew").down(car, at, way)      -- waits for the ground: without it the car fell through the road (2026-12-31)
    n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", car, 0.2) T.wait(800)
    T.till(8000, function() return (n("ENTITY::GET_ENTITY_SPEED", car) or 0) < 0.2 end)      -- it still rolled in the run of 2026-12-31, and was refused
    T.log("broken car", string.format("%.1f %.1f %.1f, on its wheels %s, there %s", at.x, at.y, at.z, tostring(stands), tostring(K.there(car))))
    return car, at
  end
  -- The way to the hook and off, whoever asked; pictures of each step.
  local function whole(id, name, seen, car)
    local shots = {}
    local h = H().hook
    local over = T.till(200000, function()
      if h.count() > 0 and not shots.hook then shots.hook = true side(car, name .. "-hook") end
      if seen[id .. "towing"] and not shots.off then shots.off = vh.ticks() side(car, name .. "-off") end
      if shots.off and vh.ticks() - shots.off > 6000 and not shots.on then shots.on = true if K.there(car) then side(car, name .. "-driving") end end
      return seen[id .. "delivered"] or seen[id .. "none"] or seen[id .. "gone"] or seen[id .. "waiting"] and shots.hook
    end)
    T.value(name .. ": its steps", table.concat(seen, ", "))
    return over and seen[id .. "delivered"] == true, shots
  end
  K.real("for real: somebody's broken car is taken away", function(me)
    ready()
    local car, at = broken("sultan")
    if not car then return T.skip("somebody's broken car", "no road near you") end
    local spot = K.spot(4) if spot then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = at.x + 6, y = at.y + 3, z = at.z + 1}, false, false, false, 0.0) end
    local seen = follow("towreal")
    vh.emit("service_ask", {id = "towreal", from = "a test", kind = "tow", car = tostring(car), to = "asker", lent = true, at = K.pos(car)})
    T.till(4000, function() return #seen > 0 end)
    if seen["towrealnone"] then return T.skip("somebody's broken car", table.concat(seen, ", ")) end
    local ok, shots = whole("towreal", "tow-whole", seen, car)
    T.game("the tow truck hooks it up", shots.hook == true, table.concat(seen, ", "))
    T.game("and is gone with it", ok, table.concat(seen, ", "))
    T.look("a car is towed", "pictures tow-whole-...: does it look like a tow, from the hook to the first metres?")
  end, function() T.ok("the tow service can be asked", H().tow.ask ~= nil) end)
  -- The player saw it on 2026-12-31: the car was on the truck already when the fire engine came.
  K.real("for real: it burns: first the fire service, then the tow truck", function(me)
    ready()
    local F = H().fire
    local car, at = broken("sultan", 14)
    if not car or not F or not F.at then return T.skip("first the fire service", "no road near you") end
    T.keep(T.need("cfg")) T.need("cfg").fire = true
    local seen, fire = follow("hotreal"), {x = at.x + 2.6, y = at.y, z = at.z}
    local function lights() n("FIRE::START_SCRIPT_FIRE", fire, 25.0, 0, 1.0, 0) end
    lights() T.wait(1500)
    T.later(function() F.stop() n("FIRE::STOP_FIRE_IN_RANGE", fire, 8.0) end)
    vh.emit("service_ask", {id = "hotreal", from = "a test", kind = "tow", car = tostring(car), to = "asker", lent = true, at = K.pos(car)})
    local since, lit, engine, truck = vh.ticks(), 0, nil, nil
    T.till(170000, function()
      local j, now = F.job(), vh.ticks()
      if j and j.unit and j.unit.state == "working" and not engine then engine = now T.shot("fire-first") end
      if not engine and now - since < 120000 and now - lit > 2500 then lit = now if F.at(K.pos(car), car) ~= "it burns" then lights() end end      -- a wet road puts it out
      if seen["hotrealcoming"] and not truck then truck = now T.shot("then-the-truck") end
      return truck or seen["hotrealnone"]
    end)
    local function s(t) return t and string.format("%.0f s", (t - since) / 1000) or "never" end
    T.value("it burns: who came when", "fire engine at work " .. s(engine) .. ", tow truck sent " .. s(truck) .. ": " .. table.concat(seen, ", "))
    T.game("the fire engine worked before the tow truck was sent", engine ~= nil and (truck == nil or truck > engine), s(engine) .. " / " .. s(truck))
    T.game("and the tow truck comes after it", truck ~= nil, table.concat(seen, ", "))
  end, function() T.ok("the fire service can be asked", H().fire ~= nil and H().fire.at ~= nil) end)
  K.real("for real: the police have the road cleared", function(me)
    ready()
    local one, at = broken("sultan")
    if not one then return T.skip("the road is cleared", "no road near you") end
    local _, way = road(8, 70)
    local two = vehicle("stanier", ahead(at, way or 0, -9), way or 0) if two then T.need("wheels", "=crew").down(two, ahead(at, way or 0, -9), way or 0) n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", two, 0.2) end T.wait(800)
    local list = H().tow.blocking(at)
    T.value("cars that block the road", #list)
    T.game("both are found", #list >= 2, tostring(#list))
    for _, c in ipairs(list) do if c.car ~= one and c.car ~= two then return T.skip("the road is cleared", "another broken car stands here") end end
    local seen = follow("clearreal")
    vh.emit("service_ask", {id = "clearreal", from = "a test", kind = "tow", clear = true, at = at})
    whole("clearreal:1", "tow-clear", seen, one)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, K.pos(me), false, false, false, 0.0)
    T.till(40000, function() return seen["clearrealgone"] end)
    T.value("the road: its steps", table.concat(seen, ", "))
    T.game("the first went with a truck, or waits until nobody looks", seen["clearreal:1delivered"] or seen["clearreal:1waiting"], table.concat(seen, ", "))
  end, function() T.ok("the road can be cleared", H().tow.blocking ~= nil and H().tow.clear ~= nil) end)
  K.real("for real: fetched when nobody looks", function(me)
    ready()
    local car, at = broken("sultan", 45)
    if not car then return T.skip("fetched when nobody looks", "no road near you") end
    local tow, was = H().tow, K.pos(car)
    local seen = follow("unseen")
    -- Straight onto the list of those that go unseen: the hook is held to fail.
    local hook = H().hook local draw, put = hook.draw, hook.put
    T.later(function() hook.draw, hook.put = draw, put end)
    hook.draw = function() return nil, "the test says no" end hook.put = hook.draw
    vh.emit("service_ask", {id = "unseen", from = "a test", kind = "tow", car = tostring(car), to = "asker", lent = true, at = was})
    T.till(150000, function() return seen["unseenwaiting"] and seen["unseenhere"] or seen["unseennone"] end)
    if not seen["unseenhere"] then return T.skip("fetched when nobody looks", table.concat(seen, ", ")) end
    local c, m = K.pos(car), K.pos(me)
    -- the camera does not come along when a figure is turned: it is put behind you afterwards, and kept there
    local function turn(way, ms)
      n("ENTITY::SET_ENTITY_HEADING", me, way)
      local till = vh.ticks() + ms
      while vh.ticks() < till and not seen["unseendelivered"] do n("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", 0.0, 0.0) T.wait(250) end
    end
    local there = math.atan(-(c.x - m.x), c.y - m.y)
    turn(there, 5000)
    T.game("while you look at it it stays", H().S.seen(c) and not seen["unseendelivered"], table.concat(seen, ", "))
    side(car, "tow-unseen-stays")
    turn(there + math.pi, 12000)
    T.game("you turn away: it is fetched", seen["unseendelivered"] ~= nil, table.concat(seen, ", ") .. "; seen: " .. word(H().S.seen(c)))
    T.value("the tow service afterwards", tow.text())
  end, function() T.ok("the hook can be held to fail", H().hook.draw ~= nil) end)

  -- ---------------------------------------------------------------- 979: the tow truck you see on the pickup that drives
  K.real("for real: the carrier under the real tow truck", function(me)
    local TITLE = "the carrier"
    local X, hook = H().truck, H().hook
    local at, way = road(8, 60)
    if not at then return T.skip(TITLE, "no road near you") end
    local car = vehicle("bison3800", at, way)
    local p = car and driver(at, car, way)
    if not p then return T.skip(TITLE, "it could not be made") end
    T.need("wheels", "=crew").down(car, at, way)
    local d, why = X.wrap(car, "towtruck", {})
    if not d then return T.skip(TITLE, tostring(why)) end
    T.later(function() X.unwrap(d, true) end)
    T.value("carrier: sizes", string.format("the truck is held %.2f m along, %.2f m up; its middle %s m over the road, alone %.2f", d.off.y, d.off.z, num(height(d.shell)), hook.box(d.shell).tall))
    side(d.shell, "carrier-stands") side(d.shell, "carrier-behind", true)
    local from = K.pos(d.shell)
    n("PED::SET_PED_INTO_VEHICLE", me, car, 0)
    T.later(function() if n("PED::GET_VEHICLE_PED_IS_USING", me, false) then n("PED::_WARP_PED_OUT_OF_VEHICLE", me) end end)
    T.wait(300) wander(p, car)
    local driven, last, worst, flat, slope, bad, lines = 0, from, 0, 9, 0, 0, {}
    for s = 1, 45 do
      T.wait(1000)
      if not K.there(car) or not K.there(d.shell) then bad = 99 break end
      local o = n("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", car, K.pos(d.shell))
      local off = math.sqrt((o.x - d.off.x) ^ 2 + (o.y - d.off.y) ^ 2 + (o.z - d.off.z) ^ 2)
      local c = K.pos(car) driven, last = driven + K.far(c, last), c
      local r = n("ENTITY::GET_ENTITY_ROTATION", car, 2)
      worst, flat, slope = math.max(worst, off), math.min(flat, height(d.shell) or 9), math.max(slope, math.deg(math.abs(r and r.x or 0)))
      if n("ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY", d.shell, car) ~= true then bad = bad + 1 end
      lines[#lines + 1] = string.format("%d: %.1f m/s, %.2f off, %s m over the road", s, speed(car), off, num(height(d.shell)))
      if s % 15 == 0 then T.value("carrier: seconds " .. s - 14 .. " to " .. s, table.concat(lines, "; ")) lines = {} end
      if s == 6 or s == 20 or s == 40 then side(d.shell, "carrier-" .. s) end
    end
    T.game("it drives", driven > 60, string.format("%.0f m in 45 s", driven))
    T.game("the tow truck stays on it", bad == 0 and worst < 0.5, string.format("%.2f m off at most, %.2f m over the road at the lowest, steepest road %.0f degrees", worst, flat, slope))
    T.look(TITLE, "pictures carrier-...: is the pickup unseen, are its people to be seen in the tow truck, do the wheels stand on the road (they do not turn), are the lights on?")
    n("VEHICLE::BRING_VEHICLE_TO_HALT", car, 5.0, 2, false, false) T.wait(3500)
    n("PED::_WARP_PED_OUT_OF_VEHICLE", me) T.wait(600)
    -- You get in: it is locked. You hit it: it becomes a truck that stands there.
    n("TASK::TASK_ENTER_VEHICLE", me, d.shell, 5000, 0, 1.5, 1) T.wait(5500)
    local using = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
    T.game("you cannot get in", using ~= d.shell, using and "you sit in something" or "you stand beside it")
    if using then n("PED::_WARP_PED_OUT_OF_VEHICLE", me) end
    local before = n("ENTITY::GET_ENTITY_HEALTH", d.shell)
    n("ENTITY::SET_ENTITY_HEALTH", d.shell, before - 50, nil, false, false) T.wait(300)
    T.game("a blow is noticed", X.hit(d) == true, tostring(before) .. " then " .. tostring(n("ENTITY::GET_ENTITY_HEALTH", d.shell)))
    vh.delete(p) vh.delete(car)
    local shell = d.shell X.unwrap(d) T.wait(1500)
    T.game("it stands there as a truck", K.there(shell) and math.abs((height(shell) or 9) - hook.box(shell).tall) < 0.5, num(height(shell)) .. " m over the road")
    side(shell, "carrier-parked")
  end, function() T.ok("the carrier can be asked", H().truck.wrap ~= nil and H().truck.unwrap ~= nil) end)

  -- ---------------------------------------------------------------- 945: a car on the bed of the real truck
  local function bare(at, way)              -- the real truck with this body, on its wheels
    local truck = vehicle(TOWTRUCK, at, way)
    if not truck then return end
    T.need("wheels", "=crew").down(truck, at, way) H().truck.bed(truck) T.wait(700)
    return truck
  end
  -- 946: the same heavy truck drives in one case and stands in another (2026-12-31: 90 m with a car on its bed; 0 m when the service sent it, with
  -- the handbrake on and asleep; the fire engine as well). One difference at a time, eight seconds each.
  K.real("for real: what keeps a heavy truck standing", function()
    local W = T.need("wheels", "=crew")
    local function put(p, car, seat) n("PED::SET_PED_INTO_VEHICLE", p, car, seat) end
    local function one(name, model, o)
      local at, way, home = road(o.near or 25, o.far or 90)
      if not at then return T.value("heavy: " .. name, "no road") end
      W.await(at, 4000, function() return false end)
      local car = vehicle(model, at, way) if not car then return T.value("heavy: " .. name, "not made") end
      local p, mate
      if not o.first then W.down(car, at, way) T.wait(400) end
      p = driver(at, car, way)
      if o.mate then T.wait(150) mate = driver(at, nil, way) if mate then put(mate, car, 0) end end
      if not p then vh.delete(car) return T.value("heavy: " .. name, "no driver") end
      if o.able then n("PED::SET_DRIVER_ABILITY", p, 1.0) n("PED::SET_DRIVER_AGGRESSIVENESS", p, 0.5) end
      if o.first then W.down(car, at, way) end
      local d = K.far(at, home)
      n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", p, car, {x = home.x, y = home.y, z = home.z}, o.fast or 12.0, 1, 0, o.style or CALM, 6.0, -1.0)
      if o.told then try("TASK::SET_DRIVE_TASK_DRIVING_STYLE", p, o.style or CALM) try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", p, o.fast or 12.0) end
      T.wait(8000)
      local far = K.there(car) and K.far(K.pos(car), at) or -1
      local more = ""
      if far < 5 and K.there(car) then              -- it stands: what makes it go?
        local function try_(what, f)
          if far >= 5 or not K.there(car) then return end
          f() T.wait(5000) far = K.there(car) and K.far(K.pos(car), at) or -1
          more = more .. string.format("; %s: %.0f m", what, far)
        end
        if mate then try_("without the second one", function() vh.delete(mate) mate = nil end) end
        try_("told to wander", function() wander(p, car, 12.0) end)
        try_("lifted and let fall", function() local c = K.pos(car) n("ENTITY::SET_ENTITY_COORDS", car, {x = c.x, y = c.y, z = c.z + 0.8}, false, false, false, false, -1.0) W.wake(car) wander(p, car, 12.0) end)
        try_("driver out and in again", function() n("PED::_WARP_PED_OUT_OF_VEHICLE", p) T.wait(500) put(p, car, -1) W.wake(car) wander(p, car, 12.0) end)
      end
      T.value("heavy: " .. name, string.format("%s from %.0f m: %.0f m in 8 s%s; %s; %s", model, d, K.there(car) and far or -1, more, W.ready(car, p), W.state(car, p)))
      if o.shot then side(car, "heavy-" .. o.shot) end
      if mate then vh.delete(mate) end vh.delete(p) if K.there(car) then vh.delete(car) end T.wait(500)
    end
    one("alone, near", "towtruck", {})
    one("the driver sits in it before it is set down", "towtruck", {first = true})
    one("with a second one in it", "towtruck", {mate = true, shot = "mate"})
    one("faster, and told so twice", "towtruck", {fast = 15.0, able = true, told = true})
    one("far away", "towtruck", {near = 100, far = 160})
    one("all of it, as the service does", "towtruck", {first = true, mate = true, fast = 15.0, able = true, told = true, near = 100, far = 160})
    one("fire engine, near", "firetruk2", {shot = "fire"})
    one("fire engine, far away", "firetruk2", {near = 100, far = 160})
    T.ok("the heavy trucks were measured", true)
  end)

  -- 950, 953: a truck whose body was changed did not drive off (2026-12-31, three out of three). Which way of changing it leaves it able to?
  K.real("for real: does a truck with a changed body drive", function()
    local X, W = H().truck, T.need("wheels", "=crew")
    for i, how in ipairs({"as it came", "all parts", "four parts", "all parts before it is set down", "all parts, set down again", "all parts, driver last"}) do
      local at, way, home = road(25, 90)
      local car = at and vehicle(TOWTRUCK, at, way)
      if car then
        local box, p = X.deck(car) == nil, nil
        if i == 4 then X.bed(car) end
        W.down(car, at, way) T.wait(400)
        if i ~= 6 then p = driver(at, car, way) end
        if i == 2 or i == 5 or i == 6 then X.bed(car) elseif i == 3 then X.bed(car, true) end
        T.wait(1000)
        if i == 5 then W.down(car, at, way) T.wait(400) end
        if i == 6 then p = driver(at, car, way) end
        local list = vh.vehicle_parts(car)
        side(car, "drive-" .. i)
        n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", p, car, {x = home.x, y = home.y, z = home.z}, 12.0, 1, 0, CALM, 6.0, -1.0)
        local far, t = 0, 0
        while t < 9000 and K.there(car) do T.wait(500) t = t + 500 far = math.max(far, K.far(K.pos(car), at)) end
        T.value("changed body, " .. how, string.format("%s, %.0f m in 9 s; read a second later: %s; %d parts; %s; %s", box and "a box" or "the bed", far, X.deck(car) and "the bed" or "a box", list and #list or -1, W.ready(car, p), W.state(car, p)))
        vh.delete(p) if K.there(car) then vh.delete(car) end T.wait(600)
      end
    end
    T.ok("the changed trucks were measured", true)
  end)

  -- 948, 949: the game draws lots for the body of the truck, mostly a closed box; X.bed makes the flat bed of it by the parts.
  K.real("for real: the body of the tow truck", function()
    local X = H().truck
    local at, way = road(25, 90)
    if not at then return T.skip("the body", "no road near you") end
    local boxes = 0
    for i = 1, 6 do
      local truck = vehicle(TOWTRUCK, at, way)
      if truck then
        T.need("wheels", "=crew").down(truck, at, way) T.wait(300)
        local box = X.deck(truck) == nil
        if box and boxes < 2 then side(truck, "body-" .. i .. "-box") end
        T.game("the body " .. i .. ": the flat bed", X.bed(truck) == true and X.deck(truck) ~= nil, box and "it came as a box" or "it came with the bed")
        if box then boxes = boxes + 1 T.wait(900) side(truck, "body-" .. i .. "-bed") end
        vh.delete(truck) T.wait(400)
      end
    end
    T.value("the body: boxes among six", boxes)
  end)

  K.real("for real: a car on the bed", function(me)
    local at, way, home = road(25, 90)
    if not at then return T.skip("on the bed", "no road near you") end
    local hook, X = H().hook, H().truck
    local truck = bare(at, way) if not truck then return T.skip("on the bed", "no truck") end
    local deck = X.deck(truck)
    if not deck then return T.game("on the bed: a flat bed", false) end
    local car = vehicle("sultan", ahead(at, way, -13), way) if not car then return T.skip("on the bed", "no car") end
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false) T.wait(500)
    local o = {deck = deck, on = function() return K.there(truck) and K.there(car) end}
    local shots = false T.later(function() shots = true end)
    vh.after(3800, function() if not shots then side(truck, "bed-winch-1") end end) vh.after(6500, function() if not shots then side(truck, "bed-winch-2") end end)
    local began = vh.ticks()
    local ok, why = hook.draw(truck, car, o)
    T.game("on the bed: winched up", ok == true, tostring(why or vh.ticks() - began .. " ms"))
    if not ok then return end
    local h h, why = hook.on(truck, car, o)
    if not h then return T.game("on the bed: fastened", false, tostring(why)) end
    T.later(function() hook.off(h) end) T.wait(500)
    side(truck, "bed-loaded") side(truck, "bed-loaded-behind", true)
    -- driven: by itself, with you beside it, and by the other order
    local p = driver(at, truck, way) if not p then return T.skip("on the bed", "no driver") end
    local function drive(name, secs, order, ride)
      if ride then n("PED::SET_PED_INTO_VEHICLE", me, truck, 0) T.wait(400) end
      order()
      local from, driven, worst, high, up, fast, bad = K.pos(truck), 0, 0, 0, 1, 0, nil
      local rest = height(truck) or 0
      for s = 1, secs do
        T.wait(1000)
        if not K.there(truck) or not K.there(car) then bad = "gone" break end
        local m, c = hook.measure(h), K.pos(truck)
        driven, from, worst, high, up, fast = driven + K.far(c, from), c, math.max(worst, m.off), math.max(high, (m.tall or rest) - rest), math.min(up, m.up or 1), math.max(fast, m.speed)
        if s == secs // 2 then side(truck, "bed-" .. name:gsub(" ", "-")) end
        bad = hook.look(h, vh.ticks()) if bad then break end
      end
      T.value("on the bed, " .. name, string.format("%.0f m in %d s, at most %.1f m/s, off its place %.2f m, truck rose %.2f m, upright %.2f%s; %s", driven, secs, fast, worst, high, up, bad and ", " .. bad or "", wheel(truck)))
      if ride then n("PED::_WARP_PED_OUT_OF_VEHICLE", me) end
      return driven, bad, worst
    end
    local function to() n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", p, truck, {x = home.x, y = home.y, z = home.z}, 12.0, 1, 0, CALM, 6.0, -1.0) end
    local far, bad, off = drive("to a place", 12, to)
    T.game("on the bed: it drives with it", far > 25, string.format("%.0f m", far))
    T.game("on the bed: it stands still on it", bad == nil and off < 0.8, bad or string.format("%.2f m", off))
    far = drive("wander", 20, function() wander(p, truck, 12.0) end)
    T.game("on the bed: and wherever it likes", far > 40, string.format("%.0f m", far))
    -- as the mod does it: to a place on the road. Only wandering about the truck stood still with you in it (31.12.)
    local on = vh.road_near(ahead(K.pos(truck), n("ENTITY::GET_ENTITY_HEADING", truck), 200), 120)
    far = drive("with you in it", 20, function() if on then n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", p, truck, {x = on.x, y = on.y, z = on.z}, 12.0, 1, 0, CALM, 6.0, -1.0) else to() end end, true)
    T.game("on the bed: with you in it", far > 15, string.format("%.0f m", far))
    n("VEHICLE::BRING_VEHICLE_TO_HALT", truck, 4.0, 3, false, false) T.wait(3000)
    vh.after(2500, function() if not shots then side(truck, "bed-down-1") end end)
    h.down = true ok, why = hook.ramp(truck, car, o, true, h.plan) hook.off(h) T.wait(1200)
    side(truck, "bed-down-2")
    T.game("on the bed: down again on its wheels", ok == true and (tonumber(try("ENTITY::GET_ENTITY_UPRIGHT_VALUE", car)) or 0) > 0.8 and math.abs((height(car) or 9) - hook.box(car).tall) < 0.4, tostring(why or num(height(car)) .. " m over the road"))
    vh.delete(p) vh.delete(car) vh.delete(truck) T.wait(400)
    -- why the pickup stood: the same road, first alone, then with a car at its hook
    local pick = vehicle("bison3800", at, way)
    if pick then
      T.need("wheels", "=crew").down(pick, at, way)
      local q = driver(at, pick, way) if q then
        local a = K.pos(pick) wander(q, pick) T.wait(8000) local alone = K.far(K.pos(pick), a)
        n("VEHICLE::BRING_VEHICLE_TO_HALT", pick, 4.0, 2, false, false) T.wait(2000)
        local c = vehicle("sultan", ahead(K.pos(pick), n("ENTITY::GET_ENTITY_HEADING", pick), -9), way)
        if c then
          hook.put(pick, c, {}) local g = hook.on(pick, c, {})
          if g then
            T.later(function() hook.off(g) end) T.wait(400) wander(q, pick) a = K.pos(pick) T.wait(10000)
            T.value("the pickup", string.format("alone %.0f m in 8 s, with a car on its hook %.0f m in 10 s; %s", alone, K.far(K.pos(pick), a), wheel(pick))) side(pick, "pickup-hook") hook.off(g)
          end
        end
      end
    end
  end, function()
    local hook = H().hook
    local t = {low = {x = -1.2, y = -5, z = -1}, high = {x = 1.2, y = 4, z = 1.5}, tall = 1.0, deck = {rear = -5, front = 1, z = 0.1}}
    local c = {low = {x = -0.9, y = -2.3, z = -0.4}, high = {x = 0.9, y = 2.3, z = 1}, tall = 0.4}
    local p = hook.plan(t, c, false)
    T.ok("on the bed: its front at the cab, its wheels on the bed", math.abs(p.y + c.high.y - 0.7) < 0.01 and math.abs(p.z - 0.52) < 0.01, p.y .. ", " .. p.z)
    local a, b = hook.onRamp(p, 0), hook.onRamp(p, 1)
    T.ok("the way up begins on the road behind it and ends in its place", a.y + c.high.y < t.low.y and math.abs(a.z + t.tall - c.tall) < 0.01 and math.abs(b.y - p.y) < 0.01 and math.abs(b.z - p.z) < 0.01)
    local _, steep = hook.onRamp(p, 0.4) T.ok("its nose goes up on the way", steep > 0.05 and steep < 0.35, tostring(steep))
    T.ok("on the bed it does not turn behind the truck", hook.at(p, 0.5).x == hook.at(p, 0).x)
  end)
end

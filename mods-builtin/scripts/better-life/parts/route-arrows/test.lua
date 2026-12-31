-- Test of Route arrows (docs/mod-tests.md): a route laid out by the test, and what is drawn of it with every setting.
local ID, BUNDLE = "route-arrows", "@better-life/main.lua"
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end

-- A straight road from where you stand, a point every 10 m, uphill if asked, turns at the metres in `turns`. It goes where the camera
-- looks: on 2026-12-25 it went where the body stood, 38 degrees beside it, and no picture showed an arrow.
local asked
local function road(turns, slope, far, goal)
  local at, way = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), math.deg(vh.native("ENTITY::GET_ENTITY_HEADING", me()))
  local cam = vh.native("CAM::GET_GAMEPLAY_CAM_ROT", 2)      -- radians, too
  if type(cam) == "table" and type(cam.z) == "number" then way = math.deg(cam.z) end
  local foot = at.z - 1
  T.fakeVh("gps_route", function(reach, step)
    if reach ~= 300 then asked = {reach = reach, step = step} end      -- 300 m is the words' own question, twice a second
    if far == 0 then return nil end
    local out, dx, dy = {}, -math.sin(math.rad(way)), math.cos(math.rad(way))
    for d = 5, math.min(far or reach or 120, goal or 1e9), 10 do
      local to
      for t in pairs(turns or {}) do if t >= d and (not to or t - d < to) then to = t - d end end
      out[#out + 1] = {x = at.x + dx * d, y = at.y + dy * d, z = foot + d * (slope or 0), h = way, d = d, turn = turns and turns[d] and 3 or nil,
                       lx = at.x + dx * d + dy * 2, ly = at.y + dy * d - dx * 2, pitch = math.deg(math.atan(slope or 0)), id = 1000 - d, to = to}
    end
    if goal and goal <= (reach or 1000) then out[#out + 1] = {x = at.x + dx * goal, y = at.y + dy * goal, z = foot, lx = at.x, ly = at.y, h = way, d = goal, id = 0, goal = true, pitch = 0} end
    return out
  end)
  return way
end
local function drawn()                                       -- the arrows of one frame, on their way to the screen
  local seen, real, frame = {}, vh.draw_arrow3d, nil
  T.fakeVh("draw_arrow3d", function(x, y, z, h, o)
    if frame ~= vh.ticks() then frame = vh.ticks() for k in pairs(seen) do seen[k] = nil end end
    seen[#seen + 1] = {x = x, y = y, z = z, h = h, o = o}
    return real(x, y, z, h, o)
  end)
  return seen
end
local function look(seen) T.wait(600) for k in pairs(seen) do seen[k] = nil end T.wait(100) return seen end
local function car(there, rides)                             -- only asked whether there is one, and whether you are at the wheel
  T.fake("PED::GET_VEHICLE_PED_IS_USING", there and me() or nil)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() if not rides then return me() end end)
end
local function usual()
  T.keep(T.need("cfg"))
  T.fake("ENTITY::GET_ENTITY_SPEED", 14)
  T.choose("Arrows", 1) T.slide("How far ahead", 140) T.toggle("On foot too", false) T.toggle("During missions too", false)
  T.toggle("On your side of the road", true) T.toggle("Light up before a turn", true) T.toggle("A mark at the goal", true)
end

T.case("the whole way ahead, the next turn brighter", function()
  usual() car(true)
  local way = road({[85] = true})
  local a = look(drawn())
  T.ok("a waypoint is set: the page says so", T.says("Route") == "on the road", T.says("Route"))
  T.ok("arrows from 5 m on", #a == 14, #a .. " arrows")
  T.ok("next to nothing of them at the bonnet", a[1] and a[1].o.opacity < .1, a[1] and string.format("%.2f", a[1].o.opacity))
  local bright, fades = nil, true
  for i, s in ipairs(a) do
    if s.o.turn == 1 and not bright then bright = s end
    if i > 3 and not s.o.turn and not a[i - 1].o.turn and s.o.opacity > a[i - 1].o.opacity then fades = false end
  end
  T.ok("the turn: solid, bigger, marked", bright and bright.o.opacity == 1 and math.abs(bright.o.size / a[1].o.size - 1.3) < .01, bright and string.format("size x%.2f, %.2f", bright.o.size / a[1].o.size, bright.o.opacity) or "no turn")
  T.ok("the others fade with the distance", fades and a[3].o.opacity > .8 and a[#a].o.opacity < .2, string.format("%.2f to %.2f", a[3] and a[3].o.opacity or 0, a[#a] and a[#a].o.opacity or 0))
  T.near("they point along the road, in degrees", a[1] and a[1].h, way, .01)
  if not T.rehearsal then
    local n = 0
    for _, s in ipairs(a) do local x, y = vh.world_to_screen(s.x, s.y, s.z + .3) if x and x > 0 and x < 1 and y > 0 and y < 1 then n = n + 1 end end
    T.ok("and lie in the picture", n >= #a - 4, n .. " of " .. #a)
  end
  T.shot("arrows")
end)

T.case("they come and go softly", function()
  usual() car(true)
  local seen = drawn()
  road(nil, 0, 0) look(seen)
  road(nil)
  local up, before, steps = true, 0, 0
  for _ = 1, 12 do
    T.wait(30)
    local v = seen[4] and seen[4].o.opacity or 0
    if v < before - .001 then up = false end
    if v > before + .001 then steps = steps + 1 end
    before = v
  end
  T.ok("they come in several steps", up and steps >= 2, steps .. " steps")      -- a frame lasts up to 150 ms
  look(seen)
  road(nil, 0, 0)
  local half = before                                       -- a frame lasts 16 to 150 ms: the first one that is weaker
  T.till(1000, function() half = seen[4] and seen[4].o.opacity or 0 return half < before - .001 end)
  T.ok("the route goes: they fade", half > 0 and half < before, string.format("%.2f of %.2f", half, before))
  T.ok("and are gone", #look(seen) == 0, #seen .. " arrows")
end)

T.case("your side of the road", function()
  usual() car(true) road(nil)
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local seen = drawn()
  local function aside() local s = look(seen)[5] return s and math.abs(math.sqrt((s.x - at.x) ^ 2 + (s.y - at.y) ^ 2) - math.sqrt(45 * 45 + 4)) < .01 end
  T.ok("where the menu says that your lane is", aside())
  T.toggle("On your side of the road", false)
  T.ok("off: in the middle", not aside())
  T.toggle("On your side of the road", true)
end)

T.case("a turn is announced, the earlier the faster you are", function()
  usual() car(true) road({[105] = true})
  local seen = drawn()
  local function glowing() local c = 0 for _, s in ipairs(look(seen)) do if s.o.turn then c = c + 1 end end return c end
  T.fake("ENTITY::GET_ENTITY_SPEED", 6)
  T.ok("30 kph, 105 m before it: only the turn itself", glowing() == 1, glowing())
  T.fake("ENTITY::GET_ENTITY_SPEED", 25)
  local c = glowing()
  T.ok("90 kph: the arrows before it, too", c >= 4 and c <= 6, c)
  local soft = true
  for i = 2, #seen do local a, b = seen[i - 1].o, seen[i].o if (b.turn or 0) < (a.turn or 0) then soft = false end if b.turn == 1 then break end end
  T.ok("more and more towards the turn", soft)
  T.toggle("Light up before a turn", false)
  T.ok("off: only the turn itself", glowing() == 1, glowing())
  T.toggle("Light up before a turn", true)
end)

T.case("a mark at the goal", function()
  usual() car(true)
  local seen = drawn()
  road(nil, 0, nil, 90)
  local a = look(seen)
  local g
  for _, s in ipairs(a) do if s.o.style == "goal" then g = g and "two" or s end end
  T.ok("one, at the end of the route", type(g) == "table" and g.o.opacity > .9 and not g.o.turn, #a .. " drawn")
  T.shot("goal")
  T.choose("Arrows", 2)
  T.ok("also when only turns have arrows", #look(seen) == 1 and seen[1].o.style == "goal", #seen .. " drawn")
  T.choose("Arrows", 1) T.toggle("A mark at the goal", false)
  local none = true
  for _, s in ipairs(look(seen)) do if s.o.style == "goal" then none = false end end
  T.ok("off: none", none and #seen > 5)
  T.toggle("A mark at the goal", true)
  car(true, true)
  T.ok("a passenger sees none", #look(seen) == 0, #seen .. " drawn")
end)

T.case("no route, on foot", function()
  usual() car(true)
  local seen = drawn()
  road(nil, 0, 0)
  T.ok("no waypoint: nothing", #look(seen) == 0 and T.says("Route") == "no waypoint", #seen .. " arrows, " .. T.says("Route"))
  road(nil) car(false)
  T.ok("on foot: nothing", #look(seen) == 0, #seen .. " arrows")
  T.toggle("On foot too", true)
  T.ok("On foot too", #look(seen) > 5, #seen .. " arrows")
  car(true, true)
  T.ok("somebody else drives: nothing", #look(seen) == 0, #seen .. " arrows")
  car(true)
  T.ok("back at the wheel: there again", #look(seen) > 5, #seen .. " arrows")
  T.fakeVh("mission", function() return true end) T.toggle("During missions too", false) T.ok("a mission: nothing", #look(seen) == 0, #seen .. " arrows")
  T.toggle("During missions too", true) T.ok("unless you want them", #look(seen) > 5, #seen .. " arrows") T.toggle("During missions too", false)
  T.fakeVh("mission", function() return false end) T.fakeVh("paused", function() return true end) T.ok("the world stands still: nothing", #look(seen) == 0, #seen .. " arrows")
  T.fakeVh("paused", function() return false end) T.ok("after it: there again", #look(seen) > 5, #seen .. " arrows")
end)

T.case("only near turns", function()
  usual() car(true)
  road({[85] = true})
  local seen = drawn()
  local all = #look(seen)
  T.choose("Arrows", 2)
  local a = look(seen)
  T.ok("a few before and behind the turn", #a >= 3 and #a < all, #a .. " of " .. all)
  local at, near = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), true
  for _, s in ipairs(a) do local d = math.sqrt((s.x - at.x) ^ 2 + (s.y - at.y) ^ 2) if d < 85 - 33 or d > 85 + 17 then near = false end end
  T.ok("none further than 32 m before it or 16 m behind it", near)
  road(nil)
  T.ok("no turn ahead: no arrow", #look(seen) == 0, #seen .. " arrows")
  T.mark() T.key("Whole way / only near turns")
  T.ok("the key: the whole way", T.told("the whole way") and #look(seen) == all, T.notices())
  T.mark() T.key("Whole way / only near turns")
  T.ok("the key: near turns again", T.told("only near turns") and #look(seen) == 0, T.notices())
end)

T.case("how far ahead", function()
  usual() car(true)
  road(nil)
  local seen = drawn()
  for _, v in ipairs({{60, 6}, {140, 14}, {240, 24}}) do
    T.slide("How far ahead", v[1])
    T.ok(v[1] .. " m", #look(seen) == v[2] and asked.reach == v[1], #seen .. " arrows, asked for " .. tostring(asked.reach) .. " m")
  end
  road(nil, 0, 400)
  T.ok("never more than 25", #look(seen) == 25, #seen .. " arrows")
end)

T.case("the look", function()
  usual() car(true)
  T.toggle("Light up before a turn", false)                      -- the first arrow is to be a plain one
  road({[45] = true}, .1)
  local seen = drawn()
  local function first() return look(seen)[1] end
  local a = first()
  T.near("uphill 10 %: tilted with the road", a and a.o.pitch, 5.71, .1)
  for i, v in ipairs({"chevron", "arrow"}) do T.choose("Shape", i) a = first() T.ok("shape " .. v, a and a.o.style == v, a and a.o.style) end
  for i, v in ipairs({"mint", "blue", "amber", "pink", "white"}) do T.choose("Colour", i) a = first() T.ok("colour " .. v, a and a.o.color == v, a and tostring(a.o.color)) end
  for _, v in ipairs({50, 100, 200}) do T.slide("Size", v) a = first() T.near("size " .. v .. " %", a and a.o.size, v / 100, .001) end
  T.shot("large")
  for _, v in ipairs({0, 25, 400}) do T.slide("Height of the body", v) a = first() T.near("height " .. v .. " %", a and a.o.height, v / 100, .001) end
  for _, on in ipairs({true, false}) do T.toggle("Floating", on) a = first() T.ok("floating " .. (on and "on" or "off"), a and a.o.hover == on) end
  T.toggle("Light on the road", true)
  local n = 0
  for _, s in ipairs(look(seen)) do if s.o.light then n = n + 1 end end
  T.ok("light only under the next three", n == 3 and seen[1].o.light and seen[3].o.light, n .. " lights")
  T.toggle("Light on the road", false)
  T.ok("no light", not first().o.light)
  for i = 1, 3 do T.choose("Camera lead", i) a = first() T.ok("camera lead " .. i - 1, a and a.o.lead == i - 1, a and tostring(a.o.lead)) end
end)

T.case("the next turn in words", function()
  usual() car(true)
  T.toggle("The next turn in words", true) T.toggle("Say what is at the goal", false)
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local bend, where = 90, 85
  T.fakeVh("gps_route", function(reach)                      -- north, and behind the bend `bend` degrees to the left
    local out = {}
    for d = 5, math.min(reach or 120, 205), 10 do
      local h = d > where and bend or 0
      out[#out + 1] = {x = at.x + (d > where and 1000 or 0), y = at.y + d, z = at.z, h = h, d = d, turn = d == where and 3 or nil}
    end
    return out
  end)
  T.fakeVh("street", function(p) return p.x > at.x + 500 and "Ocean Drive" or "First Street", nil, "Test Town" end)
  T.fakeVh("units", function() return "metric" end) T.fakeVh("mission", function() return false end)
  for _, c in ipairs({{90, "Left, Ocean Drive"}, {-90, "Right, Ocean Drive"}, {15, "Keep left, Ocean Drive"}, {-120, "Sharp right, Ocean Drive"}, {170, "Turn round, Ocean Drive"}, {0, "Straight on, Ocean Drive"}}) do
    bend = c[1] T.wait(700) T.ok(c[1] .. " degrees", T.says("The next turn") == c[2] .. ", in 90 m", T.says("The next turn"))
  end
  local texts = {}
  local theirs = false
  T.fakeVh("draw_text", function(t) texts[t] = true end)
  T.fakeVh("shown", function(v) return theirs and v == "turn" end)
  bend, where = 90, 45 T.wait(700) T.ok("45 m, and it stands on the screen", T.says("The next turn") == "Left, Ocean Drive, in 50 m" and texts["Left, Ocean Drive"], T.says("The next turn"))
  theirs = true T.wait(100) for k in pairs(texts) do texts[k] = nil end T.wait(400)
  T.ok("the menu shows the next turn: only the page says it here", texts["Left, Ocean Drive"] == nil and T.says("The next turn") == "Left, Ocean Drive, in 50 m", T.says("The next turn")) theirs = false
  where = 155 T.wait(700) T.ok("155 m", T.says("The next turn") == "Left, Ocean Drive, in 160 m", T.says("The next turn"))
  T.fakeVh("units", function() return "imperial" end) T.wait(700) T.ok("in yards", T.says("The next turn") == "Left, Ocean Drive, in 170 yd", T.says("The next turn"))
  T.shot("next-turn")
  T.fakeVh("street", function() return "First Street", nil, "Test Town" end) T.wait(700) T.ok("the street stays the same: no name", T.says("The next turn"):find("^Left, in") ~= nil, T.says("The next turn"))
  car(true, true) T.wait(700) T.ok("somebody else drives: no words", T.says("The next turn") == "-", T.says("The next turn"))
  car(true) T.toggle("The next turn in words", false) T.wait(700) T.ok("switched off", T.says("The next turn") == "-")
  T.toggle("The next turn in words", true)
end)
T.case("what is at the goal", function()
  usual() car(true) road(nil)
  T.toggle("Say what is at the goal", true)
  T.fakeVh("mission", function() return false end) T.fakeVh("units", function() return "metric" end)
  T.fakeVh("better", {running = function(id) return id == "map-markers" end})
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local way = {x = at.x + 900, y = at.y, z = 0}
  T.fake("HUD::IS_WAYPOINT_ACTIVE", true) T.fake("MAP::_GET_WAYPOINT_COORDS", function() return way end)
  T.set("goal", nil)
  T.mark() T.wait(1200) T.ok("900 m off: nobody is asked", T.sent("place_find") == 0)
  way = {x = at.x + 300, y = at.y, z = 0} T.wait(700)
  T.ok("300 m: Map markers is asked, once", T.sent("place_find") == 2, T.sent("place_find") .. " questions")
  T.emit("place_found", {["for"] = "route-arrows", list = {{name = "Next door", x = way.x + 40, y = way.y, open = true}, {name = "Test Bank", x = way.x + 5, y = way.y, open = false}}})
  T.emit("place_found", {["for"] = "route-arrows.park", list = {{name = "Deco Parking", x = way.x + 120, y = way.y}, {name = "Far Parking", x = way.x + 390, y = way.y}}})
  T.wait(1500) T.ok("not yet", T.notices() == "", T.notices())
  way = {x = way.x - 100, y = way.y, z = 0} T.need("goal").x = way.x T.wait(700)
  T.ok("200 m: what it is, that it is closed, where to park", T.told("Test Bank") and T.told("Usually closed at this hour") and T.told("Deco Parking, 120 m from there"), T.notices())
  T.mark() T.wait(1500) T.ok("once", T.notices() == "")
  way = {x = at.x + 200, y = at.y + 90, z = 0} T.wait(700) T.ok("another goal: asked again", T.sent("place_find") == 2) T.wait(2000)
  T.ok("nothing known about it: not a word", T.notices() == "", T.notices())
  T.fakeVh("better", nil) way = {x = at.x + 200, y = at.y - 90, z = 0} T.mark() T.wait(700) T.ok("a mod of its own asks, too", T.sent("place_find") == 2, T.sent("place_find"))
  T.toggle("Say what is at the goal", false) way = {x = at.x + 100, y = at.y, z = 0} T.mark() T.wait(1500) T.ok("switched off: nobody is asked", T.sent("place_find") == 0) T.toggle("Say what is at the goal", true)
end)

T.case("an older menu without solid arrows", function()
  usual() car(true)
  road({[45] = true})
  T.set("has3d", false)
  T.later(function() T.set("has3d", true) end)
  local seen, flat = drawn(), {}
  -- the screen as a map seen from above, north at the top, 200 m wide
  T.fakeVh("world_to_screen", function(x, y) if y > 100 then return nil end return .5 + x / 200, .5 - y / 200 * 16 / 9 end)
  T.fakeVh("draw_arrow", function(x, y, size, angle, opacity) flat[#flat + 1] = {size = size, angle = angle, opacity = opacity} end)
  for _, c in ipairs({{0, 0, "north: up"}, {90, -90, "west: to the left"}, {180, 180, "south: down"}, {270, 90, "east: to the right"}}) do
    T.fakeVh("gps_route", function() return {{x = 0, y = 20, z = 0, h = c[1], d = 20}, {x = 0, y = 30, z = 0, h = c[1], d = 30, turn = 3}, {x = 0, y = 150, z = 0, h = c[1], d = 150}} end)
    T.wait(100)
    for k in pairs(flat) do flat[k] = nil end
    look(seen)
    T.ok("flat ones instead, " .. c[3], #seen == 0 and #flat >= 4 and math.abs((flat[1].angle - c[2] + 540) % 360 - 180) < 1, #flat .. " drawn, angle " .. tostring(flat[1] and flat[1].angle))
  end
  T.ok("the turn is bigger and brighter", flat[4] and flat[4].opacity == 1 and flat[2].opacity < 1, flat[4] and string.format("%.2f and %.2f", flat[2].opacity, flat[4].opacity))
end)

T.case("settings from an older version", function()
  local key = ID .. ".cfg"
  local now = vh.store.get(key)
  T.later(function() if not runs() then turn(true) end end)
  T.later(function() turn(false) vh.store.set(key, now) turn(true) end)
  turn(false)
  vh.store.set(key, {mode = 2, reach = 3, size = 3, hover = true, onFoot = true})
  turn(true)
  local cfg = T.need("cfg")
  T.ok("far, large and near turns stay", cfg.reachM == 200 and cfg.sizePct == 130 and cfg.mode == 2 and cfg.onFoot == true, string.format("%s m, %s %%, mode %s", cfg.reachM, cfg.sizePct, cfg.mode))
  T.ok("flat on the road once", cfg.hover == false and cfg.heightPct == 25, "height " .. tostring(cfg.heightPct) .. " %")
  local r = T.row("How far ahead")
  T.ok("the page shows it", r.options[r.value]:find("200", 1, true) ~= nil, r.options[r.value])
end)

-- The part goes off with arrows on the road (a load does the same, the bundle starts anew): no arrow is drawn any more and the route is
-- not asked for; on again they are back. This way out had no test until 2026-12-26.
T.case("the part goes off with arrows on the road", function()
  T.later(function() if not runs() then turn(true) end end)
  usual() car(true) road({[85] = true})
  local seen = drawn()
  T.ok("arrows on the road", #look(seen) > 5, #seen .. " drawn")
  local routes, gps = 0, T.need("_ENV").vh.gps_route
  T.fakeVh("gps_route", function(...) routes = routes + 1 return gps(...) end)
  turn(false)
  for k in pairs(seen) do seen[k] = nil end
  routes = 0
  T.wait(1500)
  T.ok("off: no arrow, no question for the route", #seen == 0 and routes == 0, #seen .. " drawn, " .. routes .. " asked")
  turn(true)
  usual() car(true) road({[85] = true})
  local again = drawn()
  T.ok("on again: they are back", #look(again) > 5, #again .. " drawn")
end)

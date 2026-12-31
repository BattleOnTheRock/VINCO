-- Shared: a spike strip on the road, and the way there (tests/stage_copies_test.py: the same file in every mod that uses it). In testing.
--   local P = load(vh.read_file("strip.lua"), "=strip")()(vh, S)
--   P.find(from, way, o)   follows the road from a place, step by step, and takes a piece where a strip may lie. o: least, most (metres on),
--                          free (metres that stay open beside it), pause() between two steps. -> place, or nil and why
--   P.judge(r, way, free)  one point of a road: straight, wide enough, and where on it the strip lies. -> place, or nil and why
--   P.beyond(place)        a point behind it in the same lane: the goal for whoever is to drive over it. A driver stops four metres before a goal.
--                          Sent straight there; a goal halfway was tried, and in the city 3 of 8 instead of 9 of 10 drove over it (question 858)
--   P.aim(place, car)      just before it is laid: into the lane this car drives in, if that is on their half and the gap stays
--   P.lay(place, cones, cars)   from a timer: puts it down; cones: two lights 40 m before it; cars: a list of those it is meant for, and only their
--                          tyres are burst by us. -> true, or nil and why
--   P.wheels(car)          where its wheels are: {{id, x, y, z}, ...}
--   P.crossed(place, a, b) from a to b between two looks: did that go over the line? -> metres beside the middle, whether it met the strip
--   P.watch(place, cars)   what P.lay begins for those cars: the net
--   P.look(place, car)     what to do with it now: nil, "bystander", "past", or "time"
--   P.lift(place)          takes it away; safe to call again
--   P.flat(car)            how many tyres are flat, and which
-- Measured on 2026-12-30: one is 1.66 m wide, 0.16 deep and 0.13 high, and lies across when its heading is the road's. It pierces by itself: without
-- one 0 of 7 drives had a flat tyre, with one 7 of 8, mostly two tyres or three, at 15 m/s (question 857). Those were made 0.3 m above the road, turned,
-- set onto the ground and only then frozen, and that is how it is laid here. One went over it unhurt, hence a net below it: which wheel
-- goes over the line is worked out from the place of the car, and when no tyre is flat 300 ms later, that tyre is burst. Only of the cars it is
-- meant for: the net never bursts a tyre of anybody else, and because the strip itself pierces everybody, it goes before a stranger reaches it.
-- vh.road_near gives degrees, and a road's direction counts both ways: always the one that leads on.
return function(vh, S)
  local P = {}
  local MODEL, CONE = "prop_am_ld_spike_strip_01a", "prop_am_roadcone_light_01a"
  local STEP, OFF, UP = 25.0, 14.0, 5.0           -- metres: one step along the road; so far beside the point asked for; higher or lower in one step
  local AROUND, BEND, NARROW, BROAD = 15.0, 25, 4, 18      -- metres before and behind; degrees; metres of road
  local ONE, WARN = 1.66, 40.0                    -- metres: one strip; the lights before it
  local HIGH = 0.3                                -- metres above the road it is made
  local NEAR, LONG, PAST = 30.0, 20000, 5.0       -- a stranger so near; ms it lies there at most; metres behind it
  local WHEELS = {0, 1, 4, 5}                     -- front left and right, back left and right; a motorcycle has 0 and 4
  local LOOK, ITSELF, JUMP, TYRE = 40, 300, 12.0, 0.12      -- ms between two looks at the wheels; ms the strip has to do it itself; metres in one look that are no driving; half a tyre
  P.LONG, P.NEAR, P.ONE = LONG, NEAR, ONE
  local function n(name, ...) return vh.native(name, ...) end
  local function wayOf(deg) local a = math.rad(deg or 0) return {x = -math.sin(a), y = math.cos(a)} end
  local function plus(p, d, m) return {x = p.x + d.x * m, y = p.y + d.y * m, z = p.z} end
  local function dot(a, b) return a.x * b.x + a.y * b.y end
  local function log(text, ...) vh.log("spike strip: " .. string.format(text, ...)) end
  local function on(p) return n("PATHFIND::IS_POINT_ON_ROAD", p, nil) == true end
  P.wayOf, P.plus = wayOf, plus
  function P.bend(a, b) local d = math.abs((a - b + 180) % 360 - 180) return math.min(d, 180 - d) end      -- 170 against 350 is straight
  function P.along(way, deg)                      -- the direction of a road point, the way that leads on; and how well it fits
    local w = wayOf(deg)
    local k = dot(w, way)
    if k < 0 then return {x = -w.x, y = -w.y}, -k end
    return w, k
  end
  local function wide(p, side, s)                 -- metres of road to one side; one metre without is a line between two lanes
    local o = 0
    while o < 12 and (on(plus(p, side, s * (o + 1))) or on(plus(p, side, s * (o + 2)))) do o = o + 1 end
    return o
  end
  function P.next(p, way)                         -- one step on: straight, else a little to either side. -> point, degrees; or nil, why
    local why = "the road ends"
    for _, turn in ipairs({0, 25, -25, 50, -50}) do
      local a = math.rad(turn)
      local w = {x = way.x * math.cos(a) - way.y * math.sin(a), y = way.x * math.sin(a) + way.y * math.cos(a)}
      local want = plus(p, w, STEP)
      local r, deg = vh.road_near(want)
      if r and S.far(r, want) <= OFF and S.far(r, p) >= STEP * 0.4 and dot({x = r.x - p.x, y = r.y - p.y}, way) > 0 then
        if math.abs(r.z - p.z) <= UP then return r, deg or 0 end
        why = "another height"
      end
    end
    return nil, why
  end
  function P.judge(r, deg, way, free)
    for _, m in ipairs({AROUND, -AROUND}) do
      local want = plus(r, way, m)
      local o, d = vh.road_near(want)
      if not o or S.far(o, want) > 9 or math.abs(o.z - r.z) > UP then return nil, "no road before or behind" end
      if P.bend(d or 0, deg) > BEND then return nil, "a bend" end
    end
    local side = {x = way.y, y = -way.x}          -- to the right of the way they drive
    local left, right = wide(r, side, -1), wide(r, side, 1)
    local w = left + right
    if w < NARROW or w > BROAD then return nil, "the width" end
    local strips = w >= 2 * ONE + math.max(3, free or 0) and 2 or 1
    if w - strips * ONE < (free or 0) then return nil, "too narrow to leave a gap" end
    -- The middle of the right half: people drive there. The rest of the road stays open.
    local middle = right - w / 4
    if strips == 1 and w < 5 then middle = right - ONE / 2 - 0.4 end
    middle = math.min(middle, right - strips * ONE / 2)
    return {at = {x = r.x + side.x * middle, y = r.y + side.y * middle, z = r.z}, road = {x = r.x, y = r.y, z = r.z}, deg = deg, way = way, side = side, wide = w, left = left, right = right, strips = strips, middle = middle, free = free or 0}
  end
  function P.find(from, way, o)
    o = o or {}
    local least, most, went, why = o.least or 100, o.most or 200, 0, nil
    local r, deg = vh.road_near(from)
    if not r or S.far(r, from) > 20 then return nil, "no road under them" end
    way = P.along(way, deg or 0)
    local p, best = r, nil
    local path = {r}
    P.path = path                                 -- for the measuring
    while went < most do
      local q, d = P.next(p, way)
      if not q then why = why or d break end
      went = went + S.far(q, p)
      local step = {x = (q.x - p.x) / S.far(q, p), y = (q.y - p.y) / S.far(q, p)}
      local w, fits = P.along(step, d)
      path[#path + 1] = q
      if fits < 0.6 then                          -- a crossing: that point belongs to the other road
        w = step
        if best then break end                    -- they may turn off there: rather the place before it
      elseif went >= least and went <= most then
        local place, no = P.judge(q, d, w, o.free)
        if place then
          place.on = went
          best = place
          if went >= (least + most) / 2 then break end      -- in the middle of the range there is time enough for everything
        else why = no end
      end
      p, way = q, w
      if o.pause then o.pause() end
    end
    if best then return best end
    return nil, why or "none in this distance"
  end
  function P.beyond(place)
    for _, m in ipairs({40, 25}) do
      local want = plus(place.road, place.way, m)
      local r, deg = vh.road_near(want)
      if r and S.far(r, want) <= 6 and math.abs(r.z - place.road.z) <= UP and P.bend(deg or 0, place.deg) <= BEND then
        local w = P.along(place.way, deg or 0)
        return plus(r, {x = w.y, y = -w.x}, place.middle)
      end
    end
    return plus(place.at, place.way, AROUND)      -- so far the road was looked at
  end
  function P.aim(place, car)
    local p, h = S.pos(car), n("ENTITY::GET_ENTITY_HEADING", car) or 0
    local r, deg = vh.road_near(p)
    if not r or S.far(r, p) > 12 then return end
    local w, fits = P.along({x = -math.sin(h), y = math.cos(h)}, deg or 0)
    if fits < 0.95 then return end                -- they turn just now, or change the lane
    local off, half = (p.x - r.x) * w.y - (p.y - r.y) * w.x, place.strips * ONE / 2
    if off < 0.5 or off > place.right then return end      -- on the other half: they will not stay there
    off = math.min(off, place.right - half)
    if off <= -place.left + half or math.max(place.left + off, place.right - off) - half < place.free then return end
    place.middle = off
    place.at = {x = place.road.x + place.side.x * off, y = place.road.y + place.side.y * off, z = place.at.z}
  end

  -- ---------------------------------------------------------------- the tyres
  local shapes = {}                               -- model -> where its wheels are, seen from its middle: {{id, x, y}, ...}
  local function shape(car)
    local key = vh.model_key(car) or 0
    if shapes[key] then return shapes[key] end
    local low, high
    if vh.has("model_size") then low, high = vh.model_size(key) end
    if type(low) ~= "table" or type(high) ~= "table" then low, high = {x = -0.95, y = -2.3}, {x = 0.95, y = 2.3} end
    local wide, long = high.x - low.x, high.y - low.y
    local front, back, x = high.y - 0.19 * long, low.y + 0.21 * long, wide / 2 - 0.2      -- a fifth of its length behind the nose and before the tail
    local list = wide < 1.25 and {{id = 0, x = 0, y = front}, {id = 4, x = 0, y = back}}
      or {{id = 0, x = -x, y = front}, {id = 1, x = x, y = front}, {id = 4, x = -x, y = back}, {id = 5, x = x, y = back}}
    shapes[key] = list
    return list
  end
  function P.wheels(car)
    local p, h, out = S.pos(car), n("ENTITY::GET_ENTITY_HEADING", car) or 0, {}
    local s, c = math.sin(h), math.cos(h)
    for i, w in ipairs(shape(car)) do out[i] = {id = w.id, x = p.x + w.x * c - w.y * s, y = p.y + w.x * s + w.y * c, z = p.z} end
    return out
  end
  function P.crossed(place, a, b)
    local from, to = P.of(place, a), P.of(place, b)
    if from == to or from * to > 0 or from == 0 or math.abs(to - from) > JUMP or math.abs(b.z - place.at.z) > 3 then return nil end
    local t = from / (from - to)
    local off = (a.x + (b.x - a.x) * t - place.at.x) * place.side.x + (a.y + (b.y - a.y) * t - place.at.y) * place.side.y
    return off, math.abs(off) <= place.strips * ONE / 2 + TYRE
  end
  local function flatOne(car, w) return n("VEHICLE::IS_VEHICLE_TYRE_BURST", car, w, false) == true end
  local function watch(place, cars)               -- until it is taken away and every wheel that went over it has had its answer
    local list, timer = {}, nil
    for _, car in ipairs(cars) do list[#list + 1] = {car = car, was = P.flat(car), last = P.wheels(car), over = {}, ours = 0} end
    timer = vh.every(LOOK, function()
      local now = vh.ticks()
      local left = place.set ~= nil and now - place.since < LONG + 5000
      for _, x in ipairs(list) do
        if S.there(x.car) then
          if place.set then
            local new = P.wheels(x.car)
            for i, w in ipairs(new) do
              if not x.over[w.id] and x.last[i] then
                local off, met = P.crossed(place, x.last[i], w)
                if met then x.over[w.id] = now log("wheel %d goes over it, %.1f m beside the middle", w.id, off) end
              end
            end
            x.last = new
          end
          for w, at in pairs(x.over) do
            if at and now - at < ITSELF then left = true
            elseif at then
              x.over[w] = false
              if P.flat(x.car) > x.was + x.ours then log("the strip did it itself, wheel %d is left alone", w)
              elseif not flatOne(x.car, w) and n("VEHICLE::GET_VEHICLE_TYRES_CAN_BURST", x.car) ~= false then
                n("VEHICLE::SET_VEHICLE_TYRE_BURST", x.car, w, false, 1000.0)
                if not flatOne(x.car, w) then n("VEHICLE::SET_VEHICLE_TYRE_BURST", x.car, w, true, 1000.0) end      -- down to the rim: this way is used elsewhere already
                x.ours = P.flat(x.car) - x.was
                log("wheel %d burst: %s", w, flatOne(x.car, w) and "flat" or "the game says it is not")
              end
            end
          end
        end
      end
      if not left then vh.cancel(timer) end
    end)
  end

  P.watch = watch                                 -- for the measuring: the net alone, without a strip

  -- ---------------------------------------------------------------- down and away
  local function ground(e) n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) n("ENTITY::FREEZE_ENTITY_POSITION", e, true) end
  function P.lay(place, cones, cars)
    if place.set then return true end
    place.since = vh.ticks()
    local set, whole = {}, true
    if cones then                                 -- the lights stand first, at both ends of the lane that is closed
      local list, at = {}, plus(place.at, place.way, -WARN)
      local r = vh.road_near(at)
      if r and math.abs(r.z - at.z) < UP then at.z = r.z end
      at.z = at.z + 0.05
      for _, k in ipairs({-1, 1}) do list[#list + 1] = {model = CONE, at = plus(at, place.side, k * (place.strips * ONE / 2 + 0.2)), heading = 0} end
      place.lights = S.things(list)
      if not place.lights then return nil, "struck" end
      for _, e in ipairs(place.lights) do if S.there(e) then ground(e) end set[#set + 1] = e end
      whole = #set == #list
    end
    local key = S.model(MODEL)
    for i = 1, place.strips do
      if place.over then break end
      local at = plus(place.at, place.side, (i - (place.strips + 1) / 2) * ONE)
      local e = key and vh.spawn_object(key, {x = at.x, y = at.y, z = at.z + HIGH})
      if e and e ~= 0 then                        -- turned, onto the ground, and frozen last: as it was when it pierced
        set[#set + 1] = e
        n("ENTITY::SET_ENTITY_HEADING", e, math.rad(place.deg))
        ground(e)
      else whole = false end
      vh.wait(150)
    end
    local over = place.over                       -- taken back while it was put down
    place.set = set
    if over then P.lift(place) return nil, "struck" end
    if not whole then P.lift(place) return nil, "it was not made" end
    if cars and #cars > 0 then watch(place, cars) end
    return true
  end
  function P.lift(place)
    if not place then return end
    place.over = true
    local set, lights = place.set, place.lights
    place.set = nil
    if not set then return end
    place.lights = nil
    for _, e in ipairs(set) do if S.there(e) then vh.delete(e) end end      -- it must not lie there one second longer: ours, so it is deleted
    if lights then S.strike(lights) end
  end
  function P.of(place, p) return dot({x = p.x - place.at.x, y = p.y - place.at.y}, place.way) end      -- metres: minus is before it, plus behind it
  -- Somebody else who would drive over it: a car that moves towards it, whichever way it comes from. Those that stand or drive away count for nothing.
  function P.stranger(place, car, mine, metres)
    for _, c in ipairs(vh.nearby_vehicles(120, 32)) do
      if c ~= car and c ~= mine and S.there(c) and (n("ENTITY::GET_ENTITY_SPEED", c) or 0) > 1.5 then
        local p = S.pos(c)
        local d = S.far(p, place.at)
        if d < metres and math.abs(p.z - place.at.z) < 4 then
          local h = n("ENTITY::GET_ENTITY_HEADING", c) or 0
          if dot({x = -math.sin(h), y = math.cos(h)}, {x = place.at.x - p.x, y = place.at.y - p.y}) > 0 then return c, d end
        end
      end
    end
  end
  function P.look(place, car, mine, now)
    if now - place.since > LONG then return "time" end
    if P.of(place, S.pos(car)) > PAST then return "past" end
    if P.stranger(place, car, mine, NEAR) then return "bystander" end
  end
  function P.sees(at)                             -- the player looks right at it: on the screen, near enough to see it appear, and nothing between
    local me = S.me()
    if not me or not S.seen(at) or S.far(S.pos(me), at) > 80 then return false end
    local p = S.pos(me)
    return vh.ray({x = p.x, y = p.y, z = p.z + 0.8}, {x = at.x, y = at.y, z = at.z + 0.4}, {ignore = S.car(me) or me, what = "world"}) == nil
  end
  function P.flat(car)
    local c, which = 0, {}
    for _, w in ipairs(WHEELS) do if n("VEHICLE::IS_VEHICLE_TYRE_BURST", car, w, false) == true then c = c + 1 which[#which + 1] = w end end
    return c, table.concat(which, " ")
  end
  return P
end

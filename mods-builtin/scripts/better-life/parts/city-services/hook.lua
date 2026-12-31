-- City services, the hook: a car hangs behind the tow truck and goes where it goes. Own work. In testing: a vehicle fastened to a vehicle has not been seen
-- in the game yet, so everything here is measured while it runs, and tow.lua has another way when it does not hold.
--   K.box(e)                    what a vehicle measures: {low, high, tall}; tall: how high its middle is over the road when it stands on its wheels
--   K.plan(truck, car, back)    where the car hangs, in metres and radians from the middle of the truck. One end is lifted, the wheels of the other stand on
--                               the road. back: it hangs by its rear, for one that stands the other way round
--   K.at(plan, turn)            the same in a bend: the car stands at this angle behind the truck, + is to the left
--   K.pull(axle, hook, long)    where its last axle comes when the hook moves on, and the car's heading then: it follows like a trailer
--   K.side(truck, car, deck)    "behind": it can be pulled to the hook from where it lies; else "elsewhere", and how far off it is
--   K.draw(truck, car, o)       pulled there slowly and turned back onto its wheels. In a timer only. true, or nil and why
--   K.put(truck, car, o)        the same at once: where nobody looks
--   K.on(truck, car, o)         fastened -> h; o = {body, shift, back, stiff}: body: the visible truck when another vehicle drives it (truck.lua)
--   K.look(h, now)              nil while all is well, else why it does not hold
--   K.off(h)                    let go: on its wheels, with its weight again
-- A truck with a flat bed (o.deck, measured by truck.lua): the car stands on the bed, winched up from behind and let down the same way:
--   K.ramp(truck, car, o, down)  up onto the bed, or down behind it. In a timer only. true, or nil and why
-- Each picture costs two calls while something hangs there and none else.
return function(vh, H)
  local n = H.n
  local function log(...) H.log("hook: " .. string.format(...)) end
  local K = {}
  local GAP, LIFT, RISE, AXLE = 0.35, 0.42, 0.03, 0.6      -- metres between the bumpers; metres the lifted end goes up; the wheels over the road; where an axle is between the middle and the end
  local LOW, HIGH = math.rad(4), math.rad(9)     -- how steep it may hang
  local BEND = math.rad(55)                      -- more than that and it would stand in the truck
  local STEP, EVERY = math.rad(1), 60            -- fastened anew when it turned that far, and not more often than that (ms)
  local AWRY, SHAKES, LOST = 0.6, 0.8, 3         -- metres from its place; metres the truck may rise; looks in a row until it counts
  local held, sizes = {}, {}

  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function there(e) return e ~= nil and e ~= 0 and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function way(e) return tonumber((n("ENTITY::GET_ENTITY_HEADING", e))) or 0 end
  local function try(name, ...) local ok, v = pcall(n, name, ...) if ok then return v end end
  local function turned(a) return (a + math.pi) % (2 * math.pi) - math.pi end      -- between -180 and 180 degrees

  function K.box(e)
    local key = vh.has("model_key") and vh.model_key(e) or nil
    local id = tostring(key)
    local s = sizes[id]
    if not s then
      local low, high = nil, nil
      if key and vh.has("model_size") then low, high = vh.model_size(key) end
      if not low or not high or high.y - low.y < 1 then low, high = {x = -0.95, y = -2.4, z = -0.65}, {x = 0.95, y = 2.4, z = 0.85} end      -- a middling car
      s = {low = {x = low.x, y = low.y, z = low.z}, high = {x = high.x, y = high.y, z = high.z}}
      if key then sizes[id] = s end
    end
    -- Whether the wheels belong to the box of a model nobody knows, so what it really has over the road counts when it makes sense.
    local tall, up = try("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", e, false), try("ENTITY::GET_ENTITY_UPRIGHT_VALUE", e)
    if type(tall) ~= "number" or type(up) ~= "number" or up < 0.95 or math.abs(tall + s.low.z) > 0.45 then tall = -s.low.z end
    return {low = s.low, high = s.high, tall = tall}
  end
  function K.plan(t, c, back)
    if t.deck then                               -- with its front at the cab, as far as the bed reaches; a long one stands over its end
      local near, far = c.high.y, -c.low.y
      if back then near, far = far, near end
      local y, z = t.deck.front - 0.3 - near, t.deck.z + c.tall + 0.02
      return {deck = true, x = 0.0, y = y, z = z, hook = y + near, long = near, axle = near + AXLE * far, pitch = 0.0, back = back == true,
        foot = {y = math.min(t.deck.rear, t.low.y) - near - 0.25, z = -t.tall + c.tall}, size = near + far}
    end
    local near, far = c.high.y, -c.low.y         -- from its middle to the end at the hook, and to the one on the road
    if back then near, far = far, near end
    local a = clamp(math.asin(math.min(1, LIFT / (AXLE * (near + far)))), LOW, HIGH)
    local shift = t.shift or {x = 0.0, y = 0.0, z = 0.0}
    return {x = shift.x, hook = shift.y + t.low.y - GAP, long = near * math.cos(a), axle = near * math.cos(a) + AXLE * far * math.cos(a), pitch = back and -a or a, back = back == true,
      z = shift.z - t.tall + RISE + AXLE * far * math.sin(a) + c.tall * math.cos(a)}
  end
  function K.at(p, turn)
    if p.deck then return {x = p.x, y = p.y, z = p.z}, {x = 0.0, y = 0.0, z = p.back and math.pi or 0.0} end
    turn = clamp(turn or 0, -BEND, BEND)
    return {x = p.x + p.long * math.sin(turn), y = p.hook - p.long * math.cos(turn), z = p.z}, {x = p.pitch, y = 0.0, z = turned(turn + (p.back and math.pi or 0))}
  end
  function K.pull(axle, hook, long)
    local x, y = hook.x - axle.x, hook.y - axle.y
    local d = math.sqrt(x * x + y * y)
    if d < 0.01 then return axle, nil end
    return {x = hook.x - x / d * long, y = hook.y - y / d * long}, math.atan(-x, y)
  end
  function K.side(truck, car, deck)
    local o = n("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", truck, pos(car))
    local t, c = K.box(truck), K.box(car)
    local far = math.sqrt(o.x * o.x + o.y * o.y)
    if o.y < math.min(t.low.y, deck and deck.rear or 0) - math.min(c.high.x - c.low.x, 2.2) / 2 and math.abs(o.x) < 7 and far < 22 then return "behind", far end
    return "elsewhere", far
  end
  -- Does it stand with its rear to the truck? Then it hangs by the rear, and nobody has to turn it round.
  function K.backwards(truck, car) return math.abs(turned(way(car) - way(truck))) > math.pi / 2 end

  local function world(truck, offset) return n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", truck, offset) end
  local function body(truck, o)
    local t = K.box(o.body or truck)
    t = {low = t.low, high = t.high, tall = t.tall, shift = o.shift, deck = o.deck}
    if o.body then t.tall = K.box(truck).tall end      -- the visible one hangs with its wheels on the road: the ground is that of the one that drives
    if o.shift then t.shift = {x = o.shift.x, y = o.shift.y, z = 0.0} end
    return t
  end
  local function goal(truck, car, o)
    local back = o.back
    if back == nil then back = K.backwards(truck, car) end
    local p = K.plan(body(truck, o), K.box(car), back)
    local off, r = K.at(p, 0)
    return world(truck, off), {x = r.x, y = 0.0, z = way(truck) + r.z}, p
  end
  local function lay(car, at, r)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", car, at, false, false, false, 0.0)
    n("ENTITY::SET_ENTITY_ROTATION", car, r, 2, true)
  end
  function K.put(truck, car, o)
    if not there(truck) or not there(car) then return nil, "it is gone" end
    local at, r = goal(truck, car, o or {})
    n("ENTITY::FREEZE_ENTITY_POSITION", car, true)
    lay(car, at, r)
    return true
  end
  -- o.on(): false ends it; o.clear(at): may it go there now? Somebody in the way is waited for.
  function K.draw(truck, car, o)
    if not there(truck) or not there(car) then return nil, "it is gone" end
    local to, r, plan = goal(truck, car, o)
    if plan.deck then to, r = world(truck, {x = 0.0, y = plan.foot.y, z = plan.foot.z}), {x = 0.0, y = 0.0, z = r.z} end      -- first to the foot of the bed
    local from, was = pos(car), n("ENTITY::GET_ENTITY_ROTATION", car, 2) or {x = 0.0, y = 0.0, z = way(car)}
    local size = K.box(car)
    local lies = math.abs(turned(was.y)) > 0.35 or math.abs(turned(was.x)) > 0.6
    local d = math.sqrt((to.x - from.x) ^ 2 + (to.y - from.y) ^ 2)
    local ms = clamp(d / 1.3 * 1000, 2500, 9000) + (lies and 2500 or 0)
    local lift = lies and math.max(0.2, (size.high.x - size.low.x) / 2 - size.tall + 0.25) or 0      -- on its side it is taller than on its wheels
    local dz, dr, dp = turned(r.z - was.z), turned(-was.y), turned(r.x - was.x)
    local k, last, waited = 0, vh.ticks(), nil
    n("ENTITY::FREEZE_ENTITY_POSITION", car, true)
    while k < 1 do
      vh.wait(0)
      local now = vh.ticks()
      if o.on and not o.on() then if there(car) then n("ENTITY::FREEZE_ENTITY_POSITION", car, false) end return nil, "called off" end
      if not there(truck) or not there(car) then return nil, "it is gone" end
      local nk = math.min(1, k + math.min(now - last, 100) / ms)
      last = now
      local e = nk * nk * (3 - 2 * nk)
      local at = {x = from.x + (to.x - from.x) * e, y = from.y + (to.y - from.y) * e, z = from.z + (to.z - from.z) * e + lift * math.sin(math.pi * math.min(1, e * 1.4))}
      if o.clear and not o.clear(at) then
        waited = waited or now
        if now - waited > 15000 then n("ENTITY::FREEZE_ENTITY_POSITION", car, false) return nil, "somebody stands in the way" end
      else
        waited, k = nil, nk
        local s = math.min(1, e * (lies and 1.8 or 1))      -- first onto its wheels, then along
        lay(car, at, {x = was.x + dp * s, y = was.y + dr * s, z = was.z + dz * e})
      end
    end
    if plan.deck then return K.ramp(truck, car, o, false, plan) end
    return true
  end
  -- Between the foot of the bed and its place on it. Its nose goes up first and comes level when its wheels are on the bed.
  local RAMP = 5500
  -- While it slides it touches nothing. Is the truck gone just then, or this part switched off (K.stop), the car would fall through the road.
  local sliding = {}                             -- car as text -> the car
  local function solid(car)
    sliding[tostring(car)] = nil
    if not there(car) then return end
    n("ENTITY::SET_ENTITY_COLLISION", car, true, true, false)
    n("ENTITY::FREEZE_ENTITY_POSITION", car, false)
  end
  function K.onRamp(p, k)                        -- 0: on the road behind the truck, 1: in its place; in metres from the truck, and how steep
    local y = p.foot.y + (p.y - p.foot.y) * k
    local up = clamp((y - p.foot.y) / p.size, 0, 1)
    local a = math.sin(math.pi * up) * math.asin(clamp((p.z - p.foot.z) / p.size, 0, 0.5))
    return {x = 0.0, y = y, z = p.foot.z + (p.z - p.foot.z) * up}, p.back and -a or a
  end
  function K.ramp(truck, car, o, down, plan)
    if not there(truck) or not there(car) then return nil, "it is gone" end
    if not plan then local _ _, _, plan = goal(truck, car, o) end
    if not plan.deck then return true end
    if down and n("ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY", car, truck) == true then n("ENTITY::DETACH_ENTITY", car, true, false) end
    n("ENTITY::FREEZE_ENTITY_POSITION", car, true)
    sliding[tostring(car)] = car
    n("ENTITY::SET_ENTITY_COLLISION", car, false, false, false)      -- it slides over the bed and not against it
    local k, last, waited, why = 0, vh.ticks(), nil, nil
    while k < 1 do
      vh.wait(0)
      if not there(truck) or not there(car) then solid(car) return nil, "it is gone" end
      local now = vh.ticks()
      if o.on and not o.on() then why = "called off" break end
      local nk = math.min(1, k + math.min(now - last, 100) / RAMP)
      last = now
      local e = nk * nk * (3 - 2 * nk)
      local off, a = K.onRamp(plan, down and 1 - e or e)
      local at = world(truck, off)
      if o.clear and not o.clear(at) then
        waited = waited or now
        if now - waited > 15000 then why = "somebody stands in the way" break end
      else
        waited, k = nil, nk
        lay(car, at, {x = a, y = 0.0, z = way(truck) + (plan.back and math.pi or 0)})
      end
    end
    sliding[tostring(car)] = nil
    n("ENTITY::SET_ENTITY_COLLISION", car, true, true, false)
    if down or why then n("ENTITY::FREEZE_ENTITY_POSITION", car, false) end
    if why then return nil, why end
    return true
  end

  -- ---------------------------------------------------------------- fastened
  local function fasten(h, turn)
    local off, r = K.at(h.plan, turn)
    h.turn, h.last = turn, vh.ticks()
    -- the whole vehicle, no part of it; radians; no collision between them, and the angles in the order of the game (2), as with the cuffs
    n("ENTITY::ATTACH_ENTITY_TO_ENTITY", h.car, h.truck, 0, off, r, false, false, false, false, 2)
  end
  local function hook(h)
    local p, a = pos(h.truck), way(h.truck)
    return {x = p.x + math.cos(a) * h.plan.x - math.sin(a) * h.plan.hook, y = p.y + math.sin(a) * h.plan.x + math.cos(a) * h.plan.hook}, a
  end
  function K.on(truck, car, o)
    o = o or {}
    if not there(truck) or not there(car) then return nil, "it is gone" end
    local _, _, p = goal(truck, car, o)
    local h = {truck = truck, car = car, body = o.body, plan = p, stiff = o.stiff == true, since = vh.ticks(), bad = 0, tall = K.box(truck).tall, turns = 0}
    try("VEHICLE::SET_VEHICLE_HANDBRAKE", car, false)
    n("ENTITY::FREEZE_ENTITY_POSITION", car, false)
    fasten(h, 0)
    local at, a = hook(h)
    h.axle = {x = at.x + math.sin(a) * p.axle, y = at.y - math.cos(a) * p.axle}
    held[#held + 1] = h
    log("fastened %s, %.1f m behind its middle, lifted %.0f degrees, middle %.2f m over the road", p.back and "by its rear" or "by its front", -(p.hook - p.long), math.deg(math.abs(p.pitch)), p.z + h.tall)
    return h
  end
  local function drop(h) for i = #held, 1, -1 do if held[i] == h then table.remove(held, i) end end end
  function K.off(h)
    if not h or h.over then return end
    h.over = true
    drop(h)
    if not there(h.car) then return end
    n("ENTITY::DETACH_ENTITY", h.car, true, true)
    if h.plan.deck and there(h.truck) and not h.down then lay(h.car, world(h.truck, {x = 0.0, y = h.plan.foot.y, z = h.plan.foot.z + 0.1}), {x = 0.0, y = 0.0, z = way(h.truck) + (h.plan.back and math.pi or 0)}) end      -- never left on the bed
    n("ENTITY::FREEZE_ENTITY_POSITION", h.car, false)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", h.car, true, 0, false)
    try("PHYSICS::ACTIVATE_PHYSICS", h.car)
    log("let go after %.0f s, fastened anew %d times, furthest off its place %.2f m", (vh.ticks() - h.since) / 1000, h.turns, h.worst or 0)
  end
  -- For the test as well: how far from its place, how high over the road, how steep the truck stands.
  function K.measure(h)
    local o = n("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", h.truck, pos(h.car))
    local want = K.at(h.plan, h.turn)
    local tall, up = try("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", h.truck, false), try("ENTITY::GET_ENTITY_UPRIGHT_VALUE", h.truck)
    return {off = math.sqrt((o.x - want.x) ^ 2 + (o.y - want.y) ^ 2 + (o.z - want.z) ^ 2), at = o, tall = tonumber(tall), up = tonumber(up), speed = tonumber((n("ENTITY::GET_ENTITY_SPEED", h.truck))) or 0,
      car = tonumber(try("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", h.car, false)), on = n("ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY", h.car, h.truck) == true}
  end
  function K.look(h, now)
    if h.over then return "it was let go" end
    if not there(h.truck) or not there(h.car) then return "one of the two is gone" end
    if now - h.since < 15000 or now - (h.seen or -1e9) >= 1000 then
      h.seen = now
      local m = K.measure(h)
      h.worst = math.max(h.worst or 0, m.off)
      local why = not m.on and "it does not hang there" or m.off > AWRY and "it is not where it belongs" or (m.up and m.up < 0.75 or m.tall and m.tall > h.tall + SHAKES or m.speed > 35) and "the truck is shaken" or nil
      if why then
        h.bad = h.bad + 1
        if h.bad >= LOST then log("%s: %.2f m off, truck %.2f m over the road, upright %.2f, %.1f m/s", why, m.off, m.tall or -1, m.up or -1, m.speed) return why end
      else h.bad = 0 end
    end
  end
  local function frame()
    for i = #held, 1, -1 do
      local h = held[i]
      if not there(h.car) or not there(h.truck) then table.remove(held, i)
      else
        n("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", h.car, h.truck, true)
        if not h.stiff and not h.plan.deck and vh.ticks() - h.last >= EVERY then
          local at, a = hook(h)
          local axle, head = K.pull(h.axle, at, h.plan.axle)
          h.axle = axle
          local turn = head and clamp(turned(head - a), -BEND, BEND) or h.turn
          if math.abs(turn - h.turn) > STEP then h.turns = h.turns + 1 fasten(h, turn) else h.last = vh.ticks() end
        end
      end
    end
  end
  vh.on_frame(function() if #held > 0 and not (vh.has("paused") and vh.paused()) then frame() end end)
  function K.count() return #held end
  function K.stop()
    for _, car in pairs(sliding) do solid(car) end      -- before K.off puts it onto its wheels
    for i = #held, 1, -1 do K.off(held[i]) end
  end
  return K
end

-- A round: something that is played step by step and takes a while, such as a shift, a course or a lesson. It is written down like a story and
-- runs in a waiting function; everything here waits without holding the game. The same file lies in City careers and Work
-- (tests/stage_copies_test.py keeps the copies equal). Needs stage.lua (S), free.lua and stand.lua.
--   local R = load(vh.read_file("round.lua"), "=round")()(vh, S, {name = "Work", log = fn, people = fn, cars = fn})
--   R.start(c, story, over)   c = {title}: story(c) is played, over(c, why) is called once. why: nil when it was played to the end, else "stopped",
--                             "mission", "died", "loaded", "arrested", "never came" or what R.stop was given
--   R.stop(why)               ends it from outside; whatever it had put into the world is given back first
-- Only inside a story:
--   R.go(at, text, {radius, foot, meet, things, colour, tick})   until the player is there. meet: S.person's table, put there while nobody looks -> person or nil
--   R.key(at, text, radius)   until the key was pressed there, on foot       R.act(text, posture, seconds)   work for some seconds, on the spot
--   R.ask{name, text, options, ped, seconds} -> id, or nil without an answer R.tell(name, text, ped)   somebody says something
--   R.yes(name, text, yes, no) -> true, false, or nil; also at the wheel     R.nap(ms)
--   R.car(models, road, heading) -> the car or nil                           R.bye(person)
--   R.spot(from, to, side) -> a place beside a road, its direction in radians     R.beside(at, r, forward, right)
-- Roads are known only about 400 m around the player. A place from further away has at.open = true (and at.r, its direction): R.go puts it beside
-- its road on the way there, and whoever waits there with it. So use at and at.r after R.go, not a copy of before.
-- c.goal is where the player has to go now, c.hurt how much their car has lost since the last R.fresh(). R.pace makes work and talks shorter (tests).
-- People and cars are extras: without spawning, or when three people are about already, there is a voice behind the door and your own car does.

return function(vh, S, o)
  local R = {pace = 1}
  local n = vh.native
  local free = load(vh.read_file("free.lua"), "=free")()(vh, S)
  local stand = load(vh.read_file("stand.lua"), "=stand")()(vh, S, function(text) o.log("%s", text) end)
  local STOP = {}                                 -- what is thrown when a round ends before its story
  local IDLE = 600000                             -- this long without coming nearer: they do not come any more
  local LINE = "round"
  local cur

  function R.now() return cur end
  local function allowed(fn) return fn == nil or fn() ~= false end
  local function unmark(c) if c.mark then vh.marker_remove(c.mark); c.mark = nil end end
  local function unprompt(c) if c.prompt then vh.note_close(c.prompt); c.prompt = nil end end
  local function clean(c)
    unmark(c)
    unprompt(c)
    if c.panel then vh.note_close(c.panel); c.panel = nil end
    vh.task_line(LINE)
    vh.emit("guide_off", {from = o.name})
    if c.posed and S.me() then S.still(S.me()); c.posed = nil end
    for _, q in ipairs(c.people) do S.leave(q, "over") end
    for _, set in ipairs(c.sets) do S.strike(set) end
    if c.car and S.there(c.car) then vh.release(c.car) end
    c.people, c.sets, c.car, c.goal, c.line = {}, {}, nil, nil, nil
  end
  local function finish(c, why)
    if c.ended then return end
    c.ended = true
    clean(c)
    if cur == c then cur = nil end
    if c.over then c.over(c, why) end
  end
  function R.stop(why) if cur then finish(cur, why or "stopped") return true end return false end
  function R.start(c, story, over)
    if cur then return false end
    c.people, c.sets, c.hurt, c.over, c.since, c.ended = {}, {}, 0, over, vh.ticks(), nil
    cur = c
    vh.after(0, function()
      if c.ended then return end
      local ok, err = pcall(story, c)
      if not ok and err ~= STOP then error(err, 0) end
      if ok then finish(c) end
    end)
    return true
  end

  -- ---------------------------------------------------------------- waiting
  local function still(c) if cur ~= c or c.ended then error(STOP, 0) end end
  local function out(c, why) finish(c, why); error(STOP, 0) end
  local function watch(c)                         -- the car: what it has lost since the last look
    local me = S.me()
    local car = me and S.car(me)
    if car then
      local health = tonumber((n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)))      -- 1 is whole
      if health and c.rides == tostring(car) and c.health and health < c.health then c.hurt = c.hurt + (c.health - health) end
      c.rides, c.health = tostring(car), health
    end
  end
  function R.fresh() if cur then cur.hurt, cur.health = 0, nil end end
  function R.nap(ms)
    local c = cur
    local till = vh.ticks() + ms
    repeat
      if c.line then vh.task_line(LINE, c.line) end
      vh.wait(math.max(10, math.min(400, till - vh.ticks())))
      still(c)
      if not vh.paused() then
        if not S.me() or not S.alive(S.me()) then out(c, "died") end
        if vh.has("mission") and vh.mission() == true then out(c, "mission") end
        watch(c)
      end
    until vh.ticks() >= till
  end
  local function beat(ms) return math.max(40, math.floor(ms * math.min(1, R.pace))) end      -- how often it looks
  function R.line(left, mid, right, progress) if cur then cur.line = left and {left = left, mid = mid, right = right, progress = progress} or nil; if not left then vh.task_line(LINE) end end end

  -- ---------------------------------------------------------------- places
  function R.beside(at, r, fwd, right) return {x = at.x - math.sin(r) * fwd + math.cos(r) * right, y = at.y + math.cos(r) * fwd + math.sin(r) * right, z = at.z} end
  local NEAR, FAR = 250, 380                      -- as far as roads are surely known
  local function used(c, at) for _, u in ipairs(c and c.used or {}) do if S.far(u, at) < 60 then return true end end return false end
  local function ring(c, here, from, to, side)
    local best, br, bs
    for i = 1, 16 do
      local a, d = math.random() * 2 * math.pi, from + math.random() * (to - from)
      local road, h = vh.road_near({x = here.x + math.cos(a) * d, y = here.y + math.sin(a) * d, z = here.z})
      if road then
        local r = math.rad(h or 0)
        local at = R.beside(road, r, 0, side or 5)
        local off = math.abs(S.far(at, here) - (from + to) / 2) + (used(c, at) and 1000 or 0)
        if not best or off < bs then best, br, bs = at, r, off end
        if bs <= (to - from) / 2 then break end
      end
    end
    return best, br
  end
  function R.spot(from, to, side, around, list)   -- not nearer than 60 m to one of c.used. list: addresses {x, y, z}, for ways longer than roads are known
    local c = cur
    local here = around or S.pos(S.me())
    local best, br = ring(c, here, from, to, side)
    if not best and list then
      local hits = {}
      for _, q in ipairs(list) do local d = S.far(q, here) if d >= from and d <= to and not used(c, q) then hits[#hits + 1] = q end end
      local q = hits[1] and hits[math.random(#hits)]
      if q then best, br = {x = q.x, y = q.y, z = q.z, open = true}, 0 end
    end
    if not best and to > FAR then best, br = ring(c, here, math.min(from, NEAR), FAR, side) end
    if best and c then c.used = c.used or {}; c.used[#c.used + 1] = best end
    if best then return {x = best.x, y = best.y, z = best.z, r = br, open = best.open}, br end
    return {x = here.x + from, y = here.y, z = here.z, r = 0, open = true}, 0      -- no road in reach: in the open, straight on
  end
  local function settle(at, p)                    -- it is near enough now: beside its road, and what stands around it is turned with it
    local road, h = vh.road_near({x = at.x, y = at.y, z = at.z})
    if not road or S.far(road, at) > 150 then return false end
    local r = math.rad(h or 0)
    local to, turn = R.beside(road, r, 0, 5), r - (at.r or 0)
    local function move(q)
      if not q or not q.at then return end
      local dx, dy = q.at.x - at.x, q.at.y - at.y
      q.at = {x = to.x + dx * math.cos(turn) - dy * math.sin(turn), y = to.y + dx * math.sin(turn) + dy * math.cos(turn), z = to.z}
      if q.heading then q.heading = q.heading + turn end
    end
    move(p.meet)
    for _, q in ipairs(p.things or {}) do move(q) end
    at.x, at.y, at.z, at.r, at.open = to.x, to.y, to.z, r, nil
    return true
  end
  local function kph(metres) if vh.units() == "imperial" then return metres < 320 and string.format("%d yd", math.floor(metres * 1.0936)) or string.format("%.1f mi", metres / 1609.344) end return metres < 1000 and string.format("%d m", math.floor(metres)) or string.format("%.1f km", metres / 1000) end
  R.dist = kph
  local function mark(c, at, name, colour)
    unmark(c)
    c.goal = {x = at.x, y = at.y, z = at.z}
    c.mark = vh.marker_add(c.goal, "objective")
    if c.mark and vh.has("marker_colour") then vh.marker_colour(c.mark, colour or "yellow") end
    if c.mark and vh.has("marker_name") then vh.marker_name(c.mark, name) end
  end

  -- ---------------------------------------------------------------- people, things, a car
  function R.meet(p)                              -- -> the person, or nil: then it is a voice
    local c = cur
    if not allowed(o.people) or S.room() == 0 then return nil end
    p.model = p.model or S.passer(90) or {"a_f_x_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"}
    p.far = p.far or 220
    local q, why = S.person(p)
    if not q then o.log("nobody stands there: %s", tostring(why)) return nil end
    c.people[#c.people + 1] = q
    return q
  end
  function R.bye(q, how)
    if not q then return end
    S.leave(q, "done", how)
    for i = #cur.people, 1, -1 do if cur.people[i] == q then table.remove(cur.people, i) end end
  end
  function R.things(list)
    local c = cur
    if not allowed(o.people) then return nil end
    local set = S.things(list)
    if set and (cur ~= c or c.ended) then S.strike(set) end
    still(c)
    if set then c.sets[#c.sets + 1] = set end
    return set
  end
  function R.strike(set)
    if not set then return end
    S.strike(set)
    for i = #cur.sets, 1, -1 do if cur.sets[i] == set then table.remove(cur.sets, i) end end
  end
  function R.car(models, road, r)                 -- one that waits beside the road. nil: there is none, and why
    local c = cur
    if not allowed(o.cars) then return nil, "off" end
    local at, way, lane, why = free.near(road, r, 5, 40)
    if not at then return nil, tostring(why) end
    local key = S.model(models)
    local e = key and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.5}, way)
    if not e or e == 0 then return nil, "it cannot be made" end
    if cur ~= c or c.ended then vh.release(e) error(STOP, 0) end
    c.car = e
    local ready, ok, crowded
    stand(e, lane, way, function(a, b) ready, ok, crowded = true, a, b end, free)
    while not ready do R.nap(200) end
    if not ok or crowded then
      if S.there(e) then vh.release(e) end
      c.car = nil
      return nil, crowded and "no room" or "gone"
    end
    return e
  end

  -- ---------------------------------------------------------------- the way there
  function R.go(at, text, p)
    p = p or {}
    local c = cur
    local function show()
      mark(c, at, text, p.colour)
      vh.emit("guide_to", {name = text, x = at.x, y = at.y, z = at.z, from = o.name})
    end
    show()
    local best, since, began = nil, vh.ticks(), vh.ticks()
    local q, set, tried
    while true do
      local me = S.me()
      local d = S.far(S.pos(me), at)
      if at.open and d < FAR and not tried and settle(at, p) then show() d = S.far(S.pos(me), at) end
      if (p.meet or p.things) and not tried and d < 140 and d > 14 and (d > 95 or not S.seen(at)) then      -- while nobody looks. Always in view: a voice
        tried = true
        if p.meet then q = R.meet(p.meet) end
        if p.things then set = R.things(p.things) end
      end
      if d <= (p.radius or 9) and not (p.foot and S.car(me)) then break end
      local now = vh.ticks()
      if not best or d < best - 15 then best, since = d, now end
      if now - since > IDLE then out(c, "never came") end
      if p.tick then p.tick(d, now - began) end
      R.line(text, c.title, d <= (p.radius or 9) and "Get out" or kph(d))
      R.nap(beat(300))
    end
    vh.emit("guide_off", {from = o.name})
    if p.meet and q and not S.alive(q.ped) then q = nil end
    return q, set, vh.ticks() - began
  end
  function R.key(at, text, radius)
    local c, used = cur, false
    c.goal = {x = at.x, y = at.y, z = at.z}
    c.prompt = vh.prompt{text = text, at = c.goal, radius = radius or 3.5, on_use = function() used = true end}
    local since = vh.ticks()
    while not used do
      local d = S.far(S.pos(S.me()), at)
      if d < 25 then since = math.max(since, vh.ticks() - IDLE + 180000) end
      if vh.ticks() - since > IDLE then out(c, "never came") end
      R.line(text, c.title, d > (radius or 3.5) and kph(d) or nil)
      if not c.prompt then                        -- no room for another prompt: whoever stands there does it
        if d < 3 and not S.car(S.me()) then break end
      end
      R.nap(beat(150))
      if used and S.car(S.me()) then used = false; vh.notify("Get out of the car first") end
    end
    unprompt(c)
  end
  function R.act(text, pose, seconds)
    local c = cur
    local ms, begun = math.max(beat(200), seconds * 1000 * R.pace), nil
    while true do
      local me = S.me()
      local from = S.pos(me)
      S.pose(me, pose)
      c.posed, begun = true, vh.ticks()
      local moved
      while vh.ticks() - begun < ms do
        R.line(text, c.title, nil, (vh.ticks() - begun) / ms)
        R.nap(math.min(200, ms))
        if S.far(S.pos(S.me()), from) > 2.5 then moved = true break end
      end
      S.still(S.me())
      c.posed = nil
      if not moved then break end
      vh.notify("Stay where you are while you work")
      R.key(from, "Go on: " .. text)
    end
    R.line(nil)
  end

  -- ---------------------------------------------------------------- talking
  function R.ask(p)
    local c = cur
    for try = 1, 3 do
      local answer, why, done
      local id
      for _ = 1, 20 do
        id = vh.talk{name = p.name, text = p.text, ped = p.ped, side = p.side, level = p.level, options = p.options or {}, seconds = p.seconds or 60, on_answer = function(a, w) answer, why, done = a, w, true end}
        if id then break end
        R.nap(500)
      end
      if not id then return nil end
      c.panel = id
      while not done do R.nap(beat(100)) end
      c.panel = nil
      if answer or why ~= "scene" and why ~= "unseen" or try == 3 then return answer end      -- a scene of the game took the question away: once more
      R.nap(1500)
    end
  end
  function R.tell(name, text, ped) return R.ask{name = name, text = text, ped = ped, seconds = math.max(1, math.floor((3 + #text / 18) * R.pace + 0.5))} end
  function R.yes(name, text, yes, no, ped)
    local c, answer, done = cur, nil, nil
    local id = vh.call{name = name, text = text, yes = yes, no = no, ped = ped, seconds = 25, on_answer = function(a) answer, done = a, true end}
    if not id then return nil end
    c.panel = id
    while not done do R.nap(beat(100)) end
    c.panel = nil
    if answer then return answer == "yes" end
  end
  vh.on("player_spawned", function() R.stop("loaded") end)
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then R.stop("arrested") end end)
  vh.on("own_arrest", function() R.stop("arrested") end)
  vh.on_stop(function() R.stop("switched off") end)
  return R
end

-- Cases, the legwork: what the new steps of inquiry.lua do in the street. play.lua goes on playing everything else and stays as it is
-- (Strange Leonida has the same file); this file stands in front of it: call W.tick where E.tick was called.
--   examine   what lies at a place, each thing at its own spot. The order counts: one look can spoil another
--   watch     a door, from across the street: people come one after the other, and only what you really look at was seen
--   knock     the houses round a place, at the hour when somebody opens. The talks themselves are steps of the engine
--   follow, wary   whoever you follow stops now and then and looks round. Stand still, or have a wall between you
-- read, question and accuse need nothing here: they are talks and decisions whose answers come out of what is known.
-- H: tell(text), clue(name, odds), save(state).
return function(vh, S, M, E, H)
  local W, DO = {}, {}
  local LINE = "case"
  local function n(name, ...) return vh.native(name, ...) end
  local function metres(m) return vh.units() == "imperial" and (m < 300 and string.format("%d yd", math.floor(m * 1.0936)) or string.format("%.1f mi", m / 1609.344)) or m < 1000 and string.format("%d m", math.floor(m)) or string.format("%.1f km", m / 1000) end
  local function line(left, mid, right, o) o = o or {}; vh.task_line(LINE, {left = left, mid = mid, right = right, progress = o.progress, warn = o.warn}) end
  local function prompt(run, o) local id = vh.prompt(o); if id then run.prompts[#run.prompts + 1] = id end return id end
  local function hear(run, name) if name and not run.has[name] then H.clue(name, M.add(run.story, run.has, name)) end end
  -- Beside the road, so many metres along it from a place. Also where the houses of "knock" are.
  function W.along(at, metres_)
    local r, deg = vh.road_near({x = at.x, y = at.y, z = at.z})
    local h = math.rad(deg or 0)
    local p = {x = at.x - math.sin(h) * metres_, y = at.y + math.cos(h) * metres_, z = at.z}
    if not r then return p end
    local q, way = vh.road_near(p)
    if not q or S.far(q, p) > 40 or math.abs(q.z - at.z) > 8 then return p end
    local b = S.beside(q, p, way, 6.5)
    return b
  end
  local function spot(pl)                          -- as in play.lua: between the place and the road
    if pl.spot then return pl.spot end
    local r, deg = vh.road_near({x = pl.x, y = pl.y, z = pl.z})
    if not r or S.far(r, pl) > 90 then return {x = pl.x, y = pl.y, z = pl.z} end
    pl.spot = S.beside(r, pl, deg, 6.5)
    return pl.spot
  end

  -- ---------------------------------------------------------------- a place, piece by piece
  local function looks(run) local out = {}; for _, w in ipairs(run.step.routes(run.has)) do if w.look then out[#out + 1] = w.look end end return out end
  local function see(run, s, l)
    if E.running() ~= run or run.s ~= s then return end
    run.has[l.mark] = true
    vh.note{kind = "info", title = H.tr(l.name), text = E.fill(l.text), seconds = 12}
    for _, k in ipairs(l.gives) do hear(run, k) end
    local gone
    for _, id in ipairs(l.spoils) do
      for _, o in ipairs(run.step.looks) do if o.id == id and not run.has[o.mark] then run.has[o.mark] = true; gone = o end end
    end
    if gone then H.tell("you walked over something there. It is no use any more") end
    for id, p in pairs(s.offers) do if run.has[p.look.mark] then vh.note_close(p.id); s.offers[id] = nil end end
    H.log("step %s: looked at %s%s", run.step.label, l.id, gone and ", " .. gone.id .. " is spoilt" or "")
    H.save(E.state())
  end
  function DO.examine(run, st, s, here, to)
    local d = S.far(here, to)
    if not s.offers then
      if d > 35 then return line(run.places[st.place].name, nil, metres(d)) end
      s.offers, s.near, s.turn = {}, 0, math.random() * 6.28
      s.enough = prompt(run, {text = "I have seen enough", at = to, radius = 2.5, on_use = function() if E.running() == run and run.s == s then E.done("next") end end})
    end
    local list = looks(run)
    if #list == 0 then
      s.over = (s.over or 0) + 0.5
      if s.over >= 1.5 then E.done("next") end
      return
    end
    if d < 25 then s.near = s.near + 0.5 end
    local wide = s.near > 50                         -- a spot may lie behind a wall: after a while they are offered where you stand, one by one
    if wide and not s.wide then s.wide = true; for id, p in pairs(s.offers) do vh.note_close(p.id); s.offers[id] = nil end end
    for i, l in ipairs(st.looks) do
      local there = false
      for _, o in ipairs(list) do there = there or o == l end
      if there and not s.offers[l.id] and (not wide or next(s.offers) == nil) then
        local a, r = s.turn + i * 6.28 / #st.looks, 4.5 + i % 2 * 2
        local at = wide and here or {x = to.x + math.sin(a) * r, y = to.y + math.cos(a) * r, z = to.z}
        local id = prompt(run, {text = "Look closer: " .. H.tr(l.name), at = at, radius = wide and 20 or 2.8, on_use = function() see(run, s, l) end})
        if id then s.offers[l.id] = {id = id, look = l, at = at} end
      end
    end
    line("Look round", #list == 1 and "one thing left" or #list .. " things left", d > 25 and metres(d) or nil)
  end

  -- ---------------------------------------------------------------- a door
  local function comes(run, st, s, to)               -- the next one, from the side you do not look at
    local who = s.plan[s.i]
    local at
    for _, m in ipairs({32, -32, 45, -45}) do local p = W.along(to, m); if not S.seen(p) then at = p break end at = at or p end
    local look = run.story.people[who].look
    local tag = "door " .. who
    local q, why = S.person{model = look == "passer" and S.passer() or M.LOOKS[look][1] and M.LOOKS[look] or M.LOOKS.man, at = at, name = run.story.people[who].name, gone = function(how, q)
      if run.cast[tag] == q then run.cast[tag] = nil; s.gone = how end
    end}
    if not q then
      s.fails, s.nextAt = (s.fails or 0) + 1, vh.ticks() + 4000
      H.log("watch: %s cannot come (%s), try %d", who, why, s.fails)
      return
    end
    run.cast[tag] = q
    s.q, s.tag, s.state, s.since, s.gone = q, tag, "comes", vh.ticks(), nil
    n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", q.ped, {x = to.x, y = to.y, z = to.z}, 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
  end
  function DO.watch(run, st, s, here, to, now)
    local d = S.far(here, to)
    if not s.plan then
      if d > 55 then return line(run.places[st.place].name, nil, metres(d)) end
      s.plan = {st.who}
      if st.with then table.insert(s.plan, math.random(2), st.with) end
      s.i, s.saw, s.close, s.away, s.startAt = 1, 0, 0, 0, now
      s.gap = st.seconds * 1000 / (#s.plan + 1)
      s.nextAt = now + s.gap * 0.6
    end
    s.close = d < 9 and s.close + 0.5 or math.max(0, s.close - 0.1)
    s.away = d > 70 and s.away + 0.5 or 0
    if s.close >= 5 then H.tell("nobody comes while you stand in the door yourself") return E.done("failed") end
    if s.away >= 10 then return E.done("failed") end
    local main = s.plan[s.i] == st.who
    local looking = false
    if s.q then
      local there = run.cast[s.tag] == s.q and S.alive(s.q.ped)
      local p = there and S.pos(s.q.ped)
      if there then
        looking = d >= 9 and d <= 70 and S.seen(p) and S.far(p, here) < 75
        if s.state == "comes" and (S.far(p, to) < 3 or now - s.since > 30000) then
          s.state, s.since = "stands", now
          S.still(s.q.ped)
          S.pose(s.q.ped, "phone")
        end
        if s.state == "stands" and main and looking then s.saw = s.saw + 0.5 end
      end
      if not there or s.state == "stands" and now - s.since > 8000 then
        if there then run.cast[s.tag] = nil; S.leave(s.q, "done") end
        s.q, s.i, s.fails, s.nextAt = nil, s.i + 1, 0, now + s.gap * 0.3
      end
    elseif s.i > #s.plan then return E.done(s.saw >= 2 and "next" or "failed")
    elseif (s.fails or 0) >= 3 then                  -- nobody can be made: whoever waited has seen them
      if main then s.saw = 9 end
      s.i, s.fails, s.nextAt = s.i + 1, 0, now + 1000
    elseif now >= s.nextAt then comes(run, st, s, to) end
    line("Watch the door", d < 12 and "too close" or d > 60 and "too far away" or s.q and s.state == "stands" and (looking and "somebody stands there" or "look at the door") or "nobody is there", nil, {warn = d < 12 or d > 60 or s.state == "stands" and s.q ~= nil and not looking})
  end

  -- ---------------------------------------------------------------- the houses round a place
  function W.open(hours)                             -- does somebody open at this hour
    if not hours then return true end
    local h, a, b = S.hour(), hours[1], hours[2]
    if a < b then return h >= a and h < b end
    return h >= a or h < b
  end
  function DO.knock(run, st, s, here, to)
    local d = S.far(here, to)
    if not W.open(st.hours) then
      if d < 25 and not s.skip then s.skip = prompt(run, {text = "Go on without them", at = to, radius = 25, on_use = function() if E.running() == run and run.s == s then E.done("next") end end}) end
      return line("Nobody opens at this hour", string.format("%d:00 to %d:00", st.hours[1], st.hours[2]), d > 25 and metres(d) or nil, {warn = true})
    end
    if d > 30 then return line(run.places[st.place].name, nil, metres(d)) end
    E.go(st.routes(run.has)[1].go)
  end

  -- ---------------------------------------------------------------- somebody who looks round
  local function wary(run, st, s, now)
    local q, me = run.cast[st.who], S.me()
    if not s.walking or not q or not S.alive(q.ped) then return end
    s.lookAt = s.lookAt or now + 11000 + math.random(6000)
    if not s.halt then
      if now < s.lookAt then return end
      s.halt, s.haltAt, s.stood, s.faced = "stops", now, S.pos(q.ped), n("ENTITY::GET_ENTITY_HEADING", q.ped) or 0      -- the sign: first they stop
      n("TASK::TASK_STAND_STILL", q.ped, 6000)
      if not run.warned then run.warned = true; H.tell("they have heard something. Stand still, or get behind something") end
    elseif s.halt == "stops" and now - s.haltAt >= 1500 then
      s.halt = "looks"
      n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", q.ped, me, 3000, 0.0, 0.0, 0.0)
    elseif s.halt == "looks" then
      local moves = (n("ENTITY::GET_ENTITY_SPEED", S.car(me) or me) or 0) > 0.8
      if moves and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", q.ped, me, true, false) == true then s.doubt = s.doubt + 0.32 end
      if now - s.haltAt >= 4800 then
        H.log("tail: %s looked round, moved %.1f m while standing, turned %.0f degrees, doubt %.2f", st.who, S.far(S.pos(q.ped), s.stood), math.abs((math.deg((n("ENTITY::GET_ENTITY_HEADING", q.ped) or 0) - s.faced) + 180) % 360 - 180), s.doubt)
        s.halt, s.lookAt, s.taskAt, s.still = nil, now + 11000 + math.random(6000), -1e9, 0      -- and on they walk (play.lua gives the way anew)
        return
      end
    end
    s.taskAt, s.still = now, 0                       -- they stand because they look, not because they are stuck
    line(H.tr(run.story.people[st.who].name), s.halt == "looks" and "they look round: stand still" or "they stop", metres(S.far(S.pos(q.ped), S.pos(me))), {progress = math.min(1, s.doubt), warn = true})
  end

  function W.tick(me, now)                           -- twice a second, in place of E.tick
    local run = E.running()
    if not run then return end
    local st = run.step
    local fn = DO[st.kind]
    if fn then
      if not run.entered then return E.go(st.label) end      -- a mission or a load is over: the step begins again. What was looked at stays so
      return fn(run, st, run.s, S.pos(me), spot(run.places[st.place]), now)
    end
    E.tick(me, now)
    if st.wary and E.running() == run and run.step == st then wary(run, st, run.s, now) end
  end
  function W.look(id) local run = E.running(); for _, l in ipairs(run and run.step.looks or {}) do if l.id == id then see(run, run.s, l) end end end      -- for the tests
  W.DOING = {examine = "Look at it piece by piece", watch = "Watch the door", knock = "Ask the neighbours"}
  return W
end

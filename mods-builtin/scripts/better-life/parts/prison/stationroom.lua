-- stationroom.lua: a visit to the real rooms of the police station of Hamlet. The same file lies in Prison, City services and Police duty.
--   local R = load(vh.read_file("stationroom.lua"), "=stationroom")()(vh, {n = n, S = S, I = the loader of inside.lua, id = mod, log = log})
--   R.at(p, any)   is the way in near this place (25 m), and has the game not refused the rooms in this session. any: p is another police
--                  station. They are shells in the game, so they borrow these rooms: in from the dark, and out again where you stood. Your car
--                  is held meanwhile, and a save made in there leads out at your own station (store "station_of_" and the mod)
--   R.open(o)      from a timer: dark, in, one officer of ours who looks at you, light. -> the visit {ped, at, back, q = the officer}, or
--                  nil and why; then you stand where you were. o = {name, caption, pose, still, gone, moves, way}: still(): does it still
--                  make sense; gone(why): it ended before you closed it; moves: the mod itself takes you away then (Prison)
--                  way: "prisoners", "evidence" or a list of them (the nearest counts): at the station itself you go in by that
--                  door on your own feet, nothing goes dark, and what was locked is locked again behind you. Prison sets you down before it.
--                  When the game knows no door there, or no officer can stand behind it, it is the way of before. R.STAYED: you did not go in
--   R.ask(x, text, options, seconds)   from a timer: the officer says it and waits. -> the id of the answer, or nil
--   R.close(v, to) from a timer: dark, the officer is gone, out again (to: another place than the one you came from), light
--   R.drop(why)    it is over at once: death, a load, another character, a mission. R.stop(): switched off, you are out at once
-- Nobody is arrested for being where a mod asked them to go. Twice on 25 December 2026 stars came when the player was put there and stood
-- outside the door. So: never in with stars or shortly after a deed; stars that come in there or in the twelve seconds after it go again and
-- the officers let go of you, five times at most, then you are brought out. Stars for something you did are yours: they are never touched, you are only brought out with them.
-- In testing: no scene in there has been seen in the game yet.
return function(vh, H)
  local n, S = H.n, H.S
  local ID, HOUSE = H.id, "hamlet"
  local MODELS = {"s_m_x_ca_policeambient_00", "s_f_x_ca_policeambient_00"}
  local DOOR = {x = -2654.6, y = -3530.5, z = 9.4}      -- outside that station: for whoever has to be out at once and came from far away
  local FAR, KEPT = 150, "station_of_" .. ID       -- metres: from there on the rooms are borrowed
  local LONG, REACH, AFTER, FRESH = 180000, 8, 12000, 60000      -- ms of a visit at most; metres you may walk; ms after it; ms in which a deed may still bring stars
  -- The doors of that station, walked through on 2026-12-30 without a star: the middle of the door, a point behind it, where an officer may
  -- stand ({metres behind the door, metres to the left}, the first that is free), and the words. The one of the evidence room is
  -- locked until we open it. The small door of the garage is left out: on the second try the figure stopped five metres before it.
  -- The break room upstairs is left out: it brought two stars.
  local WAYS = {
    prisoners = {at = {x = -2662.1, y = -3539.4, z = 9.4}, to = {-2661.8, -3536.4}, spots = {{3.4, 0.9}, {2.6, 1.2}, {3.6, 0.0}, {1.6, 1.2}}, text = "Police station: in by the glass door on the south side. An officer waits inside"},
    evidence = {at = {x = -2644.9, y = -3520.2, z = 9.4}, to = {-2645.2, -3523.2}, spots = {{4.6, 0.2}, {4.4, -0.9}, {4.8, 1.0}, {2.0, 0.9}}, text = "Police station: in by the barred door on the north side. An officer waits inside"},
  }
  for _, w in pairs(WAYS) do
    local dx, dy = w.to[1] - w.at.x, w.to[2] - w.at.y
    local l = math.sqrt(dx * dx + dy * dy)
    w.dir = {x = dx / l, y = dy / l}
    w.turn = math.atan(-w.dir.x, w.dir.y)
  end
  local WALK, WAIT, TALK = 60, 120000, 3.6         -- metres from which you may walk to the door; ms you may take; metres to the officer
  local R = {officers = MODELS, WAYS = WAYS, STAYED = "you did not go in"}
  local leaving                                   -- the visit that is over while you still stand in there: its doors stay open until you are out
  local v                                         -- the visit that runs
  local tail                                      -- {till, count}: the seconds after it
  local deedAt = -1e9                             -- when you last did something
  local function log(...) H.log("station: " .. string.format(...)) end
  local function stars() local p = S.me() return p and n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0 end
  local function look()                           -- do you do something right now
    local me = S.me()
    if me and (n("PED::IS_PED_SHOOTING", me) == true or n("PED::IS_PED_IN_MELEE_COMBAT", me) == true or n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) == true) then deedAt = vh.ticks() end
  end
  function R.earned() return vh.ticks() - deedAt < FRESH end
  function R.settled() deedAt = -1e9 end          -- the arrest for it is over
  vh.on("offence", function(_, o) if type(o) == "table" and (tonumber(o.grade) or 1) > 1 and not o.settled then deedAt = vh.ticks() end end)
  local I = H.I(vh, {n = n, log = H.log, earned = R.earned})
  R.I = I

  function R.at(p, any)
    local spot, far = I.near(HOUSE, p)
    return R.failed == nil and spot ~= nil and (any == true or far < 25)
  end
  function R.here() return v end
  function R.why()                                -- why not now, or nil
    if R.failed then return R.failed end
    if vh.ticks() < (R.later or 0) then return "it took too long a moment ago" end
    if v then return "there is a visit already" end
    if leaving then return "you are still in there" end
    if not S.free() then return "not now" end
    if S.car(S.me()) then return "in a car" end
    if R.earned() then return "something happened a moment ago" end
    if S.room() < 1 then return "too many people" end
  end
  -- The rooms are far away: the car you came in is held, or the game would clear it away, and the place you came from is kept for a save.
  local function setOff(x)
    x.long = select(2, I.near(HOUSE, x.back)) > FAR
    x.far = x.long and not x.moves                  -- Prison takes you on from here, and home by itself
    if not x.far then return end
    vh.store.set(KEPT, {x = x.back.x, y = x.back.y, z = x.back.z, h = x.back.h})
    local e = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
    if not e or e == 0 or not S.there(e) or S.far(S.pos(e), x.back) > 150 or (n("ENTITY::GET_ENTITY_SPEED", e) or 0) > 1 then return end
    x.car = {e = e, at = S.pos(e), ours = vh.has("adopt") and vh.adopt(e) == true}      -- no: a mission or another mod holds it; then it is only frozen
    n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
  end
  local function cameBack(x)
    if x.far then vh.store.set(KEPT, false) end
    local c = x.car
    x.car = nil
    if not c then return end
    if not S.there(c.e) then return log("your car: gone") end
    n("ENTITY::FREEZE_ENTITY_POSITION", c.e, false)
    if c.ours then vh.release(c.e) end
    log("your car: still there, moved %.1f m", S.far(S.pos(c.e), c.at))
  end
  local function away(x)                          -- the officer, and the room
    local q = x.q
    x.q = nil
    if q then S.leave(q, "done", "now") end
    I.unload()
  end
  local function light() vh.dim(0, 700) end
  local function shut(x)                          -- the question goes, unanswered
    if x.window then x.window.close(x.panel) else vh.note_close(x.panel) end
    x.panel = nil
  end
  local function spotOf(w, along, left) return {x = w.at.x + w.dir.x * along - w.dir.y * left, y = w.at.y + w.dir.y * along + w.dir.x * left, z = w.at.z} end
  local function behind(w, p) return (p.x - w.at.x) * w.dir.x + (p.y - w.at.y) * w.dir.y end      -- metres behind the door, below zero: before it
  local function lock(x)                          -- what we opened is locked again
    for _, id in ipairs(x.opened or {}) do vh.door_lock(id, true, true) end
    if x.opened and #x.opened > 0 then log("%d doors locked again", #x.opened) end
    x.opened = nil
  end
  local function letOut(x)                        -- it is over, and you walk out by yourself
    if I.room(x.ped) == 0 then away(x) return lock(x) end
    leaving = x
    x.leftAt = vh.ticks()
  end
  local function outNow()                         -- switched off while you stand behind a door of ours
    local x = leaving
    leaving = nil
    if not x then return end
    if S.me() == x.ped and S.alive(x.ped) and I.room(x.ped) ~= 0 and S.far(S.pos(x.ped), x.walk.at) < 30 then I.put(x.ped, spotOf(x.walk, -2.5, 0), x.walk.turn + math.pi) end
    away(x) lock(x)
  end
  function R.drop(why, out)                       -- out: put back outside as well, if you still stand in there
    local x = v
    if not x then return end
    v = nil
    if x.mark then vh.marker_remove(x.mark) x.mark = nil end
    if x.walk and not x.moves then                -- you came on your own feet: nobody moves you, but when we are switched off
      if x.panel then shut(x) end
      log("over: %s", why)
      if out then letOut(x) else away(x) lock(x) end
      if x.gone then x.gone(why) end
      return
    end
    lock(x)
    local at
    if out and S.me() == x.ped and S.alive(x.ped) and (x.opening or x.at and S.far(S.pos(x.ped), x.at) <= REACH + 5) then
      at = x.far and S.far(S.pos(x.ped), x.back) > FAR and DOOR or x.back      -- at once: far away the ground is not there yet
      I.put(x.ped, at, x.back.h)
      if at == DOOR then vh.notify("Police station: you stand outside the station of Hamlet") end
    end
    cameBack(x)
    if x.panel then shut(x) end
    away(x)
    if S.there(x.ped) then n("ENTITY::FREEZE_ENTITY_POSITION", x.ped, false) end
    if x.dark then light() end
    log("over: %s", why)
    if x.gone then x.gone(why) end
  end
  local function calm(me)                         -- officers who go for you let go
    for _, p in ipairs(vh.nearby_people(30, 24)) do
      if S.alive(p) and n("PED::IS_PED_IN_COMBAT", p, me) == true then n("PED::_REMOVE_TARGET", p, me); n("TASK::CLEAR_PED_TASKS", p, false, false) end
    end
  end
  local function wash(x)                          -- stars nobody earned: they go. false: they came too often
    x.count = (x.count or 0) + 1
    if x.count > 5 then return false end
    local me = S.me()
    for _, p in ipairs(vh.nearby_people(30, 24)) do      -- somebody carries your marks: that is no star for standing there
      if n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, me, true, true) == true then deedAt = vh.ticks(); return true end
    end
    n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me)
    calm(me)
    log("stars came for standing there, taken back (%d)", x.count)
    return true
  end
  -- The other measured spot of this floor, for the officer: not where you stand and nobody of the game on it.
  local function spotBeside(at)
    for _, s in ipairs(I.houses[HOUSE].spots) do
      local d = S.far(s, at)
      if d > 0.8 and d < 4 and math.abs(s.z + 1 - at.z) < 1.5 then
        local free = true
        for _, p in ipairs(vh.nearby_people(8, 24)) do
          local q = S.pos(p)
          if S.far(q, s) < 0.7 and math.abs(q.z - at.z) < 2 then free = false end
        end
        if free then return s end
      end
    end
  end
  local function toward(a, b) return math.atan(-(b.x - a.x), b.y - a.y) end

  -- In by a door of the station. true: you are in there, the officer before you. nil and why: not by this way, or not at all (R.STAYED).
  local function wayFor(o, p)                     -- the nearest of the doors that were named
    if not o.way or R.walk == false or not vh.has("doors_near") or not vh.has("door_lock") then return end
    local best, far
    for _, id in ipairs(type(o.way) == "table" and o.way or {o.way}) do
      local d = WAYS[id] and S.far(p, WAYS[id].at)
      if d and not WAYS[id].failed and (o.moves or d <= WALK) and (not far or d < far) then best, far = WAYS[id], d end
    end
    return best
  end
  local function host(x, o, w, on)                -- the officer behind the door, where nothing is in the way
    local eye = spotOf(w, 1.6, 0)
    for _, a in ipairs(w.spots) do
      local s = spotOf(w, a[1], a[2])
      local hit = vh.has("ray") and vh.ray({x = eye.x, y = eye.y, z = eye.z + 1.2}, {x = s.x, y = s.y, z = s.z + 1.2}, {ignore = x.ped})
      if not hit then
        local q, full = S.person{model = MODELS, at = s, heading = toward(s, eye), pose = o.pose or "clipboard", name = o.name}
        if not q then return nil, tostring(full) end
        x.q, x.name = q, o.name or "Officer"
        n("ENTITY::FREEZE_ENTITY_POSITION", q.ped, true)
        I.put(q.ped, s, toward(s, eye))
        if not on(500) then return nil, "stopped" end
        n("ENTITY::FREEZE_ENTITY_POSITION", q.ped, false)
        if not on(700) then return nil, "stopped" end
        if I.holds(q.ped, s) then return s end
        x.q = nil
        S.leave(q, "done", "now")
      end
    end
    return nil, "no free spot for an officer"
  end
  local function walkIn(x, o, w, on)
    local front = spotOf(w, -2.5, 0)
    local function no(why)
      if x.mark then vh.marker_remove(x.mark) x.mark = nil end
      if leaving == x then return nil, why end    -- ended from outside, and you are on your way out
      if not x.moves and S.me() == x.ped and I.room(x.ped) ~= 0 then letOut(x) return nil, why end
      away(x) lock(x)
      x.walk = nil
      return nil, why
    end
    x.walk = w
    if x.moves then
      n("ENTITY::FREEZE_ENTITY_POSITION", x.ped, true)
      I.put(x.ped, front, w.turn)
      if not I.ground(x.ped, on) then return no("stopped") end
    end
    local room, late = I.load(spotOf(w, 1.6, 0), on, 8000)
    if not room then return no(late) end
    x.opened = {}
    local known = false
    for _, d in ipairs(vh.doors_near(w.at.x, w.at.y, w.at.z, 2.6) or {}) do
      if (d.far or 9) < 1.8 and not d.fixed then known = true end
      if d.locked and d.lockable and not d.fixed and vh.door_lock(d.id, false, true) then x.opened[#x.opened + 1] = d.id end
    end
    if not known then return no("the game knows no door there") end
    local s, full = host(x, o, w, on)
    if not s then return no(full) end
    local function near() local p = S.pos(x.ped) return behind(w, p) > 0.6 and I.room(x.ped) ~= 0 and S.far(p, s) <= TALK and math.abs(p.z - s.z - 1.0) < 1.6 end
    if x.moves then                               -- Prison brought you: you are led through it
      if x.dark then x.dark = false light() end
      n("ENTITY::FREEZE_ENTITY_POSITION", x.ped, false)
      I.face(x.ped, w.turn)
      local goal = spotOf(w, 3.0, 0)
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS", x.ped, {x = goal.x, y = goal.y, z = goal.z + 1.0}, 1.0, nil, false, 0, -1.0)
      local since = vh.ticks()
      while not (near() and behind(w, S.pos(x.ped)) > 1.4) and vh.ticks() - since < 12000 do if not on(150) then return no("stopped") end end
      n("TASK::CLEAR_PED_TASKS", x.ped, true, false)
      if not near() then w.failed = true return no("the way through the door did not work") end
    else
      vh.notify(w.text)
      x.mark = vh.marker_add({x = w.at.x, y = w.at.y, z = w.at.z + 1.0}, "objective")
      local since = vh.ticks()
      while not near() do
        if not on(200) then return no("stopped") end
        if stars() > 0 and not R.earned() and I.room(x.ped) ~= 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", x.ped) log("stars came at the door, taken back")
        elseif stars() > 0 then return no(R.STAYED) end
        if vh.ticks() - since > WAIT or S.far(S.pos(x.ped), w.at) > WALK + 20 or not S.alive(x.q and x.q.ped) then return no(R.STAYED) end
      end
      if x.mark then vh.marker_remove(x.mark) x.mark = nil end
    end
    local p = S.pos(x.ped)
    n("ENTITY::SET_ENTITY_HEADING", x.q.ped, toward(s, p))
    x.at, x.opening = {x = p.x, y = p.y, z = p.z}, false
    log("in by the door after %.1f s, %s before you", (vh.ticks() - x.since) / 1000, x.name)
    x.since = vh.ticks()
    return true
  end

  function R.open(o)
    local why = R.why()
    if why then return nil, why end
    local ped = S.me()
    local p = S.pos(ped)
    local x = {ped = ped, back = {x = p.x, y = p.y, z = p.z - 1.0, h = n("ENTITY::GET_ENTITY_HEADING", ped)}, since = vh.ticks(), still = o.still, gone = o.gone, moves = o.moves, window = o.window, dark = true, opening = true}
    v, tail = x, nil
    local function on(ms)
      vh.wait(ms)
      return v == x and S.me() == ped and S.alive(ped) and vh.mission() == false and (not x.still or x.still() == true)
    end
    local function fail(text, place)              -- place: you are in there, out again
      away(x)
      if v == x then
        if place and S.me() == ped and S.alive(ped) then I.leave(ped, x.back, function(ms) vh.wait(ms) return v == x and S.me() == ped and S.alive(ped) end) end
        if v == x then v = nil end
        light()
        cameBack(x)
      end
      tail = {till = vh.ticks() + AFTER}
      log("not in: %s", text)
      return nil, text
    end
    local w = wayFor(o, p)
    if w and not o.moves then                     -- on your own feet, and nothing goes dark
      x.dark = false
      local fine, no = walkIn(x, o, w, on)
      if fine then return x end
      if v ~= x then return nil, no end            -- somebody else ended it meanwhile
      if no == "stopped" or no == R.STAYED then v = nil log("not in: %s", no) return nil, no end
      log("not by the door: %s", no)
      x.dark = true
    end
    vh.dim(1, 500, o.caption or "Police station")
    if not on(600) then return fail("stopped") end
    if w and o.moves then
      local fine, no = walkIn(x, o, w, on)
      if fine then return x end
      if v ~= x or no == "stopped" then return fail("stopped", true) end
      log("not by the door: %s", no)
      if not x.dark then x.dark = true vh.dim(1, 500, o.caption or "Police station") if not on(600) then return fail("stopped", true) end end
    end
    setOff(x)
    local at, no = I.enter(ped, HOUSE, on, x.long and 30000 or 12000)
    if not at then
      if x.long and no == "too slow" then R.later = vh.ticks() + 300000      -- from far away it may have been the disk
      elseif no == "no floor" or no == "too slow" then R.failed = "the rooms could not be used" end      -- not tried again until the next start
      return fail(no, no == "stopped")
    end
    local s = spotBeside(at)
    local q, full
    if s then q, full = S.person{model = MODELS, at = s, heading = toward(s, at), pose = o.pose or "clipboard", name = o.name} end
    if not q then return fail(s and "nobody could be placed: " .. tostring(full) or "no free spot for an officer", true) end
    x.q, x.name = q, o.name or "Officer"
    n("ENTITY::FREEZE_ENTITY_POSITION", q.ped, true)
    I.put(q.ped, s, toward(s, at))
    if not on(500) then return fail("stopped", true) end
    n("ENTITY::FREEZE_ENTITY_POSITION", q.ped, false)
    if not on(700) then return fail("stopped", true) end
    if not I.holds(q.ped, s) then R.failed = "nobody of ours could stand there" return fail("the officer does not hold", true) end
    I.face(ped, toward(at, s))
    x.at, x.opening, x.dark = at, false, false
    light()
    log("in%s after %.1f s, %.1f %.1f %.1f, %s beside you", x.far and " from far away" or "", (vh.ticks() - x.since) / 1000, at.x, at.y, at.z, o.name or "an officer")
    x.since = vh.ticks()
    return x
  end
  function R.close(x, to)
    if not x or v ~= x or x.closing then return false end
    x.closing, x.dark = true, true
    if x.panel then shut(x) end
    if x.walk and not to then                     -- you came in by the door, and you go out by it
      v, tail = nil, {till = vh.ticks() + AFTER}
      letOut(x)
      if leaving then vh.notify("Police station: that was all. You go out by the door you came in") end
      log("over after %.0f s, the door is open", (vh.ticks() - x.since) / 1000)
      return true
    end
    local function on(ms) vh.wait(ms) return v == x and S.me() == x.ped and S.alive(x.ped) end
    vh.dim(1, 500, x.out)
    if on(600) then
      away(x)
      I.leave(x.ped, to or x.back, on)
    end
    if v ~= x then return false end
    lock(x)
    v, tail = nil, {till = vh.ticks() + AFTER}
    if S.there(x.ped) then n("ENTITY::FREEZE_ENTITY_POSITION", x.ped, false) end
    cameBack(x)
    light()
    log("out again after %.0f s", (vh.ticks() - x.since) / 1000)
    return true
  end
  -- window: what stands on it (window.lua), when the mod gave its windows to R.open; else the officer asks in a panel
  function R.ask(x, text, options, seconds, window)
    local got, over
    x.panel = (x.window or vh).talk{ped = x.q and x.q.ped, name = x.name, text = text, seconds = seconds or 30, options = options, window = x.window and window or nil, on_answer = function(id) got, over, x.panel = id, true, nil end}
    if not x.panel and not over then return end
    while not over and v == x and not x.closing do vh.wait(150) end
    vh.wait(250)
    return got
  end
  function R.stop() R.drop("switched off", true); outNow(); tail = nil end      -- nothing may wait here
  local tell, near, nearAt = 0, false, 0
  vh.every(250, function()
    local me, now = S.me(), vh.ticks()
    if not me then return end
    if now >= nearAt then
      local _, far = I.near(HOUSE, S.pos(me))
      nearAt, near = now + 2000, far ~= nil and far < 150
    end
    if v or tail or near then look() end
    local g = leaving
    if g then                                     -- the doors stay open until you are out of them
      local p = S.pos(me)
      if me ~= g.ped or not S.alive(me) or I.room(me) == 0 and behind(g.walk, p) < -0.8 or S.far(p, g.walk.at) > 40 then
        leaving = nil
        away(g) lock(g)
      elseif tail and now - g.leftAt < 60000 then tail.till = now + AFTER end
    end
    if tail and not v then
      if now > tail.till or S.car(me) then tail = nil
      elseif stars() > 0 and not R.earned() and not wash(tail) then tail = nil end
      return
    end
    local x = v
    if not x or x.opening or x.closing then return end
    if me ~= x.ped then return R.drop("another character or a load") end
    if not S.alive(me) then return R.drop("death") end
    if vh.mission() ~= false then return R.drop("a mission", not x.moves) end
    if x.still and not x.still() then return R.drop("no longer needed", not x.moves) end
    if now >= tell then tell = now + 3000; vh.emit("event_running", {id = ID}) end
    local out
    if stars() > 0 then
      if R.earned() then out = "stars of your own"
      elseif not wash(x) then out, R.failed = "the game insists on stars", "the game wants nobody there" end
    end
    if not S.alive(x.q and x.q.ped) then out = "the officer is gone" end
    if S.far(S.pos(me), x.at) > REACH then out = "you walked on"; vh.notify("Police station: the rest is not for visitors") end
    if now - x.since > LONG then out = "three minutes" end
    if out then
      x.why = out
      log("brought out: %s", out)
      vh.after(0, function() if R.close(x) and x.gone then x.gone(out) end end)
    end
  end)
  local function guest()                           -- a save from in there, or the game ended meanwhile: out at the station you went into
    local g, ped = vh.store.get(KEPT), S.me()
    if v or type(g) ~= "table" or not tonumber(g.x) or not tonumber(g.y) or not tonumber(g.z) then return end
    vh.store.set(KEPT, false)
    if not ped or not S.alive(ped) or vh.mission() == true or select(2, I.near(HOUSE, S.pos(ped))) > 30 or I.room(ped) == 0 then return end
    log("found in the borrowed rooms: out at your own station")
    vh.dim(1, 500, "Police station")
    vh.wait(600)
    if S.me() == ped and S.alive(ped) then I.leave(ped, g, function(ms) vh.wait(ms) return S.me() == ped and S.alive(ped) end) end
    light()
  end
  vh.after(4000, guest)
  vh.on("player_spawned", function()
    deedAt = -1e9; tail = nil
    local x = v
    if leaving then away(leaving) lock(leaving) leaving = nil end
    if x then x.far = nil end                      -- the save says where you are, not the visit of before
    R.drop("the game was loaded")
    vh.after(4000, guest)
  end)
  return R
end

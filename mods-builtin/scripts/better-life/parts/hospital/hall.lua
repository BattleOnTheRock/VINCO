-- Hospital, the hall: two of the twelve hospitals have real rooms, the other ten are shells in the game. inside.lua brings somebody in and out;
-- here is who stands there and when.
-- THE TEN borrow the hall of St. Vitus: it is empty and locked, so nobody walks out of it into another part of the map. You go in at the entrance of
-- your hospital, in the dark, and come out there again. That is kept (store "hall_of"), so a save made in there leads out at the right house, too.
-- The hall may be kilometres away: the car you came in is held for as long, or the game would clear it away.
--   K.why(h)               why there is no visit inside at this hospital now, or nil
--   K.ready(h)             does this hospital see you inside, apart from trouble that passes; else the doctor stands outside
--   K.bring(h, ped, on)    in, with our doctor in front of you: K.within, or nil and why; then you stand where you stood. The picture is the caller's
--   K.out(now, escort)     out again, to the entrance. now: at once, without a picture; escort: what happens there before it is bright again
--   K.byDoor(h)            its real doors are open for you: no key, you walk in
--   K.look(p, now)         once a second: an open hospital you simply walk into, walking out again, the prompt to leave
-- K.within  {h, moved, prompt}: you are in there. moved: you cannot walk out by yourself for sure, so there is a prompt to leave.
-- K.staff   {h, doctor, patient, who}: who of ours is there, also before you come in.
-- Our people stand at measured places, or a step or two further from the door beside them. Never in a doorway, never where somebody stands already,
-- and only when they really stand in the room (I.holds): else the next place, and in the end the doctor outside.
-- ST. VITUS itself you enter on your own feet, by its sliding doors: the game keeps them locked, unlocked they slide by themselves (walked through on
-- 2026-12-30, no star). They are open while you are near on foot and could be seen in there, and locked again when you are gone, never while
-- you are inside. The ambulance still takes the short way. Where the game knows no such door, it is the dark way as before.
-- STARS: inside.lua takes back the stars that came with the move, but never earned ones. Earned: something for the police was heard of on the way.
-- And nobody is moved within a minute and a half of trouble, for a witness may still be on the phone.
-- H: n, log, S, cfg, busy() -> a case or a dark picture; find(id) -> hospital; look(h) -> models of its doctor, visitor(h), out(h) -> where you stand
-- when you leave, door(h), see(h, who, ped), left()
return function(vh, H)
  local n, S = H.n, H.S
  local function log(...) H.log(string.format(...)) end
  local TROUBLE, ROOM_MOST, FAR_MOST = 90000, 16000, 30000      -- ms: how long a crime may still come out; to look for a floor, here and far away
  local NEAR, GONE, IN = 40, 55, 35                -- metres from the measured places: the doctor comes, goes; and you can be in the hall
  local troubleAt, movedAt, loads, token, working = -1e9, -1e9, 0, 0, false
  local moving                                     -- {ped, back, loads}: somebody on the way, for whatever breaks it off
  local closed, nextTry, tries = {}, 0, 0          -- closed: hospital -> until when it is not tried again
  local K = {houses = {city = "hospital", vitus = "vitus"}}      -- ours with rooms of their own -> the one of inside.lua
  local LENT = "vitus"                            -- the hall of all the others
  local function stars() local p = S.me() return p and n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0 end
  local I = load(vh.read_file("inside.lua"), "=inside")()(vh, {n = n, log = H.log, earned = function() return troubleAt >= movedAt end})
  K.I = I

  function K.house(h) return K.houses[h.id] or LENT end
  local function borrowed(h) return K.houses[h.id] == nil end
  local function remember(h, back)                 -- whose guest you are in the borrowed hall
    if h then vh.store.set("hall_of", {id = h.id, x = back.x, y = back.y, z = back.z, h = back.h}) elseif vh.store.get("hall_of") then vh.store.set("hall_of", false) end
  end
  local function guest()                           -- -> the hospital and the way back, or nil
    local g = vh.store.get("hall_of")
    local h = type(g) == "table" and type(g.x) == "number" and type(g.y) == "number" and type(g.z) == "number" and H.find(g.id)
    if h then return h, g end
  end

  -- ---------------------------------------------------------------- the car you came in
  local car                                        -- {e, at, ours}: held while you are far away
  -- The game does not clear it off the street: true when it is ours to give back, false when another mod, a part of ours or a mission holds it.
  local function hold(e)
    if vh.has("adopt") then return vh.adopt(e) == true end
    if n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", e) == true then return false end      -- a menu from before 2026-12-26
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
    return true
  end
  local function park(ped, back)
    local e = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
    if car or not e or e == 0 or not S.there(e) then return end
    local at = S.pos(e)
    if S.far(at, back) > 150 then return end
    car = {e = e, at = at, ours = hold(e)}
    n("ENTITY::FREEZE_ENTITY_POSITION", e, true)      -- the ground under it goes when you do
  end
  local function unpark(why)
    local c = car
    car = nil
    if not c then return end
    if not S.there(c.e) then return log("your car: gone (%s)", why) end
    n("ENTITY::FREEZE_ENTITY_POSITION", c.e, false)
    if c.ours then vh.release(c.e) end
    log("your car: still there, moved %.1f m (%s)", S.far(S.pos(c.e), c.at), why)
  end

  -- ---------------------------------------------------------------- the real doors of St. Vitus
  local DOOR = {id = "vitus", x = 1026.3, y = 2078.75, z = 2.0, near = 18, away = 40}
  -- Does the game not let them be unlocked three times running, leaves of ours take their place (swap.lua, measured at these doors on 2026-12-30).
  local SWAP = {what = "the doors of St. Vitus", x = 1026.31, y = 2078.80, z = 2.03, open = 3.0, close = 4.5, leaves = {
    {model = "prop_am_door_com_sliding_01a_l", x = 1025.025, y = 2078.595, z = 2.033, h = 0.157, slide = -1.15},
    {model = "prop_am_door_com_sliding_01a_r", x = 1027.594, y = 2079.002, z = 2.033, h = 0.157, slide = 1.15}}}
  local W, refused = load(vh.read_file("swap.lua"), "=swap")()(vh, {n = n, log = log}), 0
  K.swap = W
  local opened                                     -- the doors we unlocked (empty: they stood open already, or ours are there), or nil
  function K.byDoor(h) return opened ~= nil and h ~= nil and h.id == DOOR.id end
  local function lockUp(why)
    local list = opened
    opened, refused = nil, 0
    W.back(why)
    if not list then return end
    for _, id in ipairs(list) do vh.door_lock(id, true, true) end
    log("the doors of St. Vitus: locked again, %s", why)
  end
  local function doors(p, at)                      -- once a second
    local h, far, within = H.find(DOOR.id), S.far(at, DOOR), I.room(p) ~= 0
    if not h then return end
    if opened then
      if within and far < DOOR.away then return end      -- nobody is locked in
      local why = far > DOOR.away and "you are gone" or K.why(h)
      if why then lockUp(why) end
      return
    end
    if far > DOOR.near or math.abs(at.z - 1.0 - DOOR.z) > 4 or K.within and K.within.back or guest() or S.car(p) or not S.free() or K.why(h) or not (vh.has("doors_near") and vh.has("door_lock")) then return end
    local list, way, near = {}, false, vh.doors_near(DOOR.x, DOOR.y, DOOR.z, 2.6) or {}
    for _, d in ipairs(near) do
      if not d.fixed then
        if not d.locked then way = true
        elseif d.lockable and vh.door_lock(d.id, false, true) then way, list[#list + 1] = true, d.id end
      end
    end
    if way then opened, refused = list, 0 return log("the doors of St. Vitus: %d unlocked", #list) end
    if #near == 0 or refused > 3 then return end   -- no door there, or ours cannot be made either: the key to the dark way
    refused = refused + 1
    if refused == 3 and S.far(at, DOOR) > SWAP.close then
      local ok, no = W.take(SWAP)
      if ok then opened = {} else refused = 4 log("the doors of St. Vitus: they cannot be opened, and %s", no) end
    elseif refused == 3 then refused = 2 end       -- not while you stand in it
  end

  -- ---------------------------------------------------------------- trouble
  vh.on("offence", function(_, v)                  -- a ticket brings no stars, a crime may
    if type(v) == "table" and ((tonumber(v.grade) or 1) >= 2 or v.violent) then troubleAt = vh.ticks() end
  end)
  function K.watch(p, now)                         -- four times a second
    if W.live() then W.look(S.pos(p)) end
    if moving then return end                      -- stars that come now are not from before
    if stars() > 0 or n("PED::IS_PED_SHOOTING", p) or n("PED::IS_PED_IN_MELEE_COMBAT", p) then troubleAt = now end
  end
  function K.why(h, hurt)                          -- hurt: carried in; whatever you did before, nobody is turned away then
    if not h then return "no room is known" end
    if not H.cfg.inside then return "switched off" end
    if (closed[K.house(h)] or 0) > vh.ticks() then return "it did not work a moment ago" end
    if vh.mission() ~= false then return "a mission" end
    if not hurt and (stars() > 0 or vh.ticks() - troubleAt < TROUBLE) then return "trouble a moment ago" end
  end
  function K.ready(h) return H.cfg.inside == true and h ~= nil and (closed[K.house(h)] or 0) <= vh.ticks() end

  -- ---------------------------------------------------------------- where somebody of ours can stand
  local function taken(p, reach)                   -- by anybody: the game's people, ours, or you
    local me = S.me()
    if me and S.far(S.pos(me), p) < reach then return true end
    local d = K.staff and K.staff.doctor
    if d and not d.over and S.far(S.pos(d.ped), p) < reach then return true end
    for _, q in ipairs(vh.nearby_people(120, 48)) do
      local at = S.pos(q)
      if at and math.abs(at.z - p.z) < 3 and S.far(at, p) < reach then return true end
    end
    return false
  end
  local function places(id, at)                    -- at: where you stand; without it for somebody you do not see come
    local spots, list = I.houses[id].spots, {}
    local doors = vh.has("doors_near") and vh.doors_near(spots[1].x, spots[1].y, spots[1].z, 45) or {}
    local function beside(p)                       -- the nearest door on this floor, and how far
      local best, far
      for _, d in ipairs(doors) do
        local f = math.abs(d.z - p.z) < 2.5 and S.far(d, p)
        if f and (not far or f < far) then best, far = d, f end
      end
      return best, far or 99
    end
    local function add(x, y, z, extra)
      local p = {x = x, y = y, z = z}
      local _, clear = beside(p)
      if clear < 1.5 then return end               -- that is a doorway
      p.far = at and S.far(at, p) or 0
      p.score = (clear < 2.1 and 2 or 0) + (extra or 0) + (at and math.abs(p.far - 2.2) or 0)
      if not at or p.far > 1.5 and p.far < 16 then list[#list + 1] = p end
    end
    for _, s in ipairs(spots) do
      add(s.x, s.y, s.z)
      local d, f = beside(s)
      if d and f > 0.5 and f < 4 then for _, step in ipairs({0.8, 1.6}) do add(s.x + (s.x - d.x) / f * step, s.y + (s.y - d.y) / f * step, s.z, 0.1) end end
    end
    if at then for k = 0, 3 do add(at.x + math.cos(k * math.pi / 2) * 1.9, at.y + math.sin(k * math.pi / 2) * 1.9, at.z - 1.0, 1) end end
    table.sort(list, function(a, b) return a.score < b.score end)
    return list
  end
  -- Somebody of ours in there. at: you stand there and it is dark; else they come where you do not see it.
  -- Answers the person, or nil and why: "stopped", "seen", "nobody holds" or what stage.lua says.
  local function put(id, o, at, on)
    local second, tried, seen = nil, 0, false
    for _, p in ipairs(places(id, at)) do
      if tried >= 5 then break end
      local me = S.me()
      local hidden = at or not S.seen(p) or me and (S.far(S.pos(me), p) > 25 or n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD", me, {x = p.x, y = p.y, z = p.z + 1.0}, true, false) == false)      -- or a wall between you
      if not hidden then seen = true
      elseif not taken(p, 1.3) then
        tried = tried + 1
        local to = at or me and S.pos(me) or p
        o.at, o.heading = p, math.atan(p.x - to.x, to.y - p.y)
        local q, why = S.person(o)
        if not q then if second then return second end return nil, why end
        local holds = false
        for i = 1, 10 do                           -- the game takes a moment to know which room somebody is in
          if not on(250) then
            S.leave(q, "stopped", "now")
            if second then S.leave(second, "stopped", "now") end
            return nil, "stopped"
          end
          holds = i >= 3 and I.holds(q.ped, p)
          if holds then break end
        end
        local sees = holds and (not at or n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", q.ped, S.me(), true, false) == true)
        log("%s in the hall at %.1f %.1f %.1f: %s", o.name or "somebody", p.x, p.y, p.z, not holds and "does not hold" or sees and "stands there" or "stands there, but not in your sight")
        if sees then
          if second then S.leave(second, "a better place", "now") end
          return q
        end
        if holds and not second and p.far < 6 then second = q else S.leave(q, "not here", "now") end
      end
    end
    if second then return second end
    return nil, seen and "seen" or "nobody holds"
  end
  local function doctorOf(h, guest) return {model = H.look(h), pose = "tablet", name = h.doctor, text = "Talk to the doctor", guest = guest, on_use = function() H.door(h) end} end
  local function addPatient(s, at, on)             -- whoever you may visit here waits in the hall as well
    local who = H.visitor(s.h)
    if not who or s.patient or S.room() < 1 then return end
    local q = put(K.house(s.h), {model = who.key, pose = "ill", name = who.name, text = "Visit " .. who.name, on_use = function(p) if not H.busy() then H.see(s.h, who, p.ped) end end}, at, on)
    if q and K.staff ~= s then S.leave(q, "nobody is left here", "now") return end
    s.patient, s.who = q, who
  end
  local function here(k) local s = K.staff return s and s[k] and not s[k].over and s[k] or nil end
  function K.doctor() return here("doctor") end
  function K.patient() return here("patient") end
  function K.others()                              -- how many people of the game are in the hall with you
    local k, p = 0, S.me() and S.pos(S.me())
    local d, q = here("doctor"), here("patient")
    for _, o in ipairs(p and vh.nearby_people(25, 24) or {}) do
      if math.abs(S.pos(o).z - p.z) < 3 and not (d and tostring(d.ped) == tostring(o)) and not (q and tostring(q.ped) == tostring(o)) then k = k + 1 end
    end
    return k
  end
  function K.clear(how)                            -- our people go, and the room when you are not in it
    local s = K.staff
    token, K.staff, working = token + 1, nil, false
    if s then for _, k in ipairs({"doctor", "patient"}) do if s[k] then S.leave(s[k], "you are gone", how) end end end
    if not K.within and not moving then I.unload() end
  end

  -- ---------------------------------------------------------------- in and out
  local function nearExit(m, ped)                  -- at once, and the way back is far: the ground there is not loaded, so to the door of the hall itself
    if not m.far or S.far(S.pos(ped), m.back) < 400 then return m.back end
    local own = H.find(LENT)
    return own and H.out(own) or m.back
  end
  local function undo()                            -- broken off on the way: nobody stays held, and nobody in a locked house
    local m = moving
    if not m then return nil, "stopped" end        -- a load: nothing of before is moved any more
    moving, K.within = nil, nil
    if S.there(m.ped) then n("ENTITY::FREEZE_ENTITY_POSITION", m.ped, false) end
    if m.loads == loads and S.me() == m.ped and S.alive(m.ped) then local to = nearExit(m, m.ped) I.put(m.ped, to, to.h) log("broken off: back outside") end
    remember()
    unpark("broken off")
    K.clear("now")
    return nil, "stopped"
  end
  function K.bring(h, ped, wait, hurt)
    local no = K.why(h, hurt)
    if no then return nil, no end
    if hurt and stars() > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped) troubleAt = -99999 end
    if K.within then return K.within end
    if moving then return nil, "somebody is on the way" end
    K.clear("now")
    local id, p = K.house(h), S.pos(ped)
    movedAt = vh.ticks()
    local mine = {ped = ped, loads = loads, far = borrowed(h), back = {x = p.x, y = p.y, z = p.z - 1.0, h = n("ENTITY::GET_ENTITY_HEADING", ped)}}
    moving = mine
    local function on(ms) return wait(ms) and moving == mine end
    for _ = 1, 10 do                               -- just out of a car
      if n("PED::IS_PED_ON_FOOT", ped) == true then break end
      if not on(200) then return undo() end
    end
    if mine.far then park(ped, mine.back) remember(h, mine.back) end
    local at, why = I.enter(ped, id, on, mine.far and FAR_MOST or ROOM_MOST)
    if why == "stopped" then return undo() end
    if not at then
      moving = nil
      remember()
      unpark("no way in")
      if why == "no floor" or why == "too slow" and not mine.far then closed[id] = math.huge elseif why == "too slow" then closed[id] = vh.ticks() + 300000 end      -- until the next load; far away it may have been the disk
      log("%s, inside: %s. The doctor sees you outside", h.name, tostring(why))
      return nil, why
    end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    local crowd = false
    for _, q in ipairs(vh.nearby_people(3, 8)) do local a = S.pos(q) crowd = crowd or math.abs(a.z - at.z) < 2 and S.far(a, at) < 0.9 end
    if crowd then                                  -- you would stand in somebody: another of the places
      for _, s in ipairs(I.houses[id].spots) do
        if S.far(s, at) > 1.5 and not taken(s, 0.9) then
          local other = I.try(ped, s, on)
          if other == false then return undo() end
          if other then at = other break end
          I.put(ped, {x = at.x, y = at.y, z = at.z - 1.0})
        end
      end
    end
    local s = {h = h}
    K.staff = s
    local q, reason = put(id, doctorOf(h, true), at, on)
    if reason == "stopped" or not on(50) then if q then S.leave(q, "stopped", "now") end return undo() end
    if not q then
      closed[id] = vh.ticks() + 300000
      log("%s, inside: no doctor (%s). They see you outside", h.name, tostring(reason))
      K.clear("now")
      I.leave(ped, mine.back, on)
      if moving ~= mine then return nil, "stopped" end
      remember()
      unpark("no doctor")
      moving = nil
      return nil, reason
    end
    s.doctor = q
    addPatient(s, at, on)
    if not on(50) then return undo() end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
    local d = S.pos(q.ped)
    I.face(ped, math.atan(at.x - d.x, d.y - at.y))
    moving, K.within = nil, {h = h, moved = true, back = mine.far and mine.back or nil}
    log("inside %s%s at %.1f %.1f %.1f, the doctor %.1f m away", h.name, mine.far and " (the hall of St. Vitus)" or "", at.x, at.y, at.z, S.far(d, at))
    return K.within
  end
  -- Somebody you brought, beside you and the doctor, while it is dark. true: they hold there. Else they are outside again.
  function K.along(ped, on)
    local me, w = S.me(), K.within
    if not me or not w then return false end
    local was, tried = S.pos(ped), 0
    for _, p in ipairs(places(K.house(w.h), S.pos(me))) do
      if tried >= 4 or not S.alive(ped) then break end
      if not taken(p, 1.0) then
        tried = tried + 1
        I.put(ped, p, math.atan(p.x - S.pos(me).x, S.pos(me).y - p.y))
        n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
        for i = 1, 8 do
          if not on(250) then return false end
          if i >= 3 and I.holds(ped, p) then log("whoever you brought stands in the hall, place %d", tried) return true end
        end
        n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
      end
    end
    if S.there(ped) then I.put(ped, {x = was.x, y = was.y, z = was.z - 1.0}) end
    log("whoever you brought does not hold in the hall, %d places tried: they stay at the entrance", tried)
    return false
  end
  local function shut(w) if w.prompt then vh.note_close(w.prompt) w.prompt = nil end end
  function K.out(now, escort)                      -- escort(ped, on): outside, while it is still dark (guards.lua)
    local w = K.within
    if not w then return end
    K.within = nil
    shut(w)
    local ped = S.me()
    if not w.moved or not ped or not S.alive(ped) then remember() unpark("you are gone") return K.clear() end
    local h = w.h
    local function goal() return H.out(h) or w.back or {x = h.x, y = h.y, z = h.z} end
    local mine = {ped = ped, loads = loads, far = w.back ~= nil, back = goal()}
    moving = mine
    if now then return undo() end
    vh.after(0, function()
      local function on(ms) vh.wait(ms) return moving == mine and S.me() == ped and S.alive(ped) end
      vh.dim(1, 500, h.name)
      if on(700) then
        K.clear("now")
        for _ = 1, 6 do if H.out(h) or not on(400) then break end end
        if moving == mine then mine.back = goal() I.leave(ped, mine.back, on) log("out of %s", h.name) end
        if moving == mine then remember() unpark("you are back") end
        if moving == mine and escort then escort(ped, function(ms) vh.dim(1, 0, h.name) return on(ms) end) end
      end
      if moving == mine then moving = nil K.clear("now") end
      if S.there(ped) then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
      vh.dim(0, 700)
    end)
  end
  function K.going() return moving ~= nil end
  function K.strayed(p) local d = K.doctor() return d ~= nil and S.far(S.pos(p), S.pos(d.ped)) > 20 end      -- away from whoever talks to you

  -- ---------------------------------------------------------------- once a second: walking in and out by yourself
  local function prepare(h)                        -- somebody of ours comes into the hall while you do not see it
    working, tries = true, tries + 1
    local mine = token
    vh.after(0, function()
      local function on(ms) vh.wait(ms) return token == mine and S.me() ~= nil and vh.mission() == false end
      local id = K.house(h)
      local spot = I.near(id, S.pos(S.me()))
      local q, why = nil, "the room was not loaded"
      if I.load(spot, on) then q, why = put(id, doctorOf(h), nil, on) end
      if token ~= mine then if q then S.leave(q, "you are gone", "now") end return end
      working = false
      if q then
        tries, K.staff = 0, {h = h, doctor = q}
        addPatient(K.staff, nil, on)
      elseif why == "seen" then tries, nextTry = tries - 1, vh.ticks() + 3000      -- not before your eyes
      else
        nextTry = vh.ticks() + (tries >= 3 and 300000 or 20000)
        if tries >= 3 then tries = 0 end
        log("nobody of ours in the hall of %s: %s", h.name, tostring(why))
      end
    end)
  end
  local function lookWithin(w, p, now, at)
    local id = K.house(w.h)
    local open, spot, far = I.houses[id].open or K.byDoor(w.h), I.near(id, at)
    if vh.mission() == true then shut(w) K.within = nil return K.clear() end      -- the mission's now. Still in there afterwards: you are found again
    if I.room(p) ~= 0 then w.lostAt = nil else w.lostAt = w.lostAt or now end
    local lost = w.lostAt and now - w.lostAt or 0
    if w.moved and lost > 1500 and at.z < spot.z - 5 then log("you fell out of the house") return K.out() end
    if far > 120 or lost > 4000 and far > (open and 5 or 45) then      -- a locked house: the way out stays until you are surely outside
      shut(w)
      K.within = nil
      remember()
      unpark("you walked out")
      log("you walked out of %s", w.h.name)
      return H.left()
    end
    if H.cfg.inside and not K.doctor() and not working and now >= nextTry and not H.busy() and S.free() then K.clear() prepare(w.h) end
    if H.busy() or not w.moved then shut(w)
    elseif not w.prompt then w.prompt = vh.prompt{text = "Leave the hospital", on_use = function() if K.within == w and not H.busy() then K.out() end end} end
  end
  function K.look(p, now)
    if moving or H.dark() then return end
    local at, w, s = S.pos(p), K.within, K.staff
    doors(p, at)
    if w then return lookWithin(w, p, now, at) end
    if s or working then
      local h = s and s.h
      if not H.cfg.inside or vh.mission() ~= false or h and select(2, I.near(K.house(h), at)) > GONE then K.clear() end
    end
    if (car or vh.store.get("hall_of")) and select(2, I.near(LENT, at)) > 300 then remember() unpark("you are elsewhere") end      -- a save from outside, or somebody else has moved you
    if not H.cfg.inside or H.busy() or not S.free() or S.car(p) then return end
    for own, id in pairs(K.houses) do
      local h = H.find(own)
      local open, spot, far = I.houses[id].open or K.byDoor(h), I.near(id, at)
      if h and far < NEAR and math.abs(at.z - 1.0 - spot.z) < 8 then
        if far < IN and I.room(p) ~= 0 then        -- in a locked one, too: a save from in there, or somebody has opened the door
          local whose, back = nil, nil
          if id == LENT then whose, back = guest() end
          K.within = {h = whose or h, moved = not open, back = back}
          log("you are in the hall of %s", K.within.h.name)
        end
        if (open or K.within) and not K.staff and not working and now >= nextTry then prepare(K.within and K.within.h or h) end
        return
      end
    end
  end

  -- ---------------------------------------------------------------- every way it can end
  function K.died()
    if K.within then shut(K.within) K.within = nil end
    if not moving then remember() unpark("you died") K.clear() end               -- on the way: the one who waits there sees it
  end
  function K.spawned()                             -- a load: nothing is moved; stage.lua has let its people go
    loads, car = loads + 1, nil
    opened, refused = nil, 0                       -- a load locks them itself
    W.back("a load")
    if K.within then shut(K.within) K.within = nil end
    if moving and S.there(moving.ped) then n("ENTITY::FREEZE_ENTITY_POSITION", moving.ped, false) end
    moving, closed, nextTry, tries, troubleAt = nil, {}, 0, 0, -1e9
    K.clear("now")
  end
  function K.stop()                                -- the part goes off: nobody waits any more
    if moving then undo() end
    local me = S.me()
    if W.live() and me and I.room(me) ~= 0 and S.far(S.pos(me), DOOR) < DOOR.away then      -- ours must go, and behind the game's own you would be locked in
      I.put(me, {x = 1026.6, y = 2076.8, z = 2.02}) log("you stand before the doors of St. Vitus, ours are gone")
    end
    if opened and not W.live() and me and I.room(me) ~= 0 and S.far(S.pos(me), DOOR) < DOOR.away and not (K.within and K.within.moved) then
      log("the doors of St. Vitus stay open, you are in there") opened = nil
    else lockUp("switched off") end
    if K.within then K.out(true) end
    K.clear("now")
  end
  return K
end

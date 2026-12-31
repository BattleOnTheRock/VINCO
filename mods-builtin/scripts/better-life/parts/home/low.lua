-- Lying low: wanted, and behind your own door or in a room where nobody is. Part of parts/home (main.lua loads it). VINCO (PolyForm
-- Noncommercial 1.0.0), own work.
--   the stars   one goes after the other, each after the time of the settings. Whatever else changes them (the game, other clothes, a bribe)
--               starts that time anew, so two never take one away for the same wait
--   seen        an officer had you in view just before you went in, or is there now: somebody knocks first. You can talk to them at the door,
--               or keep still, then the first star takes twice as long. Who does not believe you ends it here until the stars are gone
--   it ends     when you leave, shoot, or an officer sees you (the window), when new stars come, and always in a mission
-- "My home is private" (estate.lua) takes stars that BEGIN in your home; these here are the ones you bring along. H.lowering() tells it when
-- a star came from here. Not seen in the game yet: whether giving back one star less tells the police where you are (question 423 looks).
return function(vh, H, S, P)
  local L = {}
  local n = function(name, ...) return vh.native(name, ...) end
  local MEMORY, KNOCK, AWAY, DOOR = 10000, 15000, 8, 8      -- ms an officer's look counts; ms until the knock; metres you may go from a room; at a home without a room
  local COP = "s_m_x_ca_policeambient_00"         -- the officer of City services
  local lie                                       -- {k, home = h, at, kind = "home" | "door" | "room", level, left, last, seen, visit, eyes}
  local seenAt, wornAt, out, denied, since, lowered, quiet = -1e9, nil, nil, nil, nil, -1e9, 0
  local cap                                       -- {level, was, till}: the most possible for a moment, see star() below
  local function say(text) vh.notify("Homes: " .. text) end
  local function log(...) vh.log("home: lying low: " .. string.format(...)) end
  local function stars(me) return tonumber((n("PLAYER::GET_PLAYER_WANTED_LEVEL", me))) or 0 end
  local function each() return H.cfg().low_time * 1000 * (lie and lie.kind == "door" and 1.5 or 1) end
  local function clock(ms) local s = math.max(0, math.ceil(ms / 1000)) return string.format("%d:%02d", s // 60, s % 60) end
  local function wears() local o = {} for i, id in ipairs(vh.wears(S.me()) or {}) do o[i] = tostring(id) end return o end
  local function changed()                        -- two other pieces since an officer saw you: the measure of Police Supremacy
    if not wornAt or #wornAt == 0 then return false end
    local was, k = {}, 0
    for _, id in ipairs(wornAt) do was[id] = true end
    for _, id in ipairs(wears()) do if not was[id] then k = k + 1 end end
    return k >= 2
  end

  local kinds = {}                                -- model -> is it an officer
  local function isCop(p)
    local key = vh.model_key(p)
    if key == nil then return false end
    if kinds[key] == nil then
      local name = tostring(vh.model_name(key) or ""):lower()
      kinds[key] = not name:find("dispatch") and (name:find("police") or name:find("copsc") or name:find("mmcops") or name:find("tactical") or name:find("swat")) ~= nil
    end
    return kinds[key]
  end
  local function inView(me, far, other)           -- an officer with a clear view of you, other: somebody else in a room instead
    local at = S.pos(me)
    for _, p in ipairs(vh.nearby_people(far, 32)) do
      if p ~= me and not (lie and lie.visit and lie.visit.q and lie.visit.q.ped == p) and S.alive(p) and isCop(p) ~= (other == true) and S.far(S.pos(p), at) <= far
        and not (other and vh.story_person and vh.story_person(p)) and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", p, me, true, false) == true then return true end
    end
    return false
  end
  local function inside(me) return (tonumber((n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me))) or 0) ~= 0 end
  local function home(p, far)                     -- a home of yours not further away than that, and its door
    local best, d
    for _, h in ipairs(H.mine()) do
      local at = H.door(h) or h
      local a = S.far(p, at)
      if a <= far and math.abs(p.z - at.z) <= 8 and (not d or a < d) then best, d = h, a end
    end
    return best, best and (H.door(best) or best)
  end
  local function place(me, p)                     -- where you could lie low just now
    local room = inside(me)
    local h, at = home(p, room and 25 or DOOR)
    if h then return {k = H.keyOf(h), home = h, at = at, kind = room and "home" or "door"} end
    if room and not inView(me, 12, true) then
      local o = out or p
      return {k = string.format("room_%d_%d", o.x // 10, o.y // 10), at = o, kind = "room"}
    end
  end

  -- One star less. The game has no order for it, but a lower "most possible" takes the stars above it away at once, and they stay away when the
  -- old number is back (measured 2026-12-27, question 423: 2 became 1). All of them away and one back did not work: right after it there were
  -- none, half a second later two.
  local function capBack()
    if cap and n("PLAYER::GET_MAX_WANTED_LEVEL") == cap.level then n("PLAYER::SET_MAX_WANTED_LEVEL", cap.was) end
    cap = nil
  end
  local function star(me, level)
    lowered = vh.ticks()
    if level < 1 then return n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end
    vh.emit("police_called", {from = "home"})     -- Police Supremacy: this is no new star, no witness is asked
    capBack()
    local most = n("PLAYER::GET_MAX_WANTED_LEVEL")
    if type(most) == "number" and most > level then
      cap = {level = level, was = most, till = vh.ticks() + 2500}
      n("PLAYER::SET_MAX_WANTED_LEVEL", level)
    end
  end
  function L.lowering() return vh.ticks() - lowered < 3000 end      -- the stars of now came from here

  local function send(how)                        -- the officer at the door goes
    local v = lie and lie.visit
    if v and v.q and not v.q.over then S.leave(v.q, "done", how) end
  end
  local function over(text, why)
    if not lie then return end
    send("walk")
    log("over at %s with %d stars: %s", lie.k, lie.level, why or text)
    lie, since = nil, nil
    if text then say(text) end
  end
  local function deny(text, why)                  -- they know this place: not here again until the stars are gone
    if not lie then return end
    denied = lie.k
    over(text, why)
  end

  -- ---------------------------------------------------------------- somebody knocks
  local function settled(v, twice)                -- the visit is over, the time begins
    if not lie or lie.visit ~= v or v.done then return end
    v.done = true
    lie.left = each() * (twice and 2 or 1)
    lie.last = vh.ticks()
  end
  local function chance()
    local c = 55 + (changed() and 30 or 0) - math.max(0, lie.level - 2) * 12
    if lie.home and P.neighbour then
      local _, a = P.neighbour(lie.k, 1)
      local _, b = P.neighbour(lie.k, 2)
      if (a + b) / 2 >= 60 then c = c + 15 end
    end
    return math.max(10, math.min(95, c))
  end
  L.chance = function() return lie and chance() end
  local function talk(q)
    local v = lie and lie.visit
    if not v or v.q ~= q or v.talked then return end
    v.talked, q.stay = true, nil
    local good = changed()
    vh.talk{ped = q.ped, name = "Officer", seconds = 25, level = 1, text = "Good day. We are looking for somebody who was seen going in here.",
      options = {{id = "day", text = lie.home and "I have been at home all day" or "I have been in here all day"}, {id = "clothes", text = "In these clothes?", why = not good and "You still wear what they saw" or nil}, {id = "shut", text = "Close the door"}},
      on_answer = function(id)
        if not lie or lie.visit ~= v or v.done then return end
        local safe = chance() + (id == "clothes" and 10 or 0)
        if id ~= "day" and id ~= "clothes" then
          settled(v, true) send("walk")
          return say("nobody opens. They go, but they keep an eye on the house")
        end
        if math.random(100) <= safe then
          settled(v) send("walk")
          log("the officer believed it, %d %%", safe)
          return say("the officer believes you and goes")
        end
        send("stay")
        deny("the officer knows your face. Get away from here", string.format("not believed, %d %%", safe))
      end}
  end
  local function knock(v)
    local at = lie.at
    v.at, v.till = vh.ticks(), vh.ticks() + 45000
    say("somebody knocks. Go to the door and talk, or keep still")
    vh.after(0, function()
      if not lie or lie.visit ~= v or v.done then return end
      local h = lie.home or {id = lie.k}
      v.q = P.stands and P.stands(h, "officer", {at = {x = at.x, y = at.y, z = at.z}, model = COP, name = "Officer", pose = "arms", text = "Talk to the officer", stay = 60000,
        right = lie.home and 1.6 or 0, ahead = lie.home and 1.2 or 0, on_use = talk})
      log("a visit at %s, %s", lie.k, v.q and "an officer stands there" or "nobody could be placed")
    end)
  end

  -- ---------------------------------------------------------------- twice a second
  function L.tick(now)
    if cap and now >= cap.till then capBack() end
    local me = H.cfg().low and S.me()
    local level = me and stars(me) or 0
    if level == 0 then
      if lie then over(H.cfg().low and "the police have stopped looking for you" or nil, H.cfg().low and "no stars left" or "switched off") end
      denied, since, out = nil, nil, nil
      return
    end
    if vh.mission() ~= false or not S.alive(me) or S.car(me) or S.engaged() then
      since = nil
      return over(nil, "a mission, a car or somebody else has you")
    end
    if vh.paused and vh.paused() then if lie then lie.last = now end return end
    local p, room = S.pos(me), inside(me)
    if not room then out = {x = p.x, y = p.y, z = p.z} end
    local eyes = inView(me, 60)
    if eyes then seenAt, wornAt = now, wears() end
    if n("PED::IS_PED_SHOOTING", me) == true then
      quiet = now + 20000
      return over("a shot. Everybody knows where you are now", "you shot")
    end
    if not lie then
      if now < quiet then since = nil return end
      local w = place(me, p)
      if not w or w.k == denied or eyes then since = nil return end
      if not since or since.k ~= w.k then      -- five seconds: whoever only runs through does not hide
        since = {k = w.k, at = now, seen = now - seenAt < MEMORY}
        return
      end
      if now - since.at < 5000 then return end
      w.level, w.seen, w.last = level, since.seen, now
      lie = w
      w.left = each()
      if w.seen then w.visit = {due = now + KNOCK} end
      log("begins at %s (%s) with %d stars, %s", w.k, w.kind, level, w.seen and "seen going in" or "unseen")
      return say(w.seen and "you lie low, but they saw you go in" or "you lie low. Nobody saw you go in")
    end
    -- still there?
    local h = lie.home
    local far = S.far(p, lie.at)
    if lie.kind == "door" and room and far <= 25 then lie.kind = "home" elseif lie.kind == "home" and not room and far <= DOOR then lie.kind = "door" end
    if lie.kind == "door" and far > DOOR + 4 or lie.kind == "home" and (not room or far > 40) or lie.kind == "room" and (not room and far > AWAY or room and far > 60) then
      return over("you left. The police go on looking for you", "you left") end
    if h and not H.owned()[h.id] and h.id then return over(nil, "it is not yours any more") end
    if eyes then
      lie.eyes = (lie.eyes or 0) + 1
      if lie.eyes >= 2 then return over("an officer has seen you", "seen") end
    else lie.eyes = nil end
    if level > lie.level then return over("new stars. This is no place to hide any more", "more stars") end
    if level < lie.level then lie.level, lie.left, lie.helped = level, each(), true end      -- somebody else did it: the next one waits its whole time
    local v = lie.visit
    if v and not v.done then
      lie.last = now
      if v.q and S.there(v.q.ped) and not S.alive(v.q.ped) then return deny("an officer lies at the door. This is no place to hide any more", "the officer is dead") end
      if not v.at then if now >= v.due then knock(v) end
      elseif not v.talked and now >= v.till or v.talked and now >= v.till + 45000 or v.q and v.q.over then
        settled(v, true) send("walk")
        say("they go again, but they keep an eye on the house")
      end
      return
    end
    lie.left = lie.left - math.min(2000, now - lie.last)
    lie.last = now
    vh.task_line("lying-low", {left = "You lie low", mid = clock(lie.left), progress = math.max(0, math.min(1, 1 - lie.left / each()))})
    if lie.left <= 0 then
      local to = level - 1
      star(me, to)
      if to < 1 and not lie.helped then vh.emit("laid_low", {from = "home", k = lie.k, hours = 12}) end      -- all of them went here: the police forget some of what they know
      log("one star less, %d left", to)
      if to > 0 then lie.level, lie.left = to, each() say("one star less") end
    end
  end
  function L.state() return lie end
  function L.text()
    if not H.cfg().low then return "off" end
    local me = S.me()
    if not me or stars(me) == 0 then return "nobody looks for you" end
    if not lie then return denied and "they know that place" or "not hidden" end
    if lie.visit and not lie.visit.done then return "somebody comes to the door" end
    return "next star in " .. clock(lie.left)
  end
  function L.stop() capBack() if lie then send("walk") lie = nil end since = nil end
  function L.forget() capBack() lie, since, denied, out, seenAt, wornAt, quiet = nil, nil, nil, nil, -1e9, nil, 0 end      -- after a load: nobody of before is there, and the most possible is the game's own again
  vh.every(500, function() L.tick(vh.ticks()) end)
  vh.on("player_spawned", L.forget)
  vh.on_stop(L.stop)
  return L
end

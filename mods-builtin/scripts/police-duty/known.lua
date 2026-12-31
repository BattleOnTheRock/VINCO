-- Police duty, who got away stays (in testing): a list with a name, how they look, what for, and where they were seen last.
--   how they come onto it   you were near enough, their car had a plate, or somebody knew them. Nobody knows who it was: they are only gone
--   how you meet again      in a later call with a witness, who knows them; or somebody has seen them, and you go there yourself. Whoever is
--                           visited without a chase is easier to talk to, unless you hurt them the last time
--   breaking off            somebody gets hurt in a chase: the radio asks once. To let them drive is right when you know who it is: a warrant,
--                           and a day later you hear where they are. Going on is your decision, and everybody else who gets hurt costs standing
-- The list holds ten and lies in the store under "known", so it belongs to the save. scene.lua makes the meetings, main.lua the arrests.
-- Tested outside the game only: nobody has met somebody again in the game yet.
return function(vh, H, S, U)                      -- H: main.lua's table
  local n, cfg = H.n, H.cfg
  local K = {}
  local A = load(vh.read_file("area.lua"), "=area")()(vh)
  local MOST, NEAR, ASIDE = 10, 90, 35            -- entries; metres at which somebody is put at their place, and not nearer than that
  local NAMES = {"J. Ortega", "M. Whitfield", "R. Castellano", "D. Nguyen", "T. Baptiste", "K. Lindqvist", "S. Moreau", "L. Hargrove", "A. Pruitt", "C. Delgado", "N. Aldana", "P. Marsh", "E. Kowalski", "V. Tremblay"}
  local list, no
  local function load_()
    local k = vh.store.get("known", nil)
    list, no = {}, type(k) == "table" and tonumber(k.no) or 0
    for _, e in ipairs(type(k) == "table" and type(k.list) == "table" and k.list or {}) do
      if type(e) == "table" and type(e.name) == "string" and type(e.what) == "string" and tonumber(e.x) and tonumber(e.y) and #list < MOST then list[#list + 1] = e end
    end
    K.list = list
    K.day = type(k) == "table" and tonumber(k.day) or nil      -- the day the radio last spoke of one of them: said once a day, also after a load
  end
  local function save() vh.store.set("known", {no = no, list = list, day = K.day}) end
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: known: " .. string.format(text, ...)) end
  load_()
  K.save = save
  function K.get(id) for i, e in ipairs(list) do if e.no == id then return e, i end end end
  local function open(e) return e.state ~= "caught" end
  local function name()
    local free = {}
    for _, x in ipairs(NAMES) do local used = false; for _, e in ipairs(list) do used = used or e.name == x end if not used then free[#free + 1] = x end end
    return free[math.random(#free)]
  end
  function K.add(o)                               -- o: {what, look, nature, armed, name, how, at, state, tip}; -> the entry
    if #list >= MOST then                         -- the oldest who was caught goes first, else the oldest
      local out = 1
      for i, e in ipairs(list) do if not open(e) then out = i break end end
      table.remove(list, out)
    end
    no = no + 1
    local e = {no = no, name = o.name or name(), what = o.what, look = o.look, nature = o.nature, armed = o.armed, how = o.how, area = S.area(o.at), day = S.day(), x = o.at.x, y = o.at.y, z = o.at.z, state = o.state or "open", tip = o.tip}
    list[#list + 1] = e
    save()
    log("%s: %s, %s", e.name, e.what, e.state)
    return e
  end

  -- ---------------------------------------------------------------- somebody got away
  -- c: a call of main.lua, or what of it there is: {kind, suspect, chase, near, shot}. -> the entry, or nil when nobody knows them
  function K.lost(c, why)
    if not cfg.known then return end
    local k = c.kind
    local e = k.no and K.get(k.no)
    if not e and not (k.name or k.scene or c.chase or c.near) then return log("nobody knows who that was") end
    local at = S.there(c.suspect) and S.pos(c.suspect) or S.pos(S.me())
    local how = (c.shot or c.stunned) and "hurt" or "fair"
    if e then
      e.x, e.y, e.z, e.area, e.day, e.state, e.how, e.tip = at.x, at.y, at.z, S.area(at), S.day(), why == "warrant" and "warrant" or "open", how, nil
      save()
    else
      e = K.add{name = k.name, what = k.text, look = k.look or c.look, nature = k.nature or (k.armed and "knife" or "runs"), armed = k.armed ~= nil or nil, how = how, at = at, state = why == "warrant" and "warrant" or "open"}
    end
    if why ~= "warrant" then vh.after(4000, function() say(string.format("that was %s. You will meet again", e.name)) end) end
    return e
  end
  function K.caught(id, result)                   -- the arrest of somebody on the list
    local e = K.get(id)
    if not e then return end
    e.state, e.tip, e.day = "caught", nil, S.day()
    save()
    if result == "arrest" then U.standing(2); vh.after(5000, function() say(string.format("that closes the file on %s", e.name)) end) end
  end

  function K.free(r)                              -- a court let somebody go, for want of a good report: on the list again
    if not cfg.known or not r.look or not S.me() then return end
    local e = r.no and K.get(r.no)
    if e then e.state, e.day, e.tip = "open", S.day(), nil save() return end
    K.add{name = r.name, what = r.what or "somebody with a warrant", look = r.look, nature = r.nature, at = S.pos(S.me())}
  end

  -- ---------------------------------------------------------------- meeting again
  local function before(e)                        -- as scene.lua takes it
    return {no = e.no, name = e.name, how = e.how, state = e.state, look = e.look, nature = e.nature or "runs", line = string.format("Seen before? That was %s. Everybody round here knows them.", e.name)}
  end
  function K.again(share)                         -- one call in so many, in percent, is about somebody you know; the one of today first
    if not cfg.known or math.random(100) > share then return nil end
    local best
    for _, e in ipairs(list) do if open(e) and (e.today == S.day() or not best) then best = e end end
    return best and before(best) or nil
  end
  function K.hear(area)                           -- a passer-by: do they know where somebody from the list is? -> the name
    if not cfg.known then return nil end
    for _, e in ipairs(list) do if open(e) and not e.tip and e.area == area then e.tip = true; save(); return e.name end end
  end
  -- Somebody you once let go tells you something (street-life, "duty_hint"): where one of them is, or that they have heard nothing.
  function K.hint()
    if cfg.known then for _, e in ipairs(list) do if open(e) and not e.tip then e.tip = true save() return say(string.format("the hint: %s was seen near %s. The list leads you there", e.name, e.area)) end end end
    say("the hint: nothing new, but they keep their ears open")
  end
  vh.on("duty_hint", function(_, v) if type(v) == "table" then K.hint() end end)
  function K.next() for i = #list, 1, -1 do if open(list[i]) and list[i].tip then return list[i] end end end      -- the latest whose place is known
  function K.lead()                               -- the row: the way there
    local e = K.next()
    if not e then return say(#list > 0 and "nobody has seen them yet. Ask people, or wait for the radio" or "nobody has got away from you") end
    -- Not to the spot itself: to the middle of a circle round it, smaller with every time they were seen
    local r = math.max(25, 45 - 5 * math.min(4, tonumber(e.seen) or 0))
    local at = A.middle(e, r)
    vh.emit("guide_to", {name = e.name, x = at.x, y = at.y, z = at.z, from = "police-duty"})
    say(string.format("%s was seen near %s, within %s of there. Walk up quietly, and it may go without a chase", e.name, e.area, H.distance(r)))
  end
  function K.line(i)                              -- the row of an entry; 1: the latest
    local e = list[#list + 1 - i]
    if not e then return "-" end
    local days = S.day() - (tonumber(e.day) or 0)
    local where = e.state == "caught" and "caught" or e.tip and "seen again near " .. e.area or (e.state == "warrant" and "a warrant is out, " or "last seen ") .. (days == 0 and "today" or days == 1 and "yesterday" or days > 1 and days .. " days ago" or "earlier") .. " near " .. e.area
    return e.name .. ", " .. vh.translate(e.what) .. ": " .. where
  end
  function K.at(i)                                -- the same as an item of a window
    local e = list[#list + 1 - i]
    if not e then return end
    return {text = e.name, sub = vh.translate(e.what) .. ". " .. (e.state ~= "caught" and e.tip and "seen again near " or "last seen near ") .. e.area, right = e.state == "caught" and "caught" or e.state == "warrant" and "a warrant is out" or nil, tone = e.state == "caught" and "good" or e.tip and "warn" or nil}
  end
  local triedAt, tried = -1e9, {}                 -- tried: number -> when they were last put there
  function K.tick(now)                            -- once a second
    if not cfg.known or not H.onDuty() then return end
    local today = S.day()
    if K.day ~= today and S.hour() >= 7 and U.free() then      -- once a day the radio has heard of one of them. A warrant is a day old by then
      K.day = today
      for _, e in ipairs(list) do
        if open(e) and not e.tip and today ~= e.day then
          e.tip, e.seen = true, (tonumber(e.seen) or 0) + 1
          vh.notify(string.format("Dispatch: %s was seen again, near %s. The list on the mod's page leads you there", e.name, e.area))
          break
        end
      end
      save()
    end
    if now - triedAt < 3000 or not U.free() then return end
    triedAt = now
    local here = S.pos(S.me())
    for _, e in ipairs(list) do
      local d = open(e) and e.tip and now - (tried[e.no] or -1e9) > 300000 and S.far(e, here)
      if d and d < NEAR and d > ASIDE then
        vh.after(0, function() if U.free() and H.scene.visit(e, before(e)) then tried[e.no] = now end end)
        return
      end
    end
  end

  -- ---------------------------------------------------------------- a chase that hurts others
  function K.watch(c, now, me)                    -- four times a second while somebody runs or drives
    if not cfg.breakoff or now < (c.lookAt or 0) or c.state ~= "driving" and c.state ~= "running" then return end
    c.lookAt = now + 1000
    c.hurt = c.hurt or {}
    local mine = S.car(me)
    local fresh = 0
    for _, p in ipairs(vh.nearby_people(45, 32)) do
      local key = tostring(p)
      if not c.hurt[key] and p ~= c.suspect and p ~= me and not S.taken(p) and (n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, me, true, true) == true or mine and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, mine, true, true) == true
        or c.car and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, c.car, true, true) == true) then
        c.hurt[key], fresh = true, fresh + 1
      end
    end
    if fresh == 0 then return end
    c.others = (c.others or 0) + fresh
    if c.asked then
      if c.asked == "answered" and (c.costs or 0) < 3 then c.costs = (c.costs or 0) + 1; U.judged(false, 0, "somebody else got hurt, and you had been asked to break it off") end
      return
    end
    if not (c.kind.name or c.kind.scene or c.chase or c.near) then return end      -- nobody knows who it is: there is nothing to break it off for
    c.asked = "open"
    c.question = vh.call{name = "Dispatcher", text = "Somebody got hurt out there. We know who it is, and tomorrow is another day. Break it off?", yes = "I break it off", no = "I stay on them", seconds = 15, on_answer = function(id)
      c.question = nil
      if H.call() ~= c then return end
      if id ~= "yes" then c.asked = id == "no" and "answered" or "open" return end      -- no answer: nothing is held against you
      c.broke = true
      local e = K.lost(c, "warrant")
      H.book.add(c.kind.text, "broke")
      H.close(nil)
      U.judged(true, 120, e and string.format("nobody else gets hurt. A warrant is out for %s", e.name) or "nobody else gets hurt")
    end}
  end
  vh.on("player_spawned", function() vh.after(200, load_) end)      -- the list of this save
  return K
end

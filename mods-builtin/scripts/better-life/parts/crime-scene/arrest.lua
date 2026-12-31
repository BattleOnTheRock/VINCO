-- What becomes of somebody who was arrested. The same file in Police Supremacy, Street life, City traffic, Conversations, Police duty,
-- Partner and Crime scene (tests/arrest_copies_test.py compares them): change it in one place, copy it to the others.
-- The patrol car of City services is asked first (events "suspect_ready", "suspect_state", "suspect_drop"). When it cannot come, the
-- officer who is there leads them off on foot; without one they walk off. Nobody is left standing, and nobody of a mission is touched.
--   (out of their car >) asked > waiting / coming > near > here > taken          or  > foot > done
-- You cuffed them yourself and no officer is there: they stay where they are, in their cuffs, and the car is asked three times more (state
-- "again"). Until 2026-12-25 they strolled off before your eyes when it did not get through.
-- A passer-by who cannot leave their posture is not taken: seen twice before the arrest, or for four seconds after it began.
-- Whoever the game calls cuffed also wears handcuffs that are seen (cuffs.lua beside this file), until they come off, in the patrol car too;
-- in Police Supremacy so do you when City services takes you to the station. In testing.

return function(vh, H)                           -- H: n = the mod's native call, log(text), from = the mod's id, release(e) = for people this mod made
  local n = H.n
  local ANSWER, HOLD, MOST, FOOT_MOST = 1500, 8000, 300000, 90000
  local ARREST_MOST, OUT_MOST = 20000, 15000     -- the officer has this long for the arrest itself; they have this long to get out of a car
  local AGAIN, ALONE_MOST = 20000, 240000        -- until the car is asked again; as long as they stand there without an officer
  local RAN, RAN_LOOSE, AWAY, LOST = 40, 120, 45, 250      -- metres
  local STIFF = 4000                             -- ms somebody may seem to be stuck in a posture before they are let go
  local stiff = {}                               -- tostring(ped) -> when they were first seen stuck
  local list, timer = {}, nil
  local M = {last = "none yet"}
  local cuffs                                    -- without the file, or without the permission "spawn", none are seen and all else is the same
  do
    local make = vh.has("read_file") and load(vh.read_file("cuffs.lua") or "", "=cuffs-" .. tostring(H.from))
    make = make and make()
    cuffs = make and make(vh, {n = n, log = H.log, from = tostring(H.from)}) or nil
  end
  M.cuffs = cuffs
  local function cuffed(p)                       -- does the game say so? Then they are seen from now on
    local on = n("TASK::IS_PED_CUFFED", p)
    if on and cuffs then cuffs.on(p) end
    return on
  end

  local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) end
  local function alive(e) return there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function carOf(p) local c = n("PED::GET_VEHICLE_PED_IS_USING", p, false) return c ~= 0 and c or nil end
  local function me() local p = n("PLAYER::PLAYER_PED_ID") return p ~= 0 and p or nil end
  local function note(c, text) M.last = text; H.log("arrest: " .. text .. string.format(" (%.0f s)", (vh.ticks() - c.start) / 1000)) end

  -- Some people of the street cannot leave the posture they are in: they never lift their hands and slide along sitting. The game says of
  -- them that they use a posture and are not active in it. On the way out of a posture that may hold for a moment, too, so one look is not enough.
  local function rigid(p) return n("PED::IS_PED_USING_ANY_SCENARIO", p, false) == true and n("TASK::IS_PED_ACTIVE_IN_SCENARIO", p, false) == false end

  local function wander(p)
    if not alive(p) then return end
    if carOf(p) then n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) else n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
  end
  local function officer(c) for _, o in ipairs(c.cops) do if alive(o) then return o end end end
  local function done(c, how)                    -- how: "taken": the car has them; "walks": they are free to go; "ran"
    for i, x in ipairs(list) do if x == c then table.remove(list, i); break end end
    if #list == 0 and timer then vh.cancel(timer); timer = nil end
    if c.asking and how ~= "taken" then vh.emit("suspect_drop", {who = c.who}) end
    c.over = true
    local p = c.ped
    if how ~= "taken" and alive(p) and (c.held or not c.loose) then
      if n("TASK::IS_PED_CUFFED", p) then n("TASK::UNCUFF_PED", p) end
      if cuffs then cuffs.off(p) end
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
      n("PED::SET_PED_KEEP_TASK", p, false)
      if how ~= "ran" then
        n("TASK::CLEAR_PED_TASKS", p, false, false)
        wander(p)
      end
    end
    if c.mine and there(p) then H.release(p) end
    for _, o in ipairs(c.cops) do
      if c.back then c.back(o)
      else
        wander(o)
        if c.copsMine and there(o) then H.release(o) end
      end
    end
    c.cops = {}
  end

  local function hold(c, now)                    -- they wait, and so does the officer
    if now - (c.holdAt or -HOLD) < HOLD then return end
    c.holdAt, c.held = now, true
    local o = officer(c)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c.ped, true)
    local bound = n("TASK::IS_PED_CUFFED", c.ped)
    if bound then n("TASK::TASK_STAND_STILL", c.ped, HOLD + 4000)
    else n("TASK::TASK_HANDS_UP", c.ped, HOLD + 4000, o or me(), -1, 0) end
    if o and not carOf(o) and (bound or now - c.start > ARREST_MOST) then       -- before that he is busy with the arrest
      if flat(pos(o), pos(c.ped)) > 4 then n("TASK::TASK_GO_TO_ENTITY", o, c.ped, -1, 1.4, 2.0) else n("TASK::TASK_STAND_STILL", o, HOLD + 4000) end
    end
  end
  local function lead(c, now)                    -- on foot: the officer walks off, they walk beside
    if now - (c.leadAt or -99999) < 9000 then return end
    c.leadAt = now
    local o, p = officer(c), c.ped
    if carOf(p) then return n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
    if not o then
      if n("TASK::IS_PED_CUFFED", p) then n("TASK::TASK_STAND_STILL", p, 13000) return end      -- in cuffs nobody strolls off: they stand there until you go
      if not c.alone then c.alone = true; n("TASK::CLEAR_PED_TASKS", p, false, false); wander(p) end
      return
    end
    if carOf(o) then return n("TASK::TASK_LEAVE_ANY_VEHICLE", o, 0, 0) end
    if not c.led then
      c.led = true
      n("TASK::CLEAR_PED_TASKS", o, false, false)
      n("TASK::CLEAR_PED_TASKS", p, false, false)
      n("TASK::TASK_WANDER_STANDARD", o, 10.0, 0)
    end
    n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", p, o, {x = 0.7, y = 0.4, z = 0.0}, 1.4, -1, 1.0, true, false, false, false, false)
  end
  local function onFoot(c, why, last)            -- last: asking again does not help
    if c.state == "foot" then return end
    if c.asking then c.asking = false; vh.emit("suspect_drop", {who = c.who}) end
    if c.refused and c.refused(why) then         -- the mod has a way of its own
      note(c, "no patrol car: " .. why)
      return done(c, c.held and "walks" or "ran")
    end
    local stays = not officer(c) and n("TASK::IS_PED_CUFFED", c.ped) == true
    if stays and not last and (c.again or 0) < 3 then
      c.again = (c.again or 0) + 1
      c.state, c.since, c.holdAt = "again", vh.ticks(), nil
      if c.again == 1 then vh.notify("Police: no car gets through to them. They wait here in cuffs, and one is asked again") end
      return note(c, "waits in cuffs, the car is asked again: " .. why)
    end
    c.state, c.since, c.leadAt = "foot", vh.ticks(), nil
    if stays then vh.notify("Police: nobody can fetch them. When you go, they are let go") end
    note(c, (officer(c) and "led away on foot: " or stays and "stands there in cuffs: " or "walked off: ") .. why)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c.ped, true)
    c.held = true
  end

  local function ask(c)
    c.state, c.asking, c.askedAt, c.at = "asked", true, vh.ticks(), pos(c.ped)
    vh.emit("suspect_ready", {who = c.who, from = H.from, mine = c.mine == true, loose = c.loose == true})
  end
  local function step(c, now)
    local p, my = c.ped, me()
    if not there(p) then note(c, "they are gone") return done(c, "ran") end
    if n("ENTITY::IS_ENTITY_DEAD", p) then note(c, "they died") return done(c, "ran") end
    if vh.has("mission") and vh.mission() == true then note(c, "let go: a mission runs") return done(c, "walks") end
    local bound = cuffed(p)
    if c.stiff and (bound or not rigid(p)) then c.stiff, stiff[c.who] = nil, nil end
    if c.stiff and now - c.stiff >= STIFF then   -- no order reaches them: nobody is led off sitting
      note(c, "they cannot leave their posture, let go")
      local own = c.refused and c.refused("they cannot leave their posture")
      return done(c, own and not c.held and "ran" or "walks")
    end
    local d = my and flat(pos(my), pos(p)) or LOST
    if d > LOST and c.state ~= "here" then note(c, "you left them behind") return done(c, "walks") end
    if c.state == "foot" then
      if now - c.since > (officer(c) and FOOT_MOST or ALONE_MOST) or d > AWAY and not n("ENTITY::IS_ENTITY_ON_SCREEN", p) then return done(c, "walks") end
      return lead(c, now)
    end
    if c.state == "again" then
      if now - c.start > MOST then return onFoot(c, "it took too long", true) end
      if now - c.since > AGAIN then return ask(c) end
      return hold(c, now)
    end
    if c.state == "out" then
      if not carOf(p) then return ask(c) end
      if now - c.start > OUT_MOST then return onFoot(c, "they did not get out of the car") end
      if now - (c.leadAt or -99999) > 5000 then c.leadAt = now; n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
      return
    end
    if c.state == "asked" and now - c.askedAt > ANSWER then return onFoot(c, "City services is off", true) end
    if now - c.start > MOST then return onFoot(c, "it took too long", true) end
    if c.state == "here" then return end         -- the officer of the patrol car has them
    if flat(pos(p), c.at) > (c.loose and not c.held and RAN_LOOSE or RAN) then note(c, "they ran") return done(c, "ran") end
    if c.loose and c.state ~= "near" then return end
    local o = officer(c)
    if o and not c.cuffed and now - c.start > 3000 and flat(pos(o), pos(p)) < 2.2 then       -- he is with them: the cuffs
      c.cuffed = true
      if not n("TASK::IS_PED_CUFFED", p) then n("TASK::CUFF_PED", p) end
    end
    hold(c, now)
  end
  local function tick()
    if vh.has("paused") and vh.paused() then return end
    local now = vh.ticks()
    for i = #list, 1, -1 do if list[i] then step(list[i], now) end end
  end

  vh.on("suspect_state", function(_, v)
    if type(v) ~= "table" then return end
    for _, c in ipairs(list) do
      if c.who == v.who and c.asking then
        if v.state == "taken" then
          c.asking = false
          note(c, "taken away in a patrol car")
          return done(c, "taken")
        elseif v.state == "refused" then
          c.asking = false
          return onFoot(c, tostring(v.text or "it did not come"))
        end
        c.state = v.state
        return
      end
    end
  end)

  -- ped: who was arrested. o: cops (the officers who are there), copsMine and mine (this mod made them), loose (nobody holds them yet: they
  -- are only stopped once the patrol is there), back(cop) (instead of letting an officer walk off), refused(why) (true: the mod goes on itself)
  local function add(ped, o)
    if not alive(ped) or M.has(ped) then return false end
    if not o.mine and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", ped) then return false end
    local c = {ped = ped, who = tostring(ped), cops = o.cops or {}, copsMine = o.copsMine, mine = o.mine, loose = o.loose, back = o.back, refused = o.refused,
               state = "out", start = vh.ticks(), at = pos(ped)}
    if not c.loose then c.held, c.holdAt = true, c.start end      -- the mod gave them their first task itself
    list[#list + 1] = c
    timer = timer or vh.every(400, tick)
    return c
  end
  function M.take(ped, o)
    local key, now, bad = tostring(ped), vh.ticks(), false
    if not (o and o.mine) and alive(ped) and not n("TASK::IS_PED_CUFFED", ped) and rigid(ped) then      -- somebody in cuffs is never refused
      for k, at in pairs(stiff) do if now - at > 120000 then stiff[k] = nil end end
      bad, stiff[key] = true, stiff[key] or now
      if now - stiff[key] >= 1000 then H.log("arrest: they cannot leave their posture, not taken") return false end
    end
    local c = add(ped, o or {})
    if c and bad then c.stiff = now end
    if c and not carOf(ped) then ask(c) end
    return c ~= false
  end
  function M.foot(ped, o, why)                   -- without asking for the car: it was asked already
    local c = add(ped, o or {})
    if not c then return false end
    c.refused = nil
    onFoot(c, why, true)
    return true
  end
  -- The mod looks after them itself again: the car is called off, and nobody is let go. -> the officers who were with them, or nil
  function M.give(ped)
    for i, c in ipairs(list) do
      if c.ped == ped then
        table.remove(list, i)
        if #list == 0 and timer then vh.cancel(timer); timer = nil end
        if c.asking then c.asking = false; vh.emit("suspect_drop", {who = c.who}) end
        c.over = true
        note(c, "taken over by you")
        return c.cops
      end
    end
  end
  function M.cuffed(ped) if cuffs and alive(ped) then cuffs.on(ped) end end    -- the mod cuffed somebody itself and hands them over later
  if H.from == "police-supremacy" then           -- your own arrest: City services cuffs you and says how it goes, every three seconds
    vh.on("own_arrest_state", function(_, v)
      local p = me()
      if p and cuffs and type(v) == "table" and (v.state == "cuffed" or n("TASK::IS_PED_CUFFED", p)) then cuffs.on(p) end
    end)
  end
  function M.has(e)                              -- a suspect or an officer of an arrest that is not over: hands off
    if e == nil then return false end
    for _, c in ipairs(list) do
      if c.ped == e then return true end
      for _, o in ipairs(c.cops) do if o == e then return true end end
    end
    return false
  end
  function M.state(ped) for _, c in ipairs(list) do if c.ped == ped then return c.state end end end
  local WORDS = {again = "waits in cuffs, the car is asked again", out = "gets out of the car", asked = "the patrol car is asked", waiting = "waits for the patrol car", coming = "the patrol car is coming", near = "the officer gets out", here = "is put into the car"}
  function M.text()                              -- one line for the mod's page
    local c = list[#list]
    if not c then return M.last end
    return WORDS[c.state] or M.last
  end
  function M.stop(why)                           -- a load, a death, or the mod is switched off
    for i = #list, 1, -1 do
      local c = list[i]
      if c then M.last = why or "called off"; done(c, "walks") end
    end
    if cuffs then cuffs.stop(why) end
  end
  return M
end

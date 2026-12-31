-- Hospital, the police beside you: you were hunted, went down and were brought in. Police Supremacy says every two seconds that it still wants you
-- ("police_wait"). Then two officers stand behind you in the hall as soon as you can see it. The doctor finishes first. After that they cuff you,
-- walk you out, and in front of the house a patrol car waits: from there on it is the arrest of City services, with the ride and Prison's question.
--   there   they stand behind you and come along when you walk
--   led     cuffs on, and out of the building. The way out of the hall is dark for a moment: the hall may lie elsewhere (hall.lua)
--   out     in front of the house, still dark: one of them holds you, and Police Supremacy asks for the car ("hospital_guard" with officer)
-- Asked for on 2026-12-29. Built and tested outside the game.
-- H: n, log, S, hall, case() -> a case runs, runs(part), quiet() -> no offer of a way back
return function(vh, H)
  local n, S, hall = H.n, H.S, H.hall
  local function log(...) H.log("guards: " .. string.format(...)) end
  local LOOK = "s_m_x_ca_policeambient_00"      -- the officers of the patrol car
  local HEARD, SETTLE, STAY = 6000, 1200, 60000  -- ms: the police still want you; after the doctor; the officer outside, at most
  -- metres: forward, right. Behind you is the door: one of two hung half in it and half in the air (2026-12-30). So beside you first, and only
  -- where the floor is yours, the room is yours and nothing stands between you.
  local PLACES = {{0.3, -1.3}, {0.3, 1.3}, {1.1, -1.4}, {1.1, 1.4}, {1.9, -1.2}, {1.9, 1.2}, {-0.7, -1.1}, {-0.7, 1.1}}
  local TALK = {"There you are. Hands behind your back.", "Come along. A car is waiting outside."}
  local MOVES = {}
  for _, name in ipairs({"INPUT_MOVE_LR", "INPUT_MOVE_UD", "INPUT_SPRINT", "INPUT_JUMP", "INPUT_ENTER", "INPUT_ATTACK", "INPUT_AIM"}) do MOVES[#MOVES + 1] = vh.joaat(name) end
  local G = {men = {}, wantedAt = -1e9}          -- state: nil, "there", "led", "out"
  local heard                                    -- what City services says of the arrest

  vh.on("police_wait", function(_, v) if type(v) == "table" then G.wantedAt = v.on == false and -1e9 or vh.ticks() end end)
  vh.on("own_arrest_state", function(_, v) if type(v) == "table" then heard = v.state end end)
  local function tell(officer) G.toldAt = vh.ticks() vh.emit("hospital_guard", {state = G.state, officer = officer}) end
  local function cuffed(p) return n("TASK::IS_PED_CUFFED", p) == true end
  local function free(p) if G.cuffs and S.alive(p) and cuffed(p) then n("TASK::UNCUFF_PED", p) end G.cuffs = nil end
  local function spot(p, forward, right)
    local a, h = S.pos(p), n("ENTITY::GET_ENTITY_HEADING", p) or 0
    return {x = a.x - math.sin(h) * forward + math.cos(h) * right, y = a.y + math.cos(h) * forward + math.sin(h) * right, z = a.z - 1.0}, h
  end
  function G.on() return G.state ~= nil end
  function G.wanted() return vh.ticks() - G.wantedAt < HEARD and vh.mission() == false and H.runs("city-services") and H.runs("police-supremacy") end
  local function away(how) for _, q in ipairs(G.men) do S.leave(q, "done", how) end G.men = {} end
  function G.stop(why, keep)                     -- keep: a load, so nobody of before is touched
    if not G.state then return end
    log("over (it was %s): %s", G.state, why)
    G.state = nil
    if not keep then free(S.me()) end
    G.cuffs = nil
    away("now")
  end
  local function inRoom(e, ped)
    local a, b = S.pos(e), S.pos(ped)
    return math.abs(a.z - b.z) < 0.35 and n("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", e) == n("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", ped)
      and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", ped, e, true, false) == true
  end
  -- In the dark, as soon as you stand in the hall. on(ms): waits; false when all of it is off.
  function G.place(ped, on)
    if G.state or not hall.within or not G.wanted() then return end
    local men = {}
    for _, p in ipairs(PLACES) do
      if #men == 2 then break end
      local at, h = spot(ped, p[1], p[2])
      local q = S.person{model = LOOK, at = at, heading = h, guest = true, stay = 900000, name = "Officer"}
      if q then
        local holds = false
        for i = 1, 6 do
          if not on(200) then S.leave(q, "stopped", "now") for _, m in ipairs(men) do S.leave(m, "stopped", "now") end return end
          holds = i >= 2 and hall.I.holds(q.ped, at) and inRoom(q.ped, ped)
          if holds then break end
        end
        if holds then men[#men + 1] = q else S.leave(q, "no floor there", "now") end
      end
    end
    if #men == 0 then return log("no place for an officer behind you: they wait outside") end
    G.men, G.state, G.since, G.freeAt = men, "there", vh.ticks(), nil
    log("%d officer(s) stand beside you", #men)
    tell()
  end
  local function officer() for _, q in ipairs(G.men) do if S.alive(q.ped) then return q end end end
  local function say(text) local q = officer() if q then vh.talk{ped = q.ped, name = "Officer", text = text, seconds = 4} end end

  -- Outside, still in the dark: the hall and its people are gone, so one of them is made anew beside you.
  local function outside(ped, on)
    away("now")
    if not on(100) then return G.stop("you are gone") end
    local at, h = spot(ped, -0.6, 1.1)
    local q, why = S.person{model = LOOK, at = at, heading = h, guest = true, stay = 900000, name = "Officer"}
    G.men, G.state, heard = {q}, "out", nil
    if not q then log("no officer outside: %s", tostring(why)) end
    on(300)
    tell(q and tostring(q.ped) or nil)
    local from = vh.ticks()
    while vh.ticks() - from < 10000 and heard ~= "coming" and heard ~= "cuffed" and heard ~= "refused" and heard ~= "over" and not (heard == nil and vh.ticks() - from > 3000) do
      if not on(200) then return G.stop("you are gone") end
    end
    log("outside after %.1f s in the dark, the arrest says: %s", (vh.ticks() - from) / 1000, tostring(heard))
    G.outAt = vh.ticks()
    if heard == "coming" or heard == "cuffed" then G.cuffs = nil else G.stop("nobody fetches you") end      -- the cuffs are City services' now
  end
  local function take()
    G.state = "led"
    H.quiet()
    vh.after(0, function()
      local ped = S.me()
      local function on(ms) vh.wait(ms) return G.state ~= nil and S.me() == ped and S.alive(ped) and vh.mission() == false end
      local q = officer()
      if not q then return G.stop("no officer is left") end
      say(TALK[1])
      n("TASK::TASK_GO_TO_ENTITY", q.ped, ped, -1, 1.0, 1.0)
      for _ = 1, 20 do if S.far(S.pos(q.ped), S.pos(ped)) < 1.6 then break end if not on(200) then return G.stop("you are gone") end end
      n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", ped, true, false)
      n("TASK::CUFF_PED", ped)
      G.cuffs = true
      tell()
      log("you are cuffed in the hall")
      if not on(1800) then return G.stop("you are gone") end
      say(TALK[2])
      local d, at = hall.doctor(), S.pos(ped)      -- away from the desk
      local from = d and S.pos(d.ped) or spot(ped, 2.0, 0.0)
      local far = math.max(0.1, S.far(from, at))
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS", ped, {x = at.x + (at.x - from.x) / far * 6, y = at.y + (at.y - from.y) / far * 6, z = at.z}, 1.0, nil, false, 0, -1.0)
      for _, m in ipairs(G.men) do if S.alive(m.ped) then n("TASK::TASK_GO_TO_ENTITY", m.ped, ped, -1, 1.0, 1.0) end end
      if not on(4500) then return G.stop("you are gone") end
      log("%.1f m walked to the way out", S.far(at, S.pos(ped)))
      if not hall.within then return G.stop("you are not in the hall any more") end
      hall.out(nil, outside)
      vh.after(40000, function() if G.state == "led" then G.stop("the way out broke off") end end)
    end)
  end
  local nextLook = 0
  function G.tick(now)                           -- four times a second
    if not G.state then return end
    local ped = S.me()
    if not ped or not S.alive(ped) then return G.stop("you are down") end
    if now - (G.toldAt or 0) > 3000 and G.state ~= "out" then tell() end
    if G.state == "out" then
      if G.outAt and (heard == "led" or heard == "seated" or heard == "refused" or heard == "over" or now - G.outAt > STAY) then
        G.state, G.outAt = nil, nil
        away("walk")
      end
      return
    end
    if G.state ~= "there" then return end
    if not hall.within and not hall.going() then return G.stop("you left the hall") end
    if not officer() then return G.stop("no officer is left") end
    if H.case() then G.freeAt = nil
    else
      G.freeAt = G.freeAt or now
      if now - G.freeAt > SETTLE then return take() end
    end
    if now < nextLook then return end
    nextLook = now + 2000
    for i, m in ipairs(G.men) do
      if S.alive(m.ped) then
        if S.far(S.pos(m.ped), S.pos(ped)) > 3.5 then n("TASK::TASK_GO_TO_ENTITY", m.ped, ped, -1, 1.4 + i * 0.4, 1.0) else n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", m.ped, ped, 2500, 0.0, 0.0, 0.0) end
      end
    end
  end
  vh.on_frame(function()
    if G.state == "led" or G.state == "out" and G.cuffs then for _, c in ipairs(MOVES) do n("PAD::DISABLE_CONTROL_ACTION", 0, c, true) end end
  end)
  return G
end

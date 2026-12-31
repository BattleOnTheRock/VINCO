-- City services, passers-by call for help. Part of City services (main.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
-- Somebody lies there badly hurt, something burns, there are shots or a wreck, and nobody has reported it for six seconds: a passer-by within
-- 25 m who sees it stops, takes out the phone, and eight seconds later the control room knows it (incident.lua), as if you had called, only
-- that it is not your call. At most every four minutes. Never while you are on duty, at a scene, in a mission or after the police began to look
-- for you, and never over somebody you hurt yourself: then it is Police supremacy whose witness calls.
return function(vh, H)
  local n, S, cfg, crews = H.n, H.S, H.cfg, H.crews
  local B = {calls = 0}
  local EACH, SEE, TALK, AGAIN, OWN = 25, 6000, 8000, 240000, 20000
  local nextAt = 0
  local found                                    -- {since, at, kind, who, key}: something is there
  local caller                                   -- {ped, since, what}
  local offenceAt, eventAt = -99999, -99999
  vh.on("offence", function() offenceAt = vh.ticks() end)
  vh.on("event_running", function(_, v) if type(v) == "table" and v.id ~= H.ID then eventAt = vh.ticks() end end)      -- an event of another mod is yours to solve
  local function story(p) return vh.has("story_person") and vh.story_person(p) == true end
  local function share(p) return (n("ENTITY::GET_ENTITY_HEALTH", p) or 0) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1) end
  local function letGo() local c = caller caller = nil if c then S.give(c.ped) end end
  local function whyNot(now)
    return not cfg.bystander or not cfg.incident or now < nextAt or now - offenceAt < OWN or now - eventAt < 8000 or H.busy() ~= nil or H.incident.onDuty() or H.incident.now() ~= nil
      or H.sos.busy() or H.fire.job() ~= nil or H.report.case() ~= nil or S.engaged() ~= nil
  end
  local function look(here)                      -- what is there: {kind, at, who}, or nil
    local t = H.sos.look(here)
    local who = {}
    for _, p in ipairs(t.who) do if not S.taken(p) then who[#who + 1] = p end end
    local wreck = t.wreck
    if wreck then                                -- your own dented car is nobody's business
      local me = S.me()
      if wreck == S.car(me) or wreck == n("PLAYER::GET_PLAYERS_LAST_VEHICLE") then wreck = nil end
    end
    if #who == 0 and not t.fire and not t.shots and not wreck then return end
    local first = who[1] or wreck
    local at = first and S.pos(first) or here
    return {kind = t.shots and "violence" or t.fire and "fire" or wreck and "crash" or "collapse", at = {x = at.x, y = at.y, z = at.z}, who = who, thing = first, fire = t.fire, danger = t.shots}
  end
  local function witness(f)                      -- the nearest who stands or walks there, is well, and sees it
    local best, bestD
    for _, p in ipairs(vh.nearby_people(65, 32)) do
      local d = S.far(S.pos(p), f.at)
      if d < EACH and d > 2 and (not bestD or d < bestD) and p ~= S.me() and S.alive(p) and n("PED::IS_PED_HUMAN", p) == true and n("PED::IS_PED_ON_FOOT", p) == true and share(p) > 0.8 and not story(p) and not S.taken(p)
        and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and n("PED::IS_PED_FLEEING", p) ~= true and n("PED::IS_PED_IN_COMBAT", p, S.me()) ~= true and n("PED::IS_PED_SHOOTING", p) ~= true
        and (not f.thing or n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", p, f.thing, true, false) == true) then best, bestD = p, d end
    end
    return best
  end
  function B.tick(now)
    if whyNot(now) then found = nil return letGo() end
    if caller then
      if not S.alive(caller.ped) or n("PED::IS_PED_FLEEING", caller.ped) == true then nextAt = now + 30000 found = nil return letGo() end
      if now - caller.since < TALK then return end
      local f = look(H.posOf(H.me()))
      letGo()
      found = nil
      if not f then nextAt = now + 30000 return end      -- it is over by itself: nobody has to come
      nextAt, B.calls = now + AGAIN, B.calls + 1
      local who = {}
      for _, p in ipairs(f.who) do who[#who + 1] = tostring(p) end
      local ok = H.incident.open({id = H.ID .. ":by" .. B.calls, from = H.ID, kind = f.kind, at = f.at, hurt = #who, who = who, fire = f.fire, danger = f.danger, mine = false})
      H.log("a passer-by called: " .. f.kind .. (ok and "" or ", and nobody can come"))
      if ok then vh.notify("Somebody has called for help") end
      if ok and f.danger then vh.emit("passer_call", {from = H.ID, x = f.at.x, y = f.at.y, z = f.at.z}) end      -- the police ask whose shots those were
      return
    end
    local f = look(H.posOf(H.me()))
    if not f then found = nil return end
    if not found or S.far(found.at, f.at) > 40 then f.since = now found = f return end
    f.since = found.since
    found = f
    if now - f.since < SEE then return end
    local p = witness(f)
    if p and S.borrow(p, "phone", TALK + 6000) then caller = {ped = p, since = now} end
  end
  vh.every(3000, function() if not vh.paused() then B.tick(vh.ticks()) end end)
  function B.stop() found = nil letGo() end
  function B.forget() found, caller, nextAt = nil, nil, vh.ticks() + 20000 end
  function B.text() return caller and "somebody is on the phone" or found and "something has happened" or "nothing" end
  return B
end

-- City services, the shared scene: police, fire service and medics at one place, in the order that keeps people alive. Danger first, then the
-- fire, then who cannot get out, then the hurt, and the road at the very end. Whoever comes too early waits beside their vehicle.
-- Any mod may open one (docs/lua-api.md):
--   "incident_open" {id, from, kind = "crash"/"fire"/"violence"/"collapse"/"rescue", at, hurt, trapped, fire, danger, mine, text, who, ours}
--                   trapped: how many of the hurt cannot get out; who: tostring() of the hurt ones; ours: the asking mod made them
--   "incident_state" {id, kind, at, state, why, danger, fire, hurt, trapped, text, police, fire_crew, medic}   at every change and every three seconds
--                   state: "open" (dangerous), "safe", "clear" (nobody needs help any more), "over", or "refused" (why)
--                   police, fire_crew, medic: "none", "called", "coming", "waiting", "here", "done" or "you"
--   "incident_done" {id, from, what = "danger"/"fire"/"trapped"/"hurt"/"road"/"cause", n, text}      somebody has done this. cause with n = 1: a crime
--   "incident_take" {id, from, role, on}         the player takes it as their call, or gives it back
--   "duty_role"     {from, role = "police"/"fire"/"medic", on}     the player is on shift in that role: the city sends nobody for it
-- One scene at a time; a second one within 45 m belongs to it. The vehicles are those of service.lua, fire.lua and of the part Hospital, never more
-- people than the game takes at one place. Nobody comes for a role: it ends without them, a little later, and nobody waits for ever.
-- Built and tested outside the game. The log says each step.

return function(vh, H)
  local n, S, cfg, crews = H.n, H.S, H.cfg, H.crews
  local function log(...) H.log("incident: " .. string.format(...)) end
  local KINDS = {crash = "An accident", fire = "A fire", violence = "A violent crime", collapse = "Somebody has collapsed", rescue = "Somebody is trapped"}
  local ROLES = {"police", "fire", "medic"}
  local FIELD = {police = "police", fire = "fire_crew", medic = "medic"}
  local COST, MOST = {police = 2, fire = 3, medic = 3}, 6      -- people of one unit; people at one scene
  local JOIN, LOST = 45, 260                     -- metres
  local TAKE, HELP, NEAR = 45000, 240000, 60     -- ms until the city sends its own when you are far; ms your own call has; metres
  local QUIET, HELD, LONG = 8000, 60000, 420000  -- ms without a shot until it is safe; ms after which it is safe all the same; ms for all of it
  local TREAT, WRITE, AGAIN = 14000, 9000, 20000 -- ms: the medics of service.lua; the officer's notes; a unit that was not free is asked again
  local roles = {}                               -- role -> when it was last said
  local it                                       -- the scene: {ids, kind, at, hurt, trapped, fire, danger, mine, units = {role -> {state, ...}}, people, ...}
  local I = {KINDS = KINDS}

  local function onDuty(role) return roles[role] ~= nil and vh.ticks() - roles[role] < 10000 end
  local function clean(p) return type(p) == "table" and tonumber(p.x) and tonumber(p.y) and {x = p.x + 0.0, y = p.y + 0.0, z = (tonumber(p.z) or 0) + 0.0} or nil end
  local function share(p) return (n("ENTITY::GET_ENTITY_HEALTH", p) or 0) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1) end
  local function story(p) return vh.has("story_person") and vh.story_person(p) == true end

  -- ---------------------------------------------------------------- what everybody hears
  local function state(i) return i.over and "over" or i.danger and "open" or (i.fire or i.trapped > 0 or i.hurt > 0) and "safe" or "clear" end
  local WORD = {called = "called", coming = "on the way", waiting = "waiting until it is safe", here = "at work", done = "done", you = "you"}
  local NAME = {police = "Police", fire = "Fire service", medic = "Medics"}
  local function lineText(i)                     -- one thing at a time: the one that matters now
    if i.danger then return i.units.police.state == "here" and "The police make it safe. Keep away" or "Keep away until the police are here" end
    if i.tows and H.tow.clearing(i.tows) then return "A tow truck clears the road" end
    for _, role in ipairs({"fire", "medic", "police"}) do
      local u = i.units[role].state
      if u ~= "none" and u ~= "done" then return NAME[role] .. ": " .. WORD[u] end
    end
    return state(i) == "clear" and "Everybody is looked after" or "Help is on the way"
  end
  local function tell(i, why)
    i.told, i.saidAt = nil, vh.ticks()
    for id in pairs(i.ids) do
      vh.emit("incident_state", {id = id, kind = i.kind, at = {x = i.at.x, y = i.at.y, z = i.at.z}, state = state(i), why = why, danger = i.danger, fire = i.fire, hurt = i.hurt, trapped = i.trapped, mine = i.mine,
        text = lineText(i), police = i.units.police.state, fire_crew = i.units.fire.state, medic = i.units.medic.state})
    end
  end
  local function soon(i)                         -- several changes at once are told once
    if not i.told then vh.after(100, function() if it == i and i.told then tell(i) end end) end
    i.told = true
  end
  I.soon = soon
  local function change(i, role, what)
    local u = i.units[role]
    if u.state == what then return end
    log("%s: %s", NAME[role], what)
    u.state, u.since = what, vh.ticks()
    soon(i)
  end

  -- ---------------------------------------------------------------- the units
  local function called(i, role, u) u.asked, u.tries = vh.ticks(), (u.tries or 0) + 1 change(i, role, "called") end
  local function noOne(i, role, why)
    local u = i.units[role]
    log("%s: nobody (%s)", NAME[role], tostring(why))
    u.job, u.retry = nil, vh.ticks() + AGAIN
    if u.tries >= 3 then u.never = true end
    change(i, role, "none")
  end
  local SEND = {}
  function SEND.police(i, u)
    called(i, "police", u)
    u.job = "incident:p" .. i.no .. ":" .. u.tries
    local mine = u.job
    H.service.send({id = mine, from = "City services", kind = "patrol", at = i.at, stay = 300}, function(what, why, ped)
      if it ~= i or u.job ~= mine then return end
      if what == "none" then return noOne(i, "police", why) end
      if what == "handed" then                   -- they stay and close the place off (part Crime scene): their work here is done
        u.job, i.road, i.crime = nil, false, false
        return change(i, "police", "done")
      end
      if what == "gone" then
        u.job = nil
        if u.here and not i.danger then i.road, i.crime = false, false end      -- they were here and have written it down
        return change(i, "police", "done")
      end
      if what == "coming" or what == "near" then return change(i, "police", "coming") end
      if u.state ~= "here" then u.here = vh.ticks() change(i, "police", "here") end
      u.ped = ped or u.ped
      if what == "working" and i.danger and u.ped then vh.after(1500, function() if it == i and i.danger and crews.alive(u.ped) then S.pose(u.ped, "police") end end) end
    end)
  end
  function SEND.fire(i, u)
    called(i, "fire", u)
    if not H.fire or not H.fire.incident then return noOne(i, "fire", "no fire service") end
    u.job = "incident:f" .. i.no
    local ok, why = H.fire.incident({id = u.job, at = i.at, fire = i.fire, trapped = i.trapped, safe = function() return it == i and not i.danger end}, function(what, text)
      if it ~= i or not u.job then return end
      if what == "none" then return noOne(i, "fire", text) end
      if what == "done" then u.job = nil change(i, "fire", "done") I.done("fire") return I.done("trapped") end
      change(i, "fire", what)
    end)
    if not ok then noOne(i, "fire", why) end
  end
  -- The hurt, the worst first: who was named, else whoever lies near and is badly off. ours: whom a mod made counts as one of the story's
  -- for the game. Until 2026-12-27 they were left out here, so the medics knelt before an empty place (pictures 156 and 159 of that day).
  local function patient(i)
    local best, bestH
    for _, p in ipairs(vh.nearby_people(120, 48)) do
      local key = tostring(p)
      if not i.treated[key] and crews.alive(p) and (i.ours and i.who[key] or not story(p)) and p ~= H.me() and crews.flat(crews.pos(p), i.at) < (i.who[key] and 80 or 30) then
        local h = share(p) - (i.who[key] and 1 or 0)
        if (i.who[key] or h < 0.5) and (not bestH or h < bestH) then best, bestH = p, h end
      end
    end
    return best
  end
  -- Who is hurt can be gone before the medics are there: driven off, taken away by the game. Then nobody kneels before an empty place.
  local function known(i)                        -- the named ones as the game gives them to us: only so it can be asked later whether they still exist
    local missing = false
    for key in pairs(i.who) do missing = missing or i.folk[key] == nil end
    if missing then for _, p in ipairs(vh.nearby_people(120, 48)) do if i.who[tostring(p)] then i.folk[tostring(p)] = p end end end
  end
  local function empty(i)                        -- all the hurt were named, and each is looked after or gone. One we never saw is not called gone
    local c = 0
    for key in pairs(i.who) do
      local p = i.folk[key]
      if not i.treated[key] and (not p or crews.there(p) and crews.flat(crews.pos(p), i.at) < 80) then return false end
      c = c + 1
    end
    return c > 0 and c >= math.max(i.most, i.hurt)
  end
  local function oneDone(i, ped)                 -- one of them is looked after
    local u = i.units.medic
    if ped then i.treated[tostring(ped)] = true end
    u.job, u.ped, u.retry = nil, nil, vh.ticks() + 1500
    i.hurt = math.max(0, i.hurt - 1)
    i.trapped = math.min(i.trapped, i.hurt)
    soon(i)
    change(i, "medic", i.hurt > 0 and "none" or "done")
    if i.hurt > 0 then u.tries = 0 end
  end
  local function ambulance(i, u, ped)            -- the one of service.lua: it looks after them where they are
    if i.danger then                             -- they are asked again, and it is no try of theirs: three of these were a minute, and then nobody ever came
      u.tries = math.max(0, u.tries - 1)
      return noOne(i, "medic", "not safe yet")
    end
    u.job = "incident:m" .. i.no .. ":" .. u.tries
    local mine = u.job
    u.goal = ped and crews.pos(ped) or nil
    H.service.send({id = mine, from = "City services", kind = "ambulance", at = ped and crews.pos(ped) or i.at}, function(what, why)
      if it ~= i or u.job ~= mine then return end
      if what == "none" then return noOne(i, "medic", why) end
      if what == "gone" then return oneDone(i, ped) end
      change(i, "medic", (what == "coming" or what == "near") and "coming" or "here")
      if what == "working" then
        vh.after(TREAT, function()
          if it ~= i or u.job ~= mine then return end
          if ped and crews.alive(ped) and share(ped) < 0.8 then n("ENTITY::SET_ENTITY_HEALTH", ped, math.floor((n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false) or 100) * 0.8), nil, false, false) end
          oneDone(i, ped)
          H.service.done(mine)
        end)
      end
    end)
  end
  local function left(i, u)                      -- our ambulance is on its way or there, and the one it came for is not where they were
    if not u.ped or not u.goal or not u.job or u.ask and u.job == u.ask or u.job == "asked" then return end
    if crews.there(u.ped) and crews.flat(crews.pos(u.ped), u.goal) < 15 then return end
    local job = u.job
    log("who was hurt is not there any more: the medics go home")
    oneDone(i, u.ped)
    H.service.done(job, "nobody is there any more")
  end
  function SEND.medic(i, u)
    local ped = patient(i)
    if not ped and empty(i) then
      log("nobody who was hurt is there any more: no medics")
      i.hurt, i.trapped = 0, 0
      soon(i)
      return change(i, "medic", "done")
    end
    called(i, "medic", u)
    u.ped = ped
    log("medics: %s", ped and string.format("for somebody %.0f m from the place, health %.0f %%", crews.flat(crews.pos(ped), i.at), share(ped) * 100) or "nobody who is hurt was found, they go to the place")
    if not ped then return ambulance(i, u) end
    local v = {who = "person", ped = tostring(ped), ours = i.ours, hurt = math.floor(100 - math.min(1, share(ped)) * 100), at = crews.pos(ped), incident = next(i.ids)}
    u.job = "asked"
    H.hospital(v, function(taken)
      if it ~= i or u.job ~= "asked" then return end
      if not taken then return ambulance(i, u, ped) end
      u.job = v.id
      if u.state == "called" then change(i, "medic", "coming") end
    end)
    u.ask = v.id
  end
  vh.on("hospital_state", function(_, v)
    local i, u = it, it and it.units.medic
    if not u or type(v) ~= "table" or v.id ~= u.ask or v.state == "none" then return end
    if v.state == "driving" or v.state == "arrived" or v.state == "treated" or v.state == "over" then
      local ped = u.ped
      u.ask = nil
      return oneDone(i, ped)
    end
    change(i, "medic", v.state == "waiting" and "waiting" or v.state == "coming" and "coming" or "here")
  end)
  local function callOff(i, role)
    local u = i.units[role]
    if role == "fire" then if u.job and H.fire and H.fire.incidentStop then H.fire.incidentStop(u.job) end
    elseif role == "medic" and u.ask and u.job == u.ask then vh.emit("hospital_stop", {id = u.ask})
    elseif u.job and u.job ~= "asked" then local job = u.job u.job = nil H.service.done(job, "the scene is over") end
    u.job, u.ask = nil, nil
  end

  -- It is not safe any more and our own ambulance is on its way or at work: they go, and are called again once it is safe. The one of Hospital
  -- hears it by itself and waits beside its vehicle (its scene.lua), the fire service asks its safe().
  local function pullBack(i)
    local u = i.units.medic
    if not u.job or u.job == "asked" or u.ask and u.job == u.ask then return end
    callOff(i, "medic")
    u.ped, u.tries, u.retry = nil, math.max(0, (u.tries or 1) - 1), 0
    change(i, "medic", "none")
  end

  -- ---------------------------------------------------------------- who is needed, and who has room
  local function needs(i, role)
    if role == "police" then return i.danger or i.crime or i.road end
    if role == "fire" then return i.fire or i.trapped > 0 end
    return i.hurt > 0
  end
  local OUT = {called = true, coming = true, waiting = true, here = true}
  local function people(i)
    local c = 0
    for _, role in ipairs(ROLES) do if OUT[i.units[role].state] then c = c + COST[role] end end
    return c
  end
  local function near() local p = H.me() return p and it and crews.flat(crews.pos(p), it.at) or 9999 end
  local function dispatch(i, now)
    for _, role in ipairs(ROLES) do
      local u = i.units[role]
      if u.state == "you" then
        local far, since = near() > NEAR, now - math.max(u.since, u.did or 0)
        if not onDuty(role) and not u.mine then change(i, role, "none")
        elseif not u.taken and far and since > TAKE or since > HELP then
          if u.taken then H.say("a unit comes to help you") end
          u.not_you = true
          change(i, role, "none")
        end
      end
      if needs(i, role) and (u.state == "none" or u.state == "done") and not u.never and now >= (u.retry or 0) then
        if onDuty(role) and not u.not_you then change(i, role, "you") u.did = nil
        elseif role == "police" and not i.danger and people(i) + COST.police > MOST then      -- the road can wait
        elseif role == "medic" and not i.danger and not i.fire and i.trapped > 0 and i.hurt == i.trapped and i.units.fire.state ~= "none" and people(i) + COST.medic > MOST then      -- nobody to look after yet
        elseif people(i) + COST[role] <= MOST then SEND[role](i, u) end
      end
    end
  end

  -- ---------------------------------------------------------------- what goes on there
  local function violent(at)                     -- somebody shoots or fights there, you as well
    local me = H.me()
    local far = me and crews.flat(crews.pos(me), at) or 9999
    -- the people the game names stand within 80 m of you: from more than 125 m away none of them can be within 45 m of the place, so nobody is asked
    if far >= 125 then return false end
    for _, p in ipairs(vh.nearby_people(80, 24)) do
      if crews.flat(crews.pos(p), at) < 45 and (n("PED::IS_PED_SHOOTING", p) == true or n("PED::IS_PED_IN_MELEE_COMBAT", p) == true) then return true end
    end
    return far < 45 and n("PED::IS_PED_SHOOTING", me) == true
  end
  local function burning(i) return (tonumber((n("FIRE::GET_NUMBER_OF_FIRES_IN_RANGE", {x = i.at.x, y = i.at.y, z = i.at.z}, 14.0))) or 0) > 0 end
  local function freed(i)                        -- out of the car: by themselves, or put beside it
    local list = {}
    for _, p in ipairs(vh.nearby_people(120, 48)) do
      if crews.alive(p) and i.who[tostring(p)] and crews.carOf(p) and crews.flat(crews.pos(p), i.at) < 40 then
        list[#list + 1] = p
        n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0)
      end
    end
    if #list > 0 then vh.after(5000, function() for _, p in ipairs(list) do if crews.alive(p) and crews.carOf(p) then n("PED::_WARP_PED_OUT_OF_VEHICLE", p) end end end) end
  end
  -- What somebody has done, one of our units or the player.
  function I.done(what, count, text)
    local i = it
    if not i then return end
    local now = vh.ticks()
    if what == "danger" and i.danger then i.danger, i.quiet = false, nil
    elseif what == "fire" and i.fire then i.fire = false
    elseif what == "trapped" and i.trapped > 0 then i.trapped = math.max(0, i.trapped - (tonumber(count) or i.trapped)) if i.trapped == 0 then freed(i) end
    elseif what == "hurt" and i.hurt > 0 then
      i.hurt = math.max(0, i.hurt - math.max(1, tonumber(count) or 1))
      i.trapped = math.min(i.trapped, i.hurt)
      if i.hurt == 0 and i.units.medic.state == "you" then change(i, "medic", "done") end
    elseif what == "road" and i.road then i.road = false
    elseif what == "cause" then
      i.cause = type(text) == "string" and text:sub(1, 120) or i.cause
      if (tonumber(count) or 0) > 0 and not i.crime and i.units.police.state ~= "done" then i.crime = true end
    else return end
    for _, role in ipairs(ROLES) do
      local u = i.units[role]
      if u.state == "you" then u.did = now if not needs(i, role) then change(i, role, "done") end end
    end
    log("%s: done%s. Danger %s, fire %s, trapped %d, hurt %d", what, text and " (" .. tostring(text) .. ")" or "", tostring(i.danger), tostring(i.fire), i.trapped, i.hurt)
    tell(i)
  end
  function I.finish(why, quiet)
    local i = it
    if not i then return end
    for _, role in ipairs(ROLES) do callOff(i, role) end
    i.over = true
    tell(i, why)
    it = nil
    vh.task_line("incident")
    log("%s: over after %.0f s, %s", i.kind, (vh.ticks() - i.start) / 1000, tostring(why))
    I.last = {kind = i.kind, why = why, at = vh.ticks()}
    if not quiet and why == "done" and (i.kind ~= "crash" or i.most > 1 or i.wasFire) then
      S.news(i.kind == "fire" and "Fire service and police at a fire in " .. i.area or i.kind == "violence" and "Police and medics at a crime scene in " .. i.area or "Several services at the scene in " .. i.area, {kind = i.kind == "violence" and "crime" or "city", area = i.area})
    end
    if i.ended then i.ended(why) end
  end
  -- Before the officers leave the road is cleared (tow.lua): one of them stops the traffic, asks for the truck over the radio, and they stay until it has
  -- gone. true: not yet. Never more than TOWS, and nothing of it when nothing is in the way.
  local TOWS = 240000
  local function clearing(i, now)
    if not H.tow or cfg.towing == false or cfg.roadclear == false then return false end
    if i.tows == nil then
      i.tows = H.tow.clear({id = "incident:t" .. i.no, from = "City services", at = i.at}) or false
      i.towAt = now
      if not i.tows then return false end
      local p = i.units.police
      if p.job then H.service.order({id = p.job, n = 1, key = "road", pose = "flagger"}) end      -- the road is secured first
      if near() < 80 then vh.notify("Police: control, the road is blocked here. We need a tow truck") end
    end
    return i.tows ~= false and H.tow.clearing(i.tows) and now - i.towAt < TOWS
  end
  local function look()                          -- once a second
    local i, now = it, vh.ticks()
    if not i or vh.has("paused") and vh.paused() then return end
    local me = H.me()
    if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return I.finish("you are down", true) end
    if H.mission() then return I.finish("a mission runs", true) end
    if near() > LOST then return I.finish("you are far away", true) end
    if now - i.start > LONG and not (i.tows and H.tow.clearing(i.tows) and now - i.towAt < TOWS) then return I.finish("it took too long", true) end
    if i.check then                              -- the first of them is there: from now on what they see counts, not what was said
      for _, role in ipairs(ROLES) do
        local u = i.units[role]
        if i.check and (u.state == "here" or u.state == "waiting" or u.state == "you" and near() < 30) then
          local check = i.check
          i.check = nil
          check(i)
          if it ~= i then return end
        end
      end
    end
    if i.danger then
      if violent(i.at) then i.quiet = nil else i.quiet = i.quiet or now end
      local p = i.units.police
      local here = p.state == "here" and now - (p.here or now) or p.state == "you" and near() < NEAR and now - (p.arrived or now) or nil
      if p.state == "you" and near() < NEAR then p.arrived = p.arrived or now end
      if here and (i.quiet and now - i.quiet > QUIET and here > QUIET or here > HELD) or p.never and i.quiet and now - i.quiet > QUIET * 3 then I.done("danger", nil, here and "it is quiet" or "quiet, and no police came") end
    elseif violent(i.at) then                    -- it begins again, or the caller did not say it
      i.danger, i.quiet = true, nil
      soon(i)
      i.surprise = (i.surprise or 0) + 1
      if i.units.police.state == "done" or i.units.police.never then i.units.police.never, i.units.police.retry, i.units.police.tries = nil, 0, 0 change(i, "police", "none") end
      log("shots or a fight at the scene: not safe any more")
      pullBack(i)
      if i.surprised then i.surprised() end
    end
    -- Fire and trapped people without a fire service: it burns out, and somebody gets them out.
    local f = i.units.fire
    if i.fire and not OUT[f.state] and f.state ~= "you" and (f.never or not cfg.incident) then
      if burning(i) then i.out = nil else i.out = i.out or now if now - i.out > 5000 then I.done("fire", nil, "it went out") end end
    end
    if i.trapped > 0 and not i.fire and not i.danger and f.never then
      i.pull = i.pull or now
      if now - i.pull > 25000 then I.done("trapped", nil, "others got them out") end
    end
    local m = i.units.medic
    if i.hurt > 0 and not i.danger and m.never then      -- nobody comes for them: a passer-by takes them along
      i.left = i.left or now
      if now - i.left > 20000 then I.done("hurt", i.hurt, "somebody took them to a doctor") end
    end
    known(i)
    left(i, m)
    dispatch(i, now)
    if state(i) == "clear" then
      i.clear = i.clear or now
      local p = i.units.police
      if p.state == "here" and now - math.max(p.here or now, i.clear) > WRITE and clearing(i, now) then i.clear = now
      elseif p.state == "here" and now - math.max(p.here or now, i.clear) > WRITE then i.road, i.crime = false, false callOff(i, "police") change(i, "police", "done")
      elseif p.state == "you" and now - i.clear > 60000 then i.road, i.crime = false, false change(i, "police", "done") end
      if p.never then i.road, i.crime = false, false end
      if not (i.road or i.crime) or now - i.clear > 90000 then return I.finish("done") end
    else i.clear = nil end
    if i.told or now - (i.saidAt or 0) > 3000 then tell(i) end
    -- The line at the top: for whoever is part of it or stands there. Who works there has a line of their own.
    local works = false
    for _, role in ipairs(ROLES) do works = works or i.units[role].state == "you" end
    if not works and (i.mine and near() < 120 or near() < 45) then vh.task_line("incident", {left = KINDS[i.kind], mid = lineText(i), warn = i.danger or nil}) else vh.task_line("incident") end
  end
  vh.every(1000, look)

  -- ---------------------------------------------------------------- opening one
  local count = 0
  local function refuse(v, why)
    log("%s from %s refused: %s", tostring(v.kind), tostring(v.from), why)
    vh.emit("incident_state", {id = v.id, kind = v.kind, at = clean(v.at), state = "refused", why = why, danger = false, fire = false, hurt = 0, trapped = 0, police = "none", fire_crew = "none", medic = "none"})
    return nil, why
  end
  local function whole(v, most) return math.max(0, math.min(most, math.floor(tonumber(v) or 0))) end
  -- V: the event. O, for City services itself: check(scene) once the first of them is there, surprised() when it turns dangerous, ended(why).
  function I.open(v, o)
    if type(v) ~= "table" or type(v.id) ~= "string" and type(v.id) ~= "number" then return end
    local at, me = clean(v.at), H.me()
    if not cfg.incident then return refuse(v, "it is switched off") end
    if not KINDS[v.kind] or not at then return refuse(v, "nobody knows what that is") end
    if not me or H.mission() then return refuse(v, "a mission runs") end
    if crews.flat(crews.pos(me), at) > LOST - 40 then return refuse(v, "that is too far away") end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 and not onDuty("police") then return refuse(v, "the police are after you") end
    local who = {}
    for _, key in ipairs(type(v.who) == "table" and v.who or {}) do who[tostring(key)] = true end
    if it then
      if crews.flat(it.at, at) > JOIN then return refuse(v, "everybody is at another scene") end
      it.ids[v.id] = tostring(v.from)            -- the same scene, told by somebody else: the worse of both
      it.hurt, it.trapped = math.max(it.hurt, whole(v.hurt, 6)), math.max(it.trapped, whole(v.trapped, 4))
      it.fire, it.danger, it.mine, it.wasFire = it.fire or v.fire == true, it.danger or v.danger ~= nil and v.danger ~= false, it.mine or v.mine == true, it.wasFire or v.fire == true
      for key in pairs(who) do it.who[key] = true end
      if o then                                  -- an emergency call for a scene that is there already: it has to hear of the end too, or no second call is ever possible
        local ended, surprised = it.ended, it.surprised
        it.ended = function(why) if ended then ended(why) end if o.ended then o.ended(why) end end
        it.surprised = function() if surprised then surprised() end if o.surprised then o.surprised() end end
      end
      log("%s from %s belongs to it", v.kind, tostring(v.from))
      tell(it)
      return it
    end
    count = count + 1
    local hurt = whole(v.hurt, 6)
    it = {no = count, ids = {[v.id] = tostring(v.from)}, kind = v.kind, at = at, hurt = hurt, trapped = math.min(whole(v.trapped, 4), math.max(hurt, whole(v.trapped, 4))), fire = v.fire == true, wasFire = v.fire == true,
      danger = v.danger ~= nil and v.danger ~= false, mine = v.mine == true, text = v.text, who = who, ours = v.ours == true, treated = {}, folk = {}, start = vh.ticks(), area = S.area(at),
      road = v.kind == "crash" or v.kind == "violence", units = {police = {state = "none", since = vh.ticks()}, fire = {state = "none", since = vh.ticks()}, medic = {state = "none", since = vh.ticks()}},
      surprised = o and o.surprised, ended = o and o.ended, check = o and o.check}
    it.hurt = math.max(it.hurt, it.trapped)
    it.most = it.hurt
    log("%s from %s at %.0f, %.0f: hurt %d, trapped %d, fire %s, danger %s", v.kind, tostring(v.from), at.x, at.y, it.hurt, it.trapped, tostring(it.fire), tostring(it.danger))
    tell(it)
    local mine = it
    vh.after(300, function() if it == mine then look() end end)      -- the first units leave at once
    return it
  end
  vh.on("incident_open", function(_, v) if type(v) == "table" and v.from ~= H.ID then I.open(v) end end)
  vh.on("incident_done", function(_, v) if type(v) == "table" and it and it.ids[v.id] then I.done(v.what, v.n, v.text) end end)
  vh.on("incident_take", function(_, v)
    if type(v) ~= "table" or not it or not it.ids[v.id] or not FIELD[v.role] then return end
    local u = it.units[v.role]
    if v.on == false then
      if u.state == "you" then u.not_you, u.mine = true, nil change(it, v.role, "none") end
      return
    end
    u.taken, u.mine, u.not_you = true, true, nil
    if u.state ~= "you" and not OUT[u.state] and needs(it, v.role) then change(it, v.role, "you") end
    u.did = vh.ticks()
  end)
  vh.on("incident_over", function(_, v) if type(v) == "table" and it and it.ids[v.id] then I.finish("called off", true) end end)
  vh.on("duty_role", function(_, v) if type(v) == "table" and FIELD[v.role] then roles[v.role] = v.on ~= false and vh.ticks() or nil end end)

  function I.now() return it end
  -- For the tow service: first police, fire service and medics, then the tow truck. Is one of them still busy there, or on the way?
  function I.holds(at)
    local i = it
    if not i or i.over or crews.flat(i.at, at) > 60 then return false end
    if state(i) ~= "clear" then return true end
    for _, role in ipairs(ROLES) do local s = i.units[role].state if s == "called" or s == "coming" or s == "waiting" or s == "here" then return true end end
    return false
  end
  function I.line() return it and lineText(it) or "" end
  function I.onDuty(role) if role then return onDuty(role) end return onDuty("police") or onDuty("fire") or onDuty("medic") end
  function I.text()
    if not it then return I.last and KINDS[I.last.kind] .. ", over" or "nothing" end
    return KINDS[it.kind] .. ": " .. lineText(it)
  end
  function I.stop(why) if it then I.finish(why or "called off", true) end roles = {} end
  return I
end

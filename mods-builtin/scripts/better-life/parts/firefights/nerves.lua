-- Firefights, the other half: opponents who lose their nerve, and what you do with them after the fight. Part of parts/firefights
-- (main.lua loads it with stage.lua). VINCO (PolyForm Noncommercial 1.0.0), own work.
-- Only people who fight you already, never story people, nothing in a mission. Four kinds, told by the name of the model (police.lua):
--   gang, guard, passer-by   the wounded may run (TASK::TASK_FLEE_PED), the last of several may give up (vh.hands_up), one may call
--                            for help: for five seconds you can stop the call, else the shooting is known (event "deed")
--   police                   they never do any of it
-- Each decides once. A call that shows nothing three times is not made again until the next start.
--   after the fight          who gave up or lies wounded: bandage them, ask them out, or let them go. Whoever you leave behind
--                            wounded is remembered. Injuries offers its own bandage to people like that: "aid_taken" keeps it away
-- Seen in the game: raised hands and running people in other mods, nothing of this one yet.

return function(vh, H, S, isPolice)
  local N = {}
  local function n(name, ...) return vh.native(name, ...) end
  local cfg = H.cfg
  local KINDS = {                                 -- run: under this share of the health, with this chance; last, help: chances in %
    gang = {name = "gang", under = 0.3, run = 50, last = 35, help = 30, aim = 1.0},
    guard = {name = "guard", under = 0.4, run = 60, last = 60, help = 60, aim = 1.1},
    police = {name = "police", under = 0, run = 0, last = 0, help = 0, aim = 1.2},
    passer = {name = "passer-by", under = 0.7, run = 90, last = 80, help = 40, aim = 0.6},
  }
  N.KINDS = KINDS
  function N.kind(ped)
    local name = string.lower(vh.model_name(vh.model_key(ped) or 0) or "")
    if isPolice and isPolice(ped) or name:find("coastguard") or name:find("ranger") then return "police" end
    if name:find("^g_") then return "gang" end
    if name:find("security") or name:find("guard") or name:find("bouncer") then return "guard" end
    return "passer"
  end
  local fight                                     -- {peak, helped, caller, gaveUp, ran}
  local known = {}                                -- key -> {ped, kind, state = "fights"/"runs"/"gave up"/"calls", hurt, at}
  local failed = {runs = 0, hands = 0}
  local count = {runs = 0, up = 0, calls = 0}
  N.count = count
  local function share(p)
    local max, hp = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 0, n("ENTITY::GET_ENTITY_HEALTH", p) or 0
    return max > 0 and hp / max or 1
  end
  local function chance(c) return c > 0 and math.random(100) <= c end
  local function mission() return vh.has("mission") and vh.mission() == true end

  local function run(q)
    q.state = "runs"
    count.runs = count.runs + 1
    fight.ran = (fight.ran or 0) + 1
    n("TASK::TASK_FLEE_PED", q.ped, S.me(), 0, 0)  -- the menu keeps them running
    vh.log("firefights: a wounded " .. KINDS[q.kind].name .. " runs")
    vh.after(3000, function()
      if S.alive(q.ped) and S.me() and n("PED::IS_PED_IN_COMBAT", q.ped, S.me()) then
        failed.runs = failed.runs + 1
        q.state = "fights"
        vh.log("firefights: ... and fights on, " .. failed.runs .. " of 3")
      else failed.runs = 0 end
    end)
  end
  local function giveUp(q)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, true)
    local ok = vh.hands_up(q.ped, 20000)
    vh.log("firefights: the last " .. KINDS[q.kind].name .. " gives up: " .. tostring(ok))
    if not ok then
      failed.hands = failed.hands + 1
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
      return
    end
    q.state, q.upAt = "gave up", vh.ticks()
    count.up = count.up + 1
    vh.notify("Firefights: the last one gives up")
  end
  local function call(q)
    fight.helped, q.state = true, "calls"
    count.calls = count.calls + 1
    vh.notify("Firefights: somebody calls for help. Five seconds to stop it")
    if S.canPose("phone") then S.pose(q.ped, "phone") end
    local before = share(q.ped)
    vh.after(5000, function()
      if q.state ~= "calls" then return end
      q.state = "fights"
      if not S.alive(q.ped) or share(q.ped) < before - 0.05 then return vh.log("firefights: the call was stopped") end
      S.still(q.ped)
      local me = S.me()
      if me then n("TASK::TASK_COMBAT_PED", q.ped, me, 0, 2, 0, 0) end
      S.deed("shooting", {points = -3, seen = "witness", who = KINDS[q.kind].name})
      S.news("Shots reported in " .. S.area(), {kind = "crime"})
      vh.log("firefights: the call went through")
    end)
  end

  -- once every look at the fight; foes: everybody who fights you now {ped, key}
  function N.look(foes, now)
    if not cfg.nerves or mission() then return end
    if #foes == 0 then return end
    if not fight or now - fight.at > 15000 then fight = {peak = 0, since = now} end
    fight.at, fight.peak = now, math.max(fight.peak, #foes)
    for _, f in ipairs(foes) do
      local q = known[f.key]
      if not q then
        q = {ped = f.ped, kind = N.kind(f.ped), state = "fights", story = vh.has("story_person") and vh.story_person(f.ped) and true or nil}
        known[f.key] = q
        if not q.story and f.acc and KINDS[q.kind].aim ~= 1.0 then      -- a passer-by aims worse than an officer
          n("PED::SET_PED_ACCURACY", f.ped, math.max(1, math.min(100, math.floor(f.acc * KINDS[q.kind].aim + 0.5))))
        end
      end
      q.at = now
      local k = KINDS[q.kind]
      if not q.story and q.state == "fights" then
        local s = share(f.ped)
        q.hurt = s < 0.5
        if s < k.under and not q.ranOnce and failed.runs < 3 then
          q.ranOnce = true
          if chance(k.run) then run(q) end
        elseif #foes == 1 and fight.peak >= 2 and not q.upOnce and failed.hands < 3 then
          q.upOnce = true
          if chance(k.last) then giveUp(q) end
        elseif not fight.helped and not q.helpOnce and now - fight.since > 6000 and #foes >= 2 then
          q.helpOnce = true
          if chance(k.help) then call(q) end
        end
      end
    end
  end

  -- ---------------------------------------------------------------- after the fight
  local offer                                     -- {id, key}
  local function close() if offer then vh.note_close(offer.id); offer = nil end end
  local function let(q, how)
    if S.alive(q.ped) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
      local me = S.me()
      if me and how == "run" then n("TASK::TASK_FLEE_PED", q.ped, me, 0, 0)
      else n("TASK::CLEAR_PED_TASKS", q.ped, true, false); n("TASK::TASK_WANDER_STANDARD", q.ped, 10.0, 0) end
    end
    q.state = "over"
  end
  local function heal(q)
    local max, hp = n("ENTITY::GET_ENTITY_MAX_HEALTH", q.ped, false) or 0, n("ENTITY::GET_ENTITY_HEALTH", q.ped) or 0
    if max > 0 and hp < max * 0.8 then n("ENTITY::SET_ENTITY_HEALTH", q.ped, math.floor(max * 0.8), nil, false, false) end
  end
  local SAYS = {gang = "All right, all right. You win.", guard = "I only work here. Please.", passer = "I do not want any trouble!", police = "..."}
  local function talk(key)
    local q = known[key]
    if not q or not S.alive(q.ped) then return end
    vh.talk{ped = q.ped, name = q.kind == "gang" and "Gang member" or q.kind == "guard" and "Guard" or "Stranger", text = SAYS[q.kind], seconds = 20,
      options = {{id = "help", text = "Bandage them", why = not q.hurt and "Not wounded" or nil}, {id = "ask", text = "Who sent you?"}, {id = "go", text = "Get lost"}},
      on_answer = function(id)
        if not S.alive(q.ped) or q.state == "over" then return end
        local who = tostring(q.ped)
        if id == "help" then
          heal(q)
          S.deed("rescue", {points = 3, seen = "witness", who = who})
          vh.emit("known_add", {from = "firefights", who = who, name = "Somebody you spared", model = S.keep(q.ped), note = "you bandaged them after a fight"})
          vh.notify("Firefights: you bandaged them. That gets around")
        elseif id == "ask" then
          local roll = math.random(100)
          if roll <= 40 then
            local sum = S.wage(20 + math.random(6) * 20)
            if vh.cash_add(sum) then
              vh.emit("income", {from = "firefights", what = "a hiding place", sum = sum, kind = "dirty"})
              vh.notify("Firefights: they tell you where their money is: $" .. sum)
            end
          elseif roll <= 75 then vh.notify("Firefights: \"Nobody. It was a mistake, all right?\"")
          else vh.notify("Firefights: they say nothing") end
        elseif id ~= "go" then return end          -- nothing chosen: they stand there until their time is up
        q.spoken = true
        let(q, id == "help" and "walk" or "run")
      end}
  end
  function N.after(now)                            -- once a second
    if mission() then return close() end
    local me = S.me()
    if not me then return close() end
    local here, best, bestD, bestKey = S.pos(me), nil, 4, nil
    local calm = not fight or now - fight.at > 4000
    for key, q in pairs(known) do
      if not S.there(q.ped) or now - (q.at or now) > 180000 then known[key] = nil
      elseif q.state == "gave up" and now - q.upAt > 45000 then let(q, "run")
      elseif not q.story and q.state ~= "over" and q.state ~= "runs" and S.alive(q.ped) and (q.state == "gave up" or calm and q.hurt and q.state == "fights") then
        local d = S.far(S.pos(q.ped), here)
        if q.state == "gave up" and now >= (q.again or 0) then q.again = now + 15000; if now - q.upAt > 15000 then vh.hands_up(q.ped, 20000) end end
        if not q.claimed then q.claimed = true; vh.emit("aid_taken", {who = tostring(q.ped), from = "firefights"}) end
        if d < bestD then best, bestD, bestKey = q, d, key end
        if d > 60 and q.hurt then                 -- you left them lying there
          q.state = "over"
          S.deed("left wounded", {points = -2, seen = "witness", who = KINDS[q.kind].name})
          if q.kind == "gang" then vh.emit("known_add", {from = "firefights", who = tostring(q.ped), name = "A gang member", model = S.keep(q.ped), note = "you left them wounded"}) end
        end
      end
    end
    if offer and offer.key ~= bestKey then close() end
    if best and not offer and cfg.nerves and vh.has("prompt") and S.free() then
      local id = vh.prompt{text = best.state == "gave up" and "Talk to them" or "Look after them", entity = best.ped, radius = 3, on_use = function() close(); talk(bestKey) end}
      if id then offer = {id = id, key = bestKey} end
    end
  end
  vh.every(1000, function() if cfg.nerves and next(known) then N.after(vh.ticks()) end end)
  function N.stop()                                -- switched off: nobody stays with raised hands
    close()
    for _, q in pairs(known) do if q.state == "gave up" or q.state == "calls" then let(q, "walk") end end
    known, fight = {}, nil
  end
  vh.on("player_spawned", function() close(); known, fight = {}, nil end)
  vh.on_stop(N.stop)
  function N.word() return string.format("%d ran, %d gave up, %d called for help", count.runs, count.up, count.calls) end
  return N
end

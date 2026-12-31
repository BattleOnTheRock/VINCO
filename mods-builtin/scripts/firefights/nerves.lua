-- Firefights, the other half: opponents who lose their nerve, and what you do with them after the fight. Part of the mod firefights
-- (main.lua loads it with stage.lua). VINCO (PolyForm Noncommercial 1.0.0), own work.
-- Only people who fight you already, never story people, nothing in a mission. Four kinds, told by the name of the model (police.lua):
--   gang, guard, passer-by   the wounded may run (TASK::TASK_FLEE_PED), the last of several may give up (vh.hands_up), one may call
--                            for help: for five seconds you can stop the call, else the shooting is known (event "deed")
--   police                   they never do any of it
-- Each decides once. A call that shows nothing three times is not made again until the next start.
--   after the fight          who gave up or lies wounded: bandage them, ask them out, or let them go. Whoever you leave behind
--                            wounded is remembered. Injuries offers its own bandage to people like that: "aid_taken" keeps it away
-- Since 0.5.0 four files build on the people known here, each with its own switch: mind.lua (a nerve for each, several together), wounds.lua,
-- after.lua (police, ambulance, what is known of the fight) and street.lua (who stands around). Each may be missing.
-- Seen in the game: raised hands and running people in other mods, nothing of this one yet.

return function(vh, H, S, isPolice)
  local N = {}
  local function n(name, ...) return vh.native(name, ...) end
  local cfg = H.cfg
  H.S, H.N, H.isPolice = S, N, isPolice
  local PIECES = {"mind", "wounds", "after", "street"}
  local function each(what, ...) for _, k in ipairs(PIECES) do if H[k] and H[k][what] then H[k][what](...) end end end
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
  -- key -> {ped, kind, state, hurt, at}. state: "fights", "runs", "gave up", "calls", "over"; of mind.lua "back" (a few steps away), "hides",
  -- "round" (goes round you), "helps"; of wounds.lua "sits"; of after.lua "held" (for the police), "care" (an ambulance comes)
  local known = {}
  local AWAY = {back = true, hides = true, round = true, helps = true}      -- not in the game's fight just now, and will be again
  local STILL = {["gave up"] = true, sits = true, held = true, care = true}      -- they are out of it, and stay where they are
  H.AWAY, H.STILL = AWAY, STILL
  local failed = {runs = 0, hands = 0}
  local count = {runs = 0, up = 0, calls = 0}
  N.count = count
  local function share(p)
    local max, hp = n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 0, n("ENTITY::GET_ENTITY_HEALTH", p) or 0
    return max > 0 and hp / max or 1
  end
  local function chance(c) return c > 0 and math.random(100) <= c end
  local function mission() return vh.has("mission") and vh.mission() == true end

  function N.known() return known end
  function N.fight() return fight end
  function N.share(p) return share(p) end
  function N.may(what) return failed[what] < 3 end      -- "runs", "hands": did it show anything the last three times?
  function N.hidden()                             -- how many are away for a moment
    local c = 0
    for _, q in pairs(known) do if AWAY[q.state] and S.alive(q.ped) then c = c + 1 end end
    return c
  end
  function N.service(ped)                         -- medics and the fire service
    local name = string.lower(vh.model_name(vh.model_key(ped) or 0) or "")
    return name:find("_emt") ~= nil or name:find("medicalstaff") ~= nil or name:find("firefighter") ~= nil
  end
  -- Somebody of the street who belongs to nobody: no officer, medic, story person, companion, and nobody another mod has just now.
  function N.free(p)
    local me = S.me()
    return me ~= nil and p ~= me and not known[tostring(p)] and S.alive(p) and n("PED::IS_PED_HUMAN", p) == true and not S.car(p) and not S.taken(p)
      and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) ~= true and N.kind(p) ~= "police" and not N.service(p) and not (vh.has("story_person") and vh.story_person(p))
  end
  function N.fightOn(q)                           -- back into it
    local me = S.me()
    q.state = "fights"
    if me and S.alive(q.ped) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
      n("TASK::TASK_COMBAT_PED", q.ped, me, 0, 2, 0, 0)      -- 2: fight, whatever they carry
    end
  end
  local function run(q, why)
    q.state = "runs"
    each("ran", q)
    count.runs = count.runs + 1
    fight.ran = (fight.ran or 0) + 1
    n("TASK::TASK_FLEE_PED", q.ped, S.me(), 0, 0)  -- the menu keeps them running
    vh.log("firefights: " .. (why and "a " .. KINDS[q.kind].name .. " runs, " .. why or "a wounded " .. KINDS[q.kind].name .. " runs"))
    vh.after(3000, function()
      if q.state ~= "runs" then return end
      if S.alive(q.ped) and S.me() and n("PED::IS_PED_IN_COMBAT", q.ped, S.me()) then
        failed.runs = failed.runs + 1
        q.state = "fights"
        each("stayed", q)
        vh.log("firefights: ... and fights on, " .. failed.runs .. " of 3")
      else failed.runs = 0 end
    end)
  end
  local function giveUp(q, why)                    -- why: their nerve (mind.lua); without it the last one of several
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, true)
    if why then n("WEAPON::SET_CURRENT_PED_WEAPON", q.ped, 0x5595784F, true, 0, false, false, 0) end      -- empty hands
    local ok = vh.hands_up(q.ped, 20000)
    vh.log("firefights: " .. (why and "a " .. KINDS[q.kind].name .. " gives up, " .. why or "the last " .. KINDS[q.kind].name .. " gives up") .. ": " .. tostring(ok))
    if not ok then
      failed.hands = failed.hands + 1
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
      return false
    end
    q.state, q.upAt = "gave up", vh.ticks()
    count.up = count.up + 1
    if q.ours then S.claim(q.ped) end             -- nobody else takes them now
    each("up", q)
    if not why then vh.notify("Firefights: the last one gives up") elseif not fight or not fight.said then vh.notify("Firefights: one of them gives up") end
    if fight then fight.said = true end
    return true
  end
  N.run, N.giveUp = run, giveUp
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
    if not H.any() then return end
    if mission() then if next(known) then N.stop() end return end
    if #foes == 0 then return end
    if not fight or now - fight.at > 15000 then fight = {peak = 0, since = now} end
    fight.at, fight.peak = now, math.max(fight.peak, #foes)
    for _, f in ipairs(foes) do
      local q = known[f.key]
      if not q then
        q = {ped = f.ped, kind = N.kind(f.ped), state = "fights", story = vh.has("story_person") and vh.story_person(f.ped) and true or nil}
        known[f.key] = q
        if H.fresh() then                         -- the new pieces leave alone whom another mod made or holds: their fight is that mod's own
          q.ours = not q.story and q.kind ~= "police" and n("PED::IS_PED_HUMAN", f.ped) == true and not N.service(f.ped) and not S.taken(f.ped) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", f.ped) ~= true
          if q.ours then each("new", q, now) end
        end
        if cfg.nerves and not q.story and f.acc and KINDS[q.kind].aim ~= 1.0 then      -- a passer-by aims worse than an officer
          n("PED::SET_PED_ACCURACY", f.ped, math.max(1, math.min(100, math.floor(f.acc * KINDS[q.kind].aim + 0.5))))
        end
      end
      q.at = now
      local k = KINDS[q.kind]
      if not q.story and q.state == "fights" then
        local s = share(f.ped)
        q.hurt = s < 0.5
        if not cfg.nerves then
        elseif s < k.under and not q.ranOnce and failed.runs < 3 then
          q.ranOnce = true
          if chance(k.run) then run(q) end
        elseif #foes == 1 and fight.peak >= 2 and not q.upOnce and failed.hands < 3 and N.hidden() == 0 then
          q.upOnce = true
          if chance(k.last) then giveUp(q) end
        elseif not fight.helped and not q.helpOnce and now - fight.since > 6000 and #foes >= 2 then
          q.helpOnce = true
          if chance(k.help) then call(q) end
        end
      end
    end
    if H.fresh() then
      local loud = now - H.shot() < 2000
      for i = 1, math.min(4, #foes) do loud = loud or n("PED::IS_PED_SHOOTING", foes[i].ped) == true end
      if loud then fight.loud, fight.shots = now, true end
      each("look", foes, now, fight)
    end
  end
  vh.every(500, function()                        -- twice a second for all of them together
    if not H.on() or not H.fresh() or vh.paused() then return end
    if mission() then if next(known) then N.stop() end return end
    each("tick", vh.ticks())
  end)
  function N.steady() if H.wounds then for _, q in pairs(known) do H.wounds.aimBack(q) end end end      -- main.lua, before it gives the aim back
  function N.ended(now, began) each("ended", now, began, fight) end      -- main.lua: eight seconds without anybody

  -- ---------------------------------------------------------------- after the fight
  local offer                                     -- {id, key}
  local function close() if offer then vh.note_close(offer.id); offer = nil end end
  local function let(q, how)
    each("let", q, how)
    if q.ours then S.claim(q.ped, false) end
    if S.alive(q.ped) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
      local me = S.me()
      if me and how == "run" then n("TASK::TASK_FLEE_PED", q.ped, me, 0, 0)
      else n("TASK::CLEAR_PED_TASKS", q.ped, true, false); n("TASK::TASK_WANDER_STANDARD", q.ped, 10.0, 0) end
    end
    q.state = "over"
  end
  N.let = let
  local function heal(q)
    local max, hp = n("ENTITY::GET_ENTITY_MAX_HEALTH", q.ped, false) or 0, n("ENTITY::GET_ENTITY_HEALTH", q.ped) or 0
    if max > 0 and hp < max * 0.8 then n("ENTITY::SET_ENTITY_HEALTH", q.ped, math.floor(max * 0.8), nil, false, false) end
  end
  local SAYS = {gang = "All right, all right. You win.", guard = "I only work here. Please.", passer = "I do not want any trouble!", police = "..."}
  local function talk(key)
    local q = known[key]
    if not q or not S.alive(q.ped) then return end
    local options = {{id = "help", text = "Bandage them", why = not q.hurt and "Not wounded" or nil}, {id = "ask", text = "Who sent you?"}, {id = "go", text = "Get lost"}}
    if H.after and q.ours then H.after.options(q, options) end
    vh.talk{ped = q.ped, name = q.kind == "gang" and "Gang member" or q.kind == "guard" and "Guard" or "Stranger", text = SAYS[q.kind], seconds = 20,
      options = options,
      on_answer = function(id)
        if not S.alive(q.ped) or q.state == "over" then return end
        if H.after and q.ours and H.after.answer(q, id) then return end
        local who = tostring(q.ped)
        if id == "help" then
          heal(q)
          each("healed", q)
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
      elseif q.state == "sits" and now - q.upAt > 90000 then let(q, "walk")
      elseif not q.story and q.state ~= "over" and q.state ~= "runs" and S.alive(q.ped) and (q.state == "gave up" or q.state == "sits" or calm and q.hurt and q.state == "fights") then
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
    if best and not offer and H.any() and vh.has("prompt") and S.free() then
      local id = vh.prompt{text = best.state == "gave up" and "Talk to them" or "Look after them", entity = best.ped, radius = 3, on_use = function() close(); talk(bestKey) end}
      if id then offer = {id = id, key = bestKey} end
    end
  end
  vh.every(1000, function() if H.any() and next(known) then N.after(vh.ticks()) end end)
  function N.stop()                                -- switched off: nobody stays with raised hands
    close()
    each("stop")
    for _, q in pairs(known) do
      if q.taken then                             -- in the hands of the medics already
      elseif q.state == "calls" or STILL[q.state] or q.state == "hides" then let(q, "walk") elseif AWAY[q.state] then N.fightOn(q) end
      q.state = "over"                            -- whatever was to come for them later sees that
    end
    known, fight = {}, nil
  end
  function N.off(piece)                           -- one switch of the page went off: its people are let go, the rest goes on
    if not H.any() then return N.stop() end
    for _, q in pairs(known) do
      if H.mind and (piece == "nerve" or piece == "together") then H.mind.loosen(q) end
      if piece == "nerves" and q.state == "calls" then let(q, "walk")
      elseif piece == "nerve" and (q.state == "back" or q.state == "hides") or piece == "together" and (q.state == "round" or q.state == "helps") then N.fightOn(q)
      elseif piece == "wounds" then
        if H.wounds then H.wounds.loosen(q) end
        if q.state == "sits" then let(q, "walk") end
      elseif piece == "hold" and (q.state == "held" or q.state == "care") and not q.taken then let(q, "walk") end
    end
    if (piece == "street" or piece == "quiet") and H.street then H.street.stop() end
    if piece == "after" and H.after then H.after.stop() end
  end
  vh.on("player_spawned", function()
    close()
    each("forget")
    for _, q in pairs(known) do q.state = "over" end
    known, fight = {}, nil
  end)
  vh.on("player_died", function()                 -- they are still there: nobody stays with raised hands for somebody who lies dead
    if H.after and H.after.lost then H.after.lost() end      -- first the summary of the fight you lost, while everybody is still known
    N.stop()
  end)
  vh.on_stop(N.stop)
  function N.word() return string.format("%d ran, %d gave up, %d called for help", count.runs, count.up, count.calls) end
  return N
end

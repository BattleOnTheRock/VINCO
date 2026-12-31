-- Police duty, the shared scene (in testing): what needs more than one service is kept by City services ("incident_*"), and on duty you are
-- its police. Nobody answers there: everything here is quiet, and the calls are as they are without it.
--   out      "duty_role" every three seconds on duty. A chase that ends in a wreck or with people hurt, and shots with people hurt or somebody
--            dead, open an incident ("incident_open")
--   in       an incident that comes with police = "you" is offered as a call, once. You take it ("incident_take") or another unit does
--   there    the first decision is what comes first: the road or the people. Then two witnesses who do not say the same, one look at the road
--            itself, and what you write down as the cause ("incident_done": danger, cause, road)
--   closed   after an act of violence or a fire that was set you may call forensics: Crime scene closes the place off ("crime_scene_ask"), and the
--            road is opened when they have finished. Without that mod nobody answers, and it is as it was
--   off      a load, a mission or the switch: what we opened is called off ("incident_over"), what we took is given back
-- People and cars of an incident belong to whoever opened it. Ours are three cones; the witnesses are whoever walks past there (S.borrow).
-- Tested outside the game only, and against a City services that was played by the test.
return function(vh, H, S, U)                      -- H: main.lua's table
  local n, cfg = H.n, H.cfg
  local M = {}
  local ME = "police-duty"
  local FAR, LONG, WIDE = 900, 480000, 260        -- metres in which it is offered; ms; metres, and it is given back
  local job                                       -- {id, kind, at, own, state, step, mark, set, heard, panel, prompt}
  local offered, mine = {}, {}                    -- ids that were offered; ids this mod opened
  local no = 0
  local scenes = {}                               -- places that Crime scene closes off: id -> {at, state, when}
  local fell = {}                                 -- what this mod opened -> how many are dead there
  local CLOSED = 1200000                          -- ms you may stay when the place is closed off
  local function say(text) vh.notify("Police duty: " .. text) end
  local function log(text, ...) vh.log("police-duty: incident: " .. string.format(text, ...)) end
  local function point(p) return {x = p.x, y = p.y, z = p.z} end

  -- What may have happened: said: how a witness puts it; clue: what is to be seen there. One is true, thrown for each incident.
  local CAUSES = {
    crash = {
      {id = "phone", text = "Somebody looked at their phone", said = "The driver looked down the whole time, and then it was too late.", clue = "No marks of brakes at all. Nobody saw it coming."},
      {id = "fast", text = "Somebody drove too fast", said = "That one came like a rocket. You could hear it two streets away.", clue = "The marks of the brakes begin forty steps away. That was far too fast."},
      {id = "way", text = "Somebody took the other one's way", said = "One had to wait, and did not. They just drove on.", clue = "The dents are in the side. One of them stood across the way of the other."},
    },
    fire = {
      {id = "care", text = "Somebody was careless", said = "They threw their cigarette away over there, as they always do.", clue = "It began low, beside a bin full of paper."},
      {id = "fault", text = "Something was broken", said = "It smelt of hot plastic for an hour before anything was to be seen.", clue = "A cable, melted on the inside. The fire came out of there."},
      {id = "set", text = "Somebody set it on fire", said = "Somebody ran away from there, with something in their hand.", clue = "It began in two places at once. Fires do not do that by themselves."},
    },
    violence = {
      {id = "money", text = "It was about money", said = "One of them shouted about what the other one owed.", clue = "Torn notes lie on the ground, and nobody picked them up."},
      {id = "drink", text = "They had been drinking", said = "They were both very loud, and long before it began.", clue = "Broken bottles, and it smells like it."},
      {id = "before", text = "They knew each other from before", said = "They used first names. That was not the first time.", clue = "A photo with both of them in it lies there, in two halves."},
    },
  }
  function M.on() return job ~= nil end
  function M.text() return job and (job.step == "go" and "Drive to the incident" or job.closing and "Forensics is at work: the road stays closed" or job.step == "road" and "Open the road when it is clear" or "Find out what happened") end
  local function send(name, v) v.id, v.from = v.id or job and job.id, ME; vh.emit(name, v) end
  local function unprompt() local j = job; if j and j.prompt then vh.note_close(j.prompt); j.prompt, j.near = nil, nil end end
  local function done(what, text) if job then send("incident_done", {id = job.id, what = what, n = 1, text = text}) end end
  -- The one way out. back: it is given back, and the city sends its own
  function M.over(why, back)
    local j = job
    if not j then return end
    unprompt()
    job = nil
    if j.panel then vh.note_close(j.panel) end
    if j.mark then vh.marker_remove(j.mark) end
    if j.set then S.strike(j.set) end
    j.gone = true
    vh.task_line("incident")
    if back then send("incident_take", {id = j.id, role = "police", on = false}) end
    log("%s over: %s", j.id, why)
    if not H.call() then H.schedule() end
  end
  local function ask(o)
    local j = job
    if not j or j.panel then return end
    j.panel = vh.talk{ped = o.ped, name = o.name, text = o.text, seconds = o.seconds or 40, options = o.options, on_answer = function(id)
      j.panel = nil
      if job == j then o.on(id) end
    end}
    if not j.panel then o.on(nil) end
  end

  -- ---------------------------------------------------------------- opened by this mod
  local function hurtRound(at, not_, r)           -- people of the street who are hurt there: alive and badly, and dead
    local hurt, dead = 0, 0
    for _, p in ipairs(vh.nearby_people(r, 32)) do
      if p ~= not_ and S.far(S.pos(p), at) < r then
        if not S.alive(p) then dead = dead + 1
        elseif (n("ENTITY::GET_ENTITY_HEALTH", p) or 1) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1) < 0.5 then hurt = hurt + 1 end
      end
    end
    return hurt, dead
  end
  local function open(kind, at, o)
    no = no + 1
    local id = ME .. ":" .. vh.ticks() .. ":" .. no
    mine[id], fell[id] = "open", o.dead
    vh.emit("incident_open", {id = id, from = ME, kind = kind, at = point(at), hurt = o.hurt or 0, trapped = 0, fire = o.fire == true, danger = o.danger == true, mine = true, text = o.text})
    log("%s opened: %s, hurt %d, danger %s", id, kind, o.hurt or 0, tostring(o.danger))
    return id
  end
  function M.crash(c)                             -- main.lua: the chase has ended, they are out of the car
    if not cfg.city or c.incident or not S.there(c.car) then return end
    local at = S.pos(c.car)
    local hurt = hurtRound(at, c.suspect, 40)
    local engine = n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", c.car) or 1.0
    local fire = n("FIRE::IS_ENTITY_ON_FIRE", c.car) == true
    if hurt == 0 and not fire and (engine > 1.5 and engine / 1000 or engine) > 0.4 then return end      -- a car that only stands there needs nobody
    c.incident = open("crash", at, {hurt = hurt, fire = fire, danger = true, text = "A chase has ended in a crash"})
  end
  local function down(cops)                       -- one of your backup is dead or badly hurt
    for _, o in ipairs(cops or {}) do
      if S.there(o) and (not S.alive(o) or (n("ENTITY::GET_ENTITY_HEALTH", o) or 1) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", o, false) or 1) < 0.5) then return true end
    end
    return false
  end
  function M.ended(c, result, cops)               -- main.lua: the call is over. cops: the backup that was with you
    if not cfg.city then return end
    if c.incident then
      if result ~= "off" then vh.emit("incident_done", {id = c.incident, from = ME, what = "danger", n = 1, text = "The driver is no danger any more"}) end      -- caught, dead or far away
      return
    end
    if not (c.shot or down(cops)) or not S.there(c.suspect) then return end      -- it need not have been you who fired
    local at = S.pos(c.suspect)
    local hurt, dead = hurtRound(at, c.suspect, 40)      -- whoever was sought and is hurt goes to hospital through the arrest (main.lua, handOver)
    if hurt + dead > 0 or result == "dead" then open("violence", at, {hurt = hurt, dead = dead, text = "Shots were fired in a police call"}) end
  end

  -- ---------------------------------------------------------------- the call
  local function take(v, own)
    job = {id = v.id, kind = v.kind, at = point(v.at), own = own, state = v, step = "go", since = vh.ticks(), worst = tonumber(v.hurt) or 0, dead = fell[v.id] or 0}
    local causes = not own and CAUSES[v.kind]
    if causes then job.causes, job.true_ = causes, math.random(#causes) end
    job.mark = vh.marker_add(job.at, "objective")
    if job.mark then vh.marker_colour(job.mark, "light_blue"); vh.marker_name(job.mark, "Incident") end
    if not own then send("incident_take", {id = v.id, role = "police", on = true}) end
    log("%s taken: %s", v.id, tostring(v.kind))
  end
  vh.on("incident_state", function(_, v)
    if type(v) ~= "table" or type(v.id) ~= "string" or not cfg.city then return end
    if mine[v.id] and (v.state == "over" or v.state == "refused") then mine[v.id] = "over" end
    if job and job.id == v.id then
      job.state, job.worst = v, math.max(job.worst or 0, tonumber(v.hurt) or 0)
      if v.state == "over" and job.closing then return end      -- the others are done, forensics is not
      if v.state == "over" or v.state == "refused" then
        if job.step ~= "go" and v.state == "over" and not job.paid and job.step == "road" then U.judged(true, 80, "the place is clear again") end
        M.over(v.state)
      end
      return
    end
    if v.police ~= "you" or v.state == "over" or v.state == "refused" or v.state == "clear" or offered[v.id] or job or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) or not tonumber(v.at.z) then return end
    if not H.onDuty() or not U.free() or U.tired() or H.inquiry.here() or H.inquiry.off() then return end
    local me = S.me()
    if not me or S.far(v.at, S.pos(me)) > FAR then return end
    offered[v.id] = true
    if mine[v.id] then return take(v, true) end
    M.panel = vh.call{name = "Dispatcher", text = (type(v.text) == "string" and v.text:sub(1, 120) or "Something has happened") .. ". The others are on their way. Can you take the road and the witnesses?", yes = "I'm on my way", no = "Send somebody else", seconds = 20, on_answer = function(id)
      M.panel = nil
      if id == "yes" and U.free() and H.onDuty() then take(v) end      -- no answer: the city sends its own
    end}
  end)

  -- ---------------------------------------------------------------- there
  local function closedHere(at)                   -- Crime scene has barriers there, or is about to put them up
    for id, c in pairs(scenes) do
      if vh.ticks() - c.when > 15000 then scenes[id] = nil elseif S.far(c.at, at) < 60 then return id end
    end
  end
  local shots = {}                               -- scenes of your own shots on duty, that forensics was called to
  vh.on("crime_scene", function(_, v)
    if type(v) ~= "table" or v.id == nil or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) then return end
    local on, j = v.state == "closing" or v.state == "closed", job
    if shots[v.id] and (v.state == "over" or v.state == "none") then      -- you fired it, on duty: nobody has to find that out
      if v.state == "over" then vh.emit("crime_scene_result", {id = v.id, from = ME, kind = v.kind, state = "known", text = "An officer on duty had fired. The inquiry looks into it.", area = v.area, day = S.day()}) end
      shots[v.id] = nil
    end
    scenes[v.id] = on and {at = {x = v.at.x, y = v.at.y, z = tonumber(v.at.z) or 0}, when = vh.ticks()} or nil
    if not j then return end
    if on and S.far(v.at, j.at) < 60 then
      j.closing, j.asked = v.id, nil
      if j.set then S.strike(j.set) j.set = nil end      -- their barriers stand there now
    elseif not on and (j.closing == v.id or j.asked and v.id == j.id) then
      local was = j.closing
      j.closing, j.asked = nil, nil
      if v.state == "none" then return say("nobody can close it off: " .. tostring(v.why or "not now")) end
      if not was then return end
      if not j.paid then j.paid = true H.book.add("an incident with other services", "right", 260) U.judged(true, 260, "closed off in time, and nothing got lost") end
      done("road", "The road is open")
      M.over("the crime scene is done")
    end
  end)
  local function closeOff(j)
    j.called, j.asked = true, vh.ticks()
    if j.own then shots[j.id] = true end
    vh.emit("crime_scene_ask", {id = j.id, from = ME, kind = j.kind == "fire" and "arson" or j.dead > 0 and "murder" or "assault", at = point(j.at), dead = j.dead, hurt = j.worst, mine = j.own == true, text = "The officer there asks for it"})
    log("%s: forensics asked for, dead %d, hurt %d", j.id, j.dead, j.worst)
  end
  local function cones(j)                         -- from a timer: three cones at the edge of the road
    if closedHere(j.at) then return end
    local q, degrees = vh.road_near(j.at)
    if not q or S.far(q, j.at) > 30 then return end
    local h, list = math.rad(degrees or 0), {}
    for i = -1, 1 do list[#list + 1] = {model = {"prop_am_roadcone_01a", "prop_am_roadcone_01b"}, at = {x = q.x - math.sin(h) * 12 + math.cos(h) * i * 1.8, y = q.y + math.cos(h) * 12 + math.sin(h) * i * 1.8, z = q.z}, heading = h} end
    j.set = S.things(list)
    if j.gone and j.set then S.strike(j.set) end
  end
  local function close_(j)
    if j.closed then return end
    j.closed = true
    vh.after(0, function() if job == j then cones(j) end end)
    if j.kind == "crash" and not j.state.fire then done("danger", "The road is closed") end      -- the traffic was the danger. A fire or a gun is not ours to call off
  end
  local function first(j)
    j.step = "first"
    ask{name = "You are the first officer here", text = j.state.danger and "People stand around, and some of them stand on the road. What comes first?" or "People stand around and everybody talks at once. What comes first?", options = {
        {id = "road", text = "Close the road, so that nobody else gets hurt"}, {id = "ask", text = "Speak to the people while they remember"}, {id = "wait", text = "Wait for the others"}}, on = function(id)
      if id == "ask" and j.state.danger then U.standing(-2); say("a car missed you both by a hand. The road first, next time")
      elseif id == "wait" then say("the others ask why nobody has closed the road") U.standing(-1)
      elseif id == "road" then U.standing(1) end
      close_(j)
      j.step = j.causes and "ask" or "road"
      j.heard = {}
      if j.causes then say("the road is closed. Now ask people what they saw, and look at the place yourself") else say("the road is closed. Open it when the others are done") end
    end}
  end
  local function cause(j)                         -- two witnesses, or what there was of them, and the look at the place
    local options = {}
    for i, c in ipairs(j.causes) do options[i] = {id = tostring(i), text = c.text} end
    options[#options + 1] = {id = "none", text = "It cannot be said"}
    ask{name = "What do you write down?", text = "The witnesses do not say the same. What was it?", options = options, on = function(id)
      j.step = "road"
      j.paid = true
      j.lit = j.kind == "fire" and tonumber(id) and j.causes[tonumber(id)].id == "set"
      local ok = tonumber(id) == j.true_
      if tonumber(id) then U.judged(ok, ok and 220 or 0, ok and "that fits everything there is to see" or "the insurance sends it back: the place says something else")
      else U.judged(nil, 80, "nobody can say for sure, and that is what you write") end
      H.book.add("an incident with other services", ok and "right" or tonumber(id) and "mistake" or "neither", ok and 220 or 0)
      done("cause", tonumber(id) and j.causes[tonumber(id)].text or "It cannot be said")
      say("now the road. Open it when the others are done")
    end}
  end
  local function witness(j, p)
    if not S.borrow(p, nil, 25000) then return say("they do not stop for you") end
    local other = j.true_ % #j.causes + 1
    if #j.heard == 0 then j.order = math.random(2) end
    local which = (#j.heard == 0) == (j.order == 1) and j.true_ or other      -- one of the two is right, and not always the first
    j.heard[#j.heard + 1] = p
    ask{ped = p, name = "Witness", text = j.causes[which].said, seconds = 20, options = {{id = "ok", text = "Thank you"}}, on = function() S.give(p) end}
  end
  local function look(j)
    j.looked = true
    ask{name = "The place itself", text = j.causes[j.true_].clue, seconds = 25, options = {{id = "ok", text = "I have seen it"}}, on = function() end}
  end
  local function heard(j, p) for _, q in ipairs(j.heard) do if q == p then return true end end return false end
  local function someone(j, here)
    local best, d
    for _, p in ipairs(vh.nearby_people(6, 12)) do
      local f = S.alive(p) and not S.car(p) and n("PED::IS_PED_HUMAN", p) == true and not (vh.has("story_person") and vh.story_person(p)) and not S.taken(p) and not heard(j, p) and not (vh.outfit and (vh.outfit(p) or {}).uniform) and S.far(S.pos(p), here)
      if f and f < 3.2 and (not d or f < d) then best, d = p, f end
    end
    return best
  end
  local function offer(j, key, o)                 -- one key at a time; the same one stays
    if j.near == key then return end
    unprompt()
    j.near = key
    if key then j.prompt = vh.prompt(o) end
  end
  function M.tick(now)                            -- once a second
    local j = job
    if not j then return end
    local me = S.me()
    local here = S.pos(me)
    local d = S.far(here, j.at)
    if not H.onDuty() then return M.over("off duty", true) end
    if now - j.since > (j.closing and CLOSED or LONG) or (j.step ~= "go" and d > WIDE) then say("another unit takes over there") return M.over("too long or too far", true) end
    vh.task_line("incident", {left = "Incident", mid = M.text(), right = j.step == "go" and H.distance(d) or nil})
    if j.panel then return end
    if j.step == "go" then
      if d < 25 and not S.car(me) then first(j) end
      return
    end
    if j.step == "ask" then
      if j.arrived == nil then j.arrived = now end
      local tired = now - j.arrived > 90000      -- nobody walks past: the place itself has to do
      if j.looked and (#j.heard >= 2 or tired) then unprompt() return cause(j) end
      local p = #j.heard < 2 and not S.car(me) and d < 45 and someone(j, here)
      if p then return offer(j, tostring(p), {text = "Ask what they saw", entity = p, radius = 3.5, on_use = function() if job == j and not j.panel then unprompt() witness(j, p) end end}) end
      return offer(j, not j.looked and "look" or nil, {text = "Look at the place", at = j.at, radius = 7, on_use = function() if job == j and not j.panel then unprompt() look(j) end end})
    end
    if j.step == "road" then
      if j.asked and now - j.asked > 4000 then j.asked = nil say("nobody is free for that today. You take the photos yourself") end
      if j.closing or j.asked then return offer(j, nil) end
      if not j.called and not j.state.danger and not S.car(me) and (j.kind == "violence" and j.worst + j.dead > 0 or j.lit) and d < 30 and not closedHere(j.at) then
        j.offerAt = j.offerAt or now
        if now - j.offerAt < 40000 then
          return offer(j, "close", {text = "Close the place off and call forensics", at = j.at, radius = 20, on_use = function() if job == j and not j.panel then unprompt() closeOff(j) end end})
        end
      end
      local clear = j.state.state == "clear" or not j.state.danger and not j.state.fire and (tonumber(j.state.hurt) or 0) == 0 and (tonumber(j.state.trapped) or 0) == 0
      return offer(j, clear and "road" or nil, {text = "Open the road", at = j.at, radius = 20, on_use = function()
        if job ~= j then return end
        done("road", "The road is open")
        if not j.paid then U.judged(true, 80, "the place is clear again") else say("the road is open again") end
        M.over("done")
      end})
    end
  end
  local told = false
  function M.role(on)                             -- every three seconds from main.lua
    if on then told = true elseif not told then return else told = false end
    vh.emit("duty_role", {from = ME, role = "police", on = on})
  end
  function M.halt(why)
    M.over(why, true)
    if M.panel then vh.note_close(M.panel) M.panel = nil end
    for id, how in pairs(mine) do if how == "open" then vh.emit("incident_over", {id = id, from = ME}) end end      -- what we opened is called off
    offered, mine, fell, scenes = {}, {}, {}, {}
  end
  return M
end

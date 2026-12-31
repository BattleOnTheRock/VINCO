-- City services, the fire service: a fire engine with its crew comes to a fire near you and puts it out. It comes by itself when
-- something burns for a few seconds, or when you call it, and costs nothing.
--   the fire     FIRE::GET_NUMBER_OF_FIRES_IN_RANGE around you; where it is, by asking smaller and smaller circles. Burning vehicles:
--                FIRE::IS_ENTITY_ON_FIRE of those near you
--   put out      FIRE::STOP_FIRE_IN_RANGE in a circle that grows while the crew stands there, then the burning vehicle itself
-- A burning vehicle is no fire in that count, so both are looked at. The crew holds a hose; no water is drawn: no way to do that is
-- proven yet. The crew and its engine: crew.lua. A fire of the mod City jobs is yours: the event "fire_job" keeps the engine away.
--   the order    one of the two walks round it first and then keeps people back, the other takes the hose
--   you          stand near and they ask what burnt first and whether somebody is still in the car. What you say is right or wrong, and they act on it
--   your doing   a fire that begins where you have just shot, with somebody watching, is an offence; so is calling them for nothing a second time
--   the scene    incident.lua calls F.incident and F.incidentStop: the crew waits beside its engine until it is safe, puts the fire out, frees
--                who is trapped, and says each step to hear(). Its own notices are quiet then
-- The order, the questions and the offence are in testing: not seen in the game yet.

return function(vh, H)
  local n, log, say, crews, cfg = H.n, H.log, H.say, H.crews, H.cfg
  local ENGINES, CREW = {{"firetruk2", 0xC924537C}}, {"s_m_x_vd_firefighteruniform_00", "s_m_x_pg_firefighterstation_00"}      -- the hose is made for men
  local LOOK, REST, STAND = 65, 90, 4.5          -- metres around you; seconds between two engines; metres the crew keeps from the fire
  local job                                      -- {unit, at, car, called, start, most, work, clear}
  local seen, nextAuto, jobTill = nil, 0, 0
  local never = {}                               -- places that went on burning (a camp fire, a torch): not again for ten minutes
  local S = H.S                                  -- stage.lua, for the day and the part of town
  local shot                                     -- where and when you last fired a weapon: {x, y, at}
  local callAgain = 0                            -- until when a second call counts as meant
  local LEAST, CLEAR = 5, 2500                   -- seconds they work at a fire at least; ms without a flame until it counts as out
  local FREE, SAY = 20, 14                       -- seconds for somebody trapped; metres from the fire at which they talk to you
  local F = {alarms = vh.store.get("fire.alarms", 0)}      -- how often you called for nothing

  -- Without the part Police Supremacy nobody fines you for a false alarm: the city sends its own bill, as the control room does for its
  -- own (emergency.lua). In testing, and a switch of the page ("A false alarm of the fire service costs money"). -> the sum, or nil
  function F.firstCounts() return H.strict ~= nil and H.strict() == true end      -- "tone" strict: no first time for nothing
  function F.alarmBill()
    if not (cfg.alarmbill and H.charge) or H.runs and H.runs("police-supremacy") then return nil end
    return S and S.cost(150) or 150
  end
  local function count(p, r) return tonumber((n("FIRE::GET_NUMBER_OF_FIRES_IN_RANGE", {x = p.x, y = p.y, z = p.z}, r + 0.0))) or 0 end
  local function burns(v) return v and crews.there(v) and n("FIRE::IS_ENTITY_ON_FIRE", v) == true end
  local function known(p)                        -- a place where the crew could do nothing
    for i = #never, 1, -1 do
      if vh.ticks() > never[i].till then table.remove(never, i) elseif crews.flat(never[i], p) < 20 then return true end
    end
  end
  -- Where it burns, or nil: the circle is split into seven smaller ones until it is a few metres wide.
  local function locate(p, r)
    if count(p, r) == 0 then return nil end
    while r > 5 do
      local best, most
      for i = 0, 6 do
        local a, d = i * math.pi / 3, i == 0 and 0 or r * 0.87
        local q = {x = p.x + math.cos(a) * d, y = p.y + math.sin(a) * d, z = p.z}
        local c = count(q, r * 0.55)
        if c > 0 and (not most or c > most) then best, most = q, c end
      end
      if not best then break end                 -- it burns higher or lower than you stand: the middle must do
      p, r = best, r * 0.55
    end
    return p
  end
  function F.find()                              -- the fire nearest to you: a place, and the vehicle that burns
    local ped = crews.me()
    if not ped then return nil end
    local here = crews.pos(ped)
    for _, v in ipairs(vh.has("nearby_vehicles") and vh.nearby_vehicles(LOOK, 16) or {}) do
      if burns(v) then
        local at = crews.pos(v)
        if not known(at) then return at, v end
      end
    end
    local at = locate(here, LOOK)
    if at and not known(at) then return at end
  end

  local function done(text)
    local quiet = job and job.hear
    if job and job.ask then vh.note_close(job.ask) end
    job = nil
    nextAuto = vh.ticks() + REST * 1000
    vh.task_line("fire")
    if text and not quiet then vh.note{kind = "receipt", title = "Fire service", text = text} end
  end
  function F.stop(text)                          -- called off, on every way out
    local j = job
    if not j then return end
    done()
    if j.keep then n("FIRE::STOP_FIRE_IN_RANGE", j.keep, 5.0) end
    if j.unit then crews.back(j.unit) end
    if text then log("fire: " .. text) if not j.hear then say(text) end end
    if j.hear then j.hear("none", text or "it turned back") end
  end

  -- ---------------------------------------------------------------- what you have to do with it
  local function near(m) local me, j = crews.me(), job return me and j and not crews.carOf(me) and crews.flat(crews.pos(me), j.at) < m end
  local function yours(at) return shot ~= nil and vh.ticks() - shot.at < 40000 and crews.flat(shot, at) < 45 end
  local function seenBy(at)                      -- somebody on foot who had you in view
    local me = crews.me()
    for _, p in ipairs(vh.has("nearby_people") and vh.nearby_people(40, 16) or {}) do
      if p ~= me and crews.alive(p) and crews.flat(crews.pos(p), at) < 40 and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", p, me, true, false) == true then return true end
    end
    return false
  end
  local function offence(what, deed, grade, seenHow, evidence, fine)
    vh.emit("offence", {id = "city-services:" .. deed .. ":" .. (S and S.minute() or vh.ticks()), from = "city-services", what = what, grade = grade, seen = seenHow, evidence = evidence, fine = fine, area = S and S.area() or nil, day = S and S.day() or nil})
    if S then S.deed(deed, {points = -2 * grade, seen = seenHow}) end
    log(string.format("fire: offence %s, grade %d, evidence %d", what, grade, evidence))
  end
  local function panel(ped, text, options, seconds, fn)      -- beside the person; when they are gone just then, without them
    local o = {ped = ped, name = "Firefighter", text = text, options = options, seconds = seconds, on_answer = fn}
    local ok, id = pcall(vh.talk, o)
    if ok then return id end
    o.ped = nil
    return vh.talk(o)
  end
  local function talk(ped, text, options, fn)    -- one question of theirs, -> true when it stands there; without an answer nothing happens
    local j = job
    j.ask = panel(ped, text, options, 18, function(id)
      if job ~= j then return end
      j.ask = nil
      fn(id)
    end)
    return j.ask ~= nil
  end
  local function inside(car)                     -- who sits in the burning car
    if not car or not crews.there(car) then return nil end
    for _, p in ipairs(vh.has("nearby_people") and vh.nearby_people(80, 32) or {}) do if crews.alive(p) and crews.carOf(p) == car then return p end end
  end
  local function getOut(j, p)
    log("fire: they get somebody out of the car")
    n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0)
    vh.after(3000, function() if crews.alive(p) and crews.carOf(p) then n("PED::_WARP_PED_OUT_OF_VEHICLE", p) end end)
    j.found = true
  end
  local function questions(u)                    -- while they work: what burnt first, and is somebody in there
    local j = job
    if j.asked and j.asked >= 2 or j.keep or j.hear or j.ask or not vh.has("talk") or not near(SAY) then return end
    local ped = u.crew[1]
    if not j.asked then
      local options = {{id = "car", text = "A car"}, {id = "ground", text = "Something on the ground"}, {id = "none", text = "I did not see it"}}
      if j.yours then options[4] = {id = "me", text = "It was me"} end
      if talk(ped, "You were here before us. What burnt first?", options, function(id)
        if id == "me" then j.owned = true return end
        if not id or id == "none" then return end
        if (id == "car") == (j.car ~= nil) then j.told = "right" j.work = j.work + 3      -- they know where to begin
        else j.told = "wrong" j.work = math.max(0, j.work - 4) end
        log("fire: your answer is " .. j.told)
      end) then j.asked = 1 end
      return
    end
    if not j.car then j.asked = 2 return end
    local p = inside(j.car)
    if talk(ped, "Is anybody still in the car?", {{id = "yes", text = "Yes, somebody is in there"}, {id = "no", text = "No, it is empty"}, {id = "none", text = "I do not know"}}, function(id)
      if id == "yes" and p then getOut(j, p) if S then S.deed("helped", {points = 2, seen = "officer"}) end
      elseif id == "yes" then j.told = "wrong" j.work = math.max(0, j.work - 6) j.lost = "They searched an empty car first."      -- it costs them time
      elseif id == "no" and p then j.told = "wrong" j.lost = "There was somebody in the car. You had said it was empty." if S then S.deed("lied", {points = -4, seen = "officer"}) end end
    end) then j.asked = 2 end
  end
  local function keepBack(j, now)                -- who stands too near is sent a few steps away; you are only told
    if now < (j.nextBack or 0) then return end
    j.nextBack = now + 3000
    local me = crews.me()
    for _, p in ipairs(vh.has("nearby_people") and vh.nearby_people(40, 16) or {}) do
      local at = crews.pos(p)
      local d = crews.flat(at, j.at)
      if p ~= me and d < 9 and d > 0.5 and (j.sent or 0) < 4 and crews.alive(p) and not crews.carOf(p) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) ~= true and not (vh.has("story_person") and vh.story_person(p) == true) then
        j.sent = (j.sent or 0) + 1
        n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = j.at.x + (at.x - j.at.x) / d * 16, y = j.at.y + (at.y - j.at.y) / d * 16, z = at.z}, 1.6, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
      end
    end
    if not j.warned and not j.ask and near(5) and vh.has("talk") and not j.keep then
      j.warned = true
      panel(j.unit.crew[1], "Step back, please. A few metres, and out of the smoke.", nil, 6)
    end
  end
  local function place(i, u)                     -- side by side, on the engine's side of the fire
    local j = job
    if not j then return nil end
    local c = crews.pos(u.car)
    if j.safe and not j.safe() then              -- not safe yet: beside their engine
      j.waits = true
      return {x = c.x + (i == 1 and 2.4 or -2.4), y = c.y, z = c.z}
    end
    if j.waits then j.waits = nil end
    local a = math.atan(c.y - j.at.y, c.x - j.at.x) + (i - (u.count + 1) / 2) * 0.7
    return {x = j.at.x + math.cos(a) * STAND, y = j.at.y + math.sin(a) * STAND, z = j.at.z}
  end
  local function work(u, now, dt)
    local j = job
    if not j or j.unit ~= u then return true end
    if j.waits then
      if not j.safe() then
        if j.said ~= "waiting" then j.said = "waiting" j.hear("waiting") end
        return
      end
      j.waits, j.turned, j.hose, j.round, j.back = nil, nil, nil, nil, nil
      return "again"
    end
    if j.safe and not j.safe() then              -- it begins while they work: back beside the engine, and on from there once it is safe
      log("fire: not safe any more, the crew goes back to its engine")
      j.kneels, j.turned, j.hose, j.round, j.back, j.said = nil, nil, nil, nil, nil, "waiting"
      j.hear("waiting")
      for i = 1, #u.crew do crews.pose(u, i) end
      return "again"
    end
    if j.hear and j.said ~= "here" then j.said = "here" j.hear("here") end
    if j.free then                               -- the fire is out, somebody is trapped
      j.free = j.free + dt
      if not j.kneels then j.kneels = true for i = 1, #u.crew do crews.faceTo(u, i, j.at) end vh.after(1300, function() if job == j then for i = 1, #u.crew do crews.pose(u, i, "kneel") end end end) end
      if j.free < FREE then return end
      log("fire: whoever was trapped is free")
      local hear = j.hear
      done()
      hear("done")
      return true
    end
    j.work = j.work + dt
    questions(u)
    if #u.crew > 1 then                          -- the first one looks, then keeps people back; the other has the hose
      local c = crews.pos(u.car)
      local side = math.atan(c.y - j.at.y, c.x - j.at.x)
      local function go(a, m) n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", u.crew[1], {x = j.at.x + math.cos(a) * m, y = j.at.y + math.sin(a) * m, z = j.at.z}, 1.6, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
      if not j.round and j.work > 1.5 then j.round = true go(side + 2.4, 7)
      elseif j.round and not j.back and j.work > 6 then j.back = true go(side - 0.8, 8) end
      if j.back then keepBack(j, now) end
    end
    if not j.turned then j.turned = now for i = 1, #u.crew do crews.faceTo(u, i, j.at) end
    elseif not j.hose and now - j.turned > 1300 then j.hose = true for i = #u.crew > 1 and 2 or 1, #u.crew do crews.pose(u, i, "hose") end end
    local wide = math.min(16, 1.5 + j.work * 1.2)
    if now >= (j.nextStop or 0) then
      j.nextStop = now + 1000
      n("FIRE::STOP_FIRE_IN_RANGE", {x = j.at.x, y = j.at.y, z = j.at.z}, wide)
      if j.work > LEAST and burns(j.car) then n("FIRE::STOP_ENTITY_FIRE", j.car, false, false) end
      local me = crews.me()                      -- you burn as well: they see to you first
      if me and n("FIRE::IS_ENTITY_ON_FIRE", me) == true and crews.flat(crews.pos(me), crews.pos(u.crew[1])) < 25 then n("FIRE::STOP_ENTITY_FIRE", me, false, false) end
      for _, p in ipairs(vh.has("nearby_people") and vh.nearby_people(40, 12) or {}) do
        if burns(p) and crews.flat(crews.pos(p), j.at) < 20 then n("FIRE::STOP_ENTITY_FIRE", p, false, false) end
      end
    end
    local still = count(j.at, 16) + (burns(j.car) and 1 or 0)
    j.most, j.still = math.max(j.most, still), still
    if still > 0 then
      j.clear = nil
      if j.work < 45 then return end
      if j.hear then j.hear("none", "it goes on burning") end
      never[#never + 1] = {x = j.at.x, y = j.at.y, till = now + 600000}
      log("fire: it went on burning at " .. string.format("%.0f, %.0f", j.at.x, j.at.y) .. ", " .. still .. " left")
      done("This one burns on. The crew leaves it to itself.")
      return true
    end
    j.clear = j.clear or now
    if now - j.clear < CLEAR or j.work < LEAST then return end
    -- An engine that is quite broken catches fire again: 40 s later the next fire engine came, and the tow truck waited anew (seen in the game on 2026-12-31).
    -- Before they go on to the next one: of two cars that burnt side by side only the second was looked after.
    if j.car and crews.there(j.car) and (tonumber((n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", j.car))) or 1) < 0.3 then n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", j.car, 0.3) end
    local at, car = F.find()
    if at and crews.flat(at, j.at) < 45 then     -- the next one, a few steps on
      j.at, j.car, j.work, j.most, j.clear, j.turned, j.hose, j.round, j.back = at, car, 0, 0, nil, nil, nil, nil, nil
      for i = 1, #u.crew do crews.pose(u, i) end
      return "again"
    end
    log(string.format("fire: out after %.0f s", (now - j.start) / 1000))
    if j.look and j.most == 0 then               -- it had gone out by itself on their way
      done("The fire was out already. They made sure that it does not start again.")
      return true
    end
    F.count = (F.count or 0) + 1                  -- shown on the page, beside "not called"
    -- the paper hears of it. A fire of the shared scene is told by incident.lua, with the other services in the line
    if S and not j.hear then S.news("The fire service put out a " .. (j.car and "burning vehicle" or "fire") .. " in " .. S.area(j.at), {kind = "city", area = S.area(j.at)}) end
    if j.hear then
      if (j.trapped or 0) > 0 then j.free = 0 return end
      local hear = j.hear
      done()
      hear("done")
      return true
    end
    if j.yours and (j.witness or j.owned) then
      offence("arson", "arson", j.owned and 1 or 2, j.owned and "officer" or "witness", j.owned and 90 or j.told == "wrong" and 65 or 50, j.owned and 200 or 400)
      done(j.owned and "The fire is out. You said it was you: that is written down, and it counts for you." or "The fire is out. Somebody saw who lit it.")
      return true
    end
    done("The fire is out. Nothing to pay." .. (j.lost and " " .. j.lost or j.told == "right" and " What you told them helped." or ""))
    return true
  end
  local lookWork                                 -- the same when nothing burns: further down
  local function send(at, car, called, keep, o)  -- o: of the shared scene {id, hear, safe, trapped}
    job = {at = at, car = car, called = called, keep = keep, start = vh.ticks(), most = 0, work = 0}
    for k, v in pairs(o or {}) do job[k] = v end
    if not keep and not o and seen and seen.yours then job.yours, job.witness = true, seen.witness end
    local mine = job
    log(string.format("fire: %s, at %.0f, %.0f%s", called and "called" or "seen", at.x, at.y, car and ", a vehicle" or ""))
    job.unit = crews.send{name = "Fire engine", cars = ENGINES, people = CREW, count = 2, park = 16, speed = 20.0, near = 160, away = 300, fireproof = true, colour = "red",
      goal = function() return mine.at end, place = place, work = o and o.empty and lookWork or work,
      fail = function(why)
        if job ~= mine then return end
        if mine.keep then n("FIRE::STOP_FIRE_IN_RANGE", mine.keep, 5.0) end
        done()
        nextAuto = vh.ticks() + 600000           -- the same would happen again at once
        if mine.hear then mine.hear("none", tostring(why)) elseif called then say("no fire engine gets through to you") end
        log("fire: nobody came: " .. tostring(why))
      end}
  end

  -- Nothing burns, and you call them all the same: they come, look round and want to hear why.
  function lookWork(u, now, dt)
    local j = job
    if not j or j.unit ~= u then return true end
    j.work = j.work + dt
    if not j.round then
      j.round = true
      for i = 1, #u.crew do n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", u.crew[i], {x = j.at.x + (i == 1 and 6 or -6), y = j.at.y + 4, z = j.at.z}, 1.6, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
    end
    local at, car = F.find()
    if at then j.at, j.car, j.empty, j.work, j.round = at, car, nil, 0, nil u.work = work return "again" end      -- something burns after all
    if j.work < LEAST then return end
    if not j.answer then
      j.answer = {}
      local mine = j
      if near(25) and vh.has("talk") then
        talk(u.crew[1], "We have looked everywhere. Where does it burn?", {{id = "wrong", text = "I was wrong, I am sorry"}, {id = "out", text = "It went out by itself"}, {id = "joke", text = "Nowhere. I wanted to see you"}}, function(id) mine.answer.id = id or "wrong" mine.answer.done = true end)
      end
    end
    if j.ask and not j.answer.done and j.work < 25 then return end
    F.alarms = F.alarms + 1
    vh.store.set("fire.alarms", F.alarms)
    local bad = F.alarms > 1 or j.answer.id == "joke" or F.firstCounts()
    local bill
    if bad then
      offence("a false alarm", "false_alarm", 1, "officer", 70, 150)
      bill = F.alarmBill()
      if bill then H.charge("False alarm", bill) end
    end
    done(bill and ("A false alarm. The city bills you $" .. bill .. " for it.") or bad and "A false alarm. It is written down." or "Nothing burnt. This time it is only a word: next time it is written down.")
    return true
  end
  local function falseAlarm()
    local me = crews.me()
    local at = crews.pos(me)
    callAgain = 0
    if not crews.reaches(at) then return say("no fire engine gets through to you") end
    say("the fire service is on its way, although nothing burns that anybody can see")
    send({x = at.x, y = at.y, z = at.z}, nil, true, nil, {empty = true})
  end

  function F.why()                               -- why it cannot be called now, or nil
    if job then return "It is on its way" end
    if not crews.can() then return "This needs a newer menu" end
    local why = H.busy()
    if why then return why end
    if not seen or not seen.at then return "Nothing burns near you" end
  end
  function F.call()
    seen = seen or {}
    seen.at, seen.car = F.find()
    if seen.at and seen.yours == nil then seen.yours = yours(seen.at) seen.witness = seen.yours and seenBy(seen.at) end
    local why = F.why()
    if why == "Nothing burns near you" then
      if vh.ticks() < callAgain then return falseAlarm() end
      callAgain = vh.ticks() + 10000
      return say(why .. ". Call once more within ten seconds and they come all the same. A false alarm is an offence")
    end
    if why then return say(why) end
    if not crews.reaches(seen.at) then return say("no fire engine gets through to you") end
    say("the fire service is on its way. Keep away from the fire")
    send(seen.at, seen.car, true)
  end
  local function light(at) n("FIRE::START_SCRIPT_FIRE", at, 25.0, 0, 1.0, 0) end
  -- The fire of the test goes out by itself on a wet road before the engine is there: it is lit again until the crew works, for three minutes.
  local function kept(j, u, now)
    if not j.keep or u and u.state == "working" or now - j.start > 180000 then return false end
    if now >= (j.nextLight or 0) then
      j.nextLight = now + 2500
      if count(j.keep, 16) <= 1 then
        j.lit = (j.lit or 0) + 1
        if j.lit == 1 then log("fire: the test's fire goes out by itself, it is lit again") end
        light(j.keep)
      end
    end
    return true
  end
  function F.test()                              -- a small fire in front of you
    local why = job and "It is on its way" or not crews.can() and "This needs a newer menu" or H.busy()
    if why then return say(why) end
    local ped = crews.me()
    local p, h = crews.pos(ped), n("ENTITY::GET_ENTITY_HEADING", ped)      -- radians
    local at = {x = p.x - math.sin(h) * 14, y = p.y + math.cos(h) * 14, z = p.z}
    if not crews.reaches(at) then return say("no fire engine gets through to you") end
    light(at)
    say("a small fire is burning in front of you. The fire service is on its way")
    send(at, nil, true, at)
  end
  function F.job() return job end
  -- For the tow service: seen by the player on 2026-12-31, the car was already on the truck when the fire engine came.
  function F.at(p, car)                          -- why nobody else works there now ("it burns", "the fire service is at it"), or nil
    if burns(car) or count(p, 8) > 0 then return "it burns" end
    if job and not job.empty and crews.flat(job.at, p) < 30 then return "the fire service is at it" end
  end
  function F.hurry(p, car)                       -- somebody waits for them: they come now, also shortly after the last fire. -> true: one is on its way
    if job then return true end
    if not cfg.fire or not crews.can() or H.busy() or vh.ticks() < jobTill or known(p) or not crews.reaches(p) then return false end
    say("somebody called the fire service")
    send({x = p.x, y = p.y, z = p.z}, burns(car) and car or nil, false)
    if job then job.waited = true end
    return true
  end

  -- ---------------------------------------------------------------- the shared scene (incident.lua)
  -- o = {id, at, fire = bool, trapped = n, safe = function() -> bool}; hear(state, text): "coming", "waiting", "here", "done", "none". -> true, or false and why
  function F.incident(o, hear)
    if type(o) ~= "table" or type(o.at) ~= "table" then return false, "nobody knows where" end
    if not crews.can() then return false, "this needs a newer menu" end
    if H.mission() then return false, "a mission runs" end
    local extra = {incident = o.id, hear = hear, safe = o.safe, trapped = tonumber(o.trapped) or 0}
    if job then
      if job.hear or job.keep or job.empty or crews.flat(job.at, o.at) > 45 then return false, "the engine is at another fire" end
      if job.ask then vh.note_close(job.ask) job.ask = nil end
      for k, v in pairs(extra) do job[k] = v end
      job.called, job.at = true, o.fire and job.at or {x = o.at.x, y = o.at.y, z = o.at.z}
      log("fire: the engine that is on its way belongs to the scene now")
      hear("coming")
      return true
    end
    local car
    if o.fire then for _, v in ipairs(vh.has("nearby_vehicles") and vh.nearby_vehicles(120, 32) or {}) do if burns(v) and crews.flat(crews.pos(v), o.at) < 15 then car = v break end end end
    if not o.fire then extra.free = extra.trapped > 0 and 0 or nil end
    if not crews.reaches(o.at) then return false, "no road leads there" end
    send({x = o.at.x, y = o.at.y, z = o.at.z or 0}, car, true, nil, extra)
    if not job then return false, "no engine could be sent" end
    hear("coming")
    return true
  end
  function F.incidentStop(id)                    -- called off: they drive home, and nobody hears anything
    local j = job
    if not j or j.incident ~= id then return end
    log("fire: the scene is over, the engine drives home")
    j.hear = nil
    done()
    if j.unit then crews.back(j.unit) end
  end
  function F.text(distText)                      -- what it does now, for the line and the pages
    local u = job and job.unit
    if not u then return nil end
    if u.state == "making" then return "On its way" end
    if u.state == "driving" then return u.far and distText(u.far) or "On its way" end
    if u.state == "working" then return job.empty and "Looking for the fire" or job.waits and "Waiting beside the engine" or job.free and "Freeing somebody" or "Putting the fire out" end
    return "The crew gets out"
  end

  local fast = 0
  local function tick()                          -- twice a second
    local now, ped = vh.ticks(), crews.me()
    if job then
      if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then return F.stop() end
      local why = H.mission() and "a mission begins, the fire engine turns back" or (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0 and "the fire engine turns back, the police are after you"
      if why then return F.stop(why) end
      local j, u = job, job.unit
      if j.hear or j.empty then
        if j.empty then vh.task_line("fire", {left = "Fire engine", mid = F.text(H.distText)}) end
        return
      end
      if not kept(j, u, now) and u and (u.state == "driving" or u.state == "making") and now - j.start > 6000 and count(j.at, 16) == 0 and not burns(j.car) then
        -- A burnt car, or one the tow truck waits for: they come all the same and look at it before anybody touches it (told on 2026-12-31).
        if not j.look and not j.called and (j.waited or j.car and crews.there(j.car)) and now - j.start < 180000 then
          j.look = true
          log("fire: it went out before they came, they look at the car all the same")
        elseif not j.look or now - j.start > 180000 then
          log("fire: it went out before they came")
          return F.stop("the fire is out already, the engine turns back")
        end
      end
      return vh.task_line("fire", {left = "Fire engine", mid = F.text(H.distText), progress = u and u.state == "working" and (j.still or 0) >= 0 and math.min(1, j.work / 12) or nil})
    end
    if now < fast then return end
    fast = now + 2000
    if not cfg.fire and not H.looking() or not ped or now < jobTill or H.busy() then seen = nil return end
    local at, car = F.find()
    if not at then seen = nil return end
    if not seen or not seen.at or crews.flat(seen.at, at) > 40 then
      seen = {since = now, wait = math.random(5, 10) * 1000, yours = yours(at)}
      if seen.yours then seen.witness = seenBy(at) log("fire: it began where you had just shot" .. (seen.witness and ", and somebody saw it" or "")) end
    end
    seen.at, seen.car = at, car
    if cfg.fire and crews.can() and now >= nextAuto and now - (seen.since or now) > (seen.wait or 5000) then
      if not crews.reaches(at) then nextAuto = now + 60000 return end      -- nobody can come: looked at again in a minute
      say("somebody called the fire service")
      send(at, car, false)
    end
  end
  vh.every(500, tick)
  vh.every(150, function()                       -- one question to the game: do you fire a weapon
    local me = crews.me()
    if me and n("PED::IS_PED_SHOOTING", me) == true then local p = crews.pos(me) shot = {x = p.x, y = p.y, at = vh.ticks()} end
  end)
  vh.on("fire_job", function(_, v)               -- City jobs: this fire is yours
    jobTill = type(v) == "table" and v.on and vh.ticks() + 5000 or 0
    if jobTill > 0 and job and not job.called and not job.hear then F.stop() end
  end)
  vh.on("rescue_test", function() F.test() end)  -- the release test (menu/rescue_probe.inc)
  vh.on("rescue_test_end", function() F.stop() end)
  return F
end

-- City services, the fire service: a fire engine with its crew comes to a fire near you and puts it out. It comes by itself when
-- something burns for a few seconds, or when you call it, and costs nothing.
--   the fire     FIRE::GET_NUMBER_OF_FIRES_IN_RANGE around you; where it is, by asking smaller and smaller circles. Burning vehicles:
--                FIRE::IS_ENTITY_ON_FIRE of those near you
--   put out      FIRE::STOP_FIRE_IN_RANGE in a circle that grows while the crew stands there, then the burning vehicle itself
-- A burning vehicle is no fire in that count, so both are looked at. The crew holds a hose; no water is drawn: no way to do that is
-- proven yet. The crew and its engine: crew.lua. A fire of the mod City jobs is yours: the event "fire_job" keeps the engine away.

return function(vh, H)
  local n, log, say, crews, cfg = H.n, H.log, H.say, H.crews, H.cfg
  local ENGINES, CREW = {{"firetruk2", 0xC924537C}}, {"s_m_x_vd_firefighteruniform_00", "s_m_x_pg_firefighterstation_00"}      -- the hose is made for men
  local LOOK, REST, STAND = 65, 90, 4.5          -- metres around you; seconds between two engines; metres the crew keeps from the fire
  local job                                      -- {unit, at, car, called, start, most, work, clear}
  local seen, nextAuto, jobTill = nil, 0, 0
  local never = {}                               -- places that went on burning (a camp fire, a torch): not again for ten minutes
  local F = {}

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
    job = nil
    nextAuto = vh.ticks() + REST * 1000
    vh.task_line("fire")
    if text then vh.note{kind = "receipt", title = "Fire service", text = text} end
  end
  function F.stop(text)                          -- called off, on every way out
    local j = job
    if not j then return end
    done()
    if j.keep then n("FIRE::STOP_FIRE_IN_RANGE", j.keep, 5.0) end
    if j.unit then crews.back(j.unit) end
    if text then log("fire: " .. text); say(text) end
  end
  local function place(i, u)                     -- side by side, on the engine's side of the fire
    local j = job
    if not j then return nil end
    local c = crews.pos(u.car)
    local a = math.atan(c.y - j.at.y, c.x - j.at.x) + (i - (u.count + 1) / 2) * 0.7
    return {x = j.at.x + math.cos(a) * STAND, y = j.at.y + math.sin(a) * STAND, z = j.at.z}
  end
  local function work(u, now, dt)
    local j = job
    if not j or j.unit ~= u then return true end
    j.work = j.work + dt
    if not j.turned then j.turned = now for i = 1, #u.crew do crews.faceTo(u, i, j.at) end
    elseif not j.hose and now - j.turned > 1300 then j.hose = true for i = 1, #u.crew do crews.pose(u, i, "hose") end end
    local wide = math.min(16, 1.5 + j.work * 1.2)
    if now >= (j.nextStop or 0) then
      j.nextStop = now + 1000
      n("FIRE::STOP_FIRE_IN_RANGE", {x = j.at.x, y = j.at.y, z = j.at.z}, wide)
      if j.work > 5 and burns(j.car) then n("FIRE::STOP_ENTITY_FIRE", j.car, false, false) end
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
      never[#never + 1] = {x = j.at.x, y = j.at.y, till = now + 600000}
      log("fire: it went on burning at " .. string.format("%.0f, %.0f", j.at.x, j.at.y) .. ", " .. still .. " left")
      done("This one burns on. The crew leaves it to itself.")
      return true
    end
    j.clear = j.clear or now
    if now - j.clear < 2500 or j.work < 5 then return end
    local at, car = F.find()
    if at and crews.flat(at, j.at) < 45 then     -- the next one, a few steps on
      j.at, j.car, j.work, j.most, j.clear, j.turned, j.hose = at, car, 0, 0, nil, nil, nil
      for i = 1, #u.crew do crews.pose(u, i) end
      return "again"
    end
    log(string.format("fire: out after %.0f s", (now - j.start) / 1000))
    F.count = (F.count or 0) + 1
    if H.out then H.out() end
    done("The fire is out. Nothing to pay.")
    return true
  end
  local function send(at, car, called, keep)
    job = {at = at, car = car, called = called, keep = keep, start = vh.ticks(), most = 0, work = 0}
    local mine = job
    log(string.format("fire: %s, at %.0f, %.0f%s", called and "called" or "seen", at.x, at.y, car and ", a vehicle" or ""))
    job.unit = crews.send{name = "Fire engine", cars = ENGINES, people = CREW, count = 2, park = 16, speed = 20.0, near = 160, away = 300, fireproof = true, colour = "red",
      goal = function() return mine.at end, place = place, work = work,
      fail = function(why)
        if job ~= mine then return end
        done()
        nextAuto = vh.ticks() + 600000           -- the same would happen again at once
        if called then say("no fire engine gets through to you") end
        log("fire: nobody came: " .. tostring(why))
      end}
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
    local why = F.why()
    if why then return say(why) end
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
    light(at)
    say("a small fire is burning in front of you. The fire service is on its way")
    send(at, nil, true, at)
  end
  function F.job() return job end
  function F.text(distText)                      -- what it does now, for the line and the pages
    local u = job and job.unit
    if not u then return nil end
    if u.state == "making" then return "On its way" end
    if u.state == "driving" then return u.far and distText(u.far) or "On its way" end
    if u.state == "working" then return "Putting the fire out" end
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
      if not kept(j, u, now) and u and (u.state == "driving" or u.state == "making") and now - j.start > 6000 and count(j.at, 16) == 0 and not burns(j.car) then
        log("fire: it went out before they came")
        return F.stop("the fire is out already, the engine turns back")
      end
      return vh.task_line("fire", {left = "Fire engine", mid = F.text(H.distText), progress = u and u.state == "working" and (j.still or 0) >= 0 and math.min(1, j.work / 12) or nil})
    end
    if now < fast then return end
    fast = now + 2000
    if not cfg.fire and not H.looking() or not ped or now < jobTill or H.busy() then seen = nil return end
    local at, car = F.find()
    if not at then seen = nil return end
    if not seen or not seen.at or crews.flat(seen.at, at) > 40 then seen = {since = now, wait = math.random(5, 10) * 1000} end
    seen.at, seen.car = at, car
    if cfg.fire and crews.can() and now >= nextAuto and now - (seen.since or now) > (seen.wait or 5000) then
      say("somebody called the fire service")
      send(at, car, false)
    end
  end
  vh.every(500, tick)
  vh.on("fire_job", function(_, v)               -- City jobs: this fire is yours
    jobTill = type(v) == "table" and v.on and vh.ticks() + 5000 or 0
    if jobTill > 0 and job and not job.called then F.stop() end
  end)
  vh.on("rescue_test", function() F.test() end)  -- the release test (menu/rescue_probe.inc)
  vh.on("rescue_test_end", function() F.stop() end)
  return F
end

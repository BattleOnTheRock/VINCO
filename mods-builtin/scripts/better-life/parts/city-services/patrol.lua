-- City services, the patrol car: it fetches somebody who was arrested. An officer gets out, puts them on the back seat, gets in again
-- and the car drives off; the game takes it away once nobody looks. The car and its crew are those of crew.lua.
-- Any mod may ask for it. The events (docs/lua-api.md):
--   "suspect_ready" {who = tostring(ped), from, mine, loose}      mine: the asking mod made this person itself; loose: nobody holds them yet
--   "suspect_state" {who, state, text}   the answer: "waiting" (another one is on its way) or "coming", "near" (they get out), "here" (the
--                                        officer has them: give them no more tasks), and in the end "taken" or "refused" (text: why)
--   "suspect_drop" {who}                 the asking mod gives up: they ran, died, or it was switched off
-- One car at a time, three more may wait. Never people of the game's missions. A person of the street sits in the car only while you
-- can see it: out of sight they are put down and are an ordinary person again. In testing: the log says what came of each step.

return function(vh, H)
  local n, crews, cfg = H.n, H.crews, H.cfg
  local alive, there, pos, flat, carOf = crews.alive, crews.there, crews.pos, crews.flat, crews.carOf
  local function log(...) H.log(string.format(...)) end
  -- The look 0x8BDE041C is the county's: "SHERIFF, LUMMOX COUNTY" stands on the doors (seen on 2026-12-26 and 27). Its officers are the lx ones;
  -- until then those of two cities sat in it, in one car even. What is on the other look nobody has seen yet.
  local COUNTY = {"s_m_x_lx_policeambient_00", "s_f_x_lx_policeambient_00"}
  local CARS = {{"stanierg2", 0x8BDE041C, COUNTY}, {"buffalo6", 0x845C4327}}     -- with their police looks (menu/service_vehicles.inc)
  local COP, CIVILIAN = "s_m_x_ca_policeambient_00", "a_m_y_aa_genpop_casual_mixed_mid_00"
  local QUEUE, WAIT_MOST, MOST = 3, 90000, 240000
  local CUFF = 1800                              -- after the cuffs; the way into the car is crews.lead
  local LEFT = 120000                            -- ms: whoever asked leads them off or lets them go in 90 s (arrest.lua)
  local AWAY, SURE = 55, 230                     -- metres: put down when out of sight; put down whatever you see (the car goes at 250)
  local job, queue, riders, timer = nil, {}, {}, nil    -- job: {who, ped, mine, loose, from, at, unit, state}
  local last, probe = nil, nil                    -- how the last one ended; the person of the test
  local bound = {}                               -- people our officer put in cuffs and did not take along: {ped, who, at, since}
  local F = {CARS = CARS, COP = COP}              -- ownarrest.lua sends the same car

  local function tell(j, state, text) vh.emit("suspect_state", {who = j.who, state = state, text = text}) end
  local function find(who)                       -- the person behind the text: each mod gets objects of its own
    for _, p in ipairs(vh.nearby_people(120, 48)) do if tostring(p) == who then return p end end
  end
  local function free(p)                         -- as they were before anybody arrested them
    if not alive(p) then return end
    if n("TASK::IS_PED_CUFFED", p) then n("TASK::UNCUFF_PED", p) end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
    n("PED::SET_PED_KEEP_TASK", p, false)
    n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
  end
  local function whyNot()
    local ped = crews.me()
    if not cfg.patrol then return "it is switched off" end
    if not crews.can() then return "this needs a newer menu" end
    if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then return "not now" end
    if H.mission() then return "a mission runs" end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) or 0) > 0 then return "the police are after you" end
  end
  local function leave(j)                        -- the car goes without them: does anybody still look after the one in cuffs? See bonds()
    if j.cuffed and not j.mine and not j.inside and alive(j.ped) then bound[#bound + 1] = {ped = j.ped, who = j.who, at = pos(j.ped), since = vh.ticks()} end
  end
  local function refuse(j, why)
    if j.over then return end
    leave(j)
    j.over = true
    last = "did not come: " .. why
    log("patrol car for %s: %s", j.from, last)
    tell(j, "refused", why)
  end
  local function known(who)
    if job and job.who == who and not job.over then return job end
    for i, q in ipairs(queue) do if q.who == who then return q, i end end
  end
  local tick
  local function clock() if not timer then timer = vh.every(400, tick) end end

  -- ---------------------------------------------------------------- the officer at work
  local function work(j)
    return function(u, now)
      local p, cop = j.ped, u.crew[1]
      if j.over or not alive(p) then return true end
      if j.state ~= "here" then j.state = "here"; tell(j, "here") end
      if carOf(p) == u.car then
        crews.led(u, j.way or {})
        log("patrol car: on the back seat %.0f s after the cuffs%s", (now - j.cuffed) / 1000, j.helped and ", put there" or "")
        j.inside = true
        return true
      end
      if not j.cuffed then
        if flat(pos(p), pos(cop)) > 4 then return "again" end       -- they were a few steps further
        crews.face(u, 1, p)
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
        if not n("TASK::IS_PED_CUFFED", p) then n("TASK::CUFF_PED", p) end
        j.cuffed = now
        return
      end
      if now - j.cuffed < CUFF then return end
      if not j.way then
        log("patrol car: the officer leads them to it, cuffed %s, %.0f m", tostring(n("TASK::IS_PED_CUFFED", p)), flat(pos(p), pos(u.car)))
        j.way = {}
      end
      local no = crews.lead(u, 1, p, now, j.way)
      j.helped = j.way.helped
      if no then refuse(j, "they did not get into the car"); return true end
    end
  end

  local function setDown(p, at_once)             -- out of the car again
    if not alive(p) or not carOf(p) then return end
    if at_once then n("PED::_WARP_PED_OUT_OF_VEHICLE", p) else n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
  end
  -- From the back seat to the first seconds of the way (crew.lua asks four times a second): out of the car once, they are put back; out a second
  -- time, or too far from it, whoever asked for the car hears "refused" and has them again.
  local OUT_FOR, BACK_IN, REACHED = 500, 1500, 8      -- ms they are out before it counts; ms until they have to sit again; metres to the car
  local function rides(j)
    return function(u, now)
      local p = j.ped
      if j.over or not j.inside or not alive(p) then return end      -- the clock below has seen that already
      if carOf(p) == u.car then
        j.outAt = nil
        if j.putAt then
          log("patrol car: they sit in it again after %.1f s", (now - j.putAt) / 1000)
          j.putAt = nil
          crews.led(u, j.way or {})
        end
        return "in"
      end
      if j.putAt and now - j.putAt < BACK_IN then return "wait" end
      j.outAt = j.outAt or now
      if now - j.outAt < OUT_FOR then return "wait" end
      local d = flat(pos(p), pos(u.car))
      if not j.again and d < REACHED then
        j.again, j.putAt = true, now
        log("patrol car: they got out while it was %s, %.1f m from it: put back", u.state == "leaving" and "driving off" or "getting ready", d)
        n("PED::SET_PED_INTO_VEHICLE", p, u.car, j.way and j.way.seat or 2)
        return "wait"
      end
      j.inside = false
      refuse(j, "they got out of the car")
      return "no"
    end
  end
  local function ended(j)
    return function(u, why)                      -- crew.lua's last word: whatever happened, the car and its people are handed back
      if job == j then job = nil end
      local p = j.ped
      local inside = alive(p) and there(u.car) and carOf(p) == u.car
      if j.over then if inside then setDown(p, F.stopping) end return end
      if not inside or F.stopping then
        if inside then setDown(p, true) end
        return refuse(j, not alive(p) and "they are gone" or why or "they are not in the car")
      end
      j.over = true
      last = "somebody was taken away"
      log("patrol car for %s: drives off with them", j.from)
      if not j.mine then riders[#riders + 1] = {ped = p, car = u.car, till = vh.ticks() + 200000} end
      tell(j, "taken")
      clock()
    end
  end
  local ROADS = 90                               -- metres to a road: whoever is in cuffs walks them to the car
  local function start(j)
    if not crews.reaches(j.at, ROADS) then return refuse(j, "no road near you") end
    job = j
    j.state, j.start = "coming", vh.ticks()
    tell(j, "coming")
    j.unit = crews.send{name = "Patrol car", cars = CARS, people = {COP}, count = 1, roads = ROADS, near = 60, away = 130, park = 13, reach = 2.2, speed = 18.0, colour = "light_blue",      -- as for you yourself (ownarrest.lua): from 186 m off it lost its way
      siren = "quiet", goal = function() return j.at end, place = function() return j.at, j.ped end, work = work(j), rides = rides(j), ended = ended(j)}
  end
  local function cancel(j, why)                  -- the car turns back
    refuse(j, why)
    if job == j and j.unit then crews.back(j.unit) end
  end

  -- ---------------------------------------------------------------- the clock, while somebody waits or rides
  local function ride(now)                       -- a person of the street does not vanish with the car
    local me = crews.me()
    for i = #riders, 1, -1 do
      local r = riders[i]
      if not alive(r.ped) then table.remove(riders, i)
      elseif not carOf(r.ped) then free(r.ped); table.remove(riders, i)
      else
        local d = me and flat(pos(me), pos(r.ped)) or SURE
        local unseen = not n("ENTITY::IS_ENTITY_ON_SCREEN", r.ped)
        if d >= SURE or unseen and (d > AWAY or now > r.till) then
          log("patrol car: put down %.0f m away, %s", d, unseen and "out of sight" or "far off")
          setDown(r.ped, true)
          free(r.ped)
          table.remove(riders, i)
        end
      end
    end
  end
  local function bonds(now)                      -- nobody stands in cuffs for ever because the mod that asked is gone
    for i = #bound, 1, -1 do
      local b = bound[i]
      if not alive(b.ped) or not n("TASK::IS_PED_CUFFED", b.ped) or carOf(b.ped) or known(b.who) then table.remove(bound, i)
      elseif flat(pos(b.ped), b.at) > 6 then b.at, b.since = pos(b.ped), now      -- somebody leads them
      elseif now - b.since > LEFT then
        log("patrol car: they still stood there in cuffs, let go")
        free(b.ped)
        table.remove(bound, i)
      end
    end
  end
  function tick()
    if vh.has("paused") and vh.paused() then return end
    local now = vh.ticks()
    ride(now)
    bonds(now)
    local no = whyNot()
    local j = job
    if j and not j.over then
      if not alive(j.ped) then cancel(j, "they are gone")
      elseif no then cancel(j, no)
      elseif now - j.start > MOST then cancel(j, "it took too long")
      else
        j.at = pos(j.ped)
        local u = j.unit
        if u and j.state == "coming" and (u.state == "out" or u.state == "walking") then j.state = "near"; tell(j, "near") end
      end
    end
    for i = #queue, 1, -1 do
      local q = queue[i]
      if not alive(q.ped) then table.remove(queue, i); refuse(q, "they are gone")
      elseif no then table.remove(queue, i); refuse(q, no)
      elseif now - q.asked > WAIT_MOST then table.remove(queue, i); refuse(q, "the only car was busy too long") end
    end
    if not job and queue[1] then
      local q = table.remove(queue, 1)
      q.at = pos(q.ped)
      start(q)
    end
    if not job and #queue == 0 and #riders == 0 and #bound == 0 and timer then vh.cancel(timer); timer = nil end
  end

  -- ---------------------------------------------------------------- the events
  function F.ready(v)
    if type(v) ~= "table" or type(v.who) ~= "string" or known(v.who) then return end
    local j = {who = v.who, from = tostring(v.from or "a mod"):sub(1, 40), mine = v.mine == true, loose = v.loose == true, asked = vh.ticks()}
    local no = whyNot()
    if no then return refuse(j, no) end
    j.ped = v.ped or find(j.who)
    if not alive(j.ped) then return refuse(j, "they are gone") end
    if not j.mine and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", j.ped) then return refuse(j, "they belong to somebody else") end
    if carOf(j.ped) then return refuse(j, "they sit in a vehicle") end
    j.at = pos(j.ped)
    if job then
      if #queue >= QUEUE then return refuse(j, "too many are waiting for it") end
      queue[#queue + 1] = j
      tell(j, "waiting")
    else start(j) end
    clock()
    return j
  end
  function F.drop(who)
    local j, i = known(who)
    if not j then return end
    j.over = true                                -- they know: no answer
    if i then table.remove(queue, i) return end
    leave(j)
    last = "called off"
    log("patrol car for %s: called off", j.from)
    if j.unit then crews.back(j.unit) end
  end
  vh.on("suspect_ready", function(_, v) F.ready(v) end)
  vh.on("suspect_drop", function(_, v) if type(v) == "table" then F.drop(v.who) end end)

  -- ---------------------------------------------------------------- the row that tries it, and the release test (menu/pickup_probe.inc)
  local function endProbe()
    local p = probe
    probe = nil
    if not p then return end
    if there(p) then setDown(p, F.stopping); free(p); vh.release(p) end
  end
  function F.test()
    local why = probe and "One is being fetched already" or job and "The car is on its way to somebody" or whyNot()
    if why then return H.say(why) end
    local me = crews.me()
    local at, h = pos(me), n("ENTITY::GET_ENTITY_HEADING", me)
    local key = vh.find_model(CIVILIAN)
    vh.after(0, function()
      local p = key and vh.spawn_ped(key, {x = at.x - math.sin(h) * 5, y = at.y + math.cos(h) * 5, z = at.z + 0.3}, h + math.pi)
      if not p then return H.say("nobody can be placed: SETTINGS > Labs > experimental spawning is off") end
      if probe then return vh.delete(p) end
      probe = p
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", p, true, true)
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
      n("TASK::TASK_HANDS_UP", p, 60000, me, -1, 0)
      F.ready({who = tostring(p), from = "the test", mine = true, ped = p})
    end)
  end
  vh.on("suspect_state", function(_, v)          -- the test's own person: nobody else looks after them
    if type(v) ~= "table" or not probe or v.who ~= tostring(probe) then return end
    if v.state == "taken" then vh.release(probe); probe = nil
    elseif v.state == "refused" then endProbe(); H.say("the patrol car did not come: " .. tostring(v.text)) end
  end)
  vh.on("patrol_test", function() F.test() end)
  vh.on("patrol_test_end", function() F.stop() end)

  function F.busy() return job ~= nil or #queue > 0 end
  function F.text(distText)                      -- for the page
    if not job then return last or "not called" end
    local u = job.unit
    local more = #queue > 0 and ", " .. #queue .. " waiting" or ""
    if job.over then return "drives off" .. more end
    if job.state == "here" then return "takes them along" .. more end
    if job.state == "near" then return "the officer gets out" .. more end
    return "on its way" .. (u and u.far and ", " .. distText(u.far) or "") .. more
  end
  function F.stop(why)                           -- everything back at once
    F.stopping = true
    for i = #queue, 1, -1 do refuse(queue[i], why or "called off"); queue[i] = nil end
    local j = job
    if j then
      if j.unit then crews.over(j.unit, why or "called off") end
      job = nil
    end
    for i = #riders, 1, -1 do setDown(riders[i].ped, true); free(riders[i].ped); riders[i] = nil end
    bound = {}                                   -- they have heard "refused": whoever asked lets them go (arrest.lua)
    endProbe()
    if timer then vh.cancel(timer); timer = nil end
    F.stopping = false
  end
  return F
end

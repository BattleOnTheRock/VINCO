-- Police Supremacy, on the beat: officers with names who know you again in their district, a checkpoint at night, and police who
-- also go after others. The checkpoint and the chase have not been seen in the game: both are off until you switch them on, look
-- at what became of each step and say it in the log.

return function(vh, H, S)
  local n, there, dead, pos, dist, carOf, sees, cfg = H.n, H.there, H.dead, H.pos, H.dist, H.carOf, H.sees, H.cfg
  local B = {}
  local function log(...) H.log(string.format(...)) end

  -- ---------------------------------------------------------------- names
  -- An officer is a look in a district: the same model in the same part of town has the same name.
  local NAMES = {"Alvarez", "Boone", "Castillo", "Dawson", "Ellis", "Fuentes", "Grady", "Hollis", "Ibarra", "Jessup", "Kessler", "Lamar", "Mercado", "Nolan", "Ortega", "Pruitt",
                 "Quinn", "Rourke", "Salinas", "Tate", "Urbina", "Vance", "Whitlow", "Yates"}
  local faces = vh.store.get("officers", {})
  if type(faces) ~= "table" then faces = {} end
  local function keyOf(cop) return H.area() .. "|" .. tostring(vh.model_name(vh.model_key(cop)) or "officer") end
  -- They know a face, not a household: what Jason did is not held against Lucia. The officer has one name for both, and under it what
  -- each of them was to him ({name, jason = {name, met, bad}, lucia = ...}). The ones written before the two were told apart ({name, met,
  -- bad}) go to whoever is played first after that, as the record did.
  local function who() return H.who and H.who() or "you" end
  local function mine(f, w)
    if type(f[w]) ~= "table" then
      f[w] = {name = f.name, met = tonumber(f.met) or 0, bad = tonumber(f.bad) or 0}
      f.met, f.bad = nil, nil
    end
    return f[w]
  end
  local first = vh.store.get("officers.first", nil)
  local function sorted(w)                       -- once: the old ones are theirs
    if first then return end
    first = w
    for _, f in pairs(faces) do if type(f) == "table" and f.met ~= nil then mine(f, w) end end
    vh.store.set("officers.first", w)
    vh.store.set("officers", faces)
  end
  function B.officer(cop)                        -- {name, met, bad}: met before, and how often you came off badly
    if not cop or not there(cop) then return nil end
    local key, w = keyOf(cop), who()
    sorted(w)
    local f = faces[key]
    if type(f) ~= "table" then
      local c = 0
      for _ in pairs(faces) do c = c + 1 end
      if c >= 60 then faces, c = {}, 0 end
      f = {name = NAMES[c % #NAMES + 1]}
      faces[key] = f
    end
    return mine(f, w)
  end
  function B.meet(cop)
    local f = B.officer(cop)
    if not f then return nil end
    f.met = (tonumber(f.met) or 0) + 1
    vh.store.set("officers", faces)
    return f, f.met > 1 and (tonumber(f.bad) or 0) > 0
  end
  function B.angry(f, cop)                       -- a fine, or you drove off: they remember that
    if not f then return end
    f.bad = (tonumber(f.bad) or 0) + 1
    vh.store.set("officers", faces)
    if f.bad == 1 and cop and there(cop) then
      local key = vh.model_key(cop)
      vh.emit("known_add", {from = H.id, who = tostring(cop), name = "Officer " .. f.name, model = math.type(key) == "integer" and string.format("0x%X", key) or nil, note = "stopped you in " .. H.area()})
    end
  end
  function B.kind(f)                             -- you helped them: one thing less they hold against you
    if not f then return end
    f.met, f.bad = (tonumber(f.met) or 0) + 1, math.max(0, (tonumber(f.bad) or 0) - 1)
    vh.store.set("officers", faces)
  end
  function B.names()
    local c, w = 0, who()
    for _, f in pairs(faces) do
      local v = type(f) == "table" and (type(f[w]) == "table" and f[w] or first == nil and f) or nil      -- not sorted yet: nobody else was there
      if v and (tonumber(v.bad) or 0) > 0 then c = c + 1 end
    end
    return c
  end

  -- ---------------------------------------------------------------- more police, when the town meeting wanted it
  local rule                                     -- the last day of it
  vh.on("town_rule", function(_, v) if type(v) == "table" then rule = v.id == "patrols" and tonumber(v.till) or nil end end)
  vh.on("town_rule_ask", function() vh.emit("town_rule_obey", {from = H.id, ids = {"patrols"}}) end)
  vh.after(2500, function() vh.emit("town_rule_ask", {}) end)
  function B.patrols() return rule ~= nil and S.day() <= rule end      -- twice as many checks, and a stolen car is found more often

  -- ---------------------------------------------------------------- the checkpoint
  local OFFICERS = {"s_m_x_vb_policeambient_00", "s_f_x_vb_policeambient_00", "s_m_x_ca_policeambient_00", "s_f_x_ca_policeambient_00"}
  local CONES = {"prop_am_roadcone_light_01a", "prop_am_roadcone_01a"}
  local AHEAD, NEAR, CHECK = 185, 110, 28        -- metres: where it is put up; where the officers come; where you are waved out
  local cp                                       -- {at, h, people, set, min, checked, turned, since, mark}
  local nextTry = 0
  function B.checkpoint() return cp end
  function B.mine(cop) for _, q in ipairs(cp and cp.people or {}) do if q.ped == cop then return q end end end
  function B.again(cop) local q = B.mine(cop); if q and not q.over then S.pose(cop, "police") end end
  function B.strike(why)
    if not cp then return end
    local c = cp
    cp = nil
    for _, q in ipairs(c.people) do S.leave(q, "over") end
    S.strike(c.set)
    if c.mark then vh.marker_remove(c.mark) end
    log("checkpoint over: %s (checked %s, turned round %s)", why, tostring(c.checked == true), tostring(c.turned == true))
  end
  -- Ahead of you on your road. Answers nil and why when it cannot be put up.
  function B.build(test)
    if cp then return nil, "there is one already" end
    local ped = S.me()
    local car = ped and carOf(ped)
    if not car then return nil, "sit in a car first" end
    if S.room() < 2 then return nil, "too many people of the mods are around" end
    local h, p = n("ENTITY::GET_ENTITY_HEADING", car) or 0, pos(ped)
    local r, deg = vh.road_near({x = p.x - math.sin(h) * AHEAD, y = p.y + math.cos(h) * AHEAD, z = p.z})
    local d = r and S.far(r, p)
    if not d or d < 120 or d > 199 then return nil, "no road straight ahead" end
    local way = math.rad(deg or 0)
    if math.cos(way - h) < 0 then way = way + math.pi end      -- the way you drive
    cp = {at = {x = r.x, y = r.y, z = r.z}, h = way, people = {}, min = d, since = vh.ticks(), test = test}
    cp.mark = vh.marker_add(cp.at, "objective")
    if cp.mark then vh.marker_colour(cp.mark, "light_blue") end
    if not test then S.called() end
    log("checkpoint at %.0f, %.0f, %.0f m ahead", r.x, r.y, d)
    vh.after(100, function()
      local c = cp
      if not c then return end
      local list = {}
      for i = 0, 3 do                            -- lamps along the right edge, one every four metres
        local along, side = -6 + i * 4, 3.2
        list[#list + 1] = {model = CONES, at = {x = c.at.x - math.sin(way) * along + math.cos(way) * side, y = c.at.y + math.cos(way) * along + math.sin(way) * side, z = c.at.z}}
      end
      c.set = S.things(list)
      log("checkpoint: %d of 4 lamps stand", c.set and #c.set or 0)
    end)
    return cp
  end
  local function crew(c)                         -- the officers, one by one, once you are near enough for them to stay
    if c.coming or #c.people >= 2 then return end
    c.coming = true
    vh.after(50, function()
      for i = 1, 2 do
        if cp ~= c then return end
        local side, along = 4.6, i == 1 and -7 or 5
        local at = {x = c.at.x - math.sin(c.h) * along + math.cos(c.h) * side, y = c.at.y + math.cos(c.h) * along + math.sin(c.h) * side, z = c.at.z}
        local q, why = S.person{model = OFFICERS, at = at, heading = c.h + math.pi, pose = i == 1 and "flagger" or "police"}
        if q then c.people[#c.people + 1] = q else log("checkpoint: officer %d did not come: %s", i, tostring(why)) end
        vh.wait(400)
      end
      log("checkpoint: %d officers stand there", #c.people)
      c.coming = false
    end)
  end
  local function tickCheckpoint(now)
    if not cp then
      if not cfg.checkpoint or now < nextTry then return end
      nextTry = now + 20000
      local hour = S.hour()
      local ped = S.me()
      if (hour >= 22 or hour < 5) and ped and carOf(ped) and not H.busy() and S.mayCall() and math.random(100) <= 10 and B.build() then nextTry = now + 2700000 end      -- one in 45 minutes: it was two in every short night
      return
    end
    local c, ped = cp, S.me()
    if not ped or vh.has("mission") and vh.mission() == true then return B.strike("a mission, or you are gone") end
    local p = pos(ped)
    local d = S.far(p, c.at)
    if d < NEAR then crew(c) end
    c.min = math.min(c.min, d)
    if now - c.since > 480000 or d > 400 or c.checked and d > 150 then return B.strike(c.checked and "you are through" or "you are far away") end
    if c.checked or H.busy() then return end
    local car = carOf(ped)
    if car and d < CHECK and c.people[1] and there(c.people[1].ped) then
      c.checked = true
      return H.pull(c.people[1].ped, "a checkpoint")
    end
    if not c.turned and car and c.min < 130 and d > c.min + 45 then
      c.turned, c.checked = true, true
      log("you turned round %.0f m before the checkpoint", c.min)
      vh.notify("Police: they saw you turn round before the checkpoint")
      H.suspect(180000)
    end
  end

  -- ---------------------------------------------------------------- they also go after others
  local hunt, misses, nextHunt = nil, 0, 0       -- hunt: {cop, copCar, driver, car, since, first, state}
  local function wander(p, car) if p and there(p) and not dead(p) and car and there(car) and carOf(p) == car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", p, car, 15.0, 786603, false) end end
  function B.hunt() return hunt end
  function B.giveUp(why)
    if not hunt then return end
    local h = hunt
    hunt = nil
    nextHunt = vh.ticks() + 60000
    if h.state == "halt" and there(h.car) then n("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", h.car) end
    wander(h.cop, h.copCar)
    wander(h.driver, h.car)
    log("chase of somebody else over: %s", why)
  end
  local function tickHunt(now)
    if not hunt then
      if not cfg.others or misses >= 3 or now < nextHunt or H.busy() or not vh.nearby_vehicles then return end
      nextHunt = now + 1500
      local limit = (H.limit() or 27) * 1.1
      for _, v in ipairs(vh.nearby_vehicles(90, 24)) do
        local driver = there(v) and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) or nil
        if driver and driver ~= 0 and driver ~= S.me() and not H.isCop(driver) and not dead(driver) and n("ENTITY::GET_ENTITY_SPEED", v) > limit and
           not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", driver) and not (vh.has("story_person") and vh.story_person and vh.story_person(driver)) then
          for _, c in ipairs(H.cops()) do
            local copCar = there(c) and not dead(c) and carOf(c)
            if copCar and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", copCar, -1) == c and H.free(c) and dist(pos(c), pos(v)) < 70 and sees(c, v) then
              hunt = {cop = c, copCar = copCar, driver = driver, car = v, since = now, first = dist(pos(c), pos(v)), state = "chase"}
              n("TASK::TASK_VEHICLE_CHASE", c, driver, 0)
              log("an officer goes after a speeding driver, %.0f m ahead", hunt.first)
              if cfg.tell then vh.notify("Police: an officer goes after a speeding driver") end
              return
            end
          end
        end
      end
      return
    end
    local h = hunt
    if not there(h.car) or not there(h.cop) or dead(h.cop) or not there(h.driver) or dead(h.driver) then return B.giveUp("one of them is gone") end
    local d = dist(pos(h.cop), pos(h.car))
    if h.state == "chase" then
      if now - h.since > 12000 and (n("ENTITY::GET_ENTITY_SPEED", h.copCar) or 0) < 1 or d > 160 then
        misses = misses + 1
        return B.giveUp(string.format("the officer did not follow (%d of 3), %.0f m", misses, d))
      end
      if d < 25 and now - h.since > 6000 then
        h.state, h.till = "halt", now + 12000
        n("VEHICLE::BRING_VEHICLE_TO_HALT", h.car, 10.0, 10, false, false)
        log("the driver is stopped, %.0f s after it began, %.0f m between them", (now - h.since) / 1000, d)
      elseif now - h.since > 60000 then return B.giveUp("the driver got away") end
    elseif now > h.till then
      B.giveUp("a ticket for the driver")
      if cfg.tell then vh.notify("Police: the driver got a ticket") end
    end
  end

  function B.tick(now) tickCheckpoint(now); tickHunt(now) end
  function B.stop(why) B.strike(why); B.giveUp(why) end
  -- After a load, a death or a change of the character. Only a load brings another world: the mark on the map, a car that was brought to a
  -- halt and an officer who chases are still there after the other two, so everything is given back as at any other end.
  function B.reset() B.strike("a new start"); B.giveUp("a new start") end
  return B
end

-- Storm season, the city before and after: what a storm does to the streets around you. Five switches, all off, in testing: nobody has seen it in the
-- game yet.
--   hurry      with the warning and in the storm ordinary passers-by near you hurry home: six at a time, two more every four seconds. Never people of
--              the story, the police, people in cars, indoors or in a posture of the game, or somebody a script holds. After 40 s they walk on as before
--   empty      fewer people who stand and sit about, fewer cars (the functions for one frame, so nothing is left behind when it ends). City rhythm and
--              City traffic set the same ones: while City rhythm runs it is its own, and the cars are City traffic's while its rush hour is on ("rush_hour")
--   litter     afterwards: branches and rubbish beside the road, 40 to 90 m from you, two spots at a time
--   lane       afterwards: one lane closed once, with barriers and cones at the kerb. Stand before it in a car for eight seconds and it is gone
--   sweepers   one or two neighbours clear up at such a spot. "Help them" is no paid job (that is "Clean up after the storm")
-- Never in a mission. All of it goes when its switch goes off, the phase ends, a save is loaded or the mod stops.
-- H: {S, st = function, cfg = function, save, log, around = function(far, spread), busy, drill = functions, doWork}
return function(vh, H)
  local S, C = H.S, {}
  local MOST, EACH, RANGE, HOME = 6, 2, 35, 40000      -- people at a time, new ones at a look, m, ms until they walk on
  local GONE, LITTER = 140, 2                     -- m; spots with litter at a time
  local WANDER, GO = "TASK::TASK_WANDER_STANDARD", "TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS"
  local runners, sent = {}, {}                    -- {ped, at}; who was sent, and until when they are left alone
  local spots, thin = {}, nil                     -- {kind, at, way, set, people, clean, over}; {people, cars}: the factors now
  local nextLook, nextSpot, nextWord, turn, laneDone = 0, 0, 0, 0, false
  C.went = 0
  local function n(name, ...) return vh.native(name, ...) end
  local function tr(t) return vh.translate and vh.translate(t) or t end
  local function runs(part) return vh.better ~= nil and vh.better.running(part) == true end
  local rushAt = -1e9                             -- City traffic says every 5 s whether its rush hour is on: only then the cars are its own
  vh.on("rush_hour", function(_, v) rushAt = type(v) == "table" and v.on == true and vh.ticks() or -1e9 end)
  local function rush() return vh.ticks() - rushAt < 15000 and runs("city-traffic") end
  local function quiet() return not vh.has("mission") or vh.mission() == false end      -- nil: it cannot be told, so nothing happens
  local function inside(e) return (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", e) or 0) ~= 0 end

  -- ---------------------------------------------------------------- hurrying home
  local NOT = {"police", "cop", "swat", "sheriff", "guard", "security", "medic", "fire", "^g_", "^cs", "^player"}
  local function ordinary(p, here)
    if not S.alive(p) or S.car(p) or S.taken(p) then return false end
    local d = S.far(S.pos(p), here)
    if d < 4 or d > RANGE then return false end
    local name = string.lower(vh.model_name(vh.model_key(p) or 0) or "")
    if name == "" then return false end
    for _, word in ipairs(NOT) do if name:find(word) then return false end end
    return n("PED::IS_PED_HUMAN", p) == true and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) and not (vh.has("story_person") and vh.story_person(p)) and
      not n("PED::IS_PED_USING_ANY_SCENARIO", p, false) and not n("PED::IS_PED_FLEEING", p) and not n("PED::IS_PED_IN_COMBAT", p, S.me()) and not inside(p)
  end
  local function back(r)                          -- they walk on as the game had them
    if not S.alive(r.ped) or S.car(r.ped) or S.taken(r.ped) or n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", r.ped) or n("PED::IS_PED_FLEEING", r.ped) or n("PED::IS_PED_IN_COMBAT", r.ped, S.me()) then return end
    n(WANDER, r.ped, 10.0, 0)
  end
  local function word(p)                          -- only a line that somebody has heard in this game
    if not vh.has("say") or not vh.has("lines") or vh.ticks() < nextWord then return end
    local heard = {}
    for _, l in ipairs(vh.lines()) do if l.heard then heard[l.say] = true end end
    for _, line in ipairs({"scared", "bye"}) do
      if heard[line] then nextWord = vh.ticks() + 25000 return vh.say(p, line) end
    end
  end
  function C.hurry(now)                           -- one look round
    local me = S.me()
    if not me or inside(me) then return 0 end
    local here, new = S.pos(me), 0
    for key, till in pairs(sent) do if now > till then sent[key] = nil end end
    for _, p in ipairs(vh.nearby_people(RANGE, 24)) do
      if new >= EACH or #runners >= MOST then break end
      local key = tostring(p)
      if not sent[key] and ordinary(p, here) then
        local at = S.pos(p)
        local d = math.max(1, S.far(at, here))
        local goal = {x = at.x + (at.x - here.x) / d * 90, y = at.y + (at.y - here.y) / d * 90, z = at.z}
        local r = vh.road_near(goal)
        if r then goal = {x = r.x, y = r.y, z = r.z} end
        turn, new, C.went = turn + 1, new + 1, C.went + 1
        n(GO, p, goal, (H.st().phase == "storm" or turn % 2 == 0) and 2.0 or 1.5, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
        sent[key], runners[#runners + 1] = now + 180000, {ped = p, at = now}
        if d < 15 then word(p) end
      end
    end
    if new > 0 then H.log("%d more hurry home, %d now", new, #runners) end
    return new
  end
  local function onTheWay(now)
    local here = S.pos(S.me())
    for i = #runners, 1, -1 do
      local r = runners[i]
      if not S.alive(r.ped) or now - r.at > HOME or S.far(S.pos(r.ped), here) > 100 then table.remove(runners, i) back(r) end
    end
  end
  local function halt() for i = #runners, 1, -1 do back(runners[i]) runners[i] = nil end end

  -- ---------------------------------------------------------------- emptier streets
  local function factors(phase)
    local hour = S.hour()
    local dark = hour >= 19 or hour < 7           -- then there are few anyway: never more than City rhythm would leave
    local people = phase == "storm" and (dark and 0.15 or 0.25) or dark and 0.25 or 0.5
    local cars = phase == "storm" and (dark and 0.3 or 0.4) or dark and 0.4 or 0.7
    local rhythm = runs("city-rhythm")
    return {people = not rhythm and people or nil, cars = not rhythm and not rush() and cars or nil}
  end
  function C.frame()
    if not thin then return end
    if thin.people then n("PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME", thin.people) end
    if thin.cars then
      n("VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", thin.cars)
      n("VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", thin.cars)
    end
  end
  function C.thin() return thin end

  -- ---------------------------------------------------------------- what lies in the streets
  -- {model, m along the road, m away from it, degrees}
  local SETS = {
    litter = {
      {{"prop_am_palm_frond_01a", 0, 0.3, 20}, {"prop_am_rub_debris_01a", 1.6, 0.8, 0}, {"prop_am_rub_cardboard_01a", -1.3, 0.6, 60}, {"prop_am_rub_cardboard_flat_01a", 2.7, 0.1, 110}, {"veg_debris_branch_med_01", -2.6, 0.9, 80}},
      {{"veg_debris_palm_frond_01", 0, 0.5, 100}, {"prop_am_rub_debris_02a", -1.7, 0.7, 30}, {"prop_am_rub_cardboard_02a", 1.4, 0.2, 10}, {"prop_am_palm_frond_01a", 2.8, 0.9, 150}, {"prop_am_rub_cardboard_flat_02a", -2.9, 0.3, 45}},
    },
    lane = {{{"prop_am_barrier_plastic_01a", 0, -0.9, 0}, {"prop_am_barrier_plastic_01a", 0, 0.9, 0}, {"prop_am_roadcone_01a", -3, -1.2, 0}, {"prop_am_roadcone_01a", -6, 0, 0}, {"prop_am_roadcone_01a", -9, 1.2, 0},
      {"prop_am_palm_frond_01a", 3, 0.3, 70}, {"prop_am_rub_debris_01a", 5, 0.6, 20}}},
  }
  C.sets = SETS
  function C.spots() return spots end
  -- Beside the road at a point of it: the way out, and which side. A wide road has further lanes there, so it is asked again further out.
  function C.beside(r, way)
    for _, side in ipairs({1, -1}) do
      local out = {x = math.cos(way) * side, y = math.sin(way) * side}
      for _, off in ipairs({5.5, 8.5, 11.5}) do
        local p = {x = r.x + out.x * off, y = r.y + out.y * off, z = r.z}
        local q = vh.road_near(p)
        if q and S.far(q, p) >= 4.5 then return p, out, side end
      end
    end
  end
  local function settle(s)                        -- onto the ground; what fell off a bridge or into a ditch is taken away
    for i = #(s.set or {}), 1, -1 do
      local e = s.set[i]
      if S.there(e) then
        n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true)
        if math.abs(S.pos(e).z - s.at.z) > 1.5 then table.remove(s.set, i) vh.delete(e) end
      else table.remove(s.set, i) end
    end
  end
  local function drop(s, how)
    if s.over then return end
    s.over = true
    for i = #spots, 1, -1 do if spots[i] == s then table.remove(spots, i) end end
    S.strike(s.set)
    for i = #s.people, 1, -1 do S.leave(s.people[i], "the street", how) end
  end
  function C.put(kind, r, way)                    -- r: a point of a road, way: its direction in radians. Answers the spot, or nil
    local at, out, side = C.beside(r, way)
    if not at then return nil end
    if kind == "lane" then at = {x = at.x - out.x * 3.3, y = at.y - out.y * 3.3, z = at.z} end      -- the lane at the kerb, the others stay free
    turn = turn + 1
    local s = {kind = kind, at = at, way = way, people = {}}
    spots[#spots + 1] = s
    vh.after(0, function()                        -- the game makes one after the other
      if s.over then return end
      local list, wanted = {}, SETS[kind][turn % #SETS[kind] + 1]
      local along = {x = -math.sin(way) * side, y = math.cos(way) * side}      -- as the cars on this side drive
      for i, t in ipairs(wanted) do list[i] = {model = t[1], at = {x = at.x + along.x * t[2] + out.x * t[3], y = at.y + along.y * t[2] + out.y * t[3], z = at.z + 0.1}, heading = way + math.rad(t[4])} end
      local set = S.things(list)
      if s.over then return S.strike(set) end
      s.set = set or {}
      settle(s)
      H.log("%s: %d of %d stand, %.0f m away", kind, #s.set, #list, S.me() and S.far(at, S.pos(S.me())) or 0)
      if #s.set == 0 then return drop(s) end
      if kind == "lane" then
        local road = vh.has("street") and vh.street(at)
        vh.note{kind = "info", title = "One lane is closed", text = tr("The storm left branches on the road. Drive round them") .. (road and ": " .. road or ""), seconds = 8}
      end
    end)
    return s
  end
  local function find(kind)                       -- a place 40 to 90 m from you, better one that you do not see
    local me = S.me()
    if inside(me) or (n("ENTITY::GET_ENTITY_SPEED", S.car(me) or me) or 0) > 15 then return end
    local here, best = S.pos(me), nil
    for _ = 1, 3 do
      local r = H.around(65, 25)
      local ok = r and math.abs(r.z - here.z) < 15
      for _, s in ipairs(spots) do if ok and S.far(s.at, r) < 50 then ok = false end end
      if ok and not S.seen(r) then best = r break end
      if ok and S.far(r, here) > 55 then best = best or r end
    end
    if not best then return end
    local r, degrees = vh.road_near(best)
    return r and C.put(kind, r, math.rad(degrees or 0))
  end

  -- ---------------------------------------------------------------- the neighbours
  local function thanks(s)
    if s.over or s.clean then return end
    s.clean = true
    for _, e in ipairs(s.set or {}) do if S.there(e) then vh.delete(e) end end
    S.strike(s.set)
    s.set = {}
    vh.notify("The street is clear again. Thank you!")
    H.log("a spot cleared together with %d neighbours", #s.people)
    if s.people[1] and vh.has("say") then vh.say(s.people[1].ped, "thanks") end
    if not H.drill() then
      S.deed("storm_help", {points = 2, seen = "witness"})
      vh.emit("calm", {by = 0.1})
      vh.emit("diary_line", {from = "storm", text = "Cleared the street with the neighbours after the storm"})
      local st = H.st()
      st.helped = (tonumber(st.helped) or 0) + 1
      H.save()
    end
    vh.after(4000, function() for i = #s.people, 1, -1 do S.leave(s.people[i], "clean") end end)
  end
  local function help(s)
    if s.clean or s.over or H.busy() then return vh.notify("Not now") end
    H.doWork("Clearing up together", 8, "sweep", function() thanks(s) end)
  end
  local function neighbour(s, along)
    local look = S.passer()
    if not look then return end
    local x, y = -math.sin(s.way) * along, math.cos(s.way) * along
    local q = S.person{model = look, at = {x = s.at.x + x, y = s.at.y + y, z = s.at.z}, heading = s.way + (along > 0 and math.pi or 0), pose = "sweep", name = "A neighbour", stay = 900000, far = GONE,
      gone = function(_, o) for i = #s.people, 1, -1 do if s.people[i] == o then table.remove(s.people, i) end end end}
    if not q then return end
    if s.over then S.leave(q, "the street") return end
    s.people[#s.people + 1] = q
    return q
  end
  function C.invite(s)                            -- one, and a second one when others still have room, too
    s.tried = true
    vh.after(0, function()
      if s.over or S.room() == 0 or not neighbour(s, 4) then return end
      if S.room() >= 2 then neighbour(s, -4) end
      H.log("%d neighbours clear up", #s.people)
    end)
  end
  local function lookAfter(s, now, me, here)      -- one spot, once a second
    local cfg, d = H.cfg(), S.far(s.at, here)
    if d > GONE or s.kind == "litter" and not cfg.litter or s.kind == "lane" and not cfg.lane then return drop(s) end
    if not s.set then return end
    if d < 40 and not s.near then s.near = true if not s.clean then settle(s) end end      -- by now the ground there is loaded for certain
    if s.kind == "lane" then
      local car = S.car(me)
      if not car or d > 14 or (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 1 then s.stands = nil
      else
        s.stands = s.stands or now
        if now - s.stands > 8000 then H.log("you stand before the closed lane: taken away") for _, e in ipairs(s.set) do if S.there(e) then vh.delete(e) end end drop(s) end
      end
      return
    end
    if not cfg.sweepers then for i = #s.people, 1, -1 do S.leave(s.people[i], "switched off") end return end
    if not s.tried and not s.clean then
      local hour, other = S.hour(), false
      for _, o in ipairs(spots) do if o ~= s and #o.people > 0 then other = true end end
      if hour >= 7 and hour < 21 and not other and not H.busy() and S.free() and S.room() > 0 and (d > 45 or not S.seen(s.at)) then C.invite(s) end
    end
    local q = s.people[1]
    local want = q ~= nil and not s.clean and not H.busy()
    if s.offered and (not want or s.offered ~= q) then if not s.offered.over then S.offer(s.offered, nil) end s.offered = nil end
    if want and not s.offered then s.offered = q S.offer(q, "Help them", function() help(s) end, nil, 3) end
  end

  -- ---------------------------------------------------------------- once a second
  function C.clear(how)
    halt()
    thin = nil
    for i = #spots, 1, -1 do drop(spots[i], how) end
  end
  function C.tick(now)
    local me, cfg = S.me(), H.cfg()
    local phase = me and S.alive(me) and cfg.on and quiet() and H.st().phase or nil
    if phase ~= "after" then laneDone = false end
    if not phase then if thin or #runners + #spots > 0 then C.clear() end return end
    local bad = phase == "warned" or phase == "storm"
    thin = bad and cfg.empty and factors(phase) or nil
    if #runners > 0 then if bad and cfg.hurry then onTheWay(now) else halt() end end
    if bad then
      for i = #spots, 1, -1 do drop(spots[i]) end
      if cfg.hurry and now >= nextLook then nextLook = now + 4000 C.hurry(now) end
      return
    end
    local here, litter, lane, building = S.pos(me), 0, false, false
    for i = #spots, 1, -1 do if spots[i] then lookAfter(spots[i], now, me, here) end end
    for _, s in ipairs(spots) do
      if s.kind == "lane" then lane = true else litter = litter + 1 end
      if not s.set then building = true end
    end
    if building or now < nextSpot or not (cfg.litter or cfg.lane) then return end
    nextSpot = now + 5000
    if cfg.litter and litter < LITTER then find("litter")
    elseif cfg.lane and not lane and not laneDone and find("lane") then laneDone = true end
  end
  function C.text()
    local people, stand = 0, 0
    for _, s in ipairs(spots) do people = people + #s.people if not s.clean then stand = stand + 1 end end
    if #runners > 0 then return "People hurrying home: " .. #runners end
    if stand + people > 0 then return "Places to clear: " .. stand .. ", neighbours: " .. people end
    return thin and "emptier than usual" or "as always"
  end
  return C
end

-- Police duty in the real game, on a road (docs/mod-tests.md, questions 857 to 864): the measurements N2 to N6 of the order for the police, the
-- half roadblock with ordinary traffic, and the vehicle check. Each case brings its own car and driver, judges by places, tyres and speeds, puts
-- everything back and waits for nobody. test.lua runs it with (T, C). Strangers are only looked at; the one case that leads them past says so.
return function(T, C)
  local K = load(vh.read_file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  local n = K.n
  local OFFICERS = 0xA49E591C                     -- the game's group COP
  local function P() return T.need("H").spikes.P end
  local function speed(e) return n("ENTITY::GET_ENTITY_SPEED", e) or 0 end
  local function heading(e) return n("ENTITY::GET_ENTITY_HEADING", e) or 0 end
  local function copy(place) local o = {} for k, v in pairs(place) do o[k] = v end o.set, o.over = nil, nil return o end
  local function later(fn, ms)                    -- in a timer of its own, as the mod does it, because vh.wait works only there
    local done, a, b = false, nil, nil
    vh.after(0, function() a, b = fn() done = true end)
    T.till(ms or 6000, function() return done end)
    return a, b, done
  end
  local function road(free)                       -- the nearest place on a straight road where a strip may lie
    local p, why = K.pos(K.me()), "no road"
    for i = 0, 44 do
      local a, m = i * 2.4, 5 + i * 2.6
      local r, deg = vh.road_near({x = p.x + math.cos(a) * m, y = p.y + math.sin(a) * m, z = p.z}, 60)
      if r then
        local place, no = P().judge(r, deg or 0, P().wayOf(deg or 0), free)
        if place then return place end
        why = no
      end
      if i % 6 == 5 then T.wait(50) end
    end
    return nil, why
  end
  local function crew(at, h)                      -- a car of ours with somebody at the wheel
    local car = K.car("sultan", at, h)
    local who = car and K.person(nil, {x = at.x + 3, y = at.y + 1, z = at.z})
    if not who then return nil end
    n("PED::SET_PED_INTO_VEHICLE", who, car, -1)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
    T.wait(300)
    return car, who
  end
  local function put(car, at, h)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", car, {x = at.x, y = at.y, z = at.z + 0.7}, false, false, false, 0.0)
    n("ENTITY::SET_ENTITY_HEADING", car, h)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
    for _, w in ipairs({0, 1, 4, 5}) do n("VEHICLE::SET_VEHICLE_TYRE_FIXED", car, w) end
  end
  local function push(car, v, ms, done)           -- drives straight on at this speed until done()
    return T.till(ms, function() if K.there(car) then n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", car, v, false) end return done() end)
  end

  local function between(now, old, new)           -- the wheels between two looks: did one of them cross the line, and did one meet the strip
    local hit, any = false, false
    for i, q in ipairs(new) do
      local off, met = P().crossed(now, old[i], q)
      if off then any, hit = true, hit or met end
    end
    return any, hit
  end
  local function empty(place, car, behind, on, moving)      -- nobody else's car on the way there; moving: those that stand do not count
    for _, v in ipairs(vh.nearby_vehicles(60, 32)) do
      if v ~= car and K.there(v) and not (moving and speed(v) < 1) then
        local q = K.pos(v)
        local along = P().of(place, q)
        if along > -behind and along < on and math.abs((q.x - place.at.x) * place.side.x + (q.y - place.at.y) * place.side.y) < 3.5 then return false end
      end
    end
    return true
  end

  -- N2. The same car over the same place: without a strip, with one as the mod lays it, and with the net alone, which
  -- bursts the tyres that go over the line: no strip lies there, else it does the work itself and the net is never seen. After a flat tyre the next drive
  -- gets a new car, for the old one drove up to five metres beside it although it was repaired. A drive counts when no tyre was flat before the line and the middle of the
  -- car crossed it less than 1.2 m beside the middle of the strip. Up to four such drives each.
  K.real("for real: the strip, four drives without and four with", function()
    local place, why = road()
    if not place then return T.skip("a strip", "no straight road near: " .. tostring(why)) end
    local p, way = P(), place.way
    place.strips = 1
    local h = math.atan(-way.x, way.y)
    local from = p.plus(place.at, way, -15)
    local car, who = crew(from, h) if not who then return T.skip("a strip", "no car or nobody could be placed") end
    local groups = {
      {name = "without", lay = function() return true end}, {name = "as the mod lays it, no help", lay = function(now) return p.lay(now) end},
      {name = "the net alone, no strip", lay = function(now) now.set, now.since = {}, vh.ticks() p.watch(now, {car}) return true end}}
    for _, g in ipairs(groups) do g.valid, g.flat, g.words = 0, 0, {} end
    local picture, bent, ends = false, false, vh.ticks() + 150000
    for round = 1, 7 do
      for _, g in ipairs(groups) do
        if g.valid < 4 and vh.ticks() < ends then
          local now = copy(place)
          if bent then
            if K.there(who) then vh.delete(who) end if K.there(car) then vh.delete(car) end T.wait(300)
            local new, driver = crew(from, h) if not driver then return T.skip("a strip", "no second car or nobody could be placed") end
            car, who, bent = new, driver, false
          end
          n("VEHICLE::SET_VEHICLE_FIXED", car) put(car, from, h) T.wait(300)
          T.till(6000, function() return empty(place, car, 60, 30) end)
          if later(function() return g.lay(now) end) ~= true then T.fail("the strip is put down", g.name .. ", " .. round) end
          local old, off, before, lifted, nearest = p.wheels(car), nil, 0, false, 99
          push(car, 15.0, 3000, function()
            local new, q = p.wheels(car), K.pos(car)
            nearest = math.min(nearest, K.far(q, place.at))
            if not off then
              if between(place, old, new) then off = (q.x - place.at.x) * place.side.x + (q.y - place.at.y) * place.side.y else before = p.flat(car) end
            end
            old = new
            if now.set and not empty(place, car, 8, 8, true) then p.lift(now) lifted = true end      -- somebody who has nothing to do with it: this drive does not count
            return p.of(place, q) > 9
          end)
          n("VEHICLE::BRING_VEHICLE_TO_HALT", car, 8.0, 2, false, false) T.wait(900)
          local c, which = p.flat(car)
          bent = c > 0
          local why = not off and string.format("not over it (%.1f m)", nearest) or before > 0 and "flat before it" or math.abs(off) >= 1.2 and "too far beside" or lifted and "lifted" or nil
          if not why then g.valid = g.valid + 1 if c > 0 then g.flat = g.flat + 1 end end
          g.words[#g.words + 1] = string.format("%s%d flat%s%s, lifted %s", off and string.format("%.1f m beside, ", off) or "", c, c > 0 and " (" .. which .. ")" or "", why and ", does not count: " .. why or "", tostring(lifted))
          if not picture and g.valid > 0 and g ~= groups[1] then picture = true K.shot(car, "strip-drive", 3.0) end
          p.lift(now)
        end
      end
    end
    for _, g in ipairs(groups) do T.value(g.name, string.format("%d drives count, %d of them with a flat tyre; %s", g.valid, g.flat, table.concat(g.words, "; "))) end
    local plain, own, help = groups[1], groups[2], groups[3]
    if own.valid >= 3 and plain.valid >= 3 then T.game("the strip pierces by itself, at least half of the time", own.flat * 2 >= own.valid and plain.flat == 0, own.flat .. " of " .. own.valid) end
    if plain.valid < 3 or help.valid < 3 then return T.skip("the strip", "too few drives count: " .. plain.valid .. " without, " .. help.valid .. " with the net") end
    T.game("without a strip: no flat tyre", plain.flat == 0, plain.flat .. " of " .. plain.valid)
    T.game("the net alone: a flat tyre every time", help.flat == help.valid, help.flat .. " of " .. help.valid)
    -- And somebody else, who comes towards it while it lies there: it is gone before they reach it.
    local now = copy(place) put(car, p.plus(from, place.side, 30), h) T.wait(400)
    local far = p.plus(place.at, way, -75) local ground = K.floor(far.x, far.y, far.z) if ground then far.z = ground end
    local other, driver = crew(far, h) if not driver then return T.skip("a stranger", "no second car could be placed") end
    if later(function() return p.lay(now, false, {car}) end) ~= true then return T.fail("the strip is put down", "for the stranger") end
    local said, at
    push(other, 12.0, 9000, function()
      local q = K.pos(other)
      if not said then said = p.look(now, car, K.me(), vh.ticks()) if said then at = K.far(q, place.at) p.lift(now) end end
      return p.of(place, q) > 12
    end)
    p.lift(now) n("VEHICLE::BRING_VEHICLE_TO_HALT", other, 8.0, 2, false, false) T.wait(1200)
    T.game("a stranger comes: noticed, and the strip goes", said == "bystander", tostring(said) .. ", " .. K.m(at)) T.game("and none of their tyres is flat", p.flat(other) == 0, p.flat(other))
  end)

  -- N3. A driver of ours drives about, and every few seconds the road ahead is asked for a place, as in a chase: the goal behind it, and the lane they are
  -- in when it would be laid. Driven over is what a strip would feel: a wheel crosses the line within its width. Seven of ten found, five driven over.
  -- Until 2026-12-30 the strip itself was the goal, and the driver stopped 2.0 to 2.6 m before it, nine times of ten in the country.
  local function places(name)
    return function(me)
      local start, why = road() if not start then return T.skip(name, "no straight road near: " .. tostring(why)) end
      local h = math.atan(-start.way.x, start.way.y)
      local car, who = crew(start.at, h) if not who then return T.skip(name, "no car or nobody could be placed") end
      local p, tries, found, hits, words, ends = P(), 0, 0, 0, {}, vh.ticks() + 235000
      local rush, home = T.need("H").drives.rush, {at = start.at, h = h}
      local function wander() n("TASK::TASK_VEHICLE_DRIVE_WANDER", who, car, 24.0, rush, false) end
      wander() T.wait(4000)
      while tries < 10 and vh.ticks() < ends and K.alive(who) and K.there(car) do
        tries = tries + 1
        local a = heading(car) local began = vh.ticks()
        if speed(car) > 6 and K.far(K.pos(car), K.pos(me)) < 120 then home = {at = K.pos(car), h = a} home.at.z = home.at.z - 0.7 end      -- they chose this lane and this way themselves: from here they can be sent off again
        local place, no = later(function() return p.find(K.pos(car), {x = -math.sin(a), y = math.cos(a)}, {least = 100, most = 200, pause = function() vh.wait(0) end}) end)
        local took = vh.ticks() - began
        if place then
          found = found + 1
          n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", who, car, p.beyond(place), 24.0, 0, 0, rush, 4.0, 0.0)
          local near, old, over, hit, aimed, still, lane = 999, p.wheels(car), false, false, false, nil, place.middle
          T.till(28000, function()
            local q, new = K.pos(car), p.wheels(car)
            near = math.min(near, K.far(q, place.at))
            if not aimed and K.far(q, place.at) / math.max(1, speed(car)) < 5 then aimed = true p.aim(place, car) end
            local o, met = between(place, old, new) over, hit, old = over or o, hit or met, new
            if speed(car) < 1 then still = still or vh.ticks() else still = nil end
            return near < 60 and p.of(place, q) > 6 or still and vh.ticks() - still > 6000
          end)
          if hit then hits = hits + 1 end
          words[#words + 1] = string.format("%.0f m on, %d ms, %s, lane %.1f%s", place.on, took, hit and "driven over" or over and string.format("passed it %.1f m beside", near) or string.format("%s, %.1f m from it", still and "stands" or "another way", near), lane, place.middle ~= lane and string.format(" to %.1f", place.middle) or "")
          if tries <= 2 then K.shot(car, "place-" .. name:gsub("%W", "") .. tries, 3.0) end
        else words[#words + 1] = tostring(no) end
        if K.far(K.pos(car), K.pos(me)) > 220 or speed(car) < 1 then put(car, home.at, home.h) end      -- nothing is loaded far from you; and it may be stuck
        wander() T.wait(2500)
      end
      T.value(name, string.format("%d tries, %d places, %d driven over; %s", tries, found, hits, table.concat(words, "; ")))
      if tries < 5 or found == 0 then return T.skip(name, "only " .. tries .. " tries, " .. found .. " places") end
      T.game("a place in seven of ten tries", found / tries >= 0.7, found .. " of " .. tries) T.game("driven over in half of the places", hits / found >= 0.5, hits .. " of " .. found)
    end
  end
  K.real("for real: ten places in the city", places("in the city"))
  K.real("for real: ten places in the country", places("in the country"))

  -- N4. By the name of the model and by the group at once. What the rows for traffic and people in the menu stand at, no mod can read: they belong
  -- at the game's own value for this, and the answer is worth little otherwise.
  K.real("for real: how many patrols, day and night", function(me)
    local _, named = load(vh.read_file("police.lua"), "=police")()(vh)
    local hour, minute = n("CLOCK::GET_CLOCK_HOURS") or 12, n("CLOCK::GET_CLOCK_MINUTES") or 0
    T.later(function() n("CLOCK::SET_CLOCK_TIME", hour, minute, 0, false) end)
    local all = 0
    for _, t in ipairs({{"day", 13}, {"night", 1}}) do
      n("CLOCK::SET_CLOCK_TIME", t[2], 0, 0, false) T.wait(9000)
      local looks, with, folk, byName, byGroup, neither, nearest, cars, names = 0, 0, 0, {}, {}, 0, nil, {}, {}
      local to = vh.ticks() + 100000
      repeat
        looks = looks + 1
        local list, seen, some = vh.nearby_people(120, 48), {}, false
        for _, p in ipairs(list) do seen[tostring(p)] = true end
        for _, c in ipairs(vh.nearby_vehicles(120, 32)) do local d = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", c, -1) if d and d ~= 0 and not seen[tostring(d)] then list[#list + 1] = d end end
        folk = folk + #list
        for _, p in ipairs(list) do
          if p ~= me and K.there(p) then
            local key = vh.model_key(p) local name = key and vh.model_name(key) or nil
            local g = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p)
            local a, b = name ~= nil and named(name), math.type(g) == "integer" and g & 0xFFFFFFFF == OFFICERS
            if a or b then
              some = true
              local id, d = tostring(p), K.far(K.pos(p), K.pos(me))
              if a then byName[id] = true end if b then byGroup[id] = true end
              if b and not a then names[tostring(name or "no name")] = true end
              if not nearest or d < nearest then nearest = d end
              local v = n("PED::GET_VEHICLE_PED_IS_USING", p, false) if v and v ~= 0 then cars[tostring(v)] = true end
            end
          end
        end
        if some then with = with + 1 end
        T.wait(4000)
      until vh.ticks() >= to
      local function count(x) local c = 0 for _ in pairs(x) do c = c + 1 end return c end
      local extra = {} for k in pairs(names) do extra[#extra + 1] = k end
      T.value(t[1], string.format("%d looks, %d of them with an officer within 120 m, the nearest %s; by name %d, by the group %d different ones, %d cars; %.0f people a look; only by the group: %s", looks, with, K.m(nearest),
        count(byName), count(byGroup), count(cars), folk / looks, #extra > 0 and table.concat(extra, ", ", 1, math.min(6, #extra)) or "none"))
      all = all + folk
    end
    T.game("there were people to look at", all > 50, all) T.look("the patrols", "the numbers stand in the log; the rows for traffic and people have to be at the game's own value")
  end)

  -- N5. Four minutes with three stars at the wheel: does the game put police cars across the road? Your health is filled up on the way.
  K.real("for real: three stars, cars across the road", function(me)
    local p = K.pos(me) local r, deg = vh.road_near(p, 100) if not r then return T.skip("three stars", "no road near") end
    local isOfficer, level = T.need("H").isOfficer, function() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0 end
    local car = K.car("sultan", r, math.rad(deg or 0)) if not car then return T.skip("three stars", "no car could be placed") end
    local life = n("ENTITY::GET_ENTITY_HEALTH", me)
    T.later(function()
      if not K.alive(me) then return end
      n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", me, true, false)
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, p, false, false, false, 0.0) n("ENTITY::SET_ENTITY_HEALTH", me, life, nil, false, false)
    end)
    n("PED::SET_PED_INTO_VEHICLE", me, car, -1) n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false) T.wait(500)
    local function want() vh.emit("police_called", {from = "police-duty"}) n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me, 3) return T.till(3000, function() return level() >= 3 end) == true end
    if not want() then return T.skip("three stars", "the stars did not come: the row Never wanted may be on, or a part takes them away") end
    local rush = T.need("H").drives.rush
    local function go() n("TASK::TASK_VEHICLE_DRIVE_WANDER", me, car, 25.0, rush, false) end
    go()
    local ends, looks, kept, stood, across, pictures, most, way, before, slow, why = vh.ticks() + 235000, 0, 0, {}, 0, 0, 0, 0, K.pos(car), 0, "the time is over"
    while vh.ticks() < ends do
      T.wait(1500)
      if not K.alive(me) then why = "you died" break end
      if n("PED::GET_PED_IS_BEING_GRAPPLED", me) == true or n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) == true then why = "they had you" break end
      if n("PED::GET_VEHICLE_PED_IS_USING", me, false) ~= car then why = "you were out of the car" break end
      n("ENTITY::SET_ENTITY_HEALTH", me, life, nil, false, false)
      looks = looks + 1
      if level() == 3 then kept = kept + 1 elseif level() < 3 then want() end
      local at, h, now = K.pos(car), heading(car), 0
      way, before = way + K.far(at, before), at
      for _, c in ipairs(vh.nearby_vehicles(120, 32)) do
        if c ~= car and K.there(c) and speed(c) < 0.5 then
          local d = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", c, -1)
          local q = K.pos(c)
          local on = (q.x - at.x) * -math.sin(h) + (q.y - at.y) * math.cos(h)
          if on > 8 and (n("VEHICLE::IS_VEHICLE_SIREN_ON", c) == true or d and d ~= 0 and isOfficer(d)) then
            now = now + 1
            if not stood[tostring(c)] then
              local s, o = vh.road_near(q)
              local cross = s ~= nil and K.far(s, q) < 10 and math.abs(math.sin(heading(c) - math.rad(o or 0))) > 0.7
              stood[tostring(c)] = cross and "across" or "along"
              if cross then across = across + 1 if pictures < 5 then pictures = pictures + 1 K.shot(c, "across-" .. pictures, 4.0) end end
            end
          end
        end
      end
      most = math.max(most, now)
      slow = speed(car) < 2 and slow + 1 or 0
      if slow == 4 then n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", car, -6.0, false) T.wait(900) go()
      elseif slow >= 7 then slow = 0 local o, d = vh.road_near({x = at.x + 70, y = at.y + 70, z = at.z}, 100) if o then put(car, o, math.rad(d or 0)) before = K.pos(car) end go() end
    end
    local count = 0 for _ in pairs(stood) do count = count + 1 end
    T.value("three stars", string.format("%d looks, %d of them at exactly three, %.0f m driven; %d police cars stood ahead, %d of them across the road, %d at once at the most; it ended because %s", looks, kept, way, count, across, most, why))
    if looks < 60 then return T.skip("three stars", "it lasted only " .. looks * 1.5 .. " s: " .. why) end
    if across > 0 then T.look("cars across the road", pictures .. " pictures across-...: is one of them a roadblock?") else T.game("no police car stood across the road in four minutes", true) end
  end)

  -- N6. Somebody runs as a suspect does, and you run after them as fast as you can. Then they are brought down as tackle.lua does it.
  K.real("for real: catching up with somebody who runs", function(me)
    local fall, caught, words, down = T.need("H").tackle.fall, 0, {}, 0
    local home = K.pos(me)
    for i = 1, 3 do
      local at, a = K.spot(6) if not at then return T.skip("somebody who runs", "no free ground near you") end
      local who = K.person(nil, at, a - math.pi / 2) if not who then return T.skip("somebody who runs", "nobody could be placed") end
      n("ENTITY::SET_ENTITY_HEADING", me, a - math.pi / 2)
      local out = {x = at.x + math.cos(a) * 110, y = at.y + math.sin(a) * 110, z = at.z}
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS", who, out, 3.0, nil, false, 0, -1.0)
      local began, nextAt, near, fast, mine, when = vh.ticks(), 0, 99, 0, 0, nil
      T.till(14000, function()
        n("TASK::SET_PED_DESIRED_MOVE_BLEND_RATIO", who, 3.0) n("TASK::SET_PED_DESIRED_MOVE_BLEND_RATIO", me, 3.0)
        if vh.ticks() >= nextAt then nextAt = vh.ticks() + 400 local q = K.pos(who) n("TASK::TASK_GO_TO_COORD_ANY_MEANS", me, {x = q.x + math.cos(a) * 4, y = q.y + math.sin(a) * 4, z = q.z}, 3.0, nil, false, 0, -1.0) end
        local d = K.far(K.pos(me), K.pos(who))
        near, fast, mine = math.min(near, d), math.max(fast, speed(who)), math.max(mine, speed(me))
        if d < 2 and vh.ticks() - began > 1500 then when = vh.ticks() - began return true end
      end)
      words[#words + 1] = string.format("%d: they ran %.1f m/s, you %.1f, nearest %.1f m%s", i, fast, mine, near, when and string.format(", caught after %.1f s", when / 1000) or "")
      n("TASK::CLEAR_PED_TASKS", me, true, false)
      if when then
        caught = caught + 1
        local before, from = fall.life(who), K.pos(who)
        local x, no = fall.begin(who)
        if x then
          T.wait(1200) if i == 1 then K.shot(who, "brought-down") end
          local fell = vh.ticks() local up = T.till(10000, function() return fall.stands(who) end)
          local now = K.pos(who) local lost = before - fall.life(who)
          if up and lost <= 30 and now.z > from.z - 1.5 then down = down + 1 end
          words[#words] = words[#words] .. string.format("; %d life lost, %.1f m on, %s", lost, K.far(now, from), up and string.format("stands after %.1f s", (vh.ticks() - fell) / 1000 + 1.2) or "does not get up")
        else words[#words] = words[#words] .. "; not brought down: " .. tostring(no) end
      end
      vh.delete(who)
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, home, false, false, false, 0.0) T.wait(900)
    end
    T.value("three runs", table.concat(words, " | "))
    T.game("you get within two metres of somebody who runs, twice in three", caught >= 2, caught .. " of 3")
    if caught > 0 then T.game("whoever was brought down stands again, unhurt", down == caught, down .. " of " .. caught) end
  end)

  -- The half roadblock with ordinary traffic: a minute without it first, then a minute with it. Up to six drivers are led past and set free again.
  K.real("for real: half a roadblock and the traffic", function(me)
    local B, p = T.need("H").block, P()
    if B.on() or T.need("H").call() then return T.skip("a roadblock", "a call runs") end
    local place, why = road(3.8 + 3.2 - 1.66) if not place then return T.skip("a roadblock", "no road wide enough near: " .. tostring(why)) end
    local o = {c = {}, car = me, state = "build", since = vh.ticks(), guide = {}, seen = {}, place = place, shape = B.shape(place), flat = 0}
    T.later(function() B.over("the test is over", true) end)
    local way = place.way
    local function count(ms, each)                -- through, turned round, waiting at most, and the share that rolls
      local was, r, to = {}, {cars = 0, through = 0, turned = 0, wait = 0, roll = 0, looks = 0}, vh.ticks() + ms
      repeat
        if each then each() end
        local wait = 0
        for _, v in ipairs(vh.nearby_vehicles(110, 32)) do
          local d = K.there(v) and v ~= o.unit and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
          local q = d and d ~= 0 and d ~= me and K.pos(v)
          local on = q and p.of(place, q)
          if q and math.abs(on) < 75 and math.abs((q.x - place.road.x) * place.side.x + (q.y - place.road.y) * place.side.y) < 12 and math.abs(q.z - place.at.z) < 6 then
            local h, id = heading(v), tostring(v)
            local s = -math.sin(h) * way.x + math.cos(h) * way.y > 0 and 1 or -1
            local x = was[id]
            if not x then x = {s = s, on = on} was[id] = x r.cars = r.cars + 1 end
            if not x.through and x.on * on < 0 then x.through = true r.through = r.through + 1 end
            if not x.through and not x.turned and s ~= x.s then x.turned = true r.turned = r.turned + 1 end
            if speed(v) < 0.5 and s * on < 0 and math.abs(on) < 45 then wait = wait + 1 end
            r.looks = r.looks + 1 if speed(v) > 1 then r.roll = r.roll + 1 end
          end
        end
        r.wait = math.max(r.wait, wait)
        T.wait(1000)
      until vh.ticks() >= to
      r.share = r.roll / math.max(1, r.looks)
      return r
    end
    local function say(r) return string.format("%d cars, %d through, %d turned round, %d waited at the most, %.0f %% of the looks rolling", r.cars, r.through, r.turned, r.wait, r.share * 100) end
    local free = count(60000) T.value("a minute without it", say(free))
    T.set("x", o, "=block")
    local bad, built, tries, _ = nil, false, 0, nil
    while tries < 4 and o.state ~= "up" do        -- the mod itself waits six seconds for a gap in the traffic; here more than once
      tries = tries + 1
      bad, _, built = later(function() return T.need("build", "=block")(o) end, 18000)
      if not built or not bad and o.state ~= "up" then break end
      if bad then T.log("roadblock", "try " .. tries .. ": " .. tostring(bad)) T.wait(3000) end
    end
    T.value("built", string.format("%s after %d tries%s", tostring(o.state == "up"), tries, bad and ", the last one: " .. tostring(bad) or ""))
    if o.state ~= "up" then return T.skip("a roadblock", "not built: " .. tostring(bad or "it took too long")) end
    T.value("the road", string.format("%.0f m wide, %.1f m stay open, %d cones, an officer at the wheel: %s", place.wide, o.shape.free, #(o.set or {}), o.who and "yes" or "no"))
    local stands = K.pos(o.unit) K.shot(o.unit, "half-a-roadblock", 5.0)
    local guide = T.need("guide", "=block")
    local shut = count(60000, function() guide(o, vh.ticks()) end) T.value("a minute with it", say(shut)) K.shot(o.unit, "half-a-roadblock-later", -5.0)
    T.game("the patrol car stands where it was put", K.far(K.pos(o.unit), stands) < 0.5, K.m(K.far(K.pos(o.unit), stands)))
    local unit, set = o.unit, o.set
    B.over("the minute is over")
    -- What is deleted is still there in the same picture: asked in the same millisecond all six were (2026-12-30). A second is given, and the time written down.
    local from, left = vh.ticks(), 0
    T.till(1000, function() left = 0 for _, e in ipairs(set or {}) do if K.there(e) then left = left + 1 end end return left == 0 end)
    T.game("every cone is gone within a second", left == 0, left .. " left, " .. vh.ticks() - from .. " ms")
    local after = count(20000) T.value("twenty seconds after it", say(after))
    if K.there(unit) then T.game("the patrol car drives away", K.far(K.pos(unit), stands) > 5, K.m(K.far(K.pos(unit), stands))) T.later(function() if K.there(unit) and K.far(K.pos(unit), stands) < 5 then vh.delete(unit) end end) end
    if shut.cars < 3 then return T.skip("the traffic", "only " .. shut.cars .. " cars came by") end
    T.game("nobody turns round because of it", shut.turned <= free.turned, shut.turned .. " with it, " .. free.turned .. " without")
    T.game("three wait at the most", shut.wait <= math.max(3, free.wait), shut.wait) T.game("and afterwards more than 60 % roll", after.share > 0.6 or after.share >= free.share, string.format("%.0f %%", after.share * 100))
  end)

  -- Called off while they drive to it: they used to stop at the empty place for good, for that was where they had been sent. The roadblock sends on only
  -- who belongs to the call that runs. In round 6 (2026-12-30) this case had told nobody of its call: the driver got no task and stood there.
  local function callOff(H, c, me)
    local call, on = H.call, H.cfg.block ~= false
    H.call = function() return c end T.toggle("Roadblocks in a car chase", false)
    local ok, err = pcall(H.block.tick, c, c.suspect, me, 0, vh.ticks())
    H.call = call T.toggle("Roadblocks in a car chase", on)
    if not ok then error(err, 0) end
  end
  K.real("for real: a roadblock called off, they drive on", function(me)
    local H = T.need("H") local B, p = H.block, P()
    if B.on() or H.call() then return T.skip("a roadblock", "a call runs") end
    local place, why = road(3.8 + 3.2 - 1.66) if not place then return T.skip("a roadblock", "no road wide enough near: " .. tostring(why)) end
    for _, m in ipairs({place.right + 4, -place.left - 4}) do      -- you beside the road: you stood in the middle of it, and nobody drives over you
      local x, y = place.road.x + place.side.x * m, place.road.y + place.side.y * m
      local z = K.floor(x, y, place.road.z)
      if z then n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = x, y = y, z = z + 1.0}, false, false, false, 0.0) break end
    end
    local r = vh.road_near({x = place.at.x - place.way.x * 85, y = place.at.y - place.way.y * 85, z = place.at.z}, 30)
    if not r then return T.skip("a roadblock", "no road 85 m before the place") end
    local car, who = crew(r, math.atan(-place.way.x, place.way.y)) if not car then return T.skip("a roadblock", "no car could be placed") end
    local c = {car = car, suspect = who, state = "driving", started = vh.ticks()}
    local o = {c = c, car = car, state = "build", since = vh.ticks(), guide = {}, seen = {}, place = place, shape = B.shape(place), flat = 0}
    T.later(function() B.over("the test is over", true) end)
    T.set("x", o, "=block")
    local bad, built
    for _ = 1, 4 do bad, _, built = later(function() return T.need("build", "=block")(o) end, 18000) if o.state == "up" or not built then break end T.wait(2000) end
    if o.state ~= "up" then return T.skip("a roadblock", "not built: " .. tostring(bad or "it took too long")) end
    o.sent = true
    T.need("drive", "=block")(who, car, place.at, 18.0, H.drives.rush)
    if not T.till(25000, function() return p.of(place, K.pos(car)) > -45 end) then return T.skip("a roadblock", "the car did not come near it: " .. K.m(p.of(place, K.pos(car)))) end
    T.value("called off", string.format("%.0f m before it, %.0f km/h", -p.of(place, K.pos(car)), speed(car) * 3.6)) K.shot(o.unit, "roadblock-called-off", 5.0)
    local unit, stood, from = o.unit, K.pos(o.unit), K.pos(car)
    callOff(H, c, me)
    T.game("the roadblock is over", B.on() == nil)
    local way, last, still, most, left = 0, from, 0, 0, nil
    for i = 1, 50 do
      if i <= 24 and K.there(unit) then left = math.max(left or 0, K.far(K.pos(unit), stood)) end      -- far away the game takes it off the road
      T.wait(500) local q = K.there(car) and K.pos(car) if not q then break end
      way, last = way + K.far(q, last), q
      if speed(car) < 0.5 then still = still + 0.5 else still = 0 end most = math.max(most, still)
    end
    T.game("the car drives on", way > 80 and most < 15, string.format("%.0f m in 25 s, stood %.0f s at the longest, %.0f m past the place", way, most, p.of(place, last)))
    if way <= 80 then                             -- why not: somebody in front of them, or is it the driver
      local near = {} for _, v in ipairs(vh.nearby_vehicles(60, 32)) do if v ~= car and K.there(car) and K.there(v) and K.far(K.pos(v), K.pos(car)) < 12 then near[#near + 1] = string.format("%.0f m, %.0f km/h", K.far(K.pos(v), K.pos(car)), speed(v) * 3.6) end end
      T.value("cars within 12 m of it", #near > 0 and table.concat(near, "; ") or "none") K.shot(car, "roadblock-called-off-stands", 5.0)
    end
    T.game("the patrol car drives away within 12 s", (left or 0) > 5, left and K.m(left) or "it was gone at once")
    T.later(function() if K.there(unit) and K.far(K.pos(unit), stood) < 5 then vh.delete(unit) end end)
  end, function()
    if not T.rehearsal then return end
    C.town()
    local H, one = T.need("H"), {}
    one.car, one.who = C.traffic(30, 0) C.sit(one.who, one.car)
    local sent T.fake("TASK::TASK_VEHICLE_DRIVE_WANDER", function(who, car) sent = C.id(who) == C.id(one.who) and C.id(car) == C.id(one.car) end)
    local c = {car = one.car, suspect = one.who, state = "driving", started = vh.ticks()}
    local call, block = H.call, H.cfg.block
    T.set("x", {c = c, car = c.car, state = "up", sent = true, since = vh.ticks(), guide = {}, seen = {}}, "=block")
    callOff(H, c, K.me())
    T.ok("the case for the game: the driver is sent on, and the call of before is back", sent == true and H.block.on() == nil and H.call == call and H.cfg.block == block)
  end)

  -- The vehicle check with the cars of the street: ten of them, twice each. Nothing is touched.
  K.real("for real: ten cars checked, twice each", function(me)
    local H = T.need("H") local M, D = H.check, H.lookout.D
    local cars = {} T.till(20000, function() cars = vh.nearby_vehicles(120, 32) return #cars >= 10 end)
    if #cars == 0 then return T.skip("cars", "no car within 120 m") end
    local kept, same, coloured, plated, bare, other, list, took = T.get("kept", "=check"), 0, 0, 0, {}, {}, {}, 0
    local plain, made = {}, 0                      -- without a colour: why; and how often the radio named one all the same
    T.set("kept", {}, "=check") T.later(function() T.set("kept", kept or {}, "=check") end)
    table.sort(cars, function(a, b) return K.far(K.pos(a), K.pos(me)) < K.far(K.pos(b), K.pos(me)) end)
    for i = 1, math.min(10, #cars) do
      local c, clock = cars[i], os.clock and os.clock() or 0
      local k = M.of(c)
      took = took + ((os.clock and os.clock() or 0) - clock) * 1000
      if k then
        local one = M.text(k) T.wait(150) local two = M.text(M.of(c))
        if one == two then same = same + 1 end
        list[#list + 1] = one
        if k.d.colour then coloured = coloured + 1
        else                                      -- painted all over, as a delivery van, or a paint the game names no colour for: nothing is said, and nothing made up
          local paint = n("_UNNAMED::_GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY", c, vh.joaat("paint1_colour"))
          plain[#plain + 1] = string.format("%s: %s", tostring(k.d.name), math.type(paint) == "integer" and string.format("0x%08X", paint & 0xFFFFFFFF) or "no paint")
          for _, word in ipairs({"black", "white", "silver", "grey", "red", "pink", "brown", "beige", "orange", "yellow", "green", "blue", "purple"}) do
            if (" " .. one:gsub("plate[^,.]*", ""):gsub("%p", " ") .. " "):find(" " .. vh.translate(word) .. " ", 1, true) then made = made + 1 break end
          end
        end
        if k.d.plate then plated = plated + 1 elseif k.d.look then other[#other + 1] = string.format("0x%08X", k.d.look) end
        if k.d.bare then bare[#bare + 1] = tostring(k.d.name) end
        if #list <= 5 then K.shot(c, "check-" .. #list, 3.0) T.value("picture check-" .. #list, one) end
      end
    end
    T.value("ten cars", string.format("%d answered, %d with a colour, %d with words for the plate; designs without words: %s; without a plate: %s; %.2f ms for each", #list, coloured, plated, #other > 0 and table.concat(other, " ") or "none",
      #bare > 0 and table.concat(bare, ", ") or "none", took / math.max(1, #list)))
    T.value("without a colour", #plain > 0 and table.concat(plain, "; ") or "none")
    T.game("the same answer the second time", #list > 0 and same == #list, same .. " of " .. #list) T.game("a colour for half of them at least", coloured >= #list * 0.5, coloured .. " of " .. #list)
    T.game("and where the game names none, the radio says none", made == 0, made .. " of " .. #plain)
    T.look("colours and plates", "pictures check-1 to check-5 beside the words in the log")
  end, function() T.ok("no number of a plate in what the radio says", T.need("H").lookout.D.say({name = "Karin Sultan", colour = "blue", shade = "dark blue", plate = "plate with oranges", look = 12345}):find("%d") == nil) end)
end

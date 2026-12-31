-- Police duty in the real game (docs/mod-tests.md, questions 803 to 807): what only the game can answer. Each case sets itself up, measures
-- by bones and places, judges by itself, takes pictures and puts everything back. Nothing waits for a key. test.lua runs it with (T, C).
return function(T, C)
  local K = load(vh.read_file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  local n = K.n
  local COP = "s_m_x_ca_policeambient_00"
  local function pct(v) return string.format("%d %%", math.floor(v * 100 + 0.5)) end

  -- Which half of the scene is the officer is not written in the files. In "walk and turn" one of the two walks, in "one leg stand" one of
  -- the two lifts a foot: that is the tested one, and it has to be the one we call "other".
  K.real("for real: the sobriety scenes", function()
    local Z = T.need("U").steps.sober
    local at = K.spot(4) if not at then return T.skip("the sobriety scenes", "no free ground near you") end
    local two = K.spot(6) or at
    if K.far(at, two) < 1.2 then two = {x = at.x + 1.6, y = at.y, z = at.z} end
    local cop, who = K.person(COP, at), K.person(nil, two)
    if not cop or not who then return T.skip("the sobriety scenes", "nobody could be placed") end
    K.face(cop, who) K.face(who, cop)
    local vote = 0
    for _, part in ipairs({"walk", "leg", "blow"}) do
      local d = {}
      for i, p in ipairs({cop, who}) do d[i] = {ped = p, from = K.pos(p), far = 0, foot = 0, looks = 0} end
      Z.play(cop, part, true, function(ok, how, ms) d[1].ok, d[1].how, d[1].ms = ok, how, ms end) Z.play(who, part, false, function(ok, how, ms) d[2].ok, d[2].how, d[2].ms = ok, how, ms end)
      local from, shot = vh.ticks(), false
      T.till(Z.MOST + 1500, function()
        for _, x in ipairs(d) do
          if x.ok == nil then
            x.far = math.max(x.far, K.far(K.pos(x.ped), x.from))
            local l, r = K.bone(x.ped, "skel_l_foot"), K.bone(x.ped, "skel_r_foot")
            x.looks = x.looks + 1
            if l and r and math.abs(l.z - r.z) > 0.14 then x.foot = x.foot + 1 end
          end
        end
        if not shot and vh.ticks() - from > 9000 then shot = true K.shot(who, "sobriety-" .. part) end
        return d[1].ok ~= nil and d[2].ok ~= nil
      end)
      local lift = {d[1].foot / math.max(1, d[1].looks), d[2].foot / math.max(1, d[2].looks)}
      T.value(part .. ": the officer's half and the other one", string.format("walked %.1f and %.1f m, a foot in the air %s and %s, %.1f s", d[1].far, d[2].far, pct(lift[1]), pct(lift[2]), (vh.ticks() - from) / 1000))
      T.value(part .. ": how long it ran", string.format("officer %s, %.1f s; the other one %s, %.1f s; the files say %.1f s", tostring(d[1].how), (d[1].ms or 0) / 1000, tostring(d[2].how), (d[2].ms or 0) / 1000, Z.TAKES[part] / 1000))
      if d[1].ok and d[2].ok then T.game(part .. ": to its end", d[1].how == "played" and d[2].how == "played" and math.min(d[1].ms, d[2].ms) > Z.TAKES[part] * 0.85, d[1].how .. ", " .. d[2].how) end
      T.game(part .. ": the scene loads and plays for both", d[1].ok == true and d[2].ok == true, tostring(Z.bad(part) or "no answer"))
      if d[1].ok and d[2].ok then
        if part == "walk" and math.abs(d[1].far - d[2].far) > 0.5 then vote = vote + (d[2].far > d[1].far and 1 or -1) end
        if part == "leg" and math.abs(lift[1] - lift[2]) > 0.15 then vote = vote + (lift[2] > lift[1] and 1 or -1) end
      end
      for _, x in ipairs(d) do Z.stop(x.ped) n("TASK::CLEAR_PED_TASKS", x.ped, true, false) n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", x.ped, x.from, false, false, false, 0.0) end
      K.face(cop, who) K.face(who, cop) T.wait(900)
    end
    if vote == 0 then T.look("which half is the officer", "neither walked nor stood on one leg clearly more than the other: pictures sobriety-...")
    else T.game("the halves are the right way round", vote > 0, vote > 0 and "action_ped_01 is the tested one, as in sober.lua" or "action_ped_00 is the tested one: swap the two names of HALF in sober.lua") end
  end, function() local Z = T.need("U").steps.sober T.ok("three scenes have a folder", Z.folder("walk"):find("walk_and_turn", 1, true) and Z.folder("leg") ~= nil and Z.folder("blow") ~= nil) end)

  -- The same way as order.lua takes; TASK_COWER did nothing on 2026-12-30.
  K.real("for real: a suspect kneels", function(me)
    local at = K.spot(5) local who = at and K.person(nil, at)
    if not who then return T.skip("a suspect", "nobody could be placed") end
    K.face(who, me) T.wait(300)
    local stands = K.height(who) T.value("head over the feet, standing", K.m(stands))
    if not stands then return T.game("the bones can be read", false) end
    n("TASK::TASK_HANDS_UP", who, 20000, me, -1, 0) T.wait(2000)
    T.game("hands up", (K.hands(who) or -1) > -0.35,      -- the game raises them to the chest only: -0.16 m on 2026-12-30
       K.m(K.hands(who)) .. " over the shoulders") K.shot(who, "suspect-hands-up")
    local a, b = K.pos(who), K.pos(me)
    n("TASK::TASK_ACHIEVE_HEADING", who, math.atan(-(a.x - b.x), a.y - b.y), 1500)      -- as order.lua turns them
    local up = K.watch(1600, function() return (K.hands(who) or -1) > -0.35 end, 100)
    T.value("hands up while they turn", pct(up)) if up < 0.5 then T.look("turning", "the hands come down while they turn; order.lua raises them again after it") end
    n("TASK::CLEAR_PED_TASKS", who, true, false) T.wait(700)
    local from = vh.ticks() n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", who, vh.joaat("kneel_inspect_ground"), 0, true, 0, -1.0, false)
    local down = T.till(7000, function() local x = K.height(who) return x ~= nil and x < 1.25 and x > 0.35 end) == true
    local h = K.height(who)
    T.value("on one knee", (down and "after " .. vh.ticks() - from .. " ms" or "never") .. ", head " .. K.m(h) .. " over the feet") T.wait(600) K.shot(who, "suspect-kneels")
    T.game("they are on their knees", down == true, K.m(h))
    if down then T.game("and stay down", K.watch(12000, function() local x = K.height(who) return x and x < 1.25 end) > 0.9) T.value("hands over the shoulders on the knees", K.m(K.hands(who))) end
    n("TASK::CLEAR_PED_TASKS", who, true, false) T.game("up again", T.till(4000, function() return (K.height(who) or 0) > stands - 0.2 end), K.m(K.height(who)))
    n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", who, vh.joaat("lying_ground_onback"), 0, true, 0, -1.0, false)
    local lies = T.till(9000, function() return (K.height(who) or 9) < 0.5 end) K.shot(who, "suspect-lies")
    T.game("the second way: they lie down", lies == true, K.m(K.height(who)))
    n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", who, true, false) n("TASK::CUFF_PED", who)
    T.game("and can be cuffed after it", T.till(3000, function() return n("TASK::IS_PED_CUFFED", who) == true end) == true) K.shot(who, "suspect-cuffed")
  end)

  K.real("for real: a driver gets out and in again", function(me)
    local at = K.spot(7) local car = at and K.car("sultan", at) local who = car and K.person(nil, {x = at.x + 2.5, y = at.y, z = at.z})
    if not who then return T.skip("a driver", "no car or nobody could be placed") end
    n("PED::SET_PED_INTO_VEHICLE", who, car, -1) T.wait(1200)
    if n("PED::IS_PED_ON_FOOT", who) == true then return T.game("somebody sits at the wheel", false) end
    n("VEHICLE::BRING_VEHICLE_TO_HALT", car, 3.0, 60, false, false)
    local from, began = K.pos(car), vh.ticks()
    n("TASK::TASK_LEAVE_ANY_VEHICLE", who, 0, 0)
    local out = T.till(9000, function() return n("PED::IS_PED_ON_FOOT", who) == true end)
    T.game("they get out", out == true, string.format("%.1f s", (vh.ticks() - began) / 1000)) T.wait(1500) K.shot(who, "driver-out")
    T.game("the car stands still meanwhile", K.far(K.pos(car), from) < 0.4, K.m(K.far(K.pos(car), from)))
    T.game("they stand beside it and not in it", K.far(K.pos(who), K.pos(car)) > 0.9 and K.far(K.pos(who), K.pos(car)) < 5, K.m(K.far(K.pos(who), K.pos(car))))
    n("TASK::CLEAR_PED_TASKS", who, false, false) began = vh.ticks()
    n("TASK::TASK_ENTER_VEHICLE", who, car, 14000, -1, 1.0, 1)      -- as steps.lua sends them back
    local back = T.till(15000, function() return n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == who end)
    T.game("and back at the wheel by themselves", back == true, string.format("%.1f s", (vh.ticks() - began) / 1000)) K.shot(car, "driver-back", 3.0)
  end)

  K.real("for real: your backup obeys", function(me)
    local H = T.need("H") local crew, list = H.crew, H.officers()
    if #list > 0 or H.call() then return T.skip("your backup", "a call runs") end
    T.set("onDuty", true) T.toggle("Orders to your backup", true)
    T.later(function() crew.over("the test is over") for i = #list, 1, -1 do list[i] = nil end T.set("onDuty", false) end)
    local cops = {}
    for _, d in ipairs({8, 10}) do local at = K.spot(d) local c = at and K.person(COP, at) if c then cops[#cops + 1] = c list[#list + 1] = c end end
    if #cops == 0 then return T.skip("your backup", "nobody could be placed") end
    local function where() local o = {} for i, c in ipairs(cops) do o[i] = K.far(K.pos(c), K.pos(me)) end return o end
    local function moved(ms)                      -- how far they walked, and how often they turned back on their way
      local last, sum, turns, dir = {}, 0, 0, {}
      for i, c in ipairs(cops) do last[i] = K.pos(c) end
      local to = vh.ticks() + ms
      repeat T.wait(250)
        for i, c in ipairs(cops) do
          local p = K.pos(c) local dx, dy = p.x - last[i].x, p.y - last[i].y
          sum = sum + math.sqrt(dx * dx + dy * dy)
          if math.abs(dx) + math.abs(dy) > 0.08 then if dir[i] and dir[i][1] * dx + dir[i][2] * dy < 0 then turns = turns + 1 end dir[i] = {dx, dy} end
          last[i] = p
        end
      until vh.ticks() >= to
      return sum / #cops, turns
    end
    T.game("they hear \"stay\"", crew.give(cops[1], "stay") > 0 and crew.owner(cops[1]) == "you", tostring(crew.owner(cops[1])))
    local sum, turns = moved(6500) T.game("and stay", sum < 1.5, string.format("%.1f m, turned round %d times", sum, turns)) K.shot(cops[1], "backup-stays")
    crew.give(cops[1], "come") sum, turns = moved(7000) local d = where()[1]
    T.game("they come along", d < 5.5, string.format("%.1f m from you, %.1f m walked, turned round %d times", d, sum, turns)) T.game("without being torn to and fro", turns <= 3, turns) K.shot(cops[1], "backup-comes")
    crew.give(cops[1], "go") T.wait(600) T.game("sent off: nobody owns them any more", crew.owner(cops[1]) == nil and not crew.has(cops[1]), tostring(crew.owner(cops[1])))
  end)

  K.real("for real: the cars in the street", function(me)
    local H = T.need("H") local D, L = H.lookout.D, H.lookout
    local cars = {}
    T.till(20000, function() cars = vh.nearby_vehicles(120, 32) return #cars >= 8 end)
    if #cars == 0 then return T.skip("cars", "no car within 120 m") end
    local seen, colours, kinds, coloured, limits, limited = {}, {}, {}, 0, {}, 0
    local limitOf = T.need("limitOf", "=radar")
    for _, c in ipairs(cars) do
      local d = D.of(c)
      if d then if d.colour then coloured = coloured + 1 colours[d.colour] = (colours[d.colour] or 0) + 1 end if d.kind then kinds[d.kind] = (kinds[d.kind] or 0) + 1 end if #seen < 12 then seen[#seen + 1] = tostring(d.name) .. ": " .. d.text end end
      local v = limitOf(c) if v then limited = limited + 1 local k = string.format("%.0f", v * 3.6) limits[k] = (limits[k] or 0) + 1 end
    end
    local function words(t) local o = {} for k, v in pairs(t) do o[#o + 1] = v .. " " .. k end table.sort(o) return table.concat(o, ", ") end
    T.value("cars near you", #cars) T.value("their colours", words(colours)) T.value("their kinds", words(kinds)) T.value("some of them", table.concat(seen, "; ")) T.value("speed limits there, kph", words(limits))
    if coloured * 2 < #cars then T.look("cars with a colour", coloured .. " of " .. #cars .. ": the others are known by their model") end
    if limited * 2 < #cars then T.look("cars with a speed limit", limited .. " of " .. #cars .. ": none is known for cars parked off the road") end
    local one, d for _, c in ipairs(cars) do d = d or D.of(c) if d and d.colour and not one then one = c d = D.of(c) end end
    if one then
      T.later(function() L.over("the test is over") end)
      local x = L.begin(one) T.game("the radio can describe one, and it fits itself", x ~= nil and D.fits(x.d, D.of(one)), x and x.d.text) K.shot(one, "described-car", 4.0)
      T.look("the described car", "picture described-car: is it " .. d.text .. "?")
    end
    local shots, blows, looks = 0, 0, 0          -- how often the people of the street are reported, for front.lua
    K.watch(12000, function() looks = looks + 1 for _, p in ipairs(vh.nearby_people(60, 48)) do if p ~= me then if n("PED::IS_PED_SHOOTING", p) == true then shots = shots + 1 end if n("PED::IS_PED_IN_MELEE_COMBAT", p) == true then blows = blows + 1 end end end end, 250)
    T.value("shots and blows seen within 60 m in 12 s", shots .. " and " .. blows .. " in " .. looks .. " looks")
  end)
end

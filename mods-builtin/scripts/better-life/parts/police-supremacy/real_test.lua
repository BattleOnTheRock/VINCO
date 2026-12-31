-- Police Supremacy in the real game (docs/mod-tests.md, questions 810 and 811): your own figure on its knees, and what the officers of the game do
-- when you obey. Nothing waits for a key, no fine is booked: the arrest itself is taken out of the way for these cases.
return function(T)
  local function file(name) return vh.read_file("better-life/parts/police-supremacy/" .. name) or vh.read_file("parts/police-supremacy/" .. name) or vh.read_file(name) end
  local K = load(file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  local n = K.n
  local COP = vh.joaat("COP") & 0xFFFFFFFF

  K.real("for real: on your knees", function(me)
    local logged = {}
    local knees = load(file("kneel.lua"), "=kneel_real")()(vh, {n = n, alive = K.alive, log = function(t) logged[#logged + 1] = t vh.log("for real: on your knees: " .. t) end})
    T.later(function() knees.over("the test is over") end)
    T.till(6000, function() return (n("ENTITY::GET_ENTITY_SPEED", me) or 9) < 0.1 end)
    local stands = K.height(me) T.value("head over your feet, standing", K.m(stands))
    if not stands then return T.game("your bones can be read", false) end
    -- each way for itself first: which of them does your figure do at all
    local ways = {
      {"kneel", 7000, function() n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", me, vh.joaat("kneel_inspect_ground"), 0, true, 0, -1.0, false) end},
      {"hands", 2500, function() n("TASK::TASK_HANDS_UP", me, 8000, nil, -1, 0) end},
    }
    local good = 0
    for _, w in ipairs(ways) do
      local least, up, from, at = 9, -9, vh.ticks(), nil
      w[3]()
      T.till(w[2], function() local h, u = K.height(me), K.hands(me) least, up = math.min(least, h or 9), math.max(up, u or -9) if h and h < 1.25 and h > 0.35 then at = at or vh.ticks() - from end return false end)
      T.value("the way " .. w[1], string.format("head down to %.2f m, hands at most %.2f m over the shoulders, on the knees %s", least, up, at and "after " .. at .. " ms" or "never")) K.shot(me, "your-knees-" .. w[1])
      if at then good = good + 1 end
      if w[1] == "hands" then T.game("the last way out works: hands up", up > -0.35, K.m(up)) end
      n("TASK::CLEAR_PED_TASKS", me, true, false) T.wait(1500)
    end
    -- and the chain as the mod uses it: one of its ways, held, and up again
    knees.begin(me, nil)
    T.till(14000, function() knees.tick(vh.ticks()) return knees.down() or knees.way() == "hands" end)
    T.value("the mod takes the way", tostring(knees.way()) .. "; " .. table.concat(logged, "; "))
    if good > 0 then
      T.game("you are on your knees", knees.down(), K.m(K.height(me))) K.shot(me, "your-knees-held")
      local share = K.watch(12000, function() knees.tick(vh.ticks()) local h = K.height(me) return h ~= nil and h < 1.25 end, 150)
      T.game("and stay down for twelve seconds", share > 0.85, string.format("%d %% of the time", math.floor(share * 100)))
    else T.look("your knees", "no way took you down, hands up is what is left: pictures your-knees-...") T.game("then the hands are up", (K.hands(me) or -1) > -0.35, K.m(K.hands(me))) end
    local from = vh.ticks() knees.over("one step")
    T.game("up again within three seconds", T.till(3000, function() return (K.height(me) or 0) > stands - 0.15 end) == true, vh.ticks() - from .. " ms")
  end, function() local k = load(file("kneel.lua"), "=kneel_real")()(vh, {n = function() end, alive = function() return true end, log = function() end}) T.ok("the way in is there", k.begin ~= nil and k.on() == false) end)

  K.real("for real: you obey, do they stop shooting", function(me)
    local aft, S = T.need("aft"), T.need("S")
    local G = aft.gunpoint
    if not S.free() then return T.skip("you obey", "you have stars or something runs") end
    local was, gave = T.get("asScene"), 0
    T.set("asScene", function() gave = gave + 1 return true end)      -- given up: no patrol car, no fine
    T.later(function() T.set("asScene", was) G.over("the test is over") n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", K.me()) end)
    for _, name in ipairs({"An officer tells you what to do", "On your knees when you give up", "Stand still to give up"}) do T.toggle(name, true) end
    for _, name in ipairs({"No witness, no stars", "Police need time to arrive"}) do T.toggle(name, false) end      -- else the stars are gone before anybody comes (2026-12-30)
    local at = K.spot(5) local car = at and K.car("sultan", at)
    if not car then return T.skip("you obey", "no room for a car") end
    n("PED::SET_PED_INTO_VEHICLE", me, car, -1) T.wait(700)
    T.later(function() local p = K.me() if n("PED::IS_PED_ON_FOOT", p) ~= true then n("PED::_WARP_PED_OUT_OF_VEHICLE", p) end end)
    local function police(most)                   -- the officers of the game on foot near you, and how many shoot in this moment
      local out, shoot, mine = {}, 0, K.pos(me)
      for _, p in ipairs(vh.nearby_people(most, 48)) do
        local g = p ~= me and n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p)
        if type(g) == "number" and g & 0xFFFFFFFF == COP and K.alive(p) then
          if n("PED::IS_PED_SHOOTING", p) == true then shoot = shoot + 1 end
          if n("PED::IS_PED_ON_FOOT", p) == true and K.far(K.pos(p), mine) < 20 then out[#out + 1] = p end
        end
      end
      return out, shoot
    end
    local arrested = false
    local function held() if n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) == true then arrested = true n("PLAYER::RESET_PLAYER_ARREST_STATE", me) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end return arrested end
    local function count(ms, stop) local sum, to = 0, vh.ticks() + ms repeat local _, s = police(60) sum = sum + s T.wait(100) until vh.ticks() >= to or held() or stop and stop() return sum end
    n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me, 2)
    local from = vh.ticks()
    if not T.till(110000, function() return held() or #police(60) > 0 end) then return T.skip("you obey", "no officer came within 110 s") end
    T.value("an officer beside you after", string.format("%.0f s, %d stars", (vh.ticks() - from) / 1000, n("PLAYER::GET_PLAYER_WANTED_LEVEL", me)))
    if arrested then return T.look("the game arrested you at once", "it was called off: nothing to measure") end
    do                                            -- who they are, and whether the mod takes them for police: without that it never speaks to you (question 811, 2026-12-30)
      local names, known, list = {}, 0, police(60)
      for _, p in ipairs(list) do names[#names + 1] = tostring(vh.model_name(vh.model_key(p) or 0)) if T.need("isCop")(p) then known = known + 1 end end
      T.value("the officers near you", table.concat(names, ", ")) T.game("the mod knows them as police", #list > 0 and known == #list, known .. " of " .. #list)
    end
    local before = count(7000) T.value("shots seen in 7 s, you sit in the car", before) T.value("the mod speaks to you", tostring(G.on()) .. ", " .. tostring((T.task("gunpoint") or {}).left)) T.shot("obey-1-in-the-car")
    n("TASK::TASK_LEAVE_ANY_VEHICLE", me, 0, 0) n("WEAPON::SET_CURRENT_PED_WEAPON", me, 0xA2719263, true, 0, false, false, 0)
    T.till(6000, function() return held() or n("PED::IS_PED_ON_FOOT", me) == true end)
    local out = count(4000) T.value("shots while you get out and in the 4 s after it", out)
    local knees, stars = false, true
    local after = count(12000, function() knees = knees or G.kneels() stars = n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 return gave > 0 end) K.shot(me, "obey-2-you-stand-still")
    T.value("shots while you stand still", after) T.value("you were on your knees", tostring(knees)) T.value("you gave up", gave .. " times, stars left " .. tostring(stars)) T.value("the game arrested you itself", tostring(arrested))
    if before + out == 0 then T.look("do they stop", "they did not shoot before you obeyed either; " .. after .. " afterwards") end
    if before + out + after > 0 then T.game("they do not shoot at somebody who obeys", after <= 1, before .. " before, " .. out .. " while you got out, " .. after .. " after it") end
    if not arrested and #police(60) > 0 then T.game("it ends as giving up", gave > 0 or knees, T.notices()) end
  end)

  -- Stars that come back while officers give you first aid: one arrest afterwards, not two, and not none. The arrest itself is only counted.
  K.real("for real: first aid, and the stars come back", function(me)
    local aft, S, cfg = T.need("aft"), T.need("S"), T.need("cfg")
    if not S.free() then return T.skip("first aid", "you have stars or something runs") end
    local arrest, hospital, called = aft.H.arrest, cfg.hospital, 0
    aft.H.arrest = function() called = called + 1 return true end cfg.hospital = true
    T.later(function() aft.H.arrest, cfg.hospital, aft.waits = arrest, hospital, nil T.emit("apart", {from = "city-services.wounded", on = false}) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", K.me()) end)
    T.toggle("No witness, no stars", false) T.toggle("Police need time to arrive", false)
    T.emit("wanted_hurt", {from = "bleeding-out", level = 1}) T.wait(100)
    if not aft.waits then return T.game("they wait for you", false) end
    local stars, at = 0, -9999
    local function aid(ms) local to = vh.ticks() + ms while vh.ticks() < to do if vh.ticks() - at > 3000 then at = vh.ticks() T.emit("apart", {from = "city-services.wounded", on = true, why = "first aid"}) end stars = math.max(stars, n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) T.wait(200) end end
    aid(2000) n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me, 1) aid(6000)
    T.value("stars during first aid", stars) if stars < 1 then return T.skip("first aid", "the game gave no star") end
    T.game("no arrest during first aid, and they still wait", called == 0 and aft.waits ~= nil, called .. " arrests")
    n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) T.emit("apart", {from = "city-services.wounded", on = false}) T.wait(500)
    if (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) ~= 0 then return T.skip("first aid", "you are indoors: they wait outside") end
    T.till(20000, function() return called > 0 end) T.wait(5000)
    T.game("afterwards you are arrested, once", called == 1, called .. " arrests")
  end)
end

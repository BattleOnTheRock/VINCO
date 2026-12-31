-- City services in the real game (questions 812 and 816): you kneel, get up, are cuffed and free again; and hurt at your arrest: do the officers
-- of the street stay on their knees beside you, and does the ambulance reach you. No fine, no treatment that costs: both end before that.
return function(T)
  local function file(name) return vh.read_file("better-life/parts/city-services/" .. name) or vh.read_file("parts/city-services/" .. name) or vh.read_file(name) end
  local K = load(file("eyes_test.lua"), "=eyes_test.lua")()(T, vh)
  local n = K.n
  local COP = vh.joaat("COP") & 0xFFFFFFFF

  K.real("for real: your knees and then the cuffs", function(me)
    local own, seen, began = T.need("own"), {}, vh.ticks()
    if own.on() then return T.skip("your knees and the cuffs", "an arrest runs") end
    local at = K.spot(6) local cop = at and K.person("s_m_x_ca_policeambient_00", at)
    if not cop then return T.skip("your knees and the cuffs", "nobody could be placed") end
    K.face(cop, me)
    local id = vh.on("own_arrest_state", function(_, v) if type(v) == "table" and v.state then seen[#seen + 1] = v.state .. (v.text and " (" .. tostring(v.text) .. ")" or "") if v.state == "over" or v.state == "refused" then seen.over = true end end end)
    T.later(function() vh.off(id) vh.emit("own_arrest_stop", {}) if own.on() then own.stop("the test is over") end end)
    local stands = K.height(me)
    T.emit("own_arrest", {from = "a test", level = 1, fine = 0, ride = "skip", talk = true, officer = tostring(cop), lent = true, kneel = true})
    local down, up, kneltAt, waited = false, false, nil, 0
    local cuffed = T.till(110000, function()
      if seen.over then return true end
      local h = K.height(me)
      if h and h < 1.25 and h > 0.35 and not down then down, kneltAt = true, vh.ticks() K.shot(me, "arrest-knees") end
      if down and not up and h and stands and h > stands - 0.15 then up = true waited = vh.ticks() - kneltAt end
      return n("TASK::IS_PED_CUFFED", me) == true
    end)
    cuffed = cuffed and n("TASK::IS_PED_CUFFED", me) == true
    T.value("what was said", table.concat(seen, ", ")) T.value("seconds until the cuffs", string.format("%.0f", (vh.ticks() - began) / 1000))
    if not cuffed and seen.over and not down then return T.skip("your knees and the cuffs", "no arrest here: " .. table.concat(seen, ", ")) end
    T.game("you were on your knees", down, "way " .. tostring(T.need("knees", "=ownarrest").way())) T.value("up again after ms on your knees", up and waited or "not seen")
    T.game("then the cuffs", cuffed == true, table.concat(seen, ", "))
    if cuffed then
      T.wait(2500) local h = K.height(me) K.shot(me, "arrest-cuffed")
      T.game("you stand for them", h ~= nil and stands ~= nil and h > stands - 0.25, K.m(h))
      T.value("your hands", T.need("handsText", "=ownarrest")(me))
    end
    vh.emit("own_arrest_stop", {}) T.wait(300) if own.on() then own.stop("the test is over") end
    T.game("free again", T.till(6000, function() return n("TASK::IS_PED_CUFFED", me) ~= true end) == true)
    T.game("and on your feet", T.till(4000, function() local h = K.height(me) return h and stands and h > stands - 0.2 end) == true, K.m(K.height(me)))
  end, function() T.ok("the arrest can be asked", T.need("own").on ~= nil and T.need("knees", "=ownarrest").way ~= nil) end)

  -- What a player does in the middle of it (2026-12-30): run away, a car in the way, and Esc, the phone and the menu with real keys. Each time
  -- everything has to be given back: no cuffs, no dark picture, free to go.
  local function disturbed(what, disturb, goesOn)
    K.real("for real: your arrest, " .. what, function(me)
      local own, seen, last = T.need("own"), {}, nil
      if own.on() then return T.skip(what, "an arrest runs") end
      local at = K.spot(6) local cop = at and K.person("s_m_x_ca_policeambient_00", at)
      if not cop then return T.skip(what, "nobody could be placed") end
      K.face(cop, me)
      local id = vh.on("own_arrest_state", function(_, v) if type(v) == "table" and v.state then seen[#seen + 1], last = v.state .. (v.text and " (" .. tostring(v.text) .. ")" or ""), v.state end end)
      T.later(function() vh.off(id) vh.emit("own_arrest_stop", {}) if own.on() then own.stop("the test is over") end end)
      T.emit("own_arrest", {from = "a test", level = 1, fine = 0, ride = "skip", talk = true, officer = tostring(cop), lent = true, kneel = true})
      local begun = T.till(20000, function() return own.on() == true or last == "refused" end) and own.on() == true
      if not begun then return T.skip(what, "no arrest here: " .. table.concat(seen, ", ")) end
      T.wait(5000)
      local before = #seen
      disturb(me, cop)
      T.value("said before and after", table.concat(seen, ", ", 1, before) .. " | " .. table.concat(seen, ", ", before + 1))
      if goesOn then T.game("the arrest still runs", own.on() == true, table.concat(seen, ", ")) end
      local over = T.till(200000, function() return own.on() ~= true end) == true
      T.value("everything that was said", table.concat(seen, ", "))
      T.game("it comes to an end by itself", over)
      if not over then vh.emit("own_arrest_stop", {}) end
      T.game("no cuffs", T.till(8000, function() return n("TASK::IS_PED_CUFFED", me) ~= true end) == true)
      T.game("the picture is bright", T.till(8000, function() return n("CAM::IS_SCREEN_FADED_OUT") ~= true and n("CAM::IS_SCREEN_FADING_OUT") ~= true end) == true)
      T.game("on your feet", T.till(8000, function() return (K.height(me) or 0) > 1.3 end) == true, K.m(K.height(me)))
      T.wait(1000) K.shot(me, "arrest-after-" .. what:gsub("[^%a]+", "-"))
      local from, to = K.pos(me), vh.ticks() + 3500
      while vh.ticks() < to do n("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat("INPUT_MOVE_UD"), -1.0) T.wait(0) end
      T.game("you can walk", K.far(K.pos(me), from) > 1.5, K.m(K.far(K.pos(me), from)))
    end, function() T.ok("the arrest can be asked", T.need("own").on ~= nil) end)
  end
  disturbed("you run away", function(me)
    local h = n("ENTITY::GET_ENTITY_HEADING", me) or 0 local p = K.pos(me) local to
    for i = 0, 7 do local a = h + i * math.pi / 4 local x, y = p.x + math.cos(a) * 45, p.y + math.sin(a) * 45 local z = K.floor(x, y, p.z) if z then to = {x = x, y = y, z = z + 1.0} break end end
    if not to then return T.value("run away", "no ground 45 m off") end
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, to, false, false, false, 0.0) T.wait(3000)
  end)
  disturbed("a car in the way", function(me, cop)
    local p, q = K.pos(me), K.pos(cop)
    local car = K.car("sultan", {x = (p.x + q.x) / 2 + 2.5, y = (p.y + q.y) / 2 + 2.5, z = p.z - 1.0}, 0.0)
    T.value("the car", car and K.m(K.far(K.pos(car), K.pos(me))) .. " from you" or "none") T.wait(3000)
  end)
  disturbed("Esc and the phone and the menu", function()
    for _, k in ipairs({"ESCAPE", "K", "F4"}) do
      T.value(k, T.tap(k) and "pressed" or "not pressed: another window is in front")
      if k == "ESCAPE" then T.wait(7000) else T.wait(2500) T.tap(k) T.wait(1500) end      -- the test closes the pause menu by itself
    end
  end, true)

  local function noStars(me, ms)                  -- the question before may have left some, and officers who give new ones: taken away until none came for three seconds
    local quiet, to = vh.ticks(), vh.ticks() + ms
    repeat
      if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) quiet = vh.ticks() end
      T.wait(200)
    until vh.ticks() - quiet >= 3000 or vh.ticks() >= to
    local ok = vh.ticks() - quiet >= 3000
    if not ok then T.value("stars", "they came back for " .. ms // 1000 .. " s") end
    return ok
  end

  K.real("for real: hurt, officers round you and the ambulance", function(me)
    local finish = T.need("finish", "=wounded")
    noStars(me, 15000)                            -- never a reason to leave it out: the case raises stars of its own next
    local ok, god = vh.row_state("Vitals", "God mode")      -- it would fill you up again: off for this case, and nothing can hurt you meanwhile
    local h, max = n("ENTITY::GET_ENTITY_HEALTH", me), n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false)
    T.later(function()
      if T.get("w", "=wounded") then finish("the test is over") end
      n("ENTITY::SET_ENTITY_HEALTH", me, h, nil, false, false)
      n("ENTITY::SET_ENTITY_INVINCIBLE", me, false)
      if ok and god then vh.row("Vitals", "God mode", true) end
    end)
    T.part("hospital")
    -- officers of the game: two stars bring them, and before they are at you the stars go again
    n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me, 2)
    n("ENTITY::SET_ENTITY_INVINCIBLE", me, true)
    local function near(most)
      local out = {}
      for _, p in ipairs(vh.nearby_people(most, 48)) do
        local g = p ~= me and n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", p)
        if type(g) == "number" and g & 0xFFFFFFFF == COP and K.alive(p) and n("PED::IS_PED_ON_FOOT", p) == true and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) ~= true then out[#out + 1] = p end
      end
      return out
    end
    local cops
    T.till(75000, function() cops = near(30) return #cops > 0 or n("PLAYER::IS_PLAYER_BEING_ARRESTED", me, true) == true end)
    n("PLAYER::RESET_PLAYER_ARREST_STATE", me) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me)
    cops = near(30) T.value("officers of the game near you", #cops)
    do local names = {} for _, p in ipairs(cops) do names[#names + 1] = tostring(vh.model_name(vh.model_key(p) or 0)) end T.value("their models", table.concat(names, ", ")) end T.wait(400)
    if ok and god then vh.row("Vitals", "God mode", false) T.wait(300) end
    n("ENTITY::SET_ENTITY_INVINCIBLE", me, true)
    n("ENTITY::SET_ENTITY_HEALTH", me, math.floor(max * 0.35), nil, false, false) T.wait(200)
    local low = n("ENTITY::GET_ENTITY_HEALTH", me) if low >= max * 0.5 then return T.game("your health can be lowered for the case", false, low .. " of " .. max) end
    T.emit("own_arrest", {from = "police-supremacy", level = 1, fine = 0, talk = false, officer = cops[1] and tostring(cops[1]) or nil})
    if not T.till(3000, function() return T.get("w", "=wounded") ~= nil end) then return T.game("first aid begins", false, "hurt " .. low .. " of " .. max) end
    local w, seen, most, shot, began = T.get("w", "=wounded"), {}, 0, 0, vh.ticks()
    local lies, looks, state, hereAt = 0, 0, nil, nil
    T.till(165000, function()
      if T.get("w", "=wounded") ~= w then return true end
      looks = looks + 1 if (K.height(me) or 9) < 0.6 then lies = lies + 1 end
      for _, q in ipairs(w.people) do
        local k = tostring(q.ped) local s = seen[k] or {ours = q.ours ~= nil, knelt = 0, all = 0} seen[k] = s
        s.role, s.far = q.role, K.far(K.pos(q.ped), w.at)
        if q.there and q.role == "treat" then s.all = s.all + 1 if (K.height(q.ped) or 9) < 1.25 and s.far < 3 then s.knelt = s.knelt + 1 end end
      end
      most = math.max(most, #w.people)
      if shot == 0 and w.hands and vh.ticks() - began > 9000 then shot = 1 K.shot(me, "first-aid-kneel") end
      state = w.ask and (w.ask.way .. ": " .. tostring(w.ask.state)) or state
      if w.ask and w.ask.state == "here" then hereAt = vh.ticks() return true end
      return false
    end, 250)
    if hereAt then T.wait(1500) K.shot(me, "first-aid-ambulance") end
    T.value("people round you at most", most) T.value("you lie, share of the time", string.format("%d %%", math.floor(lies / math.max(1, looks) * 100)))
    T.value("stars that came back", string.format("%d times taken away by the mod", w.hushed or 0))
    local game, stay = 0, 0
    for _, s in pairs(seen) do
      local share = s.all > 0 and s.knelt / s.all or 0
      T.value(s.ours and "one of ours" or "an officer of the game", string.format("%s, on their knees %d %% of %d looks, last %.1f m from you", tostring(s.role), math.floor(share * 100), s.all, s.far))
      if not s.ours and s.all > 8 then game = game + 1 if share > 0.8 then stay = stay + 1 end end
    end
    T.game("you lie while they work", lies / math.max(1, looks) > 0.6, lies .. " of " .. looks)
    if game > 0 then T.game("the officers of the game stay on their knees", stay == game, stay .. " of " .. game) else T.look("officers of the game", "none of them knelt long enough to be judged, " .. #cops .. " were near") end
    T.game("the ambulance reaches you with officers round you", hereAt ~= nil, hereAt and string.format("%.0f s", (hereAt - began) / 1000) or tostring(state))
    if T.get("w", "=wounded") then finish("the test is over") end      -- before anything is treated or paid
    T.game("free again", T.get("w", "=wounded") == nil and T.till(14000, function()
      if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end      -- nobody lies on: the officers would keep you down
      return (K.height(me) or 0) > 1.3
    end) == true, K.m(K.height(me)))
  end, function() T.ok("first aid can be ended from here", type(T.need("finish", "=wounded")) == "function") end)
end

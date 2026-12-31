-- The second half of the measurements: M38 to M66 and M72, added on 2026-12-25 for the mods built after 1.0. K holds what run.lua shares: the
-- player held and given back, waiting, the answers. At most three people and one vehicle of ours at a time.
-- Besides the answer each place is a line of its own (tools/read_measurements.py knows them all):
--   data field|name|x y z|ground|loaded|small|medium|large|flat metres|best x y z|what was in the way      data plane|field|model|stands|upright|moved|there|what was in the way
--   data hit|with what|way|happened|named|hurt by you         data sight|place|usable|what it said up, to the side and into the ground
--   data law|field|how|seconds|stars|x y        data way|field|way|held|stars without it|a crime counts        data gate|field|x y z|locked|lockable|fixed
--   data pad|name|x y|map z|top|stands|upright|on its wheels|height read               data dock|name|x y|water x y|depth|surface        data spot|kind|name|x y|map z|ground|roof      data reach|metres|ground loaded|metres to the nearest road
--   data land|name|kind|x y|ground|level metres|water x y|depth|doors|stars|what was in the way
return function(vh, S, R, A, K)
  local n, try, wait, till, put, hold, safe, still, go, front, ahead, heading = K.n, K.try, K.wait, K.till, K.put, K.hold, K.safe, K.still, K.go, K.front, K.ahead, K.heading
  local car, person, ordinary, clean, health, inHand, dist, shot, log, flat, yesIf, law, stars, calm = K.car, K.person, K.ordinary, K.clean, K.health, K.inHand, K.dist, K.shot, K.log, K.flat, K.yesIf, K.law, K.stars, K.calm
  local GUN, UNARMED, HEAD = 0x5875B5DC, 0x5595784F, vh.joaat("skel_head")      -- Klose K17
  local function me() return K.trip().ped end
  local function where(e) return S.pos(e) end
  local function kind(name) local out = {} for _, p in ipairs(K.places) do if p.kind == name then out[#out + 1] = p end end return out end
  local function high(e) local h = try("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", e, false) return type(h) == "number" and h or nil end
  -- The ground under a point: you are put a little above it and the game is asked how high you are.
  local function groundAt(x, y, z, ms)
    put({x = x, y = y, z = z}); still(); wait(ms or 60)
    local h = high(me())
    -- Height 0 far below you: nothing is loaded yet, and the game measures down to the sea (2026-12-25). So it is asked again.
    if h and not R.quick and z > 5 and math.abs(where(me()).z - h) < 0.05 then
      local real = till(4000, function() still(); h = high(me()) return h and math.abs(where(me()).z - h) >= 0.05 end, 100)
      if real ~= true then return nil end
    end
    return h and h > -1 and h ~= 0 and h < 400 and where(me()).z - h or nil      -- exactly nothing is no height, that is no answer
  end
  -- The same where the map may note a height below the real ground: under the ground the game measures down to the sea and says 0, for as
  -- long as you wait (22 of 65 places on 2026-12-25). So it is looked for from higher and higher, and nearest to the noted height first.
  local function groundNear(x, y, z)
    for _, up in ipairs(R.quick and {1.4} or {1.4, 9, 22, 45}) do
      put({x = x, y = y, z = z + up}); still()
      local g
      till(up < 5 and 1200 or 700, function(ms)
        still()
        local h = high(me())
        g = h and h > -1 and h < 90 and where(me()).z - h or nil
        return ms >= 100 and g ~= nil and math.abs(g) >= 0.05
      end, 100)
      if g and math.abs(g) >= 0.05 then return g, up end
    end
  end
  -- The highest thing you can stand on there: looked for from above. While nothing is loaded the game measures down to height 0
  -- (Ambrosia Medical Center on 2026-12-25: the ground is at 23): so a 0 is waited out, and believed only where the map says it is that low.
  -- With the height on the map you go down there first: what lies around you is what the game loads.
  local function top(x, y, about)
    if about then go({x = x, y = y, z = about + 3.0}, 5000) end
    for _, z in ipairs({260, 90, about and about + 25 or nil}) do
      go({x = x, y = y, z = z + 0.0}, 5000)
      local ground
      till(4000, function(ms)
        local h = high(me())
        ground = h and h > 0.5 and h < z + 40 and where(me()).z - h or nil
        return ms > 300 and ground and math.abs(ground) > 0.05
      end, 100)
      if ground and (math.abs(ground) > 0.05 or (about or 0) < 4) then return ground end
      if R.quick then break end
    end
  end
  local function upright(e) local v = try("ENTITY::GET_ENTITY_UPRIGHT_VALUE", e) return type(v) == "number" and v or 0 end
  local function few(list) return R.quick and {list[1]} or list end
  local function word(ok) return ok and "yes" or "no" end

  -- ---------------------------------------------------------------- issue 8: was it you, and was it in this pursuit (M38 to M41)
  local function face(e) local a, b = where(me()), where(e) n("ENTITY::SET_ENTITY_HEADING", me(), math.atan(a.x - b.x, b.y - a.y)) end
  local function named(victim)                     -- what the game says about the end of somebody
    local source = try("PED::GET_PED_SOURCE_OF_DEATH", victim)
    return source, try("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", victim, me(), true, true) == true
  end
  -- You, for real: not a bullet in your name. The task to fight does nothing on the player (measured on 2026-12-25), so your own controls are
  -- held down picture by picture, as your hand would. INPUT_AIM is known from the studios; whether the game takes the others it says itself.
  local AIM, FIRE, PUNCH = "INPUT_AIM", {"INPUT_ATTACK"}, {"INPUT_ATTACK", "INPUT_MELEE_ATTACK"}
  local took = {}                                  -- name of a control -> the game read it as pressed
  local function press(name, value)
    local key = vh.joaat(name)
    if took[name] == nil then took[name] = false end
    if try("PAD::IS_CONTROL_PRESSED", 0, key) == true then took[name] = true end
    try("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, key, value or 1.0)
  end
  -- The real mouse, pressed by the release test (menu/release_rounds.inc): on 2026-12-25 the game read the controls above as pressed and yet did
  -- not shoot. Only there; it lets go by itself when it does not hear of it for a second. "", "aim" or "aim fire" or "fire".
  local holds, holdsAt = "", 0
  local function hand(what)
    if not R.said or R.quick then return false end
    if what ~= holds or what ~= "" and vh.ticks() - holdsAt > 400 then holds, holdsAt = what, vh.ticks() R.said("hand " .. what) end
    return true
  end
  local function controls(list) local out = {} for _, name in ipairs(list) do out[#out + 1] = name .. (took[name] and " taken" or " not taken") end return table.concat(out, ", ") end
  local function shooting() return try("PED::IS_PED_SHOOTING", me()) == true end
  -- Turns the camera to somebody, a step each picture; true when it looks at them. Which way the control turns it finds out by itself.
  local function look(e, L)
    local c, turn = n("CAM::GET_GAMEPLAY_CAM_COORD"), n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
    if not c or not turn then return false end
    local t = try("PED::GET_PED_BONE_COORDS", e, vh.joaat("skel_spine3"), {x = 0.0, y = 0.0, z = 0.0})      -- the chest: who lies is hit as well
    if not t or t.x == 0 and t.y == 0 then t = where(e); t = {x = t.x, y = t.y, z = t.z + 0.3} end
    local dx, dy, dz = t.x - c.x, t.y - c.y, t.z - c.z
    local side = (math.atan(-dx, dy) - turn.z + math.pi) % (2 * math.pi) - math.pi
    local up = math.atan(dz, math.sqrt(dx * dx + dy * dy)) - turn.x
    local now = vh.ticks()
    if now - (L.at or 0) > 350 then
      if L.side and math.abs(side) > math.abs(L.side) + 0.02 then L.way = -(L.way or 1) end
      if L.up and math.abs(up) > math.abs(L.up) + 0.02 then L.tilt = -(L.tilt or 1) end
      L.at, L.side, L.up = now, side, up
    end
    if R.said and not R.quick then                 -- the camera only follows the real mouse
      if now - (L.moved or 0) >= 40 and (math.abs(side) > 0.02 or math.abs(up) > 0.02) then
        L.moved = now
        local function units(off, way) return math.floor(math.max(-60, math.min(60, -off * 200 * (way or 1))) + (off * (way or 1) < 0 and 0.99 or 0)) end
        R.said("look " .. units(side, L.way) .. " " .. units(up, L.tilt))
      end
      return math.abs(side) < 0.04 and math.abs(up) < 0.07
    end
    local function size(off) return math.max(0.12, math.min(0.8, math.abs(off) * 1.5)) * (off < 0 and -1 or 1) end
    if math.abs(side) > 0.02 then try("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat("INPUT_LOOK_LR"), -size(side) * (L.way or 1)) end
    if math.abs(up) > 0.03 then try("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat("INPUT_LOOK_UD"), -size(up) * (L.tilt or 1)) end
    return math.abs(side) < 0.05 and math.abs(up) < 0.08
  end
  -- The ways to shoot at somebody, one after the other until ENOUGH(ms, fired) says so. -> did you shoot, by which way
  local function shootAt(victim, most, enough)
    local fired, way, L = false, nil, {}
    hold(false)                                    -- frozen you would not raise the gun
    n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", me(), true)      -- it costs you no ammunition
    face(victim)
    local p, t = where(me()), where(victim)
    local from = vh.ticks()
    local function seen(how) if shooting() then fired, way = true, way or how end return enough(vh.ticks() - from, fired) end
    try("TASK::TASK_GO_TO_COORD_WHILE_AIMING_AT_COORD", me(), {x = p.x + 0.4, y = p.y, z = p.z}, {x = t.x, y = t.y, z = t.z + 0.3}, 1.0, 0.5, 1, 0, 0, nil)
    local over = till(most, function(ms) return seen("the task") or ms > 2500 and not fired and "nothing" end, 0)
    n("TASK::CLEAR_PED_TASKS", me(), false, false)
    if over and over ~= "nothing" then n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", me(), false) return fired, way end
    face(victim)
    try("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", 0.0, 0.0)
    if hand("aim") then
      -- On 2026-12-25 the view was right on them and the game said you shoot, and nobody was hit: so where do the bullets go?
      local ready, track, nextLine = false, {}, 0
      local count, near, wide, sees, snaps = 0, false, false, nil, 0
      local gunNow = inHand(me())
      local kind = try("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", me(), gunNow)
      local function rounds() return kind and tonumber((try("WEAPON::GET_PED_AMMO_BY_TYPE", me(), kind))) or -1 end
      local had = rounds()
      if had > 5 then n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", me(), false) end      -- only so can the rounds be counted
      over = till(most, function(ms)
        local on = look(victim, L) or try("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX") or 0, victim) == true
        ready = ready or try("WEAPON::IS_PED_WEAPON_READY_TO_SHOOT", me()) == true
        if ms >= nextLine and L.side then          -- where the view points, how far away they are and what health they have left
          nextLine = ms + 700
          track[#track + 1] = string.format("%.2f/%.2f %.0f m %d", L.side, L.up or 0, S.far(where(me()), where(victim)), health(victim))
        end
        hand(ms > 900 and (on or ms > most * 0.6) and ms % 600 < 250 and "aim fire" or "aim")
        if shooting() then count = count + 1 end
        if S.there(victim) then
          local at = where(victim)
          near = near or try("MISC::HAS_BULLET_IMPACTED_IN_AREA", at, 1.0, true, true) == true
          wide = wide or try("MISC::HAS_BULLET_IMPACTED_IN_AREA", at, 15.0, true, true) == true
          if sees == nil and ms > 1500 then sees = try("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", me(), victim, true, false) == true end
        end
        if snaps < 2 and ms > 2500 * (snaps + 1) then snaps = snaps + 1 shot("M38 aim " .. snaps) end
        return seen("your mouse")
      end, 0)
      hand("")
      log("data aim|%s", table.concat(track, "; "))
      log("data mouse|gun in hand %s|ready to shoot %s|shot %s", word(inHand(me()) ~= UNARMED), word(ready), word(fired))
      log("data bullets|gun 0x%X|pictures with a shot %d|rounds %d, then %d|a bullet struck within 1 m of them %s, within 15 m %s|clear sight %s", (gunNow or 0) & 0xFFFFFFFF, count, had, rounds(), word(near), word(wide), word(sees))
      if over then n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", me(), false) return fired, way or "none" end
      face(victim)
    end
    till(most, function(ms)
      press(AIM)
      local on = look(victim, L) or try("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX") or 0, victim) == true
      if ms > (R.quick and 0 or 900) and (on or ms > most * 0.6) and ms % 300 < 130 then for _, name in ipairs(FIRE) do press(name) end end
      return seen("your controls")
    end, 0)
    n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", me(), false)
    return fired, way or "none"
  end
  local function punch(victim, most)               -- -> did you hit out
    local swung, moved = false, 0
    hold(false)
    till(most, function(ms)
      if ms >= moved then                          -- they step back at each blow: you stand before them again
        moved = ms + 1500
        local a, b = where(me()), where(victim)
        if S.far(a, b) > 1.5 then
          local h = math.atan(a.x - b.x, b.y - a.y)
          put({x = b.x + math.sin(h) * 1.0, y = b.y - math.cos(h) * 1.0, z = a.z})
        end
        face(victim)
      end
      if not hand(ms % 700 < 160 and "aim fire" or "aim") and ms % 500 < 140 then press(PUNCH[ms // 2000 % #PUNCH + 1]) end
      swung = swung or try("PED::IS_PED_IN_MELEE_COMBAT", me()) == true
      return not S.alive(victim)
    end, 0)
    hand("")
    return swung
  end
  local function bullet(by, at, weapon, damage)
    local p = where(at)
    n("MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS", {x = p.x + 2.0, y = p.y, z = p.z + 0.4}, {x = p.x, y = p.y, z = p.z + 0.1}, damage, true, weapon, by, true, -1.0, false)
  end
  A[38] = function()                               -- each weapon has its own answer
    safe(true)
    local gun = K.myGun()
    local out, happened, right = {}, 0, 0
    for _, how in ipairs({{"gun", gun, 4}, {"fists", UNARMED, 1.1}}) do
      local victim = how[2] and person(ordinary(), front(how[3]))
      if victim then
        n("WEAPON::SET_CURRENT_PED_WEAPON", me(), how[2], true, 0, false, false, 0)
        -- Until 2026-12-25 they had a quarter of their health: with so little they lie down, and eleven bullets went over them.
        if how[1] == "fists" then n("ENTITY::SET_ENTITY_HEALTH", victim, math.max(1, health(victim) // 2), nil, false, false) end
        face(victim)
        wait(900)
        local did, way
        if how[1] == "gun" then did, way = shootAt(victim, 9000, function() return not S.alive(victim) end)
        else did, way = punch(victim, 14000), R.said and not R.quick and "your mouse" or "your controls" end
        wait(300)
        local dead = S.there(victim) and not S.alive(victim)
        local source, hurt = named(victim)
        local names = source == me() and "you" or source and source ~= 0 and "somebody else" or "nobody"
        if dead then happened = happened + 1; if source == me() then right = right + 1 end end
        out[#out + 1] = string.format("%s %s: by %s, %s %s, dead %s, the game names %s, hurt by you %s", how[1], not dead and "open" or source == me() and "yes" or "no", way, how[1] == "gun" and "shot" or "hit out", word(did), word(dead), names, word(hurt))
        log("data hit|%s|%s|%s|%s|%s", how[1], way, word(dead), names, word(hurt))
      else out[#out + 1] = how[1] .. " open: " .. (how[2] and "nobody made" or "you carry none") end
      clean()
    end
    out[#out + 1] = controls({AIM, "INPUT_ATTACK", "INPUT_MELEE_ATTACK"})
    if happened < 2 then                           -- says nothing about you shooting: a line of its own, and it does not count
      local victim = person(ordinary(), front(6))
      if victim then
        wait(500)
        for _ = 1, 3 do if S.alive(victim) then bullet(me(), victim, GUN, 500) wait(500) end end
        local source, hurt = named(victim)
        log("data hit|only a bullet in your name|made by the mod|%s|%s|%s", word(not S.alive(victim)), source == me() and "you" or source and source ~= 0 and "somebody else" or "nobody", word(hurt))
      end
      clean()
    end
    yesIf(38, happened == 2 or right < happened, right == happened, "%s", table.concat(out, "; "))
  end
  A[39] = function()
    safe(true)
    local gun = K.myGun()
    local killer, victim, other = K.armed(front(8, -1)), person(ordinary(), front(8)), person(ordinary(), front(8, 1))
    if not gun or not killer or not victim or not other then return R.answer(39, "open", gun and "people not made" or "you carry no gun") end
    n("ENTITY::SET_ENTITY_INVINCIBLE", other, true)
    n("WEAPON::SET_CURRENT_PED_WEAPON", me(), gun, true, 0, false, false, 0)
    face(other)
    wait(900)
    local shots, last = 0, 0
    local fired, way = shootAt(other, 12000, function(ms, on)      -- as soon as you shoot, the one beside them is killed by somebody else
      if on and S.alive(victim) and shots < 5 and ms - last > 700 then shots, last = shots + 1, ms; bullet(killer, victim, GUN, 500) end
      return on and not S.alive(victim)
    end)
    if fired and S.alive(victim) then bullet(killer, victim, GUN, 500) wait(700) end
    local source, hurt = named(victim)
    yesIf(39, S.there(victim) and not S.alive(victim) and fired, source == killer and not hurt, "you were shooting %s, by %s (%s); the one beside was killed by somebody made: the game names %s, hurt by you %s", word(fired), way,
      controls({AIM, "INPUT_ATTACK"}), source == killer and "them" or source == me() and "you" or "nobody", word(hurt))
  end
  A[40] = function()
    safe(true)
    local victim, killer = person(ordinary(), front(6)), K.armed(front(8, -1))
    if not victim or not killer then return R.answer(40, "open", "people not made") end
    wait(600)
    bullet(me(), victim, GUN, 5)
    local first = till(1500, function() return select(2, named(victim)) end) == true
    try("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", victim)
    wait(300)
    local _, after = named(victim)
    local lived, from = S.alive(victim), n("MISC::GET_GAME_TIMER") or 0
    for _ = 1, 4 do if S.alive(victim) then bullet(killer, victim, GUN, 500) end if till(900, function() return not S.alive(victim) end) then break end end
    local source, again = named(victim)
    local time = math.tointeger(try("PED::GET_PED_TIME_OF_DEATH", victim) or -1) or -1
    local now = n("MISC::GET_GAME_TIMER") or 0
    local inTime = time >= from - 50 and time <= now
    yesIf(40, first and lived and not S.alive(victim), not after and not again and source == killer and inTime,
      "an older hit of yours seen %s, after wiping it %s; then killed by somebody made: named rightly %s, hurt by you %s; the time of death lies in the pursuit %s (%d, from %d to %d)", word(first), word(after), word(source == killer), word(again), word(inTime), time, from, now)
  end
  A[41] = function()
    safe(true)
    local at, h = where(me()), heading()
    local road, degrees = vh.road_near(at)
    if road and S.far(road, at) < 40 then at, h = {x = road.x, y = road.y, z = road.z + 0.6}, math.rad(degrees or 0) end
    local v = car("stanier", ahead(at, h, 4), h)
    local victim = person(ordinary(), ahead(at, h, 34))
    if not v or not victim then return R.answer(41, "open", "car or person not made") end
    n("PED::SET_PED_INTO_VEHICLE", me(), v, -1)
    K.trip().car, K.trip().away = v, true
    if not till(3000, function() return S.car(me()) == v end) then return R.answer(41, "open", "you did not get into the car") end
    n("ENTITY::SET_ENTITY_HEALTH", victim, math.max(1, health(victim) // 4), nil, false, false)
    n("TASK::TASK_STAND_STILL", victim, -1)
    local fast, near, way = 0, 99, nil
    local function gone() fast = math.max(fast, n("ENTITY::GET_ENTITY_SPEED", v) or 0); near = math.min(near, S.far(where(v), where(victim))) return not S.alive(victim) end
    local function to() local a, b = where(v), where(victim) return math.atan(a.x - b.x, b.y - a.y), S.far(a, b) end
    local told = -9999
    till(8000, function(ms)                        -- your own driving, led to where they stand now
      if ms - told > 500 then
        told = ms
        local dir = to()
        n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", me(), v, ahead(where(victim), dir, 14), 24.0, 1, 0, 16777216, 4.0, -1.0)
      end
      return gone()
    end, 50)
    if S.alive(victim) then                        -- then straight at them: the car is pushed, you sit at the wheel
      way = "pushed straight on"
      n("TASK::CLEAR_PED_TASKS", me(), false, false)
      for _ = 1, 3 do
        if not S.alive(victim) then break end
        local b = where(victim)
        local start = ahead(b, h, -20)
        n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", v, {x = start.x, y = start.y, z = b.z + 0.3}, false, false, false, 0.0)
        wait(500)
        till(3000, function()
          local dir, far = to()
          if far > 3 then n("ENTITY::SET_ENTITY_HEADING", v, dir) end
          n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", v, 17.0, false)
          return gone()
        end, 0)
      end
    else way = "driven" end
    wait(400)
    n("VEHICLE::BRING_VEHICLE_TO_HALT", v, 3.0, 1, false, false)
    local dead = S.there(victim) and not S.alive(victim)
    local source, hurt = named(victim)
    local byCar = try("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", victim, v, true, true) == true
    yesIf(41, dead, source == me() or source == v, "%s, at %.0f m/s, %.1f m close: dead %s; the game names %s; hurt by you %s, by the car %s", way, fast, near, word(dead), source == me() and "you" or source == v and "the car" or "nobody", word(hurt), word(byCar))
  end
  -- ---------------------------------------------------------------- the airfields: ground, planes, the law, gates (M42 to M47)
  -- metres that have to be free and flat all round, and the rings looked at for each: nothing may hide between them
  local SIZES = {{"small", 9, {5, 9}}, {"medium", 17, {13, 17}}, {"large", 30, {23, 30}}}
  local SIDES = {"east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"}
  local found = {}                                 -- name of an airfield -> the best place there {x, y, z, r, why}
  function R.forget() for name in pairs(found) do found[name] = nil end end      -- for test.lua
  -- The game's sight to a point said no at every airfield, also where a plane then stood. So it is tried out first: up into the open sky it
  -- has to be clear, into the ground it must not be. Otherwise it is left out, and the ground and the vehicles have to do.
  local sight, tries = nil, 0
  local function sightTo(x, y, z, a, b) return try("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD", me(), {x = x, y = y, z = z}, a, b) == true end
  local function calibrate(name, x, y, base)
    if sight or tries >= 4 then return end
    tries = tries + 1
    put({x = x, y = y, z = base + 1.2}); wait(150)
    local said = {}
    for _, f in ipairs({{false, false}, {true, false}, {false, true}, {true, true}}) do
      local up, side, down = sightTo(x, y, base + 6, f[1], f[2]), sightTo(x + 3, y, base + 2.5, f[1], f[2]), sightTo(x, y, base - 5, f[1], f[2])
      said[#said + 1] = word(up) .. " " .. word(side) .. " " .. word(down)
      if up and side and not down and not sight then sight = f end
    end
    log("data sight|%s|%s|%s", flat(name), word(sight ~= nil), table.concat(said, ", "))
  end
  -- -> the ground there; how far it is level and free; what was in the way of more; and whether it could be read at all
  local function room(x, y, z)
    local base = groundAt(x, y, z + 1.4, 120)
    if not base then return nil, 0, "no ground read in the middle", false end
    if math.abs(base - z) > 12 then return nil, 0, string.format("the ground lies %.0f m off the map", base - z), true end
    local free = 0
    for _, size in ipairs(SIZES) do
      local r = size[2]
      if sight then
        put({x = x, y = y, z = base + 1.2}); wait(60)
        for i = 0, 7 do
          local a = i * math.pi / 4
          if not sightTo(x + math.cos(a) * r, y + math.sin(a) * r, base + 1.4, sight[1], sight[2]) then return base, free, string.format("sight blocked within %d m to the %s", r, SIDES[i + 1]), true end
        end
      end
      for _, ring in ipairs(size[3]) do
        for i = 0, 7, R.quick and 4 or 1 do        -- from above, so that a wall, a hangar or a tree is read as a step
          local a = i * math.pi / 4
          local gx, gy = x + math.cos(a) * ring, y + math.sin(a) * ring
          local most = 0.35 + ring * 0.03
          local g = groundAt(gx, gy, base + 14, 50)
          if not g or math.abs(g - base) > most then g = groundAt(gx, gy, base + 14, 160) or groundAt(gx, gy, base + 2, 120) end      -- a second look before it counts
          if not g then return base, free, string.format("no ground read %d m to the %s", ring, SIDES[i + 1]), free > 0 end
          if math.abs(g - base) > most then return base, free, string.format("a step of %+.1f m, %d m to the %s", g - base, ring, SIDES[i + 1]), true end
        end
      end
      put({x = x, y = y, z = base + 1.2}); wait(60)
      for _, v in ipairs(vh.nearby_vehicles(r + 4, 8)) do
        local far = S.far(where(v), {x = x, y = y})
        if far < r + 2 then return base, free, string.format("a vehicle %.0f m away", far), true end
      end
      free = r
    end
    return base, free, "nothing", true
  end
  -- The best place of an airfield: the middle, then eight places around it at 55 and at 120 m, until one is good for a large plane or the time is up.
  local function search(f, ms, enough)
    local from, best, mid, blind, looked = vh.ticks(), {x = f.x, y = f.y, z = f.z, r = 0, why = "no ground read", read = false}, nil, 0, 0
    for i = 0, 16 do
      local a, d = i * math.pi / 4, i == 0 and 0 or i < 9 and 55 or 120
      local x, y = f.x + math.cos(a) * d, f.y + math.sin(a) * d
      if i == 0 then
        mid = groundAt(x, y, f.z + 1.4, 200)
        if mid then calibrate(f.name, x, y, mid) end
      end
      local base, r, why, read = room(x, y, mid or f.z)
      looked = looked + 1
      if not read then blind = blind + 1 end
      if i == 0 or r > best.r then best = {x = x, y = y, z = base or f.z, r = r, why = why, read = read} end
      if best.r >= (enough or 30) or R.quick or vh.ticks() - from > ms or best.r >= 17 and vh.ticks() - from > ms // 2 then break end
    end
    best.read = best.r > 0 or blind < looked       -- a no needs something that was in the way
    best.why = string.format("%s (%d places looked at)", best.why, looked)
    found[f.name] = best
    return best, mid
  end
  A[42] = function()
    sight, tries = nil, 0
    local good, seen, loadedAll, blind, rows = 0, 0, 0, 0, {}
    local all = few(kind("plane"))
    for _, f in ipairs(all) do
      if R.left() < 9000 then break end
      local loaded = go({x = f.x, y = f.y, z = f.z + 1.4}, 6000) == true
      wait(700)
      seen = seen + 1
      if loaded then loadedAll = loadedAll + 1 end
      local best, mid = search(f, 14000)
      local long = 0
      for _, a in ipairs(best.r > 0 and {0, math.pi / 4, math.pi / 2, 3 * math.pi / 4} or {}) do      -- how long the level ground runs, both ways
        local len = 0
        for _, side in ipairs({1, -1}) do
          local z = best.z
          for d = 40, 160, 40 do
            local g = groundAt(best.x + math.cos(a) * d * side, best.y + math.sin(a) * d * side, z + 2.2, 40)
            if not g or math.abs(g - z) > 1.2 then break end
            z, len = g, len + 40
          end
        end
        long = math.max(long, len)
        if R.quick then break end
      end
      if best.r > 0 then good = good + 1 elseif not loaded or not best.read then blind = blind + 1 end
      rows[#rows + 1] = {f = f, mid = mid, loaded = loaded, best = best, long = long}
    end
    -- Not one airfield with room: that is the measuring and not the ground, for planes of ours have stood at two of them.
    for _, w in ipairs(rows) do
      local b = w.best
      local function fits(r) return b.r >= r and "yes" or (good == 0 or not w.loaded or not b.read) and "open" or "no" end
      log("data field|%s|%.1f %.1f %.1f|%s|%s|%s|%s|%s|%d|%.1f %.1f %.1f|%s", flat(w.f.name), w.f.x, w.f.y, w.f.z, w.mid and string.format("%.1f", w.mid) or "none", word(w.loaded), fits(9), fits(17), fits(30), w.long, b.x, b.y, b.z, flat(b.why))
    end
    local no = seen - good - blind
    yesIf(42, good > 0 and (no > 0 or good == #all), good == seen, "%d airfields seen, room for a small plane or more at %d, something in the way at %d, not measured at %d; the game's sight %s", seen, good, no, blind,
      sight and "was used" or "says nothing useful and was left out")
  end
  local function named4(list)                      -- one of each kind of airfield, by the names on the map
    local out = {}
    for _, w in ipairs(list) do for _, f in ipairs(kind("plane")) do if f.name:find(w, 1, true) then out[#out + 1] = f break end end end
    return few(#out > 0 and out or kind("plane"))
  end
  local KINDS4 = {"Vice City International", "Mile Zero", "Port Gellhorn", "Sundown"}      -- an international one, the air station, a regional and a private one
  A[43] = function()
    local stood, stays, tried, all, missed = 0, 0, 0, 0, {}
    for i, f in ipairs(named4({"Port Gellhorn", "Sundown", "Watson"})) do      -- at the place M42 found there
      if R.left() < 30000 then break end
      local model = i == 1 and "mammatus" or "dodo"
      local at = found[f.name]
      if not at or at.r == 0 then go({x = f.x, y = f.y, z = f.z + 1.4}, 7000); wait(700); at = search(f, 10000, 9) end      -- M42 was not asked in this round, or saw nothing
      local why = at.why
      if at.r > 0 then go({x = at.x, y = at.y + 16, z = at.z + 1.4}, 7000) end
      local v = at.r > 0 and car(model, {x = at.x, y = at.y, z = at.z + 0.6}, 0)
      all = all + 1
      if at.r == 0 then missed[#missed + 1] = flat(f.name) .. ": " .. why; log("data plane|%s|%s|no|0|-1|no|no place, %s", flat(f.name), model, flat(why))
      elseif v then
        tried = tried + 1
        wait(3500)
        local up, from = upright(v), where(v)
        local stands = up > 0.96 and try("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", v) == true
        if stands then stood = stood + 1 end
        local by = nil                             -- what it touches when it does not stand
        for _, o in ipairs(not stands and vh.nearby_vehicles(40, 12) or {}) do
          local far = o ~= v and S.far(where(o), from) or 99
          if far < (by or 12) then by = far end
        end
        why = stands and "nothing" or by and string.format("a vehicle %.0f m away", by) or "nothing seen, the ground read there: " .. why
        if i == 1 then shot("M43 plane") end
        put({x = at.x + 420, y = at.y, z = at.z + 60}); wait(6000)
        go({x = at.x, y = at.y + 16, z = at.z + 1.4}, 7000); wait(1500)
        local there = S.there(v)
        local moved = there and dist(from, where(v)) or -1
        if there and moved < 1 and upright(v) > 0.96 then stays = stays + 1 end
        if not stands then missed[#missed + 1] = flat(f.name) .. ": " .. why end
        log("data plane|%s|%s|%s|%.2f|%.1f|%s|%s", flat(f.name), model, word(stands), up, moved, word(there), flat(why))
      else log("data plane|%s|%s|no|0|-1|no|the plane was not made", flat(f.name), model) end
      clean()
    end
    yesIf(43, tried >= math.min(2, all) and tried > 0, stays == tried and stood == tried, "%d planes made at the places found, %d stood straight on their wheels, %d were there as left after you were 420 m away%s", tried, stood, stays,
      #missed > 0 and "; in the way: " .. table.concat(missed, "; ") or "")
  end
  local hot                                        -- the airfield where the police came first: {f, ms}
  local function watchLaw(f, most)                 -- you stand there with the law at work; after how many ms the first star comes
    local from = vh.ticks()
    local got = till(most, function() return stars() > 0 end)
    return got and vh.ticks() - from or nil, stars()
  end
  local function lawAt(nr, how, list, most)
    local came, seen = {}, 0
    for _, f in ipairs(list) do
      if R.left() < most + 9000 then break end
      go({x = f.x, y = f.y, z = f.z + 1.4}, 7000)
      safe(true)
      local v = how == "car" and car("stanier", {x = f.x, y = f.y, z = f.z}, 0)
      hold(false)
      if v then n("PED::SET_PED_INTO_VEHICLE", me(), v, -1); K.trip().car = v; wait(600) end
      if how ~= "car" or v then
        calm(); law(true)
        seen = seen + 1
        local ms, many = watchLaw(f, most)
        local at = where(me())
        log("data law|%s|%s|%s|%d|%.0f %.0f", flat(f.name), how == "car" and "in a car" or "on foot", ms and string.format("%.1f", ms / 1000) or "none", many, at.x, at.y)
        if ms then came[#came + 1] = {f = f, ms = ms} end
        calm(); law(false)
      end
      if v then n("PED::_WARP_PED_OUT_OF_VEHICLE", me()); K.trip().car = nil; wait(200) end
      clean()
    end
    local list2 = {}
    for _, c in ipairs(came) do list2[#list2 + 1] = string.format("%s after %.0f s", flat(c.f.name), c.ms / 1000) end
    yesIf(nr, #came > 0 or seen > 0 and seen == #list, #came > 0, "%d places, %d s each: %s", seen, most // 1000, #list2 > 0 and table.concat(list2, ", ") or "no star anywhere")
    return came
  end
  A[44] = function() local came = lawAt(44, "foot", named4(KINDS4), 45000) hot = came[1] or hot end
  A[45] = function() lawAt(45, "car", hot and few({hot.f, named4({"Mile Zero"})[1] ~= hot.f and named4({"Mile Zero"})[1] or nil}) or named4({"Vice City International", "Mile Zero"}), 45000) end
  -- Does a crime bring a star when nothing protects you? Only then it says something that one counts, or does not count, with a way switched
  -- on. Away from the airfield, whose police would come anyway. First somebody ordinary, then an officer.
  local function crime(victims, wipe)              -- -> the kind that brought a star
    for _, k in ipairs(victims) do
      calm(); hold(false)
      local victim = person(k == "an officer" and {"ie_copsc_m_01", "ci_up_mmcops_m_00"} or ordinary(), front(6))
      if victim then
        wait(500)
        for _ = 1, 3 do if S.alive(victim) then bullet(me(), victim, GUN, 500) wait(400) end end
        local star = till(12000, function() if stars() == 0 then return end if wipe then calm() return "wiped" end return "star" end)
        clean(); calm()
        if star == "star" then return k end
      end
    end
  end
  -- On 2026-12-25 no star came after the fourth way, with nothing switched on any more: the airfield had not forgotten you, and so "holds" was
  -- worth nothing. Now you go kilometres away after each look, and the place without any protection is looked at before, between and after the ways.
  A[46] = function()
    local f, first
    local home = K.trip().at
    local function atField(one) go({x = one.x, y = one.y, z = one.z + 1.4}, 7000); safe(true); hold(false); calm() end
    local function away()
      local to = home
      if f and S.far(home, f) < 1500 then for _, p in ipairs(K.places) do if p.kind ~= "plane" and p.z and S.far(p, f) > 2500 then to = {x = p.x, y = p.y, z = p.z + 1.4} break end end end
      go(to, 7000); safe(true); calm(); wait(2500); calm()
    end
    local function control(one, most) atField(one); law(true); local ms = watchLaw(one, most); law(false); calm() return ms end
    for _, one in ipairs(hot and {hot.f} or named4({"Mile Zero", "Vice City International"})) do
      first = control(one, 45000)
      if first then f = one break end
    end
    if not f then return R.answer(46, "open", "no star came at an airfield, so there was nothing to hold off") end
    local most = math.min(40000, math.floor(first * 1.5) + 8000)
    away(); law(true)
    local counts = crime({"somebody", "an officer"})
    law(false); calm()
    log("data way|%s|none|no|yes|%s", flat(f.name), word(counts ~= nil))
    local WAYS = {
      {"highest level 0", function(on) n("PLAYER::SET_MAX_WANTED_LEVEL", on and 0 or 5) end},
      {"police ignore you", function(on) n("PLAYER::SET_POLICE_IGNORE_PLAYER", me(), on) end},
      {"everyone ignores you", function(on) n("PLAYER::SET_EVERYONE_IGNORE_PLAYER", me(), on) end},
      {"stars wiped at once", function() end, true}}
    local done, before, controls_ = {}, true, 1
    for i, w in ipairs(WAYS) do
      if R.left() < most + 40000 then break end
      atField(f); law(true); w[2](true); wait(400)
      local least, wiped = 0, 0
      till(most, function() if stars() > 0 then if w[3] then wiped = wiped + 1; calm() else least = stars() end end return least > 0 end, 200)
      local one = {name = w[1], held = least == 0 and stars() == 0, before = before and not (w[3] and wiped == 0)}      -- nothing to wipe: nothing proven
      calm()
      if one.held and counts then
        away(); law(true); w[2](true); wait(300)
        one.crime = crime({counts}, w[3]) ~= nil
      end
      w[2](false); law(false); calm()
      done[#done + 1] = one
      if i % 2 == 0 or i == #WAYS then             -- without any of them: before it you are far away again
        away()
        local again = control(f, most) ~= nil
        controls_ = controls_ + (again and 1 or 0)
        for _, o in ipairs(done) do if o.after == nil then o.after = again end end
        before = again
        log("data way|%s|none|no|%s|-", flat(f.name), word(again))
      end
      away()
    end
    local text, proven, good = {}, 0, nil
    for _, o in ipairs(done) do                    -- one that let a star through is a no whatever the others say
      local sure = not o.held or o.before and o.after == true
      if sure then proven = proven + 1 end
      if sure and o.held and o.crime then good = good or o.name end
      log("data way|%s|%s|%s|%s|%s", flat(f.name), o.name, not sure and "open" or word(o.held), word(o.before and o.after == true), o.crime == nil and "-" or word(o.crime))
      text[#text + 1] = o.name .. (not sure and " not proven" or o.held and " holds" or " does not hold") .. (o.crime ~= nil and (o.crime and ", a crime counts" or ", a crime does not count") or "")
    end
    yesIf(46, good ~= nil or proven == #WAYS and counts ~= nil, good ~= nil, "%s, a star after %.0f s; without any protection a crime at %s; %s; without any of them the star came %d times", flat(f.name), first / 1000,
      counts and counts .. " brings one" or "somebody and at an officer brings none, so nothing is said about crimes", table.concat(text, "; "), controls_)
  end
  A[47] = function()
    local with, seen, all, blind = 0, 0, 0, 0
    for _, f in ipairs(few(kind("plane"))) do
      if R.left() < 6000 then break end
      local loaded = go({x = f.x, y = f.y, z = f.z + 1.4}, 5000) == true
      wait(1500)
      seen = seen + 1
      local doors = vh.doors_near(f.x, f.y, f.z, 100)
      if not loaded or not doors then blind = blind + 1 end
      doors = doors or {}
      if #doors > 0 then with = with + 1 end
      all = all + #doors
      for i = 1, math.min(8, #doors) do
        local d = doors[i]
        log("data gate|%s|%.1f %.1f %.1f|%s|%s|%s", flat(f.name), d.x, d.y, d.z, d.locked and "locked" or d.locked == false and "not locked" or "not told", word(d.lockable), word(d.fixed))
      end
    end
    yesIf(47, seen > 0 and (blind == 0 or with >= math.max(1, seen // 3)), with >= math.max(1, seen // 3), "%d doors and gates within 100 m of %d airfields, %d have any, %d could not be looked at", all, seen, with, blind)
  end

  -- ---------------------------------------------------------------- landing pads and docks (M48 to M50), a car left standing (M51)
  A[48] = function()
    -- All of them are measured from above: the pads of our mods lay up to some metres over the height on the map, and you stood in them or
    -- under them (2026-12-25). A helicopter is put on the hospitals, on the pads you can rent or buy, and on every ninth.
    local OURS = "Hospital Medical Capri Crystal Gloriana Kelly Maroon Southwind Washington Tallaloko"
    local stood, seen, roof, blind = 0, 0, {}, 0
    for i, p in ipairs(few(kind("heli"))) do
      if R.left() < 9000 then break end
      local z = top(p.x, p.y, p.z)
      local fly = i == 1 or i % 9 == 0
      for w in OURS:gmatch("%a+") do fly = fly or p.name:find(w, 1, true) ~= nil end
      if z and not fly then log("data pad|%s|%.1f %.1f|%.0f|%.1f|not tried|0|no|-1", flat(p.name), p.x, p.y, p.z, z)
      elseif z then
        go({x = p.x + 9, y = p.y, z = z + 1.2}, 5000)
        local v = car("maverick", {x = p.x, y = p.y, z = z}, 0)
        if v then
          wait(2800)
          seen = seen + 1
          local up, wheels, read = upright(v), try("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", v) == true, high(v)
          local stands = up > 0.96 and math.abs(where(v).z - z) < 3.5
          if stands then stood = stood + 1 end
          if z - p.z > 6 then roof[#roof + 1] = string.format("%.1f", read or -1) end
          if seen % 4 == 1 then shot("M48 " .. p.name) end
          log("data pad|%s|%.1f %.1f|%.0f|%.1f|%s|%.2f|%s|%.1f", flat(p.name), p.x, p.y, p.z, z, word(stands), up, word(wheels), read or -1)
        end
        clean()
      else blind = blind + 1; log("data pad|%s|%.1f %.1f|%.0f|none|no|0|no|-1", flat(p.name), p.x, p.y, p.z) end
    end
    yesIf(48, seen > 0, stood >= seen * 0.8, "%d pads, a helicopter stands straight on %d, no ground found at %d. Height over the ground read on roofs: %s", seen, stood, blind, #roof > 0 and table.concat(roof, " ") or "no roof among them")
  end
  local function wet() return n("ENTITY::IS_ENTITY_IN_WATER", me()) == true end
  -- Where the water begins: you sink from above, slowly, until your feet are wet. nil when there is firm ground first.
  local function surface(x, y, from)
    local stand, out = 1.15, nil
    put({x = x, y = y, z = from}); hold(false)
    till(5000, function(ms)
      if wet() then out = where(me()).z - 0.9 return true end
      if ms > 200 and (high(me()) or 99) < stand then return true end
      n("ENTITY::SET_ENTITY_VELOCITY", me(), {x = 0.0, y = 0.0, z = -4.0})
    end, 0)
    hold(true)
    return out
  end
  -- How far down it goes from LEVEL, where you are under water now. The game says your own height over the sea when it finds no ground below you
  -- (on 2026-12-25 a lake 19.8 m up was "19.8 m deep"): then you are pushed down to 4 m and it is asked again there. nil: still no ground.
  local function deepness(level)
    local function read() local h, z = high(me()), where(me()).z if h and math.abs(h - z) > 0.05 then return level - (z - h) end end
    local depth = read()
    if depth then return depth end
    till(2500, function()
      n("ENTITY::SET_ENTITY_VELOCITY", me(), {x = 0.0, y = 0.0, z = -3.0})
      depth = read()
      return depth ~= nil or where(me()).z < level - 4
    end, 0)
    return depth
  end
  -- The best water around a place, out to 55 m: {x, y, depth, level}. The water of a lake lies as high as the land there, not at the height of
  -- the sea: so the ground is read everywhere first, then you sink where it is lowest.
  local function water(p, deep)
    local spots, level = {}, nil
    for _, r in ipairs({12, 30, 55}) do
      for i = 0, 7 do
        local a = i * math.pi / 4
        local x, y = p.x + math.cos(a) * r, p.y + math.sin(a) * r
        spots[#spots + 1] = {x = x, y = y, g = groundAt(x, y, p.z + 1.4, 90) or groundAt(x, y, p.z + 12, 90)}
        if R.quick then break end
      end
    end
    table.sort(spots, function(a, b) return (a.g or 9999) < (b.g or 9999) end)
    local best
    for i, s in ipairs(spots) do
      if not level then
        if i > 6 then break end
        level = surface(s.x, s.y, math.max(p.z + 1.4, (s.g or p.z) + 2))
      end
      if level then
        put({x = s.x, y = s.y, z = level - 0.4}); hold(false); still(); wait(200)
        local depth = wet() and deepness(level)
        if depth then
          if not best or depth > best.depth then best = {x = s.x, y = s.y, depth = depth, level = level} end
        end
        hold(true)
        if best and best.depth >= deep or i >= 12 then break end
      end
    end
    return best
  end
  -- The first run looked for the water at the height of the sea everywhere. 24 of the 31 docks had enough; these seven are looked at again.
  local GOOD, SEVEN = 24, {["Boat Ramp"] = true, ["Buckskin Marina"] = true, ["Captain O'Malley Marina"] = true, ["Coral Wharf Hotel & Marina"] = true, ["Dry Dock"] = true, ["Dry Dock, Draper Island"] = true, ["Royal Bay Marina"] = true}
  A[49] = function()
    local good, seen, blind, list, bad = 0, 0, 0, {}, {}      -- blind: no water found, that is no depth and so no "no"
    for _, p in ipairs(kind("boat")) do if SEVEN[p.name] then list[#list + 1] = p end end
    local all = GOOD + #list
    list = few(list)
    for _, p in ipairs(list) do
      if R.left() < 12000 then break end
      local loaded = go({x = p.x, y = p.y, z = p.z + 1.4}, 6000) == true
      wait(500)
      seen = seen + 1
      local best = water(p, 1.5)
      if best and best.depth >= 1.5 then good = good + 1 else bad[#bad + 1] = flat(p.name) .. (best and string.format(" %.1f m", best.depth) or " no water") if not best then blind = blind + 1 end end
      log("data dock|%s|%.1f %.1f|%s|%s|%s", flat(p.name), p.x, p.y, best and string.format("%.1f %.1f", best.x, best.y) or "none", best and string.format("%.1f", best.depth) or "-1", best and string.format("%.1f", best.level) or "none")
    end
    local enough = GOOD + good >= all * 0.8
    yesIf(49, enough or seen == #list and blind == 0, enough, "%d of the %d docks looked at again have water at least 1.5 m deep within 55 m, no water found at %d; with the %d of the first run %d of %d. Without: %s", good, seen, blind, GOOD, GOOD + good, all,
      #bad > 0 and table.concat(bad, ", ") or "none")
  end
  A[72] = function()                               -- what the agency of Home and sleep sells: 31 places nobody has stood at
    local good, seen, blind, police = 0, 0, 0, {}
    for _, p in ipairs(few(kind("land"))) do
      if R.left() < 15000 then break end
      local sort, name = p.name:match("^(%a+): (.+)$")
      local loaded = go({x = p.x, y = p.y, z = p.z + 1.4}, 6000) == true
      safe(true); calm(); law(true)
      local from = vh.ticks()
      seen = seen + 1
      local wet_ = sort == "dock" or sort == "boathouse"      -- there 0 is the water and a true answer
      local ground, level, why, read = wet_ and groundAt(p.x, p.y, p.z + 1.4, 300) or not wet_ and groundNear(p.x, p.y, p.z) or nil, 0, "-", true
      if sort == "helipad" then ground = top(p.x, p.y, p.z) or ground end      -- a pad is a platform: seen from above
      if sort == "airstrip" or sort == "hangar" or sort == "helipad" or sort == "plot" then
        if ground then calibrate(name, p.x, p.y, ground) end
        read = false
        for i = 0, 8 do                            -- the middle, then eight places 25 m around it
          local a, d = i * math.pi / 4, i == 0 and 0 or 25
          local _, r, what, known = room(p.x + math.cos(a) * d, p.y + math.sin(a) * d, ground or p.z)
          read = read or known
          if i == 0 or r > level then level, why = r, what end
          if level >= (sort == "helipad" and 9 or 17) or R.quick or vh.ticks() - from > 10000 then break end
        end
      end
      local best = (sort == "dock" or sort == "boathouse") and water(p, 1.5) or nil
      local doors = sort ~= "plot" and vh.has("doors") and #(vh.doors_near(p.x, p.y, ground or p.z, 40) or {}) or 0
      put({x = p.x, y = p.y, z = (best and math.max(p.z, ground or 0) or ground or p.z) + 1.0}); hold(false)      -- at a dock: on the water, not on the bed of it
      if vh.ticks() - from < 5000 then shot("M72 " .. name) end
      local enough = (sort == "airstrip" or sort == "hangar") and 24000 or 11000      -- a prison yard took 10.5 s, the air station 16.5
      till(math.max(500, enough - (vh.ticks() - from)), function() return stars() > 0 end)
      local many = stars()
      local fits = best and best.depth >= 1.5 or sort == "shop" and ground ~= nil or level >= 9
      if fits then good = good + 1 elseif not loaded or not read or not ground and not best then blind = blind + 1 end      -- not measured is no "no"
      if many > 0 then police[#police + 1] = name end
      log("data land|%s|%s|%.1f %.1f|%s|%d|%s|%s|%d|%d|%s", flat(name), sort, p.x, p.y, ground and string.format("%.1f", ground) or "none", level, best and string.format("%.1f %.1f", best.x, best.y) or "none",
        best and string.format("%.1f", best.depth) or "-1", doors, many, flat(why))
      calm(); law(false)
    end
    yesIf(72, #police > 0 or blind * 5 <= seen and seen > 0 and good > 0, good >= (seen - blind) * 0.8 and #police == 0, "%d of %d places are good, %d could not be measured; the police came at %s", good, seen, blind, #police > 0 and table.concat(police, ", ") or "none")
  end
  A[50] = function()
    if not K.toSea() then return R.answer(50, "open", "no deep water found off Ocean Beach") end
    safe(true)
    local at = where(me())
    local v = car("dinghy", {x = at.x + 8, y = at.y, z = 0.6}, 0)
    if not v then return R.answer(50, "open", "no boat made") end
    wait(2500)
    n("VEHICLE::SET_BOAT_ANCHOR", v, true)
    local from = where(v)
    wait(12000)
    local near = S.there(v) and dist(from, where(v)) or -1
    shot("M50 boat at anchor")
    put({x = at.x, y = at.y + 420, z = 20}); hold(true); wait(6000)
    put({x = at.x, y = at.y, z = 1.0}); wait(3000)
    local there = S.there(v)
    local far = there and S.far(from, where(v)) or -1
    yesIf(50, near >= 0, there and near < 3 and far < 4 and upright(v) > 0.8, "at anchor it drifted %.1f m in twelve seconds; there after you were 420 m away %s, %.1f m from where it lay", near, word(there), far)
  end
  A[51] = function()
    local here = where(me())
    local road, degrees = vh.road_near(here)
    local h = math.rad(degrees or 0)
    local at = road and ahead({x = road.x, y = road.y, z = road.z}, h, 0, 4) or front(8)
    local v = car("stanier", at, h)
    if not v then return R.answer(51, "open", "no car made") end
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", v, true, 0, false)
    wait(2500)
    local from, body = where(v), health(v)
    put({x = here.x + 430, y = here.y, z = here.z + 60}); safe(true); hold(true); wait(12000)
    local away = S.there(v)
    go(here, 8000); wait(2000)
    local there = S.there(v)
    local moved = there and dist(from, where(v)) or -1
    yesIf(51, body > 0, there and moved < 1.5, "a car kept by a mod: known to the game while you were 430 m away %s, there afterwards %s, moved %.1f m, health %d before and %d after", word(away), word(there), moved, body, there and health(v) or 0)
  end

  -- ---------------------------------------------------------------- what the game says about cars (M52 to M55)
  A[52] = function()
    local v = car("stanier", front(8), heading() + math.pi / 2)
    if not v then return R.answer(52, "open", "no car made") end
    wait(900)
    local before = try("VEHICLE::IS_VEHICLE_WINDOW_INTACT", v, 0)
    try("VEHICLE::ROLL_DOWN_WINDOW", v, 0)
    wait(2500)
    local after = try("VEHICLE::IS_VEHICLE_WINDOW_INTACT", v, 0)
    shot("M52 window")
    yesIf(52, before == true and after ~= nil, after == true, "whole before %s; only rolled down, the game says whole: %s", tostring(before), tostring(after))
  end
  A[53] = function()
    local out, good, seen = {}, 0, 0
    for _, m in ipairs({{"carbonrs", "motorbike"}, {"maverick", "helicopter"}}) do
      local v = car(m[1], front(11), heading() + math.pi / 2)
      if v then
        n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", v, true, 0, false)
        wait(2500)
        seen = seen + 1
        local on = try("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", v) == true
        if on then good = good + 1 end
        out[#out + 1] = string.format("%s: on all wheels %s, height read %.1f m, in the air %s", m[2], word(on), high(v) or -1, tostring(try("ENTITY::IS_ENTITY_IN_AIR", v)))
      else out[#out + 1] = m[2] .. ": not made" end
      clean()
    end
    yesIf(53, seen == 2, good == 2, "%s", table.concat(out, "; "))
  end
  A[54] = function()                               -- a thing of ours in the way of a car
    local at, h = where(me()), heading()
    local key = S.model("prop_am_chair_arm_01a")
    local spot = ahead(at, h, 14)
    local thing = key and K.mine(vh.spawn_object(key, {x = spot.x, y = spot.y, z = spot.z + 0.2}))
    -- Four times on 2026-12-25 a driver did not come closer than 3.5 m, he steers round it. So nobody drives: the car is pushed straight at it.
    local v = car("stanier", ahead(at, h, 25), h + math.pi)
    if not thing or thing == 0 or not v then return R.answer(54, "open", "thing or car not made") end
    wait(1500)
    local from = where(thing)
    safe(true)
    put(ahead(at, h, 4, 12))
    local least = S.far(where(v), from)
    till(5000, function()
      n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", v, 9.0, false)
      least = math.min(least, S.far(where(v), from))
      return least < 1.0
    end, 50)
    wait(1500)
    local there = S.there(thing)
    local moved = there and dist(from, where(thing)) or -1
    yesIf(54, least < 3.8, there and moved > 0.3, "the car came %.1f m close; the thing moved %.1f m, there %s", least, moved, word(there))
  end
  A[55] = function()                               -- looking whether a place is free, near and 150 m away
    local function occupied(p) return try("MISC::IS_POSITION_OCCUPIED", {x = p.x, y = p.y, z = p.z + 0.5}, 3.0, false, true, true, false, false, nil, false) end
    local here = where(me())
    local v = car("stanier", front(12), heading())
    if not v then return R.answer(55, "open", "no car made") end
    wait(1200)
    local spot = where(v)
    local empty = {x = here.x * 2 - spot.x, y = here.y * 2 - spot.y, z = spot.z}
    local near, free = occupied(spot), occupied(empty)
    put({x = here.x + 150, y = here.y, z = here.z + 40}); safe(true); hold(true); wait(1500)
    local far, farFree = occupied(spot), occupied(empty)
    yesIf(55, near ~= nil and far ~= nil, near == true and far == true and free == false and farFree == false, "a car there: near %s, 150 m away %s; nothing there: near %s, 150 m away %s", tostring(near), tostring(far), tostring(free), tostring(farFree))
  end

  -- ---------------------------------------------------------------- people (M56 to M59)
  A[56] = function()
    local ped = person(ordinary(), front(5))
    if not ped then return R.answer(56, "open", "nobody made") end
    wait(700)
    local LEFT, RIGHT = vh.joaat("skel_l_hand"), vh.joaat("skel_r_hand")
    local function up()
      local none = {x = 0.0, y = 0.0, z = 0.0}
      local l, r, h = n("PED::GET_PED_BONE_COORDS", ped, LEFT, none), n("PED::GET_PED_BONE_COORDS", ped, RIGHT, none), n("PED::GET_PED_BONE_COORDS", ped, HEAD, none)
      return l and r and h and math.min(l.z, r.z) - h.z or -9
    end
    local before = up()
    local asked = vh.hands_up(ped, -1, me())
    local curve, high_, highMs, last, pictured = {}, -9, 0, before, R.quick
    till(26000, function(ms)                       -- all the way: when they are up, how high, and when they come down again
      last = up()
      if last > high_ then high_ = last end
      if last > before + 0.3 then highMs = highMs + 250 end
      if #curve < 52 and ms >= #curve * 500 then curve[#curve + 1] = string.format("%.1f", last) end
      if not pictured and last > before + 0.3 then pictured = true; shot("M56 hands up") end
      return ms > 8000 and highMs == 0
    end, 250)
    log("data hands|%s", table.concat(curve, " "))
    yesIf(56, asked == true and highMs > 0, highMs > (R.quick and 500 or 21000) and last > before + 0.3, "hands over the head, in metres: before %.2f, highest %.2f, at the end %.2f; up for %.0f s", before, high_, last, highMs / 1000)
  end
  A[57] = function()
    local a, b = person(ordinary(), front(4, -1)), person(ordinary(), front(10, 1))
    if not a or not b then return R.answer(57, "open", "people not made") end
    wait(600)
    local way = {false, false}                     -- which of the two switches make it see at all is tried out in the open first
    local function clear() return try("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", a, b, way[1], way[2]) end
    for _, f in ipairs({{false, false}, {true, false}, {false, true}, {true, true}}) do way = f if clear() == true then break end end
    local open_ = clear() == true
    local function look() return clear(), try("PED::IS_PED_FACING_PED", a, b, math.rad(60)) end      -- in radians: with 60.0 everybody faces everybody (2026-12-25)
    local pa, pb = where(a), where(b)
    local to = math.atan(pa.x - pb.x, pb.y - pa.y)
    n("ENTITY::SET_ENTITY_HEADING", a, to); wait(500)
    local sight, facing = look()
    n("ENTITY::SET_ENTITY_HEADING", a, to + math.pi); wait(500)
    local sight2, facing2 = look()
    local v = car("speedo", {x = (pa.x + pb.x) / 2, y = (pa.y + pb.y) / 2, z = pa.z}, to + math.pi / 2)
    wait(1200)
    n("ENTITY::SET_ENTITY_HEADING", a, to); wait(500)
    local hidden = look()
    yesIf(57, open_ and facing ~= nil and v ~= nil, sight == true and facing == true and facing2 == false and hidden == false,
      "with the switches %s %s; looking at each other: clear %s, facing %s; the back turned: clear %s, facing %s; a van between them: clear %s", tostring(way[1]), tostring(way[2]), tostring(sight), tostring(facing), tostring(sight2), tostring(facing2), tostring(hidden))
  end
  A[58] = function()
    local gun = K.myGun()
    if not gun then return R.answer(58, "open", "you carry no gun") end
    local officer = person({"ie_copsc_m_01", "ci_up_mmcops_m_00"}, front(7))
    if not officer then return R.answer(58, "open", "no officer made") end
    safe(true)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", officer, false)
    n("WEAPON::SET_CURRENT_PED_WEAPON", me(), UNARMED, true, 0, false, false, 0)
    face(officer)
    local p, o = where(me()), where(officer)
    n("ENTITY::SET_ENTITY_HEADING", officer, math.atan(o.x - p.x, p.y - o.y))
    calm(); law(true)
    local empty = till(9000, function() return stars() > 0 end) == true
    calm()
    n("WEAPON::SET_CURRENT_PED_WEAPON", me(), gun, true, 0, false, false, 0)
    if not R.quick then local from = vh.ticks() while vh.ticks() - from < 1200 and hand("aim") do wait(50) end hand("") end      -- chosen is not drawn: aiming puts it into the hand
    local held = inHand(me()) ~= UNARMED
    local drawn, ms = till(14000, function() return stars() > 0 or n("PED::IS_PED_IN_COMBAT", officer, me()) == true end)
    local many = stars()
    local works                                    -- they did nothing: do the police come at all here? A shot beside them has to bring them
    if not drawn then
      for _ = 1, 3 do
        local o2 = where(officer)
        n("MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS", {x = o2.x + 1.5, y = o2.y + 1.5, z = o2.z + 1.0}, {x = o2.x + 1.5, y = o2.y + 1.5, z = o2.z - 1.0}, 1, true, GUN, me(), true, -1.0, false)
        wait(500)
      end
      works = till(10000, function() return stars() > 0 or n("PED::IS_PED_IN_COMBAT", officer, me()) == true end) == true
    end
    calm(); law(false)
    yesIf(58, not empty and (drawn == true or works), drawn == true, "seven metres before an officer: with empty hands a star %s; with the gun %s your hand %s after %.0f s, %d stars%s", word(empty), held and "in" or "NOT in", drawn and "they act" or "nothing", ms / 1000, many,
      works ~= nil and "; shots beside them in your name bring them " .. word(works) or "")
  end
  A[59] = function()                               -- the places where mods meet you on foot
    local good, seen, blind, off = 0, 0, 0, {}
    for _, k in ipairs({"hospital", "civic", "court", "dealer", "gym", "range"}) do
      for _, p in ipairs(few(kind(k))) do
        if R.left() < 5000 then break end
        local loaded = go({x = p.x, y = p.y, z = p.z + 1.4}, 4000) == true
        wait(250)
        local g = groundNear(p.x, p.y, p.z)
        local inside = (try("INTERIOR::GET_INTERIOR_FROM_ENTITY", me()) or 0) ~= 0
        seen = seen + 1
        if g and math.abs(g - p.z) <= 2 then good = good + 1 elseif not loaded or not g then blind = blind + 1 else off[#off + 1] = p.name end
        log("data spot|%s|%s|%.1f %.1f|%.0f|%s|%s", k, flat(p.name), p.x, p.y, p.z, g and string.format("%.1f", g) or "none", word(inside))
      end
    end
    yesIf(59, seen > 0 and blind * 5 <= seen, good >= (seen - blind) * 0.9, "%d of %d places have firm ground within two metres of the height on the map, %d could not be read. Without: %s", good, seen, blind, #off > 0 and flat(table.concat(off, ", ", 1, math.min(12, #off))) or "none")
  end

  -- ---------------------------------------------------------------- air and water (M60 to M62)
  A[60] = function()
    safe(true)
    local at = where(me())
    K.trip().away = true
    put({x = at.x, y = at.y, z = at.z + 260}); hold(true); wait(300)
    local v = car("maverick", {x = at.x, y = at.y, z = at.z + 255}, 0)
    if not v then return R.answer(60, "open", "no helicopter made") end
    n("ENTITY::FREEZE_ENTITY_POSITION", v, true)
    hold(false)
    n("PED::SET_PED_INTO_VEHICLE", me(), v, -1); K.trip().car = v
    local sat = till(3000, function() return S.car(me()) == v end) == true
    local inside = try("PED::GET_PED_PARACHUTE_STATE", me())
    K.trip().car, K.trip().fell = nil, true
    -- Three times on 2026-12-25 no parachute, while M15 (put into the air on foot, asked once) had one: there it was asked anew every 0.7 s,
    -- and the parachute needs 0.8 s to begin. So each way asks once and is watched, with height and state noted all the way down.
    local out, open, falling, free = false, false, nil, nil
    local WAYS = {
      {"put out, a moment, asked once", function() n("PED::_WARP_PED_OUT_OF_VEHICLE", me()) wait(1200) end},
      {"put out, all tasks ended, asked once", function() n("PED::_WARP_PED_OUT_OF_VEHICLE", me()) wait(300) n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", me(), true, true) wait(300) end},
      {"asked in the seat, then put out", function() try("TASK::TASK_PARACHUTE", me(), true, false) wait(200) n("PED::_WARP_PED_OUT_OF_VEHICLE", me()) wait(200) end, true},
    }
    for i, w in ipairs(WAYS) do
      if i > 1 then
        put({x = at.x, y = at.y, z = at.z + 260}) wait(300)
        n("PED::SET_PED_INTO_VEHICLE", me(), v, -1)
        till(3000, function() return S.car(me()) == v end)
      end
      w[2]()
      out = S.car(me()) == nil
      put({x = at.x + 14, y = at.y, z = at.z + 250})      -- beside it: it hangs still in the air, and you would stand on it
      wait(300)
      falling, free = try("PED::GET_PED_PARACHUTE_STATE", me()), try("PED::IS_PED_IN_PARACHUTE_FREE_FALL", me())
      if not w[3] then try("TASK::TASK_PARACHUTE", me(), true, false) end
      local track, noted, pulled = {}, -1000, false
      open = till(7500, function(ms)
        local s, z = try("PED::GET_PED_PARACHUTE_STATE", me()), where(me()).z - at.z
        if ms - noted >= 700 then noted = ms; track[#track + 1] = string.format("%.0f m state %s", z, tostring(s)) end
        if s == 0 and ms > 2500 and not pulled then pulled = true; try("PED::FORCE_PED_TO_OPEN_PARACHUTE", me()) end
        return (s == 1 or s == 2) or z < 60 and "low" or nil
      end)
      log("data jump|%s|out %s|%s", w[1], word(out), table.concat(track, "; "))
      if open == true then break end
      hold(true) wait(200) hold(false)
    end
    hold(true)
    shot("M60 out of the helicopter")
    yesIf(60, sat and out, open == true, "in the seat the state is %s; out at 255 m %s, then %s, free fall %s; the parachute opens %s", tostring(inside), word(out), tostring(falling), tostring(free), word(open == true))
  end
  A[61] = function()
    if not K.toSea() then return R.answer(61, "open", "no deep water found off Ocean Beach") end
    safe(true)
    local at = where(me())
    local key = S.model("prop_am_ammo_crate_01a")
    put({x = at.x, y = at.y, z = -9.0}); hold(true); wait(300)
    local deep = high(me()) or -1
    local spot = front(3)
    local thing = key and K.mine(vh.spawn_object(key, {x = spot.x, y = spot.y, z = -10.0}))
    if not thing or thing == 0 then return R.answer(61, "open", "the thing was not made") end
    n("ENTITY::FREEZE_ENTITY_POSITION", thing, true)
    wait(1500)
    local seen, from = try("ENTITY::IS_ENTITY_ON_SCREEN", thing), where(thing)
    wait(2500)
    local moved = S.there(thing) and dist(from, where(thing)) or -1
    local near = dist(where(me()), where(thing))
    shot("M61 a thing under water")
    yesIf(61, S.there(thing), seen == true and moved >= 0 and moved < 0.3, "ten metres down, %.0f m over the bottom: on the screen %s, moved %.2f m, %.1f m from you while you swim", deep, tostring(seen), moved, near)
  end
  A[62] = function()
    local here, h = where(me()), heading()
    local far = ahead(here, h, 150)
    local loaded = try("ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION", far)
    for _, m in ipairs({150, 220, 350, 500, 800, 1200}) do        -- how far the game knows ground and roads: many mods look for a place out there
      local at = ahead(here, h, m)
      local r = vh.road_near(at)
      log("data reach|%d|%s|%s", m, word(try("ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION", at) == true), r and string.format("%.0f", dist(r, at)) or "none")
    end
    local key = S.model("prop_am_chair_arm_01a")
    local thing = key and K.mine(vh.spawn_object(key, {x = far.x, y = far.y, z = far.z + 25}))
    if not thing or thing == 0 then return R.answer(62, "open", "the thing was not made") end
    local put_ = try("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", thing, true, true)
    wait(1500)
    local z = where(thing).z
    local real = groundAt(far.x, far.y, z + 1.5, 2500)
    K.trip().away = true
    yesIf(62, real ~= nil, real and math.abs(z - real) < 1.5, "150 m away: ground loaded %s, put on it %s; the thing stands at %.1f, the ground there is %.1f", tostring(loaded), tostring(put_), z, real or -1)
  end

  -- ---------------------------------------------------------------- doors, ammunition, breath of a runner (M63 to M65)
  A[63] = function()
    local works, tried, seen, found, was, locks = 0, 0, 0, 0, 0, 0
    for _, k in ipairs(few({"civic", "court", "dealer", "hospital"})) do
      for i, p in ipairs(kind(k)) do
        if i > 3 or tried >= 6 or R.left() < 12000 then break end
        go({x = p.x, y = p.y, z = p.z + 1.2}, 5000); wait(1500)
        seen = seen + 1
        local doors = vh.doors_near(p.x, p.y, p.z, 45) or {}
        found = found + #doors
        for _, d in ipairs(doors) do if d.lockable then locks = locks + 1 end end
        -- One with a lock first, of those an unlocked one; a locked one tells as much, the other way round. Not one of 52 had a lock on
        -- 2026-12-26: then a door that the game keeps as it is gets asked, as the Doors mod does.
        local function rank(d) return (d.lockable and 0 or 2) + (d.locked == false and 0 or 1) end
        table.sort(doors, function(a, b) return rank(a) < rank(b) end)
        for _, d in ipairs(doors) do
          if d.locked ~= nil and (d.lockable or d.fixed ~= nil) and math.abs(d.open or 0) < 0.05 then   -- open is a number, and 0 counts as true
            local first = d.locked ~= true         -- what it is told first; then back as it was
            local function state() for _, e in ipairs(vh.doors_near(d.x, d.y, d.z, 3) or {}) do if e.id == d.id then return e.locked end end end
            tried = tried + 1
            if not first then was = was + 1 end
            R.door = first and d.id or nil         -- should the round end here it is unlocked all the same (run.lua)
            vh.door_lock(d.id, first, not d.lockable); wait(900)
            local shut = state()
            vh.door_lock(d.id, not first, not d.lockable); wait(900)
            local back = state()
            R.door = nil
            if shut == first and back == not first then works = works + 1 end
            log("data gate|%s|%.1f %.1f %.1f|%s|yes|%s", flat(p.name), d.x, d.y, d.z, shut == first and back == not first and (first and "locked and opened again" or "unlocked and locked again") or "does not follow", word(d.fixed))
            break
          end
        end
      end
    end
    yesIf(63, tried > 0, works == tried, "%d places with %d doors, %d with a lock, %d tried (%d of them were locked): %d follow and are back as they were", seen, found, locks, tried, was, works)
  end
  A[64] = function()
    -- On you: a box of ammunition is bought by you. On somebody made the number stayed as it was (2026-12-25), so every way we know is tried.
    local gun = K.myGun()
    if not gun then return R.answer(64, "open", "you carry no gun") end
    wait(700)
    local kind_ = try("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", me(), gun)
    local function carried() return kind_ and tonumber((try("WEAPON::GET_PED_AMMO_BY_TYPE", me(), kind_))) end
    local first = carried()
    if not first then return R.answer(64, "open", "the kind of ammunition cannot be read") end
    K.trip().ammo = {kind_, first}                 -- broken off in between (a mission, a death, the part off): run.lua puts the number back
    local out, up = {}, nil
    local function way(name, does)
      local before = carried()
      does(before)
      till(1200, function() return carried() ~= before end, 100)
      local after = carried()
      out[#out + 1] = string.format("%s: %s to %s", name, tostring(before), tostring(after))
      if not up and after and before and after > before then up = name end
    end
    -- 100 before and 100 after each of them (2026-12-25): the pocket may have been full, or the number may only follow shots. So shots first.
    try("WEAPON::SET_PED_INFINITE_AMMO_CLIP", me(), false)
    way("three shots", function()
      if not hand("aim") then return end
      wait(900)
      for _ = 1, 3 do hand("aim fire"); wait(150); hand("aim"); wait(350) end
      hand("")
    end)
    way("refilled", function() try("WEAPON::_REFILL_AMMO_IN_CURRENT_PED_WEAPON", me()) end)
    way("more, with a reason", function(b) try("WEAPON::SET_PED_AMMO_BY_TYPE", me(), kind_, b + 5, 0xBC9403C8) end)      -- ITEM_ADD_REASON
    way("fewer", function(b) try("WEAPON::SET_PED_AMMO_BY_TYPE", me(), kind_, math.max(1, b - 10), 0) end)
    way("more", function(b) try("WEAPON::SET_PED_AMMO_BY_TYPE", me(), kind_, b + 5, 0) end)
    way("into the bag", function() if vh.give_item then pcall(vh.give_item, kind_, 5) end end)
    way("the gun again", function() vh.give_weapon(me(), gun) end)
    if carried() ~= first then try("WEAPON::SET_PED_AMMO_BY_TYPE", me(), kind_, first, 0) end
    K.trip().ammo = nil
    yesIf(64, true, up ~= nil, "kind 0x%X: %s; it grows by: %s", kind_, table.concat(out, "; "), up or "nothing")
  end
  -- M75: the stun gun. Asked for on 2026-12-25 the game said yes, and 0.8 s later you had none. Does it come later, does it come to somebody
  -- else, and does it stun when it is really there?
  A[75] = function()
    local STUN, ADD = 0xF591E1D5, "WEAPON::SET_CURRENT_PED_WEAPON"
    local function has(p) return n("WEAPON::HAS_PED_GOT_WEAPON", p, STUN, 0, false) == true end
    local function stunned(p) return try("PED::IS_PED_BEING_STUNNED", p, 0) == true end
    local first, who, out, works = has(me()), person(ordinary(), front(5)), {}, false
    if not who then return R.answer(75, "open", "nobody made") end
    local function given(name, p)
      local said = has(p) or vh.give_weapon(p, STUN)
      local yes_, ms = till(8000, function() return has(p) end)
      n(ADD, p, STUN, true, 0, false, false, 0)
      local held, took = till(2500, function() return vh.weapon(p) == STUN end)
      out[#out + 1] = string.format("%s: asked %s, there %s after %d ms, in the hand %s after %d ms", name, tostring(said), tostring(yes_ == true), ms, tostring(held == true), took)
      return yes_ == true
    end
    local mine = given("you", me())
    if mine then
      if hand("aim") then wait(900) hand("aim fire") wait(200) hand("aim") end
      local is, ms = till(2500, function() return stunned(who) end)
      hand("")
      shot("M75 stun gun")
      out[#out + 1] = string.format("shot by you: stunned %s after %d ms", tostring(is == true), ms)
      works = is == true
    end
    if not works and S.alive(who) then
      local a, b = S.pos(me()), S.pos(who)
      local function at(k) return {x = a.x + (b.x - a.x) * k, y = a.y + (b.y - a.y) * k, z = b.z + 0.3} end
      n("MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS", at(0.6), at(1.1), 1, true, STUN, me(), true, -1.0, false)
      local is, ms = till(2500, function() return stunned(who) end)
      out[#out + 1] = string.format("a shot by the script: stunned %s after %d ms", tostring(is == true), ms)
      works = is == true
    end
    if not mine then given("somebody made", who) end
    n(ADD, me(), UNARMED, true, 0, false, false, 0)
    yesIf(75, true, mine and works, "had it before %s; %s", tostring(first), table.concat(out, "; "))
  end
  -- M76: how long after a jump does the game know the roads? At ten of thirteen hospitals it knew none within 2.4 s (2026-12-25), and every mod
  -- that brings you somewhere looks for one.
  A[76] = function()
    local list, good, slow, texts = kind("hospital"), 0, 0, {}
    for i, p in ipairs(list) do
      if R.left() < 14000 and not R.quick or R.quick and i > 2 then break end
      put({x = p.x, y = p.y, z = p.z + 1.0})
      still()
      local first, far
      local ok, ms = till(12000, function()
        still()
        local r = vh.road_near({x = p.x, y = p.y, z = p.z}, 150)      -- without the reach two of twelve were known (2026-12-25)
        far = r and S.far(r, p) or nil
        first = first or far
        return far ~= nil and far < 150
      end, 200)
      local around = {}
      if not ok then
        for _, o in ipairs({{70, 0, 0}, {-70, 0, 0}, {0, 70, 0}, {0, -70, 0}, {0, 0, 10}}) do
          local r = vh.road_near({x = p.x + o[1], y = p.y + o[2], z = p.z + o[3]})
          around[#around + 1] = r and string.format("%.0f m", S.far(r, p)) or "none"
        end
      end
      log("data road|%s|%s|after %d ms|first answer %s|last answer %s|from the sides and higher %s", p.name, ok and "known" or "not known", ms, first and string.format("%.0f m", first) or "none", far and string.format("%.0f m", far) or "none", table.concat(around, ", "))
      if ok then good = good + 1; slow = math.max(slow, ms) end
      texts[#texts + 1] = string.format("%s %s", p.name, ok and ms .. " ms" or "never")
    end
    yesIf(76, #texts > 0, good == #texts, "%d of %d, the slowest after %d ms: %s", good, #texts, slow, table.concat(texts, "; "))
  end
  A[77] = function()                               -- SHAKE_GAMEPLAY_CAM moved the picture by one point at most (twelve names, pictures of 2026-12-25)
    safe(true)
    try("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", 0.0, 0.0)
    wait(700)
    -- The point only now: before the cut the view went another way, and on 2026-12-25 it lay beside the picture (0.0 pixels, always).
    local point, turned = ahead(where(me()), heading(), 12), 0
    local each = function() end
    local function sway(ms, size)                  -- how far the point moves on the screen, and how far the view is off afterwards
      local fx, fy, most, lastH, lastP = nil, nil, 0, 0, 0
      turned = 0
      local h0, p0 = try("CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING") or 0, try("CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH") or 0
      till(ms, function(t)
        each()
        local ch, cp = try("CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING") or 0, try("CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH") or 0
        turned = math.max(turned, math.abs(ch - h0))
        if size > 0 then                           -- only what is added is taken back: what your hand does in between stays
          local oh, op = math.sin(t / 420) * size, math.sin(t / 290) * size * 0.6
          try("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", ch - lastH + oh, cp - lastP + op)
          lastH, lastP = oh, op
        end
        local x, y = vh.world_to_screen(point.x, point.y, point.z)
        if x then
          if not fx then fx, fy = x, y end
          most = math.max(most, math.abs(x - fx) * 1920, math.abs(y - fy) * 1080)
        end
      end, 0)
      local ch, cp = try("CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING") or 0, try("CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH") or 0
      if size > 0 then try("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", ch - lastH, cp - lastP) wait(100) end
      ch, cp = try("CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING") or 0, try("CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH") or 0
      return fx and most or nil, math.max(math.abs(ch - h0), math.abs(cp - p0))
    end
    local out, stood, aimed = {}, nil, nil
    local still = sway(1500, 0)
    local moved, off = sway(4000, 0.01)
    if not still or not moved then return R.answer(77, "open", "the point in front of you cannot be seen on the screen") end
    stood = moved > still + 6 and off < 0.02
    log("data sway|standing|still %.1f pixels|swaying %.1f pixels|off by %.4f afterwards|turned %.4f", still, moved, off, turned)
    shot("M77 after the sway")
    local gun = K.myGun()
    if gun then
      n("WEAPON::SET_CURRENT_PED_WEAPON", me(), gun, true, 0, false, false, 0)
      hold(false)
      if not hand("aim") then press(AIM) end
      local free, cam, asked = 0, 0, 0             -- the key is held all the time, and both are asked in every picture: which of them knows it
      each = function()
        hand("aim") asked = asked + 1
        if try("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX") or 0) then free = free + 1 end
        if try("CAM::IS_AIM_CAM_ACTIVE") then cam = cam + 1 end
      end
      till(1200, each, 0)
      free, cam, asked = 0, 0, 0
      hand("aim")
      still = sway(900, 0) or 0
      hand("aim")
      local m2, o2 = 0, 0
      for _ = 1, 4 do hand("aim") local m, o = sway(900, 0.01) m2, o2 = math.max(m2, m or 0), math.max(o2, o) end
      shot("M77 aiming")
      each = function() end
      hand("")
      local aiming = free * 2 > asked
      log("data aimkey|pictures %d|free aiming %d|aim camera %d", asked, free, cam)
      aimed = m2 > still + 6 and o2 < 0.02
      log("data sway|aiming %s|still %.1f pixels|swaying %.1f pixels|off by %.4f afterwards|turned %.4f", word(aiming), still, m2, o2, turned)
      out = string.format("; aiming (%s): %.1f pixels, off by %.4f", word(aiming), m2, o2)
    else out = "; no gun, so not aiming" end
    yesIf(77, moved > 0 or stood, stood and aimed ~= false, "standing: %.1f pixels, %.4f off afterwards%s", moved, off, out)
  end
  A[65] = function()
    local function breath() return tonumber(try("PED::_GET_PED_STAMINA", me())) end
    local first = breath()
    if not first then return R.answer(65, "open", "the number cannot be read") end
    local at, h = where(me()), heading()
    if not hand("run") then n("TASK::TASK_GO_TO_COORD_ANY_MEANS", me(), ahead(at, h, 60), 3.0, nil, false, 0, -1.0) end
    local least, sprint = first, false
    till(12000, function()
      hand("run")
      sprint = sprint or try("TASK::IS_PED_SPRINTING", me()) == true
      least = math.min(least, breath() or least)
    end, 200)
    hand("")
    local way = S.far(at, where(me()))
    n("TASK::CLEAR_PED_TASKS", me(), false, false)
    K.trip().away = true
    local tired = least
    wait(2500)
    yesIf(65, way > 40 or R.quick and way > 15, tired < first, "at rest %.1f of %s, after %.0f m %.1f (the game calls it running: %s), two seconds later %.1f", first, tostring(try("PED::_GET_PED_MAX_STAMINA", me())), way, tired, tostring(sprint), breath() or -1)
  end
end

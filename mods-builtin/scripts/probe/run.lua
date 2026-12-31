-- The round: answers the open questions (questions.lua) one after the other, without the player, inside a time budget.
-- Each answer is one line "measure: M<nr> yes|no|open <values>"; every place of the round through the entrances is one line
-- "measure: data place|..." (tools/read_measurements.py makes tables of both). The answers are kept in measurements.txt, so the page
-- shows them after a restart, and what has been answered with yes or no is not asked again.
-- Meanwhile no stars can come (the highest wanted level is 0), but for the questions about the police themselves. It stops at once when a
-- mission begins, when you are somebody else or dead. Whatever happens: what it made goes away, and you stand where you began, with your
-- gun, your health and your air. The release test gives a list instead (o.list, menu/release_rounds.inc): it is told when each question
-- begins and ends, no question takes longer than it may, and a mission is waited for up to three minutes.
-- M1 to M37 are measured here, the others in more.lua.
return function(vh, S, M, QUESTIONS, places, arms)
  local FILE, BUDGET, UNARMED, LATE = "measurements.txt", 1500000, 0x5595784F, "it took too long"
  local RAN_BEFORE = {}                            -- postures that ran on 2026-12-24
  for name in ([[arms box_down dog_bark browse camera cheer dog_beg clipboard dance_rock drink drunk dog_eat dog_growl guard hood dog_howl map on_hood phone photo
    dog_sit dog_sleep shelf shopkeeper dog_sniff squats stretch windshield]]):gmatch("%S+") do RAN_BEFORE[name] = true end
  local n, try, mine, clean, around, person, ordinary = M.tools.n, M.tools.try, M.tools.mine, M.tools.clean, M.tools.around, M.tools.person, M.tools.ordinary
  local R = {questions = QUESTIONS, arms = arms, places = places, state = {}, last = {}, on = false, now = nil, halt = nil, quick = false, shot = nil, changed = function() end}
  local A = {}                                     -- number of a question -> its measurement
  local trip                                       -- what is given back at the end
  -- begins every line. The tests of the recorder put another word here: what they make up must never look like an answer of the game.
  R.begins = "measure: "
  local function log(fmt, ...) vh.log(R.begins .. string.format(fmt, ...)) end
  R.log = log
  local function flat(text) return (tostring(text):gsub("[|\r\n\t]", " ")) end

  -- ---------------------------------------------------------------- the answers
  local stands = {}                                -- of a question whose measuring was changed (rounds.txt): only answers of the newest stand count
  for stand, list in ("\n" .. (vh.read_file("rounds.txt") or "")):gmatch("\nstand|(%d+)|([%d ]+)") do
    for nr in list:gmatch("%d+") do stands[math.tointeger(tonumber(nr))] = math.tointeger(tonumber(stand)) end
  end
  local function load_()
    local text = vh.read_file(FILE)
    for line in (text or ""):gmatch("[^\r\n]+") do
      local nr, verdict, stand, what = line:match("^M(%d+)|(%a+)@?(%d*)|(.*)$")
      nr = nr and math.tointeger(tonumber(nr))
      if nr and (verdict == "yes" or verdict == "no" or verdict == "open") and (tonumber(stand) or 1) >= (stands[nr] or 1) then R.state[nr] = {verdict, what} end
    end
  end
  local function save()
    local out = {"# Answers of Game probe: number|yes, no or open|values"}
    for _, q in ipairs(QUESTIONS) do local s = R.state[q.nr]; if s then out[#out + 1] = string.format("M%d|%s%s|%s", q.nr, s[1], stands[q.nr] and "@" .. stands[q.nr] or "", s[2]) end end
    local ok, why = pcall(vh.write_file, FILE, table.concat(out, "\n") .. "\n")
    if not ok then log("the answers could not be written: %s", tostring(why)) end
  end
  function R.answer(nr, verdict, fmt, ...)
    local text = flat(select("#", ...) > 0 and string.format(fmt, ...) or fmt)
    log("M%d %s %s", nr, verdict, text)
    if verdict ~= "open" or not R.last[nr] then R.last[nr] = verdict end
    local old = R.state[nr]
    if verdict == "open" and old and old[1] ~= "open" then return end      -- a better answer stays
    R.state[nr] = {verdict, text}
    save()
    R.changed(nr)
  end
  local function yes(nr, ok, fmt, ...) R.answer(nr, ok and "yes" or "no", fmt, ...) end
  -- The same, when what the question is about really happened. If it did not, a no would be a guess: it stays open.
  local function yesIf(nr, happened, ok, fmt, ...) if happened then yes(nr, ok, fmt, ...) else R.answer(nr, "open", fmt, ...) end end
  function R.of(q)                                 -- verdict, values
    local s = R.state[q.nr] or q.known
    if s then return s[1], s[2] end
    return "open", "not measured yet"
  end

  -- ---------------------------------------------------------------- may it go on; time
  local function trouble()
    if R.halt then return R.halt end
    local me = S.me()
    if not me or me ~= trip.ped then return "you are somebody else now" end
    if n("ENTITY::IS_ENTITY_DEAD", me) then return "you died" end
    if vh.has("mission") and vh.mission() == true then return "a mission began" end
    if not trip.law and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then return "the police are after you" end
    if R.limit and vh.ticks() > R.limit then return LATE end
  end
  local function stars() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", trip.ped) or 0 end
  local function calm() n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", trip.ped) end
  local function law(on)                           -- on: the game's police may come, for the questions about them
    trip.law, trip.lawed = on, on or trip.lawed
    n("PLAYER::SET_MAX_WANTED_LEVEL", on and 5 or 0)
    n("PLAYER::SET_POLICE_IGNORE_PLAYER", trip.ped, not on)
    if not on then n("PLAYER::SET_EVERYONE_IGNORE_PLAYER", trip.ped, false) end
  end
  local function wait(ms)
    if R.quick then ms = math.min(ms, 60) end
    local till = vh.ticks() + ms
    repeat
      vh.wait(math.max(0, math.min(200, till - vh.ticks())))
      local why = trouble()
      if why then error({stop = why}, 0) end
    until vh.ticks() >= till
  end
  local function till(ms, fn, step)                -- waits until fn() says something; what it said, and after how long
    if R.quick then ms = math.min(ms, 200) end
    local from = vh.ticks()
    while true do
      local v = fn(vh.ticks() - from)
      if v or vh.ticks() - from >= ms then return v, vh.ticks() - from end
      wait(step or 100)
    end
  end
  local function shot(name) if R.shot then R.shot(name) end end

  -- ---------------------------------------------------------------- you: moved, held, protected, and given back
  local function put(at)                           -- whoever moves you notes it here, so that you are taken back
    trip.away = true
    local v = {x = at.x + 0.0, y = at.y + 0.0, z = at.z + 0.0}
    n("STREAMING::REQUEST_COLLISION_AT_COORD", v)
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", trip.ped, v, false, false, false, 0.0)
  end
  local function hold(on) trip.held = on; n("ENTITY::FREEZE_ENTITY_POSITION", trip.ped, on) end
  local function safe(on) trip.safe = on; n("ENTITY::SET_ENTITY_INVINCIBLE", trip.ped, on) end
  local function still() n("ENTITY::SET_ENTITY_VELOCITY", trip.ped, {x = 0.0, y = 0.0, z = 0.0}) end
  local function go(at, most)                      -- held there until the ground is loaded
    safe(true); hold(true); put(at)
    return till(most or 8000, function(t) return t > (R.quick and 20 or 300) and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", trip.ped) == true end)
  end
  -- Everything that was changed on you. calm: vh.wait may be used; when the mod stops it may not.
  local function giveBack(calm)
    local t = trip
    if not t then return end
    local me = S.me()
    if R.door then vh.door_lock(R.door, false, true); R.door = nil end
    if t.lawed then                                -- a star of these questions may still come when the law is shut out again
      t.lawed = nil
      if S.there(t.ped) then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", t.ped) end      -- not calm(): that name is the argument here
      law(false)
    end
    n("WEAPON::SET_PED_INFINITE_AMMO_CLIP", t.ped, false)
    if me ~= t.ped or n("ENTITY::IS_ENTITY_DEAD", t.ped) then      -- somebody else now, or dead: only let go
      if S.there(t.ped) then n("ENTITY::FREEZE_ENTITY_POSITION", t.ped, false); n("ENTITY::SET_ENTITY_INVINCIBLE", t.ped, false) end
      t.car, t.air, t.away, t.held, t.gun, t.health, t.safe, t.ammo = nil, nil, nil, nil, nil, nil, nil, nil
    elseif S.there(me) then
      if t.car then n("PED::_WARP_PED_OUT_OF_VEHICLE", me); t.car = nil; if calm then vh.wait(300) end end
      if t.air then n("PED::SET_PED_MAX_TIME_UNDERWATER", me, 30.0); t.air = nil end      -- the game's usual breath
      if t.away then
        still()
        if t.fell then n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", me, true, false); t.fell = nil end
        n("ENTITY::FREEZE_ENTITY_POSITION", me, true)
        put({x = t.at.x, y = t.at.y, z = t.at.z + (calm and 0 or 0.5)})
        n("ENTITY::SET_ENTITY_HEADING", me, t.heading)
        for i = 1, calm and 40 or 0 do
          vh.wait(R.quick and 20 or 200)
          if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", me) then break end
          if S.me() ~= t.ped then break end
        end
        t.away, t.held = nil, true
      end
      if S.me() == t.ped then
        if t.held then still(); n("ENTITY::FREEZE_ENTITY_POSITION", me, false); t.held = nil end
        if t.gun then n("WEAPON::SET_CURRENT_PED_WEAPON", me, t.gun, true, 0, false, false, 0); t.gun = nil end
        if t.ammo then pcall(n, "WEAPON::SET_PED_AMMO_BY_TYPE", me, t.ammo[1], t.ammo[2], 0); t.ammo = nil end      -- M64 was broken off: the number of before
        if t.health and (n("ENTITY::GET_ENTITY_HEALTH", me) or 0) < t.health and not n("ENTITY::IS_ENTITY_DEAD", me) then n("ENTITY::SET_ENTITY_HEALTH", me, t.health, nil, false, false) end
        t.health = nil
        if t.safe then n("ENTITY::SET_ENTITY_INVINCIBLE", me, false); t.safe = nil end
      end
    end
  end
  local function over()                            -- the law as before
    if not trip then return end
    n("PLAYER::SET_MAX_WANTED_LEVEL", trip.most)
    if S.me() == trip.ped then n("PLAYER::SET_POLICE_IGNORE_PLAYER", trip.ped, false) end
    trip = nil
  end

  -- ---------------------------------------------------------------- small things the measurements share
  local function front(r, side) return around(side and (side < 0 and 1 or 3) or 1, side and 3 or 1, r) end
  local function heading() local turn = n("CAM::GET_GAMEPLAY_CAM_ROT", 2); return turn and turn.z or n("ENTITY::GET_ENTITY_HEADING", trip.ped) or 0 end
  local function ahead(at, h, along, right)       -- a heading of 0 looks north
    return {x = at.x - math.sin(h) * along + math.cos(h) * (right or 0), y = at.y + math.cos(h) * along + math.sin(h) * (right or 0), z = at.z}
  end
  local function car(name, at, h)
    local key = S.model(name)
    local v = key and mine(vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, h or 0))
    if v and v ~= 0 then n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", v, true, true); return v end
  end
  local function health(e) return n("ENTITY::GET_ENTITY_HEALTH", e) or 0 end
  local function inHand(ped) local w = vh.weapon(ped); return w and w ~= 0 and w or UNARMED end
  local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end

  -- ---------------------------------------------------------------- M1 postures, M3 many people
  A[1] = function()
    local only = {}
    for name in pairs(S.poses) do if not RAN_BEFORE[name] and not name:find("^cat_") then only[name] = true end end
    M.poseShot = R.shot
    M.row("poses")(only, R.quick and 200 or 12000)
    local ran = M.ran
    yesIf(1, ran[1] > 0, ran[1] * 2 >= ran[2], "%d of the %d that did not start before run: %s", ran[1], ran[2], ran[3])
  end
  A[3] = function()
    M.row("crowd")(R.quick and {2} or {18, 24})
    local c = M.crowd
    yesIf(3, c.have >= (R.quick and 2 or 20), c.last >= c.base * 0.67, "%.1f fps without, %.1f with %d people; the pauses stand in the line crowd", c.base, c.last, c.have)
  end

  -- ---------------------------------------------------------------- M15 parachute
  local function fall(ped, high, most, low)        -- states on the way, the fastest and the last speed down
    local states, seen, fast, last, z, t = {}, {}, 0, 0, S.pos(ped).z, vh.ticks()
    till(most, function(ms)
      if not S.alive(ped) then return true end
      local s, now, at = tostring(try("PED::GET_PED_PARACHUTE_STATE", ped)), S.pos(ped).z, vh.ticks()
      if not seen[s] then seen[s] = true; states[#states + 1] = string.format("%s at %.1f s", s, ms / 1000) end
      if at - t >= 400 then last = (z - now) * 1000 / (at - t); fast = math.max(fast, last); z, t = now, at end
      return now < low
    end, 100)
    return (seen["1"] or seen["2"]) and true or false, table.concat(states, ", "), fast, last
  end
  A[15] = function()
    safe(true)
    local at = front(14)
    local other = person(ordinary(), {x = at.x, y = at.y, z = at.z + 150})
    local a, aText = false, "nobody made"
    if other then
      try("TASK::TASK_PARACHUTE", other, true, false)
      local open, states, fast, last = fall(other, 150, 9000, at.z + 4)
      a, aText = open, string.format("states %s; down %.0f, at last %.0f m/s", states, fast, last)
      clean()
    end
    local from = trip.at
    trip.away, trip.fell = true, true
    put({x = from.x, y = from.y, z = from.z + 300})
    wait(300)
    try("TASK::TASK_PARACHUTE", trip.ped, true, false)
    local open, states = fall(trip.ped, 300, 2500, from.z + 90)
    local free = try("PED::IS_PED_IN_PARACHUTE_FREE_FALL", trip.ped)
    if not open and S.pos(trip.ped).z > from.z + 120 then try("PED::FORCE_PED_TO_OPEN_PARACHUTE", trip.ped) end
    local open2, states2, fast, last = fall(trip.ped, 300, 6000, from.z + 60)
    still(); hold(true)                            -- the picture takes a moment, and the ground does not wait
    shot("M15 parachute")
    yesIf(15, open or open2 or fast > 5, open or open2, "you: states %s, then %s; free fall %s; down %.0f, at last %.0f m/s. Somebody made: %s (%s). The item has no known name", states, states2, tostring(free), fast, last, a and "opened" or "not opened", aText)
  end

  -- ---------------------------------------------------------------- the water: M16 air, M36 depth, M21 a gun
  local sea
  local BEACH = {x = 2010.0, y = 605.3, z = 2.0}   -- Ocean Beach (menu/travel_goals.h)
  local function wet() return n("ENTITY::IS_ENTITY_IN_WATER", trip.ped) == true end
  local function toSea()                           -- you float in deep water, or false
    if not sea then
      go(BEACH)
      hold(false)
      for _, d in ipairs({180, 300, 420}) do
        for _, a in ipairs({0, 45, -45, 90, -90, 135, -135, 180}) do
          local p = {x = BEACH.x + math.cos(math.rad(a)) * d, y = BEACH.y + math.sin(math.rad(a)) * d, z = -4.0}
          put(p); still(); wait(450)
          if wet() and S.pos(trip.ped).z > -9 then sea = p; log("deep water at %.0f %.0f", p.x, p.y); return true end
        end
        if R.quick then break end
      end
      return false
    end
    go(sea); hold(false)
    return till(3000, wet)
  end
  local function breath() return tonumber(try("PED::_0x25E96F6F9C85BA19", trip.ped)) or -1 end
  local function dive(depth) if math.abs(S.pos(trip.ped).z + depth) > 1.5 then put({x = sea.x, y = sea.y, z = -depth}) still() end end
  A[16] = function()
    if not toSea() then return R.answer(16, "open", "no deep water found off Ocean Beach") end
    safe(false)
    trip.health = health(trip.ped)
    trip.air = true
    n("PED::SET_PED_MAX_TIME_UNDERWATER", trip.ped, 30.0)
    local list, next_ = {}, 0
    till(10000, function(ms)
      dive(3.5)
      if ms >= next_ then next_ = next_ + 1000; list[#list + 1] = string.format("%.1f", breath()) end
      return health(trip.ped) < trip.health * 0.8
    end, 200)
    local under, before = n("PED::IS_PED_SWIMMING_UNDER_WATER", trip.ped), breath()
    n("PED::SET_PED_MAX_TIME_UNDERWATER", trip.ped, 90.0)
    till(1500, function() dive(3.5) end)
    local after = breath()
    shot("M16 under water")
    local falls = (tonumber(list[1]) or 0) - before > 1
    yesIf(16, under == true, falls and after - before > 5, "under water %s; each second %s; with 90 s set %.1f -> %.1f", tostring(under), table.concat(list, " "), before, after)
  end
  A[36] = function()
    if not toSea() then return R.answer(36, "open", "no deep water found off Ocean Beach") end
    safe(false)
    local full = health(trip.ped)
    trip.health, trip.air = full, true
    n("PED::SET_PED_MAX_TIME_UNDERWATER", trip.ped, 60.0)
    local out, harm, reached = {}, false, 0
    for _, depth in ipairs({8, 15, 25}) do
      put({x = sea.x, y = sea.y, z = -depth}); still()
      harm = till(3000, function() dive(depth) return health(trip.ped) < full * 0.9 end, 200) or false
      reached = math.max(reached, -S.pos(trip.ped).z)
      out[#out + 1] = string.format("%d m: at %.1f, health %d of %d, under water %s", depth, S.pos(trip.ped).z, health(trip.ped), full, tostring(n("PED::IS_PED_SWIMMING_UNDER_WATER", trip.ped)))
      if harm then break end
    end
    R.answer(36, harm and "no" or reached > 20 and "yes" or "open", "%s", table.concat(out, "; "))
  end

  -- ---------------------------------------------------------------- guns: M19 to M23
  -- Draws a gun, puts it away and watches it for two seconds. Answers: is it clean, and the words for the log.
  local function away(ped, gun)
    n("WEAPON::SET_CURRENT_PED_WEAPON", ped, gun, true, 0, false, false, 0)
    -- Chosen is not drawn: the game puts it into the hand only when somebody aims (seen on 2026-12-25). You aim with the real mouse, others by a task.
    local out = till(1000, function() return inHand(ped) == gun end)
    if not out and not R.quick then
      if ped == trip.ped then
        if R.said and not S.car(ped) then for _ = 1, 3 do R.said("hand aim") wait(400) end R.said("hand ") end
      else
        local p, h = S.pos(ped), n("ENTITY::GET_ENTITY_HEADING", ped) or 0
        try("TASK::TASK_GO_TO_COORD_WHILE_AIMING_AT_COORD", ped, {x = p.x + 0.3, y = p.y, z = p.z}, {x = p.x - math.sin(h) * 8, y = p.y + math.cos(h) * 8, z = p.z + 0.3}, 1.0, 0.5, 1, 0, 0, nil)
      end
      out = till(3000, function() return inHand(ped) == gun end)
      if ped ~= trip.ped then n("TASK::CLEAR_PED_TASKS", ped, false, false) end
    end
    wait(700)
    n("WEAPON::SET_CURRENT_PED_WEAPON", ped, UNARMED, true, 0, false, false, 0)
    local gone, ms = till(3000, function() return inHand(ped) == UNARMED end, 50)
    local flips, was = 0, inHand(ped)
    till(2000, function() local w = inHand(ped); if w ~= was then flips, was = flips + 1, w end end, 50)
    return out and gone and ms <= 1000 and flips == 0, string.format("in the hand %s, gone %s after %d ms, came back %d times", tostring(out), tostring(gone), ms, flips), out
  end
  local function myGun()
    local held = inHand(trip.ped)
    local gun = held ~= UNARMED and held or n("WEAPON::GET_BEST_PED_WEAPON", trip.ped, false, false)
    trip.gun = held
    if gun and gun ~= 0 and gun ~= UNARMED and (held ~= UNARMED or n("WEAPON::HAS_PED_GOT_WEAPON", trip.ped, gun, 0, false) == true) then return gun end
    if not R.said then return nil end               -- only in the release test: no function takes a gun away again, so nobody else is given one
    vh.give_weapon(trip.ped, 0x5875B5DC)            -- Klose K17
    log("you carry no gun: you were given a Klose K17 for the questions about guns")
    return till(2000, function() return n("WEAPON::HAS_PED_GOT_WEAPON", trip.ped, 0x5875B5DC, 0, false) == true end) and 0x5875B5DC or nil
  end
  local function mineAway(nr, where)
    local gun = myGun()
    if not gun then return R.answer(nr, "open", "you carry no gun") end
    local ok, text, drawn = away(trip.ped, gun)
    if not drawn and where ~= "on foot" then return R.answer(nr, "yes", "%s: the game does not let the gun into the hand; %s", where, text) end
    yesIf(nr, drawn, ok, "%s: %s", where, text)
  end
  A[19] = function() mineAway(19, "on foot") end
  A[20] = function()
    local at = front(6)
    local v = car("stanier", at, heading())
    if not v then return R.answer(20, "open", "no car made") end
    wait(600)
    n("PED::SET_PED_INTO_VEHICLE", trip.ped, v, -1)
    trip.car = v
    if not till(3000, function() return S.car(trip.ped) == v end) then return R.answer(20, "open", "you did not get into the car") end
    mineAway(20, "at the wheel")
  end
  A[21] = function()
    if not toSea() then return R.answer(21, "open", "no deep water found off Ocean Beach") end
    put({x = sea.x, y = sea.y, z = -0.4}); wait(1500)
    mineAway(21, "in the water")
  end
  local function armed(at)
    local ped = person(ordinary(), at)
    if ped then vh.give_weapon(ped, 0x5875B5DC) end      -- Klose K17
    return ped
  end
  A[22] = function()
    local at = front(8)
    local v = car("stanier", at, heading() + math.pi / 2)
    local ped = armed(front(6))
    if not v or not ped then return R.answer(22, "open", "car or person not made") end
    wait(800)
    try("TASK::TASK_PUT_PED_DIRECTLY_INTO_COVER", ped, S.pos(ped), 8000, false, 0.0, true, true, 0, false, false, false)
    wait(2500)
    local best = n("WEAPON::GET_BEST_PED_WEAPON", ped, false, false)
    local ok, text = away(ped, best)
    shot("M22 cover")
    R.answer(22, "open", "somebody we made: %s, %s. For yourself use the row on the page", ok and "clean" or "not clean", text)
  end
  function R.coverByHand(ms)                       -- ten seconds to take cover with a gun in the hand, or MS when you are there already
    if R.on then return vh.notify("Game probe: the round is running") end
    if not ms then vh.notify("Game probe: take cover with a gun in your hand. In ten seconds it is put away") end
    vh.after(ms or 10000, function()
      local ped = S.me()
      if R.on or not ped or vh.has("mission") and vh.mission() == true then return end
      local gun = inHand(ped)
      if gun == UNARMED then return vh.notify("Game probe: there was no gun in your hand") end
      n("WEAPON::SET_CURRENT_PED_WEAPON", ped, UNARMED, true, 0, false, false, 0)
      local from, gone, flips, was = vh.ticks(), nil, 0, nil
      while vh.ticks() - from < 4000 do
        local w = inHand(ped)
        if w == UNARMED and not gone then gone = vh.ticks() - from end
        if gone and was and w ~= was then flips = flips + 1 end
        was = w
        vh.wait(50)
      end
      yes(22, gone and gone <= 1000 and flips == 0, "you, in cover: gone after %s ms, came back %d times", tostring(gone), flips)
      vh.notify("Game probe: M22 is answered")
    end)
  end
  A[23] = function()
    local ped = person(ordinary(), front(6))
    if not ped then return R.answer(23, "open", "nobody made") end
    local function count() local c, t = 0, vh.clock() for _, a in ipairs(arms) do if n("WEAPON::HAS_PED_GOT_WEAPON", ped, a.key, 0, false) == true then c = c + 1 end end return c, vh.clock() - t end
    local before = count()
    vh.give_weapon(ped, 0x5875B5DC)
    local seen, ms = till(3000, function() local c = count() return c > before end, 50)
    local after, cost = count()
    yes(23, seen and cost < 1, "%d weapons before, %d after, seen after %d ms; asking for all %d costs %.2f ms", before, after, ms, #arms, cost)
  end

  -- ---------------------------------------------------------------- M17 who shot, M25 who killed an animal, M18 who stole
  local function bullet(by, at, weapon)            -- from two metres off, in the name of BY
    local p = S.pos(at)
    n("MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS", {x = p.x + 2.0, y = p.y, z = p.z + 0.5}, {x = p.x, y = p.y, z = p.z + 0.1}, 500, true, weapon, by, true, -1.0, false)
  end
  local function whoKilled(by, victim, weapon)
    for _ = 1, 4 do
      if S.alive(victim) then bullet(by, victim, weapon) end
      if till(1200, function() return not S.alive(victim) end) then break end
    end
    local source = try("PED::GET_PED_SOURCE_OF_DEATH", victim)
    local right = source == by
    return right, S.there(victim) and not S.alive(victim), string.format("dead %s, killed by the right one %s, damaged by them %s, cause 0x%X", tostring(S.there(victim) and not S.alive(victim)), tostring(right),
      tostring(try("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", victim, by, true, true)), try("PED::GET_PED_CAUSE_OF_DEATH", victim) or 0)
  end
  A[17] = function()
    local a, b, c = armed(front(9, -1)), person(ordinary(), front(9)), person(ordinary(), front(9, 1))
    if not a or not b or not c then return R.answer(17, "open", "people not made") end
    safe(true)
    wait(800)
    local weapon = 0x5875B5DC                      -- the one armed() gives; what the game calls their best did not hurt anybody (2026-12-25)
    local one, oneDead, oneText = whoKilled(a, b, weapon)
    local two, twoDead, twoText = whoKilled(trip.ped, c, weapon)
    yesIf(17, oneDead and twoDead, one and two, "by somebody made: %s; in your name: %s", oneText, twoText)
  end
  A[25] = function()
    local a, key = armed(front(9, -1)), S.model({"crm_deer_whitetailed_m_00", "crm_raccoon_northern_m_00"})
    local at = front(8)
    local animal = key and mine(vh.spawn_ped(key, {x = at.x, y = at.y, z = at.z + 0.3}, 0))
    if not a or not animal or animal == 0 then return R.answer(25, "open", "person or animal not made") end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", animal, true)
    wait(800)
    local right, dead, text = whoKilled(a, animal, 0x5875B5DC)      -- as in 17; and the deer, a raccoon is too low to be hit
    yesIf(25, dead, right, "%s; dressed %s, emptied %s", text, tostring(try("PED::_IS_ANIMAL_SKINNED", animal)), tostring(try("ENTITY::_IS_ENTITY_FULLY_LOOTED", animal)))
  end
  A[18] = function()
    local v = car("stanier", front(9), heading() + math.pi / 2)
    local owner, thief = person(ordinary(), front(6, -1)), person(ordinary(), front(6, 1))
    if not v or not owner or not thief then return R.answer(18, "open", "car or people not made") end
    n("PED::SET_PED_INTO_VEHICLE", owner, v, -1)
    wait(1000)
    local before = try("VEHICLE::IS_VEHICLE_STOLEN", v)
    -- On 2026-12-25 the thief did not take a step with the flags 9 (1: on foot to the door, 8: whoever sits there is pulled out). So one after the
    -- other, each with how far they came; the first that moves them to the wheel ends it.
    try("VEHICLE::SET_VEHICLE_DOORS_LOCKED", v, 1)
    local pulls, named, victim, sits = false, false, false, false
    for _, w in ipairs({{"flags 9", 2.0, 9}, {"flags 8", 1.0, 8}, {"flags 1", 1.0, 1}, {"flags 0", 1.5, 0}, {"flags 9, free to act", 2.0, 9, true}}) do
      local from = S.pos(thief)
      if w[4] then n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", thief, false) end
      n("TASK::CLEAR_PED_TASKS", thief, false, false)
      wait(300)
      n("TASK::TASK_ENTER_VEHICLE", thief, v, 9000, -1, w[2], w[3])
      till(w[4] and 9000 or 7000, function()
        pulls = pulls or try("PED::IS_PED_JACKING", thief) == true
        named = named or try("PED::GET_PEDS_JACKER", owner) == thief
        victim = victim or try("PED::GET_JACK_TARGET", thief) == owner
        sits = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == thief
        return sits
      end)
      log("data theft|%s|moved %.1f m|%.1f m from the car|pulls %s|sits %s", w[1], dist(from, S.pos(thief)), dist(S.pos(thief), S.pos(v)), tostring(pulls), tostring(sits))
      if sits or pulls then break end
    end
    -- Nobody made for it ever took a step while somebody sat at the wheel (three runs on 2026-12-25). What the mods need is the other half anyway:
    -- does the game name you when you pull somebody out?
    local me, byMe, meNamed, meVictim, meSits = trip.ped, false, false, false, false
    if not (sits or pulls) then
      local from = S.pos(me)
      n("TASK::TASK_ENTER_VEHICLE", me, v, 9000, -1, 2.0, 8)
      till(9000, function()
        byMe = byMe or try("PED::IS_PED_JACKING", me) == true or try("PED::IS_PED_BEING_JACKED", owner) == true
        meNamed = meNamed or try("PED::GET_PEDS_JACKER", owner) == me
        meVictim = meVictim or try("PED::GET_JACK_TARGET", me) == owner
        meSits = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == me
        return meSits
      end)
      shot("M18 you")
      log("data theft|you|moved %.1f m|%.1f m from the car|pulls %s|named %s|victim %s|sits %s|stolen %s", dist(from, S.pos(me)), dist(S.pos(me), S.pos(v)), tostring(byMe), tostring(meNamed), tostring(meVictim),
        tostring(meSits), tostring(try("VEHICLE::IS_VEHICLE_STOLEN", v)))
      n("TASK::CLEAR_PED_TASKS", me, false, false)
      if S.car(me) then try("PED::_WARP_PED_OUT_OF_VEHICLE", me) wait(600) end
    end
    local alone = false                          -- the same thief at the empty wheel: does the owner in the seat stop them, or nothing at all moves them
    if not (sits or pulls) then
      try("PED::_WARP_PED_OUT_OF_VEHICLE", owner)
      wait(600)
      local from = S.pos(thief)
      n("TASK::TASK_ENTER_VEHICLE", thief, v, 9000, -1, 2.0, 1)
      till(9000, function() alone = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == thief return alone end)
      log("data theft|nobody at the wheel|moved %.1f m|%.1f m from the car|sits %s", dist(from, S.pos(thief)), dist(S.pos(thief), S.pos(v)), tostring(alone))
    end
    shot("M18 theft")
    yesIf(18, sits or pulls or meSits or byMe, named or victim or meNamed or meVictim, "you pull somebody out: seen %s, you named %s, the victim named %s, at the wheel %s. Somebody made for it: pulling out seen %s, the thief named %s, the victim named %s, the thief sits at the wheel %s, at an empty one %s; the car counts as stolen: %s before, %s after",
      tostring(byMe), tostring(meNamed), tostring(meVictim), tostring(meSits), tostring(pulls), tostring(named), tostring(victim), tostring(sits), tostring(alone), tostring(before), tostring(try("VEHICLE::IS_VEHICLE_STOLEN", v)))
  end

  -- M74: does somebody walk to a car and get in when told to? Twenty mods rely on it, and in no log up to 2026-12-25 did anybody do it: either
  -- they were seated in the end, or nobody looked. An empty car, one way of telling after the other, each with somebody new.
  A[74] = function()
    safe(true)
    local ENTER, STATUS = "TASK::TASK_ENTER_VEHICLE", "TASK::GET_SCRIPT_TASK_STATUS"
    local v = car("stanier", front(9, 3), heading() + math.pi / 2)
    if not v then return R.answer(74, "open", "no car made") end
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", v, true, 0, false)
    try("VEHICLE::SET_VEHICLE_DOORS_LOCKED", v, 1)
    wait(1000)
    local function running(p)                      -- the numbers of the tasks that run for them: did the game take the order at all?
      local out = {}
      for i = 0, R.quick and 5 or 300 do if try(STATUS, p, i, true) == 1 then out[#out + 1] = tostring(i) end end
      return #out > 0 and table.concat(out, " ") or "none"
    end
    local WAYS = {
      {"as the mods do", function(p) n(ENTER, p, v, 9000, 0, 1.0, 1) end},
      {"no flag", function(p) n(ENTER, p, v, 9000, 0, 1.5, 0) end},
      {"no time limit", function(p) n(ENTER, p, v, -1, 0, 2.0, 1) end},
      {"the wheel", function(p) n(ENTER, p, v, 9000, -1, 1.0, 1) end},
      {"free to act", function(p) n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false) n(ENTER, p, v, 9000, 0, 1.0, 1) end},
      {"beside the door", function(p) n(ENTER, p, v, 9000, 0, 1.0, 1) end, true},
      {"only walking", function(p) n("TASK::TASK_GO_TO_ENTITY", p, v, -1, 1.5, 1.0) end},      -- says whether they walk at all
    }
    local texts, best, made = {}, nil, 0
    for _, w in ipairs(WAYS) do
      if R.left() < 11000 and not R.quick then break end
      local p = person(ordinary(), front(4, -3))
      if p then
        made = made + 1
        wait(700)
        if w[3] then
          local side = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", v, {x = 1.7, y = 0.2, z = 0.0})
          if side then n("ENTITY::SET_ENTITY_COORDS", p, side, false, false, false, false, -1.0) wait(500) end
        end
        local from = S.pos(p)
        w[2](p)
        wait(400)
        local tasks, sits = running(p), false
        local _, ms = till(8000, function() sits = S.car(p) == v return sits end)
        log("data enter|%s|moved %.1f m|sits %s|tasks %s", w[1], dist(from, S.pos(p)), tostring(sits), tasks)
        texts[#texts + 1] = string.format("%s: %s", w[1], sits and "sits" or string.format("%.1f m walked", dist(from, S.pos(p))))
        if sits then best = best or w[1]; if best == w[1] then shot("M74 in the car") end end
        n("PED::_WARP_PED_OUT_OF_VEHICLE", p)
        wait(200)
        vh.delete(p)
        wait(200)
      end
    end
    yesIf(74, made >= (R.quick and 1 or 4), best ~= nil, "%s. The first way that works: %s", table.concat(texts, "; "), best or "none")
  end

  -- ---------------------------------------------------------------- M24 animals, M27 a fight
  A[24] = function()
    safe(true)
    local names = {"crm_raccoon_northern_m_00", "crm_opossum_virginia_m_00", "crm_deer_whitetailed_m_00", "crm_boar_wild_m_00", "crm_coyote_m_00", "crr_alligator_american_m_00", "crm_panther_florida_m_00"}
    local good, out = 0, {}
    for i, name in ipairs(names) do
      local key, at = S.model(name), around(i, #names, 11)
      local e = key and mine(vh.spawn_ped(key, {x = at.x, y = at.y, z = at.z + 0.4}, 0))
      if e and e ~= 0 then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", e, true)
        local from = S.pos(e)
        wait(2500)
        local lives, animal = S.alive(e), try("ENTITY::GET_IS_ANIMAL", e)
        if lives and animal == true then good = good + 1 end
        out[#out + 1] = string.format("%s: alive %s, animal %s, moved %.1f m", name:match("^cr%a_(%a+)"), tostring(lives), tostring(animal), S.there(e) and dist(from, S.pos(e)) or -1)
      else out[#out + 1] = (name:match("^cr%a_(%a+)") or name) .. ": not made" end
    end
    shot("M24 animals")
    yes(24, good >= 5, "%d of %d; %s", good, #names, table.concat(out, "; "))
  end
  A[27] = function()
    local a, b = person(ordinary(), front(6, -1)), person(ordinary(), front(6, 1))
    if not a or not b then return R.answer(27, "open", "people not made") end
    wait(600)
    n("TASK::TASK_COMBAT_PED", a, b, 0, 0, 0, 0); n("TASK::TASK_COMBAT_PED", b, a, 0, 0, 0, 0)
    local most = math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", a, false) or 1)
    local fists = false
    local hurt, ms = till(22000, function()
      fists = fists or try("PED::IS_PED_IN_MELEE_COMBAT", a) == true
      return (health(a) <= most * 0.6 and a) or (health(b) <= most * 0.6 and b) or nil
    end)
    shot("M27 fight")
    local loser = hurt or b
    local winner = loser == a and b or a
    n("TASK::CLEAR_PED_TASKS", a, false, false); n("TASK::CLEAR_PED_TASKS", b, false, false)
    vh.hands_up(loser, 6000, winner)
    local ha, hb = health(a), health(b)
    wait(5000)
    local on = n("PED::IS_PED_IN_COMBAT", winner, loser) == true
    local both = S.alive(a) and S.alive(b)
    local text = string.format("fists %s, one was down to 60 %% after %.1f s (%s); five seconds later: both alive %s, still fighting %s, health %d -> %d and %d -> %d", tostring(fists), ms / 1000, tostring(hurt ~= nil), tostring(both), tostring(on), ha, health(a), hb, health(b))
    R.answer(27, not hurt and not fists and "open" or both and not on and "yes" or "no", "%s", text)
  end

  -- ---------------------------------------------------------------- M6 a car on a car, M26 formation, M33 plates
  A[6] = function()
    local h = heading() + math.pi / 2
    local low, high = car("bison", front(12), h), car("stanier", ahead(front(12), h, 9), h)
    if not low or not high then return R.answer(6, "open", "cars not made") end
    wait(600)
    try("ENTITY::ATTACH_ENTITY_TO_ENTITY", high, low, 0, {x = 0.0, y = -1.0, z = 2.4}, {x = 0.0, y = 0.0, z = 0.0}, false, false, false, false, 2)
    wait(300)
    local first = dist(S.pos(high), S.pos(low))
    wait(2000)
    local held, last = try("ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY", high, low), dist(S.pos(high), S.pos(low))
    shot("M6 a car on a car")
    try("ENTITY::DETACH_ENTITY", high, true, true)
    yes(6, held == true and math.abs(last - first) < 0.3, "fixed %s, distance %.2f m, two seconds later %.2f m", tostring(held), first, last)
  end
  -- One car drives ahead, one shall follow, each time told to in another way the game offers: a crew and a police car need one that works.
  -- In two runs the second car did not start (2026-12-25), and a picture shows why: you stood in the road right before it. So: to the side.
  A[26] = function()
    local at, h = trip.at, heading()
    local road, degrees = vh.road_near({x = at.x, y = at.y, z = at.z})
    if road and S.far(road, at) < 40 then at, h = {x = road.x, y = road.y, z = road.z}, math.rad(degrees or 0) else at = ahead(at, h, 8) end
    local FAST, STYLE = 22.0, 786603
    safe(true); put(ahead(at, h, -16, 12)); hold(true); wait(300)
    local WAYS = {
      {"escort", function(d, v, first) n("TASK::TASK_VEHICLE_ESCORT", d, v, first, -1, FAST, STYLE, 9.0) end},
      {"follow", function(d, v, first) n("TASK::TASK_VEHICLE_FOLLOW", d, v, first, FAST, STYLE, 9, false) end},
      {"mission", function(d, v, first) n("TASK::TASK_VEHICLE_MISSION", d, v, first, 7, FAST, STYLE, 9.0, 5.0, true) end},
      {"to its place", function(d, v, first) n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", d, v, S.pos(first), FAST, 1, 0, STYLE, 9.0, -1.0) end, 1500},
    }
    local texts, best, drove = {}, nil, false
    for _, w in ipairs(WAYS) do
      if R.left() < 13000 and not R.quick then break end
      local cars, drivers = {}, {}
      for i, back in ipairs({0, -11}) do
        cars[i] = car("stanier", ahead(at, h, back), h)
        drivers[i] = cars[i] and person(ordinary(), front(5))
        if not drivers[i] then clean() return R.answer(26, "open", "cars or drivers not made") end
        n("PED::SET_PED_INTO_VEHICLE", drivers[i], cars[i], -1)
        n("VEHICLE::SET_VEHICLE_ENGINE_ON", cars[i], true, true, false)
      end
      wait(800)
      local from, own = S.pos(cars[1]), S.pos(cars[2])
      n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", drivers[1], cars[1], ahead(at, h, 320), 12.0, 1, 0, STYLE, 6.0, -1.0)
      w[2](drivers[2], cars[2], cars[1])
      local track, nextTrack, again, far, looks, sum, touch = {}, 0, w[3], 0, 0, 0, false
      till(12000, function(ms)
        if again and ms >= again then again = again + w[3]; w[2](drivers[2], cars[2], cars[1]) end
        local d = S.far(S.pos(cars[1]), S.pos(cars[2]))
        touch = touch or n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE", cars[2]) == true
        if ms > 6000 then far, looks, sum = math.max(far, d), looks + 1, sum + d end
        if ms >= nextTrack then nextTrack = ms + 2000; track[#track + 1] = string.format("%.0f at %.0f m/s", d, n("ENTITY::GET_ENTITY_SPEED", cars[2]) or 0) end
      end, 250)
      local way, mine_ = S.far(from, S.pos(cars[1])), S.far(own, S.pos(cars[2]))
      log("data convoy|%s|seats %s %s|%s", w[1], tostring(S.car(drivers[1]) == cars[1]), tostring(S.car(drivers[2]) == cars[2]), table.concat(track, "; "))
      shot("M26 " .. w[1])
      clean()
      wait(400)
      if way >= 30 and looks > 0 then
        drove = true
        if far <= 35 and mine_ >= 20 and not touch then best = best or w[1] end
      end
      texts[#texts + 1] = string.format("%s: %.0f m driven, %.0f by the second car, %.0f m apart at most, touched %s", w[1], way, mine_, far, tostring(touch))
    end
    yesIf(26, drove, best ~= nil, "%s. The way that works: %s", table.concat(texts, ". "), best or "none")
  end
  A[33] = function()
    local kinds, seen, list = 0, {}, {}
    for i = 1, 4 do
      local v = car("stanier", around(i, 4, 13), 0)
      if v then
        wait(500)
        local p = try("VEHICLE::GET_VEHICLE_PLATE_TYPE", v) or 0
        if not seen[p] then seen[p] = true; kinds = kinds + 1 end
        list[#list + 1] = string.format("0x%X", p)
      end
    end
    if #list < 4 then return R.answer(33, "open", "%d of 4 cars made", #list) end
    yes(33, kinds == 4, "%d kinds of plate on 4 cars of one model: %s", kinds, table.concat(list, " "))
  end

  -- ---------------------------------------------------------------- the round through the entrances: M28 to M32, with M7 and M13
  local function stops(q)
    local out = {}
    for _, p in ipairs(places) do
      for _, kind in ipairs(q.places) do
        if p.kind == kind and (not q.words or p.name:find(q.words[1], 1, true)) and not (q.without and p.name:find(q.without, 1, true)) then out[#out + 1] = p end
      end
    end
    return out
  end
  local animals, humans
  local function look(q, p)                        -- one place; true when a door is near that is not locked
    go({x = p.x, y = p.y, z = (p.z or 3) + 1.2}, 5000)
    local doors, count = {}, -1
    local since = 0
    till(2600, function(ms)
      doors = vh.doors_near(p.x, p.y, p.z or 3, 45) or {}
      if #doors ~= count then count, since = #doors, ms end
      return ms > 1200 and count > 0 and ms - since >= 600
    end, 300)
    local any, open
    for _, d in ipairs(doors) do
      any = any or d
      if d.far <= 30 and d.locked ~= true then open = open or d end
    end
    local d = open or any
    local room = d and try("INTERIOR::GET_INTERIOR_AT_COORDS", {x = d.x, y = d.y, z = d.z + 0.5}) or 0
    for _, e in ipairs(vh.nearby_people(100, 24)) do
      if n("PED::IS_PED_HUMAN", e) then humans = humans + 1
      else local name = vh.model_name(vh.model_key(e) or 0) or "not known"; animals[name] = (animals[name] or 0) + 1 end
    end
    log("data place|%d|%s|%s|%.1f %.1f|%d doors|%s|room %s|%02d:%02d", q.nr, p.kind, flat(p.name), p.x, p.y, #doors,
      d and string.format("%.1f m, %s, at %.1f %.1f %.1f", d.far, d.locked and "locked" or "not locked", d.x, d.y, d.z) or "none", tostring(room), S.hour(), n("CLOCK::GET_CLOCK_MINUTES") or 0)
    return open ~= nil, #doors > 0
  end
  local function tour(q)
    local list, good, some, seen = stops(q), 0, 0, 0
    local lost = {}
    for i, p in ipairs(list) do
      if R.quick and i > 1 then break end
      if R.left() < 8000 then break end
      local ok, has = look(q, p)
      seen = seen + 1
      if ok then good = good + 1 else lost[#lost + 1] = p.name end
      if has then some = some + 1 end
    end
    local verdict = some == 0 and "open" or seen < #list and "open" or good >= seen * 0.8 and "yes" or "no"
    R.answer(q.nr, verdict, "%d of %d places have a door within 30 m that is not locked, %d have any door, %d places on the map. Without: %s", good, seen, some, #list, #lost > 0 and table.concat(lost, ", ") or "none")
  end
  local stage                                      -- the six things of M7: {name, e, at}
  local function setStage()
    stage = {}
    for i, name in ipairs({"prop_am_camping_tent_s_01a", "prop_am_camping_packed_tent_01a", "prop_am_chair_arm_01a", "prop_am_ammo_crate_01a", "prop_am_bread_crate_01a", "prop_am_champagne_bleuterd_cooler_01a"}) do
      local key = S.model(name)
      local e = key and vh.spawn_object(key, around(i, 6, 7))
      if e and e ~= 0 then n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true); stage[#stage + 1] = {name = name, e = e, at = S.pos(e)} end
    end
    wait(2000)
    for _, t in ipairs(stage) do if S.there(t.e) then t.at = S.pos(t.e) end end
  end
  local function endStage() for _, t in ipairs(stage or {}) do if S.there(t.e) then vh.delete(t.e) end end stage = nil end
  local function lookAtStage()
    if not stage or #stage == 0 then return R.answer(7, "open", "nothing could be put down") end
    wait(3000)
    local there, far = 0, 0
    for _, t in ipairs(stage) do if S.there(t.e) then there = there + 1; far = math.max(far, dist(t.at, S.pos(t.e))) end end
    shot("M7 things after the round")
    yes(7, there == #stage and far < 0.5, "%d of %d still there after you were kilometres away, moved %.2f m at most", there, #stage, far)
  end

  A[7] = function()
    setStage()
    if #stage == 0 then return lookAtStage() end
    local from, far = trip.at, nil
    for _, p in ipairs(places) do if S.far(p, from) > 1500 then far = p break end end
    if far then go({x = far.x, y = far.y, z = (far.z or 3) + 60}, 6000); wait(5000); giveBack(true) end
    lookAtStage()
  end
  A[13] = function()
    if humans + (next(animals) and 1 or 0) == 0 then      -- no round through the entrances before it
      local i = 0
      for _, p in ipairs(places) do
        if p.kind == "boat" and i < 4 and not (R.quick and i > 0) then i = i + 1; look(QUESTIONS[13], p) end
      end
    end
    local found = {}
    for name, c in pairs(animals) do found[#found + 1] = name .. " " .. c end
    table.sort(found)
    R.answer(13, #found > 0 and "yes" or humans > 0 and "no" or "open", "%s; %d people", #found > 0 and table.concat(found, ", ") or "no animal at any stop", humans)
  end
  load(vh.read_file("more.lua"), "=more")()(vh, S, R, A, {n = n, try = try, wait = wait, till = till, put = put, hold = hold, safe = safe, still = still, go = go, front = front, ahead = ahead, heading = heading,
    car = car, person = person, ordinary = ordinary, clean = clean, mine = mine, health = health, inHand = inHand, dist = dist, shot = shot, log = log, flat = flat, yesIf = yesIf, law = law, stars = stars, calm = calm,
    myGun = myGun, armed = armed, toSea = toSea, places = places, trip = function() return trip end})

  -- ---------------------------------------------------------------- the order, and the time
  function R.plan(o)                               -- the questions of this round, the most wanted first
    local out = {}
    if o.list then
      for _, one in ipairs(o.list) do for _, q in ipairs(QUESTIONS) do if q.nr == one then out[#out + 1] = q end end end
      return out
    end
    for _, q in ipairs(QUESTIONS) do
      local verdict = R.of(q)
      if o.only and q.nr == o.only or not o.only and q.kind == "auto" and (o.again or verdict == "open") then if q.kind == "auto" then out[#out + 1] = q end end
    end
    table.sort(out, function(a, b) if a.first ~= b.first then return a.first < b.first end return a.nr < b.nr end)
    return out
  end
  local function seconds(list) local s = 0 for _, q in ipairs(list) do s = s + q.secs end return s end
  R.seconds = seconds
  function R.needs(o) return seconds(R.plan(o or {})) end

  -- Questions that put a car or people before you are asked where the ground is level and nothing stands about: on Kelly County Airfield, measured
  -- on 2026-12-25. Where the save stands the test car lay on posts and bushes, and what it said about its wheels was worth nothing.
  local ROOM, FIELD = {}, {x = -4217.1, y = 5590.9, z = 109.3}
  for _, nr in ipairs({17, 18, 20, 22, 25, 65, 38, 39, 40, 52, 53, 54, 55, 56, 57, 58}) do ROOM[nr] = true end
  local function toRoom()
    if R.quick then return end
    trip.away = true
    go(FIELD)
    n("ENTITY::SET_ENTITY_HEADING", trip.ped, 0.0)
    hold(false)
    safe(false)
    wait(900)
  end
  local function each(q)                           -- one question; the reason when the whole round has to end
    R.now, R.last[q.nr] = q, nil
    R.limit = vh.ticks() + math.max(q.secs * 2, q.secs + 60) * 1000
    local ok, why = pcall(function() if ROOM[q.nr] then toRoom() end if A[q.nr] then A[q.nr]() else tour(q) end end)
    R.limit = nil
    if ok then return end
    if type(why) ~= "table" then R.answer(q.nr, "open", "broke off: %s", tostring(why))
    elseif why.stop == LATE then R.answer(q.nr, "open", LATE)
    else return why.stop end
  end
  local function begin()                           -- you as you are now, and no stars from here on
    local me = S.me()
    local most = n("PLAYER::GET_MAX_WANTED_LEVEL")
    trip = {ped = me, at = S.pos(me), heading = n("ENTITY::GET_ENTITY_HEADING", me) or 0, most = most and most > 0 and most or 5}
    law(false)
  end
  local WAITS = {["a mission began"] = "a mission runs", ["the police are after you"] = "the police are after you"}
  local function goesOn(stop, said)                -- with a list: what ends one question need not end them all
    if not said or R.halt or not WAITS[stop] or S.me() ~= trip.ped then return false end
    if stop == "the police are after you" then calm() end
    over()
    local told
    for _ = 1, 900 do                              -- three minutes
      if S.free() and not S.car(S.me()) then return true end
      if R.halt or not S.me() then return false end
      if not told then told = true; said("waits " .. WAITS[stop]) end
      vh.wait(R.quick and 10 or 200)
    end
    return false
  end
  -- o: only (one number), list (these numbers, in this order), again (also what is answered), budget (ms), quick (a rehearsal), shot (takes a
  -- picture), said (hears "begun <nr>", "done <nr> answered|unclear|skipped", "waits <why>" and
  -- "hand aim fire", the real mouse), done (called at the end)
  function R.start(o)
    o = o or {}
    if R.on or M.busy then return false, "a measurement is running" end
    if not S.free() then return false, "not during a mission, a load or with the police behind you" end
    if S.car(S.me()) then return false, "get out of the car first" end
    local list = R.plan(o)
    if #list == 0 then return false, "everything it can do alone is answered" end
    local began, budget = vh.ticks(), o.budget or BUDGET
    R.on, R.halt, R.quick, R.shot, R.said, M.busy, M.wait = true, nil, o.quick == true, o.shot, o.said, "round", wait
    R.left = function() return budget - (vh.ticks() - began) end
    vh.after(0, function()
      begin()
      log("round: %d questions, about %d min, %d min at most", #list, math.ceil(seconds(list) / 60), budget // 60000)
      animals, humans = {}, 0
      local stop, left = nil, {}
      for _, q in ipairs(list) do
        if R.left() < q.secs * 1000 then left[#left + 1] = "M" .. q.nr
        else
          if o.said then o.said("begun " .. q.nr) end
          stop = each(q)
          clean(); endStage()
          giveBack(true)                           -- where you began, after every question
          local v = R.last[q.nr]
          if o.said and not R.halt then o.said("done " .. q.nr .. " " .. (stop and "skipped" or v == "open" and "unclear" or v and "answered" or "skipped")) end
          if stop and goesOn(stop, o.said) then stop = nil; begin() end
        end
        if stop then break end
      end
      over()
      M.wait, M.poseShot, M.busy = vh.wait, nil, nil
      R.on, R.now = false, nil
      local y, no, open = R.count()
      log("round: %s after %d s; %d yes, %d no, %d open%s", stop and "stopped, " .. stop or "done", (vh.ticks() - began) // 1000, y, no, open, #left > 0 and "; no time for " .. table.concat(left, " ") or "")
      if not o.said then vh.notify("Game probe: " .. (stop and "the round stopped: " .. stop or "the round is done, see the log")) end
      R.changed()
      if o.done then o.done(stop) end
    end)
    return true
  end
  -- For test.lua, which sees the store and the files of the whole mod: what a round of the release test left for this part.
  function R.waiting() return vh.store.get("ask"), vh.store.get("most") end
  function R.rounds() return vh.read_file("rounds.txt") or "" end
  function R.stop(why) if R.on then R.halt = why or "you stopped it" end end
  function R.count()
    local c = {yes = 0, no = 0, open = 0}
    for _, q in ipairs(QUESTIONS) do local v = R.of(q); c[v] = c[v] + 1 end
    return c.yes, c.no, c.open
  end
  vh.on_stop(function()
    if not trip then return end
    clean(); endStage()
    pcall(giveBack, false)
    over()
  end)
  load_()
  R.reload = load_                                 -- for test.lua
  return R
end

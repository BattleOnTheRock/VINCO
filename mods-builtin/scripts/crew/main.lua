-- Crew: a group of your own that stays the same. Up to four people with a name, a look and a gun; one key brings all
-- of them back, after a load too. They walk with you, ride in your car or follow in their own, and fight by the mood
-- you set. The menu's bodyguards are for a quick crowd; the crew is for people you keep: each has a trade, wants a wage for the days you
-- called them, and stays or goes by how you treat them (people.lua).
-- Events: "crew_ask" -> "crew_list" {members = {{name, model, trade, second, loyal, here, away}}}; "crew_add" {name, model, trade, who} ->
-- "crew_added" {who, ok, why}: another mod sends you somebody; "crew_paid" {good}: a job together is over, and everybody was paid or not.
-- Follow and combat calls as the Partner mod and the menu's bodyguards use them. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing.

local MOST = 4
local MOODS = {"Quiet", "Defend", "Attack", "Do not kill"}
local UNARMED = vh.joaat("weapon_unarmed")
local GUNS = {{"None", 0}, {"Pistol", 0x5875B5DC}, {"Revolver", 0x63900E61}, {"Assault rifle", 0x298D4E30}, {"Submachine gun", 0xE685E32F}}
local HEALTH = {{"Ordinary", 200}, {"Sturdy", 450}, {"Hard to kill", 750}}      -- the first is what the game gives everybody; as in Partner and for the menu's bodyguards
local NAMES = {"Mika", "Rio", "Sunny", "Dex", "Nico", "Jules", "Ray", "Toni", "Kit", "Alex", "Sam", "Lou"}
local RADIUS, APART = 2.6, 1.6      -- metres: from you to each of them, and from one to the next
local STARTERS = {"a_f_y_aa_nightlife_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00",
                  "a_m_y_aa_hiphop_casual_mixed_mid_00", "a_m_y_aa_localnightlife_casual_mixed_mid_00"}

local members = vh.store.get("members", {})       -- {name, model, gun, health}
local cfg = vh.store.get("cfg", {mood = 2, back = false, car = false})
local out = {}                                    -- here now: [member number] = {ped, mark, task, at, target}
local ride = nil                                  -- their own car: {car, driver}
local called, racing, nextTick, spawnFails = false, false, 0, 0
local pick, page, build = 1, nil, nil
local holding = false                             -- "Wait here": they stay where they are
local ownCarAt, backAt, resume = 0, vh.ticks() + 20000, false
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "crew")
local P                                           -- people.lua: trades, loyalty, wages, talk, the driver's car
local lastCar                                     -- the model you drove last
local spared = {}                                 -- "Do not kill": who gave up, and until when they are left alone
local others = {}                                 -- companions of other mods: kind -> {n, seats, at}

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local function alive(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function carOf(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
local function save() vh.store.set("members", members) end
local function saveCfg() vh.store.set("cfg", cfg) end

-- Everybody has a place of their own on an arc behind you, by their number: 1 and 2 to the right and left of the line behind your back,
-- 3 and 4 further out. So nobody stands before you or straight behind you, and two of them always have APART metres between them.
local function place(i)              -- metres to your right, metres behind you
  local step = 2 * math.asin(APART / 2 / RADIUS)                       -- from one place to the next, seen from you
  local angle = ((i - 1) // 2 + 0.5) * step                            -- from straight behind you
  return RADIUS * math.sin(angle) * (i % 2 == 1 and 1 or -1), RADIUS * math.cos(angle)
end
local function besideYou(i)          -- the same place in the world, the way you face now (radians, 0 north, growing to the left)
  local my = me()
  local p, h = pos(my), n("ENTITY::GET_ENTITY_HEADING", my)
  local right, behind = place(i)
  return {x = p.x + math.cos(h) * right + math.sin(h) * behind, y = p.y + math.sin(h) * right - math.cos(h) * behind, z = p.z}, h
end

local function known(list, i) return list[i] and i or 1 end            -- a number this version does not know: the first entry
local function strengthen(ped, step)
  local points = HEALTH[known(HEALTH, step)][2]
  n("ENTITY::SET_ENTITY_MAX_HEALTH", ped, points)
  n("ENTITY::SET_ENTITY_HEALTH", ped, points, nil, false, false)
end
local function arm(ped, gun)
  local weapon = GUNS[known(GUNS, gun)][2]
  if weapon ~= 0 then vh.give_weapon(ped, weapon) end
end
local function sideWithYou(ped)      -- the crew's shots and yours do not hurt them
  local group = n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", me())
  n("PED::SET_PED_RELATIONSHIP_GROUP_HASH", ped, group)
  n("ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP", ped, false, group)
end
local function enlist(ped, m)        -- a person who is there becomes the member m
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", ped, true, true)           -- first: from now on the game does not clear them away
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)            -- they stay at shots, and with what the mod tells them
  n("PED::SET_PED_KEEP_TASK", ped, true)
  sideWithYou(ped)
  strengthen(ped, m.health)
  arm(ped, m.gun)
  if P and P.has(m, 4) then n("PED::SET_PED_ACCURACY", ped, 80) end
  if P then P.worked(m) end
end
local function tellWith()                         -- the others hear who is with you, and how many seats that takes
  local names = {}
  for i, o in pairs(out) do if alive(o.ped) and members[i] then names[#names + 1] = members[i].name end end
  vh.emit("with", {from = "crew", kind = "crew", n = #names, seats = #names, names = names})
end
local function drop(i, gone)   -- gone: lost or dead, else walks home
  local o = out[i]
  if not o then return end
  if P and P.trip() and P.trip().ped == o.ped then P.endTrip() end
  if o.mark then vh.marker_remove(o.mark) end
  if not gone and alive(o.ped) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", o.ped, false)
    n("PED::SET_PED_KEEP_TASK", o.ped, false)
    if o.spawned and vh.has("delete") and dist(pos(o.ped), pos(me())) > 60 then vh.delete(o.ped); out[i] = nil; return end
    if carOf(o.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", o.ped, 0, 0) end
    n("TASK::TASK_WANDER_STANDARD", o.ped, 10.0, 0)
  end
  if o.spawned and vh.has("release") then vh.release(o.ped) end      -- gone once nobody looks; they used to stay for the session
  out[i] = nil
end
local function bring(i, where, turned)            -- beside you, or at the place another part names
  local m = members[i]
  if not m or not me() or out[i] then return true end
  if P.away(m) then return false end
  local at, h = besideYou(i)
  at.z = at.z + 0.5
  if where then at, h = where, turned end
  local ped = vh.spawn_ped(m.model, at, h)
  if not ped then return false end
  enlist(ped, m)
  out[i] = {ped = ped, spawned = true, at = 0}
  out[i].mark = vh.marker_add_for(ped, "friendly")
  if out[i].mark then vh.marker_name(out[i].mark, m.name) end
  return true
end
local function dropRide()
  if ride and vh.has("release") then vh.release(ride.car) end        -- their car too, unless you sit in it
  ride = nil
end
local function sendHome(quiet)
  called, holding = false, false
  for i = 1, MOST do drop(i) end
  dropRide()
  tellWith()
  if not quiet then backAt = math.huge; vh.notify("Crew: everyone goes home") end   -- not by themselves again before the next load
end
local function callAll(quiet)
  if #members == 0 then return vh.notify("Crew: nobody yet - aim at a person and let them join, on the mod's page") end
  local ok, sick = 0, {}
  for i = 1, #members do if P.away(members[i]) then sick[#sick + 1] = members[i].name elseif bring(i) then ok = ok + 1 end end
  called, holding = ok > 0, false
  if ok > 0 then vh.emit("crew_called", {}) end
  tellWith()
  if #sick > 0 and not quiet then vh.notify("Crew: still in hospital: " .. table.concat(sick, ", ")) end
  if ok == 0 and #sick > 0 then return end
  spawnFails = ok > 0 and 0 or spawnFails + 1
  if ok == 0 then vh.notify("Crew: nobody could be called - is SETTINGS > Labs > experimental spawning ON?")
  elseif not quiet then vh.notify("Crew: " .. ok .. (ok == 1 and " is" or " are") .. " with you") end
end
local function toggleCrew() if called then sendHome() else callAll() end end
local function waitHere()
  if not called then return vh.notify("Crew: nobody is with you") end
  holding = not holding
  for _, o in pairs(out) do
    o.task, o.target = nil, nil
    if alive(o.ped) then
      n("TASK::CLEAR_PED_TASKS", o.ped, false, false)
      if holding then n("TASK::TASK_STAND_STILL", o.ped, -1) end
    end
  end
  vh.notify(holding and "Crew: they wait here" or "Crew: they come along")
end
local function here() local c = 0; for _, o in pairs(out) do if alive(o.ped) then c = c + 1 end end; return c end

local function freeName()
  for _ = 1, 30 do
    local name = NAMES[math.random(#NAMES)]
    local used = false
    for _, m in ipairs(members) do used = used or m.name == name end
    if not used then return name end
  end
  return "Crew " .. (#members + 1)
end
local function add(model, ped)
  if #members >= MOST then return vh.notify("Crew: four is the most - let someone go first") end
  members[#members + 1] = {name = freeName(), model = model, gun = 2, health = 1}
  P.fit(members)
  save()
  pick = #members
  if ped then
    out[pick] = {ped = ped, at = 0}
    enlist(ped, members[pick])
    n("TASK::CLEAR_PED_TASKS", ped, true, false)
    out[pick].mark = vh.marker_add_for(ped, "friendly")
    called = true
  elseif called then bring(pick) end
  build()
  vh.notify("Crew: " .. members[pick].name .. " joins you")
end
local function joinAimed()
  local e = vh.aimed_entity(30000)
  if not e or not alive(e) or not n("ENTITY::IS_ENTITY_A_PED", e) or not n("PED::IS_PED_HUMAN", e) then
    return vh.notify("Crew: aim at a person first")
  end
  for _, o in pairs(out) do if o.ped == e then return vh.notify("Crew: they are with you already") end end
  if carOf(e) then return vh.notify("Crew: they sit in a car - ask someone on foot") end
  add(vh.model_key(e), e)
end

-- ---------------------------------------------------------------------------------------------------- what they do
local function follow(o, i, now)
  if o.task == "follow" and now - o.at < 6000 then return end
  o.task, o.at = "follow", now
  local right, behind = place(i)
  local far = dist(pos(o.ped), pos(me())) > 12
  local w = (cfg.spread or 100) / 100
  n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", o.ped, me(), {x = right * w, y = -behind * w, z = 0}, far and 3.0 or 2.0, -1, 1.0, true,
    false, false, false, false)
end
local function attackers(my)   -- people near you who fight you; attack mood: also the one you aim at
  local list = {}
  if cfg.mood == 1 then return list end
  local mine = {}
  for _, o in pairs(out) do mine[#mine + 1] = o.ped end
  local function ours(p) for _, q in ipairs(mine) do if p == q then return true end end end
  if cfg.mood == 3 then
    local e = vh.aimed_entity(4000)
    if e and alive(e) and n("ENTITY::IS_ENTITY_A_PED", e) and not ours(e) then list[1] = e end
  end
  for _, p in ipairs(vh.nearby_people(50, 24)) do
    if #list >= 6 then break end
    if not ours(p) and (spared[tostring(p)] or 0) < vh.ticks() and n("PED::IS_PED_IN_COMBAT", p, my) then list[#list + 1] = p end
  end
  return list
end
local function seats(my, car, now)   -- into your car while there is room; true: everyone has a place
  local all = true
  local free = {}
  local kept = 0                                  -- the seats of your partner, a friend and the dog, as long as they are not in yet
  for _, w in pairs(others) do if now - w.at < 15000 then kept = kept + w.seats end end
  for s = 0, 6 do
    if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) then free[#free + 1] = s
    elseif kept > 0 then
      local p, ours = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, s), false
      for _, o in pairs(out) do ours = ours or o.ped == p end
      if p and not ours then kept = kept - 1 end
    end
  end
  for _ = 1, kept do table.remove(free, 1) end
  for i = 1, MOST do
    local o = out[i]
    if o and not carOf(o.ped) then
      local s = table.remove(free, 1)
      if s and dist(pos(o.ped), pos(my)) < 40 then
        if o.task ~= "enter" or now - o.at > 9000 then
          if o.task == "enter" then n("PED::SET_PED_INTO_VEHICLE", o.ped, car, s)   -- took too long: seated
          else n("TASK::TASK_ENTER_VEHICLE", o.ped, car, 9000, s, 2.0, 1) end
          o.task, o.at = "enter", now
        end
      else
        all = false
        if o.task == "enter" then o.task = nil end                -- the seat is gone or too far away by now
      end
    end
  end
  return all
end
local function ownCar(my, car, now)  -- those without a seat follow in a car of their own, a copy of yours
  if not cfg.car then return end
  if ride and not n("ENTITY::DOES_ENTITY_EXIST", ride.car) then dropRide() end
  if not ride then
    if now < ownCarAt or n("ENTITY::GET_ENTITY_SPEED", car) > 25 then return end
    ownCarAt = now + 20000
    local p, h = pos(my), n("ENTITY::GET_ENTITY_HEADING", car)
    local back = {x = p.x + math.sin(h) * 11, y = p.y - math.cos(h) * 11, z = p.z + 0.5}
    local v = vh.spawn_vehicle(vh.model_key(car), back, h)
    if not v then return end
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", v, true, true)
    ride = {car = v, at = 0}
    local s = -1
    for i = 1, MOST do
      local o = out[i]
      if o and not carOf(o.ped) and o.task ~= "enter" then n("PED::SET_PED_INTO_VEHICLE", o.ped, v, s); o.task = "own"; s = s + 1 end
    end
  end
  local d = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", ride.car, -1)
  if d and alive(d) and now - ride.at > 8000 then
    ride.at = now
    P.handle(d)
    n("TASK::TASK_VEHICLE_ESCORT", d, ride.car, car, -1, P.style()[1], P.style()[2], 9.0)
  end
end
-- "Do not kill": they fight with their fists, and whoever has had enough puts the hands up and is left alone.
local function gently(o, m, now)
  local t = o.target
  if o.fists ~= t then o.fists = t; n("WEAPON::SET_CURRENT_PED_WEAPON", o.ped, UNARMED, true, 0, false, false, 0) end
  local most = n("ENTITY::GET_ENTITY_MAX_HEALTH", t, false)
  if most > 0 and n("ENTITY::GET_ENTITY_HEALTH", t) <= most * 0.6 then
    spared[tostring(t)] = now + 60000
    n("TASK::CLEAR_PED_TASKS", t, false, false)
    vh.hands_up(t, 15000, o.ped)
    n("TASK::CLEAR_PED_TASKS", o.ped, false, false)
    o.target, o.task, o.fists = nil, nil, nil
    if m then vh.notify("Crew: " .. m.name .. " lets them live") end
  end
end
vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 700
  local my = me()
  if not my or n("ENTITY::IS_ENTITY_DEAD", my) or racing then return end
  if not called then
    if cfg.back and #members > 0 and spawnFails < 3 and now > backAt and not n("CAM::IS_SCREEN_FADED_OUT") then
      backAt = now + 30000
      callAll(true)
    end
    return
  end
  local foes = attackers(my)
  local car = carOf(my)
  if car then lastCar = vh.model_key(car) end
  local any = false
  for i = 1, MOST do
    local o = out[i]
    if o then
      if not alive(o.ped) then
        drop(i, true)
        vh.notify("Crew: " .. (members[i] and members[i].name or "someone") .. (cfg.missing == false and " is down - back with the next call" or " is down and in hospital for a game day"))
        P.down(i)
        tellWith()
      elseif o.busy or now < (o.busyTill or 0) then any = true             -- the driver of the car you ordered; the medic at work
      else
        any = true
        local d = dist(pos(o.ped), pos(my))
        local theirs = carOf(o.ped)
        if o.target and (not alive(o.target) or d > 60 or cfg.mood == 1) then o.target, o.task = nil, nil end
        if o.target and cfg.mood == 4 then
          gently(o, members[i], now)
          if not o.target then foes = attackers(my) end
        end
        if #foes > 0 and not (theirs and car) and (not members[i] or members[i].loyal >= 15) then      -- who is about to leave does not fight for you
          if not o.target then
            o.target, o.task = foes[(i - 1) % #foes + 1], "fight"
            n("TASK::TASK_COMBAT_PED", o.ped, o.target, 0, 0, 0, 0)
          end
        elseif not o.target and not car and not holding then
          if theirs then
            if o.task ~= "leave" or now - o.at > 5000 then
              o.task, o.at = "leave", now
              n("TASK::TASK_LEAVE_ANY_VEHICLE", o.ped, 0, 0)
            end
          elseif d > 90 then                                      -- lost: next to you again
            n("ENTITY::SET_ENTITY_COORDS", o.ped, (besideYou(i)), false, false, false, false, -1.0)
            o.task = nil
          elseif d > 5 or o.task ~= "follow" then follow(o, i, now) end
        end
      end
    end
  end
  if not any then called, holding = false, false; return end
  if holding then                                 -- left standing somewhere: they do not wait for ever
    local all = true
    for _, o in pairs(out) do all = all and dist(pos(o.ped), pos(my)) > 300 end
    if all then
      for i = MOST, 1, -1 do if out[i] then P.change(members[i], -8) end end
      sendHome(true)
      vh.notify("Crew: you left them standing. They went home, and not in a good mood")
    end
    return
  end
  if car and #foes == 0 then
    if not seats(my, car, now) then ownCar(my, car, now) end
  elseif ride and not car and (not n("ENTITY::DOES_ENTITY_EXIST", ride.car) or dist(pos(ride.car), pos(my)) > 200) then dropRide() end
end)

-- ---------------------------------------------------------------------------------------------------- with other mods
vh.on("crew_ask", function()     -- Street race asks who could drive
  local list = {}
  for i, m in ipairs(members) do
    list[i] = {name = m.name, model = string.format("%d", m.model), trade = P.trades[m.trade]:lower(), second = m.second and P.trades[m.second]:lower() or nil,
               loyal = m.loyal, here = out[i] ~= nil and alive(out[i].ped) or false, away = P.away(m)}
  end
  vh.emit("crew_list", {members = list})
end)
vh.on("crew_race", function(_, v)  -- while they race they are not at your side as well
  racing = type(v) == "table" and v.on == true
  if racing then resume = called; sendHome(true) elseif resume then resume = false; callAll(true) end
end)
vh.on("crew_add", function(_, v)                   -- a friend, or somebody you met in prison
  if type(v) ~= "table" then return end
  local key, why = math.tointeger(tonumber(v.model)), nil
  if not key then why = "no look" elseif #members >= MOST then why = "four is the most" end
  if not why then
    members[#members + 1] = {name = type(v.name) == "string" and v.name ~= "" and v.name:sub(1, 24) or freeName(), model = key, gun = 1, health = 1, trade = math.tointeger(tonumber(v.trade)), loyal = 60}
    P.fit(members)
    save(); build()
    vh.notify("Crew: " .. members[#members].name .. " works for you now, as a " .. P.trades[members[#members].trade]:lower())
  end
  vh.emit("crew_added", {who = v.who, ok = why == nil, why = why})
end)
vh.on("crew_paid", function(_, v)                  -- a big job is over: a share for everybody
  if type(v) ~= "table" then return end
  for i = #members, 1, -1 do if out[i] or v.all then P.change(members[i], v.good and 10 or -4) end end
end)
vh.on("with", function(_, v)
  if type(v) == "table" and v.kind and v.from ~= "crew" then others[tostring(v.kind)] = {n = tonumber(v.n) or 0, seats = tonumber(v.seats) or 0, at = vh.ticks()} end
end)
vh.on("with_ask", tellWith)
vh.every(10000, function() if called then tellWith() end end)
vh.on("player_spawned", function() for i = 1, MOST do drop(i, true) end; called, ride, backAt = false, nil, vh.ticks() + 12000 end)
vh.on_stop(function() P.stop(); sendHome(true) end)
P = load(vh.read_file("people.lua"), "=crew-people")()(vh, S, {
  members = function() return members end, out = function() return out end, called = function() return called end, lastCar = function() return lastCar end,
  cfg = cfg, save = save, say = function(text) vh.notify("Crew: " .. text) end, build = function() build() end,
  bringAt = function(i, at, h) if bring(i, at, h) and out[i] then called = true; tellWith(); return out[i] end end,
  drop = function(i) drop(i); if here() == 0 then called = false end; tellWith() end,
  remove = function(i)                             -- the numbers move up, and whoever is here keeps their own
    drop(i)
    table.remove(members, i)
    for k = i, MOST do out[k] = out[k + 1] end
    if P.trip() and P.trip().i > i then P.trip().i = P.trip().i - 1 end
    save(); build()
  end,
})
P.fit(members)
vh.every(1000, function() if not racing then P.step(vh.ticks()) end end)
vh.on_talk(function(ped)
  for i, o in pairs(out) do if o.ped == ped and alive(ped) then return P.talk(i) end end
  return false
end)

-- ---------------------------------------------------------------------------------------------------- page
page = vh.page("Crew")
local function names(t) local r = {}; for i, e in ipairs(t) do r[i] = e[1] end; return r end
build = function()
  page:clear()
  page:section("Status")
  page:status("With you", function() return string.format("%d of %d%s", here(), #members, racing and ", racing" or holding and ", waiting" or "") end)
  page:status("Health", function()
    local t = {}
    for i = 1, MOST do
      local o = out[i]
      if o and alive(o.ped) then t[#t + 1] = string.format("%s %d %%", members[i] and members[i].name or "?", math.floor(100 * n("ENTITY::GET_ENTITY_HEALTH", o.ped) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", o.ped, false)))) end
    end
    return #t > 0 and table.concat(t, ", ") or "-"
  end)
  page:status("Wages open", function() local sum, who = P.owed(); return sum > 0 and "$" .. sum .. " for " .. who or "none" end)
  page:help("$200 for each game day you called them, $250 with two trades. Who is not paid gets annoyed, and goes in the end.")
  page:status("Others with you", function()
    local t = {}
    for kind, w in pairs(others) do if vh.ticks() - w.at < 15000 and w.n > 0 then t[#t + 1] = kind end end
    table.sort(t)
    return #t > 0 and table.concat(t, ", ") or "nobody"
  end)
  page:help("Your partner, a friend and your dog get their seats in the car first.")
  page:section("Together")
  page:action("Call the crew / send them home", toggleCrew)
  page:action("Wait here / come along", waitHere)
  page:action("Patch everyone up", function()
    for _, o in pairs(out) do if alive(o.ped) then n("ENTITY::SET_ENTITY_HEALTH", o.ped, n("ENTITY::GET_ENTITY_MAX_HEALTH", o.ped, false), nil, false, false) end end
    vh.notify("Crew: everyone is patched up")
  end)
  page:action("The driver picks me up", P.pickUp)
  page:help("Somebody with the trade Driver brings a car to you. Right click, or the key at the car, and you sit in it.")
  page:action("The driver takes me to my waypoint", P.driveMe)
  page:action("Talk the police down", P.talkDown)
  page:help("Somebody with the trade Talker takes one star away, up to three stars, once a game day.")
  page:action("Pay the wages", function() P.pay() end)
  page:action("Send the wages as a bill", function() P.pay(true) end)
  page:help("With Better Life > Economy on: the bank pays it with your other bills.")
  page:choice("Mood", MOODS, cfg.mood, function(i)
    cfg.mood = i
    saveCfg()
    for k, o in pairs(out) do
      o.fists = nil
      if members[k] and alive(o.ped) and i ~= 4 then arm(o.ped, members[k].gun) end
      if o.target then o.target, o.task = nil, nil; if alive(o.ped) then n("TASK::CLEAR_PED_TASKS", o.ped, false, false) end end
    end
  end)
  page:help("Quiet: never shoots. Defend: at people who fight you. Attack: also at the person you aim at. Do not kill: with their fists, until the other one gives up.")
  page:toggle("Own car for those without a seat", cfg.car, function(v) cfg.car = v; saveCfg() end)
  page:slider("Distance they keep", 50, 300, 25, cfg.spread or 100, function(v) cfg.spread = v; saveCfg() end, "%")
  page:choice("How they drive", {"Calm", "Brisk", "Keep up with me"}, cfg.style or 3, function(v) cfg.style = v; saveCfg(); if ride then ride.at = 0 end end)
  page:toggle("Come back after a load", cfg.back, function(v) cfg.back = v; spawnFails = 0; saveCfg() end)
  page:toggle("Whoever falls is missing for a game day", cfg.missing ~= false, function(v) cfg.missing = v; saveCfg(); if not v then for _, m in ipairs(members) do m.away = nil end save() end end)
  page:toggle("They talk on the way", cfg.chat ~= false, function(v) cfg.chat = v; saveCfg() end)
  page:toggle("Pay the wages by itself", cfg.autopay == true, function(v) cfg.autopay = v; saveCfg() end)
  page:help("Off: they ask, and you say yes or no.")
  page:section("Who (up to four)")
  page:action("Aimed person joins", joinAimed)
  page:action("Someone new joins", function()
    local key = vh.find_model(STARTERS[#members % #STARTERS + 1])
    if key then add(key) else vh.notify("Crew: model not found") end
  end)
  local list = {}
  for i, m in ipairs(members) do list[i] = m.name end
  pick = math.max(1, math.min(pick, #members))
  local m = members[pick]
  if m then
    page:choice("Member", list, pick, function(i) pick = i; build() end)
    page:status("How they feel", function() local x = members[pick]; return x and string.format("%s (%d)", P.mind(x.loyal), x.loyal) .. (P.away(x) and ", in hospital" or "") or "-" end)
    page:help("Grows with wages, a bonus, time together and a favour. Right click on somebody of them to talk.")
    page:choice("Trade", P.trades, m.trade, function(i)
      if m.second == i then m.second = m.trade end
      m.trade = i
      save(); build()
      if out[pick] and alive(out[pick].ped) then n("PED::SET_PED_ACCURACY", out[pick].ped, P.has(m, 4) and 80 or 40) end
    end)
    page:help("Driver: brings a car and drives you. Medic: stops a bleeding once in ten minutes. Talker: talks one star away once a game day. Shooter: hits more often.")
    if m.second then page:status("Second trade", function() return m.second and P.trades[m.second]:lower() or "-" end) end
    page:choice("Gun", names(GUNS), known(GUNS, m.gun), function(i)
      m.gun = i
      save()
      if out[pick] and alive(out[pick].ped) then arm(out[pick].ped, i) end
    end)
    page:choice("Health", names(HEALTH), known(HEALTH, m.health), function(i)
      m.health = i
      save()
      if out[pick] and alive(out[pick].ped) then strengthen(out[pick].ped, i) end
    end)
    page:action("Change the name", function()
      vh.ask_text("Name", m.name, function(text) if text ~= "" then m.name = text:sub(1, 24); save(); build() end end)
    end)
    page:action("Let this member go", function()
      local gone = pick
      for i = 1, MOST do drop(i) end       -- the numbers move up: everyone is called afresh
      table.remove(members, gone)
      save()
      local again = called
      called = false
      if again and #members > 0 then callAll(true) end
      build()
    end)
  else page:info("Nobody yet.") end
  page:section("Keys")
  page:key("call", "Call the crew / send them home", "DIVIDE", toggleCrew)
  page:key("wait", "Wait here / come along", nil, waitHere)
  page:key("pickup", "The driver picks me up", nil, P.pickUp)
  page:key("drive", "The driver takes me to my waypoint", nil, P.driveMe)
  page:key("talkdown", "Talk the police down", nil, P.talkDown)
  page:info("Police models never fight the police in this game. Needs experimental spawning (SETTINGS > Labs). In testing.")
end
build()
vh.on("contacts_ask", function()                   -- in the phone's Contacts (Phone apps)
  local list = {}
  for i, m in ipairs(members) do
    local driver = P.has(m, 1) and not P.away(m)
    list[i] = {id = m.name, name = m.name, sub = P.trade(m) .. (P.away(m) and ", in hospital" or ", " .. P.mind(m.loyal)), acts = {
      {act = "call", text = called and "Send everybody home" or "Call the crew"},
      driver and {act = "pickup", text = "Pick me up"} or nil}}
  end
  if #list > 0 then vh.emit("contacts", {from = "crew", list = list}) end
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= "crew" then return end
  if v.act == "call" then toggleCrew() elseif v.act == "pickup" then P.pickUp() end
end)

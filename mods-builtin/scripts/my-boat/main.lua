-- My boat: one boat of your own, for Jason and Lucia each. Bought at a marina, it lies where it was left and nowhere else: no garage, no
-- calling, no mark on the map unless you want one. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in
-- MODS > Library. In testing: not seen in the game yet.
--   the boat    in the world only while you are within 220 m of its place. The store keeps place, heading, damage and anchor
--   the berth   a place at a marina, rented by the week from your account. In it nothing happens to the boat; elsewhere it gets knocks
--   own dock    a dock or boathouse of yours ("estate_places" of the part Home and sleep): there it lies free of charge and safe. "estate_guests"
--               tells that part what lies there. Without the part, or without a dock, there are the marinas and nothing else
--   damage      the game's own: body and engine, 0 to 1. Repaired at any marina, by how bad it is
--   sunk        it can be raised: it then waits at the berth, or at the marina nearest to where it went down
--   places      quays.txt: marinas and boat ramps of the map, all real. Where the water begins there no function tells, so a boat is put
--               into it, looked at after a moment, and taken away again when it does not swim (as in Harbour jobs). water.txt names
--               the water that was measured in the game at 26 of them: that place comes first
-- Needs "experimental spawning" (SETTINGS > Labs).

local ID = "my-boat"
local n = vh.native
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
local K = load(vh.read_file("sky.lua"), "=sky")()(vh)      -- is a storm coming, or on
local stormSaid = false                          -- you were told at the wheel that a storm is on: once a storm
local BOATS = {                                  -- the prices are ours; rent is what a berth costs a week
  {model = "seashark", name = "Seashark", price = 9000, rent = 60},
  {model = "dinghy", name = "Como dinghy", price = 18000, rent = 90},
  {model = "squalo", name = "Squalo", price = 46000, rent = 150},
  {model = "lurepredator", name = "L35P", price = 74000, rent = 200},
  {model = "speeder700gt", name = "700 GT", price = 128000, rent = 260},
  {model = "azure", name = "Azure", price = 210000, rent = 380},
  {model = "marquis", name = "Marquis", price = 265000, rent = 420},
}
local QUAYS = {}
for line in (vh.read_file("quays.txt") or ""):gmatch("[^\r\n]+") do
  local x, y, z, name = line:match("^boat|(-?[%d.]+)|(-?[%d.]+)|(-?[%d.]+)|(.+)$")
  if x then QUAYS[#QUAYS + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
end
for line in (vh.read_file("water.txt") or ""):gmatch("[^\r\n]+") do      -- measured in the game: there it is deep enough
  local name, x, y, high = line:match("^([^#|][^|]*)|(-?[%d.]+)|(-?[%d.]+)|[%d.]+|?([%d.]*)")
  for _, q in ipairs(name and QUAYS or {}) do if q.name == name then q.water = {x = tonumber(x), y = tonumber(y), z = 1.0 + (tonumber(high) or 0)} end end
end
for i = #QUAYS, 1, -1 do if QUAYS[i].z > 6 and not QUAYS[i].water then table.remove(QUAYS, i) end end      -- at a lake: only when the height of its water is known
local NEAR, OUT, AWAY = 150, 220, 420            -- metres: at a marina; where the boat is put into the world, and taken out again
local cfg, receipts
local car                                        -- the boat, while it is in the world
local busy = false                               -- it is being put there
local making, round = nil, 0                     -- the one that is tried right now; grows with each load: who still waits then stops
local seat = false                               -- you were at the wheel a second ago
local savedAt, tryAt, mark = 0, 0, nil
local saidWhy                                    -- why it could not be put into the water, as said last: once, not every minute

local function say(text) vh.notify("My boat: " .. text) end
local F = load(vh.read_file("tank.lua"), "=tank")()(vh, S, say)      -- the tank (in testing)
local function log(...) vh.log(ID .. ": " .. string.format(...)) end
local function kind(b) for _, k in ipairs(BOATS) do if k.model == b.model then return k end end end
local function get()                             -- {model, x, y, z, h, body, engine, anchor, sunk, search, berth = {name, x, y, z, paid or own}, dock, day}
  local b = whose.get("boat")
  if type(b) == "table" and kind(b) and type(b.x) == "number" and type(b.y) == "number" then return b end
end
local function put(b, who) whose.set("boat", b or false, who) end
local told = {}                                  -- who has a boat, for other mods (event "craft")
local function owners(always)
  local w, list = whose.now(), {}
  for _, who in ipairs(w == "you" and {"you"} or {"jason", "lucia"}) do
    local b
    if who == w then b = get() else b = vh.store.get("boat_" .. who) end      -- the other one's is only looked at
    local k = type(b) == "table" and kind(b)
    if k then list[#list + 1] = {name = k.name, who = who} end
  end
  local key = #list .. tostring(w)
  if always or key ~= told.key then told.key = key vh.emit("craft", {from = ID, kind = "boat", list = list}) end
end
vh.on("craft_ask", function() owners(true) end)
local function quayNear(at, metres)
  local best, bestD
  for _, q in ipairs(QUAYS) do
    local d = math.sqrt((q.x - at.x) ^ 2 + (q.y - at.y) ^ 2)
    if d <= (metres or 1e9) and (not bestD or d < bestD) then best, bestD = q, d end
  end
  return best, bestD
end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function here() local p = S.me() return p and S.pos(p) end
local function able()                            -- may the mod do anything now
  return S.me() ~= nil and S.alive(S.me()) and not vh.paused() and vh.mission() == false
end
local function notNow(small)                     -- able() says only no: this says why. small: for the middle of a sentence
  local p = S.me()
  local why = p and S.alive(p) and not vh.paused() and vh.mission() == true and "Not during a mission" or "Not now"
  return small and why:sub(1, 1):lower() .. why:sub(2) or why
end
local function wet(e) return n("ENTITY::IS_ENTITY_IN_WATER", e) == true end
local function share(v) v = tonumber(v) or 1 return math.max(0, math.min(1, v)) end
local function health() return share(n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)), share(n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car)) end
local function whole(b) return math.min(b.body or 1, b.engine or 1) end
local function atWheel() local p = S.me() return p ~= nil and S.there(car) and S.car(p) == car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == p end
local function aboard() local p = S.me() return p ~= nil and S.there(car) and S.car(p) == car end

-- ---------------------------------------------------------------------------------------------------- docks of your own
local FRESH, PATIENCE = 200000, 3000             -- ms: how long an answer holds, and how long one is waited for
local docks, docksAt, waiting, askAt = nil, 0, nil, 0      -- what the other mod said, and when; the first ask without an answer; the next ask
local toldKey, tellAgain = nil, false            -- the guests as told last
local function num(v, most) return type(v) == "number" and v == v and math.abs(v) <= most end
local function known() return docks ~= nil and vh.ticks() - docksAt < FRESH end
local function unsure() return not known() and waiting ~= nil and vh.ticks() - waiting < PATIENCE end
local function dockAt(at)                        -- the nearest one AT lies in
  local best, bestD
  for _, k in ipairs(known() and docks or {}) do
    local d = flat(k, at)
    if d <= k.r and (not bestD or d < bestD) then best, bestD = k, d end
  end
  return best
end
local function dockOf(b) return not b.sunk and dockAt(S.there(car) and S.pos(car) or b) or nil end
local function dockById(id) for _, k in ipairs(known() and docks or {}) do if k.id == id then return k end end end
local function berthOf(b) return b.berth and (not b.berth.own or dockById(b.berth.own)) and b.berth or nil end      -- one of your own counts while it is yours
local function guests(b)                         -- tells what lies at a dock of yours, once for each change
  if unsure() then return end
  local k = b and not aboard() and dockOf(b)
  local key = k and k.id .. "|" .. b.model or ""
  if key == (toldKey or "") and not (tellAgain and toldKey) then tellAgain = false return end
  toldKey, tellAgain = key, false
  local p = k and (S.there(car) and S.pos(car) or b)
  vh.emit("estate_guests", {from = ID, list = k and {{place = k.id, name = kind(b).name, x = p.x, y = p.y}} or {}})
end
local function moor(b)                           -- remembers the dock it lies at, for the day that one is sold
  local k = dockOf(b)
  local was = b.dock
  if k then
    if not was or was.id ~= k.id then b.dock = {id = k.id, name = k.name, x = k.x, y = k.y, r = k.r} put(b) log("it lies at your own dock, %s", k.name) end
  elseif was and (b.sunk or flat(was, S.there(car) and S.pos(car) or b) > was.r) then b.dock = nil put(b) end
end
local function lost(b)                           -- the list is new: is the dock of the boat still in it
  local dock, berth = b.dock, b.berth
  local noDock, noBerth = dock and not dockById(dock.id), berth and berth.own and not dockById(berth.own)
  if not noDock and not noBerth then return end
  if noBerth then b.berth = nil end
  if noDock then b.dock = nil end
  put(b)
  local safe = dockOf(b) or b.berth and not b.berth.own and flat(b, b.berth) <= NEAR
  log("no longer a dock of yours: %s", noDock and dock.name or berth.name)
  if noDock and not b.sunk then say(string.format(safe and "%s no longer takes your boat" or "%s no longer takes your boat. It stays there, in the open", dock.name))
  else say(string.format("%s is no longer your berth", noDock and not noBerth and dock.name or berth.name)) end
end
local function forget() docks, waiting, askAt, tellAgain = nil, nil, 0, true end
local function askDocks()
  if vh.ticks() < askAt then return end
  askAt, waiting = vh.ticks() + 60000, waiting or vh.ticks()
  vh.emit("estate_places_ask", {})
end
vh.on("estate_places", function(_, v)            -- from another mod: nothing in it is taken on trust
  if type(v) ~= "table" or type(v.list) ~= "table" or v.who ~= nil and v.who ~= "you" and v.who ~= whose.now() then return end
  local list = {}
  for _, e in ipairs(v.list) do
    if type(e) == "table" and (e.kind == "dock" or e.kind == "boathouse") and type(e.id) == "string" and e.id ~= "" and e.free ~= false
       and num(e.x, 1e5) and num(e.y, 1e5) and num(e.r, 1000) and e.r > 0 then
      local k = {id = e.id, name = type(e.name) == "string" and e.name ~= "" and e.name:sub(1, 60) or "Your dock", x = e.x, y = e.y, z = num(e.z, 1e4) and e.z or 0, r = e.r, spots = {}}
      for _, s in ipairs(type(e.spots) == "table" and e.spots or {}) do
        if #k.spots < 6 and type(s) == "table" and num(s.x, 1e5) and num(s.y, 1e5) and num(s.z, 1e4) and flat(s, k) <= k.r then k.spots[#k.spots + 1] = {x = s.x, y = s.y, z = s.z, h = num(s.h, 1e4) and s.h or 0} end
      end
      list[#list + 1] = k
    end
  end
  if not waiting or not known() then tellAgain = true end      -- it speaks by itself, or was away: it may know nothing of the boat
  docks, docksAt, waiting = list, vh.ticks(), nil
  local b = get()
  if b then lost(b) moor(b) end
  guests(b)
end)

-- ---------------------------------------------------------------------------------------------------- in the world
-- Let go is not gone: the menu takes a released boat away only when nobody looks (beyond 70 m and off the screen, or after four minutes
-- off the screen). Comes the mod back to it before that (the other one was played for a moment, the mod was switched off and on), it is
-- the same boat and no second one is put into it, and the menu gives it back (vh.take_back). It does not when the mod ended in between, and an
-- older menu never does: then vh.delete and vh.release answer false for it, the menu still takes it away as above, and it is made anew at its
-- place like one the game took.
local let                                        -- {e, who}: the boat as it was let go
local leftId = vh.store.get("left", nil)         -- {id = tostring(entity), who}: the one that lay there when the mod ended last
if type(leftId) ~= "table" or type(leftId.id) ~= "string" then leftId = nil end
if vh.store.get("left", nil) ~= nil then vh.store.set("left", nil) end      -- it counts for this start only: after a load its number means nothing
local function drop(gone, who)                   -- out of the world; gone: at once; who: whose it is, when not the one who is played
  if S.there(car) and not (gone and vh.delete(car)) then      -- one the menu kept cannot be deleted: then it is remembered too
    let = {e = car, who = who or whose.now()}
    vh.release(car)
  end
  car, seat = nil, false
end
local function again(e)                          -- it is the mod's once more, for the menu too: it no longer waits to be taken away
  if not vh.has("take_back") then return e end
  local ok, why = vh.take_back(e)
  if not ok then log("the menu does not give it back: %s", tostring(why)) end
  return e
end
local function lying(b)                          -- -> the boat this mod let go of, when it still lies where it was
  local model, who = S.model(b.model), whose.now()
  local function it(e) return S.there(e) and vh.model_key(e) == model and not n("ENTITY::IS_ENTITY_DEAD", e) and flat(S.pos(e), b) < 30 end
  local l = let
  if l and l.who == who then
    let = nil
    if it(l.e) then return again(l.e) end
  end
  if leftId and leftId.who == who then
    local id = leftId.id
    leftId = nil
    for _, e in ipairs(vh.nearby_vehicles(120, 32) or {}) do if tostring(e) == id and it(e) then return again(e) end end
  end
end
local function anchor(on)
  local b = get()
  if not b or not S.there(car) then return end
  n("VEHICLE::SET_BOAT_ANCHOR", car, on)
  b.anchor = on
  put(b)
end
local function note(b, who)                      -- where it lies and how it is
  local p = S.pos(car)
  b.x, b.y, b.z, b.h = p.x, p.y, p.z, n("ENTITY::GET_ENTITY_HEADING", car) or b.h
  b.body, b.engine = health()
  put(b, who)
  savedAt = vh.ticks()
end
local function made(b, at, h)                    -- waits; -> the boat, when it swims
  local key = S.model(b.model)
  local e = key and vh.spawn_vehicle(key, at, h or 0)
  if not S.there(e) then return nil, "spawn" end
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
  local mine = round
  making = e
  vh.wait(1500)
  if making == e then making = nil end
  if mine ~= round then
    if S.there(e) then vh.delete(e) end
    return nil, "over"
  end
  if S.there(e) and wet(e) then return e end
  if S.there(e) then vh.delete(e) end
  return nil, "dry"
end
local function free(at, metres)
  for _, v in ipairs(vh.nearby_vehicles(120, 32) or {}) do if S.there(v) and flat(S.pos(v), at) < metres then return false end end
  return true
end
local function findWater(b, q)                   -- waits; the first place round the quay where it swims
  local tries = 0
  for i, s in ipairs(q.spots or {}) do           -- a dock of your own says where a boat lies
    if free(s, 9) then
      local e, why = made(b, {x = s.x, y = s.y, z = s.z + 0.3}, s.h)
      if e then log("it swims at %s, place %d", q.name, i) return e end
      if why ~= "dry" then return nil, why end
    end
  end
  if q.water and free(q.water, 9) then
    local e, why = made(b, q.water, math.atan(q.x - q.water.x, q.water.y - q.y))
    if e then log("it swims at %s, the measured place", q.name) return e end
    if why ~= "dry" then return nil, why end
  end
  for _, d in ipairs({18, 35, 55, 80, 110}) do
    for k = 0, 7 do
      local a = k * math.pi / 4 + d
      local at = {x = q.x + math.cos(a) * d, y = q.y + math.sin(a) * d, z = q.water and q.water.z or 1.0}
      local r = vh.road_near(at)
      if tries < 8 and not (r and S.far(r, at) < 14) and free(at, 9) then
        tries = tries + 1
        local e, why = made(b, at, a)
        if e then log("it swims %.0f m from %s, try %d", d, q.name, tries) return e end
        if why ~= "dry" then return nil, why end
      end
    end
  end
  log("no water found near %s after %d tries", q.name, tries)
  return nil, tries > 0 and "dry" or "taken"
end
local sink
local function bring(quiet)                      -- waits; the boat where it lies
  local b, who = get(), whose.now()
  if not b or b.sunk or S.there(car) or busy then return false end
  local old = not b.search and lying(b)
  if old then                                    -- it never went away: the same boat, as it lies
    car, saidWhy = old, nil
    log("it still lies there from before")
    return true
  end
  busy = true
  local e, why
  local mine = round
  if not b.search then
    e, why = made(b, {x = b.x, y = b.y, z = (b.z or 0) + 0.3}, b.h)
    if why == "dry" then log("it does not swim where it lay, water nearby is looked for") end
  end
  if not e and why == nil or why == "dry" then
    local q = b.search and b.berth and not b.berth.own and b.berth or dockAt(b) or quayNear(b, NEAR) or {x = b.x, y = b.y, name = "its place"}
    e, why = findWater(b, q)
  end
  if mine ~= round then return false end         -- a save was loaded meanwhile
  busy = false
  if whose.now() ~= who or not get() then if e then vh.delete(e) end return false end      -- the other one is played, or it is sold
  if not e then
    tryAt = vh.ticks() + 60000
    if not quiet and saidWhy ~= why then say(why == "spawn" and "no boat could be made. Switch on experimental spawning in SETTINGS > Labs" or "there is no room in the water here") end
    saidWhy = why
    log("not in the world: %s", tostring(why))
    local at = here()
    if why == "dry" and at and flat(b, at) < 120 then      -- on dry land for good: from there only a marina brings it back
      b.dry = (b.dry or 0) + 1
      if b.dry >= 3 then b.dry = nil sink(b, "no water where it lay") else put(b) end
    end
    return false
  end
  car, saidWhy = e, nil
  b.search, b.dry = nil, nil
  n("VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER", car, true)
  n("VEHICLE::SET_VEHICLE_IS_STOLEN", car, false)
  S.body(car, share(b.body))
  S.engine(car, share(b.engine))
  if b.anchor ~= false then b.anchor = true n("VEHICLE::SET_BOAT_ANCHOR", car, true) end
  local body, engine = b.body, b.engine
  note(b)
  b.body, b.engine = body, engine                -- as it was, not as the game rounds it
  put(b)
  log("it lies at %.0f %.0f, body %.2f, engine %.2f", b.x, b.y, share(b.body), share(b.engine))
  return true
end
function sink(b, why, real)                      -- real: it went down before your eyes, and the paper hears of it
  b.sunk = true
  put(b)
  if real then local area = S.area(b) S.news("A boat went down near " .. area, {kind = "traffic", area = area}) end
  if S.there(car) then vh.release(car) end
  car, seat = nil, false
  log("sunk: %s", why)
  say("it is gone. A marina can raise it")
end

-- ---------------------------------------------------------------------------------------------------- the clock
local DONE = {}                                  -- purse.lua: what a payment was for happens when the account shows it, a moment later. false: it never came
local booked = {}                                -- what purse.lua calls: each DONE.x below, and before it the expense is told - when the money is gone, not when it is asked for
setmetatable(DONE, {__newindex = function(_, kind, f)
  booked[kind] = function(d, ok)
    if ok and d.spent and (tonumber(d.sum) or 0) >= 1 then vh.emit("expense", {from = ID, what = d.spent, sum = d.sum, kind = "boat", t = S.minute()}) end
    return f(d, ok)
  end
end})
local purse = load(vh.read_file("purse.lua"), "=purse")()(vh, ID, booked, function() return S.minute() end)
local rentTries = 0
local function berthRent(b)                      -- the account takes one booking at a time: the rent waits its turn, a minute at most
  local sum = S.cost(kind(b).rent)
  local why = purse.pay(sum, {kind = "week", account = true, text = "Berth, " .. b.berth.name, spent = "a berth", name = b.berth.name, paid = S.day() + 7})
  if why and (vh.bank() or math.huge) > sum and rentTries < 60 then rentTries = rentTries + 1 return end
  rentTries = 0
  if not why then
    log("a week in the berth: $%d", sum)
    return purse.tick(vh.ticks())
  end
  say(string.format("the berth at %s is no longer yours: %s", b.berth.name, tostring(why)))
  b.berth = nil
  put(b)
end
function DONE.week(d, ok)
  local b = get()
  if ok and b and b.berth and b.berth.name == d.name then b.berth.paid = d.paid put(b) end
end
local function days(b)                           -- rent, and what happens outside a berth
  if unsure() then return end                    -- whether it lies at a dock of yours is told in a moment
  local today = S.day()
  if today < (b.day or today) then b.day = today put(b) return end      -- an older save
  if b.berth and not b.berth.own and today >= (b.berth.paid or 0) and not purse.busy() and not dockOf(b) then berthRent(b) end
  if today == b.day then return end
  local gone = math.min(14, today - (b.day or today))
  b.day = today
  local home = dockOf(b)                         -- there nothing is to be paid, and nothing happens
  if cfg.wear and not b.sunk and not S.there(car) and not home and not (b.berth and not b.berth.own and flat(b, b.berth) <= NEAR) then
    local knocks = 0
    for _ = 1, gone do if math.random(100) <= 12 then knocks = knocks + 1 end end
    if knocks > 0 then
      b.body = math.max(0.3, share(b.body) - knocks * 0.08)
      log("%d day(s) outside a berth, %d knock(s)", gone, knocks)
      say("somebody or the sea has left marks on it. In a berth it is safe")
    end
  end
  put(b)
end
local function onMap(b)
  local want = cfg.mark and b and not b.sunk and not S.there(car)
  if mark and (not want or flat(mark, b) > 5) then vh.marker_remove(mark.id) mark = nil end
  if want and not mark then local id = vh.marker_add({x = b.x, y = b.y, z = b.z or 0}, "friendly") mark = id and {id = id, x = b.x, y = b.y} end
end
local function tick()
  if not here() or vh.paused() then return end
  purse.tick(vh.ticks())
  local b, at = get(), here()
  owners()
  onMap(b)
  askDocks()
  if b then moor(b) end
  guests(b)
  if not b then return end
  days(b)
  if car and not S.there(car) then log("the game took it away, it comes back at its place") car, seat = nil, false end
  if car then
    if n("ENTITY::IS_ENTITY_DEAD", car) or (n("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", car) or 0) > 0.95 then return sink(b, "wrecked or under water", true) end
    local wheel = atWheel()
    local storm = cfg.storm and K.storm() == "on"
    if not storm then stormSaid = false          -- the next storm is said again
    elseif wheel and not seat and not stormSaid then      -- said, not forbidden: it is your boat
      stormSaid = true
      say("a storm is on. The harbour master says: stay in. It is your boat, and your choice")
    end
    if seat and not wheel then                   -- you got out
      if cfg.auto and b.anchor ~= true then anchor(true) b = get() end
      note(b)
    elseif vh.ticks() - savedAt > 10000 then note(b) end
    if cfg.fuel and wheel and vh.mission() ~= true then if F.step(b, car, "boat") then put(b) end else F.rest() end
    seat = wheel
    if flat(S.pos(car), at) > AWAY and not aboard() then
      note(b)
      if n("ENTITY::IS_ENTITY_ON_SCREEN", car) then drop() else drop(true) end
    end
  elseif not b.sunk and not busy and vh.ticks() >= tryAt and able() and flat(b, at) < OUT then vh.after(0, bring) end
end
vh.every(1000, function() tick() end)

-- ---------------------------------------------------------------------------------------------------- at the marina
local function money(v) return "$" .. tostring(math.floor(v)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "") end
local function pay(sum, what, kind, d)           -- the wallet first, then the account; true: paid, or on its way
  d = d or {}
  d.kind, d.text, d.spent = kind, what, what
  local why = purse.pay(sum, d)
  if why then say("not paid - " .. why) return false end
  purse.tick(vh.ticks())
  if purse.busy() then say("the account is booking it, one moment") end
  return true
end
local function paidFor(d, ok)                    -- the boat it was for, or nil and the money comes back
  if not ok then say("not paid - the account did not book it") return end
  local b = get()
  if b and b.model == d.model then return b end
  if d.sum > 0 and not purse.into(d.sum, {kind = "back", text = d.text, untaxed = true}) then say(money(d.sum) .. " are yours again") end
end
local function marina()                          -- the one you stand at, or nil and says so
  if not able() then say(notNow(true)) return end
  local q = quayNear(here(), NEAR)
  if not q then say("go to a marina first") end
  return q
end
local function mine()                            -- your boat, when it lies near this marina
  local b, q = get(), nil
  if not b then say("you have none") return end
  q = marina()
  if not q then return end
  if b.sunk then say("have it raised first") return end
  if flat(S.there(car) and S.pos(car) or b, q) > NEAR then say("bring it here first") return end
  return b, q
end
local function buy(k)
  if get() then return say("you have one already. Sell it first") end
  if purse.busy() then return say("your last payment is still on its way") end
  local q = marina()
  if not q or busy then return end
  if cfg.storm and K.storm() == "on" then return say("no boat is handed over in a storm. Come back when it is over") end
  local price = S.cost(k.price)
  if (vh.cash() or 0) < price and (vh.bank() or 0) < price then return say("the " .. k.name .. " costs " .. money(price)) end
  vh.decide{title = k.name, text = "It will lie in the water at " .. q.name .. ". It stays where you leave it.", confirm = "Pay " .. money(price), on_answer = function(id)
    if id ~= "yes" or get() or busy then return end
    vh.after(0, function()
      local who, mine = whose.now(), round
      busy = true
      local b = {model = k.model, x = q.x, y = q.y, z = 0, h = 0, body = 1, engine = 1, anchor = true, day = S.day()}
      local e, why = findWater(b, q)             -- first the boat, then the money
      if mine ~= round then return end           -- a save was loaded meanwhile
      busy = false
      if not e then return say(why == "spawn" and "no boat could be made. Switch on experimental spawning in SETTINGS > Labs" or "there is no room in the water here, try another marina") end
      if whose.now() ~= who or get() then return vh.delete(e) end
      local p = S.pos(e)
      b.x, b.y, b.z, b.h = p.x, p.y, p.z, n("ENTITY::GET_ENTITY_HEADING", e) or 0
      making = e                                 -- not yours yet: a load or the end of the mod takes it away
      n("VEHICLE::SET_BOAT_ANCHOR", e, true)
      if not pay(price, k.name, "buy", {boat = b, at = q.name}) then making = nil vh.delete(e) end
    end)
  end}
end
function DONE.buy(d, ok)
  local e = S.there(making) and making or nil
  making = nil
  local k = type(d.boat) == "table" and kind(d.boat)
  if not ok or not k or get() then
    if e then vh.delete(e) end
    if ok then purse.into(d.sum, {kind = "back", text = d.text, untaxed = true}) end
    return say(ok and "not bought - you get the money back" or "not bought - the account did not book it")
  end
  if e then
    car = e
    n("VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER", car, true)
    n("VEHICLE::SET_VEHICLE_IS_STOLEN", car, false)
    note(d.boat)
  else put(d.boat) end                           -- a load in between: it comes as after every load
  receipts.bought("boat", d.sum, k.name, {model = k.model}, "boat-" .. whose.now())
  log("bought: %s for %d at %s", k.name, d.sum, d.at)
  say(string.format(vh.units() == "imperial" and "the %s is yours. It lies %.0f yd from here" or "the %s is yours. It lies %.0f m from here", k.name, S.far(e and S.pos(e) or d.boat, here()) * (vh.units() == "imperial" and 1.0936 or 1)))
end
local function worth(b) return math.floor(kind(b).price * 0.55 * (0.4 + 0.6 * whole(b))) end
local function sell()
  local b, q = mine()
  if not b then return end
  if aboard() then return say("get out first") end
  local k, sum, who = kind(b), worth(b), whose.now()
  vh.decide{title = "Sell the " .. k.name, text = "The marina takes it as it is.", confirm = "Take " .. money(sum), on_answer = function(id)
    b = get()                                    -- the game went on while the question stood there
    if id ~= "yes" or whose.now() ~= who or not b or b.sunk or kind(b) ~= k or aboard() then return end
    local why = purse.into(sum, {kind = "sell", account = true, text = "Sold: " .. k.name, model = b.model, at = q.name})
    if why then return say("not sold - " .. why) end
    vh.emit("income", {from = ID, what = "a boat", sum = sum, kind = "sale", t = S.minute()})
    purse.tick(vh.ticks())
  end}
end
function DONE.sell(d, ok)                        -- the account has the money: only now it is gone
  local b = get()
  if not b or b.model ~= d.model then return end
  if not ok then return say("not sold - the account did not book it") end
  local kept = {}
  for key, v in pairs(b) do kept[key] = v end
  receipts.sold("sold", d.sum, kind(b).name, {boat = kept}, "boat-" .. whose.now())
  put(nil)
  drop()
  let = nil                                      -- sold is sold: it is nobody's boat to come back to
  log("sold at %s for %d", d.at, d.sum)
  say("sold for " .. money(d.sum))
end
local function repairCost(b) return S.cost(math.max(50, math.floor(kind(b).price * 0.2 * (1 - whole(b))))) end
local function repair()
  local b = mine()
  if not b then return end
  if S.there(car) then b.body, b.engine = health() end
  if whole(b) > 0.99 then return say("nothing is broken") end
  pay(repairCost(b), "Boat repair", "repair", {model = b.model})
end
function DONE.repair(d, ok)
  local b = paidFor(d, ok)
  if not b then return end
  b.body, b.engine = 1, 1
  put(b)
  if S.there(car) then
    n("VEHICLE::SET_VEHICLE_FIXED", car)
    n("VEHICLE::SET_VEHICLE_BODY_HEALTH", car, 1.0)
    n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", car, 1.0)
  end
  log("repaired")
  say("as good as new")
end
local function rent()
  local b = get()
  if not b then return say("buy a boat first") end
  local k = able() and dockAt(here())            -- a dock of your own costs nothing
  if k then
    if b.berth and b.berth.own == k.id then return say("this berth is yours already") end
    b.berth = {name = k.name, x = k.x, y = k.y, z = k.z, own = k.id}
    put(b)
    log("the berth is the own dock %s", k.name)
    return say(string.format("%s is your berth now. It is your own and costs nothing", k.name))
  end
  local q = marina()
  if not q then return end
  if b.berth and not b.berth.own and b.berth.name == q.name then return say("this berth is yours already") end
  local sum = S.cost(kind(b).rent)
  pay(sum, "Berth, " .. q.name, "berth", {model = b.model, berth = {name = q.name, x = q.x, y = q.y, z = q.z, paid = S.day() + 7}})
end
function DONE.berth(d, ok)
  local b = paidFor(d, ok)
  if not b then return end
  b.berth = d.berth
  put(b)
  log("a berth at %s for %d a week", b.berth.name, d.sum or 0)
  say(string.format("a berth at %s is yours, %s each week from your account", b.berth.name, money(d.sum or 0)))
end
local function giveUp()
  local b = get()
  if not b or not b.berth then return say("you have no berth") end
  say("the berth at " .. b.berth.name .. " is given up")
  b.berth = nil
  put(b)
end
local function refuel()                          -- at a marina, or a quarter brought out to a boat that drifts
  local b = get()
  if not cfg.fuel then return say("the fuel is not counted. The switch is under Settings") end
  if not b or b.sunk then return say(b and "it is sunk" or "you have none") end
  if not able() then return say(notNow(true)) end
  if not S.there(car) or flat(S.pos(car), here()) > 15 then return say("go on board first") end
  local far = quayNear(S.pos(car), NEAR) == nil and not dockOf(b)
  if F.why(b, far) then return say(far and "only when the tank is empty. Else go to a marina" or "the tank is full") end
  pay(F.price(b, "boat", far), "Boat fuel", "fuel", {model = b.model, far = far or nil})
end
function DONE.fuel(d, ok)
  local b = paidFor(d, ok)
  if not b then return end
  F.fill(b, d.far)
  put(b)
  say(d.far and "somebody brought you a quarter of a tank" or "the tank is full")
end
local function raiseCost(b) return S.cost(math.floor(kind(b).price * (berthOf(b) and 0.08 or 0.12))) end
local function raise()
  local b = get()
  if not b then return say("you have none") end
  if not b.sunk then return say("it is not sunk") end
  if not able() then return say(notNow(true)) end
  if cfg.storm and K.storm() == "on" then return say("nobody raises a boat in a storm. It waits, and nothing more happens to it") end
  if berthOf(b) or quayNear(b) then pay(raiseCost(b), "A boat raised", "raise", {model = b.model}) end
end
function DONE.raise(d, ok)
  local b = paidFor(d, ok)
  local q = b and (berthOf(b) or quayNear(b))
  if not q then return end
  b.sunk, b.search, b.anchor, b.body, b.engine = nil, true, true, 0.5, 0.5
  b.x, b.y, b.z, b.h = q.x, q.y, 0, 0
  put(b)
  tryAt = 0
  log("raised, it waits at %s", q.name)
  say("it waits at " .. q.name .. ", and needs repairs")
end
receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
  boat = {has = function(d) local b = get() return b ~= nil and b.model == d.model end, undo = function() put(nil) drop() let = nil end},
  sold = {undo = function(d) if type(d.boat) == "table" and not get() then put(d.boat) end end},
})

-- ---------------------------------------------------------------------------------------------------- the page
local page, shop = vh.page("My boat"), vh.page("Buy a boat")
local function place(b)
  if b.sunk then return "sunk" end
  local at, p = here(), S.there(car) and S.pos(car) or b
  if not at then return "-" end
  local d = flat(p, at)
  local far = vh.units() == "imperial" and (d < 300 and string.format("%d yd", d * 1.0936 // 1) or string.format("%.1f mi", d / 1609.344)) or d < 1000 and string.format("%d m", d // 1) or string.format("%.1f km", d / 1000)
  return far .. ", " .. S.area({x = p.x, y = p.y, z = p.z or 0})
end
page:section("Your boat")
page:status("Boat", function() local b = get() return b and kind(b).name or "None yet" end)
page:status("It lies", function() local b = get() return b and place(b) or "-" end)
page:status("Condition", function() local b = get() return b and (b.sunk and "sunk" or string.format("body %d %%, engine %d %%", share(b.body) * 100 // 1, share(b.engine) * 100 // 1)) or "-" end)
page:status("Fuel", function() local b = get() return b and (cfg.fuel and F.words(b) or "not counted") or "-" end)
page:status("Anchor", function() local b = get() return b and (b.anchor and "dropped" or "up") or "-" end)
page:status("Berth", function()
  local b = get()
  local k = b and (dockOf(b) or berthOf(b) and b.berth.own and b.berth)
  if k then return k.name .. ", your own, free" end
  return b and berthOf(b) and string.format("%s, paid for %d more days", b.berth.name, math.max(0, b.berth.paid - S.day())) or "None"
end)
local function turnAnchor()
  local b = get()
  if not b or not S.there(car) then return say("it is not here") end
  if flat(S.pos(car), here()) > 15 then return say("go on board first") end
  if not b.anchor and n("ENTITY::GET_ENTITY_SPEED", car) > 4 then return say("slow down first") end
  anchor(not b.anchor)
  say(get().anchor and "the anchor is dropped" or "the anchor is up")
end
page:action("Drop or weigh the anchor", turnAnchor)
page:section("At a marina")
page:status("Marina", function() local at = here() local q, d = nil, nil if at then q, d = quayNear(at) end return q and (d <= NEAR and q.name or string.format("%s, %.1f %s", q.name, d / (vh.units() == "imperial" and 1609.344 or 1000), vh.units() == "imperial" and "mi" or "km")) or "-" end)
page:link("Buy a boat", shop)
page:action("Repair it", repair)
page:status("Repairs cost", function() local b = get() return b and not b.sunk and (whole(b) > 0.99 and "nothing is broken" or money(repairCost(b))) or "-" end)
page:action("Refuel", refuel)
page:help("At a marina or at your own dock, by what is missing: up to $300. Out on the water, with an empty tank, a quarter is brought to you for twice the price.")
page:action("Rent a berth here", rent)
page:help("By the week, from your account. In the berth nothing happens to the boat. At a dock of your own it is free.")
page:action("Give the berth up", giveUp)
page:action("Have it raised", raise)
page:help("After it sank. It then waits at your berth, or at the marina nearest to where it went down.")
page:action("Sell it", sell)
page:action("Lead me to the nearest marina", function()
  local at = here()
  local q = at and quayNear(at)
  if q then vh.emit("guide_to", {name = q.name, x = q.x, y = q.y, z = q.z, from = ID, kind = "harbour"}) say(q.name) end
end)
page:help("With the part Map markers.")
cfg = page:settings({
  {id = "auto", label = "Anchor when you get out", section = "Settings", default = true},
  {id = "wear", label = "Marks outside a berth", default = true, help = "Now and then a knock while it lies anywhere else. It never sinks by that, and nobody takes it."},
  {id = "fuel", label = "Fuel for my boat", default = false, help = "In testing. A full tank lasts 40 minutes under way, four times as long when it lies still. Empty, the boat drifts."},
  {id = "mark", label = "Show it on the map", default = false},
  {id = "storm", label = "A word about storms (in testing)", default = true, help = "At a storm warning you are told where your boat lies and whether it is at anchor. While the storm is on no boat is handed over or raised, and you are told once when you take the wheel. The mod itself does nothing to your boat in a storm. With Storm season it is its storm, else the weather of the game."},
})
local function stormWord(now, was)               -- the sky has changed
  local b = cfg.storm and not was and now and get()      -- a warning, or a storm without one
  if not b or b.sunk then return end
  local where = place(b)
  say(string.format(b.anchor and "a storm is coming. Your boat lies at anchor: %s" or "a storm is coming. Your boat is not at anchor: %s", where))
end
K.heard(function(now, was) stormWord(now, was) end)
page:section("Keys")
page:key("anchor", "Drop or weigh the anchor", nil, turnAnchor)
shop:info("Stand at a marina. The boat is put into the water there, and it stays where you leave it.")
for _, k in ipairs(BOATS) do
  shop:section(k.name)
  shop:status("Price of the " .. k.name, function() return money(S.cost(k.price)) .. ", berth " .. money(S.cost(k.rent)) .. " a week" end)
  shop:action("Buy the " .. k.name, function() buy(k) end)
end

whose.turn(function(_, was)
  local b = car and S.there(car) and whose.get("boat", nil, was)
  if type(b) == "table" then note(b, was) end      -- the last look may be ten seconds old
  tryAt = 0
  F.rest()
  forget()
  if car then drop(false, was) end
  if purse.busy() and S.there(making) then vh.delete(making) making = nil end      -- paid for a moment ago: it comes when the one who paid is back
  if mark then vh.marker_remove(mark.id) mark = nil end
end)
vh.on("player_spawned", function()               -- after a load, a death, an arrest or a change of who is played
  if S.there(making) then vh.delete(making) end
  local b = get()
  local stays = b and not b.sunk and S.there(car) and vh.model_key(car) == S.model(b.model)      -- you died near it: it still lies there, and a second one would lie in it. A load has taken it away
  if stays then log("it still lies there") else car, seat = nil, false end
  F.rest()
  busy, tryAt, making, round = false, vh.ticks() + 5000, nil, round + 1
  forget()
end)
local function over()                            -- the mod ends
  F.rest()
  local b = get()
  if b and S.there(car) then note(b) end
  if S.there(making) then vh.delete(making) end
  making, round = nil, round + 1
  if b and not b.sunk and S.there(car) then vh.store.set("left", {id = tostring(car), who = whose.now()}) end      -- for the next start: it lies there until nobody looks
  drop()
  if mark then vh.marker_remove(mark.id) end
  if (toldKey or "") ~= "" then vh.emit("estate_guests", {from = ID, list = {}}) end
end
vh.on_stop(function() over() end)

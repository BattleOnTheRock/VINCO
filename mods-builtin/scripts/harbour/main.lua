-- Harbour jobs: goods from jetty to jetty, boats that have to be brought somewhere, people in the water, fishing. Built-in mod of
-- VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing.
--   an order   is a list of legs, one after the other: "quay" a jetty, "boat" one that waits for you, "swimmer" somebody in the water,
--              "spot" a place to fish. step() looks at it twice a second
--   the water  no function tells the mod where water is. So a boat or a person is put there, looked at after a moment, and taken away
--              again when it does not swim: findWater() and findSwimmer() below
--   the grade  five stars: knocks, the time, how fast you come in
--   ranks      five (job.lua): rescues, night deliveries, large boats, tours over three jetties
--   places     quays.txt: marinas, boat ramps and coast guard stations of the map, all real
-- Guests who climb aboard are not proven in the game, so they have a switch of their own, off. Without them you fish alone.
--   the catch  fish.lua: species, the ice box, prices by harbour and day, the book; its switch "Sell the catch yourself"
--   a boat with engine trouble: wreck.lua
-- Events: the job events of the part Work, "income", "deed" and "news" (somebody saved), "stage_people".

local ID = "harbour"
local n = vh.native
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local done = vh.store.get("done", 0)
local best = vh.store.get("best", 0)             -- the best catch in kg
local OPENS = {"", "Rescues come in: people in the water.", "Night deliveries come in: half as much again, and no papers.", "Large boats are yours now: they pay 40 % more.", "Tours over three jetties come in."}
local K = load(vh.read_file("sky.lua"), "=sky")()(vh)      -- is a storm coming, or on
local O = load(vh.read_file("onejob.lua"), "=onejob")()(vh, ID)      -- one job at a time: "job_on"
local J = load(vh.read_file("job.lua"), "=job")()(vh, S, ID, {label = "Harbour jobs", names = {"Deckhand", "Boatman", "Helmsman", "Skipper", "Harbour master"}, opens = OPENS, count = function() return done end})
local QUAYS = J.places("quays.txt")
local SEA = {}                                   -- the ones at sea level; a ramp at a lake lies higher
for _, q in ipairs(QUAYS.boat or {}) do if q.z <= 6 then SEA[#SEA + 1] = q end end
local WATER = {}                                 -- measured in the game: there it is deep enough
for line in (vh.read_file("water.txt") or ""):gmatch("[^\r\n]+") do
  local name, x, y, high = line:match("^([^#|][^|]*)|(-?[%d.]+)|(-?[%d.]+)|[%d.]+|?([%d.]*)")
  if name then WATER[name] = {x = tonumber(x), y = tonumber(y), z = 1.0 + (tonumber(high) or 0)} end
end
local SMALL, LARGE = {"dinghy", "squalo", "speeder700gt"}, {"marquis", "azure", "dinghy"}
local SWIMMERS = {"a_m_x_aa_genpopfishing_casual_mixed_mid_00", "a_f_x_ca_boatowner_casual_mixed_mid_00", "a_m_x_aa_genpopcuban_casual_mixed_mid_00"}
local KINDS = {
  {id = "goods", title = "Goods by boat"},
  {id = "ferry", title = "Bring a boat over"},
  {id = "rescue", title = "Somebody in the water"},
  {id = "fishing", title = "Fishing trip"},
  {id = "repair", title = "Engine trouble"},
}
local RANK = {rescue = 2, repair = 2}
local cfg
local job                                        -- {kind, legs, i, title, pay, since, due, car, knocks, ...}
local lent                                       -- the company's boat
local guests = {}
local timer

local function say(text) vh.notify("Harbour: " .. text) end
local function log(...) vh.log(ID .. ": " .. string.format(...)) end
local function notNow(small)                     -- S.free() says only no: this says why. small: for the middle of a sentence
  local p, why = S.me(), "Not now"
  if p and S.alive(p) and not vh.paused() then
    if vh.has("mission") and vh.mission() == true then why = "Not during a mission"
    elseif (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0 then why = "Not while the police are after you" end
  end
  return small and why:sub(1, 1):lower() .. why:sub(2) or why
end
local F = load(vh.read_file("fish.lua"), "=fish")()(vh, S, {log = log, say = say, quays = function() return SEA end, near = J.near, dist = J.dist})
local W = load(vh.read_file("wreck.lua"), "=wreck")()(vh, S)
local function isBoat(car) return n("VEHICLE::IS_THIS_MODEL_A_BOAT", vh.model_key(car) or 0) == true end
local function large(car) return (n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) or 0) >= 6 end
local function wet(e) return n("ENTITY::IS_ENTITY_IN_WATER", e) == true end
local function steering()                        -- the boat you steer
  local p = S.me()
  local car = p and S.car(p)
  if car and isBoat(car) and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == p then return car end
end
local function dry(at, metres)                   -- a road that near: no water
  local r = vh.road_near({x = at.x, y = at.y, z = at.z})
  return r ~= nil and S.far(r, at) < metres
end

-- ---------------------------------------------------------------------------------------------------- where the water is
-- Both wait, so they run in a timer. still() says whether anybody wants the answer any more.
local function clear(at, metres)                 -- no other vehicle there
  for _, v in ipairs(vh.nearby_vehicles(120, 32) or {}) do if S.there(v) and S.far(S.pos(v), at) < metres then return false end end
  return true
end
local function findWater(q, models, still)       -- a boat that swims near the place q; -> boat, point
  local tries, known = 0, WATER[q.name]          -- the measured place first, then round about
  for _, d in ipairs({0, 18, 35, 55, 80, 110}) do
    for k = 0, d == 0 and (known and 0 or -1) or 7 do
      local a = k * math.pi / 4 + d
      local at = d == 0 and {x = known.x, y = known.y, z = 1.0} or {x = q.x + math.cos(a) * d, y = q.y + math.sin(a) * d, z = 1.0}
      if tries < 8 and (d == 0 or not dry(at, 14)) and clear(at, 9) then
        tries = tries + 1
        local key = S.model(models)
        local boat = key and vh.spawn_vehicle(key, at, a)
        if not boat then return nil end          -- spawning is off
        vh.wait(1500)
        if not still() then vh.delete(boat); return nil end
        if S.there(boat) and wet(boat) and math.abs(S.pos(boat).z) < 4 then
          log("a boat swims %.0f m from %s, try %d%s", S.far(at, q), q.name, tries, d == 0 and ", the measured place" or "")
          return boat, at
        end
        if S.there(boat) then vh.delete(boat) end
      end
    end
  end
  log("no water found near %s after %d tries", q.name, tries)
end
local function findSwimmer(here, still)          -- somebody who swims, 150 to 260 m from you
  local first = math.random() * 2 * math.pi
  for k = 0, 9 do
    local a, d = first + k * 2.4, 150 + math.random() * 110
    local at = {x = here.x + math.cos(a) * d, y = here.y + math.sin(a) * d, z = 0.4}
    if not dry(at, 60) then
      local ped = vh.spawn_ped(S.model(SWIMMERS[math.random(#SWIMMERS)]), at, a)
      if not ped then return nil end
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", ped, true, true)
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
      n("PED::SET_PED_MAX_TIME_IN_WATER", ped, 900.0)
      vh.wait(1500)
      if not still() then vh.delete(ped); return nil end
      if S.alive(ped) and (n("PED::IS_PED_SWIMMING", ped) or wet(ped)) then log("somebody swims %.0f m away, try %d", d, k + 1); return ped end
      if S.there(ped) then vh.delete(ped) end
    end
  end
  log("no water found for a swimmer")
end

-- ---------------------------------------------------------------------------------------------------- the orders
local function quay(q, what) return {act = "quay", name = q.name, x = q.x, y = q.y, z = q.z, what = what} end
local function other(list, p, from, to, most)
  local near = J.near(list, p, from, to)
  return #near > 0 and near[math.random(math.min(most, #near))][1] or nil
end
local PLAN = {}
function PLAN.goods(p)
  local a = J.near(SEA, p, 0, 9000)[1]
  local b = a and other(SEA, a[1], 1000, 7000, 5)
  if not b then return nil, "there is no jetty near here" end
  local legs, way = {quay(a[1], "load"), quay(b, "unload")}, S.far(a[1], b)
  if J.rank() >= 5 and math.random(100) <= 50 then
    local rest = {}
    for _, q in ipairs(SEA) do if q ~= a[1] then rest[#rest + 1] = q end end
    local c = other(rest, b, 1000, 7000, 4)
    if c then legs[3], way = quay(c, "unload"), way + S.far(b, c) end
  end
  return legs, way
end
function PLAN.ferry(p)
  local a = J.near(SEA, p, 0, 9000)[1]
  local b = a and other(SEA, a[1], 1000, 7000, 5)
  if not b then return nil, "there is no jetty near here" end
  return {{act = "boat", name = a[1].name, x = a[1].x, y = a[1].y, z = a[1].z}, quay(b)}, S.far(a[1], b)
end
function PLAN.rescue(p)
  local home = J.near(SEA, p, 0, 20000)[1]
  if not home then return nil, "there is no jetty near here" end
  return {{act = "swimmer", name = "Somebody in the water", x = p.x, y = p.y, z = 0}, quay(home[1])}, home[2] + 300
end
function PLAN.repair(p)                           -- out there, 500 to 800 m from you, where no road is near
  local first = math.random() * 2 * math.pi
  for k = 0, 11 do
    local a, d = first + k * 2.4, 500 + math.random() * 300
    local at = {x = p.x + math.cos(a) * d, y = p.y + math.sin(a) * d, z = 1.0}
    if not dry(at, 120) then return {{act = "wreck", name = "Boat with engine trouble", x = at.x, y = at.y, z = 0}}, d end
  end
  return nil, "sail out to open water first"
end
function PLAN.fishing(p)
  local home = J.near(SEA, p, 0, 9000)[1]
  if not home then return nil, "there is no jetty near here" end
  local legs = {}
  for i = 1, 3 do legs[i] = {act = "spot", name = "A good spot", x = p.x, y = p.y, z = 0} end
  legs[4] = quay(home[1])
  return legs, 3000
end

local function closeLeg()
  if not job then return end
  if job.mark then vh.marker_remove(job.mark); job.mark = nil end
  if job.prompt then vh.note_close(job.prompt); job.prompt = nil end
  if job.panel then vh.note_close(job.panel); job.panel = nil end
end
local function mark(id)
  if job.mark then vh.marker_remove(job.mark) end
  job.mark = id
  if id then vh.marker_colour(id, "yellow"); vh.marker_name(id, job.title) end
end
local function openLeg()
  local l = job.legs[job.i]
  closeLeg()
  local d = J.dist(S.far(S.pos(S.me()), l))
  if l.act == "quay" or l.act == "boat" or l.act == "wreck" then mark(vh.marker_add({x = l.x, y = l.y, z = l.z}, "objective")) end
  if l.act == "boat" then say(string.format("a boat waits at %s, %s from here", l.name, d))
  elseif l.act == "wreck" then say(string.format("a boat does not start any more, %s from here. The people are ashore already", d))
  elseif l.act == "spot" then if job.i == 1 then say("sail 300 m out and stop where the water is quiet") end
  elseif l.act == "quay" then
    if l.what == "load" then say(string.format("load at %s, %s from here", l.name, d)) else say(string.format("now to %s, %s from here", l.name, d)) end
  end
end
local function off()                             -- everything of an order goes, whatever happened
  closeLeg()
  vh.task_line("harbour")
  if timer then vh.cancel(timer); timer = nil end
  for _, g in ipairs(guests) do S.leave(g, "over") end
  guests = {}
  local j = job
  job = nil
  if not j then return end
  if j.swimmer then
    if S.alive(j.swimmer) and S.car(j.swimmer) then n("TASK::TASK_LEAVE_ANY_VEHICLE", j.swimmer, 0, 0) end
    if S.there(j.swimmer) then vh.release(j.swimmer) end
    vh.emit("stage_people", {from = ID .. ".sea", n = 0})
  end
  if j.boat and S.there(j.boat) then vh.release(j.boat) end
  if j.wreck and S.there(j.wreck) then vh.release(j.wreck) end
end
local function lost(text, why, sunk)             -- why: "cut short": nobody's fault, nothing is counted; "load": it belongs to the world before, nothing is told; sunk: the catch is gone, too
  if not job then return end
  if job.kind == "fishing" and job.catch and not sunk then F.load(job.catch) end      -- what is caught is caught
  if why ~= "load" then J.over{id = job.kind, title = job.title, good = false, stars = 0, since = job.since, why = why} end
  off()
  if text then say(text) end
end

-- ---------------------------------------------------------------------------------------------------- the grade
local function rating(now)
  local r, why = 5, {}
  if job.knocks > 0 then r = r - math.min(2, job.knocks); why[1] = "knocks" end
  if job.fast then r = r - 1; why[#why + 1] = "too fast at the jetty" end
  if job.due and now > job.due then r = r - 1; why[#why + 1] = "too late" end
  if (job.wrong or 0) > 0 then r = r - math.min(2, job.wrong); why[#why + 1] = "tried the wrong thing" end
  return math.max(1, r), why
end
local function finish(now)
  local r, why = rating(now)
  local pay = job.pay * (job.due and now > job.due and 0.75 or 1) * (0.7 + 0.06 * r) * (job.seen and 0.5 or 1)
  if job.kind == "fishing" then
    if job.catch then F.load(job.catch) else pay = pay + job.kg * 5 * job.by end
    if job.kg > best then best = job.kg; vh.store.set("best", best) end
  end
  local ok, no, sum = J.book(job.title, pay)
  local before = J.rank()
  done = done + 1
  vh.store.set("done", done)
  J.over{id = job.kind, title = job.title, pay = ok and sum or 0, good = true, stars = r, since = job.since}
  if ok then say(string.format("$%d, %d of 5 stars", sum, r) .. (#why > 0 and " - " .. table.concat(why, ", ") or ""))
  else say("not paid yet - " .. tostring(no)) end
  if job.kind == "rescue" then
    S.deed("rescue", {points = 4})
    S.news("A boat pulled somebody out of the water", {kind = "city"})
  end
  log("%s done: %d stars, %d knocks, %d s", job.kind, r, job.knocks, (now - job.since) // 1000)
  vh.emit("harbour_done", {kind = job.kind, stars = r})
  off()
  J.grown(before)
end
local function stormEnds(now)                    -- a storm breaks while an order runs: the company calls it off and pays the part that is done
  local r = rating(job.due and math.min(now, job.due) or now)      -- nobody is late because of the weather
  local share = math.max(0.25, (job.i - 1) / #job.legs)
  local pay = job.pay * share * (0.7 + 0.06 * r) * (job.seen and 0.5 or 1)
  if job.kind == "fishing" then if job.catch then F.load(job.catch) else pay = pay + job.kg * 5 * job.by end end      -- what is caught is caught
  local ok, no, sum = J.book(job.title, pay)
  J.over{id = job.kind, title = job.title, pay = ok and sum or 0, good = true, stars = r, since = job.since}
  log("%s called off in a storm at leg %d of %d: %s", job.kind, job.i, #job.legs, ok and "$" .. sum or tostring(no))
  off()
  say(ok and string.format("a storm: the order is called off. $%d for the part that is done. Make for the nearest harbour", sum) or "a storm: the order is called off. Not paid yet - " .. tostring(no))
end
local function nextLeg(now)
  job.i, job.still = job.i + 1, nil
  if job.i > #job.legs then return finish(now) end
  openLeg()
end

-- ---------------------------------------------------------------------------------------------------- twice a second
local function held(so, now, ms)                 -- true once it has been so for that long
  if not so then job.still = nil return false end
  job.still = job.still or now
  return now - job.still >= ms
end
local LEG = {}
function LEG.quay(l, car, here, now, d)
  local v = n("ENTITY::GET_ENTITY_SPEED", car)
  if d < 90 and v > 14 and not job.fast then job.fast = true; say("slow down, your wake breaks the jetties") end
  if not held(d < 130 and v < 1.5, now, l.what and 4000 or 2000) then return d < 130 and v < 1.5 and (l.what == "load" and "Loading" or l.what == "unload" and "Unloading") or nil end
  if l.what == "load" then say("loaded") end
  nextLeg(now)
end
function LEG.boat(l, _, here, now, d)            -- it is put there while you come
  if not job.boat then
    if d < 220 and not job.looking then
      job.looking = true
      local j = job
      vh.after(0, function()
        local boat = findWater(l, J.rank() >= 4 and LARGE or SMALL, function() return job == j end)
        if job ~= j then if boat then vh.release(boat) end return end
        if not boat then return lost("no boat could be put into the water there. Is SETTINGS > Labs > experimental spawning ON?", "cut short") end
        j.boat, j.pay = boat, math.floor(j.pay * (large(boat) and 1.4 or 1))
        n("VEHICLE::SET_BOAT_ANCHOR", boat, true)
        mark(vh.marker_add_for(boat, "objective"))
        say("your boat lies in the water, get in")
      end)
    end
    return
  end
  if not S.there(job.boat) then return lost("the boat is gone", "cut short") end
  if steering() == job.boat then
    n("VEHICLE::SET_BOAT_ANCHOR", job.boat, false)
    job.car, job.body = job.boat, nil
    job.due = now + job.time
    nextLeg(now)
  end
end
local function pullOut()
  local j = job
  if not j or not j.swimmer or j.aboard then return end
  j.aboard = true
  if j.prompt then vh.note_close(j.prompt); j.prompt = nil end
  local ped, seat = j.swimmer, nil
  for s = 2, 0, -1 do if n("VEHICLE::IS_VEHICLE_SEAT_FREE", j.car, s) then seat = s end end
  if seat and S.alive(ped) then n("PED::SET_PED_INTO_VEHICLE", ped, j.car, seat) end
  vh.after(1200, function()
    if job ~= j or not S.there(ped) then return end
    local sits = S.car(ped) == j.car
    log("pulled out: %s", sits and "sits in seat " .. seat or "does not sit, goes below deck")
    if not sits then vh.delete(ped); j.swimmer = nil; vh.emit("stage_people", {from = ID .. ".sea", n = 0}) end
  end)
  say("pulled out, cold but alive")
  nextLeg(vh.ticks())
end
function LEG.swimmer(l, car, here, now)
  if not job.swimmer then
    if not job.looking then
      job.looking = true
      local j = job
      vh.after(0, function()
        local ped = findSwimmer(here, function() return job == j end)
        if job ~= j then if ped then vh.release(ped) end return end
        if not ped then return lost("nobody was found. Sail out to open water first", "cut short") end
        j.swimmer = ped
        vh.emit("stage_people", {from = ID .. ".sea", n = 1})
        mark(vh.marker_add_for(ped, "objective"))
        say(string.format("somebody is in the water, %s from you - come close and slow down", J.dist(S.far(S.pos(car), S.pos(ped)))))
      end)
    end
    return "Looking for them"
  end
  if not S.alive(job.swimmer) then return lost("too late for them", not S.byYou(job.swimmer) and "cut short" or nil) end      -- the sea, or the game took them away: nobody blames you
  local at = S.pos(job.swimmer)
  l.x, l.y = at.x, at.y
  local close = S.far(here, at) < 14 and n("ENTITY::GET_ENTITY_SPEED", car) < 3
  if close and not job.prompt then job.prompt = vh.prompt{text = "Pull them out", entity = job.swimmer, radius = 15, on_use = pullOut}
  elseif not close and job.prompt then vh.note_close(job.prompt); job.prompt = nil end
  return close and "Pull them out" or nil
end
local function engine(j)                          -- the panel over the engine; asked again until it runs
  if job ~= j or j.panel or j.fixing then return end
  j.panel = W.look{fault = j.fault, tried = j.tried, on_pick = function(id, right)
    j.panel = nil
    if job ~= j or not id then return end
    if right then j.fixing = vh.ticks(); return say("that is it. Stay beside it for a moment") end
    j.wrong, j.tried[id] = (j.wrong or 0) + 1, true
    say("that was not it")
  end}
end
function LEG.wreck(l, car, here, now, d)
  if not job.wreck then
    if d < 260 and not job.looking then
      job.looking = true
      local j = job
      vh.after(0, function()
        local boat = findWater({x = l.x, y = l.y, name = "the open sea"}, SMALL, function() return job == j end)
        if job ~= j then if boat then vh.release(boat) end return end
        if not boat then return lost("no boat could be put into the water there. Is SETTINGS > Labs > experimental spawning ON?", "cut short") end
        j.wreck, j.fault, j.tried = boat, W.fault(), {}
        n("VEHICLE::SET_BOAT_ANCHOR", boat, true)
        mark(vh.marker_add_for(boat, "objective"))
        log("engine trouble: %s", j.fault.id)
      end)
    end
    return
  end
  if not S.there(job.wreck) then return lost("the boat is gone", "cut short") end
  local at = S.pos(job.wreck)
  l.x, l.y = at.x, at.y
  local close = S.far(here, at) < 16 and n("ENTITY::GET_ENTITY_SPEED", car) < 2.5
  if job.fixing then
    if S.far(here, at) > 25 then job.fixing = nil; say("you drifted away. Come alongside again") return end
    local left = W.TIME - (now - job.fixing)
    if left > 0 then return "Repairing", string.format("%d s", math.ceil(left / 1000)) end
    n("VEHICLE::SET_BOAT_ANCHOR", job.wreck, false)
    say("it runs again. The owner comes out with the next boat")
    return nextLeg(now)
  end
  if close and not job.prompt and not job.panel then local j = job; job.prompt = vh.prompt{text = "Look at the engine", entity = job.wreck, radius = 17, on_use = function() if j.prompt then vh.note_close(j.prompt); j.prompt = nil end engine(j) end}
  elseif not close and job.prompt then vh.note_close(job.prompt); job.prompt = nil end
  return close and "Look at the engine" or "Come alongside, slowly"
end
function LEG.spot(l, car, here, now)             -- quiet water, far from the jetties and from the last spot
  local nearest = J.near(SEA, here, 0, 1e9)[1]
  local from = nearest and nearest[2] or 1e9
  local last = job.i > 1 and S.far(here, job.spot) or 1e9
  local need = math.max(300 - from, 200 - last)
  l.x, l.y = here.x, here.y
  if need > 0 then job.still = nil return "Sail on", J.dist(need) end
  local caught = held(n("ENTITY::GET_ENTITY_SPEED", car) < 2 and wet(car), now, 15000)
  if job.still and now - (job.fishAt or -1e9) > 4000 then job.fishAt = now vh.emit("fishing", {from = ID, on = true, boat = true}) end      -- Licence and wallet: the wildlife office may come alongside
  if not caught then return job.still and "Fishing" or "Stop here to fish", job.still and string.format("%d s", 15 - (now - job.still) // 1000) end
  local kg = math.floor(5 + math.random() * 15 + math.min(20, from / 100))
  job.kg, job.spot = job.kg + kg, {x = here.x, y = here.y}
  say(string.format("%d kg, %d kg in all", kg, job.kg))
  local got, names, record = F.catch(kg, from, S.area(here))
  if #got > 0 then vh.note{kind = "info", title = record and "Your best one so far" or "On the hook", text = names, seconds = 9} end
  if cfg.market then job.catch = job.catch or {}; for _, x in ipairs(got) do job.catch[#job.catch + 1] = x end end
  nextLeg(now)
end
local function seatGuests(car)                   -- in testing: from the jetty into the boat
  local p = S.pos(car)
  local q = J.near(SEA, p, 0, 150)[1]
  if not q then return say("guests wait at a jetty only: you sail alone") end
  local at = J.kerb(q[1], 0, 60)
  for i = 1, math.min(2, S.room()) do
    if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, i - 1) then
      local g, why = S.person{model = {"a_m_x_aa_genpopfishing_casual_mixed_mid_00", "a_f_x_ca_boatowner_casual_mixed_mid_00"}, at = {x = at.x + i, y = at.y, z = at.z}, name = "Guest"}
      if g then
        guests[#guests + 1] = g
        g.seat, g.since = i - 1, vh.ticks()
        n("TASK::TASK_ENTER_VEHICLE", g.ped, car, 12000, g.seat, 1.0, 1)
      else log("no guest: %s", tostring(why)) end
    end
  end
  if #guests > 0 then say("your guests are getting in, stay at the jetty") end
end
local function guestsReady(car, now)
  local ready = true
  for i = #guests, 1, -1 do
    local g = guests[i]
    if g.over then table.remove(guests, i)
    elseif not g.aboard then
      if S.car(g.ped) == car then g.aboard = true; log("a guest sits in seat %d after %d s%s", g.seat, (now - g.since) // 1000, g.put and ", put there" or "")
      elseif now - g.since > 20000 then log("a guest did not get in"); S.leave(g, "no seat"); table.remove(guests, i)
      else
        if now - g.since > 15000 and not g.put then g.put = true; n("PED::SET_PED_INTO_VEHICLE", g.ped, car, g.seat) end
        ready = false
      end
    end
  end
  return ready
end
local toldAt = 0
local COMES = 900000                              -- ms: so long the boat of a ferry order waits for you
local function step()
  local now, p = vh.ticks(), S.me()
  if not job then return end
  if not p then return lost(nil, "load", true) end      -- a save is being loaded: the catch belongs to the world before
  if not S.alive(p) then return lost("you are down, the order is off", "cut short") end
  if vh.has("mission") and vh.mission() == true then return lost("the order is off, you have something else to do", "cut short") end
  if cfg.storm and K.storm() == "on" then return stormEnds(now) end
  if job.swimmer and now - toldAt > 5000 then toldAt = now; vh.emit("stage_people", {from = ID .. ".sea", n = 1}) end
  local l = job.legs[job.i]
  local car = steering()
  if l.act == "boat" then
    if now - job.since > COMES then return lost("you never came for the boat, somebody else brings it over", "never came") end      -- nobody waits for ever, and no other job could begin
  else
    if not S.there(job.car) then return lost("the boat is gone, and the order with it", "cut short", true) end      -- the game took it away: not your fault
    if n("ENTITY::IS_ENTITY_DEAD", job.car) then return lost("the boat is wrecked, and the order with it", nil, true) end
    if car ~= job.car then
      job.out = job.out or now
      if now - job.out > 90000 then return lost("you left the boat, the order went to somebody else") end
      return vh.task_line("harbour", {left = "Back to the boat", right = string.format("%d s", 90 - (now - job.out) // 1000), warn = true})
    end
    job.out = nil
    local body = n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)
    if job.body and body < job.body - 0.02 then job.knocks = job.knocks + 1; say("careful, that was a knock") end
    job.body = body
  end
  local here = S.pos(car or p)
  if job.night and not job.seen and job.i > 1 then
    for _, g in ipairs(QUAYS.guard or {}) do
      if S.far(here, g) < 300 then job.seen = true; say("the coast guard has seen you - they keep half of the goods"); log("seen by %s", g.name) break end
    end
  end
  if job.kind == "fishing" and job.i == 1 and cfg.guests then
    if not job.seated then job.seated = true; seatGuests(car) end
    if not guestsReady(car, now) then return vh.task_line("harbour", {left = "Your guests are getting in"}) end
  end
  local d = S.far(here, l)
  local word, right = LEG[l.act](l, car, here, now, d)
  if not job then return end
  l = job.legs[job.i]
  local left = job.due and (job.due - now) // 1000
  vh.task_line("harbour", {left = word or l.name, mid = left and (left > 0 and string.format("%d:%02d", left // 60, left % 60) or "too late") or nil, right = right or J.dist(S.far(here, l)),
                           warn = left ~= nil and left < 30, progress = (job.i - 1) / #job.legs})
end

-- ---------------------------------------------------------------------------------------------------- taking one
local function kindOf(k) for _, v in ipairs(KINDS) do if v.id == k then return v end end end
-- Your register (the parts Court and Police Supremacy, "may_ask"): with a crime in it the harbour master gives you no order. Somebody in the water is not asked about.
-- Nobody answers, or the switch is off: everything is allowed.
J.asks{order = {what = "Working for the harbour", need = {grade = 2}}}
local function barred()                          -- the reason and what helps, or nil
  if cfg and cfg.register == false then return nil end
  local ok, why, help = J.let("order")
  if not ok then return why .. (help and ". " .. help or "") end
end
local function whyNot(k)
  if not vh.has("road_near") then return "This needs a newer menu" end
  if job then return "You have an order already" end
  if O.why() then return O.why(true) end
  if not S.free() then return notNow() end
  if cfg.storm and K.storm() == "on" then return "Nobody puts to sea in a storm. The orders wait until it is over" end
  local may, why = J.may("boat")
  if not may then return why end
  local past = k ~= "rescue" and barred()
  if past then return past end
  if J.rank() < (RANK[k] or 1) then return k == "repair" and "Repairs need rank 2" or "Rescues need rank 2" end
  if k == "ferry" then return nil end            -- the boat is waiting for you
  local car = steering()
  if not car then return "Get to the wheel of a boat first" end
  if large(car) and J.rank() < 4 then return "A large boat needs rank 4" end
  if k == "goods" and J.night() and J.rank() < 3 then return "Deliveries at night need rank 3" end
  return nil
end
local function weight(big, k) return (1 + 0.2 * (J.rank() - 1)) * (big and 1.4 or 1) * (k == "goods" and J.night() and 1.5 or 1) * cfg.pay / 100 end
local BASE = {goods = 130, ferry = 160, rescue = 230, fishing = 90, repair = 210}
local function payFor(k, way, by) return math.max(20, math.min(5000, math.floor((BASE[k] + ((k == "goods" or k == "ferry") and way * 0.025 or 0)) * by))) end
local function take(k)
  local why = whyNot(k)
  if why then return say(why) end
  local car, p = steering(), S.pos(S.me())
  local legs, way = PLAN[k](p)
  if not legs then return say(way) end
  local now, by = vh.ticks(), weight(car ~= nil and k ~= "ferry" and large(car), k)
  local rent = lent and lent == car and k ~= "ferry"
  local time = math.floor((90 + way / 12 + (legs[1].what == "load" and S.far(p, legs[1]) / 12 or 0)) * cfg.time * 10)
  local night = k == "goods" and J.night()
  job = {kind = k, title = night and "Night delivery" or kindOf(k).title, legs = legs, i = 1, car = k ~= "ferry" and car or nil, since = now, time = time, due = k == "goods" and now + time or nil, night = night,
         knocks = 0, kg = 0, by = by * (rent and 0.8 or 1) * (k == "fishing" and cfg.guests and 1.3 or 1), pay = 0}
  job.pay = payFor(k, way, job.by)
  timer = vh.every(500, step)
  O.look()                                       -- the others hear of the order at once
  say(k == "fishing" and "a fishing trip: three spots, then home with the catch" or string.format("%s, $%d", job.title, job.pay))
  if night then say("the goods have no papers: stay 300 m away from the coast guard") end
  openLeg()
  log("%s: %d legs, %.0f m, $%d%s", k, #legs, way, job.pay, rent and ", a company boat" or "")
  return true
end
local function any()
  local list = {}
  for _, k in ipairs(KINDS) do if not whyNot(k.id) then list[#list + 1] = k.id end end
  if #list == 0 then return say(whyNot("ferry") or notNow()) end
  take(list[math.random(#list)])
end
local function giveUp() if job then lost("order given back") else say("you have no order") end end

-- ---------------------------------------------------------------------------------------------------- a boat of the company
local lending = false
local function letBoat()
  local b = lent
  lent = nil
  if b and S.there(b) then vh.release(b) end
end
local function boatHere()
  local p = S.me()
  if not p or S.car(p) then return say("get out first") end
  if not S.free() then return say(notNow(true)) end
  if cfg.storm and K.storm() == "on" then return say("the company puts no boat into the water in a storm") end
  local may, why = J.may("boat")
  if not may then return say(why) end
  local q = J.near(SEA, S.pos(p), 0, 200)[1]
  if not q then return say("go to a marina or a boat ramp first") end
  if lending or lent and S.there(lent) then return say("a boat of the company is here already") end
  lending = true
  say("one moment, the boat is on its way into the water")
  vh.after(0, function()
    local ok, boat = pcall(findWater, q[1], J.rank() >= 4 and LARGE or SMALL, function() return lending end)
    local wanted = lending
    lending = false
    if not ok then return log("no boat: %s", tostring(boat)) end
    if not boat then return say("no boat could be put into the water there. Is SETTINGS > Labs > experimental spawning ON?") end
    if not wanted then return vh.release(boat) end
    lent = boat
    n("VEHICLE::SET_BOAT_ANCHOR", boat, true)
    say(string.format("your boat lies in the water, %s from you - it costs a fifth of your pay", J.dist(S.far(S.pos(boat), S.pos(S.me() or boat)))))
  end)
end
vh.every(5000, function()                        -- the anchor comes up when you steer it; left behind, the game may have it
  if not lent then return end
  local p = S.me()
  if not S.there(lent) then lent = nil
  elseif steering() == lent then n("VEHICLE::SET_BOAT_ANCHOR", lent, false)
  elseif p and S.far(S.pos(lent), S.pos(p)) > 300 then letBoat() end
end)

-- ---------------------------------------------------------------------------------------------------- other mods
vh.every(2000, function()                        -- the fish buyer: you lie at a jetty, or stand there, with something on ice
  if #F.box().fish == 0 or job or vh.paused() then return end
  local p = S.me()
  if not p or not S.free() then return end
  local here = S.pos(p)
  F.away(here)
  if n("ENTITY::GET_ENTITY_SPEED", S.car(p) or p) > 1.5 then return end
  local q = J.near(SEA, here, 0, steering() and 130 or 40)[1]
  if q then F.offer(q[1], here) end
end)
J.offers(function()                              -- three of the five: first the ones you can do right now
  local can, cannot = {}, {}
  for _, k in ipairs(KINDS) do
    local why = whyNot(k.id)
    table.insert(why and cannot or can, {id = k.id, title = k.title, pay = payFor(k.id, 3000, weight(false, k.id)) + (k.id == "fishing" and 300 or 0), minutes = k.id == "fishing" and 6 or 4,
                                         need = k.id == "ferry" and "A boat licence" or "A boat licence and a boat", ok = why == nil, why = why})
  end
  for _, v in ipairs(cannot) do can[#can + 1] = v end
  return can
end)
J.take(function(k) if PLAN[k] then take(k) end end)
vh.on("player_spawned", function()               -- a load, or back from the hospital or the station: then the company's boat still lies there, and nobody else gives it back
  if job then off(); say("the order is off") end
  lending = false
  letBoat()
end)
vh.on("save_loaded", function() F.close(); F.fetch() end)
vh.on_stop(function() lending = false; off(); letBoat(); F.close(); vh.emit("guide_off", {from = ID}) end)
O.watch(function() return job ~= nil end, "order")

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("Harbour jobs")
page:section("Your order")
page:status("Now", function()
  if not job then return whyNot("goods") or "Ready for an order" end
  local tr = vh.translate or tostring            -- too few letters around the names for one line in lang/
  return string.format("%s, %s: %s", tr(job.title), tr(job.i .. " of " .. #job.legs), tr(job.legs[job.i].name))
end)
page:action("Whatever comes", any)
page:action("Goods by boat", function() take("goods") end)
page:help("From jetty to jetty. At night, from rank 3, half as much again: the goods have no papers then, stay away from the coast guard.")
page:action("Bring a boat over", function() take("ferry") end)
page:help("A boat waits at a jetty near you. No boat of your own is needed.")
page:action("Somebody in the water", function() take("rescue") end)
page:help("From rank 2, with your boat on open water: come close, slow down, pull them out and bring them ashore.")
page:action("Fishing trip", function() take("fishing") end)
page:help("Three quiet spots, 300 m from any jetty. The further out, the more you catch.")
page:action("Engine trouble", function() take("repair") end)
page:help("From rank 2, with your boat on open water: come alongside, listen to what the engine says, and choose what it needs.")
page:action("Give the order back", giveUp)
page:section("A boat of the company")
page:action("Put a boat into the water here", boatHere)
page:help("At a marina or a boat ramp. It costs a fifth of your pay. Is SETTINGS > Labs > experimental spawning ON?")
page:section("You")
page:status("Rank", J.rankText)
page:help("2: rescues and repairs. 3: night deliveries. 4: large boats. 5: tours over three jetties.")
page:status("Best catch", function() return best > 0 and best .. " kg" or "nothing yet" end)
F.page(page)
page:section("Settings")
cfg = page:settings({
  {id = "pay", label = "Pay", min = 25, max = 300, step = 25, default = 100, unit = "%"},
  {id = "time", label = "Time they give you", min = 50, max = 200, step = 10, default = 100, unit = "%"},
  {id = "market", label = "Sell the catch yourself", default = true, help = "The catch goes on ice, and each harbour pays its own price. Off: it is paid with the trip, $5 for each kilogram."},
  {id = "guests", label = "Guests on fishing trips (in testing)", default = false, help = "One or two people climb in at the jetty, 30 % more. Whether they get into every boat has not been seen in the game."},
  {id = "register", label = "Your register counts (in testing)", default = true, help = "With a crime in your register the harbour master gives you no order, and it says what helps. Somebody in the water is never refused for it. Needs the part Court or Police Supremacy: without them nothing changes."},
  {id = "storm", label = "No orders in a storm (in testing)", default = true, help = "While a storm is on nobody sends you out, and an order that runs is called off: you are paid for the part that is done, and nothing counts against you. With Storm season it is its storm, else the weather of the game. Your boat is yours: the mod does nothing to it."},
})
K.heard(function(now) if cfg.storm and job and now == "warning" then say("a storm is coming: bring the order home soon") end end)

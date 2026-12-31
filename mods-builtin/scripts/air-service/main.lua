-- Air service: orders for a helicopter or a plane that you fly yourself. Sights, freight between the airfields, urgent goods to a
-- hospital with a landing pad, a search in the country. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing.
--   an order   is a list of legs, one after the other: "pass" a sight, "land" in a circle, "search" an area. step() looks at it twice a second
--   the grade  five stars: calm (tilt, knocks), the touch-down, how near the middle, the time
--   ranks      five (job.lua): medium machines, night flights, big machines, tours over three fields
--   places     fields.txt: airfields, landing pads, sights and hospitals of the map, all real
-- Guests who climb in are not proven in the game, so they have a switch of their own, off. Without them the sights are photographed.
-- Events: the job events of the part Work, "income", "docs" (your logbook), "news", "deed" (somebody found).

local ID = "air-service"
local n = vh.native
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local book = vh.store.get("log", {minutes = 0, flights = 0, done = 0, landings = 0, soft = 0, last = {}})
local OPENS = {"", "Medium machines are yours now: they pay 20 % more.", "Night flights come in: half as much again.", "Big machines are yours now: they pay 40 % more.", "Tours over three airfields come in."}
local K = load(vh.read_file("sky.lua"), "=sky")()(vh)      -- is a storm coming, or on
local O = load(vh.read_file("onejob.lua"), "=onejob")()(vh, ID)      -- one job at a time: "job_on"
local J = load(vh.read_file("job.lua"), "=job")()(vh, S, ID, {label = "Air service", names = {"Student pilot", "Pilot", "Night pilot", "Captain", "Chief pilot"}, opens = OPENS, count = function() return book.done end})
local F = load(vh.read_file("free.lua"), "=free")()(vh, S)      -- is there room for a machine, or does something stand there
local FIELDS = J.places("fields.txt")
local PADS = {}                                  -- the landing pads of hospitals
for _, p in ipairs(FIELDS.heli or {}) do if p.name:find("Hospital") or p.name:find("Medical") then PADS[#PADS + 1] = p end end

-- by the ids of the models; the number is the size, 1 to 3
local HELIS = {maverick = 1, buzzard = 1, seasparrow = 1, swift = 2, supervolito = 2, volatus = 2, polmav = 2, valkyrie = 3, cargobob = 3}
local PLANES = {duster = 1, duster2 = 1, dodo = 1, mallard = 1, mammatus = 1, dzy80 = 1, ["216cstreamer"] = 1, dzy200 = 2, nimbus = 2, shamal = 2, jet = 3, jet2 = 3}
local COMPANY = {heli = {{"maverick", "seasparrow"}, {"swift", "supervolito"}}, plane = {{"mammatus", "dodo"}, {"dzy200", "nimbus"}}}
local SIZE = {"small", "medium", "big"}
local BY = {1, 1.2, 1.4}
local KINDS = {
  {id = "sights", title = "Sightseeing flight"},
  {id = "freight", title = "Freight flight"},
  {id = "express", title = "Urgent flight to a hospital"},
  {id = "search", title = "Search from the air"},
}
local cfg
local job                                        -- {kind, legs, i, title, pay, since, due, calm, car, off, z, down, ...}
local machine                                    -- what the company put there: {car, at}
local guests = {}
local timer

local function say(text) vh.notify("Air service: " .. text) end
local function log(...) vh.log(ID .. ": " .. string.format(...)) end
local function notNow(small)                     -- S.free() says only no: this says why. small: for the middle of a sentence
  local p, why = S.me(), "Not now"
  if p and S.alive(p) and not vh.paused() then
    if vh.has("mission") and vh.mission() == true then why = "Not during a mission"
    elseif (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0 then why = "Not while the police are after you" end
  end
  return small and why:sub(1, 1):lower() .. why:sub(2) or why
end
local function id(car) return string.lower(vh.model_name(vh.model_key(car) or 0) or ""):match("%(([%w_]+)%)%s*$") end
local function craft(car)                        -- -> "heli" or "plane", size; nil for everything else
  local m = car and id(car)
  if not m then return nil end
  if HELIS[m] then return "heli", HELIS[m] end
  if PLANES[m] then return "plane", PLANES[m] end
end
local function flying()                          -- the machine you steer
  local p = S.me()
  local car = p and S.car(p)
  if car and craft(car) and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == p then return car end
end
local function place(list, p, from, to, most)    -- one of the nearest few
  local near = J.near(list, p, from, to)
  if #near == 0 then return nil end
  return near[math.random(math.min(most or 4, #near))][1]
end
local function land(q, kind, what) return {act = "land", name = q.name, x = q.x, y = q.y, z = q.z, radius = kind == "heli" and 30 or 350, what = what} end

-- ---------------------------------------------------------------------------------------------------- the orders
-- Each answers its legs and the metres in all, or nil and why there is none.
local PLAN = {}
function PLAN.sights(p, kind)
  local legs, at, way = {}, p, 0
  local used = {}
  for _ = 1, 3 do
    local list = {}
    for _, q in ipairs(FIELDS.sight or {}) do if not used[q] then list[#list + 1] = q end end
    local q = place(list, at, 900, 5000, 5)
    if not q then return nil, "there are not enough sights near here" end
    used[q] = true
    way, at = way + S.far(at, q), q
    legs[#legs + 1] = {act = "pass", name = q.name, x = q.x, y = q.y, z = q.z, radius = 220}
  end
  local home = J.near(kind == "heli" and FIELDS.heli or FIELDS.plane, at, 0, 40000)[1]
  if not home then return nil, "there is nowhere to land" end
  legs[4] = land(home[1], kind)
  return legs, way + home[2]
end
function PLAN.freight(p, kind)
  local from = J.near(FIELDS.plane, p, 0, 30000)[1]
  local to = from and place(FIELDS.plane, from[1], 2500, 14000, 4)
  if not to then return nil, "there is no airfield near here" end
  local legs, way = {land(from[1], "plane", "load"), land(to, "plane", "unload")}, S.far(from[1], to)
  if J.rank() >= 5 and math.random(100) <= 50 then
    local rest = {}
    for _, q in ipairs(FIELDS.plane) do if q ~= from[1] then rest[#rest + 1] = q end end
    local third = place(rest, to, 2500, 14000, 4)
    if third then legs[3], way = land(third, "plane", "unload"), way + S.far(to, third) end
  end
  return legs, way
end
function PLAN.express(p, kind)
  if kind ~= "heli" then return nil, "a hospital roof needs a helicopter" end
  local others = {}
  for _, q in ipairs(FIELDS.heli or {}) do local own; for _, h in ipairs(PADS) do own = own or h == q end; if not own then others[#others + 1] = q end end
  local from = J.near(others, p, 0, 30000)[1]
  local to = from and J.near(PADS, from[1], 1200, 30000)[1]
  if not to then return nil, "there is no hospital with a landing pad near here" end
  return {land(from[1], "heli", "load"), land(to[1], "heli", "unload")}, to[2]
end
function PLAN.search(p)
  local list = J.near(FIELDS.sight, p, 1500, 9000)
  local c = #list > 0 and list[math.random(math.min(10, #list))][1]
  if not c then return nil, "nobody is missing round here" end
  return {{act = "search", name = c.name, x = c.x, y = c.y, z = c.z, radius = 450}}, S.far(p, c) + 1500
end
-- Where they are: somewhere on a road or a track out there, for that has a known ground. The game knows the roads near you only, so it is
-- decided when you come to the area, and never right under you.
local function hide(l, here)
  if l.spot or S.far(here, l) > 400 then return end
  for _ = 1, 4 do
    local a, d = math.random() * 2 * math.pi, 120 + math.random() * 230
    local s = vh.road_near({x = l.x + math.cos(a) * d, y = l.y + math.sin(a) * d, z = l.z})
    if s and S.far(s, l) < 420 and S.far(s, here) > 150 then l.spot = {x = s.x, y = s.y, z = s.z} return end
  end
  l.looks = (l.looks or 0) + 1
  if l.looks >= 10 then l.spot = {x = l.x, y = l.y, z = l.z} log("no road round %s, they are at the place itself", l.name) end
end

local function closeLeg()
  if job and job.mark then vh.marker_remove(job.mark); job.mark = nil end
end
local function openLeg()
  local l = job.legs[job.i]
  closeLeg()
  job.mark = vh.marker_add({x = l.x, y = l.y, z = l.z}, "objective")
  if job.mark then vh.marker_colour(job.mark, "yellow"); vh.marker_name(job.mark, "Air service: " .. l.name) end
  local d = J.dist(S.far(S.pos(S.me()), l))
  if l.act == "pass" then say(string.format("fly over %s, %s from here", l.name, d))
  elseif l.act == "search" then say(string.format("somebody is missing near %s, %s from here - fly low and slowly", l.name, d))
  elseif l.what == "load" then say(string.format("land at %s and load, %s from here", l.name, d))
  else say(string.format("land at %s, %s from here", l.name, d)) end
end
local function off()                             -- everything of an order goes, whatever happened
  closeLeg()
  vh.task_line("air")
  if timer then vh.cancel(timer); timer = nil end
  local car = #guests > 0 and job and job.car
  local up = car and S.there(car) and (n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false) or 0) > 3.5
  for _, g in ipairs(guests) do S.leave(g, "over", up and "stay" or nil) end      -- nobody climbs out in the air
  guests = {}
  if job and job.person then S.leave(job.person, "over") end
  job = nil
end
local function lost(text, why)                   -- why: "cut short": nobody's fault, nothing is counted; "load": it belongs to the world before, nothing is told
  if not job then return end
  if why ~= "load" then J.over{id = job.kind, title = job.title, good = false, stars = 0, since = job.since, why = why} end
  off()
  if text then say(text) end
end

-- ---------------------------------------------------------------------------------------------------- the grade
local function rating(now)                       -- -> stars, what cost them
  local r, why = 5, {}
  if job.calm < 80 then r = r - 1; why[1] = "a rough flight" end
  if job.calm < 45 then r = r - 1 end
  if job.hard > 0 then r = r - 1; why[#why + 1] = "a hard landing" end
  if job.beside > 0 then r = r - 1; why[#why + 1] = "beside the middle" end
  if now > job.due then r = r - 1; why[#why + 1] = "too late" end
  return math.max(1, r), why
end
local function finish(now)
  local r, why = rating(now)
  local pay = job.pay * (now > job.due and (job.kind == "express" and 0.5 or 0.75) or 1) * (0.7 + 0.06 * r)
  local ok, no, sum = J.book(job.title, pay)
  local before, title = J.rank(), job.title
  book.done, book.flights = book.done + 1, book.flights + 1
  table.insert(book.last, 1, {title = title, stars = r, pay = ok and sum or 0, day = S.day()})
  while #book.last > 8 do table.remove(book.last) end
  vh.store.set("log", book)
  J.over{id = job.kind, title = title, pay = ok and sum or 0, good = true, stars = r, since = job.since}
  if ok then say(string.format("$%d, %d of 5 stars", sum, r) .. (#why > 0 and " - " .. table.concat(why, ", ") or ""))
  else say("not paid yet - " .. tostring(no)) end
  if job.kind == "search" then
    S.deed("rescue", {points = 3})
    S.news("A pilot found somebody who had been missing", {kind = "city"})
  end
  log("%s done: %d stars, calm %d, hard %d, beside %d, %d s", job.kind, r, job.calm, job.hard, job.beside, (now - job.since) // 1000)
  vh.emit("air_done", {kind = job.kind, stars = r})
  local found = job.person
  job.person = nil                               -- they stay a while and wave
  off()
  if found then vh.after(25000, function() S.leave(found, "over") end) end
  J.grown(before)
end
local function stormEnds(now)                    -- a storm breaks while an order runs: the company calls it off and pays the part that is done
  local r = rating(math.min(now, job.due))       -- nobody is late because of the weather
  local share = math.max(0.25, (job.i - 1) / #job.legs)
  local ok, no, sum = J.book(job.title, job.pay * share * (0.7 + 0.06 * r))
  J.over{id = job.kind, title = job.title, pay = ok and sum or 0, good = true, stars = r, since = job.since}
  log("%s called off in a storm at leg %d of %d: %s", job.kind, job.i, #job.legs, ok and "$" .. sum or tostring(no))
  off()
  say(ok and string.format("a storm: the order is called off. $%d for the part that is done. Land where it is safe", sum) or "a storm: the order is called off. Not paid yet - " .. tostring(no))
end
local function nextLeg(now)
  job.i, job.down, job.waits, job.told = job.i + 1, nil, nil, nil
  if job.i > #job.legs then return finish(now) end
  openLeg()
end

-- ---------------------------------------------------------------------------------------------------- twice a second
local function measure(car, here, now, dt)       -- how calm it is, how fast it sinks
  local r = n("ENTITY::GET_ENTITY_ROTATION", car, 2)
  local tilt = r and math.max(math.abs(r.x), math.abs(r.y)) or 0
  local limit = job.craft == "heli" and 32 or 50
  if tilt > limit then job.calm = math.max(0, job.calm - 2) end
  local body = n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)
  if job.body and body < job.body - 0.02 then
    job.calm = math.max(0, job.calm - 25)
    say("that was a knock")
  end
  job.body = body
  local sink = job.z and dt > 0 and (job.z - here.z) / dt or 0
  job.z = here.z
  job.sinks = {job.sinks[2] or 0, job.sinks[3] or 0, sink}
end
local function grounded(car)                     -- on its wheels or skids, or as good as
  if n("ENTITY::GET_ENTITY_SPEED", car) > 1.0 then return false end
  return n("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", car) == true or n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false) < 3.5
end
local function seatGuests(car)                   -- in testing: one or two people climb in, seen by the seat they sit in
  if #guests > 0 or not cfg.guests or job.kind ~= "sights" or job.seated then return end
  job.seated = true
  local at = S.pos(car)
  for i = 1, math.min(2, S.room()) do
    if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, i) then
      local g, why = S.person{model = {"a_f_x_aa_wealthymansion_casual_mixed_mid_00", "a_f_y_aa_genpop_casual_mixed_mid_00"}, at = {x = at.x + 5 + i, y = at.y + 5, z = at.z}, name = "Guest"}
      if g then
        guests[#guests + 1] = g
        g.seat, g.since = i, vh.ticks()
        n("TASK::TASK_ENTER_VEHICLE", g.ped, car, 12000, i, 1.0, 1)
      else log("no guest: %s", tostring(why)) end
    end
  end
  if #guests > 0 then say("your guests are getting in, stay on the ground") end
end
local function guestsReady(car, now)             -- true: all sit, or the ones who do not are gone
  local ready = true
  for i = #guests, 1, -1 do
    local g = guests[i]
    if g.over then table.remove(guests, i)
    elseif not g.aboard then
      if S.car(g.ped) == car then g.aboard = true; log("a guest sits in seat %d after %d s", g.seat, (now - g.since) // 1000)
      elseif now - g.since > 15000 then log("a guest did not get in"); S.leave(g, "no seat"); table.remove(guests, i)
      else ready = false end
    end
  end
  return ready
end
local LEG = {}
function LEG.pass(l, car, here, now, d)
  local h = n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false)
  if d > l.radius then return end
  if h < 15 or h > 320 then
    if not l.told then l.told = true; say(h < 15 and "a little higher over the sight" or "a little lower over the sight") end
    return
  end
  say(cfg.guests and #guests > 0 and "your guests take pictures" or "the picture is taken")
  nextLeg(now)
end
function LEG.search(l, car, here, now)
  hide(l, here)
  if not l.spot then return "Nothing yet" end
  local d = S.far(here, l.spot)
  local h = n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false)
  if job.person and job.person.over then job.person, l.placed = nil, nil end      -- the stage takes people away from 120 m on
  if d < 110 and not l.placed and S.room() > 0 and not S.seen(l.spot) then
    l.placed = true
    vh.after(0, function()
      local j = job
      if not j then return end
      local q = S.person{model = {"a_m_x_aa_genpopfishing_casual_mixed_mid_00"}, at = l.spot, pose = "cheer", name = "Missing"}
      if q then if job == j then j.person = q else S.leave(q, "over") end end
    end)
  end
  local slow = n("ENTITY::GET_ENTITY_SPEED", car) < (job.craft == "heli" and 30 or 65)
  if d < 70 and h < 120 and slow then
    say("there they are - their position is on its way to the rescuers")
    return finish(now)
  end
  local word = d < 70 and "Lower and slower" or d < 180 and "Very close" or d < 350 and "Close" or "Nothing yet"
  if word ~= l.word then l.word = word; if d < 350 then log("search: %s, %.0f m", word, d) end end
  return word
end
function LEG.land(l, car, here, now, d)
  if not grounded(car) then job.down = nil return end
  if not job.down then                           -- just touched down
    job.down = now
    local hard = math.max(table.unpack(job.sinks))
    if not l.touched then
      l.touched = true
      book.landings = book.landings + 1
      if hard > 5 then job.hard = job.hard + 1; say("a hard landing") else book.soft = book.soft + 1 end
      log("landed %.0f m from the middle, sinking %.1f m/s", d, hard)
    end
  end
  if d > l.radius then
    if d < l.radius + 300 and not l.told then l.told = true; say(J.dist(d - l.radius) .. " beside the circle, that does not count") end
    return
  end
  if now - job.down < (l.what and 4000 or 1500) then return l.what == "load" and "Loading" or l.what == "unload" and "Unloading" or nil end
  if d > l.radius * 0.6 then job.beside = job.beside + 1 end
  if l.what == "load" then say("loaded") end
  nextLeg(now)
end
local function step()
  local now, p = vh.ticks(), S.me()
  if not job then return end
  if not p then return lost(nil, "load") end      -- a save is being loaded
  if not S.alive(p) then return lost("you are down, the order is off", "cut short") end
  if vh.has("mission") and vh.mission() == true then return lost("the order is off, you have something else to do", "cut short") end
  if cfg.storm and K.storm() == "on" then return stormEnds(now) end
  local car = flying()
  if not S.there(job.car) then return lost("the machine is gone, and the order with it", "cut short") end      -- the game took it away: not your fault
  if n("ENTITY::IS_ENTITY_DEAD", job.car) then return lost("the machine is wrecked, and the order with it") end
  if car ~= job.car then
    job.out = job.out or now
    if now - job.out > 60000 then return lost("you left the machine, the order went to somebody else") end
    vh.task_line("air", {left = "Back to the machine", right = string.format("%d s", 60 - (now - job.out) // 1000), warn = true})
    return
  end
  job.out = nil
  local here = S.pos(car)
  local dt = (now - job.at) / 1000
  job.at = now
  measure(car, here, now, dt)
  local clock = S.minute()
  if n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false) > 3.5 then book.minutes = book.minutes + math.max(0, math.min(5, clock - job.clock)) end
  job.clock = clock
  if job.kind == "sights" and job.i == 1 then
    if grounded(car) then seatGuests(car) end
    if not guestsReady(car, now) then return vh.task_line("air", {left = "Your guests are getting in", warn = not grounded(car)}) end
  end
  local l = job.legs[job.i]
  local d = S.far(here, l)
  local word = LEG[l.act](l, car, here, now, d)
  if not job then return end
  l = job.legs[job.i]
  d = S.far(here, l)
  local left = (job.due - now) // 1000
  vh.task_line("air", {left = word or l.name, mid = left > 0 and string.format("%d:%02d", left // 60, left % 60) or "too late", right = J.dist(d), warn = left < 30,
                       progress = (job.i - 1) / #job.legs})
end

-- ---------------------------------------------------------------------------------------------------- taking one
local function kindOf(k) for _, v in ipairs(KINDS) do if v.id == k then return v end end end
-- Your register (the parts Court and Police Supremacy, "may_ask"): with a crime in it the company gives you no order. A flight to a hospital and a search are not asked about: somebody waits.
-- Nobody answers, or the switch is off: everything is allowed.
J.asks{order = {what = "Flying for the air service", need = {grade = 2}}}
local function barred()                          -- the reason and what helps, or nil
  if cfg and cfg.register == false then return nil end
  local ok, why, help = J.let("order")
  if not ok then return why .. (help and ". " .. help or "") end
end
local function whyNot(k)                         -- why this order cannot begin now
  if not vh.has("road_near") then return "This needs a newer menu" end
  if job then return "You have an order already" end
  if O.why() then return O.why(true) end
  if not S.free() then return notNow() end
  if cfg.storm and K.storm() == "on" then return "No take-off in a storm. The orders wait until it is over" end
  local may, why = J.may("pilot")
  if not may then return why end
  local past = k ~= "express" and k ~= "search" and barred()
  if past then return past end
  local car = flying()
  if not car then return "Get into a helicopter or a plane first" end
  local kind, size = craft(car)
  if size == 2 and J.rank() < 2 then return "A medium machine needs rank 2" end
  if size == 3 and J.rank() < 4 then return "A big machine needs rank 4" end
  if J.night() and J.rank() < 3 then return "Flights at night need rank 3" end
  if k == "express" and kind ~= "heli" then return "This needs a helicopter" end
  return nil
end
local function payFor(k, way, size)
  local by = (1 + 0.2 * (J.rank() - 1)) * BY[size] * (J.night() and 1.5 or 1) * (k == "express" and 1.25 or 1) * cfg.pay / 100
  return math.max(20, math.min(5000, math.floor((130 + way * 0.018) * by)))
end
local function take(k)
  local why = whyNot(k)
  if why then return say(why) end
  local car, p = flying(), S.pos(S.me())
  local kind, size = craft(car)
  local legs, way = PLAN[k](p, kind)
  if not legs then return say(way) end
  local now = vh.ticks()
  local time = (100 + way / (kind == "heli" and 32 or 42) + 45 * #legs) * cfg.time / 100
  if k == "express" then time = time * 0.8 end
  if legs[1].what == "load" then time = time + S.far(p, legs[1]) / 32 end
  if k == "search" then time = time + 150 end
  local rent = machine and machine.car == car
  job = {kind = k, title = kindOf(k).title, legs = legs, i = 1, car = car, craft = kind, size = size, since = now, at = now, due = now + math.floor(time * 1000), calm = 100, hard = 0, beside = 0,
         sinks = {}, clock = S.minute(), pay = math.floor(payFor(k, way, size) * (rent and 0.8 or 1) * (k == "sights" and cfg.guests and 1.3 or 1))}
  timer = vh.every(500, step)
  O.look()                                       -- the others hear of the order at once
  say(string.format("%s, $%d", job.title, job.pay))
  openLeg()
  log("%s: %d legs, %.0f m, $%d, %d s, %s size %d%s", k, #legs, way, job.pay, math.floor(time), kind, size, rent and ", a company machine" or "")
  return true
end
local function any()
  local list = {}
  for _, k in ipairs(KINDS) do if not whyNot(k.id) then list[#list + 1] = k.id end end
  if #list == 0 then return say(whyNot("freight")) end
  take(list[math.random(#list)])
end
local function giveUp() if job then lost("order given back") else say("you have no order") end end

-- A machine of the company: only where one could stand, and only because you asked for it.
local function letMachine()
  local m = machine
  machine = nil
  if m and S.there(m.car) then vh.release(m.car) end
end
local WIDE = {heli = {9, 12}, plane = {12, 17}}  -- metres that have to be free around a small and a medium machine
local SIDES = {{0, "in front of you"}, {-math.pi / 2, "to your right"}, {math.pi / 2, "to your left"}, {math.pi, "behind you"}}
local function roomFor(here, h, metres)          -- the nearest free place around you -> place, where that is; or nil and why
  local why
  for _, d in ipairs({14, 20, 27, 35}) do
    for _, side in ipairs(SIDES) do
      local a = h + side[1]
      local p = {x = here.x - math.sin(a) * d, y = here.y + math.cos(a) * d, z = here.z}
      local ok, what = F.wide(p, metres)
      if ok then return p, side[2] end
      why = why or what
    end
  end
  return nil, why
end
local function standHere(kind)
  local p = S.me()
  if not p or S.car(p) then return say("get out first") end
  if not S.free() then return say(notNow(true)) end
  local may, why = J.may("pilot")
  if not may then return say(why) end
  local here = S.pos(p)
  local near = J.near(kind == "heli" and FIELDS.heli or FIELDS.plane, here, 0, kind == "heli" and 150 or 700)[1]
  if kind == "heli" and not near then near = J.near(FIELDS.plane, here, 0, 700)[1] end
  if not near then return say(kind == "heli" and "go to a landing pad or an airfield first" or "go to an airfield first") end
  if machine and S.there(machine.car) then return say("a machine of the company is here already") end
  local list = {}
  for i = J.rank() >= 2 and 2 or 1, 1, -1 do for _, m in ipairs(COMPANY[kind][i]) do list[#list + 1] = {m, i} end end
  vh.after(0, function()
    local h = n("ENTITY::GET_ENTITY_HEADING", p)
    local full
    for _, v in ipairs(list) do
      local m = v[1]
      local key = vh.find_model(m)
      local at, where = nil, nil
      if key then at, where = roomFor(here, h, WIDE[kind][v[2]]) end
      if key and not at then full = where; log("no room for a %s: %s", m, tostring(where)) end
      local car = at and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.8}, h + math.pi / 2)
      if car then
        machine = {car = car, at = here}
        n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
        log("company machine %s at %s", m, near[1].name)
        return say("a machine of the company stands " .. where .. " - it costs a fifth of your pay")
      end
    end
    if full then return say("no room here for a machine. Go to a free part of the field, away from cars and other machines") end
    say("no machine could be placed. Is SETTINGS > Labs > experimental spawning ON?")
  end)
end

vh.every(10000, function()                       -- left behind: the game may have it
  local p = machine and S.me()
  if p and S.car(p) ~= machine.car and (not S.there(machine.car) or S.far(S.pos(machine.car), S.pos(p)) > 300) then letMachine() end
end)

-- ---------------------------------------------------------------------------------------------------- other mods
J.offers(function()                              -- three of the four: first the ones you can fly right now
  local can, cannot = {}, {}
  for _, k in ipairs(KINDS) do
    local why = whyNot(k.id)
    table.insert(why and cannot or can, {id = k.id, title = k.title, pay = payFor(k.id, 6000, 1), minutes = 5, need = "A pilot licence and a machine to fly", ok = why == nil, why = why})
  end
  for _, v in ipairs(cannot) do can[#can + 1] = v end
  return can
end)
J.take(function(k) if PLAN[k] then take(k) end end)
local function hours() return string.format("%.1f h", book.minutes / 60) end
vh.on("docs_ask", function()
  if book.flights == 0 then return vh.emit("docs", {from = ID, list = {}}) end
  local items = {{text = "In the air", right = hours()}, {text = "Orders flown", right = tostring(book.done)}, {text = "Landings, soft ones", right = book.landings .. ", " .. book.soft}, {text = "Rank", right = J.name()},
                 {kind = "section", text = "The last flights"}}
  for _, f in ipairs(book.last) do items[#items + 1] = {text = f.title, right = "$" .. f.pay, sub = f.stars .. " of 5 stars"} end
  vh.emit("docs", {from = ID, list = {{id = "log", group = "Work", name = "Flight log", sub = hours() .. " in the air", tone = "quiet", items = items}}})
end)
vh.on("player_spawned", function() if job then off(); say("the order is off") end; letMachine() end)
vh.on_stop(function() off(); letMachine() end)
O.watch(function() return job ~= nil end, "order")

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("Air service")
page:section("Your order")
page:status("Now", function()
  if not job then return whyNot("freight") or "Ready for an order" end
  local tr = vh.translate or tostring            -- too few letters around the names for one line in lang/
  return string.format("%s, %s: %s", tr(job.title), tr(job.i .. " of " .. #job.legs), tr(job.legs[job.i].name))
end)
page:status("Calm", function() return job and job.calm .. " %" or "no flight" end)
page:help("Steep turns and knocks cost calm. Below 80 % a star is gone, below 45 % two.")
page:action("Whatever comes", any)
for _, k in ipairs(KINDS) do page:action(k.title, function() take(k.id) end) end
page:action("Give the order back", giveUp)
page:section("A machine of the company")
page:action("Put a helicopter here", function() standHere("heli") end)
page:help("At a landing pad or an airfield, where nothing stands around you: it sees cars and machines, but no walls. It costs a fifth of your pay. Is SETTINGS > Labs > experimental spawning ON?")
page:action("Put a plane here", function() standHere("plane") end)
page:section("You")
page:status("Rank", J.rankText)
page:help("2: medium machines. 3: night flights. 4: big machines. 5: tours over three airfields.")
page:status("Flight log", function() return string.format("%s in the air, %d landings, %d soft", hours(), book.landings, book.soft) end)
page:section("Settings")
cfg = page:settings({
  {id = "pay", label = "Pay", min = 25, max = 300, step = 25, default = 100, unit = "%"},
  {id = "time", label = "Time they give you", min = 50, max = 200, step = 10, default = 100, unit = "%"},
  {id = "guests", label = "Guests on board (in testing)", default = false, help = "One or two people climb in before a sightseeing flight, 30 % more. Whether they get into every machine has not been seen in the game."},
  {id = "register", label = "Your register counts (in testing)", default = true, help = "With a crime in your register the company gives you no sightseeing and no freight flight, and it says what helps. A flight to a hospital and a search are never refused for it. Needs the part Court or Police Supremacy: without them nothing changes."},
  {id = "storm", label = "No orders in a storm (in testing)", default = true, help = "While a storm is on nobody sends you up, and an order that runs is called off: you are paid for the part that is done, and nothing counts against you. With Storm season it is its storm, else the weather of the game. Your machine is yours: the mod does nothing to it."},
})
K.heard(function(now) if cfg.storm and job and now == "warning" then say("a storm is coming: bring the order home soon") end end)

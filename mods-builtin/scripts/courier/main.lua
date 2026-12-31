-- Courier jobs: take a parcel to your map waypoint, or let the office choose the address - or a whole tour of up to six
-- addresses, each one paying a little more than the last. Four kinds: standard, express (little time), fragile (crashes
-- cost you) and hot goods (double pay, but the police may have heard of it). Punctual runs in a row raise the pay. Near
-- the drop the recipient steps out: walk up to them to hand it over. Goods come from real shops (shops.txt): food gets cold,
-- medicine has little time, electronics take no knocks, big things want a van or a lorry. Recipients have their ways and give
-- stars. The box itself (own switch) is in parcel.lua. Ranks and the firm of your own are in job.lua. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you
-- switch it on in MODS > Library. The recipient is spawned, so SETTINGS > Labs > experimental spawning must be ON.
-- The pay goes into your wallet through the game's own pay-in (the save keeps it; the wallet holds up to $20,000).

-- Not seen in the game yet: the car that comes after hot goods, how its driver gets out and walks up to you, and the box postures.
-- TASK_VEHICLE_CHASE stops some 40 m short of somebody on foot and never comes nearer. So it is only given while you drive; else they drive to the
-- road beside you, and once they are near they get out (as in pursuit.lua of Bounty and Cases).
local ID = "courier"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local KINDS = {
  {name = "Standard", pay = 1.0, time = 1.0},
  {name = "Express", pay = 1.6, time = 0.6},
  {name = "Fragile", pay = 1.4, time = 1.2, fragile = true},
  {name = "Hot goods", pay = 2.0, time = 1.0, hot = true},
}
local MODELS = {
  "a_f_y_aa_nightlife_casual_mixed_mid_00", "a_m_y_aa_tourist_casual_mixed_mid_00",
  "a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_localnightlife_casual_mixed_mid_00",
}
-- goals.txt: named places, {name, x, y, z} each. The file is in the folders of Courier jobs and Taxi fares, the same one.
local PLACES = {}
for line in ((vh.has("read_file") and vh.read_file("goals.txt")) or ""):gmatch("[^\r\n]+") do
  local name, x, y, z = line:match("^([^#|][^|]*)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%-?[%d%.]+)%s*$")
  x, y, z = tonumber(x), tonumber(y), tonumber(z)
  if x and y and z then PLACES[#PLACES + 1] = {name, x, y, z} end
end
-- What comes from which shop. time and pay: times those of the kind; knocks: every bump counts; cools: worth less after a while
local GOODS = {
  food = {label = "Food", text = "it gets cold", time = 1.0, pay = 1.1, cools = true},
  shop = {label = "Shop goods", text = "nothing special", time = 1.0, pay = 1.0},
  electronics = {label = "Electronics", text = "no knocks", time = 1.1, pay = 1.3, knocks = true},
  pharmacy = {label = "Medicine", text = "somebody waits for it", time = 0.75, pay = 1.4},
}
local ORDER = {"food", "shop", "electronics", "pharmacy"}
-- by the names of the models as the lists of the menu write them; the right one pays 40 % more
local SIZES = {
  {label = "Small", want = "a motorcycle", rank = 1, models = {"alvinov1", "aphid", "avarus", "carbonrs", "cliffhanger", "cruiser", "double", "enduro", "erode", "esskey", "fcr", "lectro", "manchez", "nightblade2", "nimbe", "ragno",
    "sanchez", "sfb1000", "sovereign107", "zombieb", "eboost", "bmx"}},
  {label = "Large", want = "a van", rank = 2, models = {"youga2", "yougaxl", "journey", "moocher", "trotter", "burrito", "boxville", "rumpo", "shifter", "shuttle", "minivan", "speedo", "spritz", "taco", "vivanite", "voyager"}},
  {label = "A pallet", want = "a lorry", rank = 3, needs = true, models = {"benson", "mule", "packer", "hauler", "phantom3", "biff", "tiptruck", "rubble", "guardiantx2"}},
}
local STYLE, CALM = 1074528293, 786603            -- how somebody drives: after you, past the others; by the rules. The only place in this mod for these numbers
local cfg
local job                  -- {x, y, z, pay, due, mark, recipient, kind, state, car, health, tipAt, name}
local tour                 -- {left, at, sum}: a tour of several addresses
local done = vh.store.get("done", 0)
local earned = vh.store.get("earned", 0)
local streak = vh.store.get("streak", 0)       -- delivered in a row
local bestTour = vh.store.get("best_tour", 0)
local nextTick = 0
local stars, rated = vh.store.get("stars", 0), vh.store.get("rated", 0)      -- the sum of all ratings, and how many
local O = load(vh.read_file("onejob.lua"), "=onejob")()(vh, ID)      -- one job at a time: "job_on"
local J = load(vh.read_file("job.lua"), "=job")()(vh, S, ID, {
  label = "Courier", names = {"Runner", "Courier", "Carrier", "Freight agent", "Head of the firm"},
  opens = {"", "Large goods come in: a van pays more.", "Pallets come in: they need a van or a lorry.", "You may open a firm of your own.", "A second driver may work for you."},
  count = function() return done end})
local SHOPS = J.places("shops.txt")
local parcel                                     -- parcel.lua: the box one can see
local chaser                                     -- who is after hot goods: {q, car, since, far, near, asked}
local lastCar
local regulars = vh.store.get("regulars", {})    -- customers of your firm: {name, x, y, z, hour, last = day}

local function n(name, ...) return vh.native(name, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function myCar() local p = myPed(); return p and n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end

-- The named places stand on a map, often in the middle of a building: the goal is the road beside them, when there is one within
-- 80 m. beside: so many metres from its middle, for somebody on foot. Far away the game may not know the road yet, so it is asked
-- once more when you come near. -> the point, true when it is one at a road
local function roadside(p, beside)
  local s, heading = vh.road_near(p)
  if not s or flat(p, s) > 80 then return p, false end
  local h = math.rad(heading or 0)
  return {x = s.x + math.cos(h) * beside, y = s.y + math.sin(h) * beside, z = s.z}, true
end

local function people(count) vh.emit("stage_people", {from = ID .. "-chase", n = count}) end
local function endChase(why)
  local c = chaser
  if not c then return end
  chaser = nil
  people(0)
  if c.ask then vh.note_close(c.ask) end
  if c.mark then vh.marker_remove(c.mark) end
  if S.alive(c.q.ped) and S.there(c.car) and S.car(c.q.ped) == c.car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", c.q.ped, c.car, 20.0, CALM, false) end
  S.leave(c.q, why, S.alive(c.q.ped) and not S.car(c.q.ped) and "walk" or "stay")
  if S.there(c.car) then vh.release(c.car) end
end
local function clear()
  endChase("over")
  if not job then return end
  parcel.clear(job)
  if job.ask then vh.note_close(job.ask) end
  if job.mark then vh.marker_remove(job.mark) end
  if job.recipient and n("ENTITY::DOES_ENTITY_EXIST", job.recipient) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", job.recipient, false)
    n("TASK::TASK_WANDER_STANDARD", job.recipient, 10.0, 0)
    vh.release(job.recipient)  -- they walk off and are gone once you are away
  end
  job = nil
end
local function endTour()
  if not tour then return "" end
  local sum = tour.sum
  if sum > bestTour then bestTour = sum; vh.store.set("best_tour", sum) end
  tour = nil
  return sum > 0 and string.format(" - the tour brought $%d", sum) or ""
end
local function lost(text, left, why)  -- the run is over without a delivery; left: you gave it back yourself; why: "arrested", or "cut short": nobody's fault, and your row stays
  if job then J.over{id = job.regular and "regular" or "parcel", title = job.kind.name, good = false, stars = (left or why == "cut short") and 0 or 1, since = job.since, why = why} end
  clear()
  if why ~= "cut short" then
    streak = 0
    vh.store.set("streak", 0)
  end
  vh.notify(text .. endTour())
end

-- What happens on the way: the police, a search, a licence that is gone, a storm.
local way = load(vh.read_file("way.lua"), "=way")()(vh, S, {ID = ID, J = J, cfg = function() return cfg end, job = function() return job end, touring = function() return tour ~= nil end, lost = lost,
  drop = function() lost("Courier: the run is over", nil, "cut short") end})

-- Units as the menu shows them.
local function distText(d)
  if vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function bonus() return 1 + 0.05 * math.min(10, streak) + (tour and 0.1 * (tour.at - 1) or 0) end

local function marker()
  if job.mark then vh.marker_remove(job.mark) end
  job.mark = vh.marker_add({x = job.x, y = job.y, z = job.z}, "objective")
  if job.mark then vh.marker_colour(job.mark, "yellow"); vh.marker_name(job.mark, "Parcel: " .. job.kind.name) end
end

-- ------------------------------------------------------------------ fetching it, and what drives it
local function modelIn(list)
  local car = lastCar and S.there(lastCar) and lastCar
  local name = car and string.lower(vh.model_name(vh.model_key(car) or 0) or "") or ""
  local part = name:match("%((.-)%)$") or name
  for _, m in ipairs(list) do if part:find(m, 1, true) then return true end end
  return false
end
local function rightVehicle(size) return modelIn(size.models) or size.needs and modelIn(SIZES[2].models) and "van" end
local function fetchFirst(p)                     -- a shop near you, what it sells and how big it is; nil when there is none
  local kind = cfg.goods > 1 and ORDER[cfg.goods - 1] or nil
  local near = {}
  for _, k in ipairs(ORDER) do
    if not kind or k == kind then for _, hit in ipairs(J.near(SHOPS[k], p, 120, 1500)) do near[#near + 1] = {k, hit[1], hit[2]} end end
  end
  if #near == 0 then return nil end
  table.sort(near, function(a, b) return a[3] < b[3] end)
  local x = near[math.random(math.min(12, #near))]
  local size = math.min(cfg.size > 1 and cfg.size - 1 or math.random(3), J.rank())
  if x[1] == "food" or x[1] == "pharmacy" then size = 1 end
  return x[1], x[2], x[3], SIZES[size]
end
local function markFetch()
  if job.mark then vh.marker_remove(job.mark) end
  job.mark = vh.marker_add({x = job.from.x, y = job.from.y, z = job.from.z}, "objective")
  if job.mark then vh.marker_colour(job.mark, "green"); vh.marker_name(job.mark, "Fetch: " .. job.from.name) end
end
local function pose(name)                        -- you pick the box up or put it down (in testing)
  if not cfg.boxes or parcel.on(job) then return end
  local me = myPed()
  if not n("PED::IS_PED_ON_FOOT", me) then return end
  S.pose(me, name, function(what, ok) vh.log("courier: " .. name .. ": " .. tostring(what) .. " " .. (ok and "runs" or "did not start")) end)
  vh.after(3500, function() S.still(myPed()) end)
end
local function loaded()
  local g, size = job.goods, job.size
  local right = rightVehicle(size)
  if size.needs and not right then
    if not job.toldSize then job.toldSize = true; vh.notify("Courier: the pallet does not fit - come with a van or a lorry") end
    return false
  end
  pose("box_up")
  job.from, job.rightCar = nil, right == true
  job.freshTill = g.cools and vh.ticks() + 150000 or nil
  if job.rightCar then job.pay = math.min(5000, math.floor(job.pay * 1.4)) end
  marker()
  vh.notify("Courier: loaded - now to " .. job.name .. (job.rightCar and ". The right vehicle: 40 % more" or ""))
  return true
end
parcel = load(vh.read_file("parcel.lua"), "=parcel")()(vh, S, {job = function() return job end, cfg = function() return cfg end, car = function() return lastCar end, loaded = loaded,
  log = function(text) vh.log("courier: " .. text) end})
local function fetching(me, p, now)
  local f = job.from
  if job.spotFrom and flat(p, f) < 300 then
    local q, road = roadside(job.spotFrom, 5)
    job.spotFrom = nil
    if road and flat(q, f) > 10 then f.x, f.y, f.z = q.x, q.y, q.z; markFetch() end
  end
  if job.box and parcel.tick(me, p) then return end      -- the box is lifted by hand
  if not job.from then return end
  local car = myCar()
  local there = flat(p, f) < (car and 15 or 8) and (not car or n("ENTITY::GET_ENTITY_SPEED", car) < 1.0)
  if not there then job.loading = nil; return end
  job.loading = job.loading or now
  if now - job.loading >= 2000 then loaded() end
end
local function clock(now)                        -- the line at the top; it stands for a second, so twice a second is enough
  if not job or not cfg.show or job.held then return end
  local left = math.max(0, (job.due - now) // 1000)
  vh.task_line("parcel", {left = job.from and "Fetch: " .. job.from.name or tour and string.format("Parcel %d of %d", tour.at, tour.at + tour.left) or "Parcel", mid = string.format("%d:%02d", left // 60, left % 60),
    right = "$" .. job.pay .. ((job.kind.fragile or job.goods and (job.goods.knocks or job.goods.cools)) and ("   " .. job.state .. " %") or ""), warn = left < 20})
end
-- Recipients have their ways. "here" is the plain one.
local WAYS = {"look", "neighbour", "wrong"}
local function start(w, name)
  local k = KINDS[cfg.kind]
  local d = flat(posOf(myPed()), w)
  local pay = math.min(5000, math.floor(math.min(2000, 100 + d / 10) * k.pay * bonus() * cfg.pay / 100 * way.pay()))
  local seconds = math.floor((60 + d / 10) * k.time * way.time() * cfg.time / 100)
  job = {x = w.x, y = w.y, z = w.z, pay = pay, due = vh.ticks() + seconds * 1000, kind = k, state = 100, name = name, since = vh.ticks(), way = "here", faults = 0, storm = way.storm() == "on" or nil}
  way.hot(job)
  O.look()                                       -- the others hear of the parcel at once
  pay = job.pay
  if cfg.ways and math.random(100) <= 45 then job.way = WAYS[math.random(#WAYS)] end
  marker()
  if cfg.collect and not k.hot and (not tour or tour.at == 1) then
    local kind, shop, far, size = fetchFirst(posOf(myPed()))
    if kind then
      local g = GOODS[kind]
      job.goods, job.size = g, size
      job.pay = math.min(5000, math.floor((job.pay + far / 10) * g.pay * (1 + 0.25 * (size.rank - 1))))
      seconds = math.floor(seconds * g.time + (45 + far / 9) * cfg.time / 100)
      job.due = vh.ticks() + seconds * 1000
      pay = job.pay
      job.spotFrom = {x = shop.x, y = shop.y, z = shop.z}
      local at = roadside(job.spotFrom, 5)
      job.from = {x = at.x, y = at.y, z = at.z, name = shop.name}
      markFetch()
      vh.after(1500, function()
        if job and job.from and job.goods == g then
          vh.notify(string.format("Courier: fetch it at %s, %s from here - %s: %s", job.from.name, distText(far), g.label, g.text))
          if size.rank > 1 then vh.notify(string.format("Courier: %s, best with %s", size.label, size.want)) end
        end
      end)
    end
  end
  parcel.begin(job)
  if k.hot and cfg.chase > 0 and math.random(100) <= cfg.chase then job.chaseAt = vh.ticks() + math.random(30, 70) * 1000 end
  if k.hot and math.random(100) <= cfg.tips then job.tipAt = vh.ticks() + math.random(15, 60) * 1000 end
  vh.notify(string.format("Courier: %s%s parcel for %s, %s away - $%d within %d:%02d", tour and string.format("stop %d of %d, ", tour.at, tour.at + tour.left) or "",
    k.name:lower(), name, distText(d), pay, seconds // 60, seconds % 60))
  clock(vh.ticks())
end
local function inMission() return vh.has("mission") and vh.mission() == true end
-- Your register (the parts Court and Police Supremacy, "may_ask"): with a crime in it no shop gives you its goods. Hot goods are another matter: the backroom asks nobody.
-- Nobody answers, or the switch is off: everything is allowed.
J.asks{parcel = {what = "Carrying parcels", need = {grade = 2}}}
local function barred()                          -- the reason and what helps, or nil
  if cfg and cfg.register == false then return nil end
  local ok, why, help = J.let("parcel")
  if not ok then return why .. (help and ". " .. help or "") end
end
local function busy() if job or tour then vh.notify("Courier: you already have a parcel - deliver it or give it back") return true end
  if inMission() then vh.notify("Courier: not during a mission") return true end
  local other = O.why()
  if other then vh.notify("Courier: " .. other) return true end
  local may, why = way.may()
  if not may then vh.notify("Courier: " .. why .. ". By bicycle or on foot you may") return true end
  local past = not KINDS[cfg.kind].hot and barred()
  if past then vh.notify("Courier: " .. past .. ". Hot goods ask no questions") return true end
end
local function toWaypoint()
  if busy() then return end
  local w = n("MAP::_GET_WAYPOINT_COORDS")
  if not w or (w.x == 0 and w.y == 0) then return vh.notify("Courier: set a waypoint on the map first") end
  if flat(posOf(myPed()), w) < 200 then return vh.notify("Courier: the waypoint is too close (at least " .. distText(200) .. ")") end
  start(w, "your waypoint")
end
local last
local function office()       -- one of the named places in reach, or a street corner
  local p, near, all = posOf(myPed()), {}, {}
  for _, x in ipairs(PLACES) do
    local d = flat(p, {x = x[2], y = x[3]})
    if x ~= last and d > 400 then
      all[#all + 1] = x
      if d < cfg.far * 1000 then near[#near + 1] = x end
    end
  end
  local x = #near > 0 and near[math.random(#near)]
  if not x or (tour and math.random() < 0.5) then
    for _ = 1, 6 do                              -- the game knows roads about 400 m around you
      local a, d = math.random() * 2 * math.pi, 260 + math.random() * 140
      local s = vh.road_near({x = p.x + math.cos(a) * d, y = p.y + math.sin(a) * d, z = p.z})
      if s and flat(p, s) > 200 then return start(roadside(s, 5), "someone in the street") end
    end
  end
  if not x then                                  -- further than you want it, but no further than it has to be
    table.sort(all, function(b, c) return flat(p, {x = b[2], y = b[3]}) < flat(p, {x = c[2], y = c[3]}) end)
    x = all[1]
  end
  if not x then return vh.notify("Courier: no address in reach, try it somewhere else" .. endTour()) end
  last = x
  local spot = {x = x[2], y = x[3], z = x[4]}
  start(roadside(spot, 5), x[1])
  job.spot = spot                -- where the map has it: asked once more when you are near
end
local function anywhere() if not busy() then office() end end
local function startTour()
  if busy() then return end
  tour = {left = cfg.stops - 1, at = 1, sum = 0}
  office()
end
local function nextStop()                        -- the next address of a tour; while a mission runs it waits
  if not tour or job then return end
  if inMission() then return vh.after(2500, nextStop) end
  office()
end

-- Fragile: what the vehicle loses, the parcel loses twice over (10 of 1,000 points of body = 2 %).
local function watchParcel()
  local car = myCar()
  if not car then job.car = nil; return end
  local health = n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car) or 1.0
  if health <= 1.5 then health = health * 1000 end           -- the game reports 0 to 1: counted in thousandths here
  if job.car == car and job.health and health < job.health - 3 then
    job.state = math.max(0, job.state - math.floor((job.health - health) / 5 + 0.5))
    vh.notify("Courier: careful - the parcel is at " .. job.state .. " %")
  end
  job.car, job.health = car, health
end
-- Stars: a delivery starts with five. Late in the time, knocks, no patience at the door and the law at the wheel cost some.
local function rating(now)
  local r = 5 - math.min(2, job.faults)
  if job.state < 80 then r = r - 1 end
  if job.state < 50 then r = r - 1 end
  if job.due - now < 20000 then r = r - 1 end
  if job.rude then r = r - 1 end
  return math.max(1, r)
end
local function deliver()
  local sum = math.max(1, math.floor(job.pay * job.state / 100))
  local before, r, tip = J.rank(), nil, 0
  parcel.give(job)
  if cfg.ways then
    r = rating(vh.ticks())
    if r == 5 then tip = math.floor(sum * math.random(0, 3) / 10) end
  end
  local regular = job.regular
  local ok, why
  ok, why, sum = J.book(regular and "a regular customer" or "a parcel", sum + tip)
  done, streak = done + 1, streak + 1
  if r then
    stars, rated = stars + r, rated + 1
    vh.store.set("stars", stars); vh.store.set("rated", rated)
  end
  vh.store.set("done", done)
  vh.store.set("streak", streak)
  if ok then
    earned = earned + sum
    vh.store.set("earned", earned)
    if tour then tour.sum = tour.sum + sum end
  end
  local text = ok and ("Courier: delivered - $" .. sum .. " paid" .. (job.state < 100 and " (parcel at " .. job.state .. " %)" or ""))
    or ("Courier: delivered, but not paid yet - " .. tostring(why))
  J.over{id = regular and "regular" or "parcel", title = job.kind.name, pay = ok and sum or 0, good = true, stars = r or 5, since = job.since}
  if regular then regular.last = S.day(); vh.store.set("regulars", regulars) end
  pose("box_down")
  clear()
  vh.emit("courier_delivered", {})
  if r then vh.notify(string.format("Courier: %d of 5 stars", r) .. (tip > 0 and " and a $" .. tip .. " tip" or "")) end
  J.grown(before)
  if tour and tour.left > 0 then
    tour.left, tour.at = tour.left - 1, tour.at + 1
    vh.notify(text)
    return vh.after(2500, function() nextStop() end)
  end
  vh.notify(text .. endTour())
end

-- What happens at the door. -> true when the parcel changes hands now
local function atTheDoor(p)
  if job.way == "here" or job.settled then return true end
  if job.way == "look" then
    if not job.asked then
      job.asked = true
      local j = job
      j.ask = vh.talk{ped = j.recipient or nil, name = "Customer", text = "Wait. I want to look at it first.", seconds = 15, options = {{id = "yes", text = "Of course, take your time"}, {id = "no", text = "I have no time for this"}},
        on_answer = function(id)
          if job ~= j then return end
          j.ask, j.settled = nil, true
          if id == "yes" then
            if j.state < 90 then j.state = math.max(20, j.state - 10); vh.notify("Courier: \"There is a dent in it. I pay a little less.\"") else vh.notify("Courier: \"All in order. Thank you!\"") end
          else j.rude = true end
        end}
      if not j.ask then return true end
    end
    return false
  end
  -- not there, or the wrong house: the parcel goes on to somebody else
  local far = job.way == "neighbour" and 20 or 160
  local a = math.random() * 2 * math.pi
  local to, road = {x = job.x + math.cos(a) * far, y = job.y + math.sin(a) * far, z = job.z}, false
  if far > 100 then to, road = roadside(to, 5); if not road then job.settled = true; return true end end
  local who = job.recipient
  if who and n("ENTITY::DOES_ENTITY_EXIST", who) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who, false)
    n("TASK::TASK_WANDER_STANDARD", who, 10.0, 0)
    vh.release(who)
  end
  if job.way == "wrong" then job.pay = math.min(5000, math.floor(job.pay * 1.15)); job.due = job.due + 45000 else job.due = job.due + 15000 end
  vh.notify(job.way == "wrong" and "Courier: \"That is not for me. The right house is further on.\" - 15 % more for the way" or "Courier: \"They are not at home. The neighbour takes it.\"")
  job.x, job.y, job.z, job.recipient, job.spot, job.settled = to.x, to.y, to.z, nil, nil, true
  job.rung = nil
  marker()
  return false
end

-- Somebody wants your hot goods: one car, once a run, and only when nobody came unasked for a while (S.mayCall).
local CHASERS = {"a_m_x_aa_criminalcity_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00"}
-- Not S.person: the stage takes its people away from 120 m on, and this one begins further off and may fall back further.
local function thief(at)
  local key = S.model(CHASERS)
  local ped = key and vh.spawn_ped(key, {x = at.x + 3, y = at.y, z = at.z + 0.3}, 0)
  if not ped then return nil end
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", ped, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
  n("PED::SET_PED_KEEP_TASK", ped, true)
  people(1)
  return {ped = ped, name = "Thief"}
end
local function chase()
  if not job or chaser or not S.mayCall() or not S.mayHarm(20) or S.room() < 1 then return end
  local me = S.me()
  local p = S.pos(me)
  local at, h, seen, how = S.approach(p, 90, 130)      -- its lane has to lead to you
  local key = at and not seen and S.model({"sultan"})
  local car = key and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.5}, h)
  if not car then return end
  local q = thief(at)
  if not q then vh.release(car); return end
  S.called(true)
  n("PED::SET_PED_INTO_VEHICLE", q.ped, car, -1)
  n("TASK::TASK_VEHICLE_CHASE", q.ped, me, 0)
  chaser = {q = q, car = car, since = vh.ticks(), how = how, from = p, best = 1e9, way = "chase"}
  chaser.mark = vh.marker_add_for(q.ped, "objective")
  if chaser.mark then vh.marker_colour(chaser.mark, "red"); vh.marker_name(chaser.mark, "After your parcel") end
  vh.log(string.format("courier: a car comes after the parcel, %.0f m away, road %.2f rad", flat(at, p), h))
  vh.notify("Courier: somebody is after your parcel - shake them off or hand it over")
end
-- It never came near you, nor near the place where you were: it drove off the wrong way (as a cab did in the game on 2026-12-24).
-- Once it begins again, on the other half of the road while you are still there. That is not shaking them off, so there is no bonus.
local function again(c)
  if chaser ~= c then return end
  local me = S.me()
  local p = S.pos(me)
  local at, h, seen, how
  if not c.how2 then at, h, seen, how = S.approach(p, 90, 130, flat(p, c.from) < 300 and c.how or nil) end
  if not at or seen then
    vh.log("courier: the car after the parcel does not find you")
    endChase("lost")
    return vh.notify("Courier: they gave up")
  end
  vh.log(string.format("courier: the car after the parcel went the wrong way: put nearer, now %.0f m away, road %.2f rad", flat(at, p), h))
  c.how2, c.from, c.best, c.way, c.to = how, p, 1e9, "chase", nil
  n("ENTITY::SET_ENTITY_COORDS", c.car, {x = at.x, y = at.y, z = at.z + 0.5}, false, false, false, false, -1.0)
  n("ENTITY::SET_ENTITY_HEADING", c.car, h)
  n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", c.car, true, 0, false)
  n("TASK::TASK_VEHICLE_CHASE", c.q.ped, me, 0)
end
-- What the thief does: "chase" while you drive, "road" to the road beside you when you do not, "foot" from the car up to you, "in" back to the car.
local OUT, AFOOT, INTO = 24, 30000, 12000        -- metres from you where they get out; ms they walk at the most; ms to get in again
local function hunt(c, now, me, p, d, mine)
  local ped = c.q.ped
  local fast = mine and (n("ENTITY::GET_ENTITY_SPEED", mine) or 0) > 6
  if c.way == "foot" then
    if fast or d > 60 or now - c.wayAt > AFOOT and d > 9 then      -- you drove off, or they do not get to you: into the car again
      c.way, c.wayAt = "in", now
      return n("TASK::TASK_ENTER_VEHICLE", ped, c.car, INTO, -1, 2.0, 1)
    end
    if now - c.wayAt > 1800 and now - (c.stepAt or 0) > 4000 and d > 3 and not S.car(ped) then
      c.stepAt = now
      n("TASK::TASK_GO_TO_ENTITY", ped, me, -1, 2.0, 2.0)
    end
    return
  end
  if c.way == "in" then
    if S.car(ped) ~= c.car then return end       -- too long: chased() gives up
    c.way, c.to = "road", nil
  end
  if fast then
    if c.way ~= "chase" then c.way, c.to = "chase", nil; n("TASK::TASK_VEHICLE_CHASE", ped, me, 0) end
    return
  end
  local still = (n("ENTITY::GET_ENTITY_SPEED", c.car) or 0) < 1
  c.stillAt = still and (c.stillAt or now) or nil
  if (not mine or (n("ENTITY::GET_ENTITY_SPEED", mine) or 0) < 1.5) and (d < OUT or d < 60 and c.way == "road" and still and now - c.stillAt > 6000) then
    vh.log(string.format("courier: the car after the parcel came to %.0f m of you%s: they get out", d, mine and "" or ", you are on foot"))
    c.way, c.wayAt, c.stepAt, c.stillAt = "foot", now, nil, nil
    n("VEHICLE::BRING_VEHICLE_TO_HALT", c.car, 3.0, 2, false, false)
    return n("TASK::TASK_LEAVE_ANY_VEHICLE", ped, 0, 0)
  end
  if c.way == "chase" or not c.to or now - c.wayAt > 6000 or flat(c.to, p) > 25 then
    c.way, c.wayAt, c.to = "road", now, {x = p.x, y = p.y, z = p.z}
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", ped, c.car, vh.road_near(p) or p, 24.0, 1, 0, STYLE, 6.0, -1.0)
  end
end
local function chased(now, me, p)
  local c = chaser
  local out = c.way == "foot" or c.way == "in" and now - c.wayAt <= INTO + 2000
  if not S.alive(c.q.ped) or not S.there(c.car) or not S.car(c.q.ped) and not out or now - c.since > 180000 then
    endChase("tired")
    return vh.notify("Courier: they gave up")
  end
  if now - (c.told or c.since) > 5000 then c.told = now; people(1) end
  local there = S.pos(c.q.ped)
  local d = flat(p, there)
  c.best = math.min(c.best, d, flat(there, c.from))
  if d > 250 then
    c.far = c.far or now
    if now - c.far > 6000 and c.best > 70 then c.far = nil; vh.after(0, function() again(c) end) return end
    if now - c.far > 6000 then
      job.pay = math.min(5000, math.floor(job.pay * 1.2))
      endChase("shaken")
      return vh.notify("Courier: shaken off - 20 % more for the trouble")
    end
  else c.far = nil end
  local car = myCar()
  hunt(c, now, me, p, d, car)
  if d < 9 and (not car or n("ENTITY::GET_ENTITY_SPEED", car) < 1.5) then
    if not c.near then vh.log(string.format("courier: the thief is with you after %.0f s, %s", (now - c.since) / 1000, S.car(c.q.ped) and "in the car" or "on foot")) end
    c.near = c.near or now
  else c.near = nil end
  if c.near and now - c.near > 2500 and not c.ask and (not c.asked or now - c.asked > 20000) then
    c.asked = now
    c.ask = J.ask("Hand over the parcel and you can go.", "Thief", "Take it", "Never", function(yes)
      if chaser ~= c then return end
      c.ask = nil
      if yes and job then return lost("Courier: the parcel is gone, but you are in one piece", true) end
      if not c.near or not job then return end   -- you are away from them
      c.no = (c.no or 0) + 1
      if c.no < 2 then return end                -- the second time they do not ask again: they try to take it
      if math.random() < 0.5 then return lost("Courier: they were faster than you - the parcel is gone") end
      endChase("over")
      vh.notify("Courier: you hold on to it, and they gave up")
    end, c.q.ped)
  end
end

local function step(now)                         -- twice a second while you carry something
  local me = myPed()
  if not me then return end
  if n("ENTITY::IS_ENTITY_DEAD", me) then return lost("Courier: you are down - the parcel is lost", nil, "cut short") end
  if inMission() then                            -- your time stands still: nobody is made, nobody rings the police, nothing counts against you
    local passed = now - (job.held or now)
    job.held, job.due = now, job.due + passed
    endChase("a mission")
    for _, k in ipairs({"chaseAt", "tipAt", "freshTill"}) do if job[k] then job[k] = job[k] + passed end end
    return
  end
  job.held = nil
  way.tick(now)
  if now > job.due then return lost("Courier: too late - the customer cancelled") end
  local mine = myCar()
  if mine then lastCar = mine end
  if job.from then return fetching(me, posOf(me), now) end
  if chaser then chased(now, me, posOf(me)); if not job then return end end
  if job.chaseAt and now > job.chaseAt then job.chaseAt = nil; vh.after(0, chase) end
  if cfg.ways and J.law(mine) then
    job.faults = job.faults + 1
    if job.faults <= 2 then vh.notify("Courier: that was against the law - one star less") end
  end
  if job.freshTill and now > job.freshTill then      -- 1 % every four seconds, and never below half
    job.freshTill = now + 4000
    if job.state > 50 then job.state = job.state - 1 end
    if job.state == 90 then vh.notify("Courier: the food gets cold") end
  end
  if job.kind.fragile or job.goods and job.goods.knocks then
    watchParcel()
    if job.state <= 0 then return lost("Courier: the parcel is broken - no pay") end
  end
  if job.tipAt and now > job.tipAt then
    job.tipAt = nil
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) == 0 then
      n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me, 1)
      vh.notify("Courier: someone tipped off the police about your parcel")
    end
  end
  local p = posOf(me)
  local d = flat(p, job)
  if job.spot and d < 300 then
    local q, road = roadside(job.spot, 5)
    job.spot = nil
    if road and flat(q, job) > 10 then
      job.x, job.y, job.z = q.x, q.y, q.z
      marker()
      d = flat(p, job)
    end
  end
  parcel.tick(me, p)
  if job.recipient == nil and d < 60 and not parcel.bell(me, p) then
    local key = vh.find_model(MODELS[math.random(#MODELS)])
    local x, y = parcel.spot(job)
    job.recipient = key and vh.spawn_ped(key, {x = x, y = y, z = p.z + 1.0}, 0)
    if job.recipient then
      n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", job.recipient, true)  -- the waypoint has no height of its own
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", job.recipient, true, true)
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", job.recipient, true)
      n("TASK::TASK_STAND_STILL", job.recipient, -1)
      parcel.out(job.recipient, me)
      vh.notify("Courier: the customer is waiting - walk up to them")
    else
      job.recipient = false  -- no spawning: reaching the spot on foot is enough
    end
  end
  local handOver
  if job.recipient then
    if not n("ENTITY::DOES_ENTITY_EXIST", job.recipient) or n("ENTITY::IS_ENTITY_DEAD", job.recipient) then
      return lost("Courier: the customer can't take it any more", nil, not S.byYou(job.recipient) and "cut short" or nil)
    end
    handOver = flat(p, posOf(job.recipient)) < 3
  else
    handOver = d < 6 and (job.recipient == false or not parcel.on(job))      -- nobody has opened yet
  end
  if handOver and n("PED::IS_PED_ON_FOOT", me) and parcel.ready(job) then
    if job.kind.hot and n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then
      if not job.told then job.told = true; vh.notify("Courier: \"Not with the police behind you!\" - lose them first") end
      return
    end
    if atTheDoor(p) then deliver() end
  end
end
vh.on_frame(function()
  if not job then return end
  local now = vh.ticks()
  if now < nextTick then return end              -- every frame only this look at the clock
  nextTick = now + 500
  step(now)
  clock(now)                                     -- after the step: with what it changed
end)
vh.on_stop(function() tour = nil; clear(); parcel.stop() end)
O.watch(function() return job ~= nil or tour ~= nil end, "parcel")

local function giveBack()
  if not job and not tour then return vh.notify("Courier: no parcel") end
  lost("Courier: parcel given back", true)
end

-- ------------------------------------------------------------------ the firm: drivers, and three regular customers with a fixed hour
local function findRegulars()
  local p = posOf(myPed())
  local list, hours = {}, {9, 13, 18}
  for _, k in ipairs({"food", "shop", "food"}) do
    local near = J.near(SHOPS[k], p, 300, 3000)
    local hit = near[math.random(math.max(1, math.min(20, #near)))]
    if hit then
      local double = false
      for _, r in ipairs(list) do double = double or r.name == hit[1].name end
      if not double then list[#list + 1] = {name = hit[1].name, x = hit[1].x, y = hit[1].y, z = hit[1].z, hour = hours[#list + 1], last = 0} end
    end
  end
  regulars = list
  vh.store.set("regulars", regulars)
end
local firm = J.firm{title = "Your courier firm", price = 4000, hire = 600, takes = 900, wage = 350, repair = 250, breaks = 8,
  most = function() return J.rank() >= 5 and 2 or 1 end, may = function() return J.rank() >= 4 end, opened = findRegulars,
  help = "From rank 4. A driver works for you while you do something else, and three customers near here want their goods at a fixed hour each day."}
local function dueNow()                          -- the regular customer whose hour it is, an hour before to an hour after
  if not firm.my.open then return nil end
  local h, today = S.hour(), S.day()
  for _, r in ipairs(regulars) do if r.last ~= today and h >= r.hour - 1 and h <= r.hour + 1 then return r end end
end
local function regularRun()
  if busy() then return end
  local r = dueNow()
  if not r then return vh.notify("Courier: no regular customer waits at this hour") end
  start(roadside({x = r.x, y = r.y, z = r.z}, 5), r.name)
  job.regular = r
  job.pay = math.min(5000, math.floor(job.pay * 1.5))
end
local toldFor
vh.every(10000, function()
  local r = dueNow()
  if not r or job or tour or toldFor == r.name .. S.day() or not S.free() then return end
  toldFor = r.name .. S.day()
  vh.notify(string.format("Courier: %s waits for you until %02d:59 - half as much again", r.name, r.hour + 1))
end)

J.offers(function()
  local list = {{id = "office", title = "Parcel run", pay = 250, minutes = 4, need = "Any vehicle", ok = not job}, {id = "tour", title = "Parcel tour", pay = 250 * cfg.stops, minutes = 3 * cfg.stops, need = "Any vehicle", ok = not job and not tour}}
  local r = dueNow()
  if r then list[#list + 1] = {id = "regular", title = "Regular customer", pay = 380, minutes = 4, place = r.name, at = {x = r.x, y = r.y, z = r.z}, need = "Any vehicle", ok = not job} end
  local may, why = way.may()
  if not may then for _, v in ipairs(list) do v.ok, v.why = false, why end return list end
  for _, v in ipairs(list) do if not v.ok then v.why = "You have a parcel already" end end
  return list
end)
J.take(function(id) if id == "tour" then startTour() elseif id == "regular" then regularRun() else anywhere() end end)
vh.on("player_spawned", function()               -- another save, or back from the hospital: your row of deliveries stays
  if not job and not tour then return end
  tour = nil
  clear()
  vh.notify("Courier: the parcel stayed behind")
end)
local page = vh.page("Courier jobs")
page:section("Status")
page:status("Parcel", function()
  if not job then return tour and "Next address coming" or "None" end
  local s = math.max(0, (job.due - vh.ticks()) // 1000)
  return string.format("%s, %d:%02d left", job.kind.name, s // 60, s % 60)
end)
page:status("Fetch at", function() return job and job.from and (job.from.name .. ", " .. distText(flat(posOf(myPed()), job.from))) or "-" end)
page:status("Goods", function() return job and job.goods and job.goods.label .. ", " .. job.size.label:lower() .. ": " .. job.goods.text or "-" end)
page:status("The box", function() return parcel.text(job) end)
page:status("Goes to", function() return job and (job.name .. ", " .. distText(flat(posOf(myPed()), job))) or "-" end)
page:status("Pays", function() return job and ("$" .. math.floor(job.pay * job.state / 100)) or "-" end)
page:status("In a row", function() return string.format("%d (+%d %% pay)", streak, 5 * math.min(10, streak)) end)
page:status("Delivered", function() return string.format("%d, $%d earned", done, earned) end)
page:status("Best tour", function() return bestTour > 0 and ("$" .. bestTour) or "-" end)
page:status("Rank", J.rankText)
page:help("2: large goods. 3: pallets. 4: a firm of your own. 5: a second driver.")
page:status("Rating", function() return rated > 0 and string.format("%.1f of 5 stars", stars / rated) or "no rating yet" end)
page:section("Work")
page:action("Take a parcel to my waypoint", toWaypoint)
page:help("Set a waypoint at least 200 m away first.")
page:action("Let the office choose the address", anywhere)
page:action("Drive a tour", startTour)
page:help("Several addresses one after the other. Each stop pays 10 % more than the one before; one failed stop ends the tour.")
page:action("Give the parcel back", giveBack)
page:help("Ends the job (and the tour). Your row of punctual deliveries starts again.")
page:action("Drive to a regular customer", regularRun)
page:help("Customers of your firm, each at a fixed hour of the day. They pay half as much again.")
local names = {}
for i, k in ipairs(KINDS) do names[i] = k.name end
cfg = page:settings({
  {id = "kind", label = "Kind of parcel", section = "Settings", options = names, default = 1, was = vh.store.get("kind", 1),
   help = "Express: 60 % of the time, 1.6 times the pay. Fragile: crashes lower the pay. Hot goods: double pay, but no police at the door."},
  {id = "stops", label = "Stops on a tour", min = 2, max = 6, step = 1, default = 3},
  {id = "far", label = "Longest way", min = 1, max = 10, step = 1, default = 5, unit = "km"},
  {id = "time", label = "Time they give you", min = 50, max = 200, step = 10, default = 100, unit = "%"},
  {id = "pay", label = "Pay", min = 25, max = 300, step = 25, default = 100, unit = "%"},
  {id = "tips", label = "Police tip-off with hot goods", min = 0, max = 100, step = 5, default = 35, unit = "%", help = "How often someone calls the police on your hot goods."},
  {id = "show", label = "Show the clock while I deliver", default = true},
  {id = "collect", label = "Fetch the goods first", default = true, help = "From a real restaurant, shop, electronics shop or pharmacy near you. Off: you have the parcel at once."},
  {id = "goods", label = "Goods", options = {"What comes", "Food", "Shop goods", "Electronics", "Medicine"}, default = 1, help = "Food gets cold, electronics take no knocks, medicine has little time."},
  {id = "size", label = "Size of the goods", options = {"What comes", "Small", "Large", "A pallet"}, default = 1, help = "Small: best with a motorcycle. Large: a van. A pallet needs a van or a lorry. The right one pays 40 % more. Your rank says how big it gets."},
  {id = "ways", label = "Customers with their ways, stars and tips", default = true, help = "Some want to look first, some are not at home, some live elsewhere. Knocks, haste and a red light cost stars; five stars bring a tip."},
  {id = "chase", label = "Somebody comes after hot goods", min = 0, max = 100, step = 10, default = 30, unit = "%", help = "One car, never while the police are after you. Shake it off for 20 % more, or hand the parcel over."},
  {id = "register", label = "Your register counts (in testing)", default = true, help = "With a crime in your register no shop gives you its goods, and it says what helps. Hot goods ask no questions. Needs the part Court or Police Supremacy: without them nothing changes."},
  {id = "way", label = "Police, a licence and storms on the way (in testing)", default = true, help = "While an officer talks to you your time stands still. When the police search your car, hot goods are found and gone. Without a licence only by bicycle or on foot. In a storm you get more time and more pay."},
  {id = "boxes", label = "Pick up and put down the box (in testing)", default = false},
  {id = "real", label = "The box is really there (in testing)", default = false, help = "Pick it up at the shop, carry it to the car, take it out again, ring the bell and hand it over. Not seen in the game yet, so it is off. A pallet is loaded as before. Counts from the next parcel."},
})
firm.rows(page)
page:section("Keys")
page:key("office", "Let the office choose", nil, anywhere)
page:key("tour", "Drive a tour", nil, startTour)

-- Taxi fares: in any car, ask for a fare or work a whole shift. A passenger waits close by, walks to your car and gets
-- in; drive them to the place they name (marked on the map) and stop there. The fare rises with the distance, with your
-- rank and with a car in good shape. Every passenger is different: some are in a hurry, some are nervous, one wants to see the
-- city, one is a star, one has the police behind them and now and then one does not want to pay. Since 0.5.0: fares with a reason
-- to real places (stops.txt), two at once, eight regulars with a story (people.lua), short questions at the wheel, stars that
-- count, and a firm of your own (job.lua) whose cars the part Rides can send. Built-in mod of VINCO
-- (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. The passenger is spawned, so SETTINGS > Labs > experimental
-- spawning must be ON.

local ID = "taxi"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local WHO = load(vh.read_file("people.lua"), "=people")()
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
-- time: how much of the usual time they give you; tip: share of the fare; calm: they count crashes and speeding
local MOODS = {
  {line = "Take me to %s.", time = 1.0, tip = 0.25},
  {line = "%s, and hurry, I'm late!", time = 0.7, tip = 0.6},
  {line = "%s, please. And drive carefully.", time = 1.6, tip = 0.4, calm = true},
}
local GUESTS = {   -- the special ones; pay: times the fare
  {line = "Show me the city, then %s.", time = 2.2, tip = 0.4, pay = 1.3, tour = true},
  {line = "%s. No photos, no bumps, and I'll make it worth your while.", time = 1.2, tip = 1.0, pay = 2.0, calm = true},
  {line = "%s! Drive! The cops are right behind me!", time = 1.5, tip = 0.2, pay = 2.5, hot = true},
  {line = "Err ... %s. Money? Sure, sure.", time = 1.2, tip = 0.0, pay = 1.2, runs = true},
}
local RANKS = {"Learner", "Driver", "Night owl", "Pro", "Legend of the rank"}
local REACH = {{"Short, in the neighbourhood", 250, 1600}, {"Across the city", 400, 3500}, {"Across the state too", 400, 20000}}
local fares = vh.store.get("fares", 0)
local earned = vh.store.get("earned", 0)
local stars = vh.store.get("stars", 0)      -- the sum of all ratings
local rated = vh.store.get("rated", 0)
local cfg
local shift, nextFare = false, 0
local ride        -- {passenger, mark, place, state, fare, due, started, mood, comfort, health}
local nextTick = 0
local today = 0   -- earned since the shift began
local recent = vh.store.get("recent", {})    -- the last ten ratings: these decide who still wants to ride with you
local known = vh.store.get("known", {})      -- the regulars: id -> {rides, look = model key as text, day}
local OPENS = {"", "two passengers at once, each with a destination", "half as much again for fares at night", "a firm of your own", "a third driver for your firm"}
local O = load(vh.read_file("onejob.lua"), "=onejob")()(vh, ID)      -- one job at a time: "job_on"
local J
local L                                           -- lost.lua: something left on the back seat
local W                                           -- way.lua: the police, a crash, a storm, a licence that is gone

local function n(name, ...) return vh.native(name, ...) end
local function distText(d) -- metres in the menu's units
  if vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function clock(s) s = math.max(0, math.floor(s)); return string.format("%d:%02d", s // 60, s % 60) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function inside(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
local function wanted() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", myPed()) end
local function rank() return math.min(#RANKS, 1 + fares // 10) end
J = load(vh.read_file("job.lua"), "=job")()(vh, S, ID, {label = "Taxi", names = RANKS, opens = OPENS, steps = {0, 10, 20, 30, 40}, count = function() return fares end, rank = rank})
local STOPS = J.places("stops.txt")
local function average()                         -- of the last ten; nil until there are five
  if #recent < 5 then return nil end
  local sum = 0
  for _, r in ipairs(recent) do sum = sum + r end
  return sum / #recent
end
-- The game reports the body's health from 0 to 1 (1.0 minus the damage); this mod counts in thousandths of it.
local function body(car) local h = n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car) or 1.0; return h > 1.5 and h or h * 1000 end
local function goodCar(car) return body(car) >= 950 end   -- no dents: passengers pay 10 % more

-- The named places stand on a map, often in the middle of a building: the goal is the road beside them, when there is one within
-- 80 m. beside: so many metres from its middle, for somebody on foot. Far away the game may not know the road yet, so it is asked
-- once more when you come near. -> the point, true when it is one at a road
local function roadside(p, beside)
  local s, heading = vh.road_near(p)
  if not s or flat(p, s) > 80 then return p, false end
  local h = math.rad(heading or 0)
  return {x = s.x + math.cos(h) * beside, y = s.y + math.sin(h) * beside, z = s.z}, true
end

local function letGo(p)
  if not p or not n("ENTITY::DOES_ENTITY_EXIST", p) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
  if inside(p) then n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) else n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
  vh.release(p)
end
-- A match has just ended (the part Match day, "match_over"): for 90 minutes the stadium empties, and near it the next one waits half as long.
local crowd                                      -- {name, x, y, till = game minute, said}
local function crowded()
  if not crowd or not cfg.match then return false end
  if S.minute() > crowd.till then crowd = nil return false end
  local me = myPed()
  return me ~= nil and flat(posOf(me), crowd) < 1500
end
vh.on("match_over", function(_, v)
  if type(v) ~= "table" or v.just ~= true or type(v.x) ~= "number" or type(v.y) ~= "number" then return end
  crowd = {name = tostring(v.name or "the stadium"):sub(1, 40), x = v.x, y = v.y, till = S.minute() + 90}
end)
local function clear()
  if not ride then return end
  if ride.ask then vh.note_close(ride.ask) end
  if ride.scare and ride.scare.panel then vh.note_close(ride.scare.panel) end
  if ride.second then letGo(ride.second.ped) end
  if ride.mark then vh.marker_remove(ride.mark) end
  local p = ride.passenger
  if p and n("ENTITY::DOES_ENTITY_EXIST", p) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
    if inside(p) then n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0)   -- out first; the street takes over from there
    else n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
    vh.release(p)
  end
  ride = nil
  if J.told then J.told = false vh.emit("stage_people", {from = ID .. ".ride", n = 0}) end      -- at once: there is room for the next two
  nextFare = vh.ticks() + math.floor(cfg.pause * (0.6 + math.random() * 0.8)) * 1000
  if cfg.count and (average() or 5) < 3 then nextFare = nextFare + cfg.pause * 2000 end      -- hardly anybody wants you
  nextFare = vh.ticks() + math.floor((nextFare - vh.ticks()) * W.pause() * (L.friend() and 0.7 or 1) * (crowded() and 0.5 or 1))
  if shift and crowded() and not crowd.said then crowd.said = true vh.notify("Taxi: the match at " .. crowd.name .. " is over. People want to go home: the next one waits half as long") end
  W.told()
end
local function finish(text, stars, why)          -- stars: of a ride that broke off; paid ones are told in pay; why: "cut short" is nobody's fault
  if ride and not ride.paid then J.over{id = "fare", title = "Taxi fare", good = false, stars = stars or 1, since = ride.started, why = why} end
  clear()
  if text then vh.notify(text) end
end

local function rate(r)
  stars, rated = stars + r, rated + 1
  recent[#recent + 1] = r
  if #recent > 10 then table.remove(recent, 1) end
  vh.store.set("recent", recent) vh.store.set("stars", stars) vh.store.set("rated", rated)
end
-- They get out before the end: which part of the fare they pay, the rating (nil: none), and whether it was your fault.
local function part(share, text, r, fault)
  if not ride then return end
  local sum, paid = math.floor((ride.fare or 0) * math.max(0, math.min(1, share))), nil
  if sum >= 5 then
    local ok, _, real = J.book("a part of a taxi fare", sum)
    if ok then paid, earned, today = real, earned + real, today + real vh.store.set("earned", earned) end
  end
  if r then rate(r) end
  if fault then J.over{id = "fare", title = "Taxi fare", pay = paid or 0, good = false, stars = r or 1, since = ride.started} end
  ride.paid = true
  finish(text .. (paid and string.format(". They paid $%d for the way so far", paid) or ""))
end
W = load(vh.read_file("way.lua"), "=way")()(vh, S, {ID = ID, J = J, cfg = function() return cfg end, ride = function() return ride end, shift = function() return shift end, stopShift = function() shift = false end,
  name = function() return ride and ride.regular and ride.regular.name or "Passenger" end, part = part,
  share = function()                              -- how much of the way is done
    local me = myPed()
    if not me or not ride or not ride.long then return 0 end
    return 1 - flat(posOf(me), {x = ride.place[2], y = ride.place[3]}) / math.max(1, ride.long)
  end})

L = load(vh.read_file("lost.lua"), "=lost")()(vh, S, {ID = ID, J = J, cfg = function() return cfg end, ride = function() return ride end, rate = rate})      -- something left on the back seat

-- ------------------------------------------------------------------ who rides, and why
local function open(from, to) local h = S.hour(); return not from or (from <= to and h >= from and h < to) or from > to and (h >= from or h < to) end
local function pickReason(p, reach)
  local list = {}
  for _, r in ipairs(WHO.REASONS) do
    if open(r.from, r.to) then
      for _, k in ipairs(r.kinds) do
        local near = J.near(STOPS[k], p, reach[2], reach[3])
        if #near > 0 then list[#list + 1] = {r, near[math.random(math.min(8, #near))][1]} end
      end
    end
  end
  local x = #list > 0 and list[math.random(#list)]
  if x then return x[1], {x[2].name, x[2].x, x[2].y, x[2].z} end
end
-- A regular who has told you the whole story gives their word for you, when a court, an office or a landlord asks ("vouch_ask"). Three at
-- most, and none when hardly anybody wants to ride with you.
vh.on("vouch_ask", function(_, v)
  if type(v) ~= "table" or v.id == nil or (average() or 5) < 3 then return end
  local list = {}
  for _, r in ipairs(WHO.REGULARS) do
    local k = known[r.id]
    local rides = k and tonumber(k.rides) or 0
    if rides >= 5 and #list < 3 then list[#list + 1] = {name = r.name, from = ID, trust = math.min(85, 50 + 5 * math.min(7, rides))} end
  end
  if #list > 0 then vh.emit("vouch", {id = v.id, list = list}) end
end)
local function pickRegular()                     -- one who has not ridden today; those you know come more often than new ones
  local day, list = S.day(), {}
  for _, r in ipairs(WHO.REGULARS) do
    local k = known[r.id]
    if not k or k.day ~= day and k.rides < 25 and not k.dead then for _ = 1, k and 3 or 1 do list[#list + 1] = r end end
  end
  return #list > 0 and list[math.random(#list)] or nil
end
local function lookOf(r) local k = known[r.id]; return k and k.look and S.model(k.look) or S.model(r.models) end
local function wishMet(id, car)
  if id == "clean" then return goodCar(car) end
  if id == "open" then return n("VEHICLE::IS_VEHICLE_A_CONVERTIBLE", car, false) == true end
  local name = string.lower(vh.model_name(vh.model_key(car) or 0) or "")
  for _, v in ipairs(WHO.VANS) do if name:find(v, 1, true) then return true end end
  return false
end
local function another(p)                        -- the second passenger, beside the first
  local key = vh.find_model(MODELS[math.random(#MODELS)])
  local who = key and vh.spawn_ped(key, {x = p.x + 1.1, y = p.y + 0.4, z = p.z}, 0)
  if not who then return nil end
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", who, true)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", who, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who, true)
  n("TASK::TASK_STAND_STILL", who, -1)
  return who
end

-- Your register (the parts Court and Police Supremacy, "may_ask"): with a crime in it nobody gets into your taxi, as nobody lets you drive a bus in City jobs.
-- Nobody answers, or the switch is off: everything is allowed.
J.asks{fare = {what = "Driving a taxi", need = {grade = 2}}}
local function barred()                          -- the reason and what helps, or nil
  if cfg and cfg.register == false then return nil end
  local ok, why, help = J.let("fare")
  if not ok then return why .. (help and ". " .. help or "") end
end
local function request(quiet)
  local function no(text) if not quiet then vh.notify(text) end end
  if ride then return no("Taxi: you have a fare already") end
  if vh.has("mission") and vh.mission() == true then return no("Taxi: not during a mission") end      -- nobody is put into the street then
  local busy = O.why()
  if busy then return no("Taxi: " .. busy) end   -- a shift waits quietly until the other job is over
  local me = myPed()
  local car = me and inside(me)
  if not car then return no("Taxi: get into a car first") end
  if wanted() > 0 then return no("Taxi: nobody gets in while the police are after you") end
  local may, why = J.may("car")
  if not may then return no("Taxi: " .. why) end
  local past = barred()
  if past then return no("Taxi: " .. past) end
  local p = posOf(me)
  local fits, all, reach = {}, {}, REACH[cfg.reach]
  for _, x in ipairs(PLACES) do
    local d = flat(p, {x = x[2], y = x[3]})
    if d > reach[2] then
      all[#all + 1] = x
      if d < reach[3] then fits[#fits + 1] = x end
    end
  end
  local place = #fits > 0 and fits[math.random(#fits)]
  if not place then      -- nothing with a name in reach: a street somewhere around
    for _ = 1, 6 do                              -- the game knows roads about 400 m around you
      local b, d = math.random() * 2 * math.pi, 260 + math.random() * 140
      local s = vh.road_near({x = p.x + math.cos(b) * d, y = p.y + math.sin(b) * d, z = p.z})
      if s and flat(p, s) > 200 then place = {"a street I will show you", s.x, s.y, s.z} break end
    end
    if not place then                            -- further than you want it, but no further than it has to be
      table.sort(all, function(e, f) return flat(p, {x = e[2], y = e[3]}) < flat(p, {x = f[2], y = f[3]}) end)
      place = all[1]
    end
  end
  if not place then return no("Taxi: no address in reach, try it somewhere else") end
  local regular = cfg.regulars > 0 and math.random(100) <= cfg.regulars and pickRegular() or nil
  local reason
  if not regular and cfg.reasons and math.random(100) <= 50 then
    local r, to = pickReason(p, reach)
    if r then reason, place = r, to end
  end
  local second = not regular and rank() >= 2 and cfg.pairs > 0 and math.random(100) <= cfg.pairs and S.room() >= 2 and #fits > 1
  local key = regular and lookOf(regular) or vh.find_model(MODELS[math.random(#MODELS)])
  local a = math.random() * 2 * math.pi
  local at = {x = p.x + math.cos(a) * 45, y = p.y + math.sin(a) * 45, z = p.z}
  local kerb, road = roadside(at, 5)            -- at the side of a road, not in a garden
  if road and math.abs(kerb.z - p.z) < 10 then at = {x = kerb.x, y = kerb.y, z = kerb.z + 1.0} else at.z = at.z + 2.0 end
  local who = key and vh.spawn_ped(key, at, 0)
  if not who then
    local was = shift
    shift = false
    vh.notify("Taxi: nobody could be placed - is SETTINGS > Labs > experimental spawning ON?")
    if was then vh.notify("Taxi: the shift is over") end      -- it would ask again every ten seconds
    return
  end
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", who, true)
  n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", who, true, true)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who, true)
  n("TASK::TASK_STAND_STILL", who, -1)
  local mood = regular and MOODS[1] or math.random(100) <= cfg.guests and GUESTS[math.random(#GUESTS)] or MOODS[math.random(#MOODS)]
  ride = {passenger = who, place = place, state = "pickup", started = vh.ticks(), mood = mood, comfort = 100, faults = 0, talk = 0, regular = regular, reason = reason}
  O.look()                                       -- the others hear of the fare at once
  if second and not mood.tour and not mood.runs then
    local other = fits[math.random(#fits)]
    if other == place then other = fits[1] ~= place and fits[1] or fits[2] end
    local ped = another(at)
    if ped then ride.second = {ped = ped, place = other} end
  end
  if regular then
    local k = known[regular.id] or {rides = 0}
    if not k.look then k.look = S.keep(who) end  -- they look the same again, also after a load
    known[regular.id] = k
    vh.store.set("known", known)
  elseif cfg.reasons and math.random(100) <= 25 then ride.wish = WHO.WISHES[math.random(#WHO.WISHES)] end
  ride.mark = vh.marker_add_for(who, "friendly")
  if ride.mark then vh.marker_colour(ride.mark, "yellow"); vh.marker_name(ride.mark, "Passenger") end
  if regular then vh.notify("Taxi: " .. regular.name .. " is waiting " .. distText(flat(p, at)) .. " from you - stop next to them")
  elseif ride.second then vh.notify("Taxi: two passengers are waiting " .. distText(flat(p, at)) .. " from you - stop next to them")
  else vh.notify("Taxi: a passenger is waiting " .. distText(flat(p, at)) .. " from you - stop next to them") end
end

local function lead(p, name)
  if ride.mark then vh.marker_remove(ride.mark) end
  ride.goal, ride.goalName = p, name
  ride.mark = vh.marker_add(ride.goal, "objective")
  if ride.mark then vh.marker_colour(ride.mark, "yellow"); vh.marker_name(ride.mark, "Taxi: " .. name) end
end
local function goal(x, y, z, name)
  ride.spot = {x = x, y = y, z = z}              -- where the map has it: asked once more when you are near
  lead(roadside(ride.spot, 0), name)
end
local function depart(car, here, now)
  local place, mood = ride.place, ride.mood
  local d = flat(here, {x = place[2], y = place[3]})
  local bonus = 1 + 0.05 * (rank() - 1) + (goodCar(car) and 0.1 or 0)
  ride.state = "driving"
  ride.car, ride.health = car, body(car)
  local look
  if mood.tour then      -- the detour: another place on the list, the nearest one to the middle of the way
    local mid = {x = (here.x + place[2]) / 2, y = (here.y + place[3]) / 2}
    for _, x in ipairs(PLACES) do
      local e = flat(mid, {x = x[2], y = x[3]})
      if x ~= place and flat(here, {x = x[2], y = x[3]}) > 200 and (not look or e < look.d) then look = {x = x, d = e} end
    end
  end
  if ride.second then look = {x = ride.second.place} end      -- the one gets out first, the other goes on
  if look then
    look = look.x
    d = flat(here, {x = look[2], y = look[3]}) + flat({x = look[2], y = look[3]}, {x = place[2], y = place[3]})
    ride.stop = look
    goal(look[2], look[3], look[4], look[1])
  else goal(place[2], place[3], place[4], place[1]) end
  local by = (ride.second and 1.3 or 1) * (rank() >= 3 and J.night() and 1.5 or 1) * (cfg.count and (average() or 0) >= 4.5 and 1.15 or 1) * W.more()
  ride.fare = math.min(4000, math.floor((50 + d / 20) * (mood.pay or 1) * bonus * by * cfg.pay / 100))
  ride.long = d
  if not ride.regular then L.board() end
  ride.time = math.floor((60 + d / 12) * mood.time * (ride.reason and ride.reason.time or 1) * cfg.time / 100)
  ride.due = now + ride.time * 1000
  if mood.hot then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", myPed(), 1) end
  vh.emit("taxi_boarded", {})
  W.told()
  vh.notify(string.format("Taxi: \"" .. mood.line .. "\" %s, $%d%s", place[1], distText(d), ride.fare,
    look and (" - first past " .. look[1]) or ""))
  local r = ride
  r.sayAt = now + 7000
  if ride.wish and wishMet(ride.wish.id, car) then ride.wished = true end
  if cfg.talk and ride.time > 45 then ride.askAt = now + 20000 end
end
-- One thing after the other: what they have to say, then a question. All of it while you drive, so only yes and no.
local function chat(now)
  if ride.sayAt and now > ride.sayAt then
    ride.sayAt = nil
    local g = ride.regular
    if g then
      local k = known[g.id]
      local text = g.story[math.min(5, k.rides + 1)]
      return vh.note{kind = "info", title = g.name, text = k.rides >= 5 and "Good to see you again. The usual, please." or text, seconds = 14}
    end
    if W.storm() == "on" then return vh.note{kind = "info", title = "Passenger", text = "Drive slowly, please. I do not like the look of that sky.", seconds = 10} end
    local text = ride.wish and not ride.reason and ride.wish.say or ride.reason and ride.reason.say
    if ride.wished then vh.notify("Taxi: \"This is just the car I wanted!\"") elseif text then vh.note{kind = "info", title = "Passenger", text = text, seconds = 10} end
  elseif ride.askAt and now > ride.askAt then
    ride.askAt = nil
    local r, t = ride, WHO.TALKS[math.random(#WHO.TALKS)]
    if r.told or wanted() > 0 then return end
    r.ask = J.ask(t.ask, r.regular and r.regular.name or "Passenger", t.a, t.b, function(yes, why)
      if ride ~= r then return end
      r.ask = nil
      if why then return end                     -- no answer is no answer: the road comes first
      r.talk = yes and t.yes or t.no
      if r.talk > 0 then vh.notify("Taxi: they like that") elseif r.talk < 0 then vh.notify("Taxi: they look out of the window") end
    end)
  end
end

local function pay(now, share, text)
  local onTime = now <= ride.due
  local r = 5 - (onTime and 0 or 1) - math.floor((100 - ride.comfort) / (ride.mood.calm and 15 or 30))
  r = math.max(1, math.min(5, r - math.min(2, ride.faults)))
  local tip = onTime and r >= 4 and math.floor(ride.fare * (ride.mood.tip + (ride.reason and ride.reason.tip or 0) + 0.15 * ride.talk + (ride.wished and 0.2 or 0))) or 0
  local sum = math.min(5000, math.max(1, math.floor((ride.fare + tip) * share)))
  local before = rank()
  local ok, why
  ok, why, sum = J.book("a taxi fare", sum)
  fares, stars, rated = fares + 1, stars + r, rated + 1
  recent[#recent + 1] = r
  if #recent > 10 then table.remove(recent, 1) end
  vh.store.set("recent", recent)
  local g, tale = ride.regular, nil
  if g then
    local k = known[g.id]
    k.rides, k.day = k.rides + 1, S.day()
    vh.store.set("known", known)
    if k.rides == 1 then vh.emit("known_add", {from = ID, who = tostring(ride.passenger), name = g.name, model = k.look, note = "A regular in your taxi"}) end
    if k.rides == 5 and g.case then tale = g end
  end
  J.over{id = "fare", title = "Taxi fare", pay = ok and sum or 0, good = true, stars = r, since = ride.started}
  ride.paid = true
  vh.store.set("fares", fares); vh.store.set("stars", stars); vh.store.set("rated", rated)
  if ok then L.after(ride, ride.passenger) end
  if ok then earned, today = earned + sum, today + sum; vh.store.set("earned", earned) end
  finish(ok and string.format("Taxi: %s$%d%s - %d of 5 stars", text, sum, tip > 0 and (" (with a $" .. tip .. " tip)") or "", r)
    or ("Taxi: arrived, but not paid yet - " .. tostring(why)))
  if rank() > before then vh.notify("Taxi: you are now \"" .. RANKS[rank()] .. "\" - 5 % more for every fare"); vh.notify("Taxi: new for you: " .. OPENS[rank()]) end
  if tale then
    vh.emit("case_open", {id = "taxi-" .. tale.id, title = tale.case})
    vh.notify("Taxi: " .. tale.name .. " leaves a note on the seat: \"" .. tale.case .. "\"")
  end
end
local function arrive(now)
  if ride.stop and ride.second then              -- the first of the two gets out
    ride.stop = nil
    letGo(ride.second.ped)
    ride.second = nil
    goal(ride.place[2], ride.place[3], ride.place[4], ride.place[1])
    return vh.notify("Taxi: one gets out here, the other goes on to " .. ride.place[1])
  end
  if ride.stop then      -- the sight: a look around, then on to the real goal
    ride.stop = nil
    goal(ride.place[2], ride.place[3], ride.place[4], ride.place[1])
    return vh.notify("Taxi: \"Beautiful! Now " .. ride.place[1] .. ", please.\"")
  end
  if ride.mood.hot and wanted() > 0 then
    if not ride.told then ride.told = true; vh.notify("Taxi: \"Not here, not with the cops around!\" - lose them first") end
    return
  end
  if ride.mood.runs and math.random() < 0.7 then
    ride.state, ride.since = "running", now
    local p = ride.passenger
    if ride.mark then vh.marker_remove(ride.mark) end
    ride.mark = vh.marker_add_for(p, "objective")
    if ride.mark then vh.marker_colour(ride.mark, "red"); vh.marker_name(ride.mark, "Runs without paying") end
    n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0)
    return vh.notify("Taxi: they run without paying! Catch them on foot or aim at them")
  end
  pay(now, 1, "")
end
local function runner(me, p, here, now)   -- no fare without a chase
  if not inside(p) and not ride.flees then ride.flees = true; n("TASK::TASK_FLEE_PED", p, me, 0, 0) end
  local d = flat(here, posOf(p))
  if d > 120 or now - ride.since > 60000 then return finish("Taxi: they got away without paying") end
  if now - ride.since < 2500 or inside(p) then return end
  if (d < 3 and n("PED::IS_PED_ON_FOOT", me)) or (d < 20 and n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), p)) then
    n("TASK::CLEAR_PED_TASKS", p, true, false)
    pay(now, 1.5, "\"All right, all right!\" ")
  end
end

local LEFT = 20000                               -- ms: so long may the passenger sit alone, 150 m from you, before the fare is off
local function meter(now)                        -- the line at the top; it stands for a second, so three times a second is enough
  if not ride or ride.state ~= "driving" or not cfg.meter then return end
  local left = (ride.due - now) / 1000
  vh.task_line("fare", {left = "Taxi  $" .. ride.fare, mid = (left < 0 and "-" or "") .. clock(math.abs(left)), right = string.format("Comfort %d %%", math.floor(ride.comfort)),
    warn = left < 15 or ride.comfort < 50})
end
vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end              -- every frame only this look at the clock
  nextTick = now + 300
  meter(now)
  local me = myPed()
  if not me then return end
  if not ride then
    if shift and now >= nextFare then
      nextFare = now + 10000
      if not (vh.has("mission") and vh.mission()) then request(true) end
    end
    return
  end
  if n("ENTITY::IS_ENTITY_DEAD", me) then shift = false; return finish("Taxi: the shift is over", 0, "cut short") end
  if vh.has("mission") and vh.mission() == true then return finish("Taxi: the fare is off - a mission has begun", 0, "cut short") end      -- nobody of ours stays in a mission
  local p = ride.passenger
  if not n("ENTITY::DOES_ENTITY_EXIST", p) then return finish("Taxi: the fare is off", 0, "cut short") end      -- the game took them away
  if n("ENTITY::IS_ENTITY_DEAD", p) then
    local k = ride.regular and known[ride.regular.id]
    if k then k.dead = true vh.store.set("known", known) end      -- a regular who died does not ride again
    if S.byYou(p) then return finish("Taxi: the fare is off") end
    return finish("Taxi: the fare is off", 0, "cut short")
  end
  local car = inside(me)
  local here = posOf(me)
  if ride.state == "running" then return runner(me, p, here, now) end
  if ride.state == "pickup" then
    if now - ride.started > 180000 then return finish("Taxi: the passenger took another cab") end
    if car and flat(here, posOf(p)) < 12 and n("ENTITY::GET_ENTITY_SPEED", car) < 1.0 then
      for s = 2, 0, -1 do                      -- the back seats first
        if n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) then
          ride.state, ride.car, ride.seat, ride.since = "boarding", car, s, now
          return n("TASK::TASK_ENTER_VEHICLE", p, car, 12000, s, 1.0, 1)
        end
      end
      if not ride.full then ride.full = true; vh.notify("Taxi: no free seat in this car") end
    end
  elseif ride.state == "boarding" then
    if car ~= ride.car then ride.state = "pickup"; n("TASK::TASK_STAND_STILL", p, -1); return end
    local two = ride.second
    if two and not S.alive(two.ped) then ride.second, two = nil, nil end
    if two and inside(p) and not inside(two.ped) then
      if not two.since then
        for s = 2, 0, -1 do if s ~= ride.seat and n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, s) then two.seat = s break end end
        two.since = now
        if two.seat then return n("TASK::TASK_ENTER_VEHICLE", two.ped, car, 12000, two.seat, 1.0, 1) end
        letGo(two.ped)
        ride.second = nil
        vh.notify("Taxi: only one seat, the other one walks")
      elseif now - two.since > 13000 then n("PED::SET_PED_INTO_VEHICLE", two.ped, car, two.seat); two.since = now end
      return
    end
    if inside(p) then depart(car, here, now) return meter(now) end
    if now - ride.since > 13000 then           -- a wall or a locked door: straight in
      n("PED::SET_PED_INTO_VEHICLE", p, car, ride.seat)
      ride.since = now
    end
  else
    if not inside(p) then return finish("Taxi: the passenger got out - no fare") end
    if car ~= ride.car and flat(here, posOf(p)) > 150 then      -- you walked off, were taken away or took another car: the meter would run for ever
      ride.alone = ride.alone or now
      if now - ride.alone > LEFT then return finish("Taxi: you left your passenger behind - no fare") end
    else ride.alone = nil end
    if car then
      local health = body(car)
      local loss = ride.health - health
      ride.health = health
      if loss > 5 then
        ride.comfort = math.max(0, ride.comfort - math.max(5, math.floor(loss / 8)))
        W.hit(math.floor(loss))
        if not ride then return end
      end
      local fault = cfg.count and not ride.mood.hot and J.law(car)
      if fault then
        ride.faults, ride.comfort = ride.faults + 1, math.max(0, ride.comfort - 10)
        vh.notify(fault == "redlight" and "Taxi: \"That was red!\" - it costs you a star" or "Taxi: \"Not so fast!\" - it costs you a star")
      end
      if ride.mood.calm and n("ENTITY::GET_ENTITY_SPEED", car) > 30 then ride.comfort = math.max(0, ride.comfort - 0.5) end
    end
    if ride.spot and flat(here, ride.goal) < 300 then
      local q, road = roadside(ride.spot, 0)
      ride.spot = nil
      if road and flat(q, ride.goal) > 10 then lead(q, ride.goalName) end
    end
    W.tick(now, car, here)
    if not ride then return end
    if not ride.scare then chat(now) end
    if flat(here, ride.goal) < 30 and car and n("ENTITY::GET_ENTITY_SPEED", car) < 1.0 then arrive(now) end
  end
end)
vh.on_stop(clear)
O.watch(function() return ride ~= nil end, "fare")
vh.every(5000, function() if ride then vh.emit("stage_people", {from = ID .. ".ride", n = ride.second and 2 or 1}) elseif J.told then vh.emit("stage_people", {from = ID .. ".ride", n = 0}) end; J.told = ride ~= nil end)
vh.on("player_spawned", function() if ride then clear() end end)

local function toggleShift()
  shift = not shift
  nextFare = 0
  if shift then today = 0 end
  vh.notify(shift and "Taxi: on shift - the next passenger comes by itself" or string.format("Taxi: shift over, $%d today%s", today, ride and " (this fare still counts)" or ""))
end

-- The firm: its cars drive out of sight; the part Rides asks whether it may send one of them to you.
local firm = J.firm{title = "Your taxi firm", price = 5000, hire = 800, takes = 1000, wage = 400, repair = 300, breaks = 8,
  most = function() return rank() >= 5 and 3 or 2 end, may = function() return rank() >= 4 end,
  help = "From rank 4. Your drivers bring takings every day, less their wages and what breaks. The app Rides can send you one of your own cars."}
local function tellFirm() vh.emit("taxi_firm", {open = firm.my.open, drivers = firm.my.drivers}) end
vh.on("taxi_firm_ask", tellFirm)
vh.every(10000, function() if firm.my.open then tellFirm() end end)

J.offers(function()
  local may, why = J.may("car")
  if may and J.points() > 6 then may, why = false, "Too many points on your licence" end
  if may and not inside(myPed()) then why = "Get into a car first" end
  local ok = may and why == nil and not ride
  why = why or ride and "You have a fare already" or nil
  return {{id = "fare", title = "One taxi fare", pay = 170, minutes = 3, need = "A car and a licence with few points", ok = ok, why = why},
          {id = "shift", title = "Taxi shift", pay = 170 * 6, minutes = 20, need = "A car and a licence with few points", ok = ok and not shift, why = why or shift and "You are on shift already" or nil}}
end)
J.take(function(id) if id == "shift" then if not shift then toggleShift() end else request() end end)

local STATES = {pickup = "Pick up the passenger", boarding = "They are getting in", driving = "On the way", running = "Catch them!"}
local page = vh.page("Taxi fares")
page:section("Status")
page:status("Now", function()
  if not ride then return shift and "On shift, waiting for a passenger" or "Free" end
  return STATES[ride.state] or "-"
end)
page:status("Fare", function() return ride and ride.fare and string.format("$%d, destination: %s", ride.fare, ride.place[1]) or "-" end)
page:status("Rank", function() return string.format("%s (%d fares)", RANKS[rank()], fares) end)
page:status("Rating", function() return rated > 0 and string.format("%.1f of 5 stars", stars / rated) or "no rating yet" end)
page:status("The last ten", function() return average() and string.format("%.1f stars%s", average(), average() >= 4.5 and ": 15 % more for every fare" or average() < 3 and ": hardly anybody wants to ride with you" or "") or "too few to say" end)
page:help("From 4.5 every fare pays 15 % more, below 3 hardly anybody comes.")
page:status("Regulars", function()
  local list = {}
  for _, r in ipairs(WHO.REGULARS) do if known[r.id] and known[r.id].rides > 0 then list[#list + 1] = r.name .. " " .. math.min(5, known[r.id].rides) .. "/5" end end
  return #list > 0 and table.concat(list, ", ") or "nobody yet"
end)
page:help("Eight people who come back, look the same and go on with their story: five rides each.")
page:status("Earned", function() return string.format("$%d, this shift $%d", earned, today) end)
page:section("Work")
page:action("Ask for a fare", function() request() end)
page:help("One passenger, close to you. Sit in a car first; one without dents earns 10 % more.")
page:action("Start / end my shift", toggleShift)
page:help("On shift one fare follows the other by itself until you end it.")
page:action("Cancel the fare", function() if ride then finish("Taxi: fare cancelled", 0) else vh.notify("Taxi: no fare") end end)
cfg = page:settings({
  {id = "reach", label = "How far", section = "Settings", options = {REACH[1][1], REACH[2][1], REACH[3][1]}, default = 2,
   was = vh.store.get("far", false) and 3 or 2, help = "How far the passengers want to go."},
  {id = "pay", label = "Pay", min = 25, max = 300, step = 25, default = 100, unit = "%", help = "100 % is $50 plus $1 for every 20 m, more with a higher rank."},
  {id = "time", label = "Time they give you", min = 50, max = 200, step = 10, default = 100, unit = "%"},
  {id = "guests", label = "Special passengers", min = 0, max = 100, step = 10, default = 30, unit = "%",
   help = "How often a special one gets in: a tourist who wants a detour, a star, someone with the police behind them, or someone who runs without paying."},
  {id = "pause", label = "Break between two fares", min = 5, max = 120, step = 5, default = 15, unit = "s"},
  {id = "meter", label = "Show the taxi meter while driving", default = true},
  {id = "reasons", label = "Fares with a reason", default = true, help = "To the airport, a hotel, a hospital, at night to a club or a bar. Some wish for a certain car."},
  {id = "regulars", label = "Regulars", min = 0, max = 100, step = 10, default = 20, unit = "%", help = "How often one of eight people comes who tell you a story over five rides."},
  {id = "pairs", label = "Two passengers, from rank 2", min = 0, max = 100, step = 10, default = 20, unit = "%", help = "Two people, two destinations, 30 % more."},
  {id = "talk", label = "Questions at the wheel", default = true, help = "Short ones, yes or no. A good answer raises the tip, no answer changes nothing."},
  {id = "match", label = "More fares after a match (in testing)", default = true, help = "For 90 minutes after a match, within 1.5 km of the stadium, the next passenger on a shift waits half as long. Needs the part Match day: without it nothing changes."},
  {id = "register", label = "Your register counts (in testing)", default = true, help = "With a crime in your register nobody gets into your taxi, and it says what helps. Needs the part Court or Police Supremacy: without them nothing changes."},
  {id = "way", label = "Police, crashes and storms on the way (in testing)", default = true, help = "While an officer talks to you your time stands still. After a heavy crash they want to get out, or are hurt. A storm brings more fares and better pay. Without a licence the shift ends."},
  {id = "lost", label = "Somebody leaves something in your car (in testing)", default = true, help = "Now and then, after an ordinary fare. The next day they ring and wait where you set them down."},
  {id = "count", label = "Stars count", default = true, help = "A red light or speeding costs a star. The last ten ratings decide what comes: from 4.5 more money, below 3 hardly anybody."},
})
firm.rows(page)
page:section("Keys")
page:key("shift", "Start / end my shift", nil, toggleShift)
page:key("fare", "Ask for a fare", nil, function() request() end)

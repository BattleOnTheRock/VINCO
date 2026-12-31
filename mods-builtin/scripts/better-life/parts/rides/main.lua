-- Rides: a taxi app on the phone. A real cab with a driver comes along the road, you sit in the back, it drives you there.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing. The cab is spawned, so SETTINGS > Labs > experimental
-- spawning must be ON.
--   where to   the waypoint, your homes and clinics (events "places_ask" / "places"), the nearest food, shop, hotel ... of the part
--              Map markers ("place_find" / "place_found")
--   the ride   making > coming > waiting > boarding > riding > out. over() is the one way out of all of them: it takes away the
--              marker, the prompt and the line, gives money back that is owed, and lets the cab and its driver go (vh.release)
--   the money  taken when you sit in the cab. It comes back when the cab fails, and for the way not driven when you get out early, a
--              mission begins or the police come. Not when you threaten the driver or steal the cab. While you ride the fare is written
--              down ("open"): after a death, a load or a crash of the game it is settled as soon as you are back
--   company    whoever is with you ("with") gets in, too: the cab waits up to 12 s for them before you pay, and lets them out at the end
--   a storm    "storm_state": it takes longer and costs more, and in a hurricane nobody drives
--   no way     a cab that cannot reach you (a divided road) asks: it waits where it stands, and you walk, a fifth cheaper
--   the driver remembers you (last goal, tip, trouble) and rates you. On the way you can ask for another pace or another goal
--   per person last rides, drivers and your rating are kept for Jason and for Lucia
-- Other mods:  vh.emit("ride_ask", {name = "...", x = 1, y = 2, z = 3})   a cab to there; the player is asked first, with the price
--              "ride" {state = "ordered", "riding", "done" or "off", name = "..."}   what became of it
--              who = "Rosa" in it: the cab drives that person, you only pay
--              "ride_for" {name = "...", home = true}   somebody you sent a cab is home
--   Hears "taxi_firm" of Taxi fares (your own cars drive you for half the price), "known", "contacts" and "with" (whom a cab could be
--   for, who sits beside you), and tells "stage_people" how many people of the shared three it uses.
--   It is also a number in Contacts ("contacts_ask", "contact_call"; see the part Phone apps).
-- HEADINGS: the game's are radians, vh.road_near gives degrees. road() below is the only place that turns one into the other.
-- The drive task's arguments (style in the seventh place, speed and style given once more after it) are those
-- that worked in the game; the taxi look of two cars is a preset of the game.

local ID = "rides"
local n = vh.native
local function signs(model)  -- five of them: the hash of a car's own part is the hash of its name
  local all = {}
  for i = 1, 5 do all[i] = vh.joaat(model .. "_sign_taxi_cv_0" .. i) end
  return all
end
-- speed in m/s; the price is base + per * metres of road. kit: the taxi signs of that model, its own parts
local CLASSES = {
  {id = "cab", name = "Cab", about = "A plain city cab", speed = 14, base = 10, per = 0.010, cars = {"stanierg2", "minivan"}, drivers = {"s_m_x_aa_taxidriver_00"},
   kit = {stanierg2 = signs("stanierg2"), minivan = signs("minivan")}},
  {id = "comfort", name = "Comfort", about = "A newer saloon, a bit faster", speed = 17, base = 20, per = 0.018, cars = {"tailgater2", "vstr"}},
  {id = "luxury", name = "Luxury", about = "The big saloon, the fastest", speed = 20, base = 60, per = 0.040, cars = {"schafters", "tailgater2"}},
}
-- for boxes and furniture, on the page of a home only
local MOVING = {id = "moving", name = "Moving van", about = "Room for boxes, slow and careful", speed = 12, base = 40, per = 0.030, cars = {"burrito", "rumpo", "speedo"}}
local DRIVERS = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_m_y_aa_streetwear_casual_mixed_mid_00", "s_m_x_aa_taxidriver_00"}
-- Who drives, what they talk about, and two short questions. fit: the answer they like; without it they like both.
local PEOPLE = {
  {name = "Marta", say = "Thirty years at the wheel. I know every pothole here by its first name.", talks = {{ask = "Do you drive yourself, too?", a = "Every day", b = "Rarely"}, {ask = "Do you want the window open?", a = "Yes, please", b = "Leave it"}}},
  {name = "Reggie", say = "My team lost again last night. I do not want to talk about it. The goalkeeper!", talks = {{ask = "Do you follow the game?", a = "Of course", b = "Not really", fit = "yes"}, {ask = "Will we win on Saturday?", a = "For sure", b = "Never", fit = "yes"}}},
  {name = "Ines", say = "I write songs at the red lights. This town gives me a lot of time.", talks = {{ask = "Does love rhyme with traffic?", a = "It does", b = "Not at all", fit = "yes"}, {ask = "Shall I hum it for you?", a = "Please", b = "Another time", fit = "yes"}}},
  {name = "Otis", say = "I grow tomatoes on the roof. Everybody laughs, until they taste one.", talks = {{ask = "Do you grow anything?", a = "I try", b = "It all dies"}, {ask = "Do you want one for the way?", a = "Gladly", b = "No, thanks", fit = "yes"}}},
  {name = "Paulo", say = "My son starts school today. I have cleaned this car three times this morning.", talks = {{ask = "Were you good at school?", a = "The best", b = "The worst"}, {ask = "Will he be all right?", a = "He will", b = "Who knows", fit = "yes"}}},
  {name = "Dee", say = "I do not talk much. That was a lot already.", talks = {{ask = "Is the silence all right?", a = "Very much", b = "A bit odd", fit = "yes"}, {ask = "Warm enough?", a = "Yes", b = "No"}}},
  {name = "Samir", say = "At night I study the stars, by day I look for a place to park. The stars are easier.", talks = {{ask = "Have you ever seen a falling star?", a = "Once", b = "Never"}, {ask = "Did you make a wish?", a = "I did", b = "I forgot"}}},
  {name = "Wanda", say = "I have been married four times. Twice to the same man.", talks = {{ask = "Would you do it twice?", a = "Why not", b = "Certainly not"}, {ask = "Is there somebody at home?", a = "Yes", b = "Just me"}}},
  {name = "Lenny", say = "There is a pelican that steals my lunch. Always the same one. He knows my car.", talks = {{ask = "Do you believe me?", a = "Every word", b = "Not a word", fit = "yes"}, {ask = "Shall I give him a name?", a = "You must", b = "Better not", fit = "yes"}}},
  {name = "Yara", say = "I used to drive races. Now I drive people. The people complain more.", talks = {{ask = "Do you like it fast?", a = "I do", b = "Not today"}, {ask = "Shall I tell you how I crashed?", a = "Go on", b = "Please do not", fit = "yes"}}},
}
local KINDS = {{"food", "Food and drink"}, {"shop", "Shops"}, {"fun", "Going out"}, {"hotel", "Hotels"}, {"transport", "Transport"}, {"service", "Services"}}
local TIPS = {0, 5, 10, 20, 50}
local STYLE = 786603                             -- careful: follows the traffic rules
local EMPTY = 1074528293                         -- on the way to you. By the rules it drove away from you first and came late (2026-12-24, 283 and 313 m away
                                                 -- after half a minute); ambulances, patrol cars and fire engines drive like this and came straight
local THERE = 15                                 -- metres from the goal: as near as the drive task goes, that is there
local PASSES = 35                                -- a cab that comes this close to you and drives on is on the other side of a divided road
local ROUND = 1.3                                -- the road is longer than the straight line
local SPAWNS = "Is SETTINGS > Labs > experimental spawning ON?"

local cfg
local S                                          -- stage.lua, the same file in every mod: here for S.approach
do
  local text = vh.has("read_file") and vh.read_file("stage.lua")
  if text then S = load(text, "=stage")()(vh, ID) end
end
local ride                                       -- {state, goal, class, price, me, car, driver, who, pick, drop, ...}
local timer, payTimer
local rides = vh.store.get("rides", {})          -- the last five: {name, x, y, z, class, price, who, stars}
-- Money that has to go back to you and could not yet (a full wallet): a sum for each of the two in "owed_by" {jason, lucia, you}.
-- Until 1.1 it was one sum for both ("owed") and one name ("owed_for"): with two full wallets the rest of one could reach the other.
-- The old sum is not moved: it stays under its key and is worked off as before, so nothing is lost or doubled, whichever version runs.
local owed = vh.store.get("owed", 0)
local owedBy = vh.store.get("owed_by", nil)
local good = vh.store.get("good", {})             -- a driver's name -> rides that went well
local regular = vh.store.get("regular", false)   -- the name of your own driver, after three of them
local shared = vh.store.get("shared", false) == true      -- somebody else sits in the cab, too
local firm, others, company, known = {}, {}, {}, {}       -- of other mods: your taxi firm, people on the stage, who is with you, whom you know
local sent = {}                                  -- cabs for somebody else, on their way
local crowd = {}                                 -- who tells "with" -> {seats, name, at}: who gets into the cab with you
local WAIT = 12000                               -- so long the cab waits for them once you sit in it
local storm                                      -- of Storm season: {level, at, with}
local banned = 0                                 -- until then nobody comes: you took a cab
local open = vh.store.get("open", nil)           -- the fare of the ride that runs, until it is over: {sum, at (minute), who}
local owedFor = vh.store.get("owed_for", nil)    -- whose money that is
local lives = load(vh.read_file("whose.lua"), "=whose")()(vh)      -- who is played, and what the store keeps for each of the two
local met, rating = {}, {stars = 5, n = 0}       -- driver's name -> {n, day, goal, tip, bad}; what the drivers think of you
local places, found, asked, picks = {}, {}, {}, {}   -- of other mods; kind -> list; when asked; goal by its path
local stars, tip = 5, 1                          -- on the rating page

-- ---------------------------------------------------------------------------------------------------- small things
local function ent(e) return e ~= nil and e ~= 0 and e or nil end
local function me() return ent(n("PLAYER::PLAYER_PED_ID")) end
local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) end
local function alive(e) return there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function speed(e) return n("ENTITY::GET_ENTITY_SPEED", e) or 0 end
local function carOf(p) return ent(n("PED::GET_VEHICLE_PED_IS_USING", p, false)) end
local function inSeat(car, seat) return ent(n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, seat)) end
local function wanted(p) return (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) > 0 end
local function mission() return vh.has("mission") and vh.mission() == true end
local function try(name, ...) return pcall(n, name, ...) end   -- something nice to have: this build may lack it
local function log(...) vh.log("rides: " .. string.format(...)) end
local function say(text) vh.notify("Rides: " .. text) end
local function sits(r, p)                        -- you, on one of the passengers' seats
  for seat = 2, 0, -1 do if inSeat(r.car, seat) == p then return seat end end
end
local function distText(d)
  if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function timeText(s) return s < 90 and string.format("%d s", math.ceil(s / 10) * 10) or string.format("%d min", math.floor(s / 60 + 0.5)) end
-- A storm over the city, or nil. It ends with "over", when Storm season is switched off, and at the latest an hour after its last word.
local function stormy()
  if storm and (vh.ticks() - storm.at > 3600000 or storm.with and not vh.better.running("storm")) then storm = nil end
  return cfg.storm ~= false and storm or nil
end
local function surge()                            -- what the hour and the weather add; -> factor, why
  if cfg.surge == false then return 1 end
  if stormy() then return 1.75, "There is a storm: 75 % more, and it takes longer." end
  local h = n("CLOCK::GET_CLOCK_HOURS")
  local ok, rain = try("MISC::GET_RAIN_LEVEL")
  rain = ok and (tonumber(rain) or 0) > 0.3
  local rush = h >= 7 and h < 9 or h >= 16 and h < 19
  if rain and rush then return 1.5, "It rains and it is the rush hour: 50 % more." end
  if rain then return 1.25, "It rains: 25 % more." end
  if rush then return 1.2, "It is the rush hour: 20 % more." end
  return 1
end
local function mine_() return firm.open and (firm.drivers or 0) > 0 and vh.ticks() - firm.at < 30000 end      -- your own taxi firm
local function alone() for _, c in pairs(company) do if c > 0 then return false end end return true end
local function sharing() return shared and alone() end
local function priceOf(class, from, goal)
  local by = surge() * (mine_() and 0.5 or 1) * (regular and 0.9 or 1) * (sharing() and 0.7 or 1) * (rating.n >= 3 and rating.stars < 3.2 and 1.1 or 1)
  return math.max(1, math.floor((class.base + flat(from, goal) * ROUND * class.per) * cfg.price / 100 * by))
end
local function personOf(name) for _, d in ipairs(PEOPLE) do if d.name == name then return d end end end
local function whoComes()                        -- your own driver; else one you got on with comes more often
  if personOf(regular) then return personOf(regular) end
  local list = {}
  for _, d in ipairs(PEOPLE) do for _ = 1, 1 + 6 * (tonumber(good[d.name]) or 0) do list[#list + 1] = d end end
  return list[math.random(#list)]
end
local function who() if not me() then return nil end return lives.look() end      -- right now; lives.now() is what the lists were loaded for
local function minute() return S and S.minute() or 0 end
local function today() return S and S.day() or 0 end
local function saveDrivers()
  lives.set("good", good); lives.set("regular", regular); vh.store.set("shared", shared)
  lives.set("met", met); lives.set("rating", rating)
end
local function judged(stars_)                    -- the driver rates you, too. The last twenty count
  rating.n = math.min(20, rating.n + 1)
  rating.stars = rating.stars + (stars_ - rating.stars) / rating.n
end
local function wentWell(name)
  if regular or not personOf(name) then return end
  good[name] = (tonumber(good[name]) or 0) + 1
  if good[name] >= 3 then
    regular = name
    say(name .. " drives you from now on, 10 % cheaper")
    -- In testing: with the part Friends, your own driver offers their number, once. Friends answers "friend_added".
    local m = met[name]
    if cfg and cfg.friend and type(m) == "table" and math.type(m.model) == "integer" and not m.asked and vh.better ~= nil and vh.better.running("friends") == true and not mission() then
      m.asked = true
      local model = string.format("0x%X", m.model)
      vh.after(2500, function()
        vh.call{name = name, text = "Three good rides with you. Here is my number, for the days I do not drive", yes = "Take the number", no = "No, thanks", seconds = 25,
          on_answer = function(id) if id == "yes" then vh.emit("friend_add", {name = name, model = model, who = "rides:" .. name}) end end}
      end)
    end
  end
  saveDrivers()
end
vh.on("friend_added", function(_, v)             -- Friends says nothing when the list is full
  if type(v) == "table" and type(v.who) == "string" and v.who:sub(1, 6) == "rides:" and v.ok ~= true then say(v.who:sub(7) .. " keeps the number for now: you have six friends already") end
end)
local function short(t, most)                    -- cut, but never through the middle of a letter
  return #t <= most and t or (t:sub(1, most):gsub("[\xC0-\xFF][\x80-\xBF]*$", ""))
end
local function lasts(r, key, so, now, ms)        -- true once it has been so for that long: seats are empty for a moment while people move
  if not so then r[key] = nil return false end
  r[key] = r[key] or now
  return now - r[key] >= ms
end
local function saveRides() lives.set("rides", rides) end
local function badge() if vh.has("phone_badge") then vh.phone_badge("app", rides[1] and rides[1].fresh and 1 or 0) end end
local function tell(state, r) vh.emit("ride", {state = state, name = r.goal.name}) end

-- The road nearest to a point, with its way in RADIANS. The map knows no heights, so your own height is tried as well.
local function road(p, most)
  local best, way, near
  local mine = me()
  for _, z in ipairs({p.z or 0, mine and pos(mine).z or 0}) do
    local r, degrees = vh.road_near({x = p.x, y = p.y, z = z})
    local d = r and flat(r, p)
    if d and d <= most and (not near or d < near) then best, way, near = {x = r.x, y = r.y, z = r.z}, math.rad(degrees or 0), d end
  end
  return best, way
end
-- In the country there may be one road only, and the ring above misses it (2026-12-22, Sweetbay Rd: "no road near you", standing on it).
-- So look further round, nearer and farther, and take what comes closest to the right distance, out of sight if possible.
local function wider(p, near, far)
  local best, bestWay, bestSeen, score, found, least, most = nil, nil, true, 1e9, 0, 1e9, 0
  for _, d in ipairs({(near + far) / 2, far, near, near * 0.7, near * 0.45}) do
    for k = 0, 11 do
      local a = k * math.pi / 6
      local r, way = road({x = p.x - math.sin(a) * d, y = p.y + math.cos(a) * d, z = p.z}, 1e9)
      local away = r and flat(r, p)
      if away then
        found, least, most = found + 1, math.min(least, away), math.max(most, away)
        if away >= near * 0.4 and away <= far * 1.6 and math.abs(r.z - p.z) < 40 then
          local sees = vh.has("world_to_screen") and vh.world_to_screen(r.x, r.y, r.z + 1) and true or false
          local s = math.abs(away - (near + far) / 2) + (sees and 60 or 0)
          if s < score then best, bestWay, bestSeen, score = r, way, sees, s end
        end
      end
    end
  end
  log("roads round here: %d of 60 looks find one, %.0f to %.0f m away; taken: %s", found, found > 0 and least or 0, most, best and string.format("%.0f m", flat(best, p)) or "none")
  return best, bestWay, bestSeen
end
-- A road between two distances from p, behind the camera first: a cab should not appear before your eyes.
local function spot(p, near, far)
  local cam = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
  local back, seen, seenWay = (cam and cam.z or 0) + math.pi, nil, nil
  for _, turn in ipairs({0, 0.5, -0.5, 1, -1, 1.6, -1.6, 2.3, -2.3, math.pi}) do
    local a, d = back + turn, (near + far) / 2
    local r, way = road({x = p.x - math.sin(a) * d, y = p.y + math.cos(a) * d, z = p.z}, (far - near) / 2 + 20)
    local away = r and flat(r, p)
    if away and away >= near and away <= far and math.abs(r.z - p.z) < 40 then
      if not (vh.has("world_to_screen") and vh.world_to_screen(r.x, r.y, r.z + 1)) then return r, way, false end
      if not seen then seen, seenWay = r, way end
    end
  end
  if seen then return seen, seenWay, true end
  return wider(p, near, far)
end
-- The road next to you whose lane runs that way. A cab on the other half of a divided road stops over there: your side is a turn
-- further on for it, and that is how it got lost.
local function overThere(p, way)
  local best, nearest
  for _, d in ipairs({12, 25, 40}) do
    for k = 0, 7 do
      local a = k * math.pi / 4
      local at, own = road({x = p.x + math.sin(a) * d, y = p.y + math.cos(a) * d, z = p.z}, 40)
      local away = at and flat(at, p)
      if away and away < 55 and (not nearest or away < nearest) and math.abs(at.z - p.z) < 12 and math.cos(own - way) > 0.5 then best, nearest = at, away end
    end
  end
  return best
end
-- Where the cab begins. Its lane has to lead to you: in the game on 2026-12-24 (US-82 under a bridge) it stood 156 m away on a lane
-- that leads off, and never came. The second try takes the other half, unless you are somewhere else by now.
-- Without stage.lua (the test outside the game) it is the ring of spot().
local function begins(r, p, near, far)
  if not S then return spot(p, near, far) end
  local last = r.how and flat(r.how.from, p) < 300 and r.how or nil
  local at, way, seen, how = S.approach(p, near, far, last)
  if not at then return nil end
  how.from, r.how = p, how
  r.pick = how.half < -0.5 and overThere(p, way) or road(p, 80) or r.pick
  return at, way, seen
end

-- ---------------------------------------------------------------------------------------------------- money back
local function owedInAll() local sum = owed for _, v in pairs(owedBy) do sum = sum + v end return sum end
local function payBack()                         -- the game books one after the other, and a full wallet takes nothing: until it is through
  if owedInAll() <= 0 then
    if payTimer then vh.cancel(payTimer); payTimer = nil end
    return
  end
  local w = who()
  local old = owed > 0 and (not owedFor or owedFor == w)      -- of a store before 1.1: to whom it was noted for, else to whoever is played
  local from = w and (owedBy[w] > 0 and w or owedBy.any > 0 and "any") or nil
  if not w or not old and not from then           -- the other one paid it, and gets it
    payTimer = payTimer or vh.every(10000, payBack)
    return
  end
  local part = math.min(old and owed or owedBy[from], 5000)
  local ok, why = vh.cash_add(part)
  if ok then
    if old then owed = owed - part; vh.store.set("owed", owed)
    else owedBy[from] = owedBy[from] - part; vh.store.set("owed_by", owedBy) end
    vh.emit("untaxed", {from = ID, amount = part, what = "a fare, money back", t = minute()})
    vh.note{kind = "receipt", title = "Rides", text = "Your money is back", amount = "+ $" .. part}
  end
  log("pay back $%d: %s, $%d still owed", part, ok and "ok" or tostring(why), owedInAll())
  if owedInAll() > 0 and not payTimer then payTimer = vh.every(10000, payBack) end
end
local function giveBack(sum)
  if sum <= 0 then return end
  local w = who() or "any"                        -- nobody there just now: to whoever is played next, as before
  owedBy[w] = owedBy[w] + sum
  vh.store.set("owed_by", owedBy)
  payBack()
end

-- ---------------------------------------------------------------------------------------------------- the cab
local function top(r) return r.class.speed * (r.pace or 1) * (stormy() and 0.75 or 1) end
local function drive(r, to)
  r.to, r.slow, r.held = to, false, false
  local style = (r.state == "riding" or to == r.drop) and STYLE or EMPTY
  n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", r.driver, r.car, {x = to.x, y = to.y, z = to.z}, top(r), 1, 0, style, 6.0, -1.0)
  try("TASK::SET_DRIVE_TASK_DRIVING_STYLE", r.driver, style)
  try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", r.driver, top(r))
  r.taskAt = vh.ticks()
end
local function slowDown(r)                       -- the last metres
  if not r.slow then r.slow = true; try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", r.driver, 7.0) end
end
local function hold(r)                           -- stands, and stays
  if not r.held then r.held, r.heldAt = true, vh.ticks(); n("TASK::CLEAR_PED_TASKS", r.driver, false, false) end
  if speed(r.car) > 0.3 then n("VEHICLE::BRING_VEHICLE_TO_HALT", r.car, 5.0, 2, false, false) end
end
local function put(r, at, way)                   -- the car (and who sits in it) onto that piece of road
  n("ENTITY::SET_ENTITY_COORDS", r.car, {x = at.x, y = at.y, z = at.z + 0.5}, false, false, false, false, -1.0)
  n("ENTITY::SET_ENTITY_HEADING", r.car, way)
  n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", r.car, true, 0, false)
end
-- The game's own taxi looks take the whole body off the car, and it does not come back with its parts (seen twice in the game on
-- 2026-12-22: wheels, people and a roof sign). So a cab is the whole car with one of its own roof signs.
local function sign(car, part)
  if not vh.add_part or not vh.add_part(car, part) then return "refused" end
  for _ = 1, 15 do                               -- the game puts it on over the next frames
    vh.wait(100)
    if not there(car) then return "the car is gone" end
    for _, id in ipairs(vh.vehicle_parts(car) or {}) do if id == part then return string.format("%08X on the roof", part) end end
  end
  return string.format("%08X not on", part)
end
local function thaw(r)                           -- broken off in the middle of a skip: back onto the road it came from
  if r.frozen and there(r.car) then
    put(r, r.from, r.fromWay)
    n("ENTITY::FREEZE_ENTITY_POSITION", r.car, false)
  end
  r.frozen = false
end
-- Moved far, the ground has to be loaded before the cab is let go, or it falls through the world. False: the ride is over, or
-- the cab is gone. After 6 s it goes on all the same.
local function ground(r)
  local from = vh.ticks()
  repeat
    try("STREAMING::REQUEST_COLLISION_AT_COORD", pos(r.car))
    vh.wait(200)
    if ride ~= r or not there(r.car) then return false end
    local ok, loaded = try("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", r.car)
    if not ok or loaded == true then return true end
  until vh.ticks() - from > 6000
  log("the ground did not load within 6 s")
  return true
end
local function forget(r) r.best, r.bestAt, r.stood, r.closest = nil, nil, nil, nil end
local function passes(r, d)                      -- it was this near and drives away again: it will not come nearer
  if d < PASSES and (not r.closest or d < r.closest) then r.closest = d end
  return r.closest ~= nil and d > r.closest + 3 and d < PASSES + 15
end
-- true: it does not get through. Standing too long (30 s on the way to you, 90 s with you in it: a red light took more than 30 s
-- in the game on 2026-12-22) or too long without coming 10 m closer: 40 s on the way to you, 4 minutes with you.
local function stuck(r, left, now, most, stand)    -- most: so long without getting nearer; stand: so long without moving
  if not r.best or left < r.best - 10 then r.best, r.bestAt = left, now end
  if speed(r.car) > 1 then r.stood = nil else r.stood = r.stood or now end
  if r.stood and now - r.stood > 10000 and now - r.taskAt > 10000 then drive(r, r.to) end
  return r.stood ~= nil and now - r.stood > (stand or 30000) or now - r.bestAt > (most or 75000)
end
local function closePanels(r)
  for _, k in ipairs({"prompt", "call", "talk"}) do if r[k] then vh.note_close(r[k]); r[k] = nil end end
end
local function letSecond(r)                      -- the other passenger is done with us
  local s = r.second
  if not s then return end
  r.second = nil
  if alive(s) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", s, false)
    if carOf(s) then n("TASK::TASK_LEAVE_ANY_VEHICLE", s, 0, 0) else n("TASK::TASK_WANDER_STANDARD", s, 10.0, 0) end
  end
  vh.release(s)
end
local function mark(r, make, label)
  if r.mark then vh.marker_remove(r.mark) end
  r.mark = make and make() or nil
  if r.mark then vh.marker_colour(r.mark, "yellow"); vh.marker_name(r.mark, label) end
end
-- The end, whatever it was. back: the money that comes back; flee: the driver runs instead of driving on.
local function over(text, back, flee)
  local r = ride
  if not r then return end
  ride = nil
  if timer then vh.cancel(timer); timer = nil end
  closePanels(r)
  mark(r)
  vh.task_line("ride")
  if r.dark then vh.dim(0, 500) end
  thaw(r)
  if alive(r.driver) then
    local p = me()
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", r.driver, false)
    if flee and p then
      local d = r.driver
      if carOf(d) then n("TASK::TASK_LEAVE_ANY_VEHICLE", d, 0, 0) end
      vh.after(carOf(d) and 2500 or 0, function() if alive(d) then n("TASK::TASK_FLEE_PED", d, me() or p, 0, 0) end end)
    elseif there(r.car) and inSeat(r.car, -1) == r.driver then
      if p and sits(r, p) then hold(r) else n("TASK::TASK_VEHICLE_DRIVE_WANDER", r.driver, r.car, 12.0, STYLE, false) end
    else n("TASK::TASK_WANDER_STANDARD", r.driver, 10.0, 0) end
  end
  letSecond(r)
  if r.driver then vh.release(r.driver) end
  if r.car then vh.release(r.car) end
  log("over in state %s: %s, back $%d", r.state, text or "-", back or 0)
  if text then say(text) end
  if not r.later and open then open = nil; vh.store.set("open", nil) end
  if r.bad and r.person and not r.free then       -- they tell each other
    judged(1)
    local m = met[r.person.name] or {n = 0}
    m.bad, m.day, met[r.person.name] = true, today(), m
    if regular == r.person.name then regular = false; say(r.person.name .. " does not drive you any more") end
    good[r.person.name] = nil
    saveDrivers()
  end
  giveBack(math.floor(back or 0))
  tell(r.done and "done" or "off", r)
end
local function rest(r)                           -- what the way not driven was worth; the base stays with the driver
  if not r.paid or not r.len or not there(r.car) then return r.paid or 0 end
  return math.floor(math.max(0, r.paid - r.class.base) * math.min(1, flat(pos(r.car), r.drop) / math.max(1, r.len)))
end
local quietSince, settleTimer
local function settle()                          -- every five seconds while there is something to settle
  if not open and settleTimer then vh.cancel(settleTimer); settleTimer = nil return end
  local p = me()
  if not open or ride or not p or vh.paused and vh.paused() or n("ENTITY::IS_ENTITY_DEAD", p) or mission() then quietSince = nil return end
  quietSince = quietSince or vh.ticks()
  if vh.ticks() - quietSince < 5000 or open.who ~= who() then return end
  local o = open
  open = nil
  vh.store.set("open", nil)
  if minute() < o.at then return log("the save is older than the fare: it was never paid") end
  if o.sum > 0 then say("your last ride was cut short. $" .. o.sum .. " of the fare come back") end
  giveBack(o.sum)
end
-- It ends, and nobody can be paid now: you died, a save was loaded, somebody else is played. The fare is settled when you are back.
local function broken()
  local r = ride
  if not r then return end
  if open and r.paid and r.paid > 0 then
    r.later = true
    open.sum = r.state == "out" and (r.back or 0) or rest(r)
    if open.sum < 1 then open = nil end
    vh.store.set("open", open)
  end
  over()
  if open and not settleTimer then settleTimer = vh.every(5000, settle) end
end
local function letOut(r, text, back)             -- stop, open the door; over() comes once you are out
  closePanels(r)
  r.state, r.since, r.text, r.back, r.held, r.leaves, r.nextLeave = "out", vh.ticks(), text, back or 0, false, 0, 0
  hold(r)
end
local function arrived(r)
  r.done = true
  if not r.free then
    if r.person then
      local m, given = met[r.person.name] or {n = 0}, r.slowly and 4 or 5
      m.n, m.day, m.goal, m.bad, met[r.person.name] = (tonumber(m.n) or 0) + 1, today(), r.goal.name, nil, m
      m.model = r.model or m.model
      judged(given)
      r.given = given
      saveDrivers()
    end
    table.insert(rides, 1, {name = r.goal.name, x = r.goal.x, y = r.goal.y, z = r.goal.z, class = r.class.id, price = r.price, who = r.who, fresh = true, liked = r.liked})
    if rides[2] then rides[2].fresh = nil end
    while #rides > 5 do table.remove(rides) end
    saveRides(); badge()
  end
  local walk = flat(pos(r.car), r.goal)
  log("arrived %.0f m from the goal", walk)
  letOut(r, (walk > 60 and "No road goes closer, the rest is on foot: " or "Here we are: ") .. r.goal.name)
end

-- ---------------------------------------------------------------------------------------------------- on the way
-- The clock moves on by whole minutes, as in the part Home and sleep.
local function passTime(minutes)
  local before = n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
  local want = (before + minutes) % 1440
  n("CLOCK::ADD_TO_CLOCK_TIME", minutes // 60, minutes % 60, 0)
  local off = (n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES") - want) % 1440
  if off > 3 and off < 1437 then n("CLOCK::SET_CLOCK_TIME", want // 60, want % 60, 0, false) end
end
-- Moving in the dark: step() leaves the ride alone meanwhile. If that breaks off (the cab is gone, an error of the game), step()
-- takes over again after half a minute at the latest, so that you never stay in the dark.
local function busy(r, on) r.busy, r.busyAt = on, vh.ticks() end
local function dark(r, on, text)
  r.dark = on
  if on then vh.dim(1, 700, text); vh.wait(900) else vh.dim(0, 800) end
end
local function skip()
  local r = ride
  if not r or r.state ~= "riding" or r.busy then return end
  if r.noSkip then return say("the way there can't be skipped, the cab drives on") end
  busy(r, true)
  closePanels(r)
  vh.task_line("ride")
  vh.after(0, function()
    dark(r, true, "On the way ...")
    if ride ~= r then return end
    if not there(r.car) then return busy(r, false) end       -- step() ends the ride
    local left = flat(pos(r.car), r.drop)
    r.from, r.fromWay = pos(r.car), n("ENTITY::GET_ENTITY_HEADING", r.car)
    -- The city there has to load first: held in the air until a road is known, and back again when there is none.
    if r.second then vh.delete(r.second); r.second = nil end      -- got out on the way, in the dark
    n("ENTITY::FREEZE_ENTITY_POSITION", r.car, true)
    r.frozen = true
    n("ENTITY::SET_ENTITY_COORDS", r.car, {x = r.drop.x, y = r.drop.y, z = r.drop.z + 1.0}, false, false, false, false, -1.0)
    local at, atWay
    for i = 1, 8 do
      vh.wait(600)
      if ride ~= r then return end
      if not there(r.car) then return busy(r, false) end
      if i > 1 then at, atWay = road(r.goal, 150) end
      if at then break end
    end
    put(r, at or r.from, at and atWay or r.fromWay)
    if not ground(r) then if ride == r then busy(r, false) end return end
    put(r, at or r.from, at and atWay or r.fromWay)          -- now that the road is there to stand on
    n("ENTITY::FREEZE_ENTITY_POSITION", r.car, false)
    r.frozen = false
    if at and cfg.clock then passTime(math.floor(math.max(2, math.min(120, left * ROUND / 200)))) end
    vh.wait(700)
    if ride ~= r then return end
    local p = me()
    if p and not sits(r, p) then n("PED::SET_PED_INTO_VEHICLE", p, r.car, r.seat or 2) end
    dark(r, false)
    busy(r, false)
    log("skip: %.0f m, road %s, still in the cab %s", left, at and "found" or "NOT found", tostring(p ~= nil and sits(r, p) ~= nil))
    if at then r.drop = at; return arrived(r) end
    r.noSkip = true
    forget(r)
    drive(r, r.drop)
    say("no road was found there, the cab drives on")
  end)
end
local function getOut()
  local r = ride
  if r and r.state == "riding" and not r.busy then letOut(r, "You got out early", rest(r)) end
end
-- Another pace, asked for on the phone. The careful style stays.
local function setPace(by, words)
  local r = ride
  if not r or r.state ~= "riding" or r.busy then return end
  r.pace = by
  if not r.slow and not r.held then try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", r.driver, top(r)) end
  say(r.who .. ": " .. words)
end
-- To the waypoint you have set meanwhile. Farther costs the difference, nearer gives it back.
local function detour(r, w)                      -- -> how much more (or less) it is, or nil and why not
  if r.busy then return nil, "One moment" end
  if r.free then return nil, "Not on the test ride" end
  if r.second then return nil, "Not on a shared ride" end
  if flat(w, r.goal) < 100 then return nil, "You are on your way there" end
  if flat(w, pos(r.car)) < 100 then return nil, "You are nearly there" end
  local by = (flat(pos(r.car), w) - flat(pos(r.car), r.drop)) * ROUND * r.class.per * cfg.price / 100
  by = by >= 0 and math.ceil(by) or -math.min(math.floor(-by), rest(r))
  if by > 0 and (vh.cash() or 0) < by then return nil, "Not enough in your wallet" end
  return by
end
local function changeGoal(w)
  local r = ride
  if not r or r.state ~= "riding" then return end
  local by, why = detour(r, w)
  if not by then return say(why) end
  if by > 0 then
    local ok, no = vh.cash_take(by)
    if not ok then return say("the way was not paid - " .. tostring(no)) end
    vh.emit("expense", {from = ID, what = "a longer ride", sum = by, kind = "way", t = minute()})
  end
  r.paid, r.price = r.paid + by, r.price + by
  if open then open.sum = r.paid; vh.store.set("open", open) end
  r.goal = {name = w.name, x = w.x, y = w.y, z = w.z}
  local at = road(r.goal, 150)
  r.drop, r.rough = at or {x = w.x, y = w.y, z = w.z or pos(r.car).z}, at == nil
  r.len, r.nearer, r.noSkip, r.far = math.max(1, flat(pos(r.car), r.drop)), nil, nil, nil
  mark(r, function() return vh.marker_add(r.drop, "objective") end, "Rides: " .. r.goal.name)
  forget(r)
  drive(r, r.drop)
  log("another goal: %.0f m, $%d", r.len, by)
  say(r.who .. ": all right, " .. (by > 0 and "that is $" .. by .. " more" or by < 0 and "$" .. -by .. " come back" or "the same price"))
  if by < 0 then giveBack(-by) end
end
local function offer(r)                          -- the menu shows one prompt at a time, so one key asks for both
  if r.prompt or r.call then return end
  r.prompt = vh.prompt{text = "Skip the ride or get out", on_use = function()
    if ride ~= r or r.state ~= "riding" or r.busy then return end
    closePanels(r)
    r.call = vh.call{name = r.who, ped = type(r.driver) == "userdata" and r.driver or nil, text = "What would you like?", yes = "Skip the ride", no = "Get out here", seconds = 12,
      on_answer = function(id)
        r.call = nil
        if ride ~= r then return end
        if id == "yes" then skip() elseif id == "no" then getOut() end
      end}
  end}
end
-- What the driver says, and two short questions: yes and no only, and no answer is fine.
local function chat(r, now)
  local d = r.person
  if r.talk and now - r.talkAt > 13000 then vh.note_close(r.talk); r.talk = nil end
  if r.free or cfg.talk == false or not d or r.busy or r.call or r.talk then return end
  local t = now - r.since
  if not r.said and t > 6000 then
    r.said = true
    return vh.note{kind = "info", title = d.name, text = r.hello or r.again and "You again! Good. Sit down, I know the way." or d.say, seconds = 10}
  end
  local i = (r.asked or 0) + 1
  local q = d.talks[i]
  if not q or t < 20000 + (i - 1) * 25000 or flat(pos(r.car), r.drop) < 250 then return end
  r.asked, r.talkAt = i, now
  local function on(id)
    r.talk = nil
    if ride ~= r or id ~= "yes" and id ~= "no" then return end
    if not q.fit or q.fit == id then r.liked = (r.liked or 0) + 1 end
  end
  r.talk = vh.call{name = d.name, ped = type(r.driver) == "userdata" and r.driver or nil, text = q.ask, yes = q.a, no = q.b, seconds = 12, on_answer = on}      -- the driver: no call on the phone
end
-- The shared ride: half way the other passenger gets out. -> true while the cab stands for that
local function dropSecond(r, now, d)
  if r.second and not alive(r.second) then letSecond(r) end
  if not r.second or d > r.len * 0.5 and not r.secondAt then return false end
  hold(r)
  if not r.secondAt then
    r.secondAt = now
    say("Somebody gets out here, one moment")
  end
  if speed(r.car) < 1 and not r.secondOut then r.secondOut = now; n("TASK::TASK_LEAVE_ANY_VEHICLE", r.second, 0, 0) end
  if now - r.secondAt < 12000 and (not r.secondOut or now - r.secondOut < 3500 or carOf(r.second)) then return true end
  letSecond(r)
  forget(r)
  drive(r, r.drop)
  return false
end
-- Stuck with you in it: once onto the road a bit further on, in the dark.
local function onwards(r)
  local here, left = pos(r.car), flat(pos(r.car), r.drop)
  for _, d in ipairs({60, 100, 150, -60, -100, -150}) do      -- first where the lane leads to the goal, then any
    local any = d < 0
    d = math.abs(d)
    local at, way = road({x = here.x + (r.drop.x - here.x) * math.min(1, d / left), y = here.y + (r.drop.y - here.y) * math.min(1, d / left), z = here.z}, 50)
    if at and flat(at, r.drop) < left - 20 and (any or math.cos(way) * (r.drop.y - at.y) - math.sin(way) * (r.drop.x - at.x) > 0) then
      busy(r, true)
      vh.after(0, function()
        dark(r, true, "The driver finds another way ...")
        if ride ~= r then return end
        if there(r.car) then
          r.from, r.fromWay, r.frozen = here, n("ENTITY::GET_ENTITY_HEADING", r.car), true
          n("ENTITY::FREEZE_ENTITY_POSITION", r.car, true)
          put(r, at, way)
        end
        if not there(r.car) or not ground(r) then if ride == r then busy(r, false) end return end
        put(r, at, way)
        n("ENTITY::FREEZE_ENTITY_POSITION", r.car, false)
        r.frozen = false
        dark(r, false)
        busy(r, false)
        forget(r)
        drive(r, r.drop)
      end)
      return true
    end
  end
  return false
end

-- ---------------------------------------------------------------------------------------------------- who comes along
local function along()                           -- how many get in with you, and the name of one; what was not told again counts no more
  local need, name = 0, nil
  if cfg.company == false then return 0 end
  for _, c in pairs(crowd) do
    if c.seats > 0 and vh.ticks() - c.at < 20000 then need, name = need + c.seats, name or c.name end
  end
  return need, name or "your company"
end
local function aboard(r, p)                      -- passengers beside you and the one of a shared ride; how many seats are left
  local with, free = 0, 0
  for seat = 0, 2 do
    local q = inSeat(r.car, seat)
    if q and q ~= p and q ~= r.second then with = with + 1 elseif not q and n("VEHICLE::IS_VEHICLE_SEAT_FREE", r.car, seat) then free = free + 1 end
  end
  return with, free
end
local line                                       -- below
-- You sit, they do not yet: the cab stands until they do, twelve seconds at most. Nobody else gets in once it moves.
local function missing(r, now, p)
  if r.free then return false end
  local need, name = along()
  local with, free = aboard(r, p)
  if need > with + free and not r.full then r.full = true; say(r.who .. ": \"I have no seat left for " .. name .. ". They will have to take the next one\"") end
  if with >= math.min(need, with + free) then return false end
  if not r.satAt then
    r.satAt = now
    vh.emit("with_ask", {})
    log("waits for %s", name)
    say(r.who .. ": \"There is somebody else coming, I see. No rush\"")
  end
  local left = WAIT - (now - r.satAt)
  if left <= 0 then
    log("%s is not in the cab after %d s: off without them", name, WAIT // 1000)
    say(r.who .. ": \"I can not stand here for ever. They will have to take the next one\"")
    return false
  end
  line("Your cab is waiting", "Waiting for " .. name, math.ceil(left / 1000) .. " s")
  return true
end
local function leaving(r, now)                   -- you are out, they are not: the cab does not drive off with them
  if cfg.company == false or r.free or not there(r.car) or (aboard(r, me())) == 0 then return false end
  r.outAt = r.outAt or now
  return now - r.outAt < 8000
end

-- ---------------------------------------------------------------------------------------------------- getting in
local function getIn()
  local r, p = ride, me()
  if not r or not p or r.state ~= "waiting" then return end
  if carOf(p) then return say("get out of your own car first") end
  if not r.free and (vh.cash() or 0) < r.price then return say("you need $" .. r.price .. " in your wallet") end
  for _, seat in ipairs({2, 1, 0}) do
    if n("VEHICLE::IS_VEHICLE_SEAT_FREE", r.car, seat) then
      closePanels(r)
      r.state, r.since, r.seat = "boarding", vh.ticks(), seat
      n("TASK::TASK_ENTER_VEHICLE", p, r.car, 12000, seat, 1.0, 1)
      return
    end
  end
  say("no seat is free in this cab")
end
local function waitHere(r)
  r.state, r.since, r.payTries = "waiting", vh.ticks(), 0
  r.waits = r.waits or r.since                   -- two minutes in all: an attempt to get in that fails does not start them again
  r.satAt = nil
  vh.emit("with_ask", {})                        -- who is with you: they need a seat, too
  r.prompt = vh.prompt{text = "Get in", price = not r.free and "$" .. r.price or nil, entity = r.car, radius = 6, on_use = getIn}
end
local function board(r, now)                     -- you sit in it: pay, and off
  if not r.paid then
    if missing(r, now, me()) then return end
    if now < (r.nextPay or 0) then return end
    local ok, why = r.free, nil
    if not ok then ok, why = vh.cash_take(r.price) end
    if not ok then                               -- the game books one thing at a time: a few tries
      r.payTries, r.nextPay = (r.payTries or 0) + 1, now + 1500
      if r.payTries >= 4 then letOut(r, "The fare could not be paid (" .. tostring(why) .. ")") end
      return
    end
    r.paid = r.free and 0 or r.price
    r.slowly = now - r.waits > 75000              -- they stood there with the meter off
    if not r.free then
      open = {sum = r.price, at = minute(), who = who()}
      vh.store.set("open", open)
      vh.emit("expense", {from = ID, what = "a ride", sum = r.price, kind = "way", t = minute()})
      vh.note{kind = "receipt", title = "Rides", text = "Paid for the ride", amount = "- $" .. r.price}
    end
  end
  try("VEHICLE::SET_VEHICLE_DOORS_SHUT", r.car, false)      -- the back door stayed open on the way (seen on 2026-12-22)
  local here = pos(r.car)
  local at = road(r.goal, 150)                   -- far away the game may not know the roads yet: looked for again on the way
  r.state, r.since = "riding", now
  r.drop, r.rough = at or {x = r.goal.x, y = r.goal.y, z = r.goal.z or here.z}, at == nil
  r.len = math.max(1, flat(here, r.drop))
  closePanels(r)
  mark(r, function() return vh.marker_add(r.drop, "objective") end, "Rides: " .. r.goal.name)
  forget(r)
  drive(r, r.drop)
  offer(r)
  log("riding: seat %s, %.0f m, road at the goal %s, paid $%d", tostring(sits(r, me())), r.len, at and "known" or "not known yet", r.paid)
  tell("riding", r)
end

-- ---------------------------------------------------------------------------------------------------- step by step
function line(left, mid, right, more)
  local l = more or {}
  l.left, l.mid, l.right = left, mid, right
  vh.task_line("ride", l)
end
local STEP = {}
function STEP.coming(r, now, p)
  local here = pos(r.car)
  local d = flat(here, pos(p))
  line("Your cab is coming", nil, distText(d))
  -- In the game on 2026-12-22 it drove past 21 m away, on the far side of a road with a green strip, and never came back: it stops there.
  local by = passes(r, d)
  if by and not r.held then log("it passes you %.0f m away: it stops there", r.closest) end
  if r.held or by or math.min(d, flat(here, r.pick)) < THERE then
    hold(r)
    if speed(r.car) > 1 and now - r.heldAt < 6000 then return end
    log("the cab is there after %.0f s, %.0f m from you", (now - r.since) / 1000, d)
    say("Your cab is here: " .. r.who)
    return waitHere(r)
  end
  r.first = r.first or d
  local lost = d > r.first + 150                 -- it took a road that leads away from you (seen in the game: 566 m in 52 s)
  if d > 700 and r.nearer then return over("You are too far from your cab. You paid nothing") end
  if math.min(d, flat(here, r.pick)) < 60 then slowDown(r) end
  if flat(pos(p), r.pick) > 60 and now >= (r.nextPick or 0) then      -- you walk on: it follows
    r.nextPick = now + 8000
    local at = road(pos(p), 80)
    if at and flat(at, r.pick) > 20 then r.pick = at; forget(r); drive(r, at) end
  end
  if stuck(r, flat(here, r.pick), now, 40000) or now - r.since > 150000 or (lost or d > 700) and not r.nearer then
    local at, way
    if not r.nearer then at, way = begins(r, pos(p), 45, 90) end
    if not at then
      if d > 700 then return over("You are too far from your cab. You paid nothing") end
      r.state, r.since, r.walk = "kerb", now, d
      hold(r)
      log("no way to you, it stands %.0f m away and asks", d)
      return
    end
    r.nearer, r.since, r.first = true, now, flat(at, pos(p))
    log("the cab is late (%.0f m away): put nearer, now %.0f m away, road %.2f rad", d, r.first, way)
    put(r, at, way)
    forget(r)
    drive(r, r.pick)
  end
end
-- It does not get to you, a divided road mostly. It waits where it stands, and you decide.
local function walkTo()
  local r = ride
  if not r or r.state ~= "kerb" then return end
  closePanels(r)
  r.price = math.max(1, math.floor(r.price * 0.8))
  r.walk = flat(pos(r.car), pos(r.me))
  say("Your cab waits for you, " .. distText(r.walk) .. " from here. It is marked on the map, and now it is $" .. r.price)
  r.waits = nil
  waitHere(r)
end
local order                                      -- below
local function another()                         -- the next one looks for another way
  local r = ride
  if not r or r.state ~= "kerb" then return end
  over()
  if order(r.goal, r.class, r.free) and ride then ride.how, ride.whole = r.how, r.whole end
end
function STEP.kerb(r, now, p)
  hold(r)
  local d = flat(pos(r.car), pos(p))
  local left = 25 - (now - r.since) // 1000
  if sits(r, p) then return board(r, now) end
  if left <= 0 or d > 700 then return over("No cab gets through to you. You paid nothing") end
  if r.free then return over("No cab gets through to you. You paid nothing") end
  line("No way through to you", "It stands " .. distText(d) .. " away", left .. " s", {warn = true})
  if not r.call and now >= (r.nextCall or 0) then
    r.nextCall = now + 60000
    r.call = vh.call{name = r.who, text = "I can see you, but there is no way through. Walk over to me? I wait, and it is a fifth cheaper.", yes = "I walk", no = "Call it off", seconds = 22,
      on_answer = function(id)
        r.call = nil
        if ride ~= r or r.state ~= "kerb" then return end
        if id == "yes" then walkTo() elseif id == "no" then over("No cab gets through to you. You paid nothing") end
      end}
  end
end
function STEP.waiting(r, now, p)
  hold(r)
  if sits(r, p) then return board(r, now) end    -- through the game's own key
  r.satAt = nil
  local d = flat(pos(r.car), pos(p))
  local left = (r.walk and 180 or 120) - (now - r.waits) // 1000
  if left <= 0 then return over("The cab left without you. You paid nothing") end
  if d < (r.walk and r.walk + 60 or 60) then r.away = nil else r.away = r.away or now end
  if r.away and now - r.away > 20000 then return over("You walked away, the cab left. You paid nothing") end
  if r.free and now - r.since > 1500 then return getIn() end      -- the test ride has nobody at the keys
  line("Your cab is waiting", string.format("%d:%02d", left // 60, left % 60), distText(d), {warn = left < 30})
end
function STEP.boarding(r, now, p)
  hold(r)
  if sits(r, p) then return board(r, now) end
  if r.satAt then return waitHere(r) end         -- you got out again while it waited for somebody
  line("Your cab is waiting", "Getting in", nil)
  if now - r.since < 9000 then return end
  if not r.pushed and flat(pos(r.car), pos(p)) < (r.free and 40 or 8) then      -- a wall or a locked door: straight in
    r.pushed = true
    log("getting in took too long: straight onto seat %d", r.seat)
    n("PED::SET_PED_INTO_VEHICLE", p, r.car, r.seat)
  elseif now - r.since > 11000 then
    if now - r.waits > (r.walk and 180000 or 120000) then return over("The cab left without you. You paid nothing") end
    r.pushed = nil
    waitHere(r)
  end
end
function STEP.riding(r, now, p)
  if lasts(r, "outSince", not sits(r, p), now, 1000) then
    if leaving(r, now) then return letOut(r, "You got out early", rest(r)) end
    return over("You got out early", rest(r))
  end
  local d = flat(pos(r.car), r.drop)
  if r.rough and d < 600 and now >= (r.nextRoad or 0) then
    r.nextRoad = now + 5000
    local at = road(r.goal, 150)
    if at then
      r.drop, r.rough = at, false
      if r.mark then vh.marker_move(r.mark, at) end
      forget(r)
      drive(r, at)
      log("the road at the goal is known now")
    end
  end
  if d < THERE then return arrived(r) end
  if passes(r, d) then                           -- on 2026-12-22 it went by 30 m away and looked for a place to turn for a kilometre
    log("it passes the goal %.0f m away: you get out there", r.closest)
    return arrived(r)
  end
  if dropSecond(r, now, d) then return line("On the way", "A stop for the other passenger", distText(d)) end
  chat(r, now)
  if not r.sorry and not r.free and r.paid > 0 and r.best and d > r.best + 400 then      -- it really went the wrong way
    r.sorry = true
    local off = math.min(math.floor(r.paid * 0.15), rest(r))
    log("a detour: %.0f m left, it was %.0f m", d, r.best)
    if off > 0 then
      r.paid = r.paid - off
      if open then open.sum = r.paid; vh.store.set("open", open) end
      say(r.who .. ": that was the wrong turn, sorry. $" .. off .. " come back")
      giveBack(off)
    end
  end
  if d < 80 then slowDown(r) end
  if not r.free then offer(r) end
  line("On the way", r.goal.name, distText(d), {progress = math.max(0, math.min(1, 1 - d / r.len))})
  if r.free and not r.whole and now - r.since > 12000 then return skip() end      -- the test ride tries that too
  if stuck(r, d, now, 240000, 90000) then                -- the road may lead away from the goal first: on 2026-12-22 a cab on a detour counted as stuck
    log("stuck %.0f m before the goal, second time %s", d, tostring(r.nearer == 2))
    if d < 80 then return arrived(r) end         -- no road goes closer
    if r.nearer ~= 2 and onwards(r) then r.nearer = 2; return end
    letOut(r, "The cab does not get through. Your money comes back", r.paid)
  end
end
function STEP.out(r, now, p)
  hold(r)
  if not sits(r, p) then
    if leaving(r, now) then return line("Your cab is waiting", "Somebody is still getting out", nil) end
    if r.done and not r.free then vh.note{kind = "receipt", title = "Rides", text = (r.given and r.who .. " gives you " .. r.given .. " of 5 stars. " or "") .. "Rate your driver on the phone, if you like"} end
    return over(r.text, r.back)
  end
  if speed(r.car) < 1 and now >= r.nextLeave and r.leaves < 4 then
    r.leaves, r.nextLeave = r.leaves + 1, now + 4000
    n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0)
  end
  if now - r.since > 45000 then over(r.text, r.back) end      -- you will not leave: then the driver goes nowhere
end
local function step()
  local r, now = ride, vh.ticks()
  if not r then return end
  local p = me()
  if now - (r.toldAt or -9000) > 5000 then r.toldAt = now; vh.emit("stage_people", {from = ID, n = (r.driver and 1 or 0) + (r.second and 1 or 0)}) end
  if not p or p ~= r.me or n("ENTITY::IS_ENTITY_DEAD", p) then return broken() end      -- a load, another character, death
  if r.state == "making" then
    line("Your cab is coming", r.late > 0 and "Slow going in this weather" or nil, "...")
    if now - r.since > 40000 + r.late then over("No cab could be placed. " .. SPAWNS) end
    return
  end
  if r.busy then
    if vh.ticks() - r.busyAt < 30000 then return end
    log("moving the cab broke off")
    r.noSkip = true
    thaw(r)
    if r.dark then dark(r, false) end
    busy(r, false)
  end
  if not there(r.car) or not there(r.driver) then return over("Your cab is gone", r.paid) end
  if r.state ~= "out" then
    local yours = there(r.driver) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", r.driver, p, true, false)
    local back = yours and 0 or r.paid
    if not alive(r.driver) then return over("Your driver is dead", back) end
    local wheel = inSeat(r.car, -1)
    local _, jacking = try("PED::IS_PED_JACKING", p)
    if wheel == p or wheel ~= r.driver and jacking == true then
      banned, r.bad = now + 600000, true
      return over("You took the cab. Nobody will drive you for a while", 0, true)
    end
    if lasts(r, "noDriver", wheel ~= r.driver, now, 1500) then return over("Your driver ran away", back, true) end
    if yours or n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), r.driver) or n("PED::IS_PED_FLEEING", r.driver)
      or (n("PED::IS_PED_SHOOTING", p) and flat(pos(p), pos(r.driver)) < 40) then
      r.bad = true
      if sits(r, p) then return over("You scared your driver, the ride is over", 0, true) end
      return over("You scared your driver, the cab left")
    end
    if mission() then return over("A mission begins, the ride is over", r.paid and rest(r)) end
    if wanted(p) then
      if sits(r, p) then return letOut(r, "The driver wants no trouble with the police", rest(r)) end
      return over("The driver saw the police after you and left. You paid nothing")
    end
  end
  STEP[r.state](r, now, p)
end

-- ---------------------------------------------------------------------------------------------------- ordering
local function refuse(price, goal)               -- why no cab comes now, or nil
  local p = me()
  if not (vh.has("road_near") and vh.has("release") and vh.has("prompt")) then return "This needs a newer menu" end
  if ride then return "You have a cab already" end
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then return "Not now" end
  if mission() then return "Not in a mission" end
  if S and S.engaged() == "custody" then return "Not while the police hold you" end      -- nobody is driven out of a cell
  if wanted(p) then return "Not while the police are after you" end
  if vh.ticks() < banned then return "You took a cab, nobody comes for a while" end
  if goal and flat(pos(p), goal) < 100 then return "You are nearly there" end
  if price and stormy() and stormy().level >= 3 then return "Nobody drives in a hurricane. Stay inside until it is over" end
  if price and (vh.cash() or 0) < price then return "Not enough in your wallet" end
end
local function build(r)                          -- in a timer of its own: making a car and a person takes the game a moment
  local at, way, seen
  for _, ring in ipairs({{120, 200}, {200, 320}, {60, 120}}) do      -- the airport and the edge of the map have few roads
    at, way, seen = begins(r, pos(r.me), ring[1], ring[2])
    if at then break end
  end
  if not at then return over("No road for a cab near you. Try it from a bigger street") end
  local car, model
  for _, name in ipairs(r.class.cars) do
    local key = vh.find_model(name)
    car, model = key and ent(vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, way)), name
    if ride ~= r then if car then vh.delete(car) end return end      -- called off while the game made it
    if car then break end
  end
  if not car then return over("No cab could be placed. " .. SPAWNS) end
  r.car = car
  local driver
  for _, name in ipairs(r.class.drivers or {DRIVERS[math.random(2)], DRIVERS[3]}) do
    local key = vh.find_model(name)
    driver = key and ent(vh.spawn_ped(key, {x = at.x + 2, y = at.y + 2, z = at.z + 0.6}, way))
    if ride ~= r then if driver then vh.delete(driver) end return end
    if driver then r.model = math.tointeger(key) break end      -- what they look like, should they become a friend
  end
  if not driver then
    r.car = nil
    vh.delete(car)
    return over("No driver could be placed. " .. SPAWNS)
  end
  r.driver = driver
  for _, e in ipairs({car, driver}) do n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true) end
  n("PED::SET_PED_INTO_VEHICLE", driver, car, -1)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", driver, true)
  n("PED::SET_DRIVER_ABILITY", driver, 1.0)
  n("PED::SET_DRIVER_AGGRESSIVENESS", driver, 0.0)
  local kit = r.class.kit and r.class.kit[model]
  local dressed = kit and sign(car, kit[math.random(#kit)])
  if ride ~= r then return end                   -- called off meanwhile: over() has let go of both
  if r.shared then                               -- one more person of the three that all mods share
    local people = 2
    for _, o in pairs(others) do if vh.ticks() - o.at < 15000 then people = people + o.n end end
    local key = people <= 3 and vh.find_model(DRIVERS[math.random(2)])
    local s = key and ent(vh.spawn_ped(key, {x = at.x - 2, y = at.y - 2, z = at.z + 0.6}, way))
    if ride ~= r then if s then vh.delete(s) end return end
    if s then
      r.second = s
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", s, true, true)
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", s, true)
      n("PED::SET_PED_INTO_VEHICLE", s, car, 0)
    end
    log("shared: %s", s and "somebody sits in front" or "nobody, " .. people .. " people already")
  end
  n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
  n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
  r.state, r.since = "coming", vh.ticks()
  mark(r, function() return vh.marker_add_for(car, "friendly") end, "Your cab")
  drive(r, r.pick)
  log("%s placed %.0f m away (%s), road %.2f rad, taxi sign %s", model, flat(at, pos(r.me)), seen and "in view" or "out of view", way, tostring(dressed))
end
local turn                                       -- below
local function hello(name)                       -- what somebody says who has driven you before, or nil
  local m = met[name]
  if type(m) ~= "table" then return nil end
  if m.bad then return "You again. No trouble today, please." end
  if (tonumber(m.tip) or 0) >= 10 then return "You again! I still remember the tip. Sit down." end
  if type(m.goal) == "string" and m.goal ~= "your waypoint" then return "You again! Last time it was " .. m.goal .. ", am I right?" end
end
function order(goal, class, free)                -- free: the test ride
  turn()
  local p = me()
  local price = p and priceOf(class, pos(p), goal)
  local why = refuse(not free and price, goal)
  local pick = not why and road(pos(p), 80)
  if not pick then say(why or "No road near you, walk to a street first") return false end
  local d = whoComes()
  ride = {state = "making", person = d, again = (tonumber(good[d.name]) or 0) > 0 or type(met[d.name]) == "table" and not met[d.name].bad, hello = hello(d.name), shared = not free and sharing(), since = vh.ticks(), goal = {name = goal.name, x = goal.x, y = goal.y, z = goal.z}, class = class, price = price, me = p, pick = pick,
          who = d.name, free = free, late = stormy() and not free and 25000 + math.random(0, 20) * 1000 or 0}
  timer = vh.every(250, step)
  local r = ride
  vh.after(r.late, function() if ride == r then build(r) end end)
  log("ordered: %s to %s, %.0f m, $%d", class.id, goal.name, flat(pos(p), goal), price)
  line("Your cab is coming", nil, "...")
  say("Your cab is on its way: " .. r.who)
  tell("ordered", r)
  return true
end
local function callOff()
  local r = ride
  if not r then return end
  if r.state == "riding" then return getOut() end
  if r.state ~= "out" and not r.busy then over("Called off, you paid nothing", r.paid) end
end
local function classOf(id) if id == MOVING.id then return MOVING end for _, c in ipairs(CLASSES) do if c.id == id then return c end end return CLASSES[1] end
local function waypoint()
  if not n("HUD::IS_WAYPOINT_ACTIVE") then return nil end
  local w = n("MAP::_GET_WAYPOINT_COORDS")
  if type(w) ~= "table" or (w.x == 0 and w.y == 0) then return nil end
  return {name = "your waypoint", x = w.x, y = w.y, z = w.z}
end
local function toWaypoint()
  local w = waypoint()
  if not w then return say("set a waypoint on the map first") end
  order(w, CLASSES[1])
end
-- whole: the driver drives all of it, nothing is skipped. The goal's place stands in its name, for the release test.
local function testRide(whole)
  local p = me()
  local at = p and vh.has("road_near") and spot(pos(p), 300, 500)
  if not at then return say("no road for a test ride here") end
  at.name = string.format("the test goal (%.0f, %.0f)", at.x, at.y)
  if order(at, CLASSES[1], true) then ride.whole = whole == true end
end
local function goalOf(v)                         -- what another mod sent
  if type(v) ~= "table" or type(v.x) ~= "number" or type(v.y) ~= "number" or v.x ~= v.x or v.y ~= v.y then return nil end
  return {name = type(v.name) == "string" and v.name ~= "" and short(v.name, 40) or "a place", x = v.x, y = v.y, z = tonumber(v.z)}
end
-- A cab for somebody else: it never comes near you, so there is nothing to see. You pay, and hear when they are there.
local FOR = 3000                                 -- metres that such a way is long
local function forPrice() return priceOf(CLASSES[1], {x = 0, y = 0}, {x = FOR, y = 0}) end
local function sendFor(friend, to)
  local price = forPrice()
  if stormy() and stormy().level >= 3 then return say("Nobody drives in a hurricane. Stay inside until it is over") end
  for _, o in pairs(sent) do if o.name == friend then return say(friend .. " has a cab already") end end
  local ok, why = vh.cash_take(price)
  if not ok then return say("the fare was not paid - " .. tostring(why)) end
  vh.emit("expense", {from = ID, what = "a cab for " .. friend, sum = price, kind = "way", t = minute()})
  vh.note{kind = "receipt", title = "Rides", text = "A cab for " .. friend, amount = "- $" .. price}
  local id
  id = vh.after(90000 + math.random(0, 60000), function()
    sent[id] = nil
    say(to and friend .. " has arrived: " .. to or friend .. " is home and says thank you")
    vh.emit("ride_for", {name = friend, home = to == nil, place = to})
  end)
  sent[id] = {name = friend, to = to}
  log("a cab for somebody else, $%d", price)
  return true
end
vh.on("ride_ask", function(_, v)
  local goal, p = goalOf(v), me()
  if goal and type(v.who) == "string" and v.who ~= "" then
    local friend = short(v.who, 24)
    local function off() vh.emit("ride", {state = "off", name = goal.name}) end
    if mission() then say("Not in a mission") return off() end      -- no question in the middle of one
    if (vh.cash() or 0) < forPrice() then say("Not enough in your wallet") return off() end
    local function answer(id) if id ~= "yes" or not sendFor(friend, goal.name) then off() end end
    if not vh.call{name = "Rides", text = "A cab for " .. friend .. ", $" .. forPrice() .. "? To: " .. goal.name, yes = "Order", no = "No", on_answer = answer} then off() end
    return
  end
  if not goal or not p then return end
  local class = classOf(v.class)
  local price = priceOf(class, pos(p), goal)
  local why = refuse(price, goal)
  local function off(text) if text then say(text) end; vh.emit("ride", {state = "off", name = goal.name}) end
  if why then return off(why) end
  local id = vh.call{name = "Rides", text = "Order a cab for $" .. price .. "? To: " .. goal.name, yes = "Order", no = "No", on_answer = function(answer)
    if answer ~= "yes" or not order(goal, class) then off() end
  end}
  if not id then off() end
end)
vh.on("ride_test", function(_, v) testRide(type(v) == "table" and v.way == "whole") end)   -- the menu's release test (menu/rides_probe.inc)
vh.on("ride_test_end", function() if ride and ride.free then over() end end)
vh.on("player_died", function() broken() end)
vh.on("player_spawned", function() broken(); turn() end)
vh.on_stop(function()
  local r = ride
  if r then thaw(r) end
  over(nil, r and r.paid and r.state ~= "out" and rest(r) or r and r.back)
  for id, friend in pairs(sent) do                 -- a cab for somebody else is paid: it arrives, also when nobody is left to wait for it
    vh.cancel(id)
    vh.emit("ride_for", {name = friend.name, home = friend.to == nil, place = friend.to})
  end
  sent = {}
end)

-- ---------------------------------------------------------------------------------------------------- of other mods
vh.on("taxi_firm", function(_, v) if type(v) == "table" then firm = {open = v.open == true, drivers = tonumber(v.drivers) or 0, at = vh.ticks()} end end)
vh.on("stage_people", function(_, v) if type(v) == "table" and v.from ~= ID then others[tostring(v.from)] = {n = tonumber(v.n) or 0, at = vh.ticks()} end end)
vh.on("with", function(_, v)                     -- a dog needs no seat, and a fare of your own taxi is no company
  if type(v) ~= "table" or v.kind == "pet" or v.kind == "fare" then return end
  local from, seats, name = tostring(v.from), tonumber(v.seats) or 0, type(v.names) == "table" and v.names[1]
  company[from] = seats
  crowd[from] = seats > 0 and {seats = seats, name = type(name) == "string" and name ~= "" and short(name, 24) or nil, at = vh.ticks()} or nil
end)
vh.on("storm_state", function(_, v)
  if type(v) ~= "table" then return end
  storm = v.state == "on" and {level = tonumber(v.level) or 0, at = vh.ticks(), with = vh.better ~= nil and vh.better.running("storm")} or nil
end)
local function person(from, name) if type(name) == "string" and name ~= "" then known[from][#known[from] + 1] = short(name, 24) end end
vh.on("known", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" then return end
  known.known = {}
  for _, k in ipairs(v.list) do if type(k) == "table" and #known.known < 20 then person("known", k.name) end end
end)
vh.on("contacts", function(_, v)                 -- friends and the partner stand there under their names
  if type(v) ~= "table" or v.from ~= "friends" and v.from ~= "partner" or type(v.list) ~= "table" then return end
  known[v.from] = {}
  for _, k in ipairs(v.list) do if type(k) == "table" and #known[v.from] < 20 then person(v.from, k.name) end end
end)

-- ---------------------------------------------------------------------------------------------------- where to
vh.on("places", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" or type(v.from) ~= "string" then return end
  local list = {}
  for _, s in ipairs(v.list) do local g = #list < 24 and goalOf(s); if g then list[#list + 1] = g end end
  places[v.from:sub(1, 30)] = list
end)
vh.on("place_found", function(_, v)
  local kind = type(v) == "table" and type(v["for"]) == "string" and v["for"]:match("^" .. ID .. ":(%l+)$")
  if not kind or type(v.list) ~= "table" then return end
  local list = {}
  for _, s in ipairs(v.list) do local g = #list < 12 and goalOf(s); if g then list[#list + 1] = g end end
  found[kind] = list
end)
local function ask(what, event, value)           -- at most every ten seconds; -> how long ago it was first asked
  local a, now = asked[what], vh.ticks()
  if not a then a = {first = now, last = -10000}; asked[what] = a end
  if now - a.last >= 10000 then a.last = now; vh.emit(event, value) end
  return now - a.first
end
local function goalRow(g, p)
  local key = string.format("to:%.0f,%.0f", g.x, g.y)
  picks[key] = g
  return {text = g.name, right = distText(flat(p, g)), open = key}
end
local function nearest(list, p) table.sort(list, function(a, b) return flat(a, p) < flat(b, p) end) return list end

-- ---------------------------------------------------------------------------------------------------- the app
local STATES = {kerb = "No way through to you", making = "On the way to you", coming = "On the way to you", waiting = "Waiting for you", boarding = "You are getting in", riding = "Driving you", out = "You are there"}
local function rideItems(p, r)
  local s = {{kind = "head", text = STATES[r.state], right = r.car and there(r.car) and distText(flat(pos(r.car), r.state == "riding" and r.drop or pos(r.me))) or "..."},
    {text = "To", right = r.goal.name}, {text = "Your driver", right = r.who}, {text = r.class.name, right = r.free and "free" or "$" .. r.price}}
  if r.state == "kerb" then
    s[#s + 1] = {kind = "text", text = "The cab stands on the other side or on another road. It is marked on the map."}
    s[#s + 1] = {kind = "button", text = "I walk to it", right = "$" .. math.max(1, math.floor(r.price * 0.8)), on = walkTo}
    s[#s + 1] = {kind = "button", text = "Send another cab", on = another}
  end
  if r.state == "riding" then
    local w = not r.free and waypoint()
    if w and flat(w, r.goal) >= 100 then
      local by, why = detour(r, w)
      s[#s + 1] = {kind = "button", text = "To my new waypoint", right = by and (by >= 0 and "+ $" .. by or "- $" .. -by) or nil, why = why, confirm = "Drive to your new waypoint instead?", on = function() changeGoal(w) end}
    end
    s[#s + 1] = {kind = "button", text = (r.pace or 1) > 1 and "Take your time" or "A bit faster, please", why = r.busy and "One moment" or nil,
      on = function() if (r.pace or 1) > 1 then setPace(1, "we take it easy") else setPace(1.25, "hold on, then") end end}
    s[#s + 1] = {kind = "button", text = "Skip the ride", why = r.busy and "One moment" or r.noSkip and "Not possible on this way" or nil, on = skip}
    s[#s + 1] = {kind = "button", text = "Get out here", confirm = "Stop here? You get back what the rest of the way costs.", on = getOut}
  elseif r.state ~= "out" then s[#s + 1] = {kind = "button", text = "Call off the cab", confirm = "Send the cab away? You have paid nothing yet.", on = callOff} end
  for _, i in ipairs(s) do p[#p + 1] = i end
end
local function goalPage(g)
  local here = pos(me())
  local d = flat(here, g)
  local p = {title = short((g.name:gsub(" %(.*%)$", "")), 30), {kind = "head", text = "The way there", right = distText(d * ROUND)}, {kind = "section", text = "Which car"}}
  for _, c in ipairs(CLASSES) do
    local price = priceOf(c, here, g)
    p[#p + 1] = {text = c.name, sub = c.about .. ". Here in about " .. timeText(160 * ROUND / (c.speed * 0.6)), right = "$" .. price, why = refuse(price, g),
      confirm = "Order this car for $" .. price .. "? You pay when you get in.", on = function() if order(g, c) and vh.has("phone_open") then vh.phone_open("app") end end}
  end
  local _, dearer = surge()
  p[#p + 1] = {kind = "text", text = "The ride takes about " .. timeText(d * ROUND / (CLASSES[1].speed * 0.6)) .. ". On the way you can skip it."}
  if dearer then p[#p + 1] = {kind = "text", text = dearer} end
  if mine_() then p[#p + 1] = {kind = "text", text = "A car of your own firm drives you: half the price."} end
  if regular then p[#p + 1] = {kind = "text", text = "Your own driver takes 10 % less."} end
  if g.home then
    local price = priceOf(MOVING, here, g)
    p[#p + 1] = {text = MOVING.name, sub = MOVING.about, right = "$" .. price, why = refuse(price, g), confirm = "Order this car for $" .. price .. "? You pay when you get in.", on = function() if order(g, MOVING) and vh.has("phone_open") then vh.phone_open("app") end end}
  end
  return p
end
local function ratePage(last)
  local sum = TIPS[tip]
  return {title = "Your driver", {kind = "head", text = last.who, right = last.name},
    {kind = "step", text = "Stars", right = stars .. " of 5", on = function(dir) stars = math.max(1, math.min(5, stars + dir)) end},
    {kind = "step", text = "Tip", right = "$" .. sum, on = function(dir) tip = math.max(1, math.min(#TIPS, tip + dir)) end},
    {kind = "button", text = "Send", why = sum > 0 and (vh.cash() or 0) < sum and "Not enough in your wallet" or nil, confirm = sum > 0 and "Give a tip of $" .. sum .. "?" or nil, on = function()
      if last.stars then return end
      if sum > 0 then
        local ok, why = vh.cash_take(sum)
        if not ok then return say("the tip was not paid - " .. tostring(why)) end
        vh.emit("expense", {from = ID, what = "a tip", sum = sum, kind = "way", t = minute()})
      end
      local m = met[last.who]
      if type(m) == "table" then m.tip = sum end
      if sum >= 10 and rating.stars < 5 then rating.stars = math.min(5, rating.stars + 0.2) end
      saveDrivers()
      last.stars, last.fresh = stars, nil
      if stars >= 4 then wentWell(last.who) end
      saveRides(); badge()
      say(sum > 0 and "Your driver says thank you for the tip" or "Thank you for your rating")
      stars, tip = 5, 1
      if vh.has("phone_open") then vh.phone_open("app") end
    end}}
end
local function view(path)
  local mine = me()
  if not mine then return {title = "Rides", {kind = "text", text = "Not now"}} end
  turn()
  local here = pos(mine)
  if picks[path] then return goalPage(picks[path]) end
  if path == "way" then
    local w = waypoint()
    return w and goalPage(w) or {title = "Your waypoint", {kind = "text", text = "Set a waypoint on the map first."}}
  end
  if path == "rate" and rides[1] and not rides[1].stars then return ratePage(rides[1]) end
  local kind = path:match("^k:(%l+)$")
  if kind then
    local since, p = ask(kind, "place_find", {["for"] = ID .. ":" .. kind, kinds = {kind}, from = 100, to = 8000}), {title = "Where to"}
    for _, g in ipairs(nearest(found[kind] or {}, here)) do p[#p + 1] = goalRow(g, here) end
    if #p == 0 then p[1] = {kind = "text", text = found[kind] and "Nothing of this kind near you." or since < 4000 and "Looking around ..." or "Needs the part Map markers."} end
    return p
  end
  if path == "places" then
    local since, p, names = ask("places", "places_ask", {}), {title = "Homes and clinics"}, {}
    for from, list in pairs(places) do if #list > 0 then names[#names + 1] = from end end
    table.sort(names, function(a, b) if (a == "Homes") ~= (b == "Homes") then return a == "Homes" end return a < b end)
    for _, from in ipairs(names) do
      if from == "Homes" then for _, g in ipairs(places[from]) do g.home = true end end
      p[#p + 1] = {kind = "section", text = from}
      for i, g in ipairs(nearest(places[from], here)) do if i <= 10 and #p < 70 then p[#p + 1] = goalRow(g, here) end end
    end
    if #p == 0 then p[1] = {kind = "text", text = since < 4000 and "Looking around ..." or "Nothing yet. Home and sleep, Injuries and other parts put their places here."} end
    return p
  end
  if path == "for" then
    ask("known_ask", "known_ask", {}); ask("contacts_ask", "contacts_ask", {})
    local p, seen, price = {title = "For somebody else", {kind = "text", text = "A cab picks them up where they are and takes them home. You pay now."}}, {}, forPrice()
    for _, from in ipairs({"partner", "friends", "known"}) do
      for _, name in ipairs(known[from] or {}) do
        if not seen[name] and #p < 40 then
          seen[name] = true
          local under
          for _, who in pairs(sent) do if who.name == name then under = "On the way" end end
          if stormy() and stormy().level >= 3 then under = under or "Nobody drives in a hurricane" end
          p[#p + 1] = {kind = "button", text = name, right = "$" .. price, why = under or (vh.cash() or 0) < price and "Not enough in your wallet" or nil,
            confirm = "Pay $" .. price .. " for a cab for " .. name .. "?", on = function() sendFor(name) end}
        end
      end
    end
    if #p == 1 then p[2] = {kind = "text", text = "You know nobody by name yet. Friends, your partner and people you have talked to stand here."} end
    return p
  end
  if path ~= "" then return {title = "Rides", {kind = "text", text = "This page is gone."}} end
  local p = {title = "Rides"}
  if ride then rideItems(p, ride); return p end
  if rides[1] and rides[1].fresh then p[#p + 1] = {text = "Rate your driver", sub = rides[1].who, right = "new", tone = "good", open = "rate"} end
  local w = waypoint()
  p[#p + 1] = {kind = "section", text = "Where to"}
  p[#p + 1] = {text = "Your waypoint", right = w and distText(flat(here, w)) or nil, why = not w and "Set one on the map first" or nil, open = w and "way" or nil}
  p[#p + 1] = {text = "Homes and clinics", open = "places"}
  for _, k in ipairs(KINDS) do p[#p + 1] = {text = k[2], open = "k:" .. k[1]} end
  ask("taxi_firm_ask", "taxi_firm_ask", {}); ask("with_ask", "with_ask", {})
  p[#p + 1] = {text = "For somebody else", open = "for"}
  p[#p + 1] = {kind = "button", text = "Shared ride", right = shared and "on" or "off", why = not alone() and "Somebody is with you" or nil,
    on = function() shared = not shared; saveDrivers() end}
  if regular then p[#p + 1] = {text = "Your own driver", right = regular} end
  if rating.n > 0 then p[#p + 1] = {text = "What the drivers think of you", right = string.format("%.1f of 5", rating.stars), sub = rating.n >= 3 and rating.stars < 3.2 and "You pay 10 % more until it is better" or nil} end
  if #rides > 0 then p[#p + 1] = {kind = "section", text = "Again"} end
  for _, x in ipairs(rides) do
    local row = goalRow(x, here)
    row.sub = x.stars and x.who .. ", " .. x.stars .. " of 5 stars" or x.who
    p[#p + 1] = row
  end
  return p
end
local function check()                           -- what was saved: only what still makes sense
  local list = {}
  for _, x in ipairs(type(rides) == "table" and rides or {}) do
    local g = #list < 5 and goalOf(x)
    if g then
      g.class, g.price, g.who, g.stars, g.fresh = classOf(x.class).id, tonumber(x.price) or 0, tostring(x.who or "Somebody"):sub(1, 20), math.tointeger(tonumber(x.stars)), x.fresh == true or nil
      list[#list + 1] = g
    end
  end
  if type(good) ~= "table" then good = {} end
  if type(met) ~= "table" then met = {} end
  if type(rating) ~= "table" then rating = {} end
  local s = tonumber(rating.stars)
  rating = {stars = s and s == s and math.max(1, math.min(5, s)) or 5, n = math.max(0, math.min(20, math.floor(tonumber(rating.n) or 0)))}
  if not personOf(regular) then regular = false end
  rides = list
end
local function mine()                            -- the rides and drivers of the one who is played, from the store
  local now = lives.now()
  local function kept(name, none)                 -- before 0.4 both shared one: it goes to the one who is played first (whose.lua, a copy;
    local v = lives.get(name)                     -- the old one stays for whoever goes back to an older version)
    if v == nil and (now == "jason" or now == "lucia") then
      local old = vh.store.get(name, nil)         -- whose.lua takes over lists only: the name of your own driver is a plain word
      if old ~= nil and type(old) ~= "table" and not vh.store.get(name .. "_taken", nil) then
        vh.store.set(name .. "_taken", now)
        lives.set(name, old)
        v = old
      end
    end
    if v == nil then return none end
    return v
  end
  rides, good, regular, met, rating = kept("rides", {}), kept("good", {}), kept("regular", false), kept("met", {}), kept("rating", {})
  check()
  badge()
end
lives.turn(mine)                                 -- somebody else is played now: their rides and drivers
function turn() lives.check() end                -- at once, where it matters: before an order, on the page, after a load
check()
mine()
owed = math.max(0, math.floor(tonumber(owed) or 0))
do
  local kept = type(owedBy) == "table" and owedBy or {}
  owedBy = {}
  for _, w in ipairs({"jason", "lucia", "you", "any"}) do owedBy[w] = math.max(0, math.floor(tonumber(kept[w]) or 0)) end
end
if type(open) ~= "table" or not tonumber(open.sum) or not tonumber(open.at) then open = nil else open.sum = math.max(0, math.floor(math.min(20000, open.sum))) end
if open then settleTimer = vh.every(5000, settle) end
if vh.has("phone_app") then vh.phone_app{id = "app", name = "Rides", icon = "car", colour = 0xB8892B, view = view} end

vh.on("contacts_ask", function()
  local acts = {}
  if ride then
    acts[1] = ride.state == "riding" and {act = "off", text = "Get out here", confirm = "Stop here? You get back what the rest of the way costs."}
      or {act = "off", text = "Call off the cab", confirm = "Send the cab away? You have paid nothing yet.", why = ride.state == "out" and "You are there" or nil}
  else
    local w, p = waypoint(), me()
    local price = w and p and priceOf(CLASSES[1], pos(p), w)
    acts[1] = {act = "way", text = "A cab to my waypoint", right = price and "$" .. price or nil, confirm = price and "Order this car for $" .. price .. "? You pay when you get in." or nil,
               why = not w and "Set one on the map first" or refuse(price, w)}
  end
  acts[2] = {act = "app", text = "Open the app"}
  vh.emit("contacts", {from = ID, list = {{id = "cab", name = "Rides", sub = "A cab that comes to you", acts = acts}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if v.act == "way" then toWaypoint() elseif v.act == "off" then callOff() elseif v.act == "app" and vh.has("phone_open") then vh.phone_open("app") end
end)

-- ---------------------------------------------------------------------------------------------------- the menu's page
local page = vh.page("Rides")
page:section("Status")
page:status("Your cab", function() return ride and STATES[ride.state] .. ": " .. ride.goal.name or "none" end)
if page.help then page:help("The app Rides is on the phone, with the part Phone apps or without it. " .. SPAWNS) end
page:status("What the drivers think of you", function() return rating.n > 0 and string.format("%.1f of 5 stars", rating.stars) or "nobody has driven you yet" end)
if page.help then page:help("Drivers rate you, too. Keep them waiting, threaten them or take their cab, and it goes down. A good tip helps. Under 3.2 a ride costs 10 % more.") end
page:status("Your own driver", function() return regular or "none yet" end)
if page.help then page:help("The one who got four or five stars from you three times. They always come and take 10 % less.") end
page:section("Without the phone")
page:action("A cab to my waypoint", toWaypoint)
page:action("Get in", getIn)
page:action("Skip the ride", skip)
page:action("Call off the cab, or get out here", callOff)
cfg = {price = 100, clock = true}
if page.settings then
  cfg = page:settings({
    {id = "price", label = "Prices", section = "Settings", min = 25, max = 300, step = 25, default = 100, unit = "%", help = "100 %: a cab is $10 plus $1 for every 100 m of road, Comfort and Luxury cost more."},
    {id = "clock", label = "Skipping a ride moves the clock", default = true},
    {id = "surge", label = "Dearer in the rain and in the rush hour", default = true, help = "Rain adds 25 %, the rush hour (7 to 9 and 16 to 19) 20 %, both together 50 %."},
    {id = "talk", label = "The driver talks", default = true, help = "A word about themselves and two short questions, yes or no. No answer is fine, too."},
    {id = "company", label = "The cab waits for who is with you", default = true, help = "In testing. Once you sit in it, it waits up to 12 seconds for a friend, your partner or your crew, and does not drive off with them when you get out."},
    {id = "storm", label = "Storms slow the cabs down", default = true, help = "In testing. With Storm season: a cab takes longer and costs 75 % more, and in a hurricane nobody drives."},
    {id = "friend", label = "Your own driver may become a friend", default = true, help = "In testing. With the part Friends: after three good rides they offer you their number, once."},
  })
end
page:section("Try it")
page:action("Test: a free ride round the corner", function() testRide(false) end)
badge()
if owedInAll() > 0 then payTimer = vh.every(10000, payBack) end

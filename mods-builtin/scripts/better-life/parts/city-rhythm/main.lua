-- City rhythm. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0).
-- People and traffic follow the clock, the weather and the kind of place you are in. The game's own density is only
-- ever thinned out (a factor under 1), each frame, and nothing is left behind when the part is off:
--   people         PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME (model-verified) and
--                  SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME (corroborated)
--   traffic        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME and SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME
--                  (corroborated). Left alone while City traffic runs: its rush hour sets the same two
--   parked cars    VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME (corroborated)
--   the clock      CLOCK::GET_CLOCK_HOURS; the weather: MISC::GET_RAIN_LEVEL
--   the place      vh.street gives the part of town; districts.txt says what kind it is, malls.txt where the shopping centres are
--   weekends       CLOCK::GET_CLOCK_DAY_OF_WEEK (0 is Sunday): Friday and Saturday nights end two hours later, the beach is full by day, offices
--                  are half empty, shops close at six on a Sunday
--   special days   counted from the date, so the same day is the same for everybody: a match in a stadium (venues.txt) on Wednesday evening or
--                  Saturday afternoon, a market at one of the shopping centres on Tuesday and Friday. Around it nothing is thinned out for those
--                  hours. In the morning the part News hears of it (event "news")
--   the year       year.lua: eight weeks with four holidays, a payday, race week, music week and storm season; event "city_day" for everybody else
--   volunteering   volunteer.lua: food bank, animals, the beach. No money; event "volunteered"
-- Not during a mission or an activity (vh.mission): story scenes keep their crowds.

local page = vh.page("City rhythm")
local function n(name, ...) return vh.native(name, ...) end
-- The two tables beside this file. Lines that are no rows are left out, so a missing file only means: every place is town.
local function rows(file) return ((vh.has("read_file") and vh.read_file(file)) or ""):gmatch("[^\r\n]+") end
local DISTRICTS, MALLS = {}, {}                  -- part of town -> its kind; {name, x, y}
for line in rows("districts.txt") do
  local name, kind = line:match("^([^#|][^|]*)|(%a+)%s*$")
  if name then DISTRICTS[name] = kind end
end
for line in rows("malls.txt") do
  local name, x, y = line:match("^([^#|][^|]*)|(%-?[%d%.]+)|(%-?[%d%.]+)%s*$")
  if tonumber(x) and tonumber(y) then MALLS[#MALLS + 1] = {name = name, x = tonumber(x), y = tonumber(y)} end
end
local VENUES = {}
for line in rows("venues.txt") do
  local name, x, y = line:match("^([^#|][^|]*)|(%-?[%d%.]+)|(%-?[%d%.]+)%s*$")
  if tonumber(x) and tonumber(y) then VENUES[#VENUES + 1] = {name = name, x = tonumber(x), y = tonumber(y)} end
end
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "city-rhythm")
local Y = load(vh.read_file("year.lua"), "=year")()(vh, {S = S, venues = function() return VENUES end})
local V = load(vh.read_file("volunteer.lua"), "=volunteer")()(vh, {S = S, n = n, day = S.day, hour = S.hour, log = function(...) vh.log("city-rhythm: " .. string.format(...)) end})
local today = {}                                 -- what year.lua says about this day
local MALL_NEAR = 200                            -- metres: that far a shopping centre sets the hours
local KIND = {town = "town", night = "nightlife", shop = "shops", work = "work", country = "country"}
-- for each kind: {from this hour, people, traffic, parked cars}, the last row that fits counts
local CURVE = {
  town  = {{0, .35, .40, 1}, {5, .60, .70, 1}, {7, 1, 1, 1}, {9, .90, .85, 1}, {16, 1, 1, 1}, {19, .80, .70, 1}, {22, .55, .50, 1}},
  night = {{0, .90, .70, 1}, {3, .40, .40, .8}, {6, .60, .70, .8}, {10, .85, .85, 1}, {17, 1, 1, 1}},
  shop  = {{0, .25, .35, .4}, {8, .70, .80, .8}, {10, 1, 1, 1}, {19, .70, .80, .8}, {21, .30, .40, .4}},
  work  = {{0, .25, .35, .4}, {5, .70, .90, .8}, {7, 1, 1, 1}, {17, .60, .90, .8}, {19, .30, .40, .4}},
  country = {{0, .20, .30, 1}, {5, .60, .60, 1}, {8, .80, .80, 1}, {18, .60, .60, 1}, {21, .30, .35, 1}},
}

local cfg = vh.store.get("cfg", {})
local function def(k, v) if cfg[k] == nil then cfg[k] = v end end
def("people", true); def("traffic", true); def("parked", true); def("rain", true); def("place", true); def("strength", 100); def("days", true); def("year", true)
local function save() vh.store.set("cfg", cfg) end
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end

local area, kind, hour, rain, paused = nil, "town", 12, 0, false
local want = {1, 1, 1}                            -- people, traffic, parked: where it should be
local now3 = {1, 1, 1}                            -- where it is, eased
local function place(pos)                        -- -> its name (nil: the sea, far out, the setting is off) and its kind
  if not pos or not cfg.place then return nil, "town" end
  local best, near = nil, MALL_NEAR
  for _, m in ipairs(MALLS) do
    local d = math.sqrt((pos.x - m.x) ^ 2 + (pos.y - m.y) ^ 2)
    if d <= near then best, near = m, d end
  end
  if best then return best.name, "shop" end
  if not vh.has("street") then return nil, "town" end
  local _, _, part = vh.street(pos)
  if type(part) ~= "string" or part == "" then return nil, "town" end
  return part, CURVE[DISTRICTS[part]] and DISTRICTS[part] or "town"
end

-- ---------------------------------------------------------------------------------------------------- weekdays and special days
local WEEK = {[0] = "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"}
local AROUND = 450                               -- metres around a stadium or a market
local weekday, day, special = 1, 0, nil          -- special: {what, name, x, y, from, till, text} of this day
local function specialOf(d, w)                   -- d: number of the day, w: its weekday
  if (w == 3 or w == 6) and #VENUES > 0 then
    local v = VENUES[d % #VENUES + 1]
    local from = w == 3 and 19 or 15
    return {what = "match", name = v.name, x = v.x, y = v.y, from = from, till = from + 3, text = string.format("Big day at %s: it starts at %d:00, the streets around it will be full", v.name, from)}
  elseif (w == 2 or w == 5) and #MALLS > 0 then
    local m = MALLS[d % #MALLS + 1]
    return {what = "market", name = m.name, x = m.x, y = m.y, from = 9, till = 15, text = "Market day at " .. m.name .. ", from nine to three"}
  end
end
local function lookDay()
  weekday = math.tointeger(n("CLOCK::GET_CLOCK_DAY_OF_WEEK")) or 1
  if not WEEK[weekday] then weekday = 1 end
  local d = S.day()
  if d ~= day or not special and cfg.days then
    local new = d ~= day
    day, special = d, cfg.year and Y.special(d) or specialOf(d, weekday)
    today = cfg.year and Y.of(d, weekday) or {}
    if new and cfg.year then Y.tell(d, weekday) Y.date(d) end
  end
  if cfg.year and hour >= 6 and hour < 12 and vh.store.get("toldYear", 0) ~= d and not paused then
    vh.store.set("toldYear", d)
    local text = Y.news(d, weekday)
    if text then S.news(text, {kind = "city", big = today.holiday ~= nil}) end
  end
  if special and cfg.days and hour >= 7 and hour < special.from and vh.store.get("told", 0) ~= d and not paused then
    vh.store.set("told", d)
    S.news(special.text, {kind = (special.what == "match" or special.what == "race") and "sport" or "city", area = S.area({x = special.x, y = special.y, z = 5})})
  end
end
local function late() return hour >= 18 and (weekday == 5 or weekday == 6 or today.holiday or today.season == "music") or hour < 6 and (weekday == 6 or weekday == 0 or today.season == "music") end      -- the nights before a day off
local function clockOf(k)                        -- the hour the curve of this kind goes by
  if not cfg.days then return hour end
  if k == "shop" and today.payday and hour >= 17 and hour < 22 then return 16 end      -- everybody has money in the pocket
  if k == "shop" then return (weekday == 0 or today.holiday) and hour >= 18 and math.max(hour, 21) or hour end
  if k ~= "work" and late() then return (hour + 22) % 24 end
  return hour
end
local function crowd(pos)                        -- are you where something is on? an hour before to an hour after
  local e = cfg.days and special
  return e and pos and hour >= e.from - 1 and hour < e.till + 1 and math.sqrt((pos.x - e.x) ^ 2 + (pos.y - e.y) ^ 2) <= AROUND and e or nil
end

local nextLook, nextLine, lastLine = 0, 0, ""
vh.on("match_day", function(_, v)                -- Match day has a league of its own: its match, its stadium
  if type(v) ~= "table" or type(v.name) ~= "string" or not tonumber(v.x) or not tonumber(v.y) or special and special.what ~= "match" then return end
  local from = math.floor(tonumber(v.from) or 15)
  special = {what = "match", name = v.name, x = v.x + 0.0, y = v.y + 0.0, from = from, till = from + 3, text = string.format("Big day at %s: it starts at %d:00, the streets around it will be full", v.name, from)}
end)
local storm                                      -- {state = "warning" or "on", at}: Storm season; people stay at home, and nothing special takes place
vh.on("storm_state", function(_, v) if type(v) == "table" then storm = (v.state == "warning" or v.state == "on") and {state = v.state, at = S.minute()} or nil end end)
vh.on("save_loaded", function() storm = nil vh.emit("storm_ask", {from = "city-rhythm"}) end)      -- another sky: Storm season says it again
vh.after(5000, function() vh.emit("storm_ask", {from = "city-rhythm"}) end)      -- switched on in the middle of a storm
local STORM = {warning = {0.6, 0.8}, on = {0.2, 0.35}}      -- people, traffic
-- The cars are City traffic's only while its rush hour is on: it says so every 5 s ("rush_hour"). Until 0.5.0 it stood aside as soon as
-- City traffic ran, whose rush hour is off at first: then nobody thinned the traffic at night or in a storm.
local rushAt = -1e9
vh.on("rush_hour", function(_, v) rushAt = type(v) == "table" and v.on == true and vh.ticks() or -1e9 end)
local function theirs() return vh.ticks() - rushAt < 15000 and vh.better ~= nil and vh.better.running("city-traffic") == true end
local rule                                       -- the day until which the town meeting wants fewer cars (City services, "town_rule")
vh.on("town_rule", function(_, v) if type(v) == "table" then rule = v.id == "cars" and tonumber(v.till) or nil end end)
vh.on("town_rule_ask", function() vh.emit("town_rule_obey", {from = "city-rhythm", ids = not theirs() and cfg.traffic and {"cars"} or {}}) end)
vh.after(2500, function() vh.emit("town_rule_ask", {}) end)
local modeAt = -1e9
vh.on("mode_on", function(_, v) if type(v) == "table" then modeAt = v.on == true and vh.ticks() or -1e9 end end)      -- a mode with rules of its own (Outbreak), said every three seconds: the streets are its own
local here                                       -- the special day you stand in the middle of
local function look(now)
  local ped = me()
  if not ped then return end
  local mission = vh.has("mission") and vh.mission()
  paused = mission == true or now - modeAt < 10000
  hour = n("CLOCK::GET_CLOCK_HOURS") or 12
  rain = cfg.rain and clamp(tonumber(n("MISC::GET_RAIN_LEVEL")) or 0, 0, 1) or 0
  local pos = n("ENTITY::GET_ENTITY_COORDS", ped, true)
  area, kind = place(pos)
  if cfg.days then lookDay() end
  if storm and S.minute() - storm.at > 2880 then storm = nil end      -- nobody said that it is over
  here = not (storm and storm.state == "on") and crowd(pos) or nil
  local row, at = CURVE[kind][1], clockOf(kind)
  for _, r in ipairs(CURVE[kind]) do if at >= r[1] then row = r end end
  if here then row = {0, 1, 1, 1}
  elseif cfg.days and (weekday == 0 or weekday == 6 or today.holiday) then
    if kind == "work" then row = {row[1], row[2] * .5, row[3] * .6, row[4] * .6}
    elseif kind == "night" and hour >= 10 and hour < 20 then row = {row[1], 1, 1, 1}
    elseif today.holiday and kind == "town" and hour >= 10 and hour < 23 then row = {row[1], 1, 1, 1} end
  end
  local s = cfg.strength / 100
  local function ease(f) return clamp(1 - (1 - f) * s, 0.15, 1) end
  want[1] = cfg.people and ease(row[2] * (1 - 0.6 * rain)) or 1
  want[2] = cfg.traffic and not theirs() and ease(row[3] * (1 - 0.15 * rain)) * (rule and rule >= S.day() and 0.8 or 1) or 1
  want[3] = cfg.parked and ease(row[4]) or 1
  local bad = storm and cfg.rain and STORM[storm.state]
  if bad then
    if cfg.people then want[1] = math.max(0.1, want[1] * bad[1]) end
    if want[2] < 1 or cfg.traffic and not theirs() then want[2] = math.max(0.15, want[2] * bad[2]) end
  end
  local line = string.format("%s (%s) at %d h, rain %.1f: people x%.2f, traffic x%.2f, parked cars x%.2f%s", area or "no named area", KIND[kind], hour, rain,
    want[1], want[2], want[3], (cfg.days and ", " .. WEEK[weekday] or "") .. (here and ", " .. here.what .. " day" or "") .. (bad and ", storm " .. storm.state or "") .. (paused and ", paused for a mission" or ""))
  if line ~= lastLine and now >= nextLine then nextLine = now + 60000; lastLine = line; vh.log("city-rhythm: " .. line) end
end
local SPEED = 0.25                               -- of the whole a second: at any frame rate four seconds from full to empty
local last = vh.ticks()
vh.on_frame(function()
  local now = vh.ticks()
  local most = SPEED * clamp(now - last, 0, 250) / 1000    -- slow frames in full; after a pause: no jump
  last = now
  if now >= nextLook then nextLook = now + 5000; look(now) end
  if paused then return end
  for i = 1, 3 do now3[i] = now3[i] + clamp(want[i] - now3[i], -most, most) end
  if now3[1] < 0.99 then
    n("PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME", now3[1])
    n("PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME", now3[1])
  end
  if now3[2] < 0.99 then
    n("VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", now3[2])
    n("VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", now3[2])
  end
  if now3[3] < 0.99 then n("VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", now3[3]) end
end)

local build
local function set(k, v) cfg[k] = v; save(); nextLook = 0; build() end
build = function()
  page:clear()
  page:section("Now")
  page:status("Place", function() return (area or "no named area") .. " (" .. KIND[kind] .. ")" end)
  page:status("Clock and rain", function() return hour .. " h, rain " .. math.floor(rain * 100 + 0.5) .. " %" end)
  page:status("People", function() return paused and "paused for a mission" or math.floor(now3[1] * 100 + 0.5) .. " % of what the game puts there" end)
  page:status("Traffic", function()
    return theirs() and cfg.traffic and "left to City traffic" or math.floor(now3[2] * 100 + 0.5) .. " %"
  end)
  page:status("Today", function()
    if not cfg.days then return "every day is the same" end
    return WEEK[weekday] .. (special and ", " .. special.what .. " at " .. special.name .. ", " .. special.from .. " to " .. special.till .. " h" or "")
  end)
  page:status("The year", function()
    if not cfg.year or not cfg.days then return "switched off" end
    local name, at = Y.next(S.day())
    return (today.holiday and today.holiday .. ", offices closed" or today.season and Y.names[today.season] or "an ordinary week") .. (today.payday and ", payday" or "") .. (at > S.day() and "; " .. name .. " in " .. at - S.day() .. " days" or "")
  end)
  page:section("Work for nothing")
  page:status("You have helped", function() local j = V.job() return V.total .. " times" .. (j and "; they expect you: " .. j.name or "") end)
  if V.job() then page:action("I cannot come after all", function() V.off("They understand. Nothing is lost") build() end)
  else for _, k in ipairs({"bank", "shelter", "beach"}) do page:action(V.kinds[k].name, function() V.sign(k) build() end) end end
  page:help("In testing. No money, between nine and five, about one minute with your hands and one question. The city remembers it, and after three times they give their word for you, before a judge, too.")
  page:section("What follows the clock")
  page:toggle("People", cfg.people, function(v) set("people", v) end)
  page:toggle("Traffic", cfg.traffic, function(v) set("traffic", v) end)
  page:help("While the City traffic part runs, its own rush hour sets the traffic and this row waits.")
  page:toggle("Parked cars", cfg.parked, function(v) set("parked", v) end)
  page:help("Car parks of shops and workplaces empty at night.")
  page:toggle("Rain empties the streets", cfg.rain, function(v) set("rain", v) end)
  page:toggle("The kind of place counts", cfg.place, function(v) set("place", v) end)
  page:help("Nightlife stays busy after midnight, shops are dead after closing time, workplaces at night, the country early. Off: every place follows the town's clock.")
  page:toggle("Weekends and special days", cfg.days, function(v) if not v then S.undate("holiday") end set("days", v) end)
  page:help("Friday and Saturday nights end two hours later, the beach is full at the weekend and the offices are half empty. Around a match in a stadium and around a market the streets stay full. The news say when.")
  page:toggle("The year", cfg.year, function(v) day = 0 if not v then today = {} S.undate("holiday") end set("year", v) end)
  page:help("In testing. Eight weeks long: four holidays with double pay, a payday every second Friday, race week, music week and storm season. Needs the row above.")
  page:slider("Strength", 25, 100, 25, cfg.strength, function(v) cfg.strength = v; save(); nextLook = 0 end, "%")
  page:help("100 %: at four in the morning a third of the people are left. 50 %: two thirds.")
end
build()
local working = false
vh.every(1000, function()
  local ped = me()
  if ped and V.job() then V.tick(ped) end
  if working ~= (V.job() ~= nil) then working = V.job() ~= nil build() end
end)
-- Double pay on a holiday: the other half of every wage comes from here, up to $3,000 a day, so that no job has to know of it. The day's sum
-- and what is still owed are kept: switching the part off and on gives no second $3,000, and money that is refused waits (tried every 20 s).
local double = vh.store.get("double", nil)
if type(double) ~= "table" then double = {} end
double.day, double.sum, double.owed = tonumber(double.day) or 0, tonumber(double.sum) or 0, math.max(0, tonumber(double.owed) or 0)
local triedAt = -1e9
local function payDouble()
  triedAt = vh.ticks()
  local sum = math.floor(math.min(double.owed or 0, 5000))
  if sum < 1 or not vh.cash_add or vh.has("mission") and vh.mission() == true then return end
  if not vh.cash_add(sum) and not vh.bank_add(sum) then return end
  double.owed = double.owed - sum
  vh.store.set("double", double)
  vh.emit("income", {from = "city-rhythm", what = "holiday pay", sum = sum, kind = "wage"})
  vh.notify("Holiday pay: $" .. sum .. " more")
end
vh.on("income", function(_, v)
  if type(v) ~= "table" or v.kind ~= "wage" or v.from == "city-rhythm" or not today.holiday or not cfg.year or not cfg.days then return end
  local d = S.day()
  if double.day ~= d then double.day, double.sum = d, 0 end
  local more = math.floor(math.min(tonumber(v.sum) or 0, 3000 - double.sum))
  if more < 1 or not vh.cash_add then return end
  double.sum, double.owed = double.sum + more, (double.owed or 0) + more
  vh.store.set("double", double)
  vh.after(1500, payDouble)
end)
vh.every(5000, function() if (double.owed or 0) >= 1 and vh.ticks() - triedAt >= 20000 then payDouble() end end)
vh.on("city_day_ask", function() if cfg.year and cfg.days then Y.tell(S.day(), weekday) end end)
vh.on("date_ask", function() if cfg.year and cfg.days then Y.date(S.day()) end V.date() end)
vh.on("day_ask", function()
  if not cfg.year or not cfg.days then return end
  local o = Y.of(S.day(), weekday)
  local text = o.holiday and o.holiday .. ": offices are closed, work pays double" or o.payday and "payday" or o.season and Y.names[o.season]
  if text then vh.emit("day_line", {from = "City rhythm", text = text}) end
end)
vh.on("contacts_ask", function()
  local acts, j = {}, V.job()
  if j then acts[1] = {act = "off", text = "I cannot come after all"}
  else for i, k in ipairs({"bank", "shelter", "beach"}) do acts[i] = {act = k, text = V.kinds[k].name, why = V.why()} end end
  vh.emit("contacts", {from = "city-rhythm", list = {{id = "volunteer", name = "Helping hands", sub = j and "They expect you: " .. j.name or "Work for nothing", acts = acts}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= "city-rhythm" then return end
  if v.act == "off" then V.off("They understand. Nothing is lost") elseif V.kinds[v.act] then V.sign(v.act) end
end)
vh.on("player_spawned", function() V.spawned() day = 0 end)      -- down, arrested, another save: a promise to help stands, only the work in hand begins again
vh.on_stop(function() V.stop() end)

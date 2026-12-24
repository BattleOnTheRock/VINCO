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
def("people", true); def("traffic", true); def("parked", true); def("rain", true); def("place", true); def("strength", 100); def("days", true)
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
  if d ~= day or not special and cfg.days then day, special = d, specialOf(d, weekday) end
  if special and cfg.days and hour >= 7 and hour < special.from and vh.store.get("told", 0) ~= d and not paused then
    vh.store.set("told", d)
    S.news(special.text, {kind = special.what == "match" and "sport" or "city", area = S.area({x = special.x, y = special.y, z = 5})})
  end
end
local function late() return hour >= 18 and (weekday == 5 or weekday == 6) or hour < 6 and (weekday == 6 or weekday == 0) end      -- the nights before a day off
local function clockOf(k)                        -- the hour the curve of this kind goes by
  if not cfg.days then return hour end
  if k == "shop" then return weekday == 0 and hour >= 18 and math.max(hour, 21) or hour end
  if k ~= "work" and late() then return (hour + 22) % 24 end
  return hour
end
local function crowd(pos)                        -- are you where something is on? an hour before to an hour after
  local e = cfg.days and special
  return e and pos and hour >= e.from - 1 and hour < e.till + 1 and math.sqrt((pos.x - e.x) ^ 2 + (pos.y - e.y) ^ 2) <= AROUND and e or nil
end

local nextLook, nextLine, lastLine = 0, 0, ""
local here                                       -- the special day you stand in the middle of
local function look(now)
  local ped = me()
  if not ped then return end
  local mission = vh.has("mission") and vh.mission()
  paused = mission == true
  hour = n("CLOCK::GET_CLOCK_HOURS") or 12
  rain = cfg.rain and clamp(tonumber(n("MISC::GET_RAIN_LEVEL")) or 0, 0, 1) or 0
  local pos = n("ENTITY::GET_ENTITY_COORDS", ped, true)
  area, kind = place(pos)
  if cfg.days then lookDay() end
  here = crowd(pos)
  local row, at = CURVE[kind][1], clockOf(kind)
  for _, r in ipairs(CURVE[kind]) do if at >= r[1] then row = r end end
  if here then row = {0, 1, 1, 1}
  elseif cfg.days and (weekday == 0 or weekday == 6) then
    if kind == "work" then row = {row[1], row[2] * .5, row[3] * .6, row[4] * .6}
    elseif kind == "night" and hour >= 10 and hour < 20 then row = {row[1], 1, 1, 1} end
  end
  local s = cfg.strength / 100
  local function ease(f) return clamp(1 - (1 - f) * s, 0.15, 1) end
  want[1] = cfg.people and ease(row[2] * (1 - 0.6 * rain)) or 1
  want[2] = cfg.traffic and not (vh.better and vh.better.running("city-traffic")) and ease(row[3] * (1 - 0.15 * rain)) or 1
  want[3] = cfg.parked and ease(row[4]) or 1
  local line = string.format("%s (%s) at %d h, rain %.1f: people x%.2f, traffic x%.2f, parked cars x%.2f%s", area or "no named area", KIND[kind], hour, rain,
    want[1], want[2], want[3], (cfg.days and ", " .. WEEK[weekday] or "") .. (here and ", " .. here.what .. " day" or "") .. (paused and ", paused for a mission" or ""))
  if line ~= lastLine and now >= nextLine then nextLine = now + 60000; lastLine = line; vh.log("city-rhythm: " .. line) end
end
local SPEED = 0.25                               -- of the whole a second: at any frame rate four seconds from full to empty
local last = vh.ticks()
vh.on_frame(function()
  local now = vh.ticks()
  local most = SPEED * clamp(now - last, 0, 100) / 1000    -- after a pause: no jump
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
    return vh.better and vh.better.running("city-traffic") and cfg.traffic and "left to City traffic" or math.floor(now3[2] * 100 + 0.5) .. " %"
  end)
  page:status("Today", function()
    if not cfg.days then return "every day is the same" end
    return WEEK[weekday] .. (special and ", " .. special.what .. " at " .. special.name .. ", " .. special.from .. " to " .. special.till .. " h" or "")
  end)
  page:section("What follows the clock")
  page:toggle("People", cfg.people, function(v) set("people", v) end)
  page:toggle("Traffic", cfg.traffic, function(v) set("traffic", v) end)
  page:help("While the City traffic part runs, its own rush hour sets the traffic and this row waits.")
  page:toggle("Parked cars", cfg.parked, function(v) set("parked", v) end)
  page:help("Car parks of shops and workplaces empty at night.")
  page:toggle("Rain empties the streets", cfg.rain, function(v) set("rain", v) end)
  page:toggle("The kind of place counts", cfg.place, function(v) set("place", v) end)
  page:help("Nightlife stays busy after midnight, shops are dead after closing time, workplaces at night, the country early. Off: every place follows the town's clock.")
  page:toggle("Weekends and special days", cfg.days, function(v) set("days", v) end)
  page:help("Friday and Saturday nights end two hours later, the beach is full at the weekend and the offices are half empty. Around a match in a stadium and around a market the streets stay full. The news say when.")
  page:slider("Strength", 25, 100, 25, cfg.strength, function(v) cfg.strength = v; save(); nextLook = 0 end, "%")
  page:help("100 %: at four in the morning a third of the people are left. 50 %: two thirds.")
end
build()

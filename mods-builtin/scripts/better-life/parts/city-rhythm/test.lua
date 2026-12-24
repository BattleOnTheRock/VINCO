-- Test of City rhythm (docs/mod-tests.md): the clock, the rain and the place are set by the test, and what the game is told
-- about people, traffic and parked cars must follow. The clock of the game itself is not touched.
local PEOPLE, SCENES = "PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME", "PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME"
local TRAFFIC, RANDOM = "VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", "VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME"
local PARKED = "VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME"
local TOWN, NIGHT, SHOP, WORK, COUNTRY = {-6952, 227}, {1354, 889}, {-320, 719}, {723, -525}, {-5772, 5352}
local NOWHERE = {20000, 20000}
local now, want = T.need("now3"), T.need("want")
local at, hour, rain, mission, traffic                       -- the city of the running case

local function city()
  at, hour, rain, mission, traffic = NOWHERE, 12, 0.0, false, false
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at[1] + 0.0, y = at[2] + 0.0, z = 10.0} end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end)
  T.fake("MISC::GET_RAIN_LEVEL", function() return rain end)
  T.fakeVh("mission", function() return mission end)
  T.fakeVh("better", {running = function(id) return id == "city-traffic" and traffic end})
  T.keep(now) T.keep(T.need("cfg"))
  T.need("cfg").days = false                                -- every day the same, unless a case is about the days
  T.later(function() T.set("nextLook", 0) end)
end
-- what the game is told once the city has settled: people, traffic, parked cars; 1 = left alone
local function told()
  T.set("nextLook", 0) T.wait(60)
  for i = 1, 3 do now[i] = want[i] end                       -- the slow way there has a case of its own
  T.mark() T.wait(60)
  local function last(name) return T.called(name) > 0 and T.last(name) or 1 end
  if last(PEOPLE) ~= last(SCENES) or last(TRAFFIC) ~= last(RANDOM) then T.fail("the pairs go together", string.format("people %.2f and %.2f, traffic %.2f and %.2f", last(PEOPLE), last(SCENES), last(TRAFFIC), last(RANDOM))) end
  return last(PEOPLE), last(TRAFFIC), last(PARKED)
end
local function text(p, t, c) return string.format("people x%.2f, traffic x%.2f, parked cars x%.2f", p, t, c) end

T.case("a day in town", function()
  city()
  local p, t, c = {}, {}, {}
  for _, h in ipairs({4, 8, 12, 17, 20, 23}) do hour = h p[h], t[h], c[h] = told() T.value("town at " .. h .. " h", text(p[h], t[h], c[h])) end
  T.near("four in the morning: a third of the people", p[4], .35, .03)
  T.ok("rush hour, morning and evening: all of it", p[8] == 1 and t[8] == 1 and p[17] == 1 and t[17] == 1, text(p[17], t[17], c[17]))
  T.ok("noon is a little quieter", p[12] < 1 and p[12] > .8 and t[12] < 1 and t[12] > .7, text(p[12], t[12], c[12]))
  T.ok("the evening empties the streets", p[20] < p[17] and p[23] < p[20] and p[4] < p[23] and t[23] < t[20], string.format("20 h x%.2f, 23 h x%.2f, 4 h x%.2f", p[20], p[23], p[4]))
  T.ok("the page says it", T.says("Clock and rain") == "23 h, rain 0 %" and T.says("People") == "55 % of what the game puts there", T.says("Clock and rain") .. "; " .. T.says("People"))
end)

T.case("each kind of place", function()
  city()
  local function here(spot, h) at, hour = spot, h local p, t, c = told() return p, t, c, text(p, t, c) end
  local p, _, _, s = here(NIGHT, 1)
  T.ok("Ocean Beach after midnight: busy", p >= .85 and T.says("Place") == "Ocean Beach (nightlife)", T.says("Place") .. ", " .. s)
  p, _, _, s = here(NIGHT, 5)
  T.ok("and asleep before the morning", p < .5, s)
  local c, q
  p, _, c, s = here(SHOP, 23)
  T.ok("shops after closing time: dead, the car park empty", p <= .35 and c <= .5 and T.says("Place") == "Panos Plaza (shops)", T.says("Place") .. ", " .. s)
  p, _, c, s = here(SHOP, 14)
  T.ok("shops in the afternoon: full", p == 1 and c == 1, s)
  p, _, c, s = here(WORK, 22)
  T.ok("work at night: nobody", p <= .35 and c <= .5 and T.says("Place") == "Port Vice City (work)", T.says("Place") .. ", " .. s)
  p, _, _, s = here(COUNTRY, 22)
  local place = T.says("Place")
  q = here(NOWHERE, 21)
  T.ok("the country goes to bed early", p < q and place == "Manifest Canyon (country)", place .. ", " .. s .. string.format(", town at 21 h x%.2f", q))
  here(TOWN, 12)
  T.ok("a part of town with the town's hours", T.says("Place") == "Capri (town)", T.says("Place"))
  T.toggle("The kind of place counts", false)
  p, _, _, s = here(NIGHT, 1)
  T.ok("switched off, the beach follows the town's clock", math.abs(p - .35) < .03 and T.says("Place") == "no named area (town)", s)
end)

T.case("where one place ends", function()
  city()
  local place, malls = T.need("place"), T.need("MALLS")
  T.ok("fifteen shopping centres, and a kind for every name", #malls == 15 and T.need("DISTRICTS")["Ocean Beach"] == "night" and T.need("DISTRICTS")["Port Vice City"] == "work", #malls .. " centres")
  for name, kind in pairs(T.need("DISTRICTS")) do if not T.need("CURVE")[kind] then T.fail("a kind nobody knows", name .. ": " .. kind) end end
  local part = "Ocean Beach"
  T.fakeVh("street", function() return "Some street", nil, part end)
  local m = malls[1]
  local function at_(d) return table.concat({tostring((place({x = m.x + d, y = m.y, z = 5}))), select(2, place({x = m.x + d, y = m.y, z = 5}))}, "/") end
  T.ok("199 m from a shopping centre: its hours", at_(199) == m.name .. "/shop", at_(199))
  T.ok("201 m: those of the part of town", at_(201) == "Ocean Beach/night", at_(201))
  part = "A name without a line"
  T.ok("a name without a line is town", at_(5000) == part .. "/town", at_(5000))
  part = nil
  T.ok("no name: town", at_(5000) == "nil/town", at_(5000))
  T.toggle("The kind of place counts", false)
  T.ok("switched off: town, at a shopping centre too", at_(0) == "nil/town", at_(0))
end)

T.case("rain empties the streets", function()
  city()
  local p, t = {}, {}
  for i, r in ipairs({0.0, .5, 1.0}) do rain = r p[i], t[i] = told() end
  T.ok("the more rain, the fewer people", p[2] < p[1] and p[3] < p[2] and p[3] < .5, string.format("x%.2f, x%.2f, x%.2f", p[1], p[2], p[3]))
  T.ok("cars mind it less", t[3] < t[1] and t[3] > .6, string.format("x%.2f, x%.2f", t[1], t[3]))
  T.ok("the page says it", T.says("Clock and rain") == "12 h, rain 100 %", T.says("Clock and rain"))
  T.toggle("Rain empties the streets", false)
  T.near("switched off: as in the sun", told(), p[1], .001)
end)

T.case("each row on its own", function()
  city()
  at, hour = SHOP, 2
  local p, t, c = told()
  T.ok("a shopping centre at two in the morning: all three thinned", p < .5 and t < .5 and c < .5, text(p, t, c))
  T.toggle("People", false) p, t, c = told()
  T.ok("People off: only they stay", p == 1 and t < .5 and c < .5, text(p, t, c))
  T.toggle("People", true) T.toggle("Traffic", false) p, t, c = told()
  T.ok("Traffic off", p < .5 and t == 1 and c < .5, text(p, t, c))
  T.toggle("Traffic", true) T.toggle("Parked cars", false) p, t, c = told()
  T.ok("Parked cars off", p < .5 and t < .5 and c == 1, text(p, t, c))
end)

T.case("strength", function()
  city()
  hour = 4
  for _, s in ipairs({{100, 1 / 3}, {50, 2 / 3}}) do
    T.slide("Strength", s[1])
    T.near(s[1] .. " %: what the page promises for four in the morning", told(), s[2], .04)
  end
  T.slide("Strength", 100) at, rain = COUNTRY, 1.0
  T.ok("never quite empty", told() >= .15, "the country at four in the rain")
end)

T.case("while City traffic runs", function()
  city()
  hour, traffic = 4, true
  local p, t = told()
  T.ok("the cars are left to its rush hour, the people are not", t == 1 and p < .5 and T.says("Traffic") == "left to City traffic", text(p, t, 1))
end)

T.case("a mission keeps its crowd", function()
  city()
  hour, mission = 4, true
  local p, t, c = told()
  T.ok("nothing is thinned", p == 1 and t == 1 and c == 1 and T.says("People") == "paused for a mission", text(p, t, c))
  mission = false p = told()
  T.ok("afterwards it is night again", p < .5, string.format("x%.2f", p))
end)

T.case("no jumps", function()
  city()
  T.set("nextLook", 0) T.wait(60)
  for i = 1, 3 do now[i] = 1 end
  hour = 4 T.set("nextLook", 0) T.wait(1)
  local was, most, frames, from, since = now[1], 0, 0, now[1], vh.ticks()
  for _ = 1, 30 do T.wait(1) most, was, frames = math.max(most, was - now[1]), now[1], frames + 1 end
  local took = math.max(vh.ticks() - since, 1) / 1000
  T.ok("the streets empty slowly", most > 0 and most <= .25 * math.max(took / frames * 3, .0324) and now[1] >= .35 - .001, string.format("%.4f at most from frame to frame, x%.2f after %d", most, now[1], frames))
  T.near("a quarter of the way each second, at any frame rate", (from - now[1]) / took, .25, .05)
end)

T.case("a weekend is not a workday", function()
  city()
  local day, week = 14, 2
  T.fake("CLOCK::GET_CLOCK_DAY_OF_WEEK", function() return week end)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.set("special", nil) T.set("day", 0) T.later(function() T.set("special", nil) T.set("day", 0) end)
  T.toggle("Weekends and special days", true)
  local venues, malls = T.need("VENUES"), T.need("MALLS")
  T.set("VENUES", {}) T.set("MALLS", {}) T.later(function() T.set("VENUES", venues) T.set("MALLS", malls) end)
  local spots, x = {{"town", TOWN}, {"beach", NIGHT}, {"work", WORK}}, {}
  for _, w in ipairs({2, 6}) do                              -- a Tuesday and a Saturday
    week = w x[w] = {}
    for _, s in ipairs(spots) do
      x[w][s[1]] = {}
      for _, h in ipairs({12, 19, 23, 1}) do at, hour = s[2], h x[w][s[1]][h] = told() end
      local v = x[w][s[1]] T.value(string.format("people, %s, %s, at 12, 19, 23 and 1 h", w == 2 and "Tuesday" or "Saturday", s[1]), string.format("%.2f %.2f %.2f %.2f", v[12], v[19], v[23], v[1]))
    end
  end
  T.ok("town: the night starts later", x[6].town[19] > x[2].town[19] and x[6].town[23] > x[2].town[23] and x[6].town[1] > x[2].town[1], string.format("%.2f and %.2f at 23 h", x[2].town[23], x[6].town[23]))
  T.ok("the beach is full by day", x[2].beach[12] < 1 and x[6].beach[12] == 1)
  T.ok("the offices are half empty", x[6].work[12] <= x[2].work[12] * .5 + .01, string.format("%.2f and %.2f", x[2].work[12], x[6].work[12]))
  week, at, hour = 0, SHOP, 19 T.set("MALLS", {{name = "Panos Plaza", x = SHOP[1], y = SHOP[2]}}) T.ok("shops on a Sunday evening: closed", told() <= .35, string.format("x%.2f", (told())))
  T.toggle("Weekends and special days", false) week, at, hour = 6, NIGHT, 12 T.ok("switched off: a Saturday is a day like any other", told() < 1 and T.says("Today") == "every day is the same", T.says("Today"))
end)
T.case("special days", function()
  city()
  local day, week = 10, 3
  T.fake("CLOCK::GET_CLOCK_DAY_OF_WEEK", function() return week end)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.set("special", nil) T.set("day", 0) T.later(function() T.set("special", nil) T.set("day", 0) end)
  local was = vh.store.get("city-rhythm.told") T.later(function() vh.store.set("city-rhythm.told", was) end) vh.store.set("city-rhythm.told", 0)
  T.toggle("Weekends and special days", true)
  T.ok("eight stadiums and tracks", #T.need("VENUES") == 8, #T.need("VENUES") .. "")
  hour = 8 T.mark() told()
  T.mark() vh.store.set("city-rhythm.told", 0) T.set("nextLook", 0) T.wait(60)
  local e = T.need("special") local k, v = T.sent("news")
  T.ok("a Wednesday: a match, and the news say so in the morning", e and e.what == "match" and k == 1 and v.kind == "sport" and v.text:find(e.name, 1, true) and v.text:find("19:00", 1, true), v and v.text or "no news")
  T.set("nextLook", 0) T.wait(60) T.ok("once", T.sent("news") == 1)
  hour, at = 22, {e.x + 300, e.y} local p, t, c = told()
  T.ok("around the stadium nothing is thinned out", p == 1 and t == 1 and c == 1, text(p, t, c))
  at = {e.x + 600, e.y} p = told() T.ok("600 m off it is an ordinary evening", p < 1, string.format("x%.2f", p))
  hour, at = 23, {e.x + 300, e.y} p = told() T.ok("two hours after the end too", p < 1, string.format("x%.2f", p))
  T.ok("the page names it", T.says("Today"):find("Wednesday, match at " .. e.name, 1, true) == 1, T.says("Today"))
  day, week, hour = 12, 5, 8 vh.store.set("city-rhythm.told", 0) T.mark() told() e = T.need("special") k, v = T.sent("news")
  T.ok("a Friday: a market at a shopping centre", e.what == "market" and T.says("Today"):find("market at", 1, true) ~= nil, T.says("Today"))
  day, week = 13, 1 told() T.ok("a Monday has nothing", T.need("special") == nil and T.says("Today") == "Monday", T.says("Today"))
end)

T.case("the city itself", function()
  local ME = vh.native("PLAYER::PLAYER_PED_ID")
  T.set("nextLook", 0) T.wait(100)
  T.log("value", "here: " .. T.says("Place") .. ", " .. T.says("Clock and rain") .. ", people " .. T.says("People") .. ", traffic " .. T.says("Traffic"))
  local pos = vh.native("ENTITY::GET_ENTITY_COORDS", ME, true)
  local _, _, part = vh.street(pos)
  local shown = T.says("Place")
  T.ok("where you stand is told by the map", shown:find("(shops)", 1, true) ~= nil or shown:find(part or "no named area", 1, true) == 1, shown)
  T.shot("streets-now")
end)

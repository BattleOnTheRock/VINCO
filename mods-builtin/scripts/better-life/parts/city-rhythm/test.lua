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
  T.need("cfg").year = false T.set("today", {})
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

T.case("the town meeting wants fewer cars", function()
  city() hour = 17 local _, before = told() T.mark() T.emit("town_rule_ask", {}) T.wait(60) local _, o = T.sent("town_rule_obey") T.ok("it says that it can", o and o.ids[1] == "cars")
  T.emit("town_rule", {id = "cars", till = T.need("S").day() + 3}) T.wait(60) local _, less = told() T.near("a fifth fewer", less, before * .8, .02) T.emit("town_rule", {id = "cars", till = T.need("S").day() - 1}) T.wait(60) local _, late = told() T.near("over", late, before, .02) T.emit("town_rule", {}) T.wait(60)
end)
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
  hour, traffic = 4, true T.later(function() pcall(T.set, "rushAt", -1e9) end)
  local p, t = told()
  T.ok("its rush hour is off: the cars are thinned here all the same", t < .5 and p < .5 and T.says("Traffic") ~= "left to City traffic", text(p, t, 1))
  T.emit("rush_hour", {from = "city-traffic", on = true}) T.wait(60) p, t = told()
  T.ok("the cars are left to its rush hour, the people are not", t == 1 and p < .5 and T.says("Traffic") == "left to City traffic", text(p, t, 1))
  T.emit("rush_hour", {from = "city-traffic", on = false}) T.wait(60) p, t = told() T.ok("its rush hour goes off: the cars are back here at once", t < .5, text(p, t, 1))
  T.emit("rush_hour", {from = "city-traffic", on = true}) T.wait(60) traffic = false p, t = told() T.ok("City traffic itself goes off: the same", t < .5, text(p, t, 1))
end)

T.case("a mission keeps its crowd", function()
  city()
  hour, mission = 4, true
  local p, t, c = told()
  T.ok("nothing is thinned", p == 1 and t == 1 and c == 1 and T.says("People") == "paused for a mission", text(p, t, c))
  mission = false p = told()
  T.ok("afterwards it is night again", p < .5, string.format("x%.2f", p))
end)

T.case("a mode of its own has the streets", function()
  city()
  hour = 4
  T.later(function() T.emit("mode_on", {from = "test", on = false}) end)
  T.emit("mode_on", {from = "test", on = true}) T.wait(60) local p, t = told()
  T.ok("nothing is thinned here", p == 1 and t == 1, string.format("x%.2f", p))
  T.emit("mode_on", {from = "test", on = false}) T.wait(60) p = told()
  T.ok("afterwards it is night again", p < .5, string.format("x%.2f", p))
end)

T.case("no jumps", function()
  city()
  T.set("nextLook", 0) T.wait(60)
  for i = 1, 3 do now[i] = 1 end
  hour = 4 T.set("nextLook", 0) T.wait(1)
  local was, most, frames, from, since = now[1], 0, 0, now[1], vh.ticks()
  for _ = 1, 30 do T.wait(1) most, was, frames = math.max(most, was - now[1]), now[1], frames + 1 if was <= .45 then break end end      -- not beyond the end of the way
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

T.case("the year of the city", function()
  city()
  local Y, S = T.need("Y"), T.need("S") local d, week = 56 * 13000 + 3, 2 local real = S.day S.day = function() return d end T.later(function() S.day = real T.set("day", 0) T.set("special", nil) T.set("today", {}) end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_WEEK", function() return week end)
  local free, pay, seasons, starts = 0, 0, {}, 0
  for i = 0, 55 do local o = Y.of(56 * 13000 + i, i % 7) if o.holiday then free = free + 1 T.ok(o.holiday .. ": offices closed, double pay", o.closed and o.pay == 2) end if o.payday then pay = pay + 1 end if o.season then seasons[o.season] = (seasons[o.season] or 0) + 1 end if o.starts then starts = starts + 1 end end
  T.ok("eight weeks: four holidays, four paydays, three seasons", free == 4 and pay == 4 and seasons.race == 7 and seasons.music == 7 and seasons.storm == 14 and starts == 3, free .. " " .. pay .. " " .. starts)
  local cfg = T.need("cfg") cfg.days, cfg.year, hour, at = true, true, 8, WORK
  local was = vh.store.get("toldYear") T.later(function() vh.store.set("toldYear", was) end) T.set("day", 0) T.mark() local p = told()
  T.set("day", 0) vh.store.set("toldYear", 0) T.mark() T.set("nextLook", 0) T.wait(80) local k, c = T.sent("city_day") T.ok("everybody hears what day it is", k == 1 and c.holiday == "Founders' Day" and c.pay == 2 and c.closed == true, c and c.holiday)
  T.ok("the offices are half empty on a Tuesday", p <= .55, string.format("x%.2f", p)) T.ok("the page says so", T.says("The year"):find("Founders' Day, offices closed", 1, true) == 1, T.says("The year"))
  T.ok("the planner has the holiday", T.sent("date_add") == 1) T.mark() T.emit("day_ask", {}) T.wait(60) T.ok("and the morning, too", T.sent("day_line") >= 1)
  T.purse(100) T.mark() T.emit("income", {from = "taxi", what = "a shift", sum = 80, kind = "wage"}) T.emit("income", {from = "home", what = "rent", sum = 50, kind = "rent"}) T.wait(1700) T.ok("a wage is paid twice, rent is not", T.purse() == 180 and T.told("Holiday pay: $80"), "$" .. T.purse())
  T.emit("income", {from = "taxi", what = "a big shift", sum = 9000, kind = "wage"}) T.wait(1700) T.ok("three thousand a day at most", T.purse() == 3100, "$" .. T.purse())
  do                                                          -- money that neither the wallet nor the account takes waits, and the sum of the day is kept
    local add, bank = vh.cash_add, vh.bank_add T.set("double", {day = 0, sum = 0}) T.fakeVh("cash_add", function() return false, "full" end) T.fakeVh("bank_add", function() return false, "not now" end)
    T.emit("income", {from = "taxi", what = "a shift", sum = 80, kind = "wage"}) T.wait(1700) T.ok("refused by both: it is owed", T.need("double").owed == 80 and T.purse() == 3100, tostring(T.need("double").owed))
    T.fakeVh("cash_add", add) T.fakeVh("bank_add", bank) pcall(T.set, "triedAt", -1e9) T.mark() T.wait(5300) T.ok("then it comes, once", T.purse() == 3180 and T.need("double").owed == 0 and T.sent("income") == 1, "$" .. T.purse())
    T.wait(5300) T.ok("and not again", T.purse() == 3180, "$" .. T.purse()) T.ok("the sum of the day is in the store", type(T.need("_ENV").vh.store.get("double")) == "table" and T.need("_ENV").vh.store.get("double").sum == 80)
    T.purse(3100) T.later(function() T.need("_ENV").vh.store.delete("double") end)
  end
  T.set("double", {day = 0, sum = 0}) do local bank = vh.bank() T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.emit("income", {from = "taxi", what = "a shift", sum = 80, kind = "wage"}) T.wait(1700) T.ok("a full wallet: into the account", vh.bank() == bank + 80, vh.bank() - bank) end
  d, week = 56 * 13000 + 8, 0 T.set("day", 0) told() T.emit("income", {from = "taxi", what = "a shift", sum = 80, kind = "wage"}) T.wait(1700) T.ok("on other days: once", T.purse() == 3100) local e = T.need("special") T.ok("race week: a race every afternoon", e and e.what == "race" and e.from == 14, e and e.name)
  d = 56 * 13000 + 22 T.set("day", 0) told() e = T.need("special") T.ok("music week: a concert every evening", e and e.what == "concert" and e.from == 20, e and e.name)
  hour, at = 23, NIGHT p = told() week, d = 2, 56 * 13000 + 30 T.set("day", 0) local q = told() T.ok("and the nights are longer", p >= q, string.format("%.2f and %.2f", p, q))
  T.toggle("The year", false) d = 56 * 13000 + 3 T.set("day", 0) T.mark() told() T.ok("switched off: a day like any other", T.sent("city_day") == 0 and T.says("The year") == "switched off", T.says("The year"))
end)
T.case("a morning at the food bank", function()
  city()
  local V, S = T.need("V"), T.need("S") local d = 760010 hour = 10 local was = {} for k, f in pairs({day = function() return d end, free = function() return true end, car = function() return nil end}) do was[k], S[k] = S[k], f end
  local pose for k, f in pairs({pose = function(_, x) pose = x end, still = function() pose = nil end}) do was[k], S[k] = S[k], f end
  local vday = T.need("V") local H = T.need("H", "=volunteer") local hd = H.day H.day = S.day T.later(function() H.day = hd for k, f in pairs(was) do S[k] = f end end)
  local total, last, helped = V.total, vh.store.get("last"), vh.store.get("helped") T.later(function() V.stop() V.total = total vh.store.set("last", last) vh.store.set("helped", helped) end) vh.store.set("last", 0)
  T.fakeVh("road_near", function(v) return {x = v.x, y = v.y, z = 10.0}, 0 end)
  at = {-1382.8 + 100, -990.0} T.mark() T.press("Food bank") T.wait(60)
  T.ok("they expect you", V.job() ~= nil and V.job().name == "Church, Vice City" and T.sent("date_add") == 1 and T.told("between nine and five"), T.notices()) if not V.job() then return end
  T.wait(1100) at = {-1382.8, -990.0} T.wait(1200) T.ok("at the place: lend a hand", T.panel() ~= nil and T.panel().text == "Lend a hand", T.panel() and T.panel().text) T.answer("use") T.wait(60)
  T.ok("boxes first", pose == "box_up", pose) T.wait(6200) T.ok("then the shelves", pose == "shelf", pose) at = {-1382.8 + 5, -990.0} T.wait(2300) T.ok("you walk away: it waits for you", pose == nil and V.job() ~= nil) T.answer("use") T.wait(7200)
  T.ok("somebody asks for two bags", T.panel() ~= nil and T.panel().text:find("six at home", 1, true) ~= nil, T.panel() and T.panel().text) T.mark() T.answer("4") T.wait(7500)
  local k, v = T.sent("volunteered") local _, g = T.sent("deed") T.ok("done: the city hears of it, no money", V.job() == nil and k == 1 and v.kind == "bank" and g.what == "volunteer" and g.points == 5, g and g.points)
  V.total = 2 T.mark() T.emit("vouch_ask", {id = "j", n = 1}) T.wait(60) T.ok("twice: nobody gives their word yet", T.sent("vouch") == 0) V.total = 3 T.emit("vouch_ask", {id = "j", n = 1}) T.wait(60) local n, a = T.sent("vouch") T.ok("three times: they speak for you", n == 1 and a.id == "j" and a.list[1].trust == 65, a and a.list[1].trust)
  T.mark() T.press("Cleaning the beach") T.ok("once a day", V.job() == nil and T.told("Once a day"), T.notices()) d = d + 1 hour = 18 T.press("Cleaning the beach") T.wait(60) T.ok("in the evening: for tomorrow", V.job() and V.job().day == d + 1, V.job() and V.job().day)
  T.mark() T.emit("player_spawned", {}) T.wait(80) T.ok("down or arrested in between: the promise stands", V.job() ~= nil and V.job().day == d + 1)
  T.mark() T.emit("date_ask", {}) T.wait(80) local nd, dd = T.sent("date_add") T.ok("the Planner asks: the date is said again", nd == 1 and dd.id == "volunteer" and dd.day == d + 1, nd)
  d = d + 3 T.wait(1200) T.ok("not turned up: nothing is lost", V.job() == nil and T.told("managed without you"), T.notices())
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

T.case("a match of Match day", function()
  T.set("special", {what = "match", name = "x", x = 0, y = 0, from = 15, till = 18, text = ""}) T.later(function() T.set("special", nil) end)
  T.emit("match_day", {name = "Fleeca Field", x = 11, y = 22, from = 19, till = 21, home = "a", away = "b"}) T.wait(60)
  T.ok("its stadium counts", T.need("special").name == "Fleeca Field" and T.need("special").x == 11 and T.need("special").from == 19 and T.need("special").till == 22)
  T.set("special", {what = "market", name = "m", x = 0, y = 0, from = 9, till = 15, text = ""}) T.emit("match_day", {name = "Fleeca Field", x = 11, y = 22, from = 19}) T.wait(60)
  T.ok("a market stays a market", T.need("special").what == "market")
end)
T.case("a storm empties the streets", function()
  city() at = TOWN T.need("cfg").rain = true
  local p0, t0 = told()
  T.emit("storm_state", {state = "warning", level = 3}) T.wait(60) local p1, t1 = told() T.ok("with the warning people go home", p1 < p0 - 0.2 and t1 < t0, text(p1, t1, 1))
  T.emit("storm_state", {state = "on", level = 3}) T.wait(60) local p2, t2 = told() T.ok("in the storm hardly anybody is left", p2 <= 0.25 and t2 <= 0.4, text(p2, t2, 1))
  traffic = true T.emit("rush_hour", {from = "city-traffic", on = true}) T.wait(60) local p3, t3 = told() T.ok("the cars belong to City traffic while its rush hour is on", p3 == p2 and t3 == 1, text(p3, t3, 1)) traffic = false T.emit("rush_hour", {from = "city-traffic", on = false}) T.wait(60)
  T.emit("storm_state", {state = "over", level = 3}) T.wait(60) local p4 = told() T.near("over: as before", p4, p0, 0.01)
  T.emit("storm_state", {state = "on", level = 3}) T.wait(60) T.emit("storm_state", {state = "calm", level = 0}) T.wait(60) local p5 = told() T.near("the end was missed and Storm season says calm: as before, too", p5, p0, 0.01)
end)
T.case("another save, another sky", function()
  city() T.emit("storm_state", {state = "on", level = 3}) T.wait(60) T.mark() T.emit("save_loaded", {}) T.wait(60)
  T.ok("no storm is taken along, and Storm season is asked", T.need("storm") == nil and T.sent("storm_ask") == 1, T.sent("storm_ask"))
end)

-- Test of Weather display (docs/mod-tests.md): the menu's weather card comes and goes with the part, the line of its own says what the game has.
local ID, BUNDLE = "weather", "@better-life/main.lua"
local HASH, HOUR, MINUTE = "MISC::GET_PREV_WEATHER_TYPE_HASH_NAME", "CLOCK::GET_CLOCK_HOURS", "CLOCK::GET_CLOCK_MINUTES"
local OFF, INGAME, INMENU, BOTH = 1, 2, 3, 4
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end

-- the menu's row answers from here instead of the player's own one; every press is noted
local function menu(stands)
  T.fakeVh("weather", function() return nil end)      -- the natives answer; what the menu itself says has a case of its own
  T.fake("MISC::GET_RAIN_LEVEL", 0.0) T.fake("MISC::GET_WIND_SPEED", 1.7) T.set("rained", false)
  local m = {stands = stands, pressed = {}}
  T.fakeVh("row_state", function(_, row) if m.stands == nil then return nil, "no such row" end return row == "Weather widget", m.stands end)
  T.fakeVh("row", function(_, row, v) m.pressed[#m.pressed + 1] = row .. " = " .. tostring(v) m.stands = v return true, v end)
  local was = T.get("before")
  T.set("before", nil)
  T.later(function() T.set("before", was) vh.store.set("weather.cfg.before", was) end)
  return m
end
local function lines()                                       -- what it writes on the screen, on its way there
  local seen, real = {}, vh.draw_text
  T.fakeVh("draw_text", function(...) seen[#seen + 1] = {...} return real(...) end)
  T.fakeVh("shown", function(v) return seen.theirs == v end)
  return seen
end
local function now(name, h, m) T.fakeVh("weather", function() return nil end) T.fake(HASH, vh.joaat(name) & 0xFFFFFFFF) T.fake(HOUR, h) T.fake(MINUTE, m) T.wait(2300) return T.says("Now") end

T.case("the menu's weather card: on with the part, back as it was", function()
  T.keep(T.need("cfg"))
  for was, want in ipairs({[OFF] = INGAME, [INGAME] = INGAME, [INMENU] = BOTH, [BOTH] = BOTH}) do
    local m = menu(was)
    T.choose("Look", 1)
    T.ok("it stood on " .. was .. ": shown while you play", m.stands == want and #m.pressed == (was == want and 0 or 1), "stands on " .. tostring(m.stands) .. ", pressed: " .. table.concat(m.pressed, ", "))
    T.choose("Look", 2)
    T.ok("it stood on " .. was .. ": back for Simple", m.stands == was, "stands on " .. tostring(m.stands))
  end
end)

T.case("switched off, the row goes back", function()
  T.later(function() if not runs() then turn(true) end end)
  local m = menu(OFF)
  T.choose("Look", 1)
  T.ok("shown", m.stands == INGAME, "stands on " .. tostring(m.stands))
  turn(false)
  T.ok("off again", m.stands == OFF, "stands on " .. tostring(m.stands))
end)

T.case("switched off, the player's own row is back", function()
  local was = T.get("before")
  T.ok("it knows how the row stood", was ~= nil, tostring(was))
  local good, state = vh.row_state("View", "Weather widget")
  T.game("the menu's own weather card is on", good and (state == INGAME or state == BOTH), "View > Weather widget stands on " .. tostring(state))
  T.later(function() if not runs() then turn(true) end end)
  turn(false)
  good, state = vh.row_state("View", "Weather widget")
  T.ok("off: the row stands as before", not runs() and good and state == was, "stands on " .. tostring(state) .. ", before " .. tostring(was))
  turn(true)
  T.ok("the part is on again", runs() and T.get("before") == was, "remembers " .. tostring(T.get("before")))
end)

T.case("a menu without that row", function()
  T.keep(T.need("cfg"))
  local m = menu(nil)
  T.choose("Look", 1)
  T.ok("nothing is pressed, nothing breaks", #m.pressed == 0 and T.get("before") == nil, #m.pressed .. " presses")
end)

T.case("Simple: the weather by its name and the time", function()
  T.keep(T.need("cfg"))
  menu(OFF)
  T.fakeVh("weather_name", function(hash) return ({[vh.joaat("am_scattered_clouds_su")] = "Scattered clouds", [vh.joaat("am_clear")] = "Clear"})[hash] end)
  T.fakeVh("translate", function(text) return text == "Clear" and "Klar" or text end)
  local clock = false T.fakeVh("shown", function(v) return clock and v == "time" end)
  T.choose("Look", 2) T.toggle("Show the time (Simple)", true)
  T.ok("scattered clouds at five past seven", now("am_scattered_clouds_su", 7, 5) == "Scattered clouds   07:05", T.says("Now"))
  clock = true T.ok("the menu shows the time: only the weather", now("am_scattered_clouds_su", 7, 5) == "Scattered clouds", T.says("Now")) clock = false
  T.ok("clear at 23:59, in the menu's language", now("am_clear", 23, 59) == "Klar   23:59", T.says("Now"))
  T.ok("a weather nobody knows", now("no_such_weather", 0, 0) == "Weather   00:00", T.says("Now"))
  T.fake(HASH, nil) T.wait(2300)
  T.ok("the game does not say", T.says("Now") == "Weather   00:00", T.says("Now"))
  T.toggle("Show the time (Simple)", false)
  T.ok("without the time", now("am_scattered_clouds_su", 12, 0) == "Scattered clouds", T.says("Now"))
end)

T.case("Simple: where the line stands", function()
  T.keep(T.need("cfg"))
  menu(OFF)
  T.fakeVh("weather_name", function() return "Sunny" end)
  T.fakeVh("translate", function(text) return text end)
  T.choose("Look", 2)
  now("am_sunny", 9, 30)
  local seen = lines()
  for i, p in ipairs({{"top right", .5, 1, 2}, {"top left", 0, .5, 0}, {"top centre", .4, .6, 1}}) do
    T.choose("Place (Simple)", i)
    for k in pairs(seen) do seen[k] = nil end
    T.wait(200)
    local s = seen[1]
    T.ok(p[1], s and s[1]:find("Sunny", 1, true) and s[2] > p[2] and s[2] < p[3] and s[3] < .1 and s[6] == p[4], s and string.format("\"%s\" at %.3f, %.3f, align %s", s[1], s[2], s[3], tostring(s[6])) or "nothing drawn")
  end
  T.shot("simple-line")
  T.choose("Look", 1)
  for k in pairs(seen) do seen[k] = nil end
  T.wait(300)
  T.ok("with the menu's card there is no second line", #seen == 0, #seen .. " times drawn")
end)

T.case("the advice: five kinds of weather, each its own", function()
  T.keep(T.need("cfg"))
  menu(OFF)
  T.choose("Look", 2)
  local name = "Clear"
  T.fakeVh("weather_name", function() return name end) T.fakeVh("translate", function(text) return text end)
  T.set("body", nil)
  local function says(kind, hour) name = kind T.fake(HOUR, hour) T.wait(2300) return T.says("Advice") end
  for _, w in ipairs({{"Sunny", 13, "Drink water and look for some shade"}, {"Heavy rain", 13, "Take a jacket, and brake early: the roads are wet"}, {"Sea fog", 7, "Lights on, and keep your distance"},
                      {"Thunder and lightning", 20, "Get under a roof, not under a tree"}, {"Hurricane", 20, "Stay inside until it is over"}, {"Clear cool", 13, "Take a jacket"}, {"Clear", 23, "Nothing to take along"}}) do
    T.ok(w[1] .. " at " .. w[2], says(w[1], w[2]) == w[3], T.says("Advice"))
  end
  T.ok("the weather of a mission: none", says("Mission weather", 13) == "-", T.says("Advice"))
  local count = 0
  for _, k in ipairs({"Scattered clouds cool", "Drizzle", "Sandstorm", "Very hazy", "Sun shower", "Overcast light", "Hail", "Patchy mist", "Tropical storm", "Convection"}) do if type(T.need("advice")(k, 14)) == "string" then count = count + 1 end end
  T.ok("every kind the menu knows has some", count == 10, count)
  T.emit("body", {wet = 70, chill = 10}) T.ok("wet through: that comes first", says("Sunny", 13) == "You are wet: get into dry clothes", T.says("Advice"))
  T.emit("body", {wet = 5, chill = 80}) T.ok("cold", says("Sunny", 13):find("You are cold", 1, true) == 1, T.says("Advice"))
  T.emit("body", {wet = 0, chill = 0}) T.ok("dry and warm again", says("Sunny", 13):find("Drink water", 1, true) == 1, T.says("Advice"))
end)
T.case("the weather one sees, not the one that is gone", function()
  T.keep(T.need("cfg"))
  menu(OFF) T.choose("Look", 2)
  T.fakeVh("weather_name", function(h) return ({[5] = "Sunny", [7] = "Rain", [9] = "Thunderstorm"})[h] end) T.fakeVh("translate", function(text) return text end)
  T.fake(HASH, 5) T.fake("MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME", 7) T.fake(HOUR, 9)
  T.fakeVh("weather", function() return {hash = 7} end) T.wait(2300)
  T.ok("the change is through: it is rain, whatever the game calls the previous one", T.says("Now"):find("Rain", 1, true) == 1 and T.says("Coming next") == "it stays like this", T.says("Now") .. " / " .. T.says("Coming next"))
  T.fakeVh("weather", function() return {hash = 5, next = 7, part = 0.31} end) T.wait(2300)
  T.ok("a third of the way to rain", T.says("Now"):find("Sunny", 1, true) == 1 and T.says("Coming next") == "Rain  30 %", T.says("Coming next"))
  T.ok("and the advice looks ahead", T.says("Advice") == "Rain is coming: take a jacket", T.says("Advice"))
  T.fakeVh("weather", function() return {hash = 7, next = 9, part = 0.1} end) T.wait(2300)
  T.ok("a storm comes before the jacket", T.says("Advice") == "A storm is coming: find a roof in good time", T.says("Advice"))
end)
T.case("what falls and what blows", function()
  T.keep(T.need("cfg"))
  menu(OFF) T.choose("Look", 2)
  T.later(function() T.set("rained", false) end)
  T.fakeVh("translate", function(text) return text end) T.fake("MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME", nil) T.fake(HOUR, 9)
  local function look(name, rain, wind) T.fakeVh("weather_name", function() return name end) T.fake("MISC::GET_RAIN_LEVEL", rain) T.fake("MISC::GET_WIND_SPEED", wind) T.wait(2300) return T.says("In the air"), T.says("Advice") end
  for _, w in ipairs({{"Clear", 0.0, 1.7, "nothing special", "Nothing to take along"}, {"Shower", 0.0, 1.7, "nothing special", "Take a jacket"}, {"Shower", 0.35, 1.7, "light rain", "Take a jacket"},
                      {"Rain", 1.0, 4.5, "heavy rain, a fresh breeze", "Heavy rain"}, {"Shower", 0.0, 1.7, "dry for the moment", "Dry for the moment"}, {"Sunny", 0.3, 1.7, "light rain", "Take a jacket"},
                      {"Clouds", 0.0, 9.0, "strong wind", "Strong wind"}, {"Patchy mist", 0.0, 1.0, "fog in patches", "Fog in patches"}, {"Very foggy", 0.0, 1.0, "you see only a short way", "Lights on"},
                      {"Convection", 0.0, 1.7, "nothing special", "Clouds are building up"}, {"Thunderstorm", 1.0, 9.0, "heavy rain, strong wind", "Get under a roof"}}) do
    local air, tip = look(w[1], w[2], w[3])
    T.ok(string.format("%s, rain %.2f, wind %.1f", w[1], w[2], w[3]), air == w[4] and tip:find(w[5], 1, true) == 1, air .. " / " .. tip)
  end
end)
T.case("what comes next", function()
  menu(OFF)
  T.fakeVh("weather_name", function(h) return h == 7 and "Rain" or "Sunny" end) T.fakeVh("translate", function(text) return text end)
  T.fake(HASH, 5) T.fake("MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME", 7) T.wait(2100) T.ok("rain is coming", T.says("Coming next") == "Rain", T.says("Coming next"))
  T.fake("MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME", 5) T.wait(2100) T.ok("or nothing changes", T.says("Coming next") == "it stays like this", T.says("Coming next"))
end)
T.case("the advice on the screen only when you want it", function()
  T.keep(T.need("cfg"))
  menu(OFF)
  T.choose("Look", 2)
  T.fakeVh("weather_name", function() return "Rain" end) T.fakeVh("translate", function(text) return text end)
  now("am_rain", 9, 0)
  local seen = lines()
  local function drawn() for k in pairs(seen) do seen[k] = nil end T.wait(200) for _, s in ipairs(seen) do if s[1]:find("jacket", 1, true) then return s end end end
  T.ok("off from the start", T.need("cfg").advice ~= true and drawn() == nil)
  T.toggle("Advice on the screen", true)
  local s = drawn() T.ok("on: under the line", s ~= nil and s[3] > .03 and s[3] < .1, s and s[3])
  T.shot("advice")
  T.choose("Look", 1) T.ok("with the menu's card nothing is drawn", drawn() == nil)
  T.set("saidAt", -1e9) T.fakeVh("weather_name", function() return "Fog" end) T.mark() T.wait(2300)
  T.ok("but a change is told", T.told("Lights on"), T.notices())
  T.fakeVh("weather_name", function() return "Rain" end) T.mark() T.wait(2300) T.ok("not every few minutes", not T.told("jacket"), T.notices())
end)

T.case("the game's own weather", function()
  T.keep(T.need("cfg"))
  menu(OFF)
  T.choose("Look", 2)
  T.wait(2300)
  local hash = vh.native(HASH)
  T.value("rain level", vh.native("MISC::GET_RAIN_LEVEL")) T.value("wind, m/s", vh.native("MISC::GET_WIND_SPEED")) T.value("in the air", T.says("In the air"))
  T.game("the menu has a name for it", type(hash) == "number" and T.need("nameOf")(hash) ~= nil, string.format("0x%X, the line says \"%s\"", hash or 0, T.says("Now")))
end)

-- L6-24: how the menu's row stood before the part came was kept where a loaded save brings it back.
T.case("how the row stood before is not a thing of the save", function()
  local was = {vh.store.get("weather.before"), vh.store.get("weather.cfg.before")}
  local ok, row = vh.row_state("View", "Weather widget")
  local function again() T.part("weather", false) T.part("weather") T.wait(200) end
  T.later(function()
    vh.store.set("weather.before", was[1]) vh.store.set("weather.cfg.before", was[2])
    again()
    if ok then vh.row("View", "Weather widget", row) end
  end)
  T.part("weather", false)
  vh.store.set("weather.cfg.before", nil) vh.store.set("weather.before", 3)      -- as 1.0.0 kept it, from a game that ended without a goodbye
  T.part("weather") T.wait(200)
  local b, kept = T.get("before"), vh.store.get("weather.cfg.before")
  T.ok("what 1.0.0 kept is read and moved", vh.store.get("weather.before") == nil and (b == 3 and kept == 3 or b == nil and kept == nil), "remembers " .. tostring(b) .. ", kept " .. tostring(kept))
end)

-- Test of Map markers (docs/mod-tests.md): your markers, your car, the way there, the real places and those of other mods.
local ID, BUNDLE = "map-markers", "@better-life/main.lua"
local MINE = "=mine"                                         -- mine.lua: the markers and the car
local COORDS, WAY, SPOT, LAST = "ENTITY::GET_ENTITY_COORDS", "HUD::IS_WAYPOINT_ACTIVE", "MAP::_GET_WAYPOINT_COORDS", "PLAYER::GET_PLAYERS_LAST_VEHICLE"
local IN, SEAT, THERE = "PED::GET_VEHICLE_PED_IS_USING", "VEHICLE::GET_PED_IN_VEHICLE_SEAT", "ENTITY::DOES_ENTITY_EXIST"
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end

local at                                                     -- where you stand, for the mod
local function go(x, y) at = {x = x, y = y, z = 10} end
local full                                                  -- true: the game makes no more markers
local function map()                                         -- a map of the test's own: marker -> {x, y, style, name, colour, on}
  local m, id = {}, 0
  full = false
  local function add(v) id = id + 1 m[id] = v return id end
  T.fakeVh("marker_add", function(p, style) return not full and add({x = p.x, y = p.y, style = style, id = id + 1}) or nil end)
  T.fakeVh("marker_add_for", function(e, style) return add({on = e, style = style, id = id + 1}) or nil end)
  T.fakeVh("marker_remove", function(i) local had = m[i] ~= nil m[i] = nil return had end)
  T.fakeVh("marker_name", function(i, name) m[i].name = name return true end)
  T.fakeVh("marker_colour", function(i, colour) m[i].colour = colour return true end)
  return m
end
local function count(m) local n = 0 for _ in pairs(m) do n = n + 1 end return n end
local function fresh()                                       -- a page without a marker, a car or a place; the way it was comes back
  T.later(function() T.need("keep", MINE)() T.need("keepCar", MINE)() T.need("build")() end)
  for k, v in pairs({spots = {}, pins = {}, chosen = 1, car = false, left = false, carMark = false, ride = false}) do
    local was = T.get(k, MINE) T.set(k, v, MINE) T.later(function() T.set(k, was, MINE) end)
  end
  for k, v in pairs({others = {}, near = {}, pick = 1, nearPick = 1}) do local was = T.get(k) T.set(k, v) T.later(function() T.set(k, was) end) end
  T.set("target", nil) T.later(function() T.set("target", nil) end)
  T.fake(COORDS, function() return at end)
  T.fakeVh("units", function() return "metric" end)
  go(0, 0)
  T.need("build")()
  return map()
end
local function text(m)                                       -- the names on the map, in the order the markers were made
  local names = {}
  for _, v in pairs(m) do names[#names + 1] = v end
  table.sort(names, function(a, b) return a.id < b.id end)
  for i, v in ipairs(names) do names[i] = tostring(v.name) end
  return table.concat(names, ", ")
end
local function listed() local r = T.row("Marker", "choice") return r and table.concat(r.options, ", ") or "" end
local function last(m) local top = 0 for i in pairs(m) do top = math.max(top, i) end return m[top] end

T.case("mark this spot, a name, a colour, remove", function()
  local m = fresh()
  T.mark() T.press("Mark this spot")
  T.ok("the marker is on the map", count(m) == 1 and last(m).x == 0 and last(m).name == "Marker 1" and last(m).colour == "red" and T.told("Marked: Marker 1"), T.notices())
  T.ok("as a place of yours: it may wait at the edge of the minimap", last(m).style == "own", tostring(last(m).style))
  go(300, 400)
  T.ok("500 m away", T.says("How far") == "500 m", T.says("How far"))
  T.fakeVh("ask_text", function(_, start, fn) T.value("asked for a name, it shows", start) fn("Fishing hut") end)
  T.press("Give it a name")
  local r = T.row("Marker")
  T.ok("the name: map and page", last(m).name == "Fishing hut" and r.options[1] == "Fishing hut", tostring(last(m).name) .. ", " .. r.options[1])
  T.fakeVh("ask_text", function(_, _, fn) fn("") end)
  T.press("Give it a name")
  T.ok("an empty name changes nothing", last(m).name == "Fishing hut", last(m).name)
  for i, c in ipairs({"red", "orange", "yellow", "gold", "green", "light_blue", "purple", "pink", "white", "grey"}) do
    T.choose("Colour", i)
    if last(m).colour ~= c then T.fail("colour " .. c, tostring(last(m).colour)) end
  end
  T.ok("ten colours", last(m).colour == "grey", last(m).colour)
  T.key("Mark this spot")
  T.ok("the key marks too", count(m) == 2 and last(m).x == 300 and #T.row("Marker").options == 2, count(m) .. " markers")
  T.choose("Marker", 1)
  T.press("Remove this marker")
  T.ok("only that one goes", count(m) == 1 and last(m).name == "Marker 2" and #T.need("spots", MINE) == 1, count(m) .. " markers")
  T.ok("the other is still Marker 2 in the list too", listed() == "Marker 2", listed())
  T.press("Remove all")
  T.ok("one marker goes without a question", count(m) == 0 and #T.need("spots", MINE) == 0 and T.row("Remove all") == nil, count(m) .. " markers")
end)

T.case("an older menu does not know that word", function()
  local m = fresh()
  T.fakeVh("marker_add", function(p, style) if style == "own" then error("no such style") end m[1] = {x = p.x, y = p.y, style = style, id = 1} return 1 end)
  T.press("Mark this spot")
  T.ok("then it is an objective, as before", count(m) == 1 and last(m).style == "objective" and last(m).name == "Marker 1", count(m) .. " markers")
end)

T.case("a number belongs to its marker", function()
  local m = fresh()
  for i = 1, 3 do go(i * 10, 0) T.press("Mark this spot") end
  T.choose("Marker", 1) T.press("Remove this marker")
  T.ok("the first goes, two and three keep their names", text(m) == "Marker 2, Marker 3" and listed() == "Marker 2, Marker 3", text(m) .. " / " .. listed())
  T.press("Mark this spot")
  T.ok("the next one takes the free number", last(m).name == "Marker 1" and listed() == "Marker 2, Marker 3, Marker 1", listed())
  T.choose("Marker", 2) T.press("Remove this marker")
  T.ok("chosen is now the one in the same place", T.row("Marker").value == 2 and listed() == "Marker 2, Marker 1", listed())
  T.press("Remove this marker")
  T.ok("or the last one", T.row("Marker", "choice").value == 1 and listed() == "Marker 2", listed())
  T.fakeVh("ask_text", function(_, _, fn) fn("Marker 1") end)
  T.press("Give it a name") T.press("Mark this spot")
  T.ok("a name of yours that looks like a number is not given twice", listed() == "Marker 1, Marker 3", listed())
  local kept = vh.store.get(ID .. ".spots")
  T.ok("name and number are kept", kept[1].name == "Marker 1" and kept[1].no == 2 and kept[2].name == nil and kept[2].no == 3 and kept[2].colour == 1, tostring(kept[2].no))
end)

T.case("names are cut between two letters", function()
  local m = fresh()
  local shorten = T.need("shorten", MINE)
  local thirty = ("a"):rep(30)
  for _, c in ipairs({{"short", "short"}, {thirty .. "bc", thirty .. "bc"}, {thirty .. "bcd", thirty .. "bc"}, {thirty .. "\u{FC}", thirty .. "\u{FC}"},
                      {thirty .. "b\u{FC}", thirty .. "b"}, {thirty .. "\u{20AC}", thirty}, {thirty .. "\u{1F600}", thirty}, {("\u{FC}"):rep(20), ("\u{FC}"):rep(16)},
                      {thirty .. "b\xC3", thirty .. "b"}}) do
    local got = shorten(c[1])
    if got ~= c[2] or #got > 32 then T.fail("cut: " .. c[1], got) end
  end
  T.press("Mark this spot")
  T.fakeVh("ask_text", function(_, _, fn) fn(thirty .. "b\u{FC}") end)
  T.press("Give it a name")
  T.ok("32 bytes at most, no half letter", last(m).name == thirty .. "b" and listed() == thirty .. "b", last(m).name)
  T.fakeVh("ask_text", function(_, _, fn) fn("   ") end)
  T.press("Give it a name")
  T.ok("only blanks change nothing", last(m).name == thirty .. "b", last(m).name)
end)

T.case("the answer comes when the marker is gone", function()
  local m = fresh()
  local answer
  T.fakeVh("ask_text", function(_, _, fn) answer = fn end)
  T.press("Mark this spot") T.press("Mark this spot") T.choose("Marker", 1)
  T.press("Give it a name") T.press("Remove this marker")
  answer("Too late")
  T.ok("a name for a marker that is gone: nothing happens", text(m) == "Marker 2" and listed() == "Marker 2", listed())
  T.press("Lead me there") T.press("Give it a name") answer("Fishing hut")
  T.ok("list, map and the line at the top change together", text(m) == "Fishing hut" and listed() == "Fishing hut" and T.says("Leading you to"):find("^Fishing hut, ") ~= nil, T.says("Leading you to"))
  T.press("Remove this marker")
  T.ok("the arrow ends with its marker", T.says("Leading you to") == "nowhere" and count(m) == 0, T.says("Leading you to"))
end)

T.case("the map takes no more markers", function()
  local m = fresh()
  T.press("Mark this spot")
  full = true
  T.mark() T.press("Mark this spot")
  T.ok("kept, and it says so", listed() == "Marker 1, Marker 2" and T.told("Marked: Marker 2. It is kept, but the map takes no more markers"), T.notices())
  full = false T.press("Mark this spot")
  T.choose("Marker", 2) T.choose("Colour", 5) T.press("Lead me there")
  T.fakeVh("ask_text", function(_, _, fn) fn("Hidden") end)
  T.press("Give it a name")
  T.ok("without a place on the map all the rest works", listed() == "Marker 1, Hidden, Marker 3" and T.need("spots", MINE)[2].colour == 5 and text(m) == "Marker 1, Marker 3", text(m))
  T.press("Remove this marker")
  T.ok("and only it goes", listed() == "Marker 1, Marker 3" and text(m) == "Marker 1, Marker 3" and T.says("Leading you to") == "nowhere", listed())
end)

T.case("markers of older versions", function()
  fresh()
  local key = ID .. ".spots"
  local was = vh.store.get(key)
  T.later(function() vh.store.set(key, was) turn(true) end)
  local function start(kept)                                 -- the part starts with this in its store
    turn(false) vh.store.set(key, kept) turn(true)
    T.need("build")()
    return T.need("spots", MINE)
  end
  local s = start({{x = 1, y = 2, z = 3}, {x = 4, y = 5, z = 6, name = "Hut", colour = 5}, {x = 7.5, y = -8}, {x = 1, z = 3}, "wrong", {x = "1", y = 2},
                   {x = 1, y = 2, z = 3, colour = 11}, {x = 1, y = 2, z = 3, colour = "red"}, {x = 1, y = 2, z = 3, colour = 10.0},
                   {x = 1, y = 2, z = 3, name = "Marker 11"}, {x = 1, y = 2, z = 3}, {x = 1, y = 2, z = 3, no = 31, name = ("a"):rep(31) .. "\xC3"}})
  local want = "Marker 1, Hut, Marker 3, Marker 7, Marker 8, Marker 9, Marker 11, Marker 2, " .. ("a"):rep(31)
  T.ok("each is called as before, without a place it is left out, no name twice", listed() == want, listed())
  T.ok("name, colour and place are kept", s[2].colour == 5 and s[2].x == 4 and s[2].y == 5 and s[2].z == 6, s[2].name)
  T.ok("no height: 0; no colour or a wrong one: the first", s[3].z == 0 and s[3].x == 7.5 and s[1].colour == 1 and s[4].colour == 1 and s[5].colour == 1 and s[6].colour == 10)
  T.ok("nothing was written over them", vh.store.get(key)[4].z == 3 and #vh.store.get(key) == 12, "#" .. #vh.store.get(key))
  s = start("nonsense")
  T.ok("nonsense: an empty list", #s == 0 and T.row("Marker", "choice") == nil, "#" .. #s)
  local many = {}
  for i = 1, 25 do many[i] = {x = i, y = 0, z = 0} end
  s = start(many)
  T.ok("more than twenty are shown whole", #s == 25 and #T.row("Marker", "choice").options == 25, "#" .. #s)
  T.mark() T.press("Mark this spot")
  T.ok("only one more is refused", #T.need("spots", MINE) == 25 and T.told("That is the limit"), T.notices())
end)

T.case("twenty at most", function()
  local m = fresh()
  for i = 1, 20 do go(i * 10, 0) T.press("Mark this spot") end
  T.ok("twenty markers", count(m) == 20, count(m) .. " markers")
  T.mark() T.press("Mark this spot")
  T.ok("the next one is refused", count(m) == 20 and T.told("That is the limit: 20 markers") and not T.told("Marked"), T.notices())
  T.press("Remove all") T.wait(100)
  T.ok("it asks first", count(m) == 20 and T.panel() ~= nil, tostring(T.panel()))
  T.answer(nil, "closed") T.wait(100)
  T.ok("no: all twenty stay", count(m) == 20 and #T.need("spots", MINE) == 20, count(m) .. " markers")
  T.press("Lead me there") T.press("Remove all") T.wait(100) T.answer("yes") T.wait(100)
  T.ok("yes: all go, the arrow too", count(m) == 0 and #T.need("spots", MINE) == 0 and #vh.store.get(ID .. ".spots") == 0 and T.says("Leading you to") == "nowhere", count(m) .. " markers")
end)

T.case("mark my waypoint", function()
  local m = fresh()
  T.fake(WAY, false)
  T.mark() T.press("Mark my waypoint")
  T.ok("without a waypoint it says so", count(m) == 0 and T.told("Set a waypoint first, then press this again"), T.notices())
  T.fake(WAY, true) T.mark() T.fake(SPOT, {x = 1500, y = -20, z = 0})
  T.press("Mark my waypoint")
  T.ok("the marker stands on it", count(m) == 1 and last(m).x == 1500 and last(m).y == -20 and T.told("Marked: Marker 1"), T.notices())
  T.ok("1.5 km", T.says("How far") == "1.5 km", T.says("How far"))
  T.fakeVh("units", function() return "imperial" end)
  T.ok("in miles", T.says("How far") == "0.9 mi", T.says("How far"))
  go(1400, -20)
  T.ok("in yards", T.says("How far") == "109 yd", T.says("How far"))
end)

T.case("the way there: arrow, distance, you are there", function()
  fresh()
  T.press("Mark this spot")
  local yaw, arrow = 0.0, nil
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = yaw} end)      -- radians, growing to the left
  T.fakeVh("draw_mark", function(x, y, size, angle, colour) arrow = angle return vh.draw_mark(x, y, size, angle, colour) end)
  go(-200, 0)                                                -- the marker lies 200 m east of you
  T.mark() T.press("Lead me there")
  T.ok("it says the way", T.told("This way: Marker 1, 200 m") and T.says("Leading you to") == "Marker 1, 200 m", T.notices())
  for _, c in ipairs({{"north", 0, 90}, {"east", -math.pi / 2, 0}, {"south", math.pi, -90}, {"west", math.pi / 2, 180}, {"north-east", -math.pi / 4, 45}}) do
    yaw = c[2] + .0
    T.wait(150)
    local off = arrow and math.abs((arrow - c[3] + 540) % 360 - 180)
    T.ok("you look " .. c[1] .. ": the arrow points right", off and off < 1, string.format("%s degrees clockwise, wanted %d", tostring(arrow), c[3]))
  end
  local _, top = T.task("way")
  T.ok("name and distance at the top, room for the arrow between them", top and top.left == "Marker 1" and top.right == "200 m" and top.mid:find("^ +$") ~= nil, tostring(T.task("way")))
  T.shot("name-arrow-distance")
  T.toggle("Arrow on the screen", false)
  arrow = nil T.wait(150)
  T.ok("Arrow on the screen: off", arrow == nil)
  T.wait(1000)
  T.ok("the line at the top goes, too", T.task("way") == nil, tostring(T.task("way")))
  T.toggle("Arrow on the screen", true)
  T.wait(150)
  T.ok("and on", arrow ~= nil)
  T.mark() go(-13, 0) T.wait(150)
  T.ok("13 m before it: not yet", not T.told("You are there"), T.notices())
  go(-11, 0) T.wait(150)
  T.ok("you are there", T.told("You are there: Marker 1") and T.says("Leading you to") == "nowhere", T.notices())
  go(-200, 0) T.press("Lead me there") T.press("Stop leading me")
  T.ok("Stop leading me", T.says("Leading you to") == "nowhere", T.says("Leading you to"))
end)

-- Vehicles of the test: two real ones, put behind you and deleted after the case. Where they stand, which one you sit in and who has the
-- wheel is the test's word.
local v
local function id(e) return tostring(e) end
local function auto(x, y)
  local model = vh.find_model("sultan")
  T.real(COORDS)
  local home = vh.native(COORDS, me(), true) v.answer()
  local e = model and vh.spawn_vehicle(model, {x = home.x - 8, y = home.y - 8 - 6 * v.made, z = home.z + .5}, 0)
  if not e then error("no vehicle for the test", 2) end
  v.made = v.made + 1
  T.later(function() vh.delete(e) end)
  v.at[id(e)] = {x = x, y = y, z = 10}
  return e
end
local function vehicles()
  v = {seat = nil, wheel = false, at = {}, made = 0}
  v.answer = function() T.fake(COORDS, function(e) if e == me() then return at end local a = v.at[id(e)] return a and {x = a.x, y = a.y, z = a.z} or nil end) end
  v.answer()
  T.fake(IN, function() return v.seat end)
  T.fake(SEAT, function(_, seat) return seat == -1 and v.wheel and me() or nil end)
  T.fake(THERE, function(e) return e == me() or v.at[id(e)] ~= nil end)
  T.fake(LAST, function() return v.last end)
end
local function place(e) return v.at[id(e)] end
local function into(e, wheel) v.seat, v.wheel = e, wheel T.emit("entered_vehicle", {}) T.wait(100) end
local function out() v.last, v.seat, v.wheel = v.seat, nil, false T.emit("left_vehicle", {}) T.wait(100) end
local ROW = "Keep my parked car on the map"

T.case("your car", function()
  local m = fresh() vehicles()
  local a = auto(50, 0)
  T.mark() T.press("Lead me to my car")
  T.ok("no car yet", T.told("No car left anywhere") and T.says("My car") == "-", T.notices())
  T.toggle(ROW, true)
  into(a, true) out()
  T.ok("you get out: the car has a marker", count(m) == 1 and last(m).on == a and last(m).name == "My car" and last(m).style == "friendly", count(m) .. " markers")
  go(50, 120)
  T.ok("the page knows how far", T.says("My car") == "120 m away", T.says("My car"))
  T.mark() T.press("Lead me to my car")
  T.ok("the way back to it", T.told("This way: My car, 120 m"), T.notices())
  T.toggle(ROW, false)
  T.ok("switch off: the marker goes, the way stays known", count(m) == 0 and T.says("My car") == "120 m away", count(m) .. " markers")
  T.toggle(ROW, true)
  T.ok("switch on: it follows the car again", count(m) == 1 and last(m).on == a, count(m) .. " markers")
  into(a, true)
  T.ok("you get in: marker and arrow go", count(m) == 0 and T.says("Leading you to") == "nowhere" and T.says("My car") == "-" and vh.store.get(ID .. ".car") == false, T.says("My car"))
  T.toggle(ROW, false)
  out()
  T.ok("not wanted: no marker, but the way back is known", count(m) == 0 and T.says("My car") ~= "-", T.says("My car"))
  T.toggle(ROW, true)
  v.at[id(a)] = nil
  T.toggle(ROW, false) T.toggle(ROW, true)
  T.ok("the car is gone: the marker stands where it was", count(m) == 1 and last(m).x == 50 and last(m).on == nil, count(m) .. " markers")
  v.last = nil
  T.emit("entered_vehicle", {}) T.emit("left_vehicle", {}) T.wait(200)
  T.ok("no car known: nothing breaks, the old one stays", count(m) == 1 and T.says("My car") == "120 m away", T.says("My car"))
end)

T.case("all your cars", function()
  local m = fresh() local ALL = "All my cars on the map"
  T.later(function() T.toggle(ALL, false) T.emit("my_cars", {list = {}}) T.wait(60) end)
  local function cars(list) T.emit("my_cars", {from = "market", list = list}) T.wait(60) end
  T.toggle(ALL, false) cars({{id = 1, name = "Sultan", state = "parked", x = 100, y = 0, z = 5}}) T.ok("off: none", count(m) == 0, count(m))
  T.toggle(ALL, true) T.ok("on: with its name", count(m) == 1 and last(m).name == "Sultan", count(m))
  cars({{id = 1, name = "Sultan", state = "parked", x = 150, y = 0, z = 5}, {id = 2, name = "Bison", state = "parked", x = 300, y = 0, z = 5, marked = true}, {id = 3, name = "Gone", state = "stolen", x = 5, y = 0, z = 5}, {id = 4, name = "Nowhere", state = "parked"}})
  T.ok("it moved; the others have a mark, are stolen or stand nowhere", count(m) == 1 and last(m).x == 150, count(m))
  cars({{id = 1, name = "Sultan", state = "you", x = 150, y = 0, z = 5}}) T.ok("you sit in it: none", count(m) == 0, count(m))
  cars({{id = 1, name = "Sultan", state = "parked", x = 150, y = 0, z = 5}}) T.toggle(ALL, false) T.ok("off: gone", count(m) == 0, count(m))
end)

T.case("a taxi is not your car", function()
  local m = fresh() vehicles() T.toggle(ROW, true)
  local mine, cab = auto(50, 0), auto(400, 0)
  into(mine, true) out()
  into(cab, false) T.wait(1100)
  T.ok("as a passenger: your car keeps its marker", count(m) == 1 and last(m).on == mine and T.says("My car") ~= "-", T.says("My car"))
  out()
  T.ok("and after the ride too", count(m) == 1 and last(m).on == mine and vh.store.get(ID .. ".car").x == 50, count(m) .. " markers")
  into(cab, false) v.wheel = true T.wait(1100)
  T.ok("you take over the wheel on the way: yours now", count(m) == 0 and T.says("My car") == "-", T.says("My car"))
  out()
  T.ok("and you get out of it", count(m) == 1 and last(m).on == cab and vh.store.get(ID .. ".car").x == 400, count(m) .. " markers")
  into(mine, true) v.seat = cab T.wait(1100)
  T.ok("from one into the other: the second is the one you drive", count(m) == 0 and T.says("My car") == "-", T.says("My car"))
  out()
  T.ok("the last one counts", last(m).on == cab, count(m) .. " markers")
end)

T.case("a ride nobody has looked at", function()
  local m = fresh() vehicles() T.toggle(ROW, true)
  local a = auto(50, 0) v.last = a
  T.emit("left_vehicle", {}) T.wait(100)
  T.ok("the last vehicle is taken", count(m) == 1 and last(m).on == a, count(m) .. " markers")
  v.seat, v.wheel = a, true T.need("look", MINE)()
  T.ok("the part starts in the middle of a drive: the look finds out", count(m) == 0 and T.says("My car") == "-", T.says("My car"))
end)

T.case("a car that rolls on", function()
  local m = fresh() vehicles() T.toggle(ROW, true)
  local a = auto(50, 0)
  into(a, true) out()
  T.press("Lead me to my car")
  local kept = T.need("car", MINE)
  place(a).x = 90 T.wait(5000) place(a).x = 130
  T.ok("the page reads it from the car", T.says("My car") == "130 m away", T.says("My car"))
  T.wait(5500)
  T.ok("ten seconds later the place is kept again", vh.store.get(ID .. ".car").x == 130 and T.need("car", MINE) == kept and count(m) == 1, tostring(vh.store.get(ID .. ".car").x))
  T.ok("the arrow goes along", T.says("Leading you to") == "My car, 130 m", T.says("Leading you to"))
  into(a, true) out() place(a).x = 200 v.seat = a T.wait(10500)
  T.ok("not while you sit in it", vh.store.get(ID .. ".car") == false or vh.store.get(ID .. ".car").x == 130, tostring(vh.store.get(ID .. ".car") and vh.store.get(ID .. ".car").x))
end)

T.case("after a load", function()
  local m = fresh() vehicles() T.toggle(ROW, true)
  local a = auto(50, 0)
  into(a, true) out()
  T.press("Mark this spot") T.press("Mark this spot") T.choose("Marker", 2) T.choose("Colour", 5)
  local old = {} for i in pairs(m) do old[i] = true end
  v.at[id(a)] = nil                                          -- the car is gone, its place is known
  T.emit("player_spawned", {}) T.wait(3500)
  local again = true for i in pairs(m) do again = again and not old[i] end
  local names = text(m)
  T.ok("the markers are made once more, none is there twice", again and count(m) == 3 and names == "Marker 1, Marker 2, My car", names)
  T.ok("with their colour, the car at its kept place", last(m).x == 50 and last(m).on == nil and T.need("spots", MINE)[2].colour == 5 and m[T.need("pins", MINE)[T.need("spots", MINE)[2]]].colour == "green", tostring(last(m).x))
end)

T.case("places in Leonida", function()
  local m = fresh()
  local town = T.need("readTown")()
  local whole = #town >= 2423                                -- tests/mod_tables_test.py is the one that asks for the whole table
  if not whole then T.skip("2,423 places", "places.txt holds only " .. #town .. " of them") else T.ok("2,423 places", #town == 2423, #town .. " places") end
  for _, name in ipairs({"Hospitals", "Police", "Banks", "Fuel stations", "Shops", "Restaurants and cafes", "Hotels", "Bus stops", "Stations"}) do
    T.choose("What are you looking for", name)
    local r, near, sorted = T.row("The nearest ten"), T.need("near"), true
    for k = 2, #near do sorted = sorted and near[k].d >= near[k - 1].d end
    local of = 0
    for _, s in ipairs(town) do if s.kind == T.need("KINDS")[T.need("kindPick")].id then of = of + 1 end end
    local want = whole and 10 or math.min(of, 10)
    T.ok(name .. ": ten, nearest first", want == 0 or r and #r.options == want and sorted and near[1].what == T.need("KINDS")[T.need("kindPick")].id, r and r.options[1])
  end
  T.choose("What are you looking for", "Shops")
  local near = T.need("near")
  T.choose("The nearest ten", 2)
  T.mark() T.press("Lead me to this place")
  T.ok("it leads to the second", T.told("This way: " .. near[2].name:sub(1, 40)), T.notices())
  T.press("Mark this place")
  T.ok("Mark this place", count(m) == 1 and last(m).name == near[2].name:sub(1, 32) and last(m).x == near[2].x, last(m) and last(m).name)
  go(near[#near].x, near[#near].y)
  T.press("Look again from here")
  T.ok("look again: the one you stand at comes first", T.need("near")[1].d < 1, T.need("near")[1].name)
end)

local MORE = "=more"
T.case("the part of town", function()
  fresh()
  local area, texts = "Old Town", {}
  T.fakeVh("street", function() return "A Street", nil, area, "Test County" end)
  T.fakeVh("mission", function() return false end)
  local draw = vh.draw_text
  T.fakeVh("draw_text", function(t, ...) texts[#texts + 1] = t return draw(t, ...) end)
  local theirs = false
  T.fakeVh("shown", function(v) return theirs and v == "street" end)
  local function seen(name) for _, t in ipairs(texts) do if t == name then return true end end return false end
  T.set("at", nil, MORE) T.set("before", nil, MORE) T.set("said", {}, MORE)
  T.wait(4500) T.ok("at the start you know where you are", not seen("Old Town") and T.says("You are in"):find("Old Town", 1, true) == 1, T.says("You are in"))
  area = "New Town" T.wait(900) texts = {} T.wait(5000)
  T.ok("you come somewhere else: its name", seen("New Town") and seen("Test County"), table.concat(texts, ","):sub(1, 80))
  T.shot("part-of-town")
  T.wait(5000) texts = {} T.wait(300) T.ok("and it goes again", not seen("New Town"))
  area = "Old Town" T.wait(4500) area = "New Town" texts = {} T.wait(5000)
  T.ok("not twice within five minutes", not seen("New Town") and T.says("You are in"):find("New Town", 1, true) == 1, T.says("You are in"))
  theirs, area = true, "Fourth Town" texts = {} T.wait(5000)
  T.ok("the menu names street and district: not a second time", not seen("Fourth Town") and T.says("You are in"):find("Fourth Town", 1, true) == 1, T.says("You are in"))
  theirs, area = false, "New Town" T.wait(5000)
  T.emit("area_name", {area = "New Town", value = 80, known = true}) T.wait(100)
  T.ok("Street life says how they like you", T.says("You are in") == "New Town, they like you here", T.says("You are in"))
  T.toggle("Name of the part of town when I get there", false) area = "Third Town" texts = {} T.wait(5000) T.ok("switched off: nothing", not seen("Third Town"))
  T.toggle("Name of the part of town when I get there", true)
end)
T.case("usual opening hours", function()
  fresh()
  local M, hour = T.need("more"), 12
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end)
  for _, c in ipairs({{"bank", 12, true, 17}, {"bank", 8, false, 9}, {"bank", 17, false, 9}, {"bar", 1, true, 4}, {"bar", 5, false, 16}, {"club", 23, true, 5}, {"hospital", 3, nil, nil}, {"food", 0, false, 8}, {"food", 23, true, 0}}) do
    local open, till = M.open(c[1], c[2])
    if open ~= c[3] or till ~= c[4] then T.fail(c[1] .. " at " .. c[2], tostring(open) .. ", " .. tostring(till)) end
  end
  T.choose("What are you looking for", "Banks") T.ok("on the page", T.says("Open") == "usually open until 17:00", T.says("Open"))
  hour = 22 T.ok("at night", T.says("Open") == "usually closed until 9:00", T.says("Open"))
  T.choose("What are you looking for", "Hospitals") T.ok("a hospital never closes", T.says("Open") == "always open", T.says("Open"))
  go(-1000, 100) T.mark() T.emit("place_find", {["for"] = "test", kinds = {"bank", "hospital"}, from = 0, to = 1e5, most = 40}) T.wait(300)
  local _, v = T.sent("place_found") local bank, clinic
  for _, s in ipairs(v and v.list or {}) do if s.what == "bank" then bank = s elseif s.what == "hospital" then clinic = s end end
  T.ok("who asks for places hears it", bank and bank.open == false and clinic and clinic.open == nil)
  T.toggle("Usual opening hours at the symbols", true) T.ok("the sign says it", M.shut("bank") == "closed until 9:00" and M.shut("hospital") == nil)
  T.toggle("Usual opening hours at the symbols", false) T.ok("or not", M.shut("bank") == nil) T.toggle("Usual opening hours at the symbols", true)
end)
-- L6-60: under each symbol the distance and "closed until" were put together in every picture: the units and the hour asked, two texts built.
T.case("what stands under a symbol is put together twice a second", function()
  fresh()
  local units, hours, texts = 0, 0, {}
  T.fakeVh("units", function() units = units + 1 return "metric" end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() hours = hours + 1 return 22 end)
  T.fakeVh("draw_icon", function() return true end) T.fakeVh("world_to_screen", function(x) return .2 + (x % 400) / 800, .2 end)
  T.fakeVh("draw_text", function(text) texts[text] = (texts[text] or 0) + 1 return true end)
  T.keep(T.need("cfg")) T.toggle("Symbols in the world", true) T.toggle("Usual opening hours at the symbols", true)
  local kinds = T.need("KIND") local was = {} for id, k in pairs(kinds) do was[id] = k.see k.see = id == "bank" end T.later(function() for id, k in pairs(kinds) do k.see = was[id] end end)
  local bank for _, s in ipairs(T.need("readTown")()) do if s.kind == "bank" then bank = s break end end
  go(bank.x + 40, bank.y) T.set("nextLook", 0) T.wait(700) units, hours, texts = 0, 0, {} T.wait(1000)
  local shut, name = texts["closed until 9:00"] or 0, texts[bank.name] or 0
  T.ok("a bank at night: its symbol says that it is shut, in every picture", name >= 5 and shut == name, name .. " names, " .. shut .. " times closed")
  T.ok("the units and the hour are asked a few times a second, not in every picture", units <= 12 and hours <= 12, units .. " times the units, " .. hours .. " times the hour")
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 7) T.wait(700) texts = {} T.wait(300)
  T.ok("in a room no symbol hangs in the wall", not texts[bank.name], (texts[bank.name] or 0) .. " names")
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0)
  go(bank.x + 90, bank.y) T.wait(700) T.ok("and the distance follows you", (texts["90 m"] or 0) > 0, "90 m drawn " .. (texts["90 m"] or 0) .. " times")
end)
T.case("signs for dates and work", function()
  local m = fresh()
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", 10) T.fake("CLOCK::GET_CLOCK_HOURS", 12) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  for _, k in ipairs({"dates", "jobs", "pins"}) do local was = T.need(k, MORE) T.set(k, {}, MORE) T.later(function() T.set(k, was, MORE) end) end
  T.set("taken", nil, MORE) T.later(function() T.set("taken", nil, MORE) end)
  local icons = {}
  T.fakeVh("draw_icon", function(name) icons[name] = (icons[name] or 0) + 1 return true end)
  T.fakeVh("world_to_screen", function(x) return .2 + (x % 100) / 200, .2 end)
  local day = T.need("S", MORE).day()
  T.emit("date_add", {from = "home", id = "visit", title = "Viewing", day = day, hour = 15, at = {x = 100, y = 0, z = 10}})
  T.emit("date_add", {from = "court", id = "hearing", title = "Hearing", day = day + 3, hour = 9, at = {x = 60, y = 0, z = 10}})
  T.emit("date_add", {from = "bad", id = "x", title = "No place", day = day, hour = 14}) T.emit("date_add", {from = "bad"}) T.emit("date_add", 5) T.wait(5200)
  T.ok("one within a day with a place", T.says("Dates and work") == "Viewing, today, 15:00", T.says("Dates and work"))
  T.ok("it stands on the map", count(m) == 1 and last(m).x == 100 and last(m).name == "Viewing", count(m) .. " markers")
  T.wait(1200) T.ok("and in the world", (icons.flag or 0) > 0)
  T.mark() T.press("Lead me to the nearest of them") T.ok("the way there", T.told("This way: Viewing, 100 m"), T.notices()) T.press("Stop leading me")
  T.emit("job_offer", {from = "courier", id = "a", title = "Six parcels", pay = 240, at = {x = 40, y = 0, z = 10}, ok = true})
  T.emit("job_offer", {from = "courier", id = "b", title = "For a van", pay = 500, at = {x = 20, y = 0, z = 10}, ok = false, why = "You need a van"}) T.wait(1200)
  T.ok("work near you, only what you may do", T.says("Dates and work") == "Six parcels, $240, and 1 more", T.says("Dates and work"))
  T.emit("job_offer", {from = "taxi", id = "t", title = "Taxi", pay = 90, at = {x = 80, y = 0, z = 10}}) T.emit("job_take", {from = "taxi", id = "t"}) T.wait(100)
  T.ok("you took one: only that", T.says("Dates and work") == "Taxi, your work, and 1 more", T.says("Dates and work"))
  T.emit("job_over", {from = "taxi", id = "t"}) T.emit("date_drop", {from = "home", id = "visit"}) T.wait(100)
  T.ok("a date that is off goes everywhere", count(m) == 0 and not T.says("Dates and work"):find("Viewing"), T.says("Dates and work"))
  T.toggle("Signs for my dates and for work", false) T.ok("switched off", T.says("Dates and work") == "none with a place") T.toggle("Signs for my dates and for work", true)
end)
T.case("favourites with a note", function()
  fresh()
  T.set("read", {}, MORE)
  go(500, 0) T.press("Mark this spot")
  T.fakeVh("ask_text", function(_, start, fn) fn("The key is under the mat") end) T.press("Write a note")
  T.ok("written down and kept", T.says("Note") == "The key is under the mat" and vh.store.get(ID .. ".spots")[1].note == "The key is under the mat", T.says("Note"))
  go(0, 0) T.wait(1100) T.mark() go(490, 0) T.wait(1200)
  T.ok("you come there: you read it", T.told("The key is under the mat"), T.notices())
  T.mark() T.wait(2200) T.ok("once", not T.told("under the mat"))
  local stars = 0
  T.fakeVh("draw_icon", function(name) if name == "star" then stars = stars + 1 end return true end) T.fakeVh("world_to_screen", function() return .2, .2 end)
  go(440, 0) T.toggle("A favourite: its sign shows in the world", true) T.wait(200) T.ok("a favourite has a star", stars > 0 and vh.store.get(ID .. ".spots")[1].star == true)
  T.toggle("A favourite: its sign shows in the world", false) stars = 0 T.wait(200) T.ok("or not", stars == 0)
  T.fakeVh("ask_text", function(_, start, fn) T.value("asked for the note, it shows", start) fn("") end) T.press("Write a note") T.ok("an empty one takes it away", T.says("Note") == "none")
end)

local WORLD = "=world"                                        -- world.lua: places with names on the map of the pause menu
local function atlas()                                       -- what the menu was given last: .list, .calls; .takes = false: it cannot draw on this map
  local a = {list = {}, calls = 0, takes = true}
  T.fakeVh("map_places", function(key, list) if key == "finds" then a.finds = list or {} return a.takes end a.key, a.list, a.calls = key, list or {}, a.calls + 1 return a.takes end)
  T.later(function() T.set("rooms", {}, WORLD) T.set("refused", false, WORLD) T.need("all", WORLD)(true) end)
  T.set("rooms", {}, WORLD) T.need("all", WORLD)(true) T.wait(320)
  return a
end
local function find(a, name) for _, p in ipairs(a.list) do if p.name == name then return p end end end
T.case("every place on the world map", function()
  fresh()
  local a, town = atlas(), T.need("readTown")()
  T.ok("all places, at the start all kinds", a.key == "places" and #a.list == #town and T.says("On the map") == #town .. " places of 46 kinds", #a.list .. ", " .. T.says("On the map"))
  local seen, good = {}, true
  for _, p in ipairs(a.list) do seen[p.group] = true good = good and type(p.name) == "string" and type(p.x) == "number" and p.icon and p.colour and not p.inside end
  T.ok("each with a name, a symbol, a colour and its kind", good and seen["Hospitals"] and seen["Restaurants and cafes"])
  local hospital, shop, view
  for _, p in ipairs(a.list) do hospital, shop, view = hospital or p.group == "Hospitals" and p, shop or p.group == "Shops" and p, view or p.group == "Sights and nature" and p end
  T.ok("the usual hours; always open only where that says something", (not hospital or hospital.note == "always open") and (not shop or shop.note == "usually open 7:00 to 23:00") and (not view or view.note == nil), shop and shop.note)
  local listed, double = 0, false
  local once = {}
  for _, section in ipairs(T.need("SECTIONS", WORLD)) do for _, id in ipairs(section[2]) do listed, double, once[id] = listed + 1, double or once[id] ~= nil or T.need("KIND")[id] == nil, true end end
  T.ok("the page lists each kind once", listed == 46 and not double, listed .. " kinds")
  T.toggle("Usual opening hours at the symbols", false) T.wait(320)
  T.ok("no hours: no notes", #a.list == #town and a.list[1].note == nil)
  T.toggle("Usual opening hours at the symbols", true) T.wait(320)
end)

T.case("the kinds on the world map", function()
  fresh()
  local a, KINDS = atlas(), T.need("KIND")
  local all, hotels, calls = #a.list, 0, a.calls
  for _, p in ipairs(a.list) do hotels = hotels + (p.group == "Hotels" and 1 or 0) end
  T.toggle("Hotels", false) T.toggle("Bars", false) T.toggle("Bars", true) T.wait(320)
  T.ok("one kind less, and one list for three switches", #a.list == all - hotels and a.calls == calls + 1, #a.list .. " of " .. all .. ", " .. a.calls - calls .. " lists")
  T.ok("kept", vh.store.get("kinds", {}).hotel == nil and T.need("keptKinds").hotel.world == false and T.need("keptKinds").bar.world == true)
  T.choose("What are you looking for", "Hotels")
  T.ok("the same switch in Places in Leonida", T.row("Show them on the map").on == false)
  T.toggle("Show them on the map", true) T.wait(320)
  T.ok("and back", #a.list == all and KINDS.hotel.world, #a.list .. " of " .. all)
  T.press("No kind") T.wait(320)
  T.ok("No kind", #a.list == 0 and T.says("On the map") == "0 places of 0 kinds", T.says("On the map"))
  T.press("All kinds") T.wait(320)
  T.ok("All kinds", #a.list == all)
  T.press("Take all kinds off the map") T.wait(320)
  T.ok("off the map from the first page", #a.list == 0)
  T.press("All kinds") T.wait(320)
  T.choose("Their colour", 1) T.wait(320)
  local red = true
  for _, p in ipairs(a.list) do red = red and (p.group ~= "Hotels" or p.colour == "red") end
  T.ok("a colour of your own", red)
  T.choose("Their colour", 6) T.wait(320)
  T.ok("no marker of the game for them", next(T.need("marks")) == nil)
end)

T.case("what there is to find and to do", function()
  fresh()
  T.need("kept", WORLD) T.set("kept", {}, WORLD)
  local a = atlas()
  local function kinds() local n, by = 0, {} for _, p in ipairs(a.finds or {}) do if not by[p.group] then by[p.group], n = 0, n + 1 end by[p.group] = by[p.group] + 1 end return n, by end
  local n, by = kinds()
  T.ok("at first only what there is to do", n == 7 and by["Races"] and not by["Hidden packages"], n .. " kinds")
  T.press("All of them to find") T.wait(320)
  n, by = kinds()
  T.ok("all of them", n == 22 and #a.finds > 5500 and T.says("To find and to do") == #a.finds .. " on the map", n .. " kinds, " .. #a.finds)
  local good = true
  for _, p in ipairs(a.finds) do good = good and #p.name > 0 and #p.name <= 60 and math.abs(p.x) < 16384 and math.abs(p.y) < 16384 end
  T.ok("each with a name and a place", good)
  T.toggle("Safes", false) T.wait(320)
  n, by = kinds()
  T.ok("one kind less, kept", not by["Safes"] and vh.store.get("finds", {}).safe == false or T.need("kept", WORLD).safe == false)
  T.press("None of them to find") T.press("None of them to do") T.wait(320)
  T.ok("none", #a.finds == 0 and T.says("To find and to do") == "0 on the map")
  T.set("kept", {}, WORLD)
end)

T.case("what you can walk into", function()
  fresh()
  -- The list goes out 300 ms after the event, and the event itself takes a picture: 320 ms were too short in the game (2026-12-27).
  local function sent() T.wait(120) T.till(3000, function() return T.need("waits", WORLD) == false end) end
  local a = atlas()
  local cells, cell, KIND = T.need("cells"), T.need("cell"), T.need("KIND")
  local town, all = T.need("readTown")(), #a.list
  local cafe, bar                                            -- places of the table with none of their group close to them
  for _, s in ipairs(town) do
    local alone = (s.kind == "food" and not cafe) or (s.kind == "bar" and not bar)
    for _, o in ipairs(alone and town or {}) do if o ~= s and math.abs(o.x - s.x) < 40 and math.abs(o.y - s.y) < 40 then alone = false break end end
    if alone and s.kind == "food" then cafe = s elseif alone then bar = s end
  end
  if not cafe or not bar then return T.skip("rooms", "no cafe or bar that stands alone in places.txt") end
  T.mark() T.need("M", WORLD).ask()                             -- comes round every minute
  T.ok("it asks for the rooms while it knows none", T.sent("rooms_ask") >= 1, T.sent("rooms_ask") .. " times")
  T.emit("rooms", {from = "shops", part = 1, parts = 2, list = {{id = "a", x = cafe.x + 9, y = cafe.y + 9, z = 1, kind = "food", name = "Cafe"}, {id = "b", x = bar.x + 13, y = bar.y, z = 1, kind = "food", name = "Diner"}}})
  sent()
  T.ok("half an answer changes nothing", find(a, cafe.name).inside == nil)
  T.emit("rooms", {from = "shops", part = 2, parts = 2, list = {{id = "c", x = bar.x + 25, y = bar.y, z = 1, kind = "food", name = "Test room"}, {id = "d", x = 99999, y = 99999, z = 1, kind = "nonsense", name = "No"}, 7, {id = "e", x = "a"}}})
  sent()
  local function near(x, y) for _, p in ipairs(a.list) do if math.abs(p.x - x) < 0.01 and math.abs(p.y - y) < 0.01 then return p end end end
  local c, b, r = near(cafe.x + 9, cafe.y + 9), near(bar.x + 13, bar.y), near(bar.x + 25, bar.y)
  T.ok("12.7 m beside a place of its kind: that place, where the room is", c and c.name == cafe.name and c.inside == true and c.group == "Restaurants and cafes" and not near(cafe.x, cafe.y), c and c.name)
  T.ok("13 m, another kind of the same group: that place as well", b and b.name == bar.name and b.inside and b.group == "Bars", b and b.name)
  T.ok("nothing near: a place of its own, with the word for it", r and r.name == "Test room" and r.inside and r.group == "Restaurants and cafes" and r.note == "usually open 8:00 to 0:00", r and r.note)
  T.ok("no other one, and nothing twice", #a.list == all + 1 and T.says("You can walk into") == "3", #a.list .. " of " .. all .. ", " .. T.says("You can walk into"))
  T.mark() T.need("M", WORLD).ask()
  T.ok("not asked for again", T.sent("rooms_ask") == 0, T.sent("rooms_ask") .. " times")
  local many = {}                                             -- as many as there really are
  for i = 1, 700 do local s = town[1 + i * 7 % #town] many[i] = {id = tostring(i), x = s.x + 3, y = s.y - 3, z = 0, kind = s.kind, name = "Room"} end
  for k = 1, 4 do T.emit("rooms", {from = "shops", part = k, parts = 4, list = table.move(many, k * 175 - 174, k * 175, 1, {})}) end
  local inside = 0
  T.till(3000, function() inside = 0 for _, p in ipairs(a.list) do inside = inside + (p.inside and 1 or 0) end return inside >= 700 end)
  T.ok("seven hundred rooms, each once", inside == 700 and #a.list <= all + 700, inside .. " rooms, " .. #a.list .. " places")
  T.emit("rooms", {from = "shops", list = {}}) sent()
  T.ok("an empty list: they are gone", #a.list == all and T.says("You can walk into") == "none known" and near(cafe.x, cafe.y) ~= nil, #a.list .. " of " .. all)
  T.emit("rooms", 5) T.emit("rooms", {part = 3, parts = 2, list = {}}) T.emit("rooms", {part = 1, parts = 1}) sent()
  T.ok("a wrong answer does nothing", #a.list == all)
end)

T.case("doors near you on the minimap", function()
  local m = fresh()
  atlas()
  local ROW = "Doors near you on the minimap"
  T.later(function() T.toggle(ROW, true) T.emit("rooms", {from = "shops", list = {}}) end)
  T.toggle(ROW, true)
  local signs, list = T.need("signs", WORLD), {}
  local function some() local k = 0 for _ in pairs(signs) do k = k + 1 end return k end
  for i = 1, 9 do list[i] = {id = "r" .. i, x = 20000 + i * 10, y = 20000, z = 5, kind = "food", name = "Cafe"} end
  list[10] = {id = "flat", x = 20005, y = 20000, kind = "food", name = "Cafe"}      -- without a height
  go(19000, 20000) T.emit("rooms", {from = "shops", list = list}) T.wait(1200)
  T.ok("far from all: none", some() == 0 and count(m) == 0, some())
  go(20000, 20000) T.wait(1200)
  local furthest, green = 0, true
  for _, v in pairs(m) do furthest = math.max(furthest, v.x) green = green and v.colour == "green" end
  T.ok("the six nearest, green", some() == 6 and count(m) == 6 and furthest == 20060 and green, some() .. ", " .. furthest)
  go(19870, 20000) T.wait(1200)                                 -- 140 m and more: only what was there already stays, up to 150 m
  T.ok("one that was there stays a little longer", some() == 1 and count(m) == 1, some())
  T.toggle(ROW, false) T.wait(100) T.ok("switched off: gone at once", some() == 0 and count(m) == 0, some())
  go(20000, 20000) T.wait(1200) T.ok("and it stays off", count(m) == 0, count(m))
  full = true T.toggle(ROW, true) T.wait(1200) T.ok("the game takes no more markers: nothing breaks", some() == 0 and count(m) == 0, some())
  full = false T.set("full", 0, WORLD) T.wait(1200) T.ok("half a minute later they come", some() == 6, some())
  T.emit("rooms", {from = "shops", list = {}}) T.wait(100) T.ok("the rooms are gone, and the signs with them", some() == 0 and count(m) == 0, count(m))
end)

T.case("a menu that cannot draw places", function()
  fresh()
  local a = atlas()
  go(-1000, 100)
  a.takes = false
  T.toggle("Hotels", false) T.toggle("Hotels", true) T.wait(320)
  T.ok("it is said on the page", T.says("On the map") == "not in this version of the game", T.says("On the map"))
  T.choose("What are you looking for", "Hotels")
  local had = T.row("Show them on the map").on
  T.ok("the markers of the game as before, none at first", had == false and next(T.need("marks")) == nil and T.row("On the map: how many of a kind") ~= nil)
  T.toggle("Show them on the map", true) T.wait(3500)
  local n = count(T.need("marks"))
  T.ok("the nearest ten", n == 10, n .. " markers")
  T.press("Take all kinds off the map") T.wait(1200)
  T.ok("and off again", next(T.need("marks")) == nil and T.need("KIND").hotel.world == true)
  T.set("refused", false, WORLD) T.need("build")()
  T.ok("with the new way these two settings are not needed", T.row("On the map: how many of a kind") == nil and T.row("The game's icons on the map") == nil)
end)

T.case("other parts ask for real places", function()
  fresh()
  go(-1000, 100)
  T.mark() T.emit("place_find", {["for"] = "test", kinds = {"food", "fun"}, from = 100, to = 2500}) T.wait(300)
  local n, v = T.sent("place_found")
  local good, far = type(v) == "table" and v["for"] == "test" and #v.list > 0 and #v.list <= 12, 0
  for _, s in ipairs(good and v.list or {}) do
    local d = math.sqrt((s.x + 1000) ^ 2 + (s.y - 100) ^ 2)
    if d < 100 or d > 2500 or d < far or s.kind ~= "food" and s.kind ~= "fun" or not s.name then good = false end
    far = d
  end
  T.ok("up to twelve, of these kinds, that far, nearest first", n == 1 and good, n .. " answers, " .. (v and #v.list or 0) .. " places")
  T.mark() T.emit("place_find", {["for"] = "test", kinds = {"food"}, from = 0, to = .01}) T.wait(300)
  n, v = T.sent("place_found")
  T.ok("nothing there: an empty answer", n == 1 and #v.list == 0)
  T.mark() T.emit("place_find", "food") T.emit("place_find", {}) T.wait(300)
  T.ok("a wrong question: no answer", T.sent("place_found") == 0)
end)

T.case("the places of other mods", function()
  fresh()
  T.emit("places", {from = "Test clinics", list = {{name = "Far", x = 900, y = 0, z = 0}, {name = "Near", x = 100, y = 0, z = 0}, {name = "Broken"}, 7}}) T.wait(300)
  local r = T.row("Place", "choice")
  T.ok("listed, nearest first, without the broken ones", r and #r.options == 2 and r.options[1] == "Near (Test clinics)", r and table.concat(r.options, ", "))
  go(850, 0) T.press("Nearest first again")
  T.ok("Nearest first again", T.row("Place", "choice").options[1] == "Far (Test clinics)", T.row("Place", "choice").options[1])
  T.mark() T.press("Lead me there")
  T.ok("the way there", T.told("This way: Far, 50 m"), T.notices())
  T.press("Stop leading me")
  T.emit("places", {from = "Test clinics", list = {{name = "Far", x = 900, y = 0, z = 0}, {name = "Moved", x = 800, y = 0, z = 0}}}) T.wait(300)
  r = T.row("Place", "choice")
  T.ok("another place in the same number: the list follows", r and table.concat(r.options, ", "):find("Moved", 1, true) and not table.concat(r.options, ", "):find("Near", 1, true), r and table.concat(r.options, ", "))
  local many = {}
  for i = 1, 40 do many[i] = {name = "P" .. i, x = i, y = 0, z = 0} end
  T.emit("places", {from = "Many", list = many}) T.wait(300)
  T.ok("at most 24 of one mod", #T.row("Place", "choice").options == 26, #T.row("Place", "choice").options .. " in all")
  if not T.rehearsal then return end                         -- a mod that is switched off stops answering: two to three minutes, too long for the game
  T.mark() T.wait(61000)
  T.ok("it asks the others every minute", T.sent("places_ask") >= 1, T.sent("places_ask") .. " times")
  T.wait(95000)     -- 90 s without an answer, looked at once a minute
  T.ok("no answer any more, its mod is off: its places go", T.row("Place", "choice") == nil, T.row("Place", "choice") and #T.row("Place", "choice").options .. " still there")
end)

T.case("other mods lead you, your own choice comes first", function()
  fresh()
  T.toggle("Other mods may lead me", true)
  T.mark() T.emit("guide_to", {name = "Clinic", x = 100, y = 0, z = 0, from = "Test"}) T.wait(200)
  T.ok("another mod leads you", T.told("This way: Clinic, 100 m") and T.says("Leading you to") == "Clinic, 100 m", T.notices())
  T.emit("guide_off", {from = "Somebody else"}) T.wait(200)
  T.ok("only the same mod ends it", T.says("Leading you to") == "Clinic, 100 m", T.says("Leading you to"))
  T.emit("guide_off", {from = "Test"}) T.wait(200)
  T.ok("and it does", T.says("Leading you to") == "nowhere", T.says("Leading you to"))
  T.press("Mark this spot") go(0, 300) T.press("Lead me there")
  T.emit("guide_to", {name = "Clinic", x = 100, y = 0, from = "Test"}) T.emit("guide_off", {from = "Test"}) T.wait(200)
  T.ok("your own way stays", T.says("Leading you to") == "Marker 1, 300 m", T.says("Leading you to"))
  T.press("Stop leading me")
  T.toggle("Other mods may lead me", false)
  T.emit("guide_to", {name = "Clinic", x = 100, y = 0, from = "Test"}) T.wait(200)
  T.ok("switched off: nobody leads you", T.says("Leading you to") == "nowhere", T.says("Leading you to"))
  T.toggle("Other mods may lead me", true)
  T.mark() T.emit("guide_to", {name = "Nowhere"}) T.emit("guide_to", 5) T.wait(200)
  T.ok("a place without a position is ignored", T.notices() == "", T.notices())
end)

T.case("real markers, and they come back with the part", function()
  T.need("build")()
  T.later(function()
    if not runs() then turn(true) end
    for _ = 1, 25 do if T.row("Remove this marker") then T.press("Remove this marker") end end
  end)
  T.press("Mark this spot")
  local id = T.need("pins", MINE)[T.need("spots", MINE)[1]]
  T.game("the game made the marker", id, tostring(id))
  T.press("Lead me there") T.press("Stop leading me")
  T.fakeVh("ask_text", function(_, _, fn) fn("Test hut") end)
  T.press("Give it a name") T.choose("Colour", 5)
  T.shot("marker-green")
  turn(false)
  T.ok("the part is off", not runs())
  turn(true)
  local s = T.need("spots", MINE)[1]
  T.ok("on again: name and colour are kept", s and s.name == "Test hut" and s.colour == 5 and T.need("pins", MINE)[s], s and s.name)
end)

T.case("the doors of the town, for real", function()         -- with the part that knows the rooms, at a real door; needs Shops and counters
  if T.rehearsal then return T.skip("the doors of the town", "only in the game") end
  local N, you = vh.native, me()
  if not you or N("PED::IS_PED_ON_FOOT", you) ~= true then return T.skip("the doors of the town", "you are not on foot") end
  local on, switch = T.need("running", BUNDLE), T.need("switchPart", BUNDLE)
  if not on.shops then switch("shops", true) T.later(function() switch("shops", false) end) T.till(3000, function() return on.shops ~= nil end) T.wait(500) end
  local M = T.need("M", WORLD)
  if #T.need("rooms", WORLD) == 0 then M.ask() end
  local t = vh.ticks()
  local known = T.till(20000, function() return #T.need("rooms", WORLD) > 1000 end) == true
  T.game("the map knows the rooms", known, #T.need("rooms", WORLD) .. " rooms after " .. vh.ticks() - t .. " ms")
  if not known then return end
  T.wait(600) T.value("on the page: you can walk into", T.says("You can walk into"))
  local from, way, best, far = N("ENTITY::GET_ENTITY_COORDS", you, true), N("ENTITY::GET_ENTITY_HEADING", you), nil, 1e9
  for _, r in ipairs(T.need("rooms", WORLD)) do local d = r.z and (r.x - from.x) ^ 2 + (r.y - from.y) ^ 2 or 1e9 if d < far then best, far = r, d end end
  if not best then return T.game("a room with a height", false, "none") end
  T.later(function() N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", you, from, false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", you, way) N("ENTITY::FREEZE_ENTITY_POSITION", you, false) end)
  N("ENTITY::FREEZE_ENTITY_POSITION", you, true)
  N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", you, {x = best.x, y = best.y, z = best.z + 1.1}, false, false, false, 0.0)
  T.wait(400) T.till(9000, function() return N("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", you) == true end) N("ENTITY::FREEZE_ENTITY_POSITION", you, false)
  local signs = T.need("signs", WORLD)
  T.till(6000, function() return signs[best] ~= nil end)
  local n = 0 for _ in pairs(signs) do n = n + 1 end
  T.game("the door you stand at has its sign, and at most six are up", signs[best] ~= nil and n <= 6, string.format("%s, %d signs", best.name, n))
  T.wait(1500) T.shot("doors-on-the-minimap") T.look("signs at the doors", "green signs on the minimap? picture 'doors-on-the-minimap'")
end)

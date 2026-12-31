-- Test of Come back here (docs/mod-tests.md): what it notes and when, when it asks after a load, and what comes back.
-- The place, the car, the clock and the sky are the test's own: you are only moved in the last case, to where you stand.
local COORDS, HEADING, CAR, SEAT, WANTED = "ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_HEADING", "PED::GET_VEHICLE_PED_IS_USING", "VEHICLE::GET_PED_IN_VEHICLE_SEAT", "PLAYER::GET_PLAYER_WANTED_LEVEL"
local WATER, HEIGHT, DARK, SWITCH = "ENTITY::IS_ENTITY_IN_WATER", "ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", "CAM::IS_SCREEN_FADED_OUT", "STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS"
local GO, TURN, HOLD, CLOCK, SKY = "ENTITY::SET_ENTITY_COORDS", "ENTITY::SET_ENTITY_HEADING", "ENTITY::FREEZE_ENTITY_POSITION", "CLOCK::SET_CLOCK_TIME", "MISC::SET_WEATHER_TYPE"
local SIT, OUT, GUN = "PED::SET_PED_INTO_VEHICLE", "PED::_WARP_PED_OUT_OF_VEHICLE", "WEAPON::SET_CURRENT_PED_WEAPON"
local YES, NOTE, BACK = "Yes, take me back", "Remember this place now", "Go to the remembered place"
local cfg = T.need("cfg")
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end

local start = "ask"                                           -- SETTINGS > System > Where you start after loading: here the mod asks
local at, wanted, car, driver, water, height, dark, switch, face, char, made, parts, dims   -- the world of the test
local function key() return "spot_" .. string.format("%X", char) end
local function stage()
  at, wanted, car, driver, water, height, dark, switch, face = {x = 1000, y = 2000, z = 30}, 0, nil, true, false, 1, false, false, 2.2
  char, made, parts, dims = 0xA1, {}, {}, {}
  T.fake(COORDS, function() return {x = at.x, y = at.y, z = at.z} end)
  T.fake(GO, function(_, p) at = {x = p.x, y = p.y, z = p.z} end)
  T.fake(HEADING, function() return face end)                  -- radians
  T.fake(CAR, function() return car end)
  T.fake(SEAT, function() return driver and me() or nil end)
  T.fake(WANTED, function() return wanted end)
  T.fake(WATER, function() return water end)
  T.fake(HEIGHT, function() return height end)
  T.fake(DARK, function() return dark end)
  T.fake(SWITCH, function() return switch end)
  T.fake("CLOCK::GET_CLOCK_HOURS", 21) T.fake("CLOCK::GET_CLOCK_MINUTES", 35) T.fakeVh("weather", function() return nil end) T.fake("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME", 777)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("WEAPON::HAS_PED_GOT_WEAPON", true)
  for _, name in ipairs({TURN, HOLD, CLOCK, SKY, SIT, OUT, GUN, "STREAMING::REQUEST_COLLISION_AT_COORD"}) do T.fake(name, nil) end
  T.fakeVh("model_key", function() return char end)
  T.fakeVh("weapon", function() return 4242 end)
  T.fakeVh("vehicle_parts", function() return #made > 0 and {11, 22} or {11, 33}, true end)
  T.fakeVh("spawn_vehicle", function(model, p, h) made[#made + 1] = {model = model, x = p.x, y = p.y, h = h} return me() end)
  T.fakeVh("add_part", function(_, id) parts[#parts + 1] = "+" .. id return id ~= 99 end)
  T.fakeVh("remove_part", function(_, id) parts[#parts + 1] = "-" .. id return true end)
  T.fakeVh("dim", function(a) dims[#dims + 1] = a end)
  for name, v in pairs({spot = false, died = false, settledAt = vh.ticks() + 999999, nextSave = 0}) do T.set(name, v) end
  T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end) T.fake("MISC::IS_POSITION_OCCUPIED", false)
  T.set("copy", nil) T.set("cell", false) T.set("offer", nil) T.set("waitFrom", nil) T.set("lastWho", string.format("%X", char))
  T.set("askedAt", -1e9) T.set("writtenAt", -1e9) T.set("unknown", false) T.fakeVh("mission", function() return false end)
  start = "ask" T.fakeVh("save_state", function() return {on = true, matched = true, start = start} end)
  for _, k in ipairs(vh.store.keys()) do if k:sub(1, 5) == "spot_" then vh.store.delete(k) end end
end
local function noted() return vh.store.get(key()) end
local function due() T.set("settledAt", 0) T.set("nextSave", 0) T.wait(700) end        -- calm for long enough: the next look notes
local function away() at = {x = 5000, y = 2000, z = 30} T.set("copy", nil) end         -- the safehouse; the car from before is gone
local function load(slow)                                      -- the game put you there; it asks four seconds later
  T.mark() T.emit("player_spawned", {}) T.wait(slow and 3000 or 200)
  if not slow then local from = T.get("waitFrom") if from then T.set("waitFrom", from - 4000) end T.wait(700) end
end
local function asks() return T.need("offer") ~= nil and T.panel() ~= nil and T.panel().text:find("Back to where you were", 1, true) ~= nil end
local function took(ms) T.till(ms or 6000, function() return not T.need("busy") and #dims > 0 and dims[#dims] == 0 end) T.wait(100) end

T.case("what it notes, and how often", function()
  stage()
  T.ok("no place yet", T.says("Remembered") == "no place yet" and T.says("With") == "-" and T.says("Distance") == "-", T.says("Remembered"))
  T.slide("Remembers every", 5)
  due()
  local s = noted()
  T.ok("the place, the time, the sky and the gun", s and s.x == 1000 and s.y == 2000 and s.hour == 21 and s.minute == 35 and s.weather == 777 and s.weapon == 4242 and math.abs(s.h - 2.2) < .001 and not s.car, s and vh.json.encode(s))
  T.ok("the panel", T.says("Remembered") == "just now" and T.says("With") == "no car, 21:35" and (T.says("Distance") == "0 m" or T.says("Distance") == "0 yd"), T.says("With"))
  at.x = 1300
  T.wait(3500)
  T.ok("not before the 5 s are over", noted().x == 1000 and (T.says("Distance") == "300 m" or T.says("Distance") == "328 yd"), T.says("Distance"))
  T.wait(2200)
  T.ok("again after 5 s", noted().x == 1300, "x " .. noted().x)
  car = me() T.fakeVh("model_key", function(e) return char end) due()
  s = noted()
  T.ok("the car I drive with its parts", s.car and s.car.model == string.format("%d", char) and #s.car.parts == 2 and T.says("With") == "your car, 21:35", T.says("With"))
  for _, w in ipairs({{300, "5 min ago"}, {3 * 3600, "3 h ago"}, {3 * 86400, "3 days ago"}}) do
    s.at = os.time() - w[1] - 5
    vh.store.set(key(), s)
    T.ok(w[2], T.says("Remembered") == w[2], T.says("Remembered"))
  end
end)

T.case("standing still: the store is not written at every look", function()
  stage() T.slide("Remembers every", 5)
  local writes, set = 0, vh.store.set
  vh.store.set = function(k, v) if tostring(k):sub(1, 5) == "spot_" then writes = writes + 1 end return set(k, v) end
  T.later(function() vh.store.set = set end)
  due() T.ok("the first look is written", writes == 1 and noted() ~= nil, writes)
  for _ = 1, 4 do T.set("nextSave", 0) T.wait(700) end
  T.ok("four more looks at the same place with the same things: no write to the disk", writes == 1, writes .. " writes")
  T.set("writtenAt", vh.ticks() - 61000) T.set("nextSave", 0) T.wait(700) T.ok("once a minute all the same, for the clock", writes == 2, writes)
  at.x = 1010 T.set("nextSave", 0) T.wait(700) T.ok("ten metres on: written", writes == 3 and noted().x == 1010, writes)
  T.fakeVh("weapon", function() return 5151 end) T.set("nextSave", 0) T.wait(700) T.ok("another gun in the hand: written", writes == 4 and noted().weapon == 5151, writes)
  T.mark() T.press(NOTE) T.ok("the row always writes", writes == 5 and T.told("noted"), writes)
end)

T.case("only calm moments", function()
  stage()
  due()
  local function not_at(what, x)                               -- somewhere else, but not a moment to note
    at.x = x
    T.set("nextSave", 0) T.set("settledAt", 0) T.wait(700)
    T.ok("not " .. what, noted().x == 1000, "noted: x " .. noted().x)
    T.mark() T.press(NOTE)
    T.ok("nor with the button, and it says so: " .. what, noted().x == 1000 and T.told("not now"), T.notices())
  end
  wanted = 2 not_at("while the police are after me", 1100) wanted = 0
  water = true not_at("in the water", 1200) water = false
  height = 9 not_at("in the air", 1300) height = 1
  car, driver = me(), false not_at("in a passenger seat", 1400) car, driver = nil, true
  T.fakeVh("mission", function() return true end) not_at("in a mission", 1400) T.fakeVh("mission", function() return false end)
  dark = true T.set("nextSave", 0) T.set("settledAt", 0) T.wait(700)
  T.ok("not on a dark screen, and not for 20 s after it", noted().x == 1000 and T.need("settledAt") - vh.ticks() > 18000, (T.need("settledAt") - vh.ticks()) // 1000 .. " s to go")
  dark = false
  T.mark() T.press(NOTE)
  T.ok("the button on a calm moment", noted().x == 1400 and T.told("noted"), T.notices())
end)

T.case("after a load it asks, and everything comes back", function()
  stage()
  car = me() due() car = nil
  away()
  load(true)
  T.ok("not at once: the game is still settling", T.panel() == nil and T.get("offer") == nil)
  T.wait(2200)
  local q = T.panel()
  T.ok("it asks, yes or no, by its name", asks() and q.kind == "call" and q.name == "Come back here" and q.text:find("with your car", 1, true) ~= nil and q.options[1].text == "Take me back" and q.options[2].text == "Stay here", T.notices())
  T.ok("one question", select(2, T.panel()) == 1)
  T.set("nextSave", 0) T.set("settledAt", 0) T.wait(700)
  T.ok("the safehouse is not noted while you decide", noted().x == 1000)
  T.mark() T.answer("yes") took()
  T.ok("you are there", at.x == 1000 and at.y == 2000 and T.told("where you were"), T.notices())
  T.switch("you face as you did", TURN, 2.2, nil, .001)
  T.switch("your feet are free again", HOLD, 0, 0)
  T.ok("the screen went dark and is light again", dims[1] == 1 and dims[#dims] == 0)
  local n, a = T.called(CLOCK)
  T.ok("the time of day", n == 1 and a[1] == 21 and a[2] == 35, n .. " times")
  T.ok("the weather", T.called(SKY) == 1 and T.last(SKY, 1) == 777, T.called(SKY) .. " times")
  T.ok("... and it goes on from there: the game is not told to keep it", T.last(SKY, 3) == 0, T.last(SKY, 3))
  T.ok("the gun in my hand", T.called(GUN) == 1 and T.last(GUN, 2) == 4242, T.called(GUN) .. " times")
  T.ok("a copy of my car, facing as it did", #made == 1 and made[1].model == char and made[1].x == 1000 and math.abs(made[1].h - 2.2) < .001 and T.called(SIT) == 1 and T.last(SIT) == -1, #made .. " cars")
  T.ok("with its parts, not others; the one that is there is left alone", table.concat(parts, " ") == "-22 +33", table.concat(parts, " "))
  T.ok("the place stays noted for a while", T.need("settledAt") - vh.ticks() > 10000)
  local let T.fakeVh("release", function(e) let = e return true end)
  T.ok("the mod holds the copy", T.get("copy") ~= nil)
  T.need("unmark")() T.need("letCopy")()
  T.ok("the mod is switched off: the copy is the game's from now on, nothing is held", let ~= nil and T.get("copy") == nil and T.get("wayMark") == nil, tostring(let))
end)

T.case("the parts of the copy", function()
  stage()
  local fit, has, order = T.need("fit"), {}, nil
  T.fakeVh("vehicle_parts", function() return has, true end)
  local function run(on, wanted) has, parts = on, {} local refused = fit(me(), wanted) order = table.concat(parts, " ") return refused end
  T.ok("the same parts: not one call", run({1, 2, 3}, {3, 1, 2}) == 0 and order == "", order)
  T.ok("off with the wrong ones first, then the missing ones", run({1, 2, 3}, {2, 5, 6}) == 0 and order == "-1 -3 +5 +6", order)
  T.ok("a car without parts", run({1, 2}, {}) == 0 and order == "-1 -2", order)
  T.ok("a list that cannot be read counts as empty", run(nil, {4}) == 0 and order == "+4", order)
  T.ok("a part named twice is put on once", run({}, {4, 4}) == 0 and order == "+4", order)
  T.ok("a refused part is counted, the others go on", run({}, {99, 4}) == 1 and order == "+99 +4", order)
  local told, sat = {}, nil
  T.fakeVh("log", function(text) told[#told + 1] = text end)
  T.fake(SIT, function() sat = #parts end)
  local function back(list)
    has, parts, made, told, sat, dims = {11, 22}, {}, {}, {}, nil, {}
    vh.store.set(key(), {x = 1000, y = 2000, z = 30, h = 1, at = os.time(), hour = 1, minute = 2, car = {model = "161", parts = list}})
    away() T.press(BACK) took()
  end
  back({11, 99})
  T.ok("one line in the log, you sit in it when it is finished", table.concat(told, "|") == "come-back: this game does not know 1 parts of the car" and sat == 2, table.concat(told, "|"))
  back({11, 33})
  T.ok("nothing refused: no line", #told == 0 and #parts == 2, table.concat(told, "|"))
  back(nil)
  T.ok("the list was not complete: the car stays as it is built", #parts == 0 and sat == 0 and #made == 1, table.concat(parts, " "))
end)

T.case("somebody parks where my car stood", function()
  stage() car = me() due() car = nil
  local F = T.need("F") local at0, near0, taken = F.at, F.near, nil T.later(function() F.at, F.near = at0, near0 end)
  F.at = function(p, _, room, mine) if room then taken = {room, mine} end return room == nil and math.abs(p.x - 1000) + math.abs(p.y - 2000) > 10, "a vehicle" end
  away() dims = {} T.mark() T.press(BACK) took()
  T.ok("the car goes to the next free place in its line, and I sit in it", #made == 1 and math.abs(math.sqrt((made[1].x - 1000) ^ 2 + (made[1].y - 2000) ^ 2) - 14) < .1 and T.called(SIT) == 1 and T.told("a little further on"), T.notices())
  T.ok("its own bay may be narrow, and I do not count myself", taken and taken[1] == 2.3 and taken[2] == true, "")
  F.at, F.near = function() return false, "a vehicle" end, function() return nil, nil, nil, "none" end T.fakeVh("road_near", function(p) return {x = p.x + 5, y = p.y, z = p.z}, 90 end)
  away() dims = {} made = {} T.mark() T.press(BACK) took() T.ok("no room at all: I am there without it, and it says why", #made == 0 and at.x == 1000 and T.called(SIT) == 0 and T.told("other cars take all the room"), T.notices())
  F.at, F.near = at0, near0 local let = 0 T.fakeVh("release", function() let = let + 1 return true end)
  away() dims = {} T.press(BACK) took() T.ok("room again: one car", #made == 1, #made) dims = {} T.mark() T.press(BACK) took()
  T.ok("the car from before stands there still: no second one, I sit in it", #made == 1 and T.called(SIT) == 1 and let == 0, #made .. " cars")
  T.need("copy").model = 1 dims = {} T.press(BACK) took() T.ok("the car from before was another one: that one is given back, a new one comes", #made == 2 and let == 1, #made .. " cars, " .. let .. " given back")
  T.emit("custody", {on = true}) T.wait(50) away() dims = {} T.mark() T.press(BACK) T.wait(300) T.ok("not out of a cell", at.x == 5000 and T.told("not out of a cell"), T.notices()) T.emit("custody", {on = false}) T.wait(50)
end)

T.case("each thing has its own switch", function()
  stage()
  car = me() due() car = nil
  for _, w in ipairs({{"My vehicle (a copy)", SIT}, {"The gun in my hand", GUN}, {"The time of day", CLOCK}, {"The weather", SKY}}) do
    away() dims = {}
    T.toggle(w[1], false)
    T.mark() T.press(BACK) took()
    T.ok("without: " .. w[1], T.called(w[2]) == 0 and at.x == 1000, T.called(w[2]) .. " times")
    T.toggle(w[1], true)
  end
  away() dims = {}
  T.fakeVh("spawn_vehicle", function() end)
  T.mark() T.press(BACK) took()
  T.ok("no car without experimental spawning, and it says so", T.told("without the car") and at.x == 1000 and T.called(SIT) == 0, T.notices())
  away() dims, car = {}, me()
  T.mark() T.press(BACK) took()
  T.ok("first out of the car you sit in", T.called(OUT) == 1, T.called(OUT) .. " times")
end)

T.case("no answer, already there, the police, without asking", function()
  stage()
  due() away() load()
  T.ok("it asks", asks() and not T.told("with your car"), T.notices())
  T.answer("no") T.wait(300)
  T.ok("no: you stay", at.x == 5000 and T.need("offer") == nil and T.panel() == nil)
  T.key(YES) T.wait(300)
  T.ok("and the key does nothing any more", at.x == 5000 and #dims == 0)
  for _, why in ipairs({"timeout", "closed", "scene"}) do
    load() T.answer(nil, why) T.wait(300) T.key(YES) T.wait(300)
    T.ok("no answer (" .. why .. "): you stay", at.x == 5000 and #dims == 0 and T.need("offer") == nil)
  end
  load() T.key(YES) took()
  T.ok("the key is a yes too, and the question goes", at.x == 1000 and T.panel() == nil, T.notices())
  away() dims = {} load() T.set("offerTill", vh.ticks()) T.wait(700)
  T.ok("too late: the question goes with the offer", T.need("offer") == nil and T.panel() == nil)
  load() load()
  T.ok("loaded again: one question, not two", asks() and select(2, T.panel()) == 1, select(2, T.panel()))
  T.answer("yes") took()
  T.ok("and it is answered", at.x == 1000, T.notices())
  away() dims = {} load() T.emit("player_died", {}) T.wait(300) load()
  T.ok("dead before you answered: the question is gone", T.need("offer") == nil and T.panel() == nil)
  local seconds, ask = nil, vh.call
  T.fakeVh("call", function(spec) seconds = spec.seconds return ask(spec) end)
  T.slide("Time to answer", 10) load()
  T.ok("the time to answer", asks() and seconds == 10, tostring(seconds) .. " s")
  wanted = 1 T.mark() T.answer("yes") T.wait(300)
  T.ok("not while the police are after me", at.x == 5000 and T.told("not while the police"), T.notices())
  wanted = 0
  T.fakeVh("call", function() end) load()
  T.ok("no question possible: a message with the key", T.need("offer") ~= nil and T.told("Press the key") and T.told("within 10 seconds") and math.abs(T.need("offerTill") - vh.ticks() - 9000) < 1500, T.notices())
  T.key(YES) took()
  T.ok("and the key takes you back", at.x == 1000)
  away() dims = {} T.fakeVh("call", ask) load() T.mark() T.press(BACK) took()
  T.ok("the row takes you back and the question goes", at.x == 1000 and T.panel() == nil, T.notices())
  at.x = 1030 load()
  T.ok("30 m away: it does not ask", not asks(), T.notices())
  away() T.choose("When this mod asks", 2) dims = {} load() took()
  T.ok("without asking it takes me back", at.x == 1000 and T.panel() == nil and T.told("where you were"), T.notices())
  vh.store.delete(key()) away() load()
  T.ok("nothing noted: nothing happens", at.x == 5000 and T.notices() == "", T.notices())
  T.mark() T.press(BACK)
  T.ok("nor with the row, and it says so", T.told("no place noted yet") and at.x == 5000, T.notices())
end)

T.case("the menu says that a save was loaded", function()
  stage() due() away()
  local function told(v)                                      -- "save_loaded", and the four seconds after it
    T.mark() T.emit("save_loaded", v or {matched = true, older = false, asked = false, day = 3, from = "autosave"}) T.wait(200)
    local from = T.get("waitFrom") if from then T.set("waitFrom", from - 4000) end T.wait(700)
  end
  told()
  T.ok("the mod was started again with the stores of the save and saw no player_spawned: it asks", asks(), T.notices())
  told() T.ok("told again within the minute: one question, not two", asks() and select(2, T.panel()) == 1, select(2, T.panel()))
  T.answer("no") T.wait(300)
  T.set("askedAt", -1e9) load() T.ok("a load the mod saw itself", asks()) told()
  T.ok("and the menu's word after it: still one question", asks() and select(2, T.panel()) == 1, select(2, T.panel())) T.answer("no") T.wait(300)
  T.set("askedAt", -1e9) T.emit("player_died", {}) T.wait(300) load()
  T.ok("after dying the hospital is right", not asks())
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(300) told()
  T.ok("you died and then loaded a save: it asks", asks(), T.notices()) T.answer("no") T.wait(300)
  T.wait(1800) T.set("askedAt", -1e9) T.fakeVh("mission", function() return true end) told()
  T.ok("the save is in the middle of a mission: nothing is asked and no card comes", not asks() and T.need("offer") == nil and not T.told("What happened so far"), T.notices())
  T.wait(1800) T.ok("but the page has it", T.says("Money") ~= "-", T.says("Money"))
  T.fakeVh("mission", function() return false end)
end)

T.case("the menu takes you back by itself: the mod does not ask", function()
  stage() due() away()
  local guns = {}
  local function told() local times, v = T.sent("came_back") return times, v or {} end
  T.fake(GUN, function(_, w) guns[#guns + 1] = w end)
  T.set("with", {partner = {kind = "partner", at = vh.ticks(), n = 1, names = {"Ana"}}}) due()
  at = {x = 1000, y = 2000, z = 30} due() away() guns = {}
  start = "saved" load()
  T.ok("where you saved: no question, and it moves nobody", not asks() and T.need("offer") == nil and at.x == 5000 and #dims == 0, T.notices())
  T.mark()
  T.emit("start_place", {done = true, known = true, x = 1003.0, y = 2001.0, z = 30.0, car = false, why = ""}) T.wait(400)
  local times, v = told()
  T.ok("the menu has put you there: the gun, and the others hear of it", guns[1] == 4242 and times == 1 and v.x == 1003 and at.x == 5000 and #dims == 0, vh.json.encode(v))
  T.mark()
  T.emit("start_place", {done = true, known = true, x = 3000.0, y = 2001.0, z = 30.0, car = false, why = ""}) T.wait(400)
  times, v = told()
  T.ok("the save is of another place than the last note: only the place counts", #guns == 1 and times == 1 and v.x == 3000 and v.with == nil, vh.json.encode(v))
  T.mark()
  T.set("askedAt", -1e9) load() T.emit("start_place", {done = false, known = true, x = 1.0, y = 1.0, z = 1.0, car = false, why = "a mission runs"}) T.wait(400)
  T.ok("the menu had a reason to leave you: no question either", not asks() and told() == 0, T.notices())
  T.set("askedAt", -1e9) load() T.emit("start_place", {done = false, known = false, x = 0.0, y = 0.0, z = 0.0, car = false, why = "no place"}) T.wait(400)
  T.ok("the menu has no place for this save: asked as before", asks(), T.notices()) T.answer("no") T.wait(300)
  start = "game" T.set("askedAt", -1e9) load()
  T.ok("where the game puts you: nothing at all", not asks() and at.x == 5000 and #dims == 0, T.notices())
  start = "ask" T.set("askedAt", -1e9) load()
  T.ok("ask me: it asks", asks(), T.notices()) T.answer("no") T.wait(300)
end)

T.case("the menu says why you are back: load, death or switch", function()
  stage() due()
  local function back(why)                                    -- as load() above, with the word of the menu
    T.mark() T.emit("player_spawned", {why = why}) T.wait(200)
    local from = T.get("waitFrom") if from then T.set("waitFrom", from - 4000) end T.wait(700)
    local on = asks() if on then T.answer("no") T.wait(200) end
    T.set("waitFrom", nil) T.set("askedAt", vh.ticks()) away()
    return on
  end
  away() T.emit("player_died", {}) T.wait(100)
  T.ok("load, though you had died before it: it asks", back("load"), T.notices())
  T.ok("death that the mod did not see itself: the hospital is right", not back("death"), T.notices())
  dark = true T.wait(700) dark = false                        -- a black screen just before: by its own signs this would be a load
  char = 0xB2 at = {x = 3000, y = 0, z = 30} due() away() char = 0xA1 T.set("lastWho", "B2") T.set("darkAt", vh.ticks())
  T.ok("switch, with a black screen before it: it does not ask", not back("switch"), T.notices())
  T.set("lastWho", "B2") T.set("darkAt", -math.huge)
  T.ok("load with the other character, and no black screen seen: it asks", back("load"), T.notices())
  T.set("darkAt", vh.ticks()) T.ok("no word: its own signs count as before", back(nil), T.notices())
end)
T.case("not after dying or a character switch", function()
  stage()
  due()
  char = 0xB2 at = {x = 3000, y = 0, z = 30} due()             -- the other character has a place too
  T.ok("one place for each character", noted().x == 3000 and vh.store.get("spot_A1").x == 1000)
  away()
  T.emit("player_spawned", {}) T.wait(300) T.set("waitFrom", nil)
  T.emit("player_died", {}) T.wait(300) load()
  T.ok("after dying the hospital is right", not asks(), T.notices())
  char = 0xA1 switch = true T.wait(1500) switch = false load()
  T.ok("not after a character switch", not asks(), T.notices())
  char = 0xB2 dark = true T.wait(700) dark = false T.set("darkAt", T.need("darkAt") - 21000)
  switch = true T.wait(1500) switch = false load()
  T.ok("nor when the screen was dark a while ago", not asks(), T.notices())
  char = 0xA1 dark = true T.wait(700) dark = false load()
  T.ok("a load with the other character asks for their place", asks() and T.need("offer").x == 1000, T.notices())
  char = 0xB2 switch = true T.wait(1500) switch = false load()
  T.ok("switched before you answered: the question is gone", T.need("offer") == nil and T.panel() == nil)
end)

local function quiet()                                         -- nothing kept of an earlier case
  for _, k in ipairs(vh.store.keys()) do if k:sub(1, 6) == "trail_" or k:sub(1, 4) == "own_" then vh.store.delete(k) end end
  T.set("trailDirty", true) T.set("soFar", nil) T.set("running", nil) T.set("with", {}) T.set("homeAt", nil)
  T.fakeVh("street", function(p) return nil, nil, "Quarter " .. math.floor(p.x / 1000), nil end)
end
T.case("the last ten places", function()
  stage() quiet()
  for i = 1, 12 do at = {x = i * 1000, y = 0, z = 30} due() end
  at.x = 12100 due()
  local t = vh.store.get("trail_A1")
  T.ok("ten, the newest first, no two close together", #t == 10 and t[1].x == 12000 and t[10].x == 3000, #t .. ", first " .. t[1].x)
  T.wait(1200)
  T.ok("a row for each, with part of town and time", T.row("1. Quarter 12 - 21:35") ~= nil and T.row("10. Quarter 3 - 21:35") ~= nil and T.row("11.") == nil)
  dims = {} T.mark() T.press("3. Quarter 10 - 21:35") took()
  T.ok("there you are; clock and sky stay", at.x == 10000 and T.called(CLOCK) == 0 and T.called(SKY) == 0 and T.told("you are there"), T.notices())
  T.ok("the other mods hear it", T.sent("came_back") == 1)
  T.shot("last-ten")
end)
T.case("home, and a place of your own", function()
  stage() quiet()
  T.mark() T.press("Go to my own place") T.ok("none yet, and it says so", T.told("no place of your own yet") and at.x == 1000)
  T.press("Remember this as my own place") T.ok("noted", T.says("My own place") == "Quarter 1", T.says("My own place"))
  away() dims = {} T.press("Go to my own place") took() T.ok("back at your own place", at.x == 1000 and at.y == 2000, at.x)
  T.mark() T.press("Go home") T.wait(700)
  T.ok("no home known: said, you stay", T.told("no home is known") and at.x == 1000 and T.sent("places_ask") == 1, T.notices())
  dims = {} T.press("Go home") T.wait(100)
  T.emit("places", {from = "Clinics", list = {{name = "Clinic", x = 1, y = 1, z = 1}}})
  T.emit("places", {from = "Homes", list = {{name = "For sale: Villa", x = 2, y = 2, z = 2}, {name = "Beach flat", x = 7000, y = 70, z = 7}}})
  took()
  T.ok("home, not a clinic and not a house for sale", at.x == 7000 and at.y == 70, at.x)
  wanted = 1 T.mark() T.press("Go to my own place") T.wait(300) T.ok("not with the police after you", at.x == 7000 and T.told("not while the police"), T.notices()) wanted = 0
  T.fakeVh("mission", function() return true end) T.mark() T.press("Go to my own place") T.wait(300)
  T.ok("not during a mission", at.x == 7000 and T.told("not during a mission"), T.notices())
end)
T.case("two mods speak of a friend: the one who has nobody does not send the other one's away", function()
  stage() quiet() T.set("with", {})
  T.emit("with", {from = "night-out", kind = "friend", n = 1, names = {"Zoe"}}) T.emit("with", {from = "friends", kind = "friend", n = 0, names = {}}) T.wait(50) due()
  T.ok("Zoe of the night out is noted", noted().with == "Zoe", tostring(noted().with))
end)
T.case("what happened so far: every value written, loaded and compared", function()
  stage() quiet() T.purse(1200, 5400)
  T.fake("HUD::IS_WAYPOINT_ACTIVE", true) T.fake("MAP::_GET_WAYPOINT_COORDS", function() return {x = 1500, y = 2500, z = 5} end)
  T.emit("with", {from = "pet", kind = "pet", n = 1, names = {"Buddy"}}) T.emit("with", {from = "partner", kind = "partner", n = 1, names = {"Mia"}})
  T.emit("event_running", {id = "city-jobs"}) T.wait(50) due()
  local s = noted()
  T.ok("written: part of town, money, company, what runs, waypoint", s.area == "Quarter 1" and s.cash == 1200 and s.bank == 5400 and s.with == "Mia, Buddy" and s.running == "city-jobs" and s.way.x == 1500, vh.json.encode(s))
  T.fake("HUD::IS_WAYPOINT_ACTIVE", false)
  away() T.purse(900, 5400) load()
  T.emit("day_line", {from = "Courier", text = "Three parcels"}) T.emit("day_line", {from = "Planner", text = "Rent, today at 18:00"}) T.wait(1700)
  T.ok("the panel has each value", T.says("Place") == "Quarter 1" and T.says("Money") == "$900 and $5400" and T.says("With you") == "Mia, Buddy" and T.says("Still open") == "City jobs" and T.says("Next date") == "Rent, today at 18:00", T.says("Money") .. ", " .. T.says("Next date"))
  T.ok("the card too, and that the save is older", T.told("What happened so far") and T.told("$300 less") and T.told("City jobs") and T.told("Buddy") and not T.told("Three parcels"), T.notices())
  T.shot("so-far")
  dims = {} T.mark() T.answer("yes") took()
  local times, v = T.sent("guide_to")
  T.ok("the waypoint comes along", times == 1 and v.x == 1500 and v.y == 2500, times)
  T.ok("what was running is told", select(2, T.sent("came_back")).running == "city-jobs")
  do local w = select(2, T.sent("came_back")).with T.ok("and who was with you, for their mods: the partner and the dog", type(w) == "table" and #w == 2 and w[1] == "partner" and w[2] == "pet" and s.who[1] == "partner", vh.json.encode(w or {})) end
  at = {x = 1500, y = 2500, z = 5} T.wait(700) T.ok("there: the mark is gone", T.sent("guide_off") >= 1)
  T.toggle("What happened so far, after a load", false) away() load() T.wait(1700)
  T.ok("switched off: no card", not T.told("Wallet"), T.notices())
  T.toggle("Who was with me", false) T.mark() T.answer("yes") took()
  T.ok("company switched off: the others are not asked to come", T.sent("came_back") == 1 and select(2, T.sent("came_back")).with == nil, T.effects())
end)

T.case("the game does not say who you are", function()       -- the last one made up: until 2026-12-26 the mod went off here
  stage() due()
  T.fakeVh("model_key", function() return nil end) at.x = 1050 T.set("nextSave", 0) T.set("trailDirty", true) T.wait(1600)
  T.ok("nothing is noted, the rows stand, nothing breaks", vh.store.get("spot_0") == nil and T.says("Remembered") == "no place yet" and T.says("Distance") == "-", T.says("Remembered"))
  T.press("Remember this as my own place") T.ok("and no place of nobody's own", vh.store.get("own_0") == nil)
  T.fakeVh("model_key", function() return char end) at.x = 1100 T.set("nextSave", 0) T.wait(700) T.ok("the mod goes on", noted().x == 1100, noted().x)
end)

T.case("in the game: back to where you stand", function()
  local ped = me()
  local p, h = vh.native(COORDS, ped, true), vh.native(HEADING, ped)
  if vh.native(CAR, ped, false) then return T.skip("you are taken there", "you sit in a car") end
  local want = h > math.pi and h - 1 or h + 1                  -- a good step round, to see that it turns you
  for _, name in ipairs({CLOCK, SKY, GUN}) do T.fake(name, nil) end
  T.later(function() vh.native(HOLD, ped, false) vh.native(TURN, ped, h) end)
  local name = "spot_" .. string.format("%X", vh.model_key(ped))
  vh.store.set(name, {x = p.x, y = p.y, z = p.z, h = want, at = os.time(), hour = 12, minute = 0})
  T.later(function() vh.store.delete(name) end)
  T.mark() T.press(BACK)
  T.till(15000, function() return T.told("where you were") end)
  local q, now = vh.native(COORDS, ped, true), vh.native(HEADING, ped)
  T.ok("you are taken there", T.told("where you were") and math.sqrt((p.x - q.x) ^ 2 + (p.y - q.y) ^ 2) < 2 and math.abs(p.z - q.z) < 3, string.format("%.1f m off", math.sqrt((p.x - q.x) ^ 2 + (p.y - q.y) ^ 2)))
  T.game("and face as noted", math.abs(now - want) < .3, string.format("%.2f, wanted %.2f", now, want))
end)

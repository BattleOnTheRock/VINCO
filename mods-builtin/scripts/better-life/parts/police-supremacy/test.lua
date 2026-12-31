-- Test of Police Supremacy (docs/mod-tests.md): what an officer sees, what it costs, and what makes them stop.
-- The street of a case: officers, people and your car exist only here. The mod gets them from vh.nearby_people, what it asks
-- about them is answered here, what it tells them is written down and never reaches the game. As in the game every answer is
-- a new object. Your own stars, speed, weapon and place are this street's as well.
local ME = vh.native("PLAYER::PLAYER_PED_ID")
local W                                                      -- the street of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return a.who.name end}
local function as(who) return who and setmetatable({who = who}, BODY) or nil end
local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local ASK = {
  DOES_ENTITY_EXIST = function(e) return not e.gone end,
  IS_ENTITY_DEAD = function(e) return e.dead or false end,
  GET_ENTITY_COORDS = function(e) local at = e.at or W.at return {x = at.x, y = at.y, z = at.z} end,
  GET_ENTITY_HEADING = function(e) return e.heading or 0.0 end,   -- radians, 0 north, growing to the left
  GET_ENTITY_SPEED = function(e) return e == W.car and W.speed or 0.0 end,
  HAS_ENTITY_CLEAR_LOS_TO_ENTITY = function(e) return not e.blind end,
  HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = function(e, by) if e == ME then return by.hits == true end return e.hurt == true and by == ME or e.hitBy ~= nil and e.hitBy == by end,
  IS_ENTITY_A_MISSION_ENTITY = function(e) return e.mission or false end,
  GET_VEHICLE_PED_IS_USING = function(e) return as(e.car) end,
  GET_PED_IN_VEHICLE_SEAT = function(e) if e == W.car then return ME end return as(e.driver) end,
  IS_VEHICLE_STOLEN = function(e) return e.stolen or false end,
  IS_PED_SHOOTING = function(e) return e.shoots or false end,
  IS_PED_JACKING = function(e) return e.jacks or false end,
  IS_PED_IN_MELEE_COMBAT = function(e) return e.melee or false end,
  IS_PED_IN_COMBAT = function(e, t) return e.fights ~= nil and (e.fights == t or e.fights == "me" and t == ME) end,
  IS_PED_HUMAN = function(e) return not e.animal end,
  GET_ENTITY_HEALTH = function(e) return e.health or 200 end,
  GET_PED_SOURCE_OF_DEATH = function(e) if e.killer == nil then return ME end return as(e.killer) end,
  IS_ENTITY_A_PED = function(e) return e.model ~= "a car" end,
  IS_PED_FLEEING = function(e) return e.runs or false end,
  IS_PED_RAGDOLL = function(e) return e.down or false end,
  IS_PLAYER_FREE_AIMING_AT_ENTITY = function(_, e) return W.aims == e end,
  -- what Measure reads
  GET_WANTED_SCORE = function(e) return e.score or 0 end,
  _0xC6083B9EAAA46238 = function(e) return e.incident or -1 end,
  _0x336FF3B161B9577A = function() return 0 end,
  _0x6CD3654A4EA32D06 = function() return 0 end,
  _0xD12B57E626BBC4B2 = function() return 0 end,
  _GET_TIME_SINCE_LAST_SEEN_BY_LAW = function() return 0.0 end,
  GET_CURRENT_TARGET_FOR_PED = function(e) return as(e.target) end,
  IS_PED_CUFFED = function(e) return e.cuffed or false end,
  IS_ENTITY_ON_SCREEN = function(e) return not e.unseen end,
  IS_PED_USING_SCENARIO_HASH = function() return true end, IS_PED_USING_ANY_SCENARIO = function() return false end,
  GET_PED_RELATIONSHIP_GROUP_HASH = function() return 0x11223344 end,
  _GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY = function() return nil end, GET_VEHICLE_PLATE_TYPE = function() return 0 end,
}
local function native(name, ...)
  local a, some = table.pack(...), nil
  for i = 1, a.n do if type(a[i]) == "table" and a[i].who then a[i] = a[i].who some = some or a[i] end end
  if not some then return vh.native(name, ...) end
  local short = name:match("::(.*)")
  if ASK[short] then return ASK[short](table.unpack(a, 1, a.n)) end
  if short:find("^_?GET_") or short:find("^IS_") or short:find("^HAS_") or short:find("^DOES_") then T.fail("a question this test does not know", name) return nil end
  W.did[#W.did + 1] = {what = short, who = some.name, args = a}
  if not W.mute[name] then W.mute[name] = true T.fake(name, nil) end
  local b = table.move(a, 1, a.n, 1, {})                     -- the host still checks the number and kind of the arguments
  for i = 1, a.n do if type(b[i]) == "table" and b[i].name then b[i] = nil end end
  return vh.native(name, table.unpack(b, 1, a.n))
end
local function did(what, who)                                -- times, the last arguments
  local n, last = 0, nil
  for _, d in ipairs(W.did) do if d.what == what and (not who or d.who == who) then n, last = n + 1, d.args end end
  return n, last
end
local function all() local o = {} for _, d in ipairs(W.did) do o[#o + 1] = d.who .. " " .. d.what end return #o > 0 and table.concat(o, ", ") or "nothing" end
local function person(name, metres, more)                    -- metres to the east of you
  local e = {name = name, model = "a_m_y_someone", at = {x = W.at.x + metres, y = W.at.y, z = W.at.z}}
  for k, v in pairs(more or {}) do e[k] = v end
  W.people[#W.people + 1] = e
  return e
end
local function officer(metres, more)
  local e = person("officer", metres, more)
  e.model = "s_m_x_vc_policeambient_00"
  return e
end
local function logged(text) for _, l in ipairs(W.logs) do if l:find(text, 1, true) then return true end end return false end

local STATE = {stop = false, case = false, held = false, seenBy = false, worn = false, checkedCar = false, phoneSince = false, calmUntil = 0, beltAt = -99999, lastSpeed = 0, roadLimitAt = -99999,
               offenceAt = -99999, stillFor = 0, lastShot = -99999, ownStar = -99999, levelWas = 0, bloodCalm = 0, bloodyAt = -99999, bloody = 0, closeFor = 0, economyAt = -99999, nextWorn = 0, others = false, answered = false, suspectTill = 0, licenceAt = -99999, billedAt = -99999}
local function keepBook()                                    -- your real record and the officers who know you come back after the case
  local book, faces = T.need("book"), T.need("faces", "=beat")
  local list, rest, known = {}, {}, {}
  for i, e in ipairs(book.list) do list[i] = e end
  for k, v in pairs(book.book) do if k ~= "list" then rest[k] = v end end
  for k, f in pairs(faces) do known[k] = {name = f.name, met = f.met, bad = f.bad} end
  T.later(function()
    book.clear()
    for i, e in ipairs(list) do book.list[i] = e end
    for k in pairs(book.book) do if k ~= "list" then book.book[k] = rest[k] end end
    for k, v in pairs(rest) do book.book[k] = v end
    book.save()
    for k in pairs(faces) do faces[k] = nil end
    for k, f in pairs(known) do faces[k] = f end
  end)
end
local function forget()                                      -- the mod knows nothing of what was before
  T.need("book").clear()
  local faces = T.need("faces", "=beat") for k in pairs(faces) do faces[k] = nil end
  T.need("arrest").stop() T.set("offer", nil) T.set("scene", nil)
  for k, v in pairs(STATE) do T.set(k, v or nil) end
  T.set("people", {}) T.set("cops", {}) T.set("done", {}) T.set("again", {}) T.set("calmed", {}) T.set("uniformOn", false) T.set("blown", false)
  T.set("fresh", {}) T.set("chaseFrom", nil) T.set("deed", nil) T.set("charged", nil) T.set("watched", {}) T.set("firedAt", -99999) T.set("nextDeeds", 0) T.set("killed", 0) T.set("faceDay", {}) T.set("faceFor", 0) T.set("courtAt", vh.ticks() + 1e8)
  T.need("defence").reset() T.need("aft").call.drop()
end

local function street(more)
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", ME, true)
  W = {people = {}, cars = {}, did = {}, mute = {}, logs = {}, marks = {}, at = at, speed = 0.0, walk = 0.0, stars = 0, drunk = 0.0, phone = -1, dice = 1, mission = false}
  for k, v in pairs(more or {}) do W[k] = v end
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = W.at.x, y = W.at.y, z = W.at.z} end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return W.walk end)
  T.fake("PAD::GET_CONTROL_NORMAL", function() return W.key or 0.0 end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function() return W.dead or false end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return as(W.car) end)
  T.fake("PED::IS_PED_SHOOTING", function() return W.shoots or false end)
  T.fake("TASK::TASK_LEAVE_ANY_VEHICLE", function() if not W.sits then W.car = nil end end) T.fake("PED::_WARP_PED_OUT_OF_VEHICLE", function() W.car, W.pulled = nil, true end)
  T.fake("PED::_GET_PED_DRUNKNESS", function() return W.drunk end)
  T.fake("_UNNAMED::_0xA0567FFC02A30D36", function() return W.phone end)
  T.fake("PED::IS_PED_JACKING", function() return W.robs or false end)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return W.health or 200 end)
  T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", false)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return W.stars end)
  T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() W.stars = 0 end)
  W.most = W.most or 5
  T.fake("PLAYER::GET_MAX_WANTED_LEVEL", function() return W.most end)
  T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(n) W.most = n end)
  T.fake("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", function(_, n) W.stars = math.min(W.most, math.max(W.stars, W.eager and 3 or n)) end)
  T.fakeVh("native", native)
  T.fakeVh("nearby_people", function(radius, most)
    local out = {}
    for _, e in ipairs(W.people) do if not e.gone and not e.dead and far(e.at, W.at) <= radius then out[#out + 1] = e end end
    table.sort(out, function(a, b) return far(a.at, W.at) < far(b.at, W.at) end)
    for i, e in ipairs(out) do out[i] = i <= most and as(e) or nil end
    return out
  end)
  T.fakeVh("nearby_vehicles", function() local out = {} for i, e in ipairs(W.cars) do out[i] = as(e) end return out end)
  T.fakeVh("model_key", function(e) return type(e) == "table" and e.who.model or 1 end)
  T.fakeVh("model_name", function(key) return tostring(key), "ped" end)
  T.fakeVh("weapon", function() return W.gun or vh.joaat("weapon_unarmed") end)
  T.fake("WEAPON::GET_BEST_PED_WEAPON", function() return W.gun or vh.joaat("weapon_unarmed") end)      -- not what you really carry
  T.fakeVh("outfit", function() return {pieces = 3, known = 3, warm = .5, jacket = false, mask = false, uniform = W.uniform} end)
  T.fakeVh("wears", function() return W.clothes or {1, 2, 3, 4} end)
  T.fakeVh("mission", function() return W.mission end)
  T.fakeVh("say", function(e, what) W.said = e.who.name .. " " .. what return true end)
  T.fakeVh("log", function(text) W.logs[#W.logs + 1] = tostring(text) vh.log(text) end)
  T.fakeVh("prompt", function(o) W.prompt = o return 9001 end)      -- a pretended person has no place on the screen
  T.fakeVh("note_close", function(id) if id == 9001 then W.prompt = nil else vh.note_close(id) end end)
  T.fakeVh("talk", function(o) local c = {} for k, v in pairs(o) do c[k] = v end c.ped = nil return vh.talk(c) end)
  T.fakeVh("marker_add_for", function(e) W.marks[#W.marks + 1] = e.who return #W.marks end)
  T.fakeVh("marker_colour", function(id, colour) W.colour = colour return W.marks[id] ~= nil end)
  T.fakeVh("marker_remove", function(id) W.marks[id] = false return true end)
  local env = T.need("_ENV")                                 -- no luck: every throw of the dice shows W.dice
  local real = math                                          -- given back as it was: other parts may share it
  env.math = setmetatable({random = function(low, high) return high and low or W.dice end}, {__index = math})
  T.later(function() env.math = real end)
  T.keep(T.need("count"))
  keepBook()
  T.later(forget)
  forget()
  T.slide("Routine checks", 0) T.slide("Just a warning", 0) T.slide("Search of the car", 0)
  T.toggle("Police need time to arrive", false) T.toggle("Stolen cars are reported later", false)      -- call_test.lua has the cases for these two
  T.toggle("A detective asks about open matters", false) T.toggle("Officers ask what you saw", false) T.toggle("The police remember you", false)      -- they have cases of their own (questions_test.lua, known_test.lua)
  T.purse(5000)
  T.mark()
  local st = env.vh.store                         -- the store of the mod, not of this file
  local own = st.get("count_you", nil)
  T.later(function() if own == nil then st.delete("count_you") else st.set("count_you", own) end end)
  st.set("count_you", {})
  T.need("mine").of = nil T.need("aft").turn()     -- the one of this street has a book and numbers of their own, from nothing: at once, not a second later in the middle of a case
end
local function marked() for _, m in ipairs(W.marks) do if m then return m.name end end return nil end
local function pass() T.set("nextTick", 0) T.set("nextLook", 0) T.wait(1) end      -- the mod looks once, in the next picture
local function tick(times) for _ = 1, times or 1 do pass() end T.wait(40) end      -- and what it sent is told
local function drive(speed, more)                            -- you are at the wheel
  W.car = W.car or {name = "your car", model = "a car"}
  for k, v in pairs(more or {}) do W.car[k] = v end
  W.speed = speed + 0.0
end
local function stopped() return T.get("stop") ~= nil end
local function through()                                     -- you stop and sit still until the officer is done
  W.speed = 0.0
  for _ = 1, 40 do
    local s = T.get("stop")
    if not s then T.wait(40) return true end
    if s.state == "signal" then s.still = 6 else s.till = 0 end
    pass()
  end
  return false
end
local function paid() return 5000 - T.purse() end
-- A case of rules: its officers and people exist only here, so the game has nothing to add, and all of them together last five minutes there.
-- In the game the time goes to what only the game can answer: pictures, windows, what is kept, one stop from beginning to end, "for real".
local function rule(name, fn) T.case(name, function() if T.rehearsal then fn() else T.skip(name, "checked without the game") end end) end

-- ---------------------------------------------------------------------------------------------------- traffic
T.case("a traffic stop from the first sign to the fine", function()
  street()
  local cop = officer(40)
  drive(36)
  tick(2)
  T.ok("120 kph are the limit, 130 are seen", T.told("speeding. Pull over") and T.says("Traffic stop") == "pull over and stop", T.notices())
  tick()
  T.ok("the officer comes after you", did("TASK_GO_TO_ENTITY", "officer") > 0, all())
  W.speed = 0.0
  local from = vh.ticks()
  T.till(6000, function() return T.says("Traffic stop") == "an officer is coming" end)
  T.ok("you stand still for three seconds: he comes to the car", T.told("stay in the car") and vh.ticks() - from > 2000, T.says("Traffic stop") .. " after " .. vh.ticks() - from .. " ms")
  cop.at = {x = W.at.x + 3, y = W.at.y, z = W.at.z}
  T.till(3000, function() return T.says("Traffic stop") == "your papers are checked" end)
  T.ok("he asks for the papers", T.told("licence, registration and insurance"), T.says("Traffic stop"))
  T.ok("nothing is paid yet", paid() == 0, "$" .. paid())
  T.till(8000, function() return not stopped() end)
  local _, points = T.sent("points")
  T.ok("$150 and three points", paid() == 150 and points and points.points == 3 and T.told("speeding, $150"), T.notices())
  T.ok("he goes back to work", did("TASK_WANDER_STANDARD", "officer") == 1 and W.stars == 0, all())
  T.mark() drive(36) tick(3)
  T.ok("not stopped again at once", not stopped() and T.says("Your stops") == "1, drove on 0 times", T.says("Your stops"))
end)

rule("an officer in a car stops behind yours", function()
  street()
  local cop = officer(40)
  cop.car = {name = "police car", model = "police", driver = cop}
  for _, o in ipairs({{"north", 0.0, 0, -9}, {"west", math.pi / 2, 9, 0}, {"south", math.pi, 0, 9}, {"east", math.pi * 1.5, -9, 0}}) do
    forget() W.did = {} drive(36, {heading = o[2]}) tick(3)
    local n, args = did("TASK_VEHICLE_DRIVE_TO_COORD", "officer")
    local x, y = n > 0 and args[3].x - W.at.x or 0, n > 0 and args[3].y - W.at.y or 0
    T.ok("you head " .. o[1] .. ": nine metres behind you", n > 0 and math.abs(x - o[3]) < .1 and math.abs(y - o[4]) < .1, string.format("%.1f m east, %.1f m north of you", x, y))
  end
  W.did = {} through()
  T.ok("he gets out to you and back in at the end", did("TASK_LEAVE_ANY_VEHICLE", "officer") > 0 and did("TASK_ENTER_VEHICLE", "officer") == 1, all())
end)

rule("every offence and its price", function()
  street()
  officer(40)
  local function offence(what) return function() drive(10) T.emit("traffic_offence", {what = what}) T.wait(60) end end
  for _, o in ipairs({
    {"speeding", function() drive(36) end, 150, 3}, {"speeding by far", function() drive(50) end, 400, 4},
    {"reckless driving", function() drive(20) tick() drive(6) end, 250, 4},
    {"the phone at the wheel", function() drive(10) W.phone = 0 tick() T.set("phoneSince", vh.ticks() - 2000) end, 200, 1},
    {"driving drunk", function() drive(10) W.drunk = .5 end, 600, 6}, {"driving against the traffic", offence("wrongway"), 200, 2}, {"running a red light", offence("redlight"), 250, 3},
    {"driving on the pavement", offence("pavement"), 150, 2}, {"hitting a person", offence("hitped"), 500, 6}, {"hitting another vehicle", offence("hitcar"), 250, 3}}) do
    forget() T.purse(5000) W.did = {} T.mark()
    o[2]() tick()
    local seen = T.told("we saw that: " .. o[1] .. ". Pull over")
    local over = through()
    local _, points = T.sent("points")
    T.ok(o[1] .. ": $" .. o[3] .. " and " .. o[4] .. " points", seen and over and paid() == o[3] and points and points.points == o[4], "$" .. paid() .. ", points " .. tostring(points and points.points) .. ", " .. T.notices())
    if o[1] == "driving drunk" then T.ok("drunk: the car stays", did("SET_VEHICLE_ENGINE_ON", "your car") == 1 and T.told("sober up"), T.notices()) end
    W.phone, W.drunk = -1, 0.0
  end
end)

rule("only what an officer sees", function()
  street()
  local cop = officer(40)
  for _, o in ipairs({{"behind a wall", {blind = true}, false}, {"too far away", {far = 95}, false}, {"dead", {dead = true}, false}, {"in view", {}, true}}) do
    forget() T.mark()
    cop.blind, cop.dead, cop.at.x = o[2].blind, o[2].dead, W.at.x + (o[2].far or 40)
    drive(50) tick(2)
    T.ok("an officer " .. o[1], stopped() == o[3], T.notices())
  end
  forget() T.mark() cop.gone = true drive(50) tick(2)
  T.ok("no officer: no stop, no star", not stopped() and W.stars == 0, T.notices())
  forget() cop.gone = nil
  T.toggle("Traffic stops", false) tick(2)
  T.ok("Traffic stops off: nobody cares", not stopped(), T.says("Traffic stop"))
end)

rule("where speeding begins", function()
  street()
  officer(40)
  for i, limit in ipairs({97, 120, 145}) do
    T.choose("Speeding from", i)
    forget() drive((limit - 2) / 3.6) tick(2)
    local below = stopped()
    forget() drive((limit + 2) / 3.6) tick(2)
    T.ok(limit .. " kph", not below and stopped(), "2 kph less: " .. tostring(below) .. ", 2 kph more: " .. tostring(stopped()))
  end
  T.choose("Speeding from", "Never")
  forget() drive(80) tick(2)
  T.ok("Never: not even 288 kph", not stopped(), T.says("Traffic stop"))
  forget() T.emit("road_limit", {limit = 14.0}) T.wait(60) drive(15) tick()
  T.ok("with Traffic rules the limit of the road counts", stopped(), "15 m/s where 14 are allowed")
end)

rule("switches of the traffic rows", function()
  street()
  officer(40)
  T.toggle("No phone at the wheel", false) drive(10) W.phone = 0 tick() T.set("phoneSince", vh.ticks() - 3000) tick()
  T.ok("phone off: nobody minds", not stopped(), T.says("Traffic stop"))
  W.phone = -1
  T.toggle("No alcohol at the wheel", false) W.drunk = .6 tick(2)
  T.ok("alcohol off: no stop for it", not stopped(), T.says("Traffic stop"))
  T.toggle("No alcohol at the wheel", true) W.drunk = .3 tick(2)
  T.ok("a little drunk: nobody sees it", not stopped(), "drunkness .3, seen from .4")
  drive(36) tick() through()
  T.ok("but the breath test of a stop finds it: $600 more", paid() == 750 and T.told("driving drunk"), T.notices())
end)

rule("warning, fines and what else an officer finds", function()
  street()
  officer(40)
  T.slide("Just a warning", 100) drive(36) tick(2) through()
  T.ok("a warning costs nothing", paid() == 0 and T.told("a warning this time") and T.sent("points") == 0, T.notices())
  forget() T.mark() T.emit("belt", {on = false}) T.wait(60) drive(36) tick(2) through()
  T.ok("two things at once are no warning any more: no seatbelt $100", paid() == 250 and T.told("speeding, no seatbelt, $250"), T.notices())
  T.slide("Just a warning", 0)
  for _, f in ipairs({{0, 0}, {50, 75}, {300, 450}}) do
    T.slide("Fines", f[1]) forget() T.purse(5000) T.mark() drive(36) tick(2) through()
    T.ok("fines at " .. f[1] .. " %", paid() == f[2], "$" .. paid() .. " for speeding")
  end
  T.slide("Fines", 100) forget() T.purse(40) T.mark() drive(36) tick(2) through()
  T.ok("with $40 on you only those go", T.purse() == 0 and W.stars == 0, "$" .. T.purse() .. " left")
  forget() T.purse(5000) T.mark() W.did = {} drive(36, {stolen = true}) tick(2) through()
  T.ok("a stolen car: $750 more and it stays here", paid() == 900 and T.told("The car stays here") and did("SET_VEHICLE_ENGINE_ON", "your car") == 1, T.notices())
  T.wait(1200) T.ok("while you sit in it the engine stays off", did("SET_VEHICLE_ENGINE_ON", "your car") == 1)
  W.car = nil T.wait(1200)
  local times, how = did("SET_VEHICLE_ENGINE_ON", "your car")
  T.ok("once you are out it starts again for whoever gets in", times == 2 and how and how[#how] == false, times .. " times")
end)

rule("routine checks and the search", function()
  street({dice = 50})
  officer(20)
  drive(10) tick(3)
  T.ok("0 %: nobody wants to see your papers", not stopped(), T.says("Traffic stop"))
  forget() T.slide("Routine checks", 50) tick()
  T.ok("50 %: a routine check", stopped() and T.told("a routine check"), T.notices())
  through()
  T.ok("everything in order: nothing to pay", paid() == 0 and T.told("everything is in order"), T.notices())
  T.set("calmUntil", 0) T.mark() drive(10) tick(3)
  T.ok("each car once", not stopped(), T.notices())
  T.slide("Routine checks", 0) T.set("checkedCar", nil) W.car.stolen = true tick(2)
  T.ok("a stolen car catches the eye without a check", stopped() and T.told("reported stolen"), T.notices())
  W.car.stolen = nil forget() T.mark() T.slide("Search of the car", 50) drive(36) tick(2)
  W.speed = 0.0 T.get("stop").still = 6 tick() T.get("stop").till = 0 tick() T.get("stop").till = 0 tick()
  T.ok("50 %: he looks into the car", T.says("Traffic stop") == "the car is searched" and T.told("a look at the car"), T.says("Traffic stop"))
  through()
  T.ok("nothing found: only the $150", paid() == 150, "$" .. paid())
end)

rule("with Economy: papers, bills and points", function()
  street()
  officer(40)
  local function papers() T.emit("economy", {owe = 0, papers = {licence = false, registered = true, insured = false}}) T.wait(60) end
  papers() drive(36) tick(2)
  W.speed = 0.0 T.get("stop").still = 6 tick() T.get("stop").till = 0 tick() T.get("stop").till = 0 tick()
  T.ok("no licence: always a search", T.says("Traffic stop") == "the car is searched", T.says("Traffic stop"))
  papers() through()
  local bills, bill = T.sent("bill")
  T.ok("one bill: speeding 150, licence 300, insurance 150", bills == 1 and bill.amount == 600 and bill.from == "Police" and bill.kind == "fine", bill and "$" .. bill.amount .. " for " .. bill.what or "no bill")
  T.ok("the wallet is left alone", paid() == 0, "$" .. paid())
end)

rule("the papers of the car he stopped", function()
  local function papers(p) T.emit("economy", {owe = 0, papers = p}) T.wait(60) end
  local function bill() through() local n, b = T.sent("bill") return n > 0 and b.amount or 0, n > 0 and b.what or "no bill" end
  street() officer(40)
  papers({licence = true, allowed = true, kind = "car", registered = true, insured = true}) drive(36) tick(2)
  W.speed = 0.0 tick(2) W.car = nil                          -- "step out if you like"
  papers({licence = true, allowed = true, kind = "car", registered = false, insured = false})
  local sum, what = bill() T.ok("you step out: only the speeding, $150", sum == 150, "$" .. sum .. " for " .. what)
  street() officer(40)
  papers({licence = false, allowed = true, kind = "boat", registered = false, insured = false}) drive(36) tick(2)
  sum, what = bill() T.ok("in a boat with a boating licence: only the speeding", sum == 150, "$" .. sum .. " for " .. what)
  street() officer(40)
  papers({licence = true, allowed = false, kind = "boat", registered = true, insured = true}) drive(36) tick(2)
  sum, what = bill() T.ok("a driving licence is none for a boat: $300 more", sum == 450, "$" .. sum .. " for " .. what)
end)

rule("the search finds a gun", function()
  street({dice = 50})
  officer(40)
  local gun
  T.fake("WEAPON::GET_BEST_PED_WEAPON", function() return gun end)
  local function search(permit, weapon, percent)
    gun = vh.joaat(weapon) T.purse(5000) forget() T.slide("Search of the car", percent)
    local function papers() T.emit("economy", {owe = 0, papers = {licence = true, registered = true, insured = true, gun = permit}}) T.wait(60) end
    papers() T.mark() drive(36) tick(2) papers() through()
    local _, bill = T.sent("bill")
    return bill and bill.amount or 0, bill and "$" .. bill.amount .. " for " .. bill.what or "no bill, " .. T.notices()
  end
  local sum, text = search(false, "weapon_pistol", 50)
  T.ok("no permit: $250 beside the $150 for the speed", sum == 400 and text:find("a gun without a permit", 1, true) ~= nil, text)
  sum, text = search(false, "weapon_unarmed", 50) T.ok("no gun on you: only the speed", sum == 150, text)
  sum, text = search(true, "weapon_pistol", 50) T.ok("with a permit: only the speed", sum == 150, text)
  sum, text = search(false, "weapon_pistol", 0) T.ok("no search, nothing found", sum == 150, text)
end)

rule("Gun permits runs: it looks at the gun, nothing is booked here", function()
  street({dice = 50}) officer(40)
  T.fake("WEAPON::GET_BEST_PED_WEAPON", function() return vh.joaat("weapon_pistol") end)
  local function search(now, percent, held, more)
    T.purse(5000) forget() T.slide("Search of the car", percent) W.gun = held
    local function say() T.emit("economy", {owe = 0, papers = {licence = true, registered = true, insured = true, gun = false}}) local v = {mode = "consequences", classes = {own = "valid"}, now = now} for k, x in pairs(more or {}) do v[k] = x end T.emit("gun_law", v) T.wait(60) end
    say() T.mark() drive(36) tick(2) say() through()
    local n, v = T.sent("gun_found") local _, b = T.sent("bill")
    return n, v, b and b.amount or 0
  end
  local NONE = {what = "none", ok = false} local FINE = {what = "ok", ok = true}
  local n, v, sum = search({crew = 0, carried = NONE}, 50)
  T.ok("searched: it is told once, and only the speed is paid here", n == 1 and v.from == "police-supremacy" and v.searched == true and v.closely == false and v.key == nil and sum == 150, n .. ", $" .. sum)
  T.ok("and no offence for the gun", (function() local _, o = T.sent("offence") return o == nil or o.key ~= "gun" and not tostring(o.what):find("gun", 1, true) end)(), tostring((select(2, T.sent("offence")) or {}).what))
  n, v, sum = search({crew = 0, carried = NONE}, 0) T.ok("no search and nothing in the hand: nobody hears of it", n == 0 and sum == 150, n .. ", $" .. sum)
  n, v = search({crew = 0, hand = NONE}, 0, 5) T.ok("in the hand it is seen without a search", n == 1 and v.searched == false and v.key == 5, n)
  local matter, T_ = T.need("gunMatter"), T
  local function what(now, searched, closely, more) T_.emit("gun_law", {mode = "strict", classes = {}, now = now, permit = more}) T_.wait(60) return matter(searched, closely) end
  T.ok("in order", what({carried = FINE}, true, true) == false) T.ok("none", what({carried = NONE}, true) == true) T.ok("in the bag, not searched", what({carried = NONE}, false) == false)
  T.ok("from a crime", what({carried = {ok = true, hot = true}}, true) == true) T.ok("a forged permit, looked at closely", what({carried = FINE}, true, true, {fake = true}) == true) T.ok("and not closely", what({carried = FINE}, true, false, {fake = true}) == false)
  n, v, sum = search({crew = 0}, 50, nil, {off = true}) T.ok("switched off: the old way, $250 more", n == 0 and sum == 400, n .. ", $" .. sum)
  T.emit("gun_law", {off = true}) W.gun = nil T.wait(60)
end)

rule("driving on, driving away", function()
  street()
  local cop = officer(40)
  drive(36) tick(2) T.get("stop").till = 0 tick()
  T.ok("you do not stop: a star", W.stars == 1 and T.told("you did not stop") and T.says("Your stops") == "1, drove on 1 times", T.says("Your stops"))
  W.stars = 0 forget() T.mark() drive(36) tick(2) cop.at.x = W.at.x + 210 tick()
  T.ok("he loses you: a star as well", W.stars == 1 and T.told("you did not stop"), T.notices())
  W.stars, cop.at.x = 0, W.at.x + 40 forget() T.mark() drive(36) tick(2) W.speed = 0.0 T.get("stop").still = 6 tick() W.speed = 12.0 tick()
  T.ok("away before it is over: a star", W.stars == 1 and T.told("before it was over"), T.notices())
  W.stars = 0 forget() T.mark() drive(36) tick(2) W.stars = 1 tick()
  T.ok("a star of the game while he looks: it stays, and the stop is over", W.stars == 1 and not stopped() and paid() == 0, W.stars .. " star, traffic stop: " .. T.says("Traffic stop"))
  W.stars = 0 forget() drive(36) tick(2) cop.gone = true
  T.ok("the officer is gone: it still comes to an end", through() and paid() == 150, "$" .. paid())
end)

rule("in a mission", function()
  street()
  officer(40)
  drive(36) tick(2) W.mission = true tick()
  T.ok("a mission begins: called off", not stopped() and W.stars == 0 and paid() == 0, T.says("Traffic stop"))
  forget() tick(3)
  T.ok("no stops in a mission", not stopped(), T.says("Traffic stop"))
  T.toggle("Also in missions", true) tick(2)
  T.ok("Also in missions: they do", stopped(), T.says("Traffic stop"))
end)

-- ---------------------------------------------------------------------------------------------------- criminals
rule("a fight near an officer ends in cuffs, without a shot", function()
  street()
  local cop, thug = officer(20), person("thug", 40, {melee = true})
  tick(2)
  T.ok("he steps in", T.told("a fight nearby") and T.says("Criminal") == "a fight" and did("TASK_ARREST_PED", "officer") == 1, all())
  cop.at.x = W.at.x + 32 tick()
  T.ok("close by: hands up", did("TASK_HANDS_UP", "thug") == 1, all())
  cop.at.x = W.at.x + 39 thug.melee = nil tick()
  T.ok("cuffed and counted", did("CUFF_PED", "thug") == 1 and T.says("Criminal") == "a fight, arrested" and T.says("Criminals") == "1 arrested, 0 shot", T.says("Criminals"))
  thug.cuffed = true
  local n, v = T.sent("suspect_ready")
  T.ok("the patrol car is asked for them", n == 1 and v.who == "thug" and v.from == "police-supremacy" and v.mine == false and v.loose == false, T.says("Last arrest"))
  T.emit("suspect_state", {who = "thug", state = "coming"}) T.wait(100)
  T.get("case").release = 0 tick()
  T.ok("the officer stays with them until it is there", T.says("Criminal") == "none" and T.says("Last arrest") == "the patrol car is coming" and did("TASK_WANDER_STANDARD", "officer") == 0, all())
  local other = person("other", 41, {melee = true}) tick(3)
  T.ok("he is busy: no second case for him", T.says("Criminal") == "none", T.says("Criminal")) other.gone = true
  T.wait(1000) T.till(8000, function() return did("TASK_STAND_STILL", "thug") >= 1 and did("TASK_STAND_STILL", "officer") + did("TASK_GO_TO_ENTITY", "officer") >= 1 end) T.ok("both stand and wait", did("TASK_STAND_STILL", "thug") >= 1 and did("TASK_STAND_STILL", "officer") + did("TASK_GO_TO_ENTITY", "officer") >= 1, all())
  T.emit("suspect_state", {who = "thug", state = "here"}) T.emit("suspect_state", {who = "thug", state = "taken"}) T.wait(200)
  T.ok("the officer goes back to work", T.says("Last arrest") == "taken away in a patrol car" and did("TASK_WANDER_STANDARD", "officer") == 1 and did("UNCUFF_PED", "thug") == 0, all())
  T.ok("nobody was shot at", did("TASK_COMBAT_PED") == 0, all())
  thug.melee = true W.did = {} tick(3)
  T.ok("the same person is not taken twice", T.says("Criminal") == "none" and #W.did == 0, all())
end)

rule("an arrest without the patrol car", function()
  local cop, thug
  local function arrested()
    street() cop, thug = officer(40), person("thug", 35, {melee = true})
    tick(2) thug.at.x = W.at.x + 38 tick() tick()
    thug.cuffed, thug.melee = true, nil
    if T.get("case") then T.get("case").release = 0 end tick()
    return T.need("arrest").has(as(thug))
  end
  if not T.ok("arrested", arrested(), all()) then return end
  T.wait(2200)
  T.ok("nobody answers: led away on foot", T.says("Last arrest") == "led away on foot: City services is off" and did("TASK_WANDER_STANDARD", "officer") == 1 and did("TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "thug") == 1, all())
  local _, a = did("TASK_FOLLOW_TO_OFFSET_OF_ENTITY", "thug") T.ok("beside the officer", a and a[2] == cop)
  thug.unseen, thug.at.x, cop.at.x = true, W.at.x + 60, W.at.x + 60 T.wait(900)
  T.ok("out of sight: free again, the officer back at work", did("UNCUFF_PED", "thug") == 1 and not T.need("arrest").has(as(thug)), all())
  arrested() T.emit("suspect_state", {who = "thug", state = "coming"}) T.wait(100) T.need("arrest").stop("a test")
  T.ok("switched off in the middle: both free, the car called off", (T.sent("suspect_drop")) == 1 and did("UNCUFF_PED", "thug") == 1 and did("TASK_WANDER_STANDARD", "officer") == 1, all())
  arrested() W.mission = true T.wait(600)
  T.ok("a mission begins: let go", not T.need("arrest").has(as(thug)) and did("UNCUFF_PED", "thug") == 1, T.says("Last arrest"))
  arrested() thug.dead = true T.wait(600)
  T.ok("they die: over", not T.need("arrest").has(as(thug)) and T.says("Last arrest") == "they died" and did("TASK_WANDER_STANDARD", "officer") == 1, all())
  arrested() T.emit("suspect_state", {who = "thug", state = "coming"}) T.wait(100) thug.at.x = W.at.x + 100 T.wait(600)
  T.ok("they run: the car is called off", T.says("Last arrest") == "they ran" and (T.sent("suspect_drop")) == 1, T.says("Last arrest"))
  arrested() T.emit("suspect_state", {who = "thug", state = "coming"}) T.wait(100) T.emit("player_spawned", {}) T.wait(100)
  T.ok("a load in the middle: over", not T.need("arrest").has(as(thug)) and T.get("case") == nil, T.says("Last arrest"))
  arrested() thug.gone, cop.dead = true, true T.wait(600)
  T.ok("both are gone: nothing is left", not T.need("arrest").has(as(thug)), T.says("Last arrest"))
end)

rule("who runs, who shoots", function()
  street({dice = 90})
  local cop, thief = officer(20), person("thief", 25, {jacks = true})
  tick(2)
  local n, args = did("TASK_FLEE_PED", "thief")
  T.ok("a car thief who does not give up runs", T.told("a car theft") and n == 1 and args[3] == 0 and args[4] == 0, all())
  T.get("case").till = 0 tick()
  T.ok("after a minute he got away", T.says("Criminal") == "none", T.says("Criminal"))
  forget() W.did = {} thief.jacks, thief.shoots = nil, true tick(2)
  T.ok("somebody shoots: they shoot back", did("TASK_COMBAT_PED", "officer") == 1 and did("TASK_ARREST_PED") == 0 and T.says("Criminal") == "shots fired, shoots", all())
  thief.shoots = nil T.get("case").fire = vh.ticks() - 16000 tick()
  T.ok("quiet for 15 s: arrest instead", did("CLEAR_PED_TASKS", "officer") == 1 and did("TASK_ARREST_PED", "officer") == 1, all())
  thief.shoots = true tick() thief.dead = true tick()
  T.ok("the shooter dies: counted", T.says("Criminals") == "0 arrested, 1 shot", T.says("Criminals"))
  forget() thief.dead, thief.shoots, thief.jacks = nil, nil, true tick(2) cop.dead = true tick()
  T.ok("the officer dies: the case ends", T.says("Criminal") == "none", T.says("Criminal"))
end)

rule("an officer falls, or the shooter gets away: nobody is left alone for it", function()
  street()
  local cop, gunman = officer(20), person("gunman", 25, {shoots = true})
  tick(2)
  T.ok("the first officer goes for the one who shoots", T.get("case") ~= nil and T.get("case").cop.who == cop, all())
  local mate = person("mate", 30) mate.model = cop.model
  cop.dead = true tick(2)
  T.ok("he falls: another one who sees it goes on", T.get("case") ~= nil and T.get("case").cop.who == mate and T.get("case").ped.who == gunman and did("TASK_COMBAT_PED", "mate") >= 1, all())
  mate.dead = true tick()
  T.ok("nobody is left: the case ends", T.get("case") == nil, T.says("Criminal"))
  cop.dead = nil tick(2)
  T.ok("the next officer steps in, not only after five minutes", T.get("case") ~= nil and T.get("case").cop.who == cop, T.says("Criminal"))
  T.get("case").till = 0 tick()
  T.ok("while they shoot nobody walks off", T.get("case") ~= nil, T.says("Criminal"))
  gunman.shoots = nil T.get("case").till = 0 tick()
  T.ok("they got away", T.get("case") == nil, T.says("Criminal"))
  gunman.shoots = true tick(2)
  T.ok("and shoot again: an officer steps in at once", T.get("case") ~= nil, T.says("Criminal"))
end)

rule("a fight: whoever hit first is taken, not who was hit", function()
  local cop, victim, thug
  local function fight(set)
    street() cop, victim, thug = officer(20), person("victim", 38, {melee = true}), person("thug", 40, {melee = true})
    if set then set() end
    tick(2) local c = T.get("case") return c and c.ped.who.name or "nobody"
  end
  T.ok("the one nearer to you was hit, and hit nobody: the other one", fight(function() victim.hitBy = thug end) == "thug", all())
  T.ok("both have marks: as before", fight(function() victim.hitBy, thug.hitBy = thug, victim end) == "victim", all())
  T.ok("nobody has one yet: as before", fight() == "victim", all())
  T.ok("who began belongs to somebody else: nobody is taken for being hit", fight(function() victim.hitBy, thug.mission = thug, true end) == "nobody", all())
end)

rule("a suspect who was told to keep still hears the world again", function()
  street()
  local cop, thug = officer(20), person("thug", 40, {melee = true})
  local function last(who) local n, a = did("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who) return n, a and a[2] end
  local function asked() forget() W.did = {} thug.melee, cop.at.x = true, W.at.x + 20 tick(2) cop.at.x = W.at.x + 32 tick() return did("TASK_HANDS_UP", "thug") == 1 and last("thug") == 1 end
  T.ok("hands up: they hear nothing else meanwhile", asked() and select(2, last("thug")) == true, all())
  T.get("case").till = 0 tick()
  local n, on = last("thug")
  T.ok("they got away: they are their own again", T.get("case") == nil and n == 2 and on == false, all())
  asked() cop.dead = true tick() n, on = last("thug") cop.dead = nil
  T.ok("the officer is down: the same", T.get("case") == nil and n == 2 and on == false, all())
  asked() W.mission = true tick() n, on = last("thug") W.mission = false
  T.ok("a mission begins: the same", T.get("case") == nil and n == 2 and on == false, all())
  asked() for _, fn in ipairs(T.need("running", "@better-life/main.lua")["police-supremacy"].stops) do fn() end n, on = last("thug")
  T.ok("switched off: the same", n == 2 and on == false, all())
  asked() T.emit("player_spawned", {}) T.wait(100) n, on = last("thug")
  T.ok("you die meanwhile: the same", T.get("case") == nil and n == 2 and on == false, all())
  forget() W.did = {} thug.melee, cop.at.x = true, W.at.x + 20 tick(2) T.get("case").till = 0 tick()
  T.ok("nobody was told anything: nothing to give back", T.get("case") == nil and last("thug") == 0, all())
end)

rule("whom they leave alone", function()
  street()
  local cop, thug = officer(20), person("thug", 25, {shoots = true, mission = true})
  tick(3)
  T.ok("mission people, crew and bodyguards", #W.did == 0, all())
  thug.mission, cop.blind = nil, true tick(3)
  T.ok("nobody saw it", #W.did == 0, all())
  cop.blind = nil T.toggle("Police deal with criminals", false) tick(3)
  T.ok("switched off", #W.did == 0, all())
  T.toggle("Police deal with criminals", true) T.toggle("Messages about it", false) T.mark() tick(2)
  T.ok("without messages they work in silence", #W.did > 0 and T.notices() == "", T.notices())
end)

-- ---------------------------------------------------------------------------------------------------- you
rule("stand still to give up", function()
  street({stars = 1})
  local cop = officer(15)
  T.set("levelWas", 1)
  local from = vh.ticks()
  T.till(8000, function() return W.stars == 0 end)
  local took = vh.ticks() - from
  T.ok("one star, five seconds: $250 and it is over", W.stars == 0 and paid() == 250 and took > 4000 and took < 7000, "$" .. paid() .. " after " .. took .. " ms, " .. T.notices())
  T.ok("he said what to do", T.told("hands where we can see them"), T.notices())
  local gave, how = T.sent("gave_up")
  T.ok("the others hear that you gave up, with the stars you had", gave == 1 and how.from == "police-supremacy" and how.level == 1, gave .. " times")
  local function wait10(stars) forget() T.purse(5000) W.stars = stars T.set("levelWas", stars) T.set("stillFor", 8) tick(3) return W.stars end
  T.ok("two stars: $750", wait10(2) == 0 and paid() == 750, "$" .. paid())
  T.ok("three stars: too late", wait10(3) == 3 and paid() == 0, W.stars .. " stars")
  cop.at.x = W.at.x + 5 forget() T.purse(5000) W.stars = 1 T.set("levelWas", 1) T.set("stillFor", 0) from = vh.ticks()
  T.till(8000, function() return W.stars == 0 end) took = vh.ticks() - from
  T.ok("he stands close by: half as long, before the game arrests you itself", W.stars == 0 and took > 1500 and took < 4000, took .. " ms")
  cop.at.x = W.at.x + 1 forget() T.purse(5000) W.stars = 1 T.set("levelWas", 1) T.set("stillFor", 0) W.walk = 1.7 tick(7) W.walk = 0.0
  T.ok("he takes hold of you and pushes you: that is no running away", W.stars == 0, W.stars .. " stars")
  forget() T.purse(5000) W.stars = 1 T.set("levelWas", 1) T.set("stillFor", 0) W.walk, W.key = 1.7, -1.0 tick(7) W.walk, W.key = 0.0, nil
  T.ok("but walking off is", W.stars == 1 and T.get("stillFor") == 0, tostring(T.get("stillFor")))
  forget() T.purse(5000) W.stars = 1 T.set("levelWas", 1) T.set("stillFor", 0)
  for _ = 1, 8 do T.emit("bleeding_out", {guard = true, floor = 20, down = true}) T.wait(50) tick(1) end
  T.ok("nobody arrests you while you lie on the ground", W.stars == 1 and T.get("stillFor") == 0, tostring(T.get("stillFor")))
  T.emit("bleeding_out", {guard = true, floor = 20, down = false}) T.wait(50)
  cop.at.x = W.at.x + 15
  W.gun = 5 T.ok("with a gun in your hand", wait10(1) == 1, W.stars .. " star") W.gun = nil
  W.gun = 0x5595784F T.ok("the empty hand as the game calls it", wait10(1) == 0 and paid() == 250, W.stars .. " stars, $" .. paid()) W.gun = nil
  forget() T.set("case", {ped = as(person("brawler", 30)), cop = as(cop), what = "a fight", state = "chase", next = vh.ticks() + 60000, till = vh.ticks() + 60000})
  T.ok("the only officer near deals with a fight: you go first", wait10(1) == 0 and paid() == 250 and T.get("case") == nil, W.stars .. " stars, $" .. paid())
  W.walk = 2.0 T.ok("walking away", wait10(1) == 1, W.stars .. " star") W.walk = 0.0
  W.car = {name = "your car"} T.ok("in a car", wait10(1) == 1, W.stars .. " star") W.car = nil
  cop.at.x = W.at.x + 30 T.ok("nobody within 20 m", wait10(1) == 1, W.stars .. " star") cop.at.x = W.at.x + 15
  forget() T.purse(5000) T.mark() W.stars = 1 T.set("levelWas", 1) T.emit("economy", {}) T.wait(60) tick(12)
  local _, bill = T.sent("bill")
  T.ok("with Economy it is a bill", bill and bill.amount == 250 and paid() == 0, bill and "$" .. bill.amount or "no bill")
  T.mark() T.ok("each giving up is told once, also the next one", wait10(2) == 0 and (T.sent("gave_up")) == 1 and select(2, T.sent("gave_up")).level == 2, (T.sent("gave_up")) .. " times")
  local lines, line = T.sent("news")
  T.ok("with two stars it was a chase: one line for the paper", lines == 1 and line.kind == "police" and line.text == "Somebody gave up to the police after a chase", lines .. " lines")
  tick(6) T.ok("and standing there afterwards tells nothing again", (T.sent("gave_up")) == 1, (T.sent("gave_up")) .. " times")
  T.mark() T.ok("one star is no chase, and the paper stays as it is", wait10(1) == 0 and (T.sent("gave_up")) == 1 and (T.sent("news")) == 0, (T.sent("news")) .. " lines")
  T.mark() T.ok("three stars are no giving up, and nobody hears of one", wait10(3) == 3 and (T.sent("gave_up")) == 0, (T.sent("gave_up")) .. " times")
  T.mark() W.mission = true T.ok("in a mission nobody gives up this way: the stars stay, nothing is paid, nothing is told", wait10(1) == 1 and paid() == 0 and (T.sent("gave_up")) == 0, W.stars .. " star, " .. (T.sent("gave_up")) .. " times") W.mission = false
  T.toggle("Stand still to give up", false)
  T.ok("switched off", wait10(1) == 1, W.stars .. " star")
end)

rule("they wait at the hospital", function()
  street() officer(15)
  local aft = T.need("aft") T.later(function() aft.waits = nil end)
  local function hurt(level, died)
    forget() T.purse(5000) T.mark() W.stars, W.car, aft.waits = 0, nil, nil
    T.emit("hospital_state", {who = "player", state = "over"}) T.emit("wanted_hurt", {from = "bleeding-out", level = level, died = died}) T.wait(60)
    return aft.waits
  end
  local function care(state) T.emit("hospital_state", {who = "player", state = state}) T.wait(60) end
  local function outside() tick(1) if aft.waits then aft.waits.free = vh.ticks() - 4000 end tick(1) end
  local x = hurt(2) T.ok("shot down with two stars: not forgotten", x ~= nil and x.level == 2 and paid() == 0, x and x.level)
  care("driving") tick(2) T.ok("first you are looked after", aft.waits == x and x.free == nil and paid() == 0)
  care("over") outside() T.ok("outside, on your own feet: arrested, $1500", aft.waits == nil and paid() == 1500 and T.told("Hands up would have cost $750") and T.told("they have not forgotten you"), "$" .. paid() .. ", " .. T.notices())
  x = hurt(2) T.mark() aft.saidAt = nil tick(1) T.ok("Hospital hears that they wait", T.sent("police_wait") >= 1)
  T.emit("hospital_guard", {state = "there"}) outside() T.ok("two of them have you in the hall: nobody waits outside as well", aft.waits == x and paid() == 0)
  T.emit("hospital_guard", {state = "out", officer = "somebody"}) T.wait(60) T.ok("brought out by them: arrested, once", aft.waits == nil and paid() == 1500, "$" .. paid())
  hurt(1) W.car = {name = "your car"} tick(1) aft.waits.drove = vh.ticks() - 6000 tick(1) T.ok("you drive off first: it stays an open matter", aft.waits == nil and paid() == 0, "$" .. paid())
  hurt(1) W.stars = 1 tick(1) T.ok("stars again: they are after you as it is", aft.waits == nil) W.stars = 0
  x = hurt(1) T.emit("apart", {from = "city-services.wounded", on = true}) T.wait(60) W.stars = 1 tick(6) T.ok("stars that come back during first aid: no second arrest, and they still wait", aft.waits == x and paid() == 0)
  T.emit("apart", {from = "city-services.wounded", on = false}) T.wait(60) tick(1) T.ok("nor are they new ones when it ends", aft.waits == x) W.stars = 0 tick(1)
  x = hurt(1, true) outside() T.ok("dead: not before a hospital has you back", aft.waits == x and paid() == 0)
  care("waking") care("over") outside() T.ok("woken up there, and outside: $500", aft.waits == nil and paid() == 500, "$" .. paid())
  x = hurt(1, true) x.at = vh.ticks() - 31000 tick(1) T.ok("no hospital brought you back: nobody waits", aft.waits == nil and paid() == 0)
  x = hurt(1) x.at = vh.ticks() - 901000 tick(1) T.ok("a quarter of an hour: nobody waits any more", aft.waits == nil and paid() == 0)
  hurt(1) T.emit("player_spawned", {}) T.wait(60) T.ok("a load: gone", aft.waits == nil)
  forget() aft.waits, W.stars = nil, 3 T.emit("player_died", {}) T.wait(60) tick(2)
  T.ok("the stars you die with stand on for a moment: they are no new ones", aft.waits ~= nil and aft.waits.old == true)
  W.stars = 0 T.emit("player_spawned", {}) T.wait(60) tick(1)
  T.ok("dead in a pursuit: remembered through the way back", aft.waits ~= nil and aft.waits.level == 3 and aft.waits.died == true and not aft.waits.old)
  W.stars = 1 tick(1) T.ok("new stars after that: they are after you as it is", aft.waits == nil) W.stars = 0
  x = hurt(2) T.emit("player_died", {}) T.wait(60) T.emit("player_spawned", {}) T.wait(60)
  T.ok("shot down, and then dead all the same: still not forgotten", aft.waits == x and x.died == true and x.level == 2)
  T.toggle("They wait at the hospital", false) T.ok("switched off: the hospital is the way out", hurt(2) == nil)
  T.toggle("They wait at the hospital", true)
  if T.rehearsal then                             -- the other one of the two is played: nobody waits for her at his hospital
    local name = "1"
    T.fakeVh("model_name", function() return name, "ped" end) T.later(function() name = "1" aft.turn() vh.store.set("book_lucia", nil) end)
    aft.turn() x = hurt(2, true) care("waking") care("over")
    name = "player_lucia" T.emit("player_spawned", {}) T.wait(1100) outside()
    T.ok("shot down as the one, played as the other: she is not arrested for it", aft.waits == nil and paid() == 0 and not T.told("they have not forgotten you"), "$" .. paid() .. ", " .. T.notices())
  end
end)

rule("how to give up is said, and a gunman of your shift is no crime", function()
  street({stars = 1}) officer(25)
  local store = T.need("vh", "=after").store local told = store.get("hint.giveup", 0) T.later(function() store.set("hint.giveup", told) end)
  local function chase() T.mark() T.set("hinted", nil, "=after") W.stars = 1 T.set("levelWas", 1) T.set("chaseFrom", vh.ticks() - 5000) tick(1) return T.told("give up!") end
  store.set("hint.giveup", 0) T.ok("an officer is near: how to give up", chase(), T.notices())
  T.mark() tick(2) T.ok("once in a pursuit", not T.told("give up!"), T.notices())
  T.ok("what it costs is said the first time only", (function() store.set("hint.giveup", 0) chase() local a = T.told("Held down costs $400 instead of $250, shot down $500") chase() return a and not T.told("Held down") end)(), T.notices())
  store.set("hint.giveup", 5) T.ok("after five pursuits you know it", not chase(), T.notices())
  W.stars = 0 forget() T.emit("duty_force", {from = "police-duty", ped = "gunman"}) T.wait(60) W.shoots = true tick(2)
  T.ok("Police duty sent you after a gunman: shots are no deed", T.get("deed") == nil and W.stars == 0, W.stars .. " stars")
  W.shoots = nil T.set("dutyAt", -99999, "=after")
end)

rule("giving up, with Prison", function()
  street()
  officer(15)
  local on = true
  T.fakeVh("better", {running = function(id) return id == "prison" and on end, level = function() end})
  local function surrender() forget() T.purse(5000) T.mark() W.stars = 1 T.set("levelWas", 1) T.set("stillFor", 8) tick(3) return T.get("offer") end
  local o = surrender()
  local n, v = T.sent("prison_offer")
  T.ok("Prison is asked, nothing paid yet", o ~= nil and n == 1 and v.fine == 250 and W.stars == 0 and paid() == 0, T.notices())
  T.emit("prison_answer", {yes = true}) T.wait(100) tick()
  T.ok("yes: a sentence, no fine", paid() == 0 and T.get("offer") == nil, "$" .. paid())
  surrender() T.emit("prison_answer", {yes = false}) T.wait(100) T.emit("prison_answer", {yes = false}) T.wait(100)
  T.ok("no: the fine, once", paid() == 250 and T.told("you gave yourself up. Fine: $250"), "$" .. paid())
  surrender() T.get("offer").till = 0 tick()
  T.ok("no answer: the fine", paid() == 250, "$" .. paid())
  T.emit("prison_answer", {yes = true}) T.wait(100) T.ok("an answer too late changes nothing", paid() == 250 and T.get("offer") == nil)
  surrender() T.emit("player_spawned", {}) T.wait(100) T.emit("prison_answer", {yes = false}) T.wait(100) tick()
  T.ok("a load in between: nothing is paid later", paid() == 0 and T.get("offer") == nil, "$" .. paid())
  on = false surrender()
  T.ok("Prison is off: the fine, as always", (T.sent("prison_offer")) == 0 and paid() == 250 and T.get("offer") == nil, "$" .. paid())
end)

rule("the arrest as a scene", function()
  street()
  local cop = officer(15)
  local city, prison = true, false
  T.fakeVh("better", {running = function(id) return id == "city-services" and city or id == "prison" and prison end, level = function() end})
  T.toggle("Arrest as a scene", true)
  local given = T.need("count").given
  local function surrender()
    forget() T.purse(5000) T.mark() W.stars = 1 W.most = 5 T.set("levelWas", 1) given = T.need("count").given T.set("stillFor", 8) tick(3)
    return T.sent("own_arrest")
  end
  local function say(state, more) local v = {state = state} for k, x in pairs(more or {}) do v[k] = x end T.emit("own_arrest_state", v) T.wait(100) tick() end
  local function ended() local _, v = T.sent("own_arrest_end") return v and v.how end
  local n, v = surrender()
  T.ok("City services is asked, once, and nothing is paid yet", n == 1 and v.fine == 250 and v.level == 1 and v.ride == "whole" and v.talk == true and v.officer == "officer" and paid() == 0 and W.stars == 0, T.notices())
  say("calling") say("coming") say("coming") say("riding")
  T.ok("nothing else happens to you meanwhile", T.get("scene") ~= nil and T.get("scene").state == "riding" and paid() == 0 and T.get("bloodCalm") > vh.ticks())
  say("station", {place = "street"})
  T.ok("at the station without Prison: the fine, and City services hears it", paid() == 250 and ended() == "fine" and T.get("scene") == nil and T.told("Fine: $250"), "$" .. paid() .. ", " .. tostring(ended()))
  prison = true surrender() say("coming") say("station", {place = "hall"})
  local asked, o = T.sent("prison_offer")
  T.ok("with Prison: its question, with the place where you gave up", asked == 1 and o.fine == 250 and o.home and math.abs(o.home.x - W.at.x) < 1 and o.home.h ~= nil and paid() == 0 and ended() == nil)
  T.emit("prison_answer", {yes = true}) T.wait(100)
  T.ok("yes: no fine", paid() == 0 and ended() == "prison", tostring(ended()))
  surrender() say("station", {place = "hall"}) T.emit("prison_answer", {yes = false}) T.wait(100)
  T.ok("no: the fine", paid() == 250 and ended() == "fine", "$" .. paid())
  surrender() say("station", {place = "hall"}) T.get("offer").till = 0 tick()
  T.ok("no answer: the fine", paid() == 250 and ended() == "fine", "$" .. paid())
  prison = false surrender() say("refused", {text = "a mission runs"})
  T.ok("no car for you: the old way", paid() == 250 and T.get("scene") == nil and logged("no scene, the old way: a mission runs"), "$" .. paid())
  surrender() say("coming") say("over", {how = "broken", text = "the driver is hurt"})
  T.ok("it breaks: the old way", paid() == 250 and T.get("scene") == nil, "$" .. paid())
  surrender() say("coming") say("over", {how = "ran", text = "you ran"})
  T.ok("you ran: the star is back, no fine, and nobody gave up", W.stars == 1 and paid() == 0 and T.told("you ran. They are after you again") and T.need("count").given == given, W.stars .. " star, $" .. paid())
  surrender() say("coming") say("over", {how = "off", text = "a mission began"})
  T.ok("a mission, a load, death: nothing more", W.stars == 0 and paid() == 0 and T.get("scene") == nil, "$" .. paid())
  surrender() say("coming") say("over", {how = "off", text = "you are down", down = true})
  T.ok("shot down in their hands: they wait at the hospital", paid() == 0 and T.get("scene") == nil and T.need("aft").waits ~= nil, "$" .. paid()) T.need("aft").waits = nil
  surrender() say("over", {how = "off", text = "you are hurt, first aid comes first", hurt = true})
  T.ok("hurt: first aid first, and they wait at the hospital", paid() == 0 and T.get("scene") == nil and T.need("aft").waits ~= nil, "$" .. paid())
  do                                               -- you had given up: that is what it costs, also after first aid
    local aft = T.need("aft") T.ok("and it is not forgotten that you gave up", aft.waits and aft.waits.how == "given")
    T.emit("wanted_hurt", {from = "bleeding-out", level = 1}) T.wait(60) T.ok("nor when Bleeding out tells of it as well", aft.waits and aft.waits.how == "given")
    local before = T.need("count").given T.emit("hospital_state", {who = "player", state = "over"}) T.wait(60) tick(1) if aft.waits then aft.waits.free = vh.ticks() - 4000 end tick(1)
    T.ok("outside they ask the price of giving up", aft.waits == nil and T.get("scene") ~= nil and T.get("scene").sum == 250 and T.need("count").given == before, T.get("scene") and T.get("scene").sum)
    T.set("scene", nil) aft.waits = nil
  end
  surrender() T.get("scene").till = 0 tick()
  T.ok("no word from City services: the old way, and it is called off there", paid() == 250 and T.get("scene") == nil and (T.sent("own_arrest_stop")) == 1, "$" .. paid())
  surrender() T.fakeVh("paused", function() return true end) T.get("scene").till = 0 tick() T.fakeVh("paused", function() return false end)
  T.ok("the pause menu is no silence", T.get("scene") ~= nil and paid() == 0)
  T.emit("player_spawned", {}) T.wait(100) say("station", {place = "street"})
  T.ok("a load: nothing is paid later", T.get("scene") == nil and paid() == 0, "$" .. paid())
  T.choose("The ride to the station", 1) T.toggle("The officer talks", false)
  n, v = surrender()
  T.ok("the whole way, and a silent officer", v.ride == "whole" and v.talk == false, tostring(v.ride))
  T.choose("The ride to the station", 3) n, v = surrender()
  T.ok("no ride", v.ride == "skip", tostring(v.ride))
  city = false n = surrender()
  T.ok("City services is off: the fine at once", n == 0 and paid() == 250, "$" .. paid())
  city = true T.toggle("Arrest as a scene", false) n = surrender()
  T.ok("switched off: the same", n == 0 and paid() == 250, "$" .. paid())
end)

rule("the game arrests you itself: ours takes over", function()
  street({stars = 2, walk = 2.0})
  officer(3)
  local city, held, off, fading = true, false, 0, false
  T.fakeVh("better", {running = function(id) return id == "city-services" and city end, level = function() end})
  T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", function() return held end)
  T.fake("PLAYER::RESET_PLAYER_ARREST_STATE", function() off = off + 1 held = false end)
  T.fake("CAM::IS_SCREEN_FADING_OUT", function() return fading end)
  local function game() T.set("tookAt", -99999) T.need("aft").stood = -99999 T.set("scene", nil) T.set("offer", nil) forget() T.purse(5000) T.mark() W.stars, W.most = 2, 5 T.set("levelWas", 2) off, held = 0, true tick(2) return T.sent("own_arrest") end
  T.ok("the row is on from the start", T.need("cfg").scene == true)
  local k, v = game()
  T.ok("walking, not standing still: called off, and the patrol car is asked for", k == 1 and off == 1 and v.taken == true and v.level == 2 and v.fine == 1200 and W.stars == 0, k .. ", " .. off)
  T.ok("nothing is paid yet", paid() == 0, "$" .. paid())
  fading = true T.ok("the picture goes dark already: it is the game's", game() == 0 and off == 0, off) fading = false
  city = false T.ok("nobody has a car: it is the game's", game() == 0 and off == 0, off) city = true
  T.toggle("Arrest as a scene", false) T.ok("switched off: it is the game's", game() == 0 and off == 0, off) T.toggle("Arrest as a scene", true)
  T.set("tookAt", vh.ticks()) T.set("tries", 3) T.set("scene", nil) T.mark() W.stars, held, off = 2, true, 0 tick(2) T.ok("three times called off in vain: it is the game's", off == 0, off)
end)

rule("three ways out, three prices", function()
  street({stars = 2}) officer(3)
  local aft, held, prison = T.need("aft"), false, false
  T.fakeVh("better", {running = function(id) return id == "city-services" or id == "prison" and prison end, level = function() end})
  T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", function() return held end) T.fake("PLAYER::RESET_PLAYER_ARREST_STATE", function() held = false end) T.fake("CAM::IS_SCREEN_FADING_OUT", false)
  local function grab(stood, stars)
    T.set("tookAt", -99999) T.set("scene", nil) T.set("offer", nil) forget() T.purse(5000) T.mark() W.stars, W.most = stars or 2, 5 T.set("levelWas", W.stars)
    aft.stood = stood and vh.ticks() or -99999 held = true tick(2) return select(2, T.sent("own_arrest"))
  end
  T.ok("held down at 1, 2 and 3 stars", grab(false, 1).fine == 400 and grab(false).fine == 1200 and grab(false, 3).fine == 2400)
  T.ok("the same with more stars is dearer, and giving up is always the least", aft.fine("given", 1) < aft.fine("held", 1) and aft.fine("held", 1) < aft.fine("shot", 1) and aft.fine("shot", 1) < aft.fine("shot", 2) and aft.fine("shot", 5) == 3000)
  T.ok("you stood still already when the game took hold of you: given up", grab(true).fine == 750)
  local function finish() T.emit("own_arrest_state", {state = "refused", text = "a test"}) T.wait(100) end
  grab(false) finish() T.ok("the notice says what for, and what hands up would have cost", paid() == 1200 and T.told("they had to hold you down. Our fine: $1200. Hands up would have cost $750"), T.notices())
  prison = true grab(false) finish() T.ok("Prison asks: the sum goes along, and how they got you", paid() == 0 and select(2, T.sent("prison_offer")).fine == 1200 and select(2, T.sent("prison_offer")).how == "held")
  T.emit("prison_answer", {yes = false}) T.wait(100) T.ok("no: that fine, once, with the same words", paid() == 1200 and T.told("hold you down") and aft.how == nil, "$" .. paid()) prison = false
  local was = T.need("cfg").fines T.need("cfg").fines = 0 T.later(function() T.need("cfg").fines = was end) grab(false) finish()
  T.ok("fines off: force costs nothing either", paid() == 0 and T.told("Fine: $0"), "$" .. paid())
  forget() T.emit("offence", {from = "x", id = "fz", what = "a break-in", grade = 2, seen = "officer"}) T.wait(60) local e = T.need("book").find("fz")
  T.need("taken")[e.id] = true T.need("payUp")(1, 0) T.ok("and what you gave up for is settled all the same", e.state == "closed", tostring(e.state)) T.need("cfg").fines = was
  aft.price("held", 2) T.emit("player_spawned", {}) T.wait(100) T.ok("a load: forgotten", aft.how == nil)
end)

rule("the game's own arrest goes through: you did not get away", function()
  street({stars = 2, walk = 2.0})
  local held, fading, caught, told = false, false, 0, 0
  local known = T.need("aft").known
  local was = known.caught
  known.caught = function() caught = caught + 1 end
  vh.on("game_arrested", function() told = told + 1 end)
  T.fakeVh("better", {running = function() return false end, level = function() end})
  T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", function() return held end)
  T.fake("CAM::IS_SCREEN_FADING_OUT", function() return fading end) T.fake("CAM::IS_SCREEN_FADED_OUT", false)
  T.wait(2300) held, caught, told = true, 0, 0
  T.wait(700) T.ok("an officer has hold of you: not decided yet", caught == 0 and told == 0, caught .. ", " .. told)
  fading, held = true, false T.wait(700) T.ok("the picture goes dark: they have you, said once", caught > 0 and told == 1, caught .. ", " .. told)
  fading = false caught = 0 T.wait(700) T.ok("and it holds for a while afterwards", caught > 0 and told == 1, caught .. ", " .. told)
  known.caught = was
end)

rule("no shots at the unarmed", function()
  street({stars = 1, walk = 2.0})
  officer(15, {fights = "me"})
  T.set("levelWas", 1) tick(3)
  T.ok("off: the game's own business", did("TASK_ARREST_PED") == 0, all())
  T.toggle("No shots at the unarmed", true) tick(4)
  local n, args = did("TASK_ARREST_PED", "officer")
  T.ok("on: he is told once to arrest you", n == 1 and args[2] == ME, n .. " times")
  T.set("calmed", {}) W.did, W.gun = {}, 5 tick(2)
  T.ok("not while you hold a gun", #W.did == 0, all())
  W.gun, W.stars = nil, 2 T.set("levelWas", 2) tick(2)
  T.ok("not at two stars", #W.did == 0, all())
end)

rule("other clothes shake them off", function()
  street({stars = 1, walk = 2.0, clothes = {1, 2, 3, 4}})
  local cop = officer(15)
  T.set("levelWas", 1) T.toggle("Other clothes shake them off", true)
  local function look() T.set("nextWorn", 0) tick() end
  look() cop.blind = true
  W.clothes = {1, 2, 3, 9} T.set("unseen", vh.ticks() - 11000) look()
  T.ok("one piece is not enough", W.stars == 1, W.stars .. " star")
  W.clothes = {1, 2, 8, 9} T.set("unseen", vh.ticks() - 5000) look()
  T.ok("two pieces, unseen for five seconds: not yet", W.stars == 1, W.stars .. " star")
  cop.blind = nil look() cop.blind = true T.set("unseen", vh.ticks() - 11000) look()
  T.ok("an officer saw the new clothes: he looks for those", W.stars == 1, W.stars .. " star")
  cop.blind = nil T.set("case", {ped = as(person("thug", 18)), cop = as(cop), what = "a fight", state = "cuffed", release = vh.ticks() + 60000, till = vh.ticks() + 60000})
  W.clothes = {5, 6, 7, 8} T.set("unseen", vh.ticks() - 11000) look()
  T.ok("an officer with his hands full sees you all the same", W.stars == 1, W.stars .. " star")
  cop.blind = true T.set("case", nil)
  W.clothes = {1, 2, 3, 4} T.set("unseen", vh.ticks() - 11000) look()
  T.ok("two pieces, ten seconds unseen: nobody knows you", W.stars == 0 and T.told("nobody knows you any more"), T.notices())
  W.stars = 3 T.set("levelWas", 3) look() W.clothes = {7, 8, 9} T.set("unseen", vh.ticks() - 11000) look()
  T.ok("three stars: clothes do not help", W.stars == 3, W.stars .. " stars")
end)

rule("on duty nobody sees through your uniform", function()
  street({uniform = "police"})
  officer(3) T.toggle("A police uniform fools them", true)
  for _ = 1, 12 do T.emit("duty_badge", {from = "police-duty"}) T.wait(20) T.set("nextUniform", 0) tick() end
  T.ok("twelve seconds beside an officer, no star", (W.stars or 0) == 0 and T.says("Your uniform") ~= "they saw through it" and not T.told("you are no officer"), T.says("Your uniform"))
  T.need("aft").badgeAt = nil
end)
rule("a police uniform fools them", function()
  street({uniform = "police"})
  local cop = officer(20)
  local function look() T.set("nextUniform", 0) tick() end
  T.toggle("A police uniform fools them", true) look()
  T.ok("from afar you are one of them", T.says("Your uniform") == "fools them from afar" and T.told("Keep your distance"), T.says("Your uniform"))
  drive(36) tick(3)
  T.ok("no stop for a trifle", not stopped(), T.says("Traffic stop"))
  T.emit("body", {blood = 90}) T.wait(60) W.car = nil cop.at.x = W.at.x + 8 look()
  T.ok("blood does not bother them", not T.told("stares at the blood"), T.notices())
  drive(20) tick() drive(5) cop.at.x = W.at.x + 40 tick()
  T.ok("a crash is no trifle", stopped(), T.says("Traffic stop"))
  forget() W.car = nil look() cop.at.x = W.at.x + 4
  for _ = 1, 7 do look() end
  T.ok("four metres away: seven seconds are fine", W.stars == 0 and T.told("looks at your badge"), T.notices())
  look()
  T.ok("the eighth is not: a star", W.stars == 1 and T.says("Your uniform") == "they saw through it", T.says("Your uniform"))
  W.stars = 0 cop.at.x = W.at.x + 20 look()
  T.ok("the same uniform fools nobody any more", T.says("Your uniform") == "they saw through it", T.says("Your uniform"))
  W.uniform = nil look() W.uniform = "tactical" look()
  T.ok("another one does", T.says("Your uniform") == "fools them from afar", T.says("Your uniform"))
end)

-- ---------------------------------------------------------------------------------------------------- witnesses, blood
local function deed(stars) W.stars = 0 tick() W.stars = stars tick() end
rule("no witness, no stars", function()
  street()
  deed(1)
  T.ok("nobody around: the star is taken back", W.stars == 0 and T.told("nobody saw it") and T.says("Deeds nobody saw") == "1", T.notices())
  forget() person("neighbour", 30, {blind = true}) person("dog", 5, {animal = true}) person("sleeper", 70) deed(2)
  T.ok("a wall between, a dog, somebody 70 m away: nobody", W.stars == 0 and T.says("Witness") == "none", T.says("Witness"))
  forget() deed(3)
  T.ok("three stars are the game's own business", W.stars == 3, W.stars .. " stars")
  forget() local cop = officer(60) deed(1)
  T.ok("an officer who sees you 60 m away: the star stays", W.stars == 1, W.stars .. " star")
  cop.gone = true forget() W.mission = true T.toggle("Also in missions", true) deed(1)
  T.ok("in a mission the star stays", W.stars == 1, W.stars .. " star")
  W.mission = false forget() T.toggle("No witness, no stars", false) deed(1)
  T.ok("switched off: the star stays", W.stars == 1, W.stars .. " star")
end)

rule("the part ends while somebody calls", function()
  street() person("witness", 30) deed(2) T.ok("the stars wait", W.stars == 0 and T.get("held") ~= nil)
  T.need("ended")("load") T.ok("another save was loaded: no stars from this one", W.stars == 0 and T.get("held") == nil and not marked(), W.stars)
  street() person("witness", 30) deed(2) T.need("ended")("off") T.ok("switched off: the game gets them back", W.stars == 2 and T.get("held") == nil, W.stars)
end)
T.case("somebody saw you: twelve seconds", function()
  street()
  person("witness", 30)
  deed(2)
  T.ok("they call, the stars wait", W.stars == 0 and T.told("somebody saw you") and T.says("Witness") == "calls in 12 s, 2 stars", T.says("Witness"))
  T.ok("a red marker on them", marked() == "witness" and W.colour == "red", tostring(marked()))
  local line, task = T.task("witness")
  T.ok("the line at the top counts", task and task.left == "A witness calls the police" and task.mid == "12 s" and task.warn, tostring(line))
  T.shot("witness-calls")
  T.get("held").till = vh.ticks() + 6000 T.wait(60) line, task = T.task("witness")
  T.ok("down to the end, with a bar", task and task.mid == "6 s" and math.abs(task.progress - .5) < .02, tostring(line) .. (task and string.format(", bar %.2f", task.progress) or ""))
  T.get("held").till = 0 tick()
  T.ok("the call went through: both stars come", W.stars == 2 and T.told("the call went through") and not marked(), T.notices())
  tick(2)
  T.ok("and stay", W.stars == 2 and T.says("Witness") == "none", W.stars .. " stars")
  T.wait(1100) T.ok("the line is gone", T.task("witness") == nil, tostring(T.task("witness")))
end)

rule("stopping the call", function()
  street()
  local a, b = person("first", 30), person("second", 40)
  deed(1) W.aims = a tick()
  T.ok("aimed at from 30 m: they go on", marked() == "first", tostring(marked()))
  T.ok("it is said once", T.told("somebody saw you"), T.notices())
  T.mark() a.at.x = W.at.x + 20 tick()
  local n, args = did("TASK_FLEE_PED", "first")
  T.ok("from 20 m they run", n == 1 and args[3] == 0 and args[4] == 0, all())
  T.ok("the second one saw it too, without another message", marked() == "second" and T.says("Witness") == "calls in 12 s, 1 stars" and not T.told("somebody saw you"), tostring(marked()) .. ", " .. T.notices())
  b.down = true tick()
  T.ok("knocked over: nobody is left", W.stars == 0 and not marked() and T.told("nobody is left who would call"), T.notices())
  forget() T.mark() a.gone, b.down = true, nil deed(1) W.stars = 2 tick()
  T.ok("another deed meanwhile makes it worse", W.stars == 0 and T.says("Witness"):find("2 stars", 1, true) ~= nil, T.says("Witness"))
  T.emit("made_good", {}) T.wait(60)
  T.ok("you stayed and helped: no call", T.says("Witness") == "none" and not marked() and T.told("nobody calls the police"), T.notices())
  forget() for i = 1, 5 do T.get("again")[i] = vh.ticks() end deed(1)
  T.ok("the game insists on its star: left alone", W.stars == 1, W.stars .. " star")
end)

rule("paying the witness", function()
  street()
  T.press("Pay the witness ($100)")
  T.ok("nobody is calling", T.told("nobody is calling the police") and paid() == 0, T.notices())
  local a = person("witness", 30) deed(1) T.mark()
  T.press("Pay the witness ($100)")
  T.ok("from afar: no", T.told("walk up to the witness") and paid() == 0, T.notices())
  a.at.x = W.at.x + 3 T.purse(99) T.mark() T.press("Pay the witness ($100)")
  T.ok("with $99: no", T.told("you have no $100") and T.purse() == 99 and marked() == "witness", T.notices())
  T.purse(5000) T.mark() T.key("Pay the witness")
  T.ok("the key pays: $100, a thank-you, no call", paid() == 100 and W.said == "witness thanks" and T.says("Witness") == "none" and W.stars == 0, "$" .. paid() .. ", " .. T.notices()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 100 and e.kind == "dark", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
end)

rule("blood on you", function()
  street()
  local cop = officer(10)
  local function blood(n) T.emit("body", {blood = n}) T.wait(60) end
  blood(40) tick(2)
  T.ok("a little blood: nobody looks", not T.told("stares"), T.notices())
  blood(60) tick()
  T.ok("an officer stares", T.told("stares at the blood"), T.notices())
  T.get("seenBy").since = vh.ticks() - 8000 tick()
  T.ok("eight seconds: no star yet", W.stars == 0, W.stars .. " stars")
  T.get("seenBy").since = vh.ticks() - 9100 tick()
  T.ok("nine seconds: a star", W.stars == 1, W.stars .. " star")
  W.stars = 0 forget() T.mark() blood(60) tick() T.get("seenBy").since, T.get("seenBy").at = vh.ticks() - 8500, vh.ticks() - 5000 cop.at.x = W.at.x + 20 tick()
  T.ok("20 m away he only watches: the time stands", W.stars == 0 and T.get("seenBy") ~= nil and vh.ticks() - T.get("seenBy").since < 5000, W.stars .. " star") cop.at.x = W.at.x + 10
  W.stars = 0 forget() T.mark() blood(60) tick() cop.blind = true tick()
  T.ok("out of sight: they lose interest", W.stars == 0 and T.told("lost interest"), T.notices())
  cop.blind = nil forget() T.mark() blood(60) W.car = {name = "your car"} tick(2)
  T.ok("in a car nobody sees it", not T.told("stares"), T.notices())
  W.car = nil T.toggle("Blood makes officers curious", false) blood(60) tick(2)
  T.ok("switched off", not T.told("stares"), T.notices())
end)

-- ---------------------------------------------------------------------------------------------------- measuring, tests, the end
-- the game makes three stars of one when an officer looks on (2026-12-22): the street does the same here
rule("one star stays one", function()
  street({eager = true})
  local star = T.need("star")
  star("a test")
  T.ok("one star is meant and one comes", W.stars == 1 and W.most == 1, W.stars .. " stars, most possible " .. W.most)
  T.wait(2650)
  T.ok("a moment later the game may give more again", W.most == 5 and W.stars == 1, "most possible " .. W.most)
  W.stars = 2 star("a test")
  T.ok("with stars already up nothing is held", W.most == 5, "most possible " .. W.most)
  W.stars, W.most = 0, 0 star("a test")
  T.ok("never wanted stays never wanted", W.stars == 0 and W.most == 0, "most possible " .. W.most)
  W.most = 5 star("a test") W.most = 0 T.wait(2650)
  T.ok("set by somebody else meanwhile: left alone", W.most == 0, "most possible " .. W.most)
end)

rule("measuring only watches", function()
  street()
  T.press("Test: one arrest order")
  T.ok("the order needs Measure", T.told("switch Measure on first"), T.notices())
  local cop = officer(20)
  T.fake("LAW::GET_WANTED_SCORE", 0) T.fake("_UNNAMED::_0xC6083B9EAAA46238", -1) T.fake("MISC::_0x6CD3654A4EA32D06", 0) T.fake("_UNNAMED::_0xD12B57E626BBC4B2", 0)
  T.fake("LAW::ARE_WITNESSES_ACTIVE", false) T.fake("TASK::IS_PED_BEING_ARRESTED", 0)
  local thug = person("thug", 25, {melee = true, score = 5, incident = 7})
  W.cars = {{name = "ambulance", model = "ambulance"}, {name = "coupe", model = "coupe"}}
  T.toggle("Measure (the mod only watches)", true)
  local function second(times) for _ = 1, times or 1 do T.get("gauge", "=measure").next = 0 tick() end end
  second(7)
  T.ok("it counts the crime near the officer", T.says("Crimes among people") == "1, 1 near an officer" and T.says("Do officers step in") == "officers went after 0 of 1", T.says("Crimes among people") .. "; " .. T.says("Do officers step in"))
  cop.fights = thug second()
  T.ok("the game's officer steps in: seen", T.says("Do officers step in") == "officers went after 1 of 1", T.says("Do officers step in"))
  T.ok("the ambulance is seen, once", T.says("Service vehicles seen") == "1", T.says("Service vehicles seen"))
  drive(50) W.stars = 1 second(3)
  T.ok("the mod itself does nothing", #W.did == 0 and W.stars == 1 and not stopped(), all())
  W.car, W.stars = nil, 0
  T.press("Test: one arrest order") second()
  local n, args = did("TASK_ARREST_PED", "officer")
  T.ok("but for the one order", n == 1 and args[2].name == "thug", all())
  T.toggle("Measure (the mod only watches)", false)
  T.ok("the result is in the log", logged("1 people committed a crime, 1 near an officer, 1 with a score, 1 with an incident, 1 with officers after them") and logged("RESULT you at 1 unarmed: 3 s"), tostring(W.logs[#W.logs]))
  T.ok("the rows say off", T.says("Running") == "off" and T.says("Do officers step in") == "not measuring", T.says("Running"))
end)

rule("the test buttons", function()
  street()
  T.press("Test: pull me over now")
  T.ok("on foot: sit in a car first", T.told("sit in a car first") and not stopped(), T.notices())
  drive(0) T.press("Test: pull me over now")
  T.ok("without an officer it runs by itself", stopped() and through() and paid() == 150, "$" .. paid())
  W.car = nil T.mark() T.press("Test: the nearest person is a criminal")
  T.ok("nobody there", T.told("no officer or nobody near you"), T.notices())
  officer(20) person("somebody", 10) T.press("Test: the nearest person is a criminal")
  T.ok("the nearest person becomes a case", T.says("Criminal") == "a test", T.says("Criminal"))
  T.mark() T.press("Test: the nearest person is a criminal")
  T.ok("one at a time", T.told("one case at a time"), T.notices())
end)

rule("switched off, dead or loaded in the middle", function()
  street()
  local stops = T.need("running", "@better-life/main.lua")["police-supremacy"].stops
  local cop, thug = officer(40), person("thug", 45)
  drive(36) tick(2) T.set("case", {ped = as(thug), cop = as(cop), what = "a fight", state = "chase"}) W.did = {}
  for _, fn in ipairs(stops) do fn() end
  T.ok("off: both officers go back to work", did("TASK_WANDER_STANDARD", "officer") == 2 and did("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "officer") == 2, all())
  forget() W.car, cop.gone = nil, true deed(1)
  T.ok("somebody calls", T.says("Witness") ~= "none" and W.stars == 0, T.says("Witness"))
  for _, fn in ipairs(stops) do fn() end
  T.ok("off during the call: the game gets its star back", W.stars == 1 and not marked(), W.stars .. " star")
  W.stars, cop.gone = 0, nil forget() drive(36) tick(2) W.dead = true tick()
  T.ok("dead: the stop is called off", not stopped() and paid() == 0, T.says("Traffic stop"))
  W.dead = nil forget() drive(36) tick(2) W.car = nil T.emit("player_spawned", {}) T.wait(60)
  T.ok("a new start: nothing is left of the old one", not stopped() and T.says("Criminal") == "none" and T.says("Witness") == "none", T.says("Traffic stop"))
end)

-- ---------------------------------------------------------------------------------------------------- the record
local clock
local function days()                                         -- a clock of the test's own, so that days pass at once
  clock = {d = 1, h = 12}
  T.fake("CLOCK::GET_CLOCK_YEAR", 2030) T.fake("CLOCK::GET_CLOCK_MONTH", 4)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return clock.d end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return clock.h end)
end
local function next_day(by) clock.d = clock.d + (by or 1) T.need("book").tick(true) end
local function tone(v, stays)                                 -- 1 relaxed, 2 serious, 3 strict; how long entries stay by itself
  local cfg = T.need("cfg") local a, b = cfg.tone, cfg.stays
  T.later(function() cfg.tone, cfg.stays = a, b end)
  cfg.tone, cfg.stays = v, stays or 1
end
local function stopFor(speed) T.set("calmUntil", 0) T.set("checkedCar", nil) T.set("lastSpeed", 0) drive(speed) tick(2) return through() end

rule("the record: what, where, who, and it gets dearer", function()
  street() days() officer(40)
  local book = T.need("book")
  stopFor(36)
  local e = book.list[1]
  T.ok("one entry with day, place, officer and state", #book.list == 1 and e.what == "speeding" and e.grade == 1 and e.seen == "officer" and e.state == "paid" and e.fine == 150 and tostring(e.who):find("^Officer ") ~= nil and #e.area > 0, tostring(e.who) .. ", " .. e.area)
  local n, o = T.sent("offence")
  T.ok("the others hear of it, with all fields", n == 1 and o.id == e.id and o.from == "police-supremacy" and o.grade == 1 and o.evidence == 70 and o.fine == 150 and o.day == e.day, n .. " offence")
  local sum = {150} for i = 2, 6 do T.purse(5000) stopFor(36) sum[i] = paid() end
  T.ok("the same again: a quarter dearer each time, at most double", table.concat(sum, " ") == "150 187 225 262 300 300", table.concat(sum, " "))
  local _, r = T.sent("record")
  T.ok("record: six, none open", r and r.count == 6 and r.open == 0 and r.warrant == false and r.probation == nil and #r.last == 6 and r.last[1].what == "speeding", r and r.count)
  T.mark() T.emit("record_ask", {}) T.wait(60)
  T.ok("asked: it answers", T.sent("record") >= 1, T.sent("record"))
  T.value("cost of six times speeding", 150 + 187 + 225 + 262 + 300 + 300)
end)

rule("a fine another part saw is asked for once, and a stolen car is looked for", function()
  street() days() T.purse(1000)
  local book = T.need("book")
  T.emit("offence", {id = "c1", from = "outdoors", what = "fishing without a licence", grade = 1, seen = "officer", fine = 80}) T.wait(100)
  local e = book.find("c1")
  T.ok("nobody had asked: it is paid here", e and e.state == "paid" and e.due == 0 and vh.cash() == 920, "$" .. vh.cash())
  T.emit("offence", {id = "c2", from = "traffic-law", what = "a red light", grade = 1, seen = "camera", fine = 80, due = 0, paid = 80}) T.wait(100)
  T.ok("asked for already: not a second time", vh.cash() == 920 and book.find("c2").state == "paid", "$" .. vh.cash())
  T.emit("offence", {id = "c1", from = "outdoors", what = "fishing without a licence", grade = 1, seen = "officer", fine = 80}) T.wait(100)
  T.ok("told twice: paid once", vh.cash() == 920, "$" .. vh.cash())
  T.set("thefts", {}) T.later(function() T.set("thefts", {}) end) T.mark()
  T.emit("car_theft", {id = "car:1", name = "A Buffalo", area = "Ocean Beach"}) T.emit("car_theft", {id = "car:1", name = "A Buffalo"}) T.wait(1100)
  local n, m = T.sent("mail")
  T.ok("written down once, with a letter", n == 1 and m.text:find("Ocean Beach", 1, true) ~= nil and T.sent("car_theft_over") == 0, n .. " letters")
  clock.d = clock.d + 3 T.wait(1100) local k, v = T.sent("car_theft_over")
  T.ok("three days later at most: found or not", k == 1 and v.id == "car:1" and type(v.found) == "boolean" and #T.need("thefts") == 0, k .. " answers")
end)

rule("more police: the town meeting wanted it", function()
  street() days()
  local past, today = T.need("past"), T.need("S").day()
  T.mark() T.emit("town_rule_ask", {}) T.wait(60) local n, v = T.sent("town_rule_obey")
  T.ok("this part keeps the rule, so it can be voted on", n == 1 and v.ids[1] == "patrols", n)
  local before = past().checks
  T.emit("town_rule", {id = "patrols", till = today + 3}) T.wait(60) T.ok("twice as many checks", past().checks == before * 2, past().checks)
  clock.d = clock.d + 4 T.ok("until its last day", past().checks == before, past().checks)
  T.emit("town_rule", {id = "patrols", till = today + 30}) T.emit("town_rule", {}) T.wait(60) T.ok("or until another rule holds", past().checks == before, past().checks)
end)

rule("the record forgets", function()
  street() days() tone(2)
  local book = T.need("book")
  book.add{what = "small", grade = 1} book.add{what = "middle", grade = 2} book.add{what = "severe", grade = 3, state = "open"} book.add{what = "waits", grade = 1, state = "court"}
  local function left() local o = {} for _, e in ipairs(book.list) do o[#o + 1] = e.what end table.sort(o) return table.concat(o, " ") end
  next_day(6) T.ok("six days: all there", left() == "middle severe small waits", left())
  next_day() T.ok("seven days: the small one is gone", left() == "middle severe waits", left())
  next_day(12) T.ok("19 days: the middle one is there", left() == "middle severe waits", left())
  next_day() T.ok("20 days: gone. A severe one and what waits for the court stay", left() == "severe waits", left())
  T.emit("verdict", {id = book.list[1].id, result = "fine", sum = 100}) T.wait(60)
  T.ok("a verdict closes it", book.list[1].state == "closed", book.list[1].state)
  next_day() T.ok("then it goes as well", left() == "severe", left())
end)

rule("not paid: two reminders, a warrant, an arrest", function()
  street() days() officer(40)
  local book = T.need("book")
  T.purse(50) stopFor(36)
  T.ok("$50 of $150 paid: $100 open", book.due() == 100 and book.list[1].state == "open" and T.says("You owe the police") == "$100" and T.told("you still owe $100"), T.notices())
  T.mark() next_day()
  local n, m = T.sent("mail") T.ok("the first reminder by mail", n == 1 and m.subject == "First reminder" and not book.book.warrant, m and m.subject)
  book.tick(true) T.ok("once a day", T.sent("mail") == 1, T.sent("mail"))
  next_day() n, m = T.sent("mail") T.ok("the second one a day later", n == 2 and m.subject == "Second reminder" and not book.book.warrant, m and m.subject)
  next_day() n, m = T.sent("mail") T.ok("both ignored: a warrant", n == 3 and m.subject == "Warrant" and T.says("Warrant"):find("^yes") ~= nil, T.says("Warrant"))
  T.wait(100) T.emit("docs_ask", {}) T.wait(60)
  local _, d = T.sent("docs") local words = "" for _, it in ipairs(d.list[1].items) do words = words .. (it.text or "") .. ";" end
  T.ok("the paper says so and has the button", words:find("There is a warrant", 1, true) ~= nil and words:find("Pay what you owe", 1, true) ~= nil, words:sub(1, 200))
  T.purse(5000) T.mark() stopFor(36)
  T.ok("you sit in the car: out of it first, nothing is asked before", T.told("out of the car") and paid() == 0, T.notices()) T.wait(700)
  T.ok("the next stop ends in an arrest: $750 fine is not asked, $500 and what is owed", T.told("there is a warrant for you") and T.told("gave yourself up. Fine: $600") and paid() == 600, "$" .. paid() .. ", " .. T.notices())
  T.ok("and the warrant is gone", not book.book.warrant and book.due() == 0, T.says("Warrant"))
  local told, x = T.sent("record_set") T.ok("the court hears that the old fine is paid with it", told >= 1 and x.state == "paid" and x.due == 0, told)
  T.purse(50) book.clear() stopFor(36) for _ = 1, 3 do next_day() end
  T.purse(5000) T.mark() T.emit("doc_do", {from = "police-supremacy", id = "record", act = "pay"}) T.wait(60)
  T.ok("paid on the phone: no debt, no warrant", paid() == 100 and book.due() == 0 and not book.book.warrant and T.told("The warrant is gone"), T.notices())
end)

rule("fines, and Economy that comes and goes", function()
  local function eco(owe, parts) T.emit("economy", {owe = owe, parts = parts, papers = {licence = true, registered = true, insured = true}}) T.wait(60) end
  local function gone() T.set("economyAt", -99999) end
  street() days() officer(40)
  local book = T.need("book")
  local function later() T.set("billedAt", -99999) end      -- ten seconds after the bill
  -- in instalments: nothing is owed at once, and nothing is paid
  T.purse(5000) eco(0) T.mark() stopFor(36)
  T.ok("with Economy the fine is a bill", T.sent("bill") == 1 and book.due() > 0 and paid() == 0, "$" .. book.due())
  local due = book.due() book.set{warrant = true} later() T.mark() eco(0, due)
  T.ok("agreed on instalments: the fine is not paid, and the warrant stays", book.due() == due and book.book.warrant == true and T.sent("record_set") == 0, "$" .. book.due())
  eco(0) T.ok("the last instalment is paid: so is the fine, and the warrant goes", book.due() == 0 and not book.book.warrant and T.told("The warrant is gone"), T.notices())
  -- a bill at the bank, Economy off, paid to the police: the bill falls away
  book.clear() eco(0) stopFor(36) due = book.due() local id = book.list[1].id gone() T.purse(5000) T.mark() T.need("payUpAll")()
  T.ok("Economy is off: paid to the police", 5000 - T.purse() == due and book.due() == 0, "$" .. T.purse())
  later() T.mark() eco(due) local k, d = T.sent("bill_drop") T.ok("Economy is back: its bill falls away, once", k == 1 and d.offence == id, tostring(d and d.offence))
  T.mark() eco(due) T.ok("not a second time", T.sent("bill_drop") == 0)
  -- a fine without Economy that the wallet did not hold: no bill, so "no bills" does not pay it
  book.clear() gone() T.purse(50) stopFor(36) due = book.due() T.ok("not all of it was in the wallet", due > 0) later() T.mark() eco(0)
  T.ok("Economy knows of no bill: the fine stays", book.due() == due and T.sent("record_set") == 0, "$" .. book.due())
  T.purse(5000) T.need("payUpAll")() T.ok("and can be paid to the police", book.due() == 0 and 5000 - T.purse() == due, "$" .. T.purse())
  gone()
end)

rule("what an arrest settles", function()
  street() days() officer(40)
  local book = T.need("book")
  T.purse(50) stopFor(36) T.ok("$100 open", book.due() == 100, "$" .. book.due())
  T.purse(5000) book.set{warrant = true} T.emit("record_set", {warrant = false, arrest = true}) T.wait(60)
  T.ok("arrested by Traffic stop: what you owed goes with it", book.due() == 0 and paid() == 100 and not book.book.warrant and T.told("is settled with it, $100"), "$" .. paid() .. ", " .. T.notices())
  T.need("aft").last = {ids = {}, at = vh.ticks()} book.set{warrant = true} T.emit("arrest_served", {from = "prison"}) T.wait(60)
  T.ok("the game arrested you and you serve: no warrant is left of it", not book.book.warrant and T.need("aft").last == nil and paid() == 100)
  local function serve(court)                     -- a robbery and a killing, and a short sentence after the arrest
    book.clear() T.set("courtAt", court and vh.ticks() or -99999) T.mark()
    local a = T.need("offend")("a robbery", {grade = 3, state = "open"}) local b = T.need("offend")("killing somebody", {grade = 3, state = "open", keys = {"violence"}})
    T.need("aft").last = {ids = {[a.id] = true, [b.id] = true}, at = vh.ticks()} T.emit("arrest_served", {from = "prison"}) T.wait(60)
    return a, b
  end
  local a, b = serve(true)
  T.ok("a killing is not settled with three minutes: it goes before the court", b.state == "open" and a.state == "closed" and a.part == b.id and #book.book.convictions == 0 and T.told("still goes before the court"), b.state .. ", " .. T.notices())
  a, b = serve(false) T.ok("without a court it is, or nobody would ever decide it", b.state == "closed" and #book.book.convictions == 1, b.state .. ", " .. #book.book.convictions .. " convictions")
  book.clear() book.book.seen = T.need("S").day() - 2000 book.convict{id = "fresh", what = "speeding", grade = 1} book.tick(false)
  T.ok("the clock leapt over years: a conviction of today loses no day by it", #book.book.convictions == 1 and book.book.convictions[1].gone == 0, #book.book.convictions)
  T.mark() T.need("offend")("killing an officer", {grade = 3, state = "open", worst = true}) T.wait(20) local _, o = T.sent("offence")
  T.ok("the court hears that it is one of the worst", o and o.worst == true) book.say() T.wait(20) local _, r = T.sent("record") T.ok("also in the list of what waits", r and r.waiting[1].worst == true)
  book.clear() T.set("courtAt", -99999)
end)

T.case("the record after a load, and what others say", function()
  street() days()
  local book = T.need("book")
  local old = book.book.no
  T.emit("offence", {id = "t:1", from = "traffic-law", what = "speeding, a camera", grade = 1, seen = "camera", evidence = 60, fine = 90, area = "Ocean Beach", day = T.need("S").day()}) T.emit("offence", {id = "t:1", from = "traffic-law", what = "speeding, a camera", grade = 1}) T.wait(60)
  T.ok("an offence of another mod is kept, once", #book.list == 1 and book.list[1].area == "Ocean Beach" and book.list[1].from == "traffic-law", #book.list)
  T.emit("offence", {from = "x", what = 7}) T.emit("offence", "rubbish") T.emit("record_set", "rubbish") T.wait(60) T.ok("rubbish is left out", #book.list == 1, #book.list)
  T.emit("record_set", {id = "t:1", state = "court"}) T.emit("record_set", {probation = 4}) T.emit("record_set", {warrant = true}) T.wait(60)
  T.ok("the court sets state, probation and a warrant", book.list[1].state == "court" and book.probation() == 4 and book.book.warrant == true, T.says("On probation"))
  book.tick(false) book.save()                     -- a day of the game never begins without a look at the book
  local again = load(vh.read_file("better-life/parts/police-supremacy/record.lua") or vh.read_file("parts/police-supremacy/record.lua") or "", "=record2")
  if again then
    local two = again()(T.need("_ENV").vh, "police-supremacy", {day = T.need("S").day, area = function() return "x" end, who = book.who})
    T.ok("read again from the store: the same", #two.list == 1 and two.list[1].id == "t:1" and two.list[1].state == "court" and two.probation() == 4 and two.book.warrant == true, #two.list)
  else T.skip("read again from the store", "the file cannot be read here") end
  clock.d = 1 book.book.seen = T.need("S").day() + 5 book.list[1].day = T.need("S").day() + 5 book.tick(true)
  T.ok("an older save: nothing lies in the future", book.list[1].day == T.need("S").day(), book.list[1].day)
  book.set{warrant = false}                       -- or the stop below ends in an arrest, and its fine falls into the next case
  W.mission = true T.toggle("Also in missions", true) officer(40) drive(36) tick(2) through()
  T.ok("what the story makes you do is not in the record", #book.list == 1, #book.list)
  T.value("entries ever", old)
end)

-- 1.0.1: what was found by reading on 2026-12-24
local function state(id) local e = T.need("book").find(id) return e and e.state or "gone" end
local function deeds(times) for _ = 1, times or 1 do T.set("nextDeeds", 0) tick() end end
rule("giving up closes only this pursuit", function()
  street() days() officer(15)
  local book = T.need("book")
  T.emit("offence", {id = "old", from = "big-jobs", what = "Robbery: a shop", grade = 3, seen = "camera", fine = 2500}) T.emit("offence", {id = "older", from = "street-life", what = "a stolen car", grade = 2}) T.till(1500, function() return T.need("fresh").old and T.need("fresh").older end)
  for id, at in pairs(T.need("fresh")) do T.need("fresh")[id] = at - 60000 end
  W.stars = 1 T.set("levelWas", 1) tick(1)
  T.emit("offence", {id = "now", from = "street-life", what = "a broken window", grade = 2}) T.emit("offence", {id = "heavy", from = "big-jobs", what = "Robbery: a bank", grade = 3}) T.wait(60)
  T.mark() tick(12)
  T.ok("given up", W.stars == 0 and T.told("gave yourself up"), T.notices())
  T.ok("the matter of this pursuit is closed", state("now") == "closed", state("now"))
  T.ok("an older robbery and an older theft stay open", state("old") == "open" and state("older") == "open", state("old") .. ", " .. state("older"))
  T.ok("a severe one is not paid off with a fine", state("heavy") == "open", state("heavy"))
  local _, g = T.sent("licence_set") T.ok("a robbery in it costs the gun permit", g and g.kind == "gun" and g.suspend == 5, g and g.suspend)
end)

rule("without a court every matter can be settled", function()
  street() days() T.wait(1500) forget()              -- the end of the surrender before this
  local book = T.need("book")
  T.emit("offence", {id = "a", from = "street-life", what = "a stolen car", grade = 2}) T.emit("offence", {id = "b", from = "big-jobs", what = "Robbery: a shop", grade = 3, fine = 2500}) T.wait(60)
  book.add{id = "c", what = "left behind by the court", grade = 2, state = "court"}
  next_day() T.need("ordersOut")()
  T.ok("the court is there: it takes them", book.due() == 0 and book.open() == 3, book.due() .. ", " .. book.open() .. " open")
  T.set("courtAt", -99999) T.set("startedAt", -99999) T.mark() T.need("ordersOut")()
  T.ok("no court: each gets a sum, also one that was waiting for it", book.find("a").due == 600 and book.find("b").due == 2500 and book.find("c").due == 600 and book.find("c").state == "open", book.due())
  T.ok("with a letter each", T.sent("mail") == 3 and T.told("a penalty order of"), T.sent("mail"))
  T.need("ordersOut")() T.ok("once", book.due() == 3700, book.due())
  T.purse(5000) T.need("payUpAll")() T.ok("paid: nothing is open", book.open() == 0 and T.purse() == 1300, book.open())
  book.clear() T.emit("economy", {owe = 5}) T.wait(60) T.emit("offence", {id = "d", from = "street-life", what = "a stolen car", grade = 2}) T.wait(60) next_day() T.mark() T.need("ordersOut")()
  local _, b = T.sent("bill") T.ok("with Economy a bill that names the matter", b and b.amount == 600 and b.offence == "d", b and b.offence)
  T.emit("record_set", {id = "d", state = "paid"}) T.wait(60) T.ok("and paid there it is done", book.open() == 0, book.open())
  T.set("economyAt", -99999) book.clear()
  local worst = 0
  for i = 1, 200 do
    if i <= 180 and i % 7 == 0 then book.add{what = "matter " .. i, grade = i % 3 + 1, state = "open"} end
    next_day() T.need("ordersOut")() T.purse(1e6) if book.due() > 0 then T.need("payUpAll")() end
    worst = math.max(worst, book.open())
  end
  T.ok("200 days: nothing that cannot be closed", book.open() == 0 and #book.list == 0 and worst <= 1, book.open() .. " open, " .. #book.list .. " left")
end)

rule("violence is in the record as what it was", function()
  street() days()
  local book = T.need("book")
  local cop, man = officer(30, {blind = true}), person("a man", 10)
  deeds(2) T.ok("nothing done, nothing written", #book.list == 0, #book.list)
  man.hurt = true deeds(2)
  T.ok("hurt, and nobody saw it: not in the record", #book.list == 0, #book.list)
  W.stars = 1 T.set("levelWas", 1) deeds()
  local e = book.list[1]
  T.ok("with stars it is", #book.list == 1 and e.what == "hurting somebody" and e.grade == 2 and e.state == "open", e and e.what)
  T.mark() man.dead = true deeds(2)
  T.ok("he dies: the same matter, worse", #book.list == 1 and book.list[1] == e and e.what == "killing somebody" and e.grade == 3, e.what .. ", " .. #book.list)
  local n, o = T.sent("offence") T.ok("the court hears it", n >= 1 and o.id == e.id and o.grade == 3 and o.violent == true, n)
  cop.hurt = true deeds(2) T.ok("one matter for a pursuit", #book.list == 1, #book.list)
  forget() W.stars = 1 T.set("levelWas", 1) local old = person("hurt before", 12, {hurt = true}) deeds(2)
  T.ok("somebody hurt long ago does not count again", #book.list == 0, #book.list)
  forget() W.stars = 1 T.set("levelWas", 1) W.car = {name = "your car"} person("run over", 14) deeds() W.people[#W.people].hurt = true deeds(2)
  T.ok("run over: a driving offence, not this", #book.list == 0, book.list[1] and book.list[1].what) W.car = nil
  forget() W.stars, W.mission = 1, true T.toggle("Also in missions", true) person("in a mission", 9) deeds() W.people[#W.people].hurt = true deeds(2)
  T.ok("never in a mission", #book.list == 0, #book.list) W.mission = false
  forget() W.stars = 0 local seer = officer(20) local victim = person("in front of an officer", 8) deeds() victim.hurt = true deeds()
  T.ok("an officer who sees it is enough", #book.list == 1 and book.list[1].what == "hurting somebody", #book.list)
end)

rule("a verdict is remembered", function()
  street() days() tone(2)
  local book = T.need("book")
  book.add{id = "r", what = "Robbery: a shop", grade = 3, state = "court"} book.add{id = "s", what = "a stolen car", grade = 2, state = "court"}
  T.emit("verdict", {from = "court", id = "s", result = "free", days = 0}) T.wait(60) T.ok("not guilty: clean", book.convicted() == nil and book.open() == 1)
  T.emit("verdict", {from = "court", id = "r", result = "fine", grade = 3}) T.emit("verdict", {from = "court", id = "r", result = "probation", days = 6, grade = 3}) T.mark() T.wait(60)
  T.emit("record_ask", {}) T.wait(60)
  local _, v = T.sent("record")
  T.ok("guilty: told apart from what is open, once", v.open == 0 and v.convicted and v.convicted.what == "Robbery: a shop" and v.convicted.days == 30 and v.convicted.violent and #book.book.convictions == 1, v.convicted and v.convicted.days)
  T.ok("the page says it", T.says("Found guilty of"):find("30 more days", 1, true) ~= nil, T.says("Found guilty of"))
  T.ok("probation: the clock stands", v.probation == 6) next_day(6) T.ok("six days later still 30", book.convicted().days == 30, book.convicted().days)
  next_day(29) T.ok("29 days later: one more", book.convicted() and book.convicted().days == 1, book.convicted() and book.convicted().days)
  book.convict{id = "small", what = "speeding", grade = 1} T.ok("a small one does not hide it", book.convicted().grade == 3, book.convicted().grade)
  next_day() T.ok("then clean: a small matter is never a conviction", book.convicted() == nil and #book.book.convictions == 1) next_day(6) T.ok("and it goes as well", #book.book.convictions == 0, #book.book.convictions)
end)

-- ---------------------------------------------------------------------------------------------------- the register
local function register(t, stays)                              -- a street, days that pass, an empty register, no dice
  street() days() tone(t or 2, stays) forget()
  local reg, luck = T.need("reg"), {100}
  T.set("roll", function(n) local v = luck[1] if #luck > 1 then table.remove(luck, 1) end return math.max(1, math.min(n, v)) end, "=register")
  T.later(function() T.set("roll", function(n) return math.random(n) end, "=register") reg.vouches, reg.closed = nil, {} T.set("talking", false, "=register") end)
  reg.vouches, reg.closed = nil, {}
  T.set("courtAt", -99999)
  T.purse(100000)
  T.need("book").tick(true) reg.reg() reg.tick()
  T.mark()
  return reg, T.need("book"), luck
end
local function pass(n) for _ = 1, n or 1 do clock.d = clock.d + 1 T.need("book").tick(true) T.need("reg").tick() end end
local function way(reg, id, act) for _, w in ipairs(reg.ways(id)) do if w.act == act then return w end end end
local function sent(name) T.wait(60) local _, v = T.sent(name) return v end

rule("three levels, and how long each stays", function()
  for t, want in ipairs({{4, 6, 15}, {7, 12, 30}, {14, 24, 60}}) do
    local reg, book = register(t)
    for g = 1, 3 do book.convict{id = "g" .. g, what = "matter " .. g, grade = g} end
    local got = {} for g = 1, 3 do got[g] = book.left(book.conviction("g" .. g)) end
    T.ok(reg.tone() .. ": days of a small matter, an offence, a crime", table.concat(got, " ") == table.concat(want, " "), table.concat(got, " "))
    T.ok("the small one is a record, never a conviction", reg.find("g1").level == "record" and reg.find("g2").level == "conviction" and reg.find("g3").level == "conviction")
  end
  local reg, book = register(1, 5) book.convict{id = "x", what = "a brawl", grade = 2} book.convict{id = "y", what = "speeding", grade = 1}
  T.ok("for ever: no end, but a small matter still goes", book.left(book.conviction("x")) == nil and book.left(book.conviction("y")) == 14 and way(reg, "x", "pardon") ~= nil, book.left(book.conviction("y")))
  register(1, 3) book.convict{id = "x", what = "a brawl", grade = 2} T.ok("chosen by itself, whatever the tone", book.left(book.conviction("x")) == 12)
  register(2) book.convict{id = "w", what = "killing an officer", grade = 3, worst = true} pass(200) T.ok("the worst has no end, after 200 days either", book.conviction("w") ~= nil and book.left(book.conviction("w")) == nil)
end)

rule("a new matter stops the clocks", function()
  local reg, book = register(2) book.convict{id = "c", what = "a stolen car", grade = 2}
  pass(5) T.ok("five days gone", book.left(book.conviction("c")) == 7) local e = book.add{what = "threatening somebody", grade = 2, state = "court"}
  pass(5) T.ok("nothing goes while something is open", book.left(book.conviction("c")) == 7 and reg.find("c").state == "stopped" and reg.reg().clean == 0, book.left(book.conviction("c")))
  e.state = "closed" pass(7) T.ok("settled: it goes on, to the end", book.conviction("c") == nil and reg.reg().clean == 7, reg.reg().clean)
  local v = sent("register_changed") T.ok("it is told, with the reason", v and v.id == "c" and v.to == "gone" and v.why == "its time is over", v and v.why)
  T.ok("and by letter", (select(2, T.sent("mail"))).subject == "Out of the register")
end)

rule("one pursuit is one matter", function()
  local _, book = register(2) T.set("fresh", {}) T.set("chaseFrom", vh.ticks())
  local offend = T.need("offend")
  local a = offend("ramming", {grade = 2, state = "open"}) local b = offend("robbery of a shop", {grade = 3, state = "open"}) local c = offend("shooting at somebody", {grade = 3, state = "open", gun = true}) offend("speeding", {grade = 1})
  T.mark() local top = T.need("oneMatter")(T.need("ofChase")())
  T.ok("the worst charge stays, two went into it", top and (top.id == b.id or top.id == c.id) and top.also == 2 and top.gun == true and book.open() == 1, book.open())
  T.ok("the court hears that the others are settled", (T.sent("record_set")) == 2, T.sent("record_set"))
  T.ok("the small one stays by itself", book.list[1].what == "speeding" and not book.list[1].part)
  T.emit("verdict", {from = "court", id = top.id, result = "jail", grade = 3}) T.wait(60) T.ok("one verdict, one conviction", #book.book.convictions == 1 and book.open() == 0) T.ok("nothing happened to the first one", a.part == top.id)
end)

rule("self-defence: stay, and it is a note", function()
  local reg, book = register(2) T.need("cfg").missions = false
  T.keep(T.need("cfg")) T.need("cfg").fists = false              -- the other rule, below, asks for nothing at all
  local function fight() W.people = {} local cop, thug = officer(20), person("thug", 8) T.set("watched", {}) T.set("deed", nil) T.set("charged", nil) T.set("nextDeeds", 0) return cop, thug end
  local function look(n) for _ = 1, n or 1 do T.set("people", {}) T.set("nextDeeds", 0) tick(1) T.wait(60) end end
  local _, thug = fight() T.set("firedAt", -99999) look(1) thug.fights = "me" look(2) thug.hurt = true look(2)
  local d = T.need("deed") T.ok("the mod knows who began", d ~= nil and d.own == true, tostring(d and d.own))
  if d then d.since = vh.ticks() - 21000 look(2) end
  T.ok("stayed for 20 seconds: a note, no matter", #book.list == 0 and #reg.reg().notes == 1 and reg.reg().notes[1].what == "defended yourself", #book.list .. " " .. #reg.reg().notes)
  register(2) _, thug = fight() look(2) thug.hurt = true look(3)
  T.ok("you began: a matter", #book.list == 1 and #reg.reg().notes == 0, #book.list .. " " .. #reg.reg().notes)
end)

local function brawl()                                       -- an officer 20 m away, somebody who begins it; and seconds go by
  local reg, book = register(2) T.need("cfg").missions = false
  W.people = {} local cop, thug = officer(20), person("thug", 6)
  T.need("defence").reset()
  T.set("watched", {}) T.set("deed", nil) T.set("charged", nil) T.set("nextDeeds", 0) T.set("done", {}) T.set("firedAt", -99999) T.set("lastShot", -99999)
  local function look(k) for _ = 1, k or 1 do T.set("nextDeeds", 0) tick(1) T.wait(60) end end
  look(1)
  return reg, book, cop, thug, look
end
rule("who attacks you is arrested", function()
  local _, _, cop, thug, look = brawl()
  thug.fights = "me" look(2)
  T.ok("threatening alone is no reason", did("TASK_ARREST_PED", "officer") == 0, all())
  thug.hits = true T.mark() look(2)
  T.ok("he hit you, an officer saw it", did("TASK_ARREST_PED", "officer") > 0 and T.told("whoever attacked you"), T.notices() .. " | " .. all())
  _, _, cop, thug, look = brawl() cop.blind = true
  thug.fights, thug.hits = "me", true look(2)
  T.ok("no officer sees it: nothing", did("TASK_ARREST_PED", "officer") == 0, all())
  thug.fights, thug.runs, cop.blind = nil, true, false look(2)
  T.ok("he runs, and one sees him now", did("TASK_ARREST_PED", "officer") > 0, all())
  _, _, cop, thug, look = brawl() W.gun, W.aims = 1234, thug look(1) W.gun, W.aims = nil, nil
  thug.fights, thug.hits = "me", true look(2)
  T.ok("you aimed at him first: no arrest", did("TASK_ARREST_PED", "officer") == 0, all())
  T.toggle("Who attacks you is arrested", false) _, _, cop, thug, look = brawl() T.need("cfg").attackers = false
  thug.fights, thug.hits = "me", true look(2)
  T.ok("switched off", did("TASK_ARREST_PED", "officer") == 0, all())
  T.toggle("Who attacks you is arrested", true)
end)
rule("fists in self-defence are no deed", function()
  local reg, book, _, thug, look = brawl()
  thug.fights, thug.hits = "me", true look(1)
  thug.hurt, thug.health = true, 150 T.mark() look(1) thug.health = 120 look(2)
  T.ok("nothing is kept, not even for a note", T.need("deed") == nil and #book.list == 0 and #reg.reg().notes == 0, #book.list .. " " .. #reg.reg().notes)
  W.stars = 1 look(1)
  T.ok("the star goes", W.stars == 0 and T.told("Nothing against you"), W.stars .. " " .. T.notices())
  thug.health = 60 T.fakeVh("weapon", function() return 1234 end) look(1)
  T.ok("with a weapon it counts", T.need("deed") ~= nil or #book.list > 0)
  reg, book, _, thug, look = brawl() T.fakeVh("weapon", function() return vh.joaat("weapon_unarmed") end)
  thug.fights, thug.hits = "me", true look(1) thug.hurt, thug.health = true, 150 look(1)
  thug.fights, thug.runs = nil, true look(1) T.ok("he runs: still nothing", T.need("deed") == nil)
  thug.health = 90 look(1) T.ok("a blow for one who runs away counts", T.need("deed") ~= nil or #book.list > 0)
  reg, book, _, thug, look = brawl()
  thug.hurt, thug.health = true, 150 look(2)
  T.ok("you began: it counts", T.need("deed") ~= nil or #book.list > 0)
end)
rule("who began is known between two blows", function()
  local _, book, cop, thug, look = brawl()
  local function clean() return T.need("deed") == nil and #book.list == 0 end
  local w = T.need("watched")[tostring(as(thug))]
  T.wait(1200) thug.hits = true T.wait(600) T.set("nextDeeds", vh.ticks() + 400) T.wait(300) thug.hurt, thug.health = true, 150 look(2)
  T.ok("a blow and the answer within a second", w.began == true and clean(), tostring(w.began))
  _, book, cop, thug, look = brawl() T.set("watched", {}) thug.hits = true look(3) w = T.need("watched")[tostring(as(thug))]
  T.ok("a mark on you from long ago says nothing", w.old == true and not w.began)
  thug.fights = "me" look(2) T.ok("going for you again does", w.began == true) T.ok("and only a new hit is a reason for an arrest", not w.hit) W.health = 150 look(2) T.ok("there it is", w.hit == true)
  _, book, cop, thug, look = brawl() T.set("firedAt", vh.ticks()) thug.fights, thug.hits = "me", true look(2)
  T.ok("you had shot: they answer you", not T.need("watched")[tostring(as(thug))].began and did("TASK_ARREST_PED", "officer") == 0, all())
  _, book, cop, thug, look = brawl() W.robs = true look(1) T.wait(600) W.robs = nil thug.fights, thug.hits, thug.melee = "me", true, true look(3)
  T.ok("the driver you pulled out of the car is not arrested for it", not T.need("watched")[tostring(as(thug))].began and did("TASK_ARREST_PED", "officer") == 0, all())
  _, book, cop, thug, look = brawl() thug.hurt, thug.health = true, 150 look(1) thug.fights, thug.melee, W.stars = "me", true, 0 look(2)
  T.ok("nor somebody you hit, who only hits back", did("TASK_ARREST_PED", "officer") == 0, all())
end)
rule("which stars go, and which stay", function()
  local _, book, cop, thug, look
  local function fight(before) _, book, cop, thug, look = brawl() if before then before() end thug.fights, thug.hits = "me", true look(1) thug.hurt, thug.health = true, 150 end
  fight() look(1) W.eager = true W.stars = 3 look(1) T.ok("one that the game made three of goes", W.stars == 0 and T.told("Nothing against you"), W.stars)
  T.mark() W.stars = 1 look(1) T.ok("it comes again: gone, and nothing is said twice", W.stars == 0 and not T.told("Nothing against you"), W.stars .. " " .. T.notices())
  for _ = 1, 4 do W.stars = 1 look(1) end T.ok("the fifth time it is left alone", W.stars == 1 and logged("insists on the stars"), W.stars)
  W.stars = 0 fight(function() W.stars = 2 T.set("levelWas", 2) look(1) T.set("chaseFrom", vh.ticks() - 5000) end) look(2) T.ok("stars from before the fight stay", W.stars == 2 and T.need("deed") == nil, W.stars)
  W.stars = 0 fight(function() T.set("chaseFrom", nil) end) W.stars = 4 look(1) T.ok("four are not for a punch", W.stars == 4, W.stars)
  W.stars = 0 T.set("chaseFrom", nil) fight() T.need("offend")("a robbery", {grade = 3, state = "open"}) W.stars = 2 look(1) T.ok("something else was written down: they stay", W.stars == 2, W.stars)
  W.stars = 0 T.set("chaseFrom", nil) T.set("fresh", {}) fight() T.set("ownStar", vh.ticks()) W.stars = 1 look(1) T.ok("one of this mod stays", W.stars == 1, W.stars)
  T.set("ownStar", -99999) W.stars = 0 T.set("chaseFrom", nil) fight() look(1) W.car = {name = "your car", model = "a car", at = W.at} thug.health = 90 look(1) W.car = nil W.stars = 1 look(1)
  T.ok("run over with a car: it stays", W.stars == 1, W.stars)
  W.stars = 0 T.set("chaseFrom", nil) fight() look(1) W.car = {name = "your car", model = "a car", at = W.at} look(1) W.car = nil W.stars = 1 look(1)
  T.ok("only sat in the car for a moment: it goes", W.stars == 0, W.stars) W.stars = 0
end)
rule("the attacker: a second one, a second try, and an end that is not yours", function()
  local _, book, cop, thug, look = brawl()
  local two = person("second", 7) look(1) thug.fights, thug.hits, two.fights, two.hits = "me", true, "me", true look(1)
  local first = T.need("case") T.ok("one after the other", first ~= nil and first.w ~= nil)
  local other = first.ped.who == thug and two or thug
  first.state, first.release = "cuffed", 0 first.handed = true look(2) T.ok("then the second", T.need("case") ~= nil and T.need("case").ped.who == other, all())
  local c = T.need("case") c.till = 0 look(2) T.ok("he got away: tried once more", T.need("case") ~= nil and T.need("case") ~= c and T.need("case").w.tries == 2)
  T.need("case").till = 0 look(2) T.ok("not a third time", T.need("case") == nil)
  _, book, cop, thug, look = brawl() thug.fights, thug.hits = "me", true look(1) thug.hurt, thug.health = true, 150 look(1) thug.dead, thug.killer = true, cop look(1)
  T.ok("the officer shot them: not a killing of yours", T.need("deed") == nil and T.need("killed") == 0 and #book.list == 0, T.need("killed"))
  _, book, cop, thug, look = brawl() thug.fights, thug.hits = "me", true look(1) thug.hurt, thug.health = true, 150 look(1) thug.runs = true look(1) thug.fights = "me" thug.health = 120 look(1)
  T.ok("turned round and at it again: still defence", T.need("deed") == nil)
  _, book, cop, thug, look = brawl() thug.fights, thug.hits = "me", true look(2) T.need("case").asked, T.need("case").askedAt = true, vh.ticks() - 5000 T.need("case").state = "chase" thug.hurt, thug.health = true, 150 look(1)
  T.ok("somebody with the hands up: no defence", T.need("deed") ~= nil and not T.need("deed").own or #book.list == 1 and not book.list[1].own)
end)
rule("stay, and the stars wait", function()
  local reg, book, cop, thug, look = brawl() T.need("cfg").stay = true
  local function armed() reg, book, cop, thug, look = brawl() W.stars = 0 W.did = {} T.set("chaseFrom", nil) thug.fights, thug.hits = "me", true look(1) W.gun = 1234 thug.hurt, thug.health = true, 150 T.mark() end
  armed() W.stars = 3 look(1) T.ok("a weapon in defence: they wait", W.stars == 0 and T.told("Stay here") and T.need("deed").stars == 3 and #book.list == 0, W.stars .. " " .. T.notices())
  T.ok("and the officers let you be", did("CLEAR_PED_TASKS", "officer") > 0, all())
  T.need("deed").since = vh.ticks() - 21000 look(1) T.ok("stayed: a note, and no star", W.stars == 0 and #book.list == 0 and #reg.reg().notes == 1, W.stars)
  armed() W.stars = 2 look(1) local x = W.at.x W.at.x = x - 60 T.mark() look(1) W.at.x = x T.ok("left: they are back, and it is a matter", W.stars == 2 and #book.list == 1 and book.list[1].own == true and T.told("but you left"), W.stars .. " " .. #book.list)
  T.need("cfg").stay = false W.stars = 0 T.set("charged", nil) armed() W.stars = 2 look(1) T.ok("switched off: the stars stay", W.stars == 2, W.stars) T.need("cfg").stay = true
  W.stars = 0 T.set("charged", nil) armed() cop.gone = true look(1) W.stars, W.gun = 1, 1234 T.set("levelWas", 0) T.set("again", {}) look(1)
  local held = T.need("held") T.ok("no officer near: a witness calls", held ~= nil)
  if held then held.till = 0 T.mark() look(1) T.ok("who saw that they began", T.need("held") == nil and W.stars == 0 and T.told("caller saw") and #book.list == 0, W.stars .. " " .. T.notices()) end
  cop.gone = nil W.stars, W.gun = 0, nil
end)
rule("between two looks", function()
  local _, book, cop, thug, look = brawl()
  local def = T.need("defence") T.later(function() T.set("nextTick", 0) W.shoots, def.shot = nil, nil end)
  local function between(fn) T.set("nextTick", vh.ticks() + 5000) def.at = vh.ticks() fn() T.wait(260) end      -- the mod's own look is far off
  between(function() thug.fights, thug.hits = "me", true end)
  between(function() thug.hurt, thug.health = true, 150 end)
  look(1) T.ok("their blow and your answer in the same half second: they began", T.need("deed") == nil and #book.list == 0, #book.list)
  T.ok("no shot so far", T.need("firedAt") < 0, T.need("firedAt"))
  between(function() W.shoots = true end) W.shoots = nil
  T.ok("a single shot is noticed", vh.ticks() - T.need("firedAt") < 1500, vh.ticks() - T.need("firedAt"))
  def.shot, def.at = vh.ticks(), -99999 T.set("firedAt", -99999) W.shoots = true T.wait(260) W.shoots = nil
  T.ok("not while the mod keeps out of it", T.need("firedAt") < 0, T.need("firedAt"))
end)
-- The whole thing by itself: an officer, somebody who goes for you, and you hit back. The same lines run in the game with real people and
-- here with stand-ins that do what the game is expected to do. In the game it says for each step what became of it (value log):
--   who hit first, how you hit back, whether the game gave a star, after how many seconds it went, the arrest, the register.
-- Ends cleanly at every step: the two are gone, your health, gun, place and stars are as before.
T.case("you hit back beside an officer", function()
  local real, begun = not T.rehearsal, vh.ticks()
  local N, check = vh.native, real and T.game or T.ok
  local function stars() return N("PLAYER::GET_PLAYER_WANTED_LEVEL", ME) or 0 end
  if real then
    if vh.mission() ~= false then return T.skip("you hit back", "not in a mission") end
    if stars() > 0 or N("PED::IS_PED_ON_FOOT", ME) ~= true then return T.skip("you hit back", "only on foot and without stars") end
  end
  local cfg, book, reg, watched = T.need("cfg"), T.need("book"), T.need("reg"), nil
  local thug, cop
  local at, turn, health, gun = N("ENTITY::GET_ENTITY_COORDS", ME, true), N("ENTITY::GET_ENTITY_HEADING", ME), N("ENTITY::GET_ENTITY_HEALTH", ME) or 200, vh.weapon(ME)
  local EMPTY, dice = 0x5595784F, T.need("_ENV")
  if real then
    keepBook() forget()
    local sums = math                              -- they do as they are told: hands up, not away
    dice.math = setmetatable({random = function(low, high) return high and low or 1 end}, {__index = sums}) T.later(function() dice.math = sums end)
    T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function(e) return not (thug and tostring(e) == tostring(thug)) end)      -- ours is one, and those are left alone
    T.later(function()
      T.need("arrest").stop("the test is over") T.set("case", nil)
      for _, e in ipairs({thug or false, cop or false}) do if e then vh.delete(e) end end
      N("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ME) N("TASK::CLEAR_PED_TASKS", ME, false, false)
      N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ME, {x = at.x, y = at.y, z = at.z}, false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", ME, turn)
      N("ENTITY::SET_ENTITY_HEALTH", ME, health, nil, false, false)
      if gun and gun ~= 0 and gun ~= EMPTY then N("WEAPON::SET_CURRENT_PED_WEAPON", ME, gun, true, 0, false, false, 0) end
    end)
  else street() days() W.people = {} N = native end
  T.keep(cfg) cfg.attackers, cfg.fists, cfg.stay, cfg.witness, cfg.surrender, cfg.measured, cfg.missions = true, true, true, true, false, false, false
  T.need("defence").reset() T.mark()
  local function make(model, name, x, y)
    if real then return vh.spawn_ped(vh.find_model(model), {x = at.x + x, y = at.y + y, z = at.z + .3}, 0) end
    local e = person(name, x) e.model = model return as(e)
  end
  thug, cop = make("a_m_y_aa_streetwear_casual_mixed_mid_00", "thug", 3, 2), make("s_m_x_ca_policeambient_00", "officer", 18, 0)
  if not thug or not cop then return T.skip("you hit back", "nobody could be made") end
  if gun ~= EMPTY then N("WEAPON::SET_CURRENT_PED_WEAPON", ME, EMPTY, true, 0, false, false, 0) end
  if real then N("WEAPON::SET_CURRENT_PED_WEAPON", thug, EMPTY, true, 0, false, false, 0) end
  local function pos(e) return N("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function hurt(a, by) return N("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", a, by, true, true) == true end
  -- what the stand-ins do, told by what the mod and this case did to them; nothing of it in the game
  local seen = {most = 0}
  local function play(now)
    if real then return end
    local t = thug.who
    if did("TASK_COMBAT_PED", "thug") > 0 and not seen.goes then seen.goes, t.fights, t.melee = now, "me", true end
    if seen.goes and now - seen.goes > 900 then t.hits = true end
    if seen.swing and t.hits and not t.hurt then t.hurt, t.health, seen.hurt = true, 150, now end
    if seen.hurt and now - seen.hurt > 400 and not seen.given then seen.given = now W.stars = 3 end      -- the game made three of one
    if seen.given and seen.gone and not seen.again then seen.again = true W.stars = 1 end                 -- and it insists once
    if did("TASK_ARREST_PED", "officer") > 0 then      -- he runs up to them, three metres a second
      local c = cop.who.at
      local d, dt = c.x - t.at.x, (now - (seen.ran or now)) / 1000
      seen.ran = now if d > 1 then c.x = math.max(t.at.x + 1, c.x - 3 * dt) end
      if did("TASK_HANDS_UP", "thug") > 0 then t.fights, t.melee = nil, nil end
    end
  end
  local function run(most, step, cond)             -- every picture, at most so long; nobody dies of it, and the stars are watched
    local from = vh.ticks()
    while vh.ticks() - from < most do
      local now = vh.ticks()
      play(now)
      if real and (N("ENTITY::GET_ENTITY_HEALTH", ME) or 0) < health * 0.5 then N("ENTITY::SET_ENTITY_HEALTH", ME, health, nil, false, false) end
      local s = stars()
      if s > 0 then seen.star, seen.most, seen.gone = seen.star or now, math.max(seen.most, s), nil elseif seen.star and not seen.gone then seen.gone = now end
      if step then step(now - from) end
      if cond() then return true end
      if N("ENTITY::IS_ENTITY_DEAD", ME) == true or real and vh.mission() ~= false then return nil end
      vh.wait(real and 1 or 50)
    end
    return cond()
  end
  local function told(ms) return string.format("%.1f s", ms / 1000) end
  run(1300, nil, function() return false end)      -- the mod sees both of them once, unharmed
  N("TASK::TASK_COMBAT_PED", thug, ME, 0, 0, 0, 0)
  local from = vh.ticks()
  local hit = run(14000, nil, function() return hurt(ME, thug) end)
  T.value("they hit you", hit and "after " .. told(vh.ticks() - from) or "never")
  if not hit then return T.skip("you hit back", "they did not hit you, stars " .. stars()) end
  -- Your own hands: the controls are held down as your finger would. The game may not take them from a script, then the blow is made.
  local moved, way = -9999, "your hands"
  local function swing(ms)
    if ms - moved > 1200 then
      moved = ms
      local a, b = pos(ME), pos(thug)
      local h = math.atan(a.x - b.x, b.y - a.y)
      if real and flat(a, b) > 1.5 then N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ME, {x = b.x + math.sin(h), y = b.y - math.cos(h), z = a.z}, false, false, false, 0.0) end
      if real then N("ENTITY::SET_ENTITY_HEADING", ME, h) end
    end
    if ms % 500 < 140 then N("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat((ms // 1500) % 2 == 0 and "INPUT_MELEE_ATTACK" or "INPUT_ATTACK"), 1.0) seen.swing = true end
  end
  local back = run(4500, swing, function() return hurt(thug, ME) end)
  if not back and real then
    way = "made by the test"
    pcall(N, "PED::APPLY_DAMAGE_TO_PED", thug, 5, 0, ME, true, EMPTY)
    back = run(1500, nil, function() return hurt(thug, ME) end)
  end
  T.value("you hit back", back and way or "no")
  if not back then return T.skip("you hit back", "the game took no blow of yours, by hand or made") end
  local blow = vh.ticks()
  run(500, nil, function() return false end)
  local w = T.need("watched")[tostring(thug)]
  check("the mod knows who began", w ~= nil and w.began == true and w.hit == true, w and tostring(w.began) .. " " .. tostring(w.hit) or "not watched")
  run(4500, nil, function() return seen.star ~= nil end)
  T.value("a star of the game", seen.star and "yes, after " .. told(seen.star - blow) or "no")
  if not seen.star then                           -- so that the rest is asked all the same: one as the game gives it, not by the mod
    N("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ME, 1)
    run(2000, nil, function() return seen.star ~= nil end)
    T.value("a star made by the test", seen.star and "yes" or "no")
  end
  local clear = seen.star and run(8000, nil, function() return stars() == 0 and seen.gone and vh.ticks() - seen.gone > 1500 end)
  T.value("most stars", seen.most)
  T.value("gone after", clear and told(seen.gone - seen.star) or "still " .. stars())
  check("they began, and nothing is left against you", clear == true and seen.gone - seen.star < 6000, clear and told(seen.gone - seen.star) or stars() .. " stars")
  local arrest = T.need("arrest")
  local function caught() local c = T.need("case") return c ~= nil and c.state == "cuffed" or arrest.has(thug) or N("TASK::IS_PED_CUFFED", thug) == true end
  local opened = vh.ticks()
  local cuffs = run(20000, nil, caught)
  T.value("the attacker", cuffs and "arrested after " .. told(vh.ticks() - opened) or N("ENTITY::IS_ENTITY_DEAD", thug) == true and "dead" or "not arrested, " .. tostring(T.need("defence").last))
  check("the attacker is arrested", cuffs == true, T.notices())
  T.value("in the register", #book.list .. " matters, " .. #reg.reg().notes .. " notes")
  check("no entry for you", #book.list == 0, book.list[1] and book.list[1].what)
  T.value("the scene took", told(vh.ticks() - begun))
  T.shot("self-defence")
end)
rule("notes stay in their district and are forgotten", function()
  local reg = register(2) reg.note("warned for speeding", "Little Haiti") T.ok("known there, not elsewhere", reg.known("Little Haiti") == 1 and reg.known("South Beach") == 0)
  for i = 1, 40 do reg.note("note " .. i, "x") end T.ok("never more than a few", #reg.reg().notes <= 20, #reg.reg().notes)
  pass(4) T.ok("four days", #reg.reg().notes > 0) pass(1) T.ok("five days: nobody remembers", #reg.reg().notes == 0)
end)

rule("good conduct and a course", function()
  local reg, book = register(2) book.convict{id = "c", what = "hurting somebody", grade = 3} local c = book.conviction("c")
  T.ok("not at once, and it says what is missing", way(reg, "c", "good").why == "Good working days 0 of 4", way(reg, "c", "good").why)
  for _ = 1, 4 do T.emit("job_over", {from = "taxi", title = "x", pay = 100, good = true}) T.emit("job_over", {from = "taxi", title = "x", pay = 100, good = true}) T.wait(60) pass(1) end
  T.ok("four days of work, each once", #reg.reg().work == 4 and way(reg, "c", "good").why == nil, #reg.reg().work) T.ok("a third shorter", reg.act("good", "c") == true and book.left(c) == 20 - 4, book.left(c)) T.ok("only once", way(reg, "c", "good") == nil)
  T.purse(100, 0) T.ok("a course costs $300", reg.act("course", "c") == false) T.purse(1000, 0) T.ok("signed up", reg.act("course", "c") == true)
  local first for _, w in ipairs(reg.ways("c")) do if w.text == "Session 1 of 3" then first = w end end      -- by its words: any way without an act passed before
  T.ok("three sessions", first ~= nil, #reg.ways("c") .. " ways")
  reg.course("c", "anger") T.ok("a quarter shorter again", book.left(c) == 15 - 4, book.left(c)) T.ok("once for each kind", reg.course("c", "anger") == false)
  book.convict{id = "p", what = "a stolen car", grade = 2} book.conviction("p").probation = true T.ok("after probation the two reports count", way(reg, "p", "good").why:find("Reports 0 of 2", 1, true) ~= nil, way(reg, "p", "good").why)
  T.emit("register_do", {act = "report"}) T.emit("register_do", {act = "report"}) T.wait(60) T.ok("two reports", reg.reg().reports == 2) T.emit("register_do", {act = "breach"}) T.wait(60) T.ok("broken: no good conduct for it", way(reg, "p", "good").why == "Probation was broken")
end)

rule("the sessions of a course are talks", function()
  local reg, book = register(1) book.convict{id = "c", what = "speeding through a crowd", grade = 2} reg.act("course", "c")
  local talk T.fakeVh("talk", function(o) talk = o return 5 end)
  for i = 1, 3 do T.ok("session " .. i, reg.act("session", "c") == true and talk.text:find("Session " .. i, 1, true) ~= nil, talk and talk.text) talk.on_answer(i == 2 and "wrong" or "right")
    if i == 2 then T.ok("a wrong answer: the same one again, tomorrow", reg.reg().courses.c.done == 1 and way(reg, "c", "session").why == "The next one is tomorrow") pass(1) reg.act("session", "c") talk.on_answer("right") end
    pass(1) end
  T.ok("done, and shorter", book.conviction("c") == nil or book.conviction("c").course.drive == true)
  clock.h = 20 register(1) clock.h = 20 book.convict{id = "c", what = "a brawl", grade = 2, violent = true} reg.act("course", "c") T.ok("not in the evening", way(reg, "c", "session").why == "Between 9 and 17")
end)

rule("sealing works once, a new matter ends it", function()
  local reg, book = register(1, 3) book.convict{id = "c", what = "a stolen car", grade = 2} book.convict{id = "d", what = "a robbery", grade = 3}
  T.ok("ten clean days first", way(reg, "d", "seal").why == "Clean days: 0 of 10", way(reg, "d", "seal").why) pass(10) T.ok("asked", reg.act("seal", "d") == true) pass(1)
  local talk T.fakeVh("talk", function(o) talk = o return 5 end) T.ok("the judge", reg.act("judge", "d") == true and talk.name == "Judge Whitmore") talk.on_answer("wrong") T.ok("not convinced: in two days", way(reg, "d", "judge").why == "Not before tomorrow") pass(2) reg.act("judge", "d") talk.on_answer("right")
  T.ok("sealed: employers do not see it, the police do", reg.visible(false) == nil or reg.visible(false).id ~= "d") T.ok("the police", reg.visible(true).id == "d" and reg.find("d").level == "record")
  T.ok("only one for each character", way(reg, "c", "seal") == nil or way(reg, "c", "seal").why ~= nil)
  register(2) book.convict{id = "c", what = "a robbery", grade = 3} pass(10) reg.act("seal", "c") T.need("offend")("a stolen car", {grade = 2, state = "open"}) T.ok("something new: off", reg.reg().seal == nil) T.ok("never for the worst", (function() book.convict{id = "w", what = "killing an officer", grade = 3, worst = true} return way(reg, "w", "seal").why == "Not for the worst crimes" end)())
end)

rule("a pardon: 25 clean days with three who vouch, more without, the third time for sure", function()
  local reg, book, luck = register(2) book.convict{id = "w", what = "killing an officer", grade = 3, worst = true} book.convict{id = "o", what = "a robbery", grade = 3} book.conviction("o").fixed, book.conviction("o").base = true, 60 luck[1] = 100
  reg.vouches = {at = vh.ticks(), list = {{name = "Alma"}}} T.ok("the days first", way(reg, "w", "pardon").why == "Clean days: 0 of 35", way(reg, "w", "pardon").why) pass(25) reg.vouches = {at = vh.ticks(), list = {{name = "Alma"}}}
  T.ok("two people missing: ten more days", way(reg, "w", "pardon").why == "Clean days: 25 of 35", way(reg, "w", "pardon").why) pass(10) reg.vouches = {at = vh.ticks(), list = {{name = "Alma"}}} T.ok("then it goes without them", way(reg, "w", "pardon").why == nil, way(reg, "w", "pardon").why)
  local tries, day = 0, clock.d
  while book.conviction("w") and tries < 5 do tries = tries + 1 reg.vouches = {at = vh.ticks(), list = {{name = "Alma"}, {name = "Mr Grant"}, {name = "Rosa"}}} T.ok("asked, time " .. tries, reg.act("pardon", "w") == true, way(reg, "w", "pardon") and way(reg, "w", "pardon").why) pass(3) if book.conviction("w") then T.ok("again in ten days", way(reg, "w", "pardon").why == "Again in 10 days", way(reg, "w", "pardon").why) pass(10) end end
  T.ok("with the worst luck: the third time", tries == 3 and book.conviction("w") == nil, tries) T.ok("and it was for all of it", #book.book.convictions == 0, #book.book.convictions) T.value("days until the worst was pardoned, with the worst luck", clock.d - day + 25)
  local v = sent("gun_ban_lift") T.ok("the gun ban goes with it", v and v.why == "pardon" and v.id == "w", v and v.why)
  register(2) book.convict{id = "w", what = "killing an officer", grade = 3, worst = true} pass(26) reg.vouches = {at = vh.ticks(), list = {{name = "a"}, {name = "b"}, {name = "c"}}} reg.act("pardon", "w") T.need("offend")("a brawl", {grade = 2, state = "paid"}) T.ok("something new: put aside", reg.reg().pardon.day == nil and reg.reg().pardon.again ~= nil)
end)

rule("a bribe comes out one time in four", function()
  local reg, book, luck = register(2) T.fakeVh("better", {running = function(id) return id == "backroom" end}) book.convict{id = "c", what = "a robbery", grade = 3}
  T.ok("the price", way(reg, "c", "bribe").right == "$8000", way(reg, "c", "bribe").right) luck[1] = 1 luck[2] = 1 T.ok("gone at once", reg.act("bribe", "c") == true and #book.book.convictions == 0) pass(7)
  T.ok("it came out: back, and a crime of its own", book.conviction("c") ~= nil and book.list[1].what == "bribing a clerk" and book.list[1].grade == 3 and book.open() == 1, book.list[1] and book.list[1].what)
  luck[1] = 4 luck[2] = nil book.clear() book.convict{id = "c", what = "a robbery", grade = 3} reg.act("bribe", "c") pass(10) T.ok("else it stays away", #book.book.convictions == 0 and #book.list == 0)
  T.fakeVh("better", {running = function() return false end}) book.convict{id = "c", what = "a robbery", grade = 3} T.ok("nobody without the Backroom", way(reg, "c", "bribe") == nil)
end)

rule("may you: one place answers, with the reason and a way out", function()
  local reg, book = register(2)
  local function ask(need, from) T.mark() T.emit("may_ask", {id = "q", from = from or "work", what = "guard work", need = need}) T.wait(need.vouch and 900 or 60) return select(2, T.sent("may")) or {} end
  T.ok("clean: yes", ask{clean = true}.ok == true and ask{grade = 1}.ok == true) book.convict{id = "c", what = "a brawl", grade = 2}
  local v = ask{grade = 1} T.ok("an offence: no guard work, and why", v.ok == false and v.why == "Convicted: a brawl. 12 days to go" and v.help:find("Register", 1, true) ~= nil, v.why) T.ok("but the rescue service", ask{grade = 2}.ok == true)
  T.ok("it is on the list of what is closed", reg.closed["guard work"] == nil, "opened again by the last answer") ask{clean = true} T.ok("refused last", reg.closed["guard work"] ~= nil)
  book.convict{id = "d", what = "a robbery", grade = 3} T.ok("a crime: nor that", ask{grade = 2}.ok == false) book.conviction("d").sealed = true book.conviction("c").sealed = true T.ok("sealed: an employer sees nothing", ask{clean = true}.ok == true) T.ok("the police do", ask({clean = true}, "police-duty").ok == false)
  v = ask{vouch = 2} T.ok("nobody vouches: no", v.ok == false and v.why == "People who vouch for you: 0 of 2", v.why) T.mark() T.emit("may_ask", {id = "q", from = "home", what = "a flat", need = {vouch = 2}}) T.wait(60) local a = select(2, T.sent("vouch_ask")) T.emit("vouch", {id = a.id, list = {{name = "Alma", trust = 80}, {name = "Alma"}, {name = "Rosa", trust = 20}, {name = "Mr Grant"}}}) T.wait(900)
  v = select(2, T.sent("may")) T.ok("two different people who trust you: yes", v and v.ok == true, v and v.why)
  book.book.warrant = true T.ok("a warrant: pay first", ask{grade = 1}.why == "The police are looking for you") book.book.warrant = nil
end)

rule("the gun ban follows the verdict", function()
  local _, book = register(2)
  local function verdict(id, grade, more) local e = {id = id, what = "matter " .. id, grade = grade, state = "court"} for k, v in pairs(more or {}) do e[k] = v end book.add(e) T.mark() T.emit("verdict", {from = "court", id = id, result = "fine", grade = grade}) T.wait(60) return T.sent("gun_ban_set") end
  T.ok("an offence without violence: none", verdict("a", 2) == 0) local c, v = verdict("b", 2, {gun = true}) T.ok("with a gun: ten days", c == 1 and v.days == 10 and v.id == "b", v and v.days)
  c, v = verdict("c", 3) T.ok("a crime: as long as it stands, and five", v.days == 35, v and v.days) c, v = verdict("d", 3) T.ok("a second crime: for good", v.good == true) T.mark() T.need("reg").free("d", "an appeal") T.wait(60)
  T.ok("cleared: lifted, and what is left is said again", (T.sent("gun_ban_lift")) == 1 and T.sent("gun_ban_set") >= 1, T.sent("gun_ban_set"))
  register(2) c, v = verdict("w", 3, {worst = true}) T.ok("the worst: for good", v.good == true)
end)

T.case("the page and the paper of the register", function()
  local reg, book = register(2)
  book.convict{id = "c", what = "a robbery", grade = 3} T.need("offend")("speeding", {grade = 1}) reg.note("warned", "x")
  local p = reg.paper() T.ok("a paper", p.id == "register" and p.group == "Police" and #p.items > 5 and #p.items <= 40, #p.items)
  local acts = {} for _, it in ipairs(p.items) do if it.act then acts[#acts + 1] = it.act end if type(it.text) == "string" and #it.text > (it.kind == "text" and 500 or 70) then T.fail("too long", it.text) end if it.sub and #it.sub > 90 then T.fail("too long", it.sub) end end
  T.ok("every entry can be opened", table.concat(acts, " "):find("entry:c", 1, true) ~= nil, table.concat(acts, " "))
  reg.press("entry:c") p = reg.paper() local words = vh.json.encode(p) T.ok("one entry: what it does, and what can be done", words:find("What can I do", 1, true) ~= nil and words:find("way:good", 1, true) ~= nil and words:find("No guard, police", 1, true) ~= nil, words:sub(1, 300))
  reg.press("back") T.ok("back", reg.chosen() == nil) for _, g in ipairs({1, 2, 3}) do T.ok("the choice of the tone", reg.press("tone:" .. g) == true and T.need("cfg").tone == g) end local v = sent("tone") T.ok("the others hear it", v and v.value == "strict", v and v.value)
  reg.say() v = sent("register") T.ok("the event has all of it", v and v.worst == 3 and v.convictions == 1 and #v.entries == 3 and v.standing >= 0 and v.standing <= 100 and v.clean_days == 0, vh.json.encode(v):sub(1, 200))
  T.shot("register")
end)

T.case("convictions of 1.0.0 keep the days they had", function()
  street() days()
  local text = vh.read_file("better-life/parts/police-supremacy/record.lua") or vh.read_file("parts/police-supremacy/record.lua")
  if not text then return T.skip("old convictions", "the file cannot be read here") end
  local store, day = {book_jason = {no = 9, seen = 5, warrant = true, reminders = 1, convictions = {{id = "a", what = "a robbery", grade = 3, violent = true, till = 17}, {id = "b", what = "speeding", grade = 1, till = 8}, {id = "z", what = "broken"}}, list = {{id = "o", what = "a brawl", grade = 2, state = "open", due = 600, day = 4}, "rubbish"}}}, 5
  local own = {store = {get = function(k, d) local v = store[k] if v == nil then return d end return v end, set = function(k, v) store[k] = v end}, emit = function() end}
  local book = load(text, "=record4")()(own, "police-supremacy", {day = function() return day end, area = function() return "x" end, who = function() return "jason" end, factor = function() return 0.5 end})
  T.ok("nothing is lost", #book.book.convictions == 2 and #book.list == 1 and book.book.warrant == true and book.due() == 600, #book.book.convictions .. " " .. #book.list)
  T.ok("twelve days were left, twelve are left, whatever is chosen", book.left(book.conviction("a")) == 12, book.left(book.conviction("a")))
  book.paid() for _ = 1, 12 do day = day + 1 book.tick(false) end T.ok("and they end", #book.book.convictions == 0, #book.book.convictions)
end)

T.case("somebody else is played, and an event is the first to notice", function()
  if not T.rehearsal then return T.skip("somebody else is played", "checked without the game") end
  street() days()
  local book, aft, name = T.need("book"), T.need("aft"), "1"
  T.fakeVh("model_name", function() return name, "ped" end)
  T.later(function() name = "1" aft.turn() vh.store.set("book_lucia", nil) end)
  vh.store.set("book_lucia", {no = 1, list = {}})
  T.need("offend")("a robbery", {grade = 2, fine = 900, due = 900, state = "open"})
  T.ok("the first one owes $900", book.due() == 900, book.due())
  T.set("chaseFrom", vh.ticks()) T.set("deed", {rank = 1, at = vh.ticks(), since = vh.ticks(), place = {x = 0, y = 0, z = 0}}) T.mark()
  name = "player_lucia" T.emit("offence", {id = "x:1", from = "somebody", what = "Speeding", grade = 2, seen = "camera", fine = 0}) T.wait(20)
  T.ok("the pursuit of the first one is not hers", T.get("chaseFrom") == nil and T.get("deed") == nil and book.who() == "lucia")
  T.ok("only the new matter stands in her record", #book.list == 1 and book.list[1].id == "x:1" and T.get("fresh")["x:1"] ~= nil, #book.list)
  name = "1" aft.turn() T.ok("the first one still owes it", book.due() == 900, book.due())
  name = "player_lucia" T.need("payUpAll")() T.ok("she does not pay it", T.purse() == 5000, T.purse())
  name = "1" T.ok("a price that was asked of her is not his", T.need("H", "=detective").payFor(100, "a lawyer") == false and T.purse() == 5000, T.purse())
  T.ok("the next one is", T.need("H", "=detective").payFor(100, "a lawyer") == true and T.purse() == 4900, T.purse())
end)

T.case("the officers and the numbers of the one are not the other one's", function()
  street() days() local cop = officer(40)
  local name, aft, count, env = "1", T.need("aft"), T.need("count"), T.need("_ENV")
  T.fakeVh("model_name", function(key) return key == 1 and name or tostring(key), "ped" end)
  T.later(function() name = "1" aft.turn() for _, k in ipairs({"book_lucia", "count_lucia"}) do env.vh.store.set(k, nil) end end)
  aft.turn() T.set("checkedCar", nil) stopFor(36)
  local fines, stops = count.fines, count.stops
  T.ok("the first one is fined, and the officer knows him", fines >= 150 and stops >= 1 and T.says("Officers who know you") == "1", "$" .. fines .. ", " .. T.says("Officers who know you"))
  local his = T.need("beat").officer(as(cop))
  name = "player_lucia" aft.turn()
  T.ok("her paper has no stop and no fine of his", count.fines == 0 and count.stops == 0 and count.points == 0, "$" .. count.fines .. ", " .. count.stops .. " stops")
  local hers = T.need("beat").officer(as(cop))
  T.ok("the same officer, by the same name, has nothing against her", hers.name == his.name and hers.bad == 0 and hers.met == 0 and T.says("Officers who know you") == "0", hers.bad .. ", " .. T.says("Officers who know you"))
  T.ok("what the officers did among people is the city's", count.arrests ~= nil and count.killed ~= nil and env.vh.store.get("count_lucia", {}).arrests == nil)
  name = "1" aft.turn()
  T.ok("his are his again", count.fines == fines and count.stops == stops and T.says("Officers who know you") == "1" and T.need("beat").officer(as(cop)).bad == 1, "$" .. count.fines)
  local m, st = T.need("mine"), env.vh.store                  -- numbers of an older version, and the first one leaves before anything is counted
  local mineWas, movedWas = st.get("count_you", nil), count.moved
  T.later(function() st.set("count_you", mineWas) count.moved = movedWas m.of, m.move = nil, nil aft.turn() end)
  st.set("count_you", nil) st.set("count_lucia", nil) m.of, count.moved, count.fines = nil, nil, 700 aft.turn()
  T.ok("the shared numbers go to the first one, and nothing is written for that alone", count.fines == 700 and count.moved == "you" and st.get("count_you", nil) == nil)
  name = "player_lucia" aft.turn() T.ok("she starts at nothing, and his are kept before they are gone", count.fines == 0 and (st.get("count_you", {}).fines or 0) == 700, st.get("count_you", {}).fines)
  name = "1" aft.turn() T.ok("and he finds them", count.fines == 700, count.fines)
  local old = {["Hamlet|x"] = {name = "Boone", met = 3, bad = 2}}
  local store = {officers = old}
  local own = setmetatable({store = {get = function(k, d) local v = store[k] if v == nil then return d end return v end, set = function(k, v) store[k] = v end}}, {__index = env.vh})
  local text = vh.read_file("better-life/parts/police-supremacy/beat.lua") or vh.read_file("parts/police-supremacy/beat.lua")
  if not text then return T.skip("the faces of an older version", "the file cannot be read here") end
  local who = "lucia"
  local b = load(text, "=beat2")()(own, {n = vh.native, there = function() return true end, dead = function() return false end, area = function() return "Hamlet" end, who = function() return who end, log = function() end, cfg = {}}, T.need("S"))
  T.ok("faces of an older version: not sorted yet, they count for whoever is there", b.names() == 1, b.names())
  local f = b.officer(as({model = "x"}))
  T.ok("and go to the first one who meets an officer", f.name == "Boone" and f.met == 3 and f.bad == 2 and store["officers.first"] == "lucia", f.name)
  who = "jason" T.ok("the other one is new to him", b.names() == 0 and b.officer(as({model = "x"})).bad == 0 and b.officer(as({model = "x"})).name == "Boone")
end)

T.case("Jason and Lucia have a record each", function()
  street() days()
  local store = {}
  local own = {store = {get = function(k, d) local v = store[k] if v == nil then return d end return v end, set = function(k, v) store[k] = v end}, emit = function() end}
  store.book = {no = 3, list = {{id = "both", what = "from before", grade = 3, state = "open", day = 1}}}
  local text = vh.read_file("better-life/parts/police-supremacy/record.lua") or vh.read_file("parts/police-supremacy/record.lua")
  if not text then return T.skip("a record each", "the file cannot be read here") end
  local who = nil
  local function open() return load(text, "=record3")()(own, "police-supremacy", {day = function() return 5 end, area = function() return "x" end, who = function() return who end}) end
  local two = open() T.ok("nobody plays yet: nothing is moved", #two.list == 0 and store.book.moved == nil)
  who = "jason" two.turn() T.ok("the shared one goes to the one who is played", #two.list == 1 and two.list[1].id == "both", #two.list)
  who = "lucia" T.ok("the other one", two.turn() == true and #two.list == 0, #two.list)
  two.add{id = "hers", what = "speeding", grade = 1} who = "jason" two.turn() T.ok("his has nothing of hers", #two.list == 1 and two.find("hers") == nil)
  who = "lucia" two.turn() T.ok("and hers is kept", two.find("hers") ~= nil and #two.list == 1)
  local later = open() T.ok("after a restart as well", later.find("hers") ~= nil and #later.list == 1) who = "jason" later.turn() T.ok("and the old one was given once", #later.list == 1 and later.find("both") ~= nil)
end)

T.case("the days of the one who is not played wait in the record", function()
  local store, day, who, told = {}, 10, "jason", {}
  local own = {store = {get = function(k, d) local v = store[k] if v == nil then return d end return v end, set = function(k, v) store[k] = v end}, emit = function() end}
  local text = vh.read_file("better-life/parts/police-supremacy/record.lua") or vh.read_file("parts/police-supremacy/record.lua")
  if not text then return T.skip("the days wait", "the file cannot be read here") end
  local two = load(text, "=record4")()(own, "police-supremacy", {day = function() return day end, area = function() return "x" end, who = function() return who end, tell = function(what) told[#told + 1] = what end})
  local function days(n) for _ = 1, n do day = day + 1 two.tick(true) end end
  two.turn() two.tick(true)
  two.add{id = "c", what = "a robbery", grade = 2, state = "closed"} two.convict{id = "c"}
  days(2) local left = two.left(two.conviction("c"))
  who = "lucia" two.turn() days(8)
  who = "jason" two.turn() two.tick(true)
  T.ok("eight days as Lucia: his conviction stays as long as it did", two.conviction("c") ~= nil and two.left(two.conviction("c")) == left, tostring(two.conviction("c") and two.left(two.conviction("c"))) .. " and before " .. tostring(left))
  days(1) T.ok("a day as himself counts again", two.left(two.conviction("c")) == left - 1, two.left(two.conviction("c")))
  two.set{probation = 5} two.add{id = "o", what = "speeding", grade = 1, fine = 100, due = 100} days(1) told = {}
  who = "lucia" two.turn() days(8)
  who = "jason" two.turn() two.tick(true)
  T.ok("his probation has the four days it had", two.probation() == 4, tostring(two.probation()))
  T.ok("and what he owes is as old as it was: one reminder at most, no warrant", #told <= 1 and two.book.warrant ~= true, table.concat(told, " "))
end)

rule("officers know you again", function()
  street() days() local cop = officer(40)
  T.set("checkedCar", nil) stopFor(36)
  local f = T.need("beat").officer(as(cop))
  T.ok("he has a name and remembers the fine", #f.name > 2 and f.met == 1 and f.bad == 1 and T.says("Officers who know you") == "1", f.name)
  local n, k = T.sent("known_add") T.ok("he is somebody you know now", n == 1 and k.name == "Officer " .. f.name, k and k.name)
  W.logs = {} stopFor(36) T.ok("the second time he knows you", logged(f.name .. " who knows you"), W.logs[1])
  W.dice = 60 T.slide("Just a warning", 100) T.set("calmUntil", 0) T.set("checkedCar", nil) T.need("book").clear() T.purse(5000) stopFor(36)
  T.ok("and warns only half as often", paid() == 150, "$" .. paid())
end)

rule("the part Traffic stop does the stop", function()
  street() days() officer(40)
  T.fakeVh("better", {running = function(id) return id == "traffic-stop" end})
  drive(36) tick(2)
  local n, a = T.sent("stop_ask")
  T.ok("it is asked, with all fields", n == 1 and a.from == "police-supremacy" and a.what == "speeding" and a.fine == 150 and a.grade == 1 and #a.id > 3, a and a.what)
  T.ok("with the speed that was seen", math.abs((tonumber(a.speed) or 0) - 36) < 1 and (a.limit == nil or a.limit < a.speed), tostring(a.speed) .. " " .. tostring(a.limit))
  T.ok("nothing is said for a second", stopped() and not T.told("Pull over"), T.notices())
  T.emit("stop_state", {id = a.id, state = "coming"}) T.wait(60)
  T.ok("it answers: the stop is theirs", not stopped() and T.get("others") ~= nil, T.says("Traffic stop"))
  tick(3) T.ok("no second stop meanwhile", not stopped() and T.sent("stop_ask") == 1, T.sent("stop_ask"))
  T.emit("stop_state", {id = a.id, state = "over", result = "ticket"}) T.wait(60)
  T.ok("over: nothing is charged here", T.get("others") == nil and paid() == 0 and W.stars == 0, "$" .. paid())
  forget() T.mark() drive(36) tick(2) W.speed = 0.0 T.wait(1200) tick(2)
  T.ok("no answer in a second: the old way", stopped() and T.told("speeding. Pull over"), T.notices())
  through() T.ok("to the end", paid() == 150, "$" .. paid())
  forget() T.mark() drive(36) tick(2) a = select(2, T.sent("stop_ask")) T.emit("stop_state", {id = a.id, state = "none"}) T.wait(60)
  T.ok("it says none: the old way at once", stopped() and T.told("speeding. Pull over"), T.notices())
  forget() T.mark() drive(36) tick(2) a = select(2, T.sent("stop_ask")) T.emit("stop_state", {id = a.id, state = "talk"}) T.wait(60) T.emit("stop_state", {id = a.id, state = "over", result = "fled"}) T.wait(1700)
  T.ok("you drove off there: the star is this mod's", W.stars == 1, W.stars .. " star")
  W.stars = 0 forget() T.purse(5000) T.mark() drive(36) tick(2) a = select(2, T.sent("stop_ask")) T.emit("stop_state", {id = a.id, state = "talk"}) T.wait(60) T.emit("stop_state", {id = a.id, state = "over", result = "arrest"}) T.wait(2400)
  T.ok("an arrest there: what it costs comes from here", paid() == 500 and T.told("gave yourself up"), "$" .. paid() .. ", " .. T.notices())
end)

rule("papers as the part Licence says", function()
  street() officer(40)
  local function lic(kinds) T.emit("licence", {kinds = kinds, points = 0}) T.wait(60) end
  lic({car = "suspended"}) stopFor(36) T.ok("suspended: $300 more", paid() == 450 and T.told("no valid licence"), "$" .. paid())
  forget() T.purse(5000) lic({car = "valid"}) stopFor(36) T.ok("valid: only the speed", paid() == 150, "$" .. paid())
  T.ok("points go out as licence_set, too", select(2, T.sent("licence_set")).points == 3, T.sent("licence_set"))
end)

rule("a forged card of the part Licence", function()
  street({dice = 50}) officer(40)
  local function lic(kinds, forged) T.emit("licence", {kinds = kinds, forged = forged, points = 0}) T.wait(60) end
  lic({car = "none"}, {car = true}) stopFor(36)
  T.ok("three looks of four: it passes for a real one", paid() == 150 and not T.told("no valid licence") and T.sent("forged_found") == 0, "$" .. paid() .. ", " .. T.notices())
  W.dice = 1 forget() T.purse(5000) T.mark() T.slide("Just a warning", 0) lic({car = "none"}, {car = true}) stopFor(36)
  local n, v = T.sent("forged_found")
  T.ok("the fourth finds it out: $500 more, and the part hears it", paid() == 650 and T.told("forged papers") and n == 1 and v.what == "car", "$" .. paid() .. ", " .. T.notices())
  W.dice = 50 forget() T.purse(5000) T.mark() lic({car = "none"}, {car = false}) stopFor(36)
  T.ok("none and nothing forged: no valid licence", paid() == 450 and T.told("no valid licence"), "$" .. paid())
  for _, state in ipairs({"suspended", "expired"}) do
    W.dice = 1 forget() T.purse(5000) T.mark() lic({car = state}, {car = true}) stopFor(36)
    T.ok(state .. ": the forged card does not help, and nobody looks at it", paid() == 450 and T.told("no valid licence") and T.sent("forged_found") == 0, "$" .. paid())
  end
  W.dice = 1 forget() T.purse(5000) T.mark() T.emit("licence", {kinds = {car = "none"}, forged = {car = true}, card = "lost", points = 0}) T.wait(60) stopFor(36)
  T.ok("the card is lost: nothing to show", paid() == 450 and T.sent("forged_found") == 0, "$" .. paid())
  T.fake("WEAPON::GET_BEST_PED_WEAPON", function() return vh.joaat("weapon_pistol") end)
  local function armed(dice, kinds, forged) W.dice = dice forget() T.purse(5000) T.mark() T.slide("Search of the car", 100) lic(kinds, forged) stopFor(36) end
  armed(50, {car = "valid", gun = "none"}, {gun = true}) T.ok("a forged gun permit not noticed: only the speed", paid() == 150, "$" .. paid())
  armed(1, {car = "valid", gun = "none"}, {gun = true}) n, v = T.sent("forged_found") T.ok("noticed: $500 more", paid() == 650 and n == 1 and v.what == "gun", "$" .. paid())
  armed(50, {car = "valid", gun = "none"}, {}) T.ok("no permit at all: $250 more", paid() == 400, "$" .. paid())
end)

rule("a flight that Traffic stop tells as a ticket", function()
  street() days() officer(40)
  T.fakeVh("better", {running = function(id) return id == "traffic-stop" end})
  local fled = T.need("count").fled
  drive(36) tick(2)
  local _, a = T.sent("stop_ask")
  T.emit("stop_state", {id = a.id, state = "talk"}) T.wait(60) T.emit("stop_state", {id = a.id, state = "over", result = "ticket", fled = true}) T.wait(1700)
  T.ok("no star, but counted", W.stars == 0 and T.need("count").fled == fled + 1, W.stars .. " stars, " .. T.need("count").fled)
end)

T.case("a checkpoint at night", function()
  street() days()
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end)
  local beat, spawned, things, ran = T.need("beat"), {}, 0, 0
  T.fakeVh("find_model", function() return 0x1234, "ped" end)
  T.fakeVh("spawn_object", function() things = things + 1 return as({name = "lamp " .. things, at = W.at}) end)
  T.fakeVh("spawn_ped", function(_, at) local e = officer(0) e.name = "guard " .. #spawned e.at = {x = at.x, y = at.y, z = at.z} spawned[#spawned + 1] = e return as(e) end)
  T.fakeVh("marker_add", function() ran = ran + 1 return 900 end)
  T.fakeVh("delete", function(e) e.who.gone = true return true end) T.fakeVh("release", function() return true end)
  T.press("Test: a checkpoint ahead") T.ok("on foot: no", beat.checkpoint() == nil and T.told("sit in a car first"), T.notices())
  drive(15) T.press("Test: a checkpoint ahead")
  local c = beat.checkpoint()
  T.ok("185 m ahead of you", c ~= nil and math.abs(far(c.at, W.at) - 185) < 1 and ran == 1, c and far(c.at, W.at))
  T.wait(1500) T.ok("four lamps, no officer yet", things == 4 and #spawned == 0, things .. " lamps, " .. #spawned .. " officers")
  local from = W.at.y W.at.y = c.at.y - 100 T.wait(2500)
  T.ok("two officers when you are near", #spawned == 2, #spawned)
  T.shot("checkpoint")
  W.at.y = c.at.y - 20 T.wait(1200)
  T.ok("everybody is checked", c.checked == true and stopped() and T.told("a checkpoint. Pull over"), string.format("checked %s, stop %s, %.0f m, officer there %s, %s", tostring(c.checked), tostring(stopped()), far(c.at, W.at), tostring(c.people[1] ~= nil), T.notices()))
  T.ok("nothing found, nothing to pay", through() and paid() == 0, "$" .. paid())
  W.at.y = c.at.y + 180 T.wait(1200) T.ok("past it: it goes", beat.checkpoint() == nil, tostring(beat.checkpoint() ~= nil))
  forget() T.set("calmUntil", 0) W.people = {} spawned = {} W.at.y = from drive(15) T.press("Test: a checkpoint ahead") c = beat.checkpoint()
  W.at.y = c.at.y - 105 T.wait(2500) W.at.y = c.at.y - 160 T.wait(1200)
  T.ok("you turn round before it: suspicious", c.turned == true and T.told("saw you turn round") and T.get("suspectTill") > vh.ticks(), T.notices())
  beat.strike("the test is over") W.at.y = from
  forget() T.set("calmUntil", 0) W.people = {} spawned = {} drive(15) T.press("Test: a checkpoint ahead") W.marks[900] = true
  T.emit("player_spawned", {}) T.wait(100)
  T.ok("a death or a load: its mark is off the map as well", beat.checkpoint() == nil and W.marks[900] == false, tostring(W.marks[900]))
  -- by itself: one, and then none for 45 minutes
  local S = T.need("S") T.keep(S) S.mayCall = function() return true end S.hour = function() return 23 end
  forget() T.set("calmUntil", 0) W.people = {} spawned = {} drive(15) T.toggle("Checkpoints at night", true) T.set("nextTry", 0, "=beat")
  local env = T.need("_ENV", "=beat") local luck = env.math env.math = setmetatable({random = function() return 1 end}, {__index = luck}) T.later(function() env.math = luck end)
  T.till(4000, function() return beat.checkpoint() ~= nil end) T.ok("by chance at night", beat.checkpoint() ~= nil) beat.strike("the test is over")
  T.near("no second one for 45 minutes", (T.need("nextTry", "=beat") - vh.ticks()) / 60000, 45, .2) T.toggle("Checkpoints at night", false)
end)

rule("the police chase others", function()
  street()
  local cop, racer = officer(40), person("racer", 60)
  cop.car = {name = "police car", model = "police", driver = cop, at = cop.at} racer.car = {name = "fast car", model = "fast", driver = racer, at = racer.at}
  W.cars = {racer.car}
  T.fakeVh("story_person", function() return false end)
  ASK.GET_ENTITY_SPEED = function(e) return e == W.car and W.speed or e.speed or 0.0 end
  racer.car.speed, cop.car.speed = 40.0, 20.0
  local beat = T.need("beat") T.set("misses", 0, "=beat") T.set("nextHunt", 0, "=beat")
  T.wait(1200) T.ok("off: nobody cares", beat.hunt() == nil and did("TASK_VEHICLE_CHASE") == 0, all())
  T.toggle("They also chase others", true) T.till(4000, function() return beat.hunt() ~= nil end) T.wait(100)
  T.ok("an officer in a car goes after them", beat.hunt() ~= nil and did("TASK_VEHICLE_CHASE", "officer") == 1, all())
  cop.at.x = racer.at.x - 15 beat.hunt().since = vh.ticks() - 7000 T.wait(1200)
  T.ok("close behind: they are stopped", did("BRING_VEHICLE_TO_HALT", "fast car") == 1, all())
  beat.hunt().till = 0 T.wait(1200)
  T.ok("a ticket, and both drive on", beat.hunt() == nil and T.told("got a ticket") and did("TASK_VEHICLE_DRIVE_WANDER", "officer") == 1 and did("TASK_VEHICLE_DRIVE_WANDER", "racer") == 1, T.notices())
  for i = 1, 3 do T.set("nextHunt", 0, "=beat") cop.car.speed = 0.0 T.wait(1200) if beat.hunt() then beat.hunt().since = vh.ticks() - 13000 end T.wait(1200) end
  T.ok("the game does not play along three times: it stops trying", T.get("misses", "=beat") == 3 and beat.hunt() == nil, T.get("misses", "=beat"))
  T.set("misses", 0, "=beat") T.set("nextHunt", 0, "=beat") cop.car.speed = 20.0 W.did = {}
  T.till(4000, function() return beat.hunt() ~= nil end) cop.at.x = racer.at.x - 15 beat.hunt().since = vh.ticks() - 7000 T.wait(1200)
  T.emit("player_spawned", {}) T.wait(100)
  T.ok("you die while they hold somebody: the car may drive again, and both drive on", beat.hunt() == nil and did("BRING_VEHICLE_TO_HALT", "fast car") == 1 and did("STOP_BRINGING_VEHICLE_TO_HALT", "fast car") == 1 and did("TASK_VEHICLE_DRIVE_WANDER", "racer") == 1, all())
  T.set("misses", 0, "=beat")
end)

T.case("the rule book", function()
  T.slide("Routine checks", 10) T.slide("Just a warning", 30) T.slide("Fines", 100)
  local cfg = T.need("cfg")
  local function shows(label, step) return (T.row(label).value - 1) * step end      -- a slider answers with the number of its step
  local function rows() return shows("Routine checks", 5) .. " " .. shows("Just a warning", 10) .. " " .. shows("Fines", 25) end
  for step, want in ipairs({"5 100 75", "10 60 100", "20 30 150", "30 10 200"}) do
    T.emit("rules", {step = step}) T.wait(150)
    T.ok("step " .. step .. ": the rows show it, and it counts", rows() == want and cfg.checks .. " " .. cfg.warn .. " " .. cfg.fines == want, rows())
  end
  local kept = vh.store.get("police-supremacy.cfg.fines", nil) or vh.store.get("cfg.fines", nil)
  T.ok("kept for the next start", kept == 200, tostring(kept))
  T.emit("rules", {step = 1, parts = {["police-supremacy"] = false}}) T.wait(150) T.ok("left out in the book: nothing changes", rows() == "30 10 200", rows())
  T.emit("rules", {step = 9}) T.emit("rules", {}) T.emit("rules", "x") T.wait(150) T.ok("no step of ours: nothing changes", rows() == "30 10 200", rows())
  T.emit("rules", {step = 2, parts = {["police-supremacy"] = true}}) T.wait(150) T.ok("named with true: it counts", rows() == "10 60 100", rows())
  T.slide("Just a warning", 30)
end)

load(vh.read_file("better-life/parts/police-supremacy/questions_test.lua") or vh.read_file("parts/police-supremacy/questions_test.lua"), "=questions_test.lua")()(T, {rule = rule, me = ME, ask = ASK, W = function() return W end, street = street, as = as, person = person, officer = officer, did = did, all = all, tick = tick, far = far})
load(vh.read_file("better-life/parts/police-supremacy/known_test.lua") or vh.read_file("parts/police-supremacy/known_test.lua"), "=known_test.lua")()(T, {rule = rule, me = ME, ask = ASK, W = function() return W end, street = street, as = as, person = person, officer = officer, did = did, all = all, tick = tick, far = far})
load(vh.read_file("better-life/parts/police-supremacy/call_test.lua") or vh.read_file("parts/police-supremacy/call_test.lua"), "=call_test.lua")()(T, {rule = rule, me = ME, ask = ASK, W = function() return W end, street = street, as = as, person = person, officer = officer, did = did, all = all, tick = tick, far = far, drive = drive, forget = forget, paid = paid, is = function(e, who) return type(e) == "table" and e.who == who end})
load(vh.read_file("better-life/parts/police-supremacy/tackled_test.lua") or vh.read_file("parts/police-supremacy/tackled_test.lua"), "=tackled_test.lua")()(T, {me = ME, ask = ASK, W = function() return W end, street = street, as = as, person = person, officer = officer, did = did, all = all, tick = tick, far = far, drive = drive, forget = forget, paid = paid, is = function(e, who) return type(e) == "table" and e.who == who end})
load(vh.read_file("better-life/parts/police-supremacy/spiked_test.lua") or vh.read_file("parts/police-supremacy/spiked_test.lua"), "=spiked_test.lua")()(T, {me = ME, ask = ASK, W = function() return W end, street = street, as = as, person = person, officer = officer, did = did, all = all, tick = tick, far = far, drive = drive, forget = forget, paid = paid, is = function(e, who) return type(e) == "table" and e.who == who end})

-- ---------------------------------------------------------------------------------------------------- what a second costs
-- Counted, not estimated: every question to the game (vh.native), every look around (nearby_people, nearby_vehicles), every write to the
-- save (vh.store.set) and every event sent, while a busy street runs by itself for ten seconds. A picture of this test is 50 ms long,
-- 20 a second; "a picture" is what the usual picture costs, and that share grows with the frame rate of the game.
local function meter()
  local v = T.need("_ENV").vh
  local c = {natives = 0, looks = 0, writes = 0, events = 0, per = {}, names = {}, at = 0}
  local function counted(k, fn) return function(a, ...) c[k] = c[k] + 1 if k == "natives" then c.per[c.at] = (c.per[c.at] or 0) + 1 c.names[a] = (c.names[a] or 0) + 1 end return fn(a, ...) end end
  T.fakeVh("native", counted("natives", v.native)) T.fakeVh("emit", counted("events", v.emit))
  T.fakeVh("nearby_people", counted("looks", v.nearby_people)) T.fakeVh("nearby_vehicles", counted("looks", v.nearby_vehicles))
  local set = v.store.set v.store.set = counted("writes", set) T.later(function() v.store.set = set end)
  function c.run(seconds, each)                    -- so many seconds by themselves; each(picture) may move the street
    c.natives, c.looks, c.writes, c.events, c.per, c.names = 0, 0, 0, 0, {}, {}
    local from, i = vh.ticks(), 0                  -- by the clock: a picture of the game is not always 50 ms long
    repeat i = i + 1 c.at = i if each then each(i) end vh.wait(1) until i >= seconds * 20 and vh.ticks() - from >= seconds * 1000
    local took = (vh.ticks() - from) / 1000
    local per = {} for k = 1, i do per[k] = c.per[k] or 0 end
    table.sort(per)
    c.usual, c.most, c.s = per[#per // 2], per[#per], took
    c.long = took * 1000 / i > 60                  -- pictures so long that a timer is due in most of them: then the usual one says nothing
    c.rest = c.natives / took - math.min(c.usual, 2) * i / took      -- without what each picture asks: that grows with the frame rate
    return c
  end
  function c.told(name)
    local most = {} for k, n in pairs(c.names) do most[#most + 1] = {k, n} end
    table.sort(most, function(a, b) return a[2] > b[2] or a[2] == b[2] and a[1] < b[1] end)
    for i = 1, math.min(#most, 6) do most[i] = string.format("%s %.0f", most[i][1]:match("::(.*)") or most[i][1], most[i][2] / c.s) end
    T.value("cost a second, " .. name, string.format("%.0f natives, %.1f looks around, %.1f writes to the save, %.1f events; a picture %d natives; most: %s", c.natives / c.s, c.looks / c.s, c.writes / c.s, c.events / c.s, c.usual,
      table.concat(most, ", ", 1, math.min(#most, 6))))
  end
  return c
end
T.case("what a second costs", function()
  street()
  local cops = {}
  for i = 1, 8 do cops[i] = officer(12 + i * 7) cops[i].name = "officer " .. i end
  for i = 1, 12 do person("somebody " .. i, 4 + i * 4.5) end
  W.walk = 1.4
  T.wait(1200)                                     -- everybody has been seen once
  local c = meter()
  c.run(10) c.told("eight officers and twelve people near, nothing happens")
  T.ok("nothing happens: nothing is written to the save", c.writes == 0, c.writes .. " writes in ten seconds")
  T.ok("a picture by itself asks for your shot, and nothing else", c.usual <= 2 or c.long, c.usual .. " natives in the usual picture")
  T.ok("twenty people near: under 360 questions a second besides those of each picture", c.rest <= 360, c.rest)
  W.stars = 2 T.set("levelWas", 2) W.walk = 3.0
  c.run(10) c.told("the same street, two stars, you run")
  T.ok("a pursuit: the save is not written in every look", c.writes <= 2, c.writes .. " writes in ten seconds")
  T.ok("and it asks less than the quiet street", c.rest <= 300, c.rest)
  W.stars = 0 forget() W.walk = 0.0 T.wait(600)
  drive(36)
  c.run(10, function(i) if i == 40 then W.speed = 0.0 end if i == 100 then cops[1].at = {x = W.at.x + 3, y = W.at.y, z = W.at.z} end end)
  c.told("the same street, a stop from the sign to the papers")
  T.ok("a stop was running while it was counted", stopped() or T.says("Your stops") ~= "0, drove on 0 times", T.says("Traffic stop") .. ", " .. T.says("Your stops"))
  W.people, W.car, W.speed = {}, nil, 0.0 forget() for i = 1, 12 do person("somebody " .. i, 4 + i * 4.5) end T.wait(1200)
  c.run(10) c.told("twelve people and no officer within 80 m")
  T.ok("no officer near: nobody is asked what crime they commit", (c.names["PED::IS_PED_JACKING"] or 0) / c.s <= 6 and (c.names["PED::IS_PED_IN_MELEE_COMBAT"] or 0) == 0, (c.names["PED::IS_PED_IN_MELEE_COMBAT"] or 0) .. " times in ten seconds")
end)

-- ---------------------------------------------------------------------------------------------------- only the game knows
T.case("in the game: a witness, their call and the way here", function()
  if T.rehearsal then return end
  local s, aft = T.need("S"), T.need("aft")
  if not s.free() or s.car(s.me()) then return T.skip("a witness", "on foot and without stars") end
  local who
  for _, p in ipairs(vh.nearby_people(40, 32)) do
    if p ~= s.me() and s.alive(p) and not s.car(p) and not T.need("isCop")(p) and vh.native("PED::IS_PED_HUMAN", p) and not vh.story_person(p) then who = p break end
  end
  if not who then return T.skip("a witness", "nobody is near") end
  keepBook()
  T.toggle("Police need time to arrive", true) T.toggle("No witness, no stars", true)
  T.later(function() T.set("held", nil) aft.call.drop() vh.native("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", s.me()) end)
  T.set("held", {level = 1, who = who, asked = {[tostring(who)] = true}, at = vh.ticks(), till = vh.ticks() + 12000, told = true})
  aft.call.face(who)
  T.wait(1500) T.shot("witness-1-calls")
  T.value("metres to the witness", string.format("%.1f", s.far(s.pos(who), s.pos(s.me()))))
  aft.call.expect(1) T.set("held", nil) aft.call.close()
  T.value("they need", string.format("%.0f s with %d people near", aft.call.coming.total / 1000, #vh.nearby_people(80, 32)))
  T.wait(1500) T.shot("witness-2-on-the-way")
  T.game("the line at the top counts", (T.task("arrival")) ~= nil)
  aft.call.coming.till = vh.ticks() + 1500
  T.till(6000, function() return vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", s.me()) > 0 end)
  T.game("then the star is there", vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", s.me()) == 1, vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", s.me()) .. " stars")
  T.wait(1500) T.shot("witness-3-here")
end)
T.case("the game's own answers", function()
  T.toggle("No witness, no stars", false) T.toggle("Stand still to give up", false)
  local function stars() return vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", ME) end
  T.later(function() vh.native("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ME) end)
  vh.native("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ME, 1)
  T.till(2000, function() return stars() > 0 end)
  T.game("a star of this mod reaches the game", stars() == 1, stars() .. " stars")
  vh.native("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ME)
  T.till(2000, function() return stars() == 0 end)
  T.game("and the mod can take it back", stars() == 0, stars() .. " stars")
  local near = vh.nearby_people(80, 32)
  if #near == 0 then return T.skip("people in the street", "nobody is near") end
  local names = 0
  for _, p in ipairs(near) do if vh.model_name(vh.model_key(p)) then names = names + 1 end end
  local told, mine = 0, 0
  for _, e in ipairs(near) do local v = vh.native("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", e, ME, true, true) if type(v) == "boolean" then told = told + 1 end if v then mine = mine + 1 end end
  T.game("the game says of everybody near whether you hurt them, and you hurt nobody", told == #near and mine == 0, told .. " of " .. #near .. " answered, " .. mine .. " hurt")
  T.game("people have model names: that is how an officer is known", names > 0, names .. " of " .. #near)
end)
-- Cases of real_test.lua, only in the real game; named here because the menu looks for their names in this file:
--   T.case("for real: on your knees")
--   T.case("for real: you obey, do they stop shooting")
--   T.case("for real: first aid, and the stars come back")
-- And those of tackled_test.lua, spiked_test.lua and known_test.lua, for the same reason (tests/rounds_cases_test.py):
--   T.case("tackled: ")
--   T.case("spiked: ")
--   T.case("describes: ")
load(vh.read_file("better-life/parts/police-supremacy/real_test.lua") or vh.read_file("parts/police-supremacy/real_test.lua") or vh.read_file("real_test.lua"), "=real_test.lua")()(T)

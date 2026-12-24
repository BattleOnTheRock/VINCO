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
  IS_ENTITY_A_MISSION_ENTITY = function(e) return e.mission or false end,
  GET_VEHICLE_PED_IS_USING = function(e) return as(e.car) end,
  GET_PED_IN_VEHICLE_SEAT = function(e) if e == W.car then return ME end return as(e.driver) end,
  IS_VEHICLE_STOLEN = function(e) return e.stolen or false end,
  IS_PED_SHOOTING = function(e) return e.shoots or false end,
  IS_PED_JACKING = function(e) return e.jacks or false end,
  IS_PED_IN_MELEE_COMBAT = function(e) return e.melee or false end,
  IS_PED_IN_COMBAT = function(e, t) return e.fights ~= nil and (e.fights == t or e.fights == "me" and t == ME) end,
  IS_PED_HUMAN = function(e) return not e.animal end,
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
  T.fake("PED::_GET_PED_DRUNKNESS", function() return W.drunk end)
  T.fake("_UNNAMED::_0xA0567FFC02A30D36", function() return W.phone end)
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
  T.fakeVh("outfit", function() return {pieces = 3, known = 3, warm = .5, jacket = false, mask = false, uniform = W.uniform} end)
  T.fakeVh("wears", function() return W.clothes or {1, 2, 3, 4} end)
  T.fakeVh("mission", function() return W.mission end)
  T.fakeVh("say", function(e, what) W.said = e.who.name .. " " .. what return true end)
  T.fakeVh("log", function(text) W.logs[#W.logs + 1] = tostring(text) vh.log(text) end)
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
  T.purse(5000)
  T.mark()
end
local function marked() for _, m in ipairs(W.marks) do if m then return m.name end end return nil end
local function tick(times) for _ = 1, times or 1 do T.set("nextTick", 0) T.set("nextLook", 0) T.wait(60) end end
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
    if not s then return true end
    if s.state == "signal" then s.still = 6 else s.till = 0 end
    tick()
  end
  return false
end
local function paid() return 5000 - T.purse() end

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

T.case("an officer in a car stops behind yours", function()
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

T.case("every offence and its price", function()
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

T.case("only what an officer sees", function()
  street()
  local cop = officer(40)
  for _, o in ipairs({{"behind a wall", {blind = true}, false}, {"too far away", {far = 70}, false}, {"dead", {dead = true}, false}, {"in view", {}, true}}) do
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

T.case("where speeding begins", function()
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

T.case("switches of the traffic rows", function()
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

T.case("warning, fines and what else an officer finds", function()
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
end)

T.case("routine checks and the search", function()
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

T.case("with Economy: papers, bills and points", function()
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

T.case("the papers of the car he stopped", function()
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

T.case("the search finds a gun", function()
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

T.case("driving on, driving away", function()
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

T.case("in a mission", function()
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
T.case("a fight near an officer ends in cuffs, without a shot", function()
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
  T.wait(8200) T.ok("both stand and wait", did("TASK_STAND_STILL", "thug") >= 1 and did("TASK_STAND_STILL", "officer") + did("TASK_GO_TO_ENTITY", "officer") >= 1, all())
  T.emit("suspect_state", {who = "thug", state = "here"}) T.emit("suspect_state", {who = "thug", state = "taken"}) T.wait(200)
  T.ok("the officer goes back to work", T.says("Last arrest") == "taken away in a patrol car" and did("TASK_WANDER_STANDARD", "officer") == 1 and did("UNCUFF_PED", "thug") == 0, all())
  T.ok("nobody was shot at", did("TASK_COMBAT_PED") == 0, all())
  thug.melee = true W.did = {} tick(3)
  T.ok("the same person is not taken twice", T.says("Criminal") == "none" and #W.did == 0, all())
end)

T.case("an arrest without the patrol car", function()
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

T.case("who runs, who shoots", function()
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

T.case("whom they leave alone", function()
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
T.case("stand still to give up", function()
  street({stars = 1})
  local cop = officer(15)
  T.set("levelWas", 1)
  local from = vh.ticks()
  T.till(8000, function() return W.stars == 0 end)
  local took = vh.ticks() - from
  T.ok("one star, five seconds: $250 and it is over", W.stars == 0 and paid() == 250 and took > 4000 and took < 7000, "$" .. paid() .. " after " .. took .. " ms, " .. T.notices())
  T.ok("he said what to do", T.told("hands where we can see them"), T.notices())
  local function wait10(stars) forget() T.purse(5000) W.stars = stars T.set("levelWas", stars) tick(12) return W.stars end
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
  T.toggle("Stand still to give up", false)
  T.ok("switched off", wait10(1) == 1, W.stars .. " star")
end)

T.case("giving up, with Prison", function()
  street()
  officer(15)
  local on = true
  T.fakeVh("better", {running = function(id) return id == "prison" and on end, level = function() end})
  local function surrender() forget() T.purse(5000) T.mark() W.stars = 1 T.set("levelWas", 1) tick(12) return T.get("offer") end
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

T.case("the arrest as a scene", function()
  street()
  local cop = officer(15)
  local city, prison = true, false
  T.fakeVh("better", {running = function(id) return id == "city-services" and city or id == "prison" and prison end, level = function() end})
  T.toggle("Arrest as a scene", true)
  local given = T.need("count").given
  local function surrender()
    forget() T.purse(5000) T.mark() W.stars = 1 W.most = 5 T.set("levelWas", 1) given = T.need("count").given tick(12)
    return T.sent("own_arrest")
  end
  local function say(state, more) local v = {state = state} for k, x in pairs(more or {}) do v[k] = x end T.emit("own_arrest_state", v) T.wait(100) tick() end
  local function ended() local _, v = T.sent("own_arrest_end") return v and v.how end
  local n, v = surrender()
  T.ok("City services is asked, once, and nothing is paid yet", n == 1 and v.fine == 250 and v.level == 1 and v.ride == "part" and v.talk == true and v.officer == "officer" and paid() == 0 and W.stars == 0, T.notices())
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

T.case("no shots at the unarmed", function()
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

T.case("other clothes shake them off", function()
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

T.case("a police uniform fools them", function()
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
T.case("no witness, no stars", function()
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

T.case("stopping the call", function()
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

T.case("paying the witness", function()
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

T.case("blood on you", function()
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
  W.stars = 0 forget() T.mark() blood(60) tick() cop.blind = true tick()
  T.ok("out of sight: they lose interest", W.stars == 0 and T.told("lost interest"), T.notices())
  cop.blind = nil forget() T.mark() blood(60) W.car = {name = "your car"} tick(2)
  T.ok("in a car nobody sees it", not T.told("stares"), T.notices())
  W.car = nil T.toggle("Blood makes officers curious", false) blood(60) tick(2)
  T.ok("switched off", not T.told("stares"), T.notices())
end)

-- ---------------------------------------------------------------------------------------------------- measuring, tests, the end
-- the game makes three stars of one when an officer looks on (2026-12-22): the street does the same here
T.case("one star stays one", function()
  street({eager = true})
  local star = T.need("star")
  star("a test")
  T.ok("one star is meant and one comes", W.stars == 1 and W.most == 1, W.stars .. " stars, most possible " .. W.most)
  T.wait(3200)
  T.ok("a moment later the game may give more again", W.most == 5 and W.stars == 1, "most possible " .. W.most)
  W.stars = 2 star("a test")
  T.ok("with stars already up nothing is held", W.most == 5, "most possible " .. W.most)
  W.stars, W.most = 0, 0 star("a test")
  T.ok("never wanted stays never wanted", W.stars == 0 and W.most == 0, "most possible " .. W.most)
  W.most = 5 star("a test") W.most = 0 T.wait(3200)
  T.ok("set by somebody else meanwhile: left alone", W.most == 0, "most possible " .. W.most)
end)

T.case("measuring only watches", function()
  street()
  T.press("Test: one arrest order")
  T.ok("the order needs Measure", T.told("switch Measure on first"), T.notices())
  local cop = officer(20)
  T.fake("LAW::GET_WANTED_SCORE", 0) T.fake("_UNNAMED::_0xC6083B9EAAA46238", -1) T.fake("MISC::_0x6CD3654A4EA32D06", 0) T.fake("_UNNAMED::_0xD12B57E626BBC4B2", 0)
  T.fake("LAW::ARE_WITNESSES_ACTIVE", false) T.fake("TASK::IS_PED_BEING_ARRESTED", 0)
  local thug = person("thug", 25, {melee = true, score = 5, incident = 7})
  W.cars = {{name = "ambulance", model = "ambulance"}, {name = "coupe", model = "coupe"}}
  T.toggle("Measure (the mod only watches)", true)
  local function second(times) for _ = 1, times or 1 do T.get("gauge").next = 0 tick() end end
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

T.case("the test buttons", function()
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

T.case("switched off, dead or loaded in the middle", function()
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
local function stopFor(speed) T.set("calmUntil", 0) T.set("checkedCar", nil) T.set("lastSpeed", 0) drive(speed) tick(2) return through() end

T.case("the record: what, where, who, and it gets dearer", function()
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

T.case("the record forgets", function()
  street() days()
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

T.case("not paid: two reminders, a warrant, an arrest", function()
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
  T.ok("the next stop ends in an arrest: $750 fine is not asked, $500 and what is owed", T.told("there is a warrant for you") and T.told("gave yourself up. Fine: $600") and paid() == 600, "$" .. paid() .. ", " .. T.notices())
  T.ok("and the warrant is gone", not book.book.warrant and book.due() == 0, T.says("Warrant"))
  T.purse(50) book.clear() stopFor(36) for _ = 1, 3 do next_day() end
  T.purse(5000) T.mark() T.emit("doc_do", {from = "police-supremacy", id = "record", act = "pay"}) T.wait(60)
  T.ok("paid on the phone: no debt, no warrant", paid() == 100 and book.due() == 0 and not book.book.warrant and T.told("The warrant is gone"), T.notices())
end)

T.case("the record after a load, and what others say", function()
  street() days()
  local book = T.need("book")
  local old = book.book.no
  T.emit("offence", {id = "t:1", from = "traffic-law", what = "speeding, a camera", grade = 1, seen = "camera", evidence = 60, fine = 90, area = "Ocean Beach", day = 5}) T.emit("offence", {id = "t:1", from = "traffic-law", what = "speeding, a camera", grade = 1}) T.wait(60)
  T.ok("an offence of another mod is kept, once", #book.list == 1 and book.list[1].area == "Ocean Beach" and book.list[1].from == "traffic-law", #book.list)
  T.emit("offence", {from = "x", what = 7}) T.emit("offence", "rubbish") T.emit("record_set", "rubbish") T.wait(60) T.ok("rubbish is left out", #book.list == 1, #book.list)
  T.emit("record_set", {id = "t:1", state = "court"}) T.emit("record_set", {probation = 4}) T.emit("record_set", {warrant = true}) T.wait(60)
  T.ok("the court sets state, probation and a warrant", book.list[1].state == "court" and book.probation() == 4 and book.book.warrant == true, T.says("On probation"))
  book.save()
  local again = load(vh.read_file("better-life/parts/police-supremacy/record.lua") or vh.read_file("parts/police-supremacy/record.lua") or "", "=record2")
  if again then
    local two = again()(T.need("_ENV").vh, "police-supremacy", {day = T.need("S").day, area = function() return "x" end})
    T.ok("read again from the store: the same", #two.list == 1 and two.list[1].id == "t:1" and two.list[1].state == "court" and two.probation() == 4 and two.book.warrant == true, #two.list)
  else T.skip("read again from the store", "the file cannot be read here") end
  clock.d = 1 book.book.seen = T.need("S").day() + 5 book.list[1].day = T.need("S").day() + 5 book.tick(true)
  T.ok("an older save: nothing lies in the future", book.list[1].day == T.need("S").day(), book.list[1].day)
  W.mission = true T.toggle("Also in missions", true) officer(40) drive(36) tick(2) through()
  T.ok("what the story makes you do is not in the record", #book.list == 1, #book.list)
  T.value("entries ever", old)
end)

T.case("officers know you again", function()
  street() days() local cop = officer(40)
  T.set("checkedCar", nil) stopFor(36)
  local f = T.need("beat").officer(as(cop))
  T.ok("he has a name and remembers the fine", #f.name > 2 and f.met == 1 and f.bad == 1 and T.says("Officers who know you") == "1", f.name)
  local n, k = T.sent("known_add") T.ok("he is somebody you know now", n == 1 and k.name == "Officer " .. f.name, k and k.name)
  W.logs = {} stopFor(36) T.ok("the second time he knows you", logged(f.name .. " who knows you"), W.logs[1])
  W.dice = 60 T.slide("Just a warning", 100) T.set("calmUntil", 0) T.set("checkedCar", nil) T.need("book").clear() T.purse(5000) stopFor(36)
  T.ok("and warns only half as often", paid() == 150, "$" .. paid())
end)

T.case("the part Traffic stop does the stop", function()
  street() days() officer(40)
  T.fakeVh("better", {running = function(id) return id == "traffic-stop" end})
  drive(36) tick(2)
  local n, a = T.sent("stop_ask")
  T.ok("it is asked, with all fields", n == 1 and a.from == "police-supremacy" and a.what == "speeding" and a.fine == 150 and a.grade == 1 and #a.id > 3, a and a.what)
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
  W.stars = 0 forget() T.purse(5000) T.mark() drive(36) tick(2) a = select(2, T.sent("stop_ask")) T.emit("stop_state", {id = a.id, state = "talk"}) T.wait(60) T.emit("stop_state", {id = a.id, state = "over", result = "arrest"}) T.wait(1700)
  T.ok("an arrest there: what it costs comes from here", paid() == 500 and T.told("gave yourself up"), "$" .. paid() .. ", " .. T.notices())
end)

T.case("papers as the part Licence says", function()
  street() officer(40)
  local function lic(kinds) T.emit("licence", {kinds = kinds, points = 0}) T.wait(60) end
  lic({car = "suspended"}) stopFor(36) T.ok("suspended: $300 more", paid() == 450 and T.told("no valid licence"), "$" .. paid())
  forget() T.purse(5000) lic({car = "valid"}) stopFor(36) T.ok("valid: only the speed", paid() == 150, "$" .. paid())
  T.ok("points go out as licence_set, too", select(2, T.sent("licence_set")).points == 3, T.sent("licence_set"))
end)

T.case("a forged card of the part Licence", function()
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

T.case("a flight that Traffic stop tells as a ticket", function()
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
end)

T.case("the police chase others", function()
  street()
  local cop, racer = officer(40), person("racer", 60)
  cop.car = {name = "police car", model = "police", driver = cop, at = cop.at} racer.car = {name = "fast car", model = "fast", driver = racer, at = racer.at}
  W.cars = {racer.car}
  T.fakeVh("story_person", function() return false end)
  ASK.GET_ENTITY_SPEED = function(e) return e == W.car and W.speed or e.speed or 0.0 end
  racer.car.speed, cop.car.speed = 40.0, 20.0
  local beat = T.need("beat") T.set("misses", 0, "=beat") T.set("nextHunt", 0, "=beat")
  T.wait(1200) T.ok("off: nobody cares", beat.hunt() == nil and did("TASK_VEHICLE_CHASE") == 0, all())
  T.toggle("They also chase others", true) T.wait(3000)
  T.ok("an officer in a car goes after them", beat.hunt() ~= nil and did("TASK_VEHICLE_CHASE", "officer") == 1, all())
  cop.at.x = racer.at.x - 15 beat.hunt().since = vh.ticks() - 7000 T.wait(1200)
  T.ok("close behind: they are stopped", did("BRING_VEHICLE_TO_HALT", "fast car") == 1, all())
  beat.hunt().till = 0 T.wait(1200)
  T.ok("a ticket, and both drive on", beat.hunt() == nil and T.told("got a ticket") and did("TASK_VEHICLE_DRIVE_WANDER", "officer") == 1 and did("TASK_VEHICLE_DRIVE_WANDER", "racer") == 1, T.notices())
  for i = 1, 3 do T.set("nextHunt", 0, "=beat") cop.car.speed = 0.0 T.wait(1700) if beat.hunt() then beat.hunt().since = vh.ticks() - 13000 end T.wait(1200) end
  T.ok("the game does not play along three times: it stops trying", T.get("misses", "=beat") == 3 and beat.hunt() == nil, T.get("misses", "=beat"))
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

-- ---------------------------------------------------------------------------------------------------- only the game knows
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
  T.game("people have model names: that is how an officer is known", names > 0, names .. " of " .. #near)
end)

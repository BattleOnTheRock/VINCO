-- Test of Prison (docs/mod-tests.md): the whole course with a made-up arrest. Nobody is moved, no row of the menu is switched and
-- bail comes out of the test's purse. What the real station and the real yard do is the release test "Prison: station and yard"
-- (menu/custody_probe.inc), which uses "Try it" and never a real arrest.
local MOVE, FREEZE, HAND = "ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "ENTITY::FREEZE_ENTITY_POSITION", "WEAPON::SET_CURRENT_PED_WEAPON"
local EMPTY, PISTOL = 0x5595784F, 0x1B06D571
local s                                          -- the situation
local function xyz(p) return {x = p.x, y = p.y, z = p.z} end
-- As a part of Better Life its values are kept under "prison.", as a single mod under their own names.
local function stored(k) local v = vh.store.get("prison." .. k, nil) if v == nil then v = vh.store.get(k, nil) end return v end
local function forget(k) vh.store.delete("prison." .. k) vh.store.delete(k) end
local function begin(try)
  T.need("close")("the next case")
  s = {quick = s ~= nil, at = {x = 10, y = 20, z = 5}, stars = 0, hand = PISTOL, rows = {["Never wanted"] = false, ["Police ignore you"] = false}, moves = {}, lastStars = 0}
  s.home = xyz(s.at)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return s.at end)
  T.fake(MOVE, function(_, p) s.at = xyz(p) s.moves[#s.moves + 1] = xyz(p) end)
  T.fake(FREEZE, function(_, on) s.frozen = on end)
  T.fake(HAND, function(_, w) s.hand = w end)
  T.fake("ENTITY::GET_ENTITY_HEADING", 1.5)
  T.fake("ENTITY::SET_ENTITY_HEADING", function(_, h) s.heading = h end)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
  T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil)
  T.fake("ENTITY::IS_ENTITY_DEAD", function() return s.dead == true end)
  T.fake("PED::IS_PED_ON_FOOT", function() return not s.car end)
  T.fake("PED::IS_PED_SHOOTING", function() return s.shoots == true end)
  T.fake("PED::IS_PED_IN_MELEE_COMBAT", false)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return s.stars end)
  T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() s.stars = 0 s.cleared = true end)
  T.fake("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", function(_, v) s.stars, s.raised = v, v end)
  T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED", function() return s.arrested == true end)
  T.fake("PLAYER::IS_PLAYER_BEING_ARRESTED_C7F3", false)
  T.fake("TASK::IS_PED_BEING_ARRESTED", 0)
  T.fake("TASK::IS_PED_CUFFED", function() return s.cuffed == true end)
  T.fake("CAM::IS_SCREEN_FADED_OUT", function() return s.black == true end)
  T.fake("CAM::IS_SCREEN_FADING_OUT", false)
  T.fake("DLC::GET_IS_LOADING_SCREEN_ACTIVE", false)
  T.fakeVh("native", function(name, ...)          -- somebody made up answers for themselves
    local e = ...
    if name == "PLAYER::PLAYER_PED_ID" and s.other then return s.other end
    if type(e) == "table" and e.who then
      if name == MOVE then e.at = xyz(select(2, ...)) end
      local v = e[name:match("::(.*)")]
      if type(v) == "function" then return v(...) end
      return v
    end
    return vh.native(name, ...)
  end)
  if s.quick then T.fakeVh("wait", function(ms) return vh.wait(math.min(ms, 16)) end) end   -- the ways are short after the first case
  T.fakeVh("model_key", function(e) return type(e) == "table" and 5 or vh.model_key(e) end)
  T.fakeVh("mission", function() return s.mission == true end)
  T.fakeVh("weapon", function() return s.hand end)
  T.fakeVh("nearby_people", function() return {} end)
  s.things, s.spawned, s.minute = {}, 0, 600
  local function made(model) if s.noSpawn then return nil end s.spawned = s.spawned + 1 local e = {who = model} s.things[e] = true return e end
  T.fakeVh("find_model", function(name) return name end)
  T.fakeVh("spawn_object", made)
  T.fakeVh("spawn_ped", made)
  T.fakeVh("delete", function(e) s.things[e] = nil return true end)
  T.fake("PED::GET_PED_SOURCE_OF_DEATH", nil)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.fake("ENTITY::SET_ENTITY_HEALTH", function(_, h) s.health = h end)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 5) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", 3)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return s.minute // 60 end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return s.minute % 60 end)
  T.fakeVh("dim", function(v) s.dark = v end)
  T.fakeVh("row_state", function(_, r) if s.noRows then return nil, "no row" end return true, s.rows[r] end)
  T.fakeVh("row", function(tab, r, v) if tab ~= "Wanted" or s.rows[r] == nil then return nil, "no row" end s.rows[r] = v return true, v end)
  T.later(function() T.need("close")("the test is over") forget("open") T.set("arrest", nil) T.set("question", nil) end)
  T.keep(T.need("was"))
  forget("open")
  T.set("starsAt", -99999)
  T.need("watchTick")() T.wait(20)               -- the watch has seen a quiet moment
  T.purse(1000, 5000)
  T.mark()
  if s.day == nil and T.need("cfg").day then T.toggle("A day with roll call, work and yard", false) end      -- the cases of before 0.5: the short course
  if try then T.press("Try it") T.till(4000, function() local c = T.get("c") return c and not c.moving end) end
  return T.get("c")
end
local function near(p, q, m) return math.abs(p.x - q.x) < (m or 1) and math.abs(p.y - q.y) < (m or 1) end
local function where() return string.format("%.0f %.0f %.1f", s.at.x, s.at.y, s.at.z) end
local function over() return T.till(8000, function() return T.get("c") == nil end) end
local function things() local k = 0 for _ in pairs(s.things) do k = k + 1 end return k end
local HOSPITAL = {x = -2551, y = -3380, z = 9}
local function die(back)                         -- the game's own course: down, dark, its hospital a few hours later, light. back(): what is different
  s.dead = true T.emit("player_died") T.wait(260)
  s.black = true T.wait(260)
  s.dead, s.at, s.stars, s.health, s.minute = false, xyz(HOSPITAL), 0, 100, s.minute + 240
  if back then back() end
  T.emit("player_spawned") T.wait(260)
  s.black = false
end
local function skipSave() T.wait(400) local c = T.get("c") if c and c.down and c.down.calm then c.down.calm = c.down.calm - 9500 end end   -- the first case waits for all of it
local function inBed() return T.till(16000, function() local c = T.get("c") return c and c.place == "infirmary" and not c.moving end) end
local function toYard()
  T.need("c").left = T.need("c").stationTill
  return T.till(5000, function() local c = T.get("c") return c and c.place == "yard" and not c.moving end)
end
local function allBack(what)                      -- what every way out has to give back
  T.wait(100)
  local r = s.rows
  T.ok(what .. ": nothing is left behind", T.get("c") == nil and s.frozen ~= true and (s.dark or 0) == 0 and T.task("custody") == nil and r["Never wanted"] == false and r["Police ignore you"] == false and T.panel() == nil,
    string.format("frozen %s, dark %s, line %s, rows %s %s, panel %s", tostring(s.frozen), tostring(s.dark), tostring(T.task("custody")), tostring(r["Never wanted"]), tostring(r["Police ignore you"]), tostring(T.panel() and T.panel().text)))
  T.ok(what .. ": no bed and no medic stay behind", things() == 0, things() .. " of " .. s.spawned)
end
local function use(id)                           -- walk to a thing to do and use it
  local job
  for _, list in pairs(T.need("JOBS")) do for _, j in ipairs(list) do if j.id == id then job = j end end end
  s.at = xyz(job)
  T.till(1000, function() return T.need("c").prompts[id] end)
  T.need("startJob")(job)
end

T.case("the whole course, as a try", function()
  local c = begin(true)
  local station, yard = T.need("STATION"), T.need("YARD")
  if not T.ok("in the police station", c and c.place == "station" and near(s.at, station), where()) then return end
  T.ok("Never wanted and Police ignore you are on, from the station on", s.rows["Never wanted"] and s.rows["Police ignore you"])
  T.wait(1500)
  T.ok("no weapon in the hand", s.hand == EMPTY, string.format("%X", s.hand))
  T.ok("the line at the top", (T.task("custody") or ""):find("Police station", 1, true) ~= nil and (T.task("custody") or ""):find("2:5", 1, true) ~= nil, tostring(T.task("custody")))
  T.ok("the place you came from is noted", (stored("open") or {}).x == 10)
  local _, e = T.sent("custody")
  T.ok("the other parts are told", e and e.on == true and e.place == "station" and T.sent("event_running") > 0)
  T.ok("after a third of the sentence, a minute at most: the yard", c.stationTill == 120000 and toYard() and near(s.at, yard), where())
  T.ok("Never wanted and Police ignore you are on there", s.rows["Never wanted"] and s.rows["Police ignore you"])
  T.wait(300)
  T.need("c").left = 300
  T.ok("it ends", over())
  T.ok("back where you were, looking the same way", near(s.at, s.home) and s.at.z == 5 and s.heading == 1.5, where())
  T.ok("the weapon is in the hand again", s.hand == PISTOL, string.format("%X", s.hand))
  T.ok("nothing was paid", vh.cash() == 1000 and vh.bank() == 5000)
  T.ok("no place is noted any more", stored("open") == nil)
  allBack("served")
end)
T.case("things to do shorten it", function()
  local c = begin(true)
  local n = 0 for _ in pairs(c.prompts) do n = n + 1 end
  T.wait(300) n = 0 for _ in pairs(c.prompts) do n = n + 1 end
  T.ok("three in the station", n == 3, tostring(n))
  use("floor")
  local before = c.left
  T.wait(500)
  T.ok("the line says what to do", (T.task("custody") or ""):find("Mopping the floor", 1, true) ~= nil and next(c.prompts) == nil, tostring(T.task("custody")))
  T.ok("it takes twelve seconds", math.abs(c.job.till - vh.ticks() - 11500) < 300, tostring(c.job.till - vh.ticks()))
  c.job.till = vh.ticks() + 1500                  -- ten of them are left out
  T.till(4000, function() return c.done.floor end)
  T.near("the work takes twenty off, and the time itself", (before - c.left) / 1000, 22, 1)
  T.wait(300)
  T.ok("each only once", c.prompts.floor == nil and c.prompts.forms ~= nil)
  use("forms") T.wait(300)
  before = c.left
  s.at = {x = s.at.x - 6, y = s.at.y, z = s.at.z} T.wait(400)
  T.ok("who walks away gets nothing", not c.done.forms and c.job == nil and before - c.left < 1500 and T.told("walked away"), T.notices())
end)
T.case("the guards come into the yard", function()
  begin(true)
  T.ok("in the yard", toYard())
  s.stars = 4
  T.ok("back in the station", T.till(5000, function() local c = T.get("c") return c and c.place == "station" and not c.moving end) and near(s.at, T.need("STATION")), where())
  T.ok("the stars of the yard are gone, the rows stay on", s.stars == 0 and s.cleared and s.rows["Never wanted"] and s.rows["Police ignore you"])
  T.ok("it is written down", (stored("yard") or ""):find("guards came", 1, true) ~= nil and T.says("The yard last time"):find("guards", 1, true) ~= nil, T.says("The yard last time"))
  T.wait(1300)
  T.ok("and the yard stays closed", T.need("c").place == "station" and T.need("c").yardShut == true)
  begin(true)
  toYard()
  local guard = {who = "a guard", GET_ENTITY_COORDS = {x = s.at.x + 9, y = s.at.y, z = s.at.z}, GET_PED_RELATIONSHIP_GROUP_HASH = vh.joaat("cop"), IS_PED_IN_COMBAT = false}
  T.fakeVh("nearby_people", function() return {guard} end)
  T.wait(1200)
  T.ok("a guard who only stands there is none of our business", not T.need("c").yardShut)
  guard.IS_PED_IN_COMBAT = true
  guard.CLEAR_PED_TASKS = function(e) if not e.wild then e.IS_PED_IN_COMBAT = false end end
  T.wait(1000)
  T.ok("one who goes for you is stopped, and the yard stays open", not T.need("c").yardShut and T.need("c").place == "yard" and T.need("c").calms == 1, T.notices())
  guard.wild, guard.IS_PED_IN_COMBAT = true, true
  T.wait(2600)
  T.ok("one who does not let go is enough without stars", T.need("c").yardShut == true, T.notices())
end)
T.case("officers in the station", function()
  begin(true)
  T.wait(2500)
  s.stars = 1
  T.ok("without your doing: home, no stars", over() and near(s.at, s.home) and s.stars == 0, where() .. ", " .. s.stars)
  begin(true)
  T.wait(2300)
  s.shoots = true T.wait(300) s.shoots, s.stars = false, 2
  T.ok("you started it: home, but the stars are yours", over() and near(s.at, s.home) and s.stars == 2, where() .. ", " .. s.stars)
  T.wait(900)
  T.ok("and not more of them", s.stars == 2 and not s.raised)
  allBack("after a fight")
end)
T.case("an officer who turns on you", function()
  local c = begin(true)
  c.lookAt = 0
  local o = {who = "an officer", GET_ENTITY_COORDS = {x = s.at.x + 1, y = s.at.y, z = s.at.z}, GET_PED_RELATIONSHIP_GROUP_HASH = vh.joaat("cop"), IS_PED_IN_COMBAT = false, DOES_ENTITY_EXIST = true, cleared = 0}
  o.SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = function(e, on) e.blocked = on end
  o.CLEAR_PED_TASKS = function(e) e.cleared = e.cleared + 1 if not e.wild then e.IS_PED_IN_COMBAT = false end end
  T.fakeVh("nearby_people", function() return {o} end)
  T.wait(1200)
  T.ok("one who only stands there is left alone", o.blocked == nil and o.cleared == 0 and c.calms == 0)
  T.fake("PED::IS_PED_IN_MELEE_COMBAT", true)     -- whoever is attacked is in a fight as well
  o.IS_PED_IN_COMBAT = true T.wait(900)
  T.ok("stopped, and the sentence goes on", T.get("c") == c and not c.leaving and o.blocked == true and o.cleared == 1 and c.calms == 1, o.cleared .. " times, " .. c.calms)
  o.IS_PED_IN_COMBAT = true T.wait(900)
  T.ok("a second time as well, and that is no attack of yours", T.get("c") == c and not c.leaving and o.cleared == 2 and c.calms == 1, o.cleared .. " times, " .. c.calms)
  T.fake("PED::IS_PED_IN_MELEE_COMBAT", false)
  T.press("Stop it") T.ok("home", over() and near(s.at, s.home), where())
  T.ok("the officer has a mind again", o.blocked == false) allBack("a calmed officer")
  begin(true) T.fakeVh("nearby_people", function() return {o} end) T.need("c").lookAt = 0
  o.IS_PED_IN_COMBAT = true T.wait(900)
  o.HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = true s.stars = 0
  T.ok("hit him, and it is over, also when he does not hit back", over() and near(s.at, s.home) and T.told("you started a fight") and o.blocked == false, T.notices())
  T.wait(900)
  T.ok("and two stars, which Never wanted had kept away", s.stars == 2 and s.raised == 2, tostring(s.raised))
  o.HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = nil
  begin(true) T.fakeVh("nearby_people", function() return {o} end) T.need("c").lookAt = 0
  o.IS_PED_IN_COMBAT = true T.wait(900)
  T.need("atOnce")() T.ok("switched off: a mind again at once", o.blocked == false)
  begin(true) T.fakeVh("nearby_people", function() return {o} end) T.need("c").lookAt = 0
  o.wild, o.IS_PED_IN_COMBAT = true, true T.wait(700)
  T.ok("one who does not let go: a moment", T.get("c") ~= nil and not T.need("c").leaving)
  T.ok("then home, no stars", over() and near(s.at, s.home) and s.stars == 0 and T.told("something went wrong") and o.blocked == false, T.notices())
  allBack("an officer who does not let go")
end)
T.case("walking away", function()
  begin(true)
  s.at = {x = s.at.x + 40, y = s.at.y, z = s.at.z} T.wait(500)
  T.ok("a warning first", (T.task("custody") or ""):find("Go back", 1, true) ~= nil, tostring(T.task("custody")))
  T.ok("you have five seconds", vh.ticks() - T.need("c").outAt < 1000) T.need("c").outAt = T.need("c").outAt - 3500
  T.ok("then back in the room", T.till(9000, function() return near(s.at, T.need("STATION")) end) and T.get("c") ~= nil, where())
  T.till(3000, function() return not T.need("c").moving end)
  toYard()
  s.at = {x = s.at.x + 80, y = s.at.y, z = s.at.z} T.wait(300) T.need("c").outAt = T.need("c").outAt - 4500 T.till(9000, function() return near(s.at, T.need("YARD")) end)
  T.till(3000, function() return not T.need("c").moving end)
  T.press("Stop it")
  T.ok("brought back in the yard, and out again", over() and near(s.at, s.home), where())
  allBack("after the yard twice")
  begin(true)
  s.at = {x = 900, y = 900, z = 5}
  T.ok("moved far away by something else: over, and you stay there", over() and s.at.x == 900, where())
  allBack("moved away")
end)
T.case("the ways out", function()
  begin(true) T.press("Stop it")
  T.ok("stop: home", over() and near(s.at, s.home), where()) allBack("stop")
  begin(true) toYard() s.mission = true
  T.ok("a mission: home", over() and near(s.at, s.home), where()) allBack("mission")
  begin(true) toYard()
  s.arrested = true
  T.ok("a real arrest: over at once", over() and near(s.at, T.need("YARD")), where()) allBack("real arrest")
  s.black = true T.wait(300) s.black, s.arrested, s.at = false, false, {x = 600, y = 0, z = 5} T.wait(400)
  T.need("arrest").calm = T.need("arrest").calm - 11500 T.wait(1000)
  T.ok("and nobody asks for a second sentence", T.panel() == nil and T.get("arrest") == nil, T.notices())
  begin(true) toYard() T.emit("player_spawned") s.mission = true T.wait(3400)
  T.ok("a mission in the prison is left alone", near(s.at, T.need("YARD")) and T.get("c") == nil and stored("open") == nil, where())
  begin(true) toYard() T.emit("player_spawned") T.wait(100)
  T.ok("a load that ends in the yard: over", T.get("c") == nil and (stored("open") or {}).x == 10)
  T.ok("and home three seconds later", T.till(9000, function() return near(s.at, s.home) and T.get("c") == nil end), where()) allBack("load")
  T.ok("no place noted any more", stored("open") == nil)
  begin(true) T.emit("player_spawned") s.at = {x = 700, y = 0, z = 5} T.wait(3400)
  T.ok("a load that ends elsewhere: you stay there", s.at.x == 700 and T.get("c") == nil and stored("open") == nil, where())
end)
T.case("death in the station", function()
  local c = begin(true)
  T.wait(500)
  local left, moves = c.left, #s.moves
  s.dead = true T.emit("player_died") T.wait(1000)
  T.ok("the sentence does not end", T.get("c") == c and c.down ~= nil and (T.task("custody") or ""):find("infirmary", 1, true) ~= nil, tostring(T.task("custody")))
  T.ok("the game's own course is left alone", #s.moves == moves and s.frozen ~= true and (s.dark or 0) == 0)
  s.black = true T.wait(2000)
  T.ok("however long it takes", #s.moves == moves and c.down ~= nil)
  T.mark()
  s.dead, s.at, s.health, s.minute = false, xyz(HOSPITAL), 100, s.minute + 240 T.emit("player_spawned") T.wait(1000)
  local _, bill = T.sent("hospital_bill")
  T.ok("no bill for a hospital you do not see", bill and bill.amount == 0)
  s.black = false T.wait(1000)
  T.ok("the game may still save", near(s.at, HOSPITAL) and (s.dark or 0) == 0)
  T.ok("ten seconds in all", c.down.calm ~= nil and vh.ticks() - c.down.calm < 1500) c.down.calm = c.down.calm - 4500
  T.wait(3000)
  T.ok("dark by then, and not moved yet", near(s.at, HOSPITAL) and s.dark == 1 and s.frozen == true)
  T.ok("then the infirmary", inBed() and near(s.at, T.need("SICKBAY")) and s.frozen == false and s.dark == 0, where())
  T.ok("bed, screen, trolley, monitor and a medic", things() == 5, tostring(things()))
  local floor, wrong = T.need("SICKBAY").floor, {}
  for e in pairs(s.things) do if math.abs(e.at.z - floor - (e.who:find("medicalstaff", 1, true) and 1 or 0)) > 0.01 then wrong[#wrong + 1] = e.who .. " " .. e.at.z end end
  T.ok("on the floor, and you beside them", #wrong == 0 and math.abs(s.at.z - floor - 1) < 0.01, table.concat(wrong, ", "))
  T.ok("full health", s.health == 200, tostring(s.health))
  T.ok("being dead did not count", left - c.left < 1500, tostring(left - c.left))
  T.wait(300)
  T.ok("the page and the line say where", T.says("Sentence"):find("infirmary", 1, true) ~= nil and (T.task("custody") or ""):find("looked after", 1, true) ~= nil, T.says("Sentence") .. " / " .. tostring(T.task("custody")))
  left = c.left
  T.wait(3000)
  T.near("the time in bed counts", (left - c.left) / 1000, 3, 0.6)
  T.ok("the medic wants about 20 s", c.bed - vh.ticks() > 14000 and c.bed - vh.ticks() < 18000, tostring(c.bed - vh.ticks()))
  c.bed = vh.ticks() + 2000                       -- the rest of it, but for two seconds, is left out
  T.ok("then back in the station", T.till(6000, function() return c.place == "station" and not c.moving end) and near(s.at, T.need("STATION")) and things() == 0, where())
  T.near("with what is left", (left - c.left) / 1000, 5, 1.5)
  T.ok("the yard is still open, but not at once", not c.yardShut and c.stationTill <= c.left - 15000)
  T.ok("nothing was paid", vh.cash() == 1000 and vh.bank() == 5000)
  c.left = 200
  T.ok("and home at the end, not to the hospital", over() and near(s.at, s.home) and s.hand == PISTOL, where()) allBack("after a death")
end)
T.case("killed by the guards, and twice", function()
  local c = begin(true)
  toYard()
  T.fake("PED::GET_PED_SOURCE_OF_DEATH", function() return {who = "a guard", DOES_ENTITY_EXIST = true, IS_ENTITY_A_PED = true, GET_PED_RELATIONSHIP_GROUP_HASH = vh.joaat("cop")} end)
  s.dead = true T.emit("player_died") T.wait(300)
  T.ok("the menu's rows go back at once", not s.rows["Never wanted"] and not s.rows["Police ignore you"])
  T.ok("no yard any more in this sentence", c.yardShut == true and T.says("The yard last time"):find("killed", 1, true) ~= nil, T.says("The yard last time"))
  die() skipSave()
  T.ok("the infirmary", inBed(), where())
  T.wait(1000)
  T.ok("once dead is once told", c.falls == 1, tostring(c.falls))
  T.fake("PED::GET_PED_SOURCE_OF_DEATH", nil)
  die()
  T.ok("dead again in there: the room is cleared", c.falls == 2 and things() == 0 and T.get("c") == c, things() .. " things, " .. tostring(c.falls))
  skipSave()
  T.ok("and the infirmary once more", inBed() and things() == 5, where())
  c.bed = 0
  T.ok("the station", T.till(6000, function() return c.place == "station" and not c.moving end))
  c.left = 60000 T.wait(1300)
  T.ok("and not the yard", c.place == "station" and not c.moving)
  T.press("Stop it") T.ok("home", over() and near(s.at, s.home), where()) allBack("twice")
  c = begin(true) toYard()
  T.fake("PED::GET_PED_SOURCE_OF_DEATH", function() return {who = "an inmate", DOES_ENTITY_EXIST = true, IS_ENTITY_A_PED = true, GET_PED_RELATIONSHIP_GROUP_HASH = 5} end)
  s.dead = true T.wait(400)
  T.ok("by somebody else: the yard stays open", c.down ~= nil and not c.yardShut)
end)
T.case("ways out while you are down", function()
  begin(true) die() T.press("Stop it") T.wait(500)
  T.ok("stop it: the game first", T.get("c") ~= nil and near(s.at, HOSPITAL) and T.told("bring you back first"), T.notices())
  skipSave() T.ok("then home", over() and near(s.at, s.home), where()) allBack("stopped while down")
  begin(true) die(function() s.minute = 500 s.at = {x = 700, y = 0, z = 5} end) T.wait(3700)
  T.ok("an older save was loaded instead: over, and you stay there", T.get("c") == nil and s.at.x == 700 and stored("open") == nil, where()) allBack("a load while down")
  begin(true) die(function() s.other = {who = "the other character", GET_ENTITY_COORDS = {x = 0, y = 0, z = 0}, GET_PLAYER_WANTED_LEVEL = 0} end) T.wait(500)
  T.ok("another character: over, the place is kept", T.get("c") == nil and (stored("open") or {}).x == 10) allBack("another character while down")
  begin(true) die(function() s.mission = true end) T.wait(500)
  T.ok("a mission: over, and you stay there", T.get("c") == nil and near(s.at, HOSPITAL) and stored("open") == nil, where()) allBack("a mission while down")
  begin(true) s.dead = true T.wait(400) T.need("atOnce")()
  T.ok("switched off while dead: the game goes on", near(s.at, T.need("STATION"))) allBack("switched off while dead")
  begin(true) die() skipSave() inBed() T.need("atOnce")()
  T.ok("switched off in the infirmary: home at once", near(s.at, s.home) and s.hand == PISTOL, where()) allBack("switched off in the infirmary")
  begin(true) die() skipSave() inBed() T.emit("player_spawned") T.wait(100)
  T.ok("a load in the infirmary: over, then home", T.get("c") == nil and T.till(9000, function() return near(s.at, s.home) and T.get("c") == nil end), where()) allBack("a load in the infirmary")
  begin(true) die() skipSave() inBed() T.need("c").left = 300
  T.ok("the time runs out in bed: free", over() and near(s.at, s.home), where()) allBack("free from bed")
  begin(true) s.dead = true T.wait(400) T.need("c").down.at = -200000 T.wait(400)
  T.ok("a game that never comes back: over after three minutes", T.get("c") == nil and near(s.at, T.need("STATION"))) allBack("never back")
end)
T.case("an infirmary without furniture", function()
  begin(true) s.noSpawn = true die() skipSave()
  T.ok("spawning is off: the bare room", inBed() and things() == 0 and near(s.at, T.need("SICKBAY")), where())
  T.need("c").bed = 0
  T.ok("and on it goes", T.till(6000, function() local c = T.get("c") return c and c.place == "station" and not c.moving end), where())
end)
T.case("death without a sentence", function()
  begin() local moves = #s.moves T.mark() die() T.wait(3000)
  T.ok("stays the game's business", #s.moves == moves and near(s.at, HOSPITAL) and T.get("c") == nil and T.sent("hospital_bill") == 0 and s.spawned == 0, where())
end)
T.case("switched off in the yard", function()
  begin(true) toYard()
  T.need("atOnce")()                             -- what vh.on_stop runs, also after an error: without a moment to wait
  T.ok("home in the same moment", near(s.at, s.home) and s.heading == 1.5 and s.hand == PISTOL, where()) allBack("switched off")
end)
T.case("another character", function()
  begin(true) toYard()
  s.other = {who = "the other character", GET_ENTITY_COORDS = {x = 0, y = 0, z = 0}, GET_PLAYER_WANTED_LEVEL = 0}
  T.wait(400)
  T.ok("over, the place is kept for the first one", T.get("c") == nil and (stored("open") or {}).x == 10) allBack("character")
end)
T.case("bail", function()
  begin(true) T.wait(400)                        -- the things to do have their prompts: before that, one of them took the place of the question
  T.press("Pay bail") T.wait(100)
  T.ok("a try is free", T.panel() and T.panel().options[1].text:find("free of charge", 1, true) ~= nil)
  T.answer("wallet")
  T.ok("and ends it", over() and vh.cash() == 1000 and near(s.at, s.home), where())
  begin() T.need("begin")(false) T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  T.wait(400)                                    -- the things to do have their prompts
  T.press("Pay bail") T.wait(100)
  T.ok("three minutes at $500: too much for this wallet", T.panel().options[1].why ~= "" and T.panel().options[1].right == "$1500", tostring(T.panel().options[1].why) .. ", " .. tostring(T.panel().options[1].right) .. ", " .. T.need("c").left)
  T.answer(nil) T.wait(300)
  T.ok("no answer is no payment", vh.cash() == 1000 and vh.bank() == 5000 and T.get("c") ~= nil)
  T.press("Pay bail") T.answer("bank")
  T.ok("out of the account, then free at the gate", over() and vh.bank() == 3500 and vh.cash() == 1000 and near(s.at, T.need("GATE")), where() .. ", " .. vh.bank()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 1500, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  allBack("bail")
  begin() T.need("begin")(false) T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  T.need("c").left = 55000 T.press("Pay bail") T.answer("wallet")
  T.ok("the last minute out of the wallet", over() and vh.cash() == 500, tostring(vh.cash()))
end)
T.case("a bank that is slow", function()
  begin() T.need("begin")(false) T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  local account, asked = 5000, 0
  T.fakeVh("bank", function() return account end)
  T.fakeVh("bank_take", function() asked = asked + 1 return true, "on its way" end)
  T.press("Pay bail") T.answer("bank") T.wait(1000)
  T.press("Pay bail") T.wait(100)
  T.ok("not free before it is booked, and never asked twice", T.get("c") ~= nil and asked == 1 and T.told("on its way"), T.notices())
  T.need("c").left = 100 T.wait(600)
  T.ok("the time does not run out on it", T.get("c") ~= nil)
  T.need("c").left = 60000 account = 3500
  T.ok("free when the account shows it", over() and near(s.at, T.need("GATE")), where())
end)
local function arrest(getter)                     -- as the pictures of 2026-12-22 showed it: a scene, dark, set down elsewhere, no stars
  begin()
  s.stars = 2 T.wait(300)
  if getter then s.arrested = true T.wait(500) end
  s.black = true T.wait(600)
  s.at, s.stars, s.arrested = {x = 600, y = 0, z = 5}, 0, false
  T.purse(0, 1000)
  T.wait(300) s.black = false
end
local function later()                            -- most of the twelve quiet seconds are left out: the first case waits for all of them
  T.wait(400)
  local a = T.get("arrest")
  if a then a.calm = a.calm - 11500 end
  T.wait(900)
end
T.case("the question after an arrest", function()
  arrest(true) T.wait(5000)
  T.ok("not before the game has saved", T.panel() == nil) T.need("arrest").calm = T.need("arrest").calm - 5500
  T.ok("then a question", T.till(10000, T.panel) and T.panel().name == "Prison", T.notices())
  T.answer("no") T.wait(500)
  T.ok("no is no", T.get("c") == nil and #s.moves == 0)
  arrest(false)
  later()
  T.ok("without the game's word: the dark screen, the way and the money tell it", T.panel() ~= nil)
  T.answer(nil, "timeout") T.wait(300)
  T.ok("no answer is no", T.get("c") == nil and #s.moves == 0)
  arrest(true) later() T.answer("go")
  T.ok("yes starts it", T.till(4000, function() local c = T.get("c") return c and not c.moving end) and near(s.at, T.need("STATION")) and T.need("c").try == false, where())
  T.need("c").left = 100
  T.ok("served: free at the gate, not where the game had put you", over() and near(s.at, T.need("GATE")), where())
  allBack("sentence")
end)
T.case("you gave yourself up", function()
  local function answered() local n, v = T.sent("prison_answer") return n, v and v.yes end
  local function offer(quick) T.emit("prison_offer", {from = "police-supremacy", fine = 250}) if quick then T.wait(1280) end return T.panel() end
  begin()
  s.stars = 1 T.emit("prison_offer", {from = "police-supremacy", fine = 250}) T.wait(400) s.stars = 0
  T.ok("the question, once the stars are gone", T.till(4000, T.panel) and T.panel().name == "Prison" and answered() == 0, T.notices())
  T.answer("go") T.wait(200)
  local n, yes = answered()
  T.ok("yes: a sentence, and Police Supremacy hears it", T.get("c") ~= nil and not T.get("c").try and n == 1 and yes == true, tostring(yes))
  begin() offer(true) T.answer("fine") T.wait(200)
  n, yes = answered()
  T.ok("the fine: nothing begins", T.get("c") == nil and n == 1 and yes == false, tostring(yes))
  begin() offer(true) T.answer(nil, "timeout") T.wait(200)
  n, yes = answered()
  T.ok("no answer is no yes", T.get("c") == nil and n == 1 and yes == false, tostring(yes))
  begin() s.stars = 1 offer(true) n, yes = answered()
  T.ok("they are after you again: no question, the fine", T.get("question") == nil and n == 1 and yes == false, tostring(yes))
  begin() s.mission = true offer(true) n, yes = answered()
  T.ok("a mission: the fine", T.get("question") == nil and n == 1 and yes == false, tostring(yes))
  begin() offer(true) T.emit("player_spawned", {}) T.wait(300)
  T.ok("a load: the question goes, unanswered", T.get("question") == nil and answered() == 0 and T.get("c") == nil)
  begin() T.emit("prison_offer", {from = "police-supremacy", fine = 250}) T.wait(300) T.emit("player_spawned", {}) T.wait(1500)
  T.ok("a load before it: no question", T.get("question") == nil and answered() == 0)
  begin() T.toggle("Ask after an arrest", false) offer(true) n, yes = answered()
  T.ok("the question is switched off: the fine", T.get("question") == nil and n == 1 and yes == false, tostring(yes))
  T.toggle("Ask after an arrest", true)
end)

T.case("a patrol car brought you", function()
  local home = {x = 910, y = 820, z = 6, h = 0.5}
  begin() s.at = {x = -2654.6, y = -3530.5, z = 10.4}
  T.emit("prison_offer", {from = "police-supremacy", fine = 250, home = home})
  T.ok("the question in the hall", T.till(4000, T.panel) and T.panel().name == "Prison", T.notices())
  T.answer("go") T.wait(300)
  local c = T.get("c")
  T.ok("yes: it begins where you stand, without a dark moment", c ~= nil and not c.moving and c.place == "station" and #s.moves == 0 and s.dark == nil, #s.moves .. " moves")
  T.ok("both rows are on", s.rows["Never wanted"] and s.rows["Police ignore you"])
  T.press("Stop it") over()
  T.ok("stopped: back to where you gave up, not to the station", near(s.at, home) and s.heading == 0.5, where())
  allBack("a sentence after a ride")
  begin() s.at = {x = -2600, y = -3500, z = 8}
  T.emit("prison_offer", {from = "police-supremacy", fine = 250, home = home}) T.till(4000, T.panel) T.answer("go")
  T.ok("not in the hall: the dark way there", T.till(4000, function() c = T.get("c") return c and not c.moving end) and #s.moves > 0, #s.moves .. " moves")
  T.emit("player_spawned", {}) T.wait(300)
  begin() T.emit("prison_offer", {from = "police-supremacy", fine = 250, home = {x = "far"}}) T.till(4000, T.panel) T.answer("go") T.wait(300)
  c = T.get("c")
  T.ok("a place that is none: where you stand, as always", c and near(c.home, s.home), c and tostring(c.home.x) or "no sentence")
end)
T.case("cuffs that are none of the game's", function()
  local function scene(state, more) local v = {state = state} for k, x in pairs(more or {}) do v[k] = x end T.emit("own_arrest_state", v) T.wait(300) end
  begin() scene("coming") s.cuffed = true T.wait(600)
  T.ok("City services cuffs you: no arrest", T.get("arrest") == nil)
  s.at = {x = 900, y = 900, z = 5} T.wait(300) scene("station") s.cuffed = false T.wait(300) scene("over", {how = "done"}) later()
  T.ok("and no question afterwards", T.panel() == nil and T.get("c") == nil)
  begin() scene("cuffed") s.cuffed = true T.wait(300) scene("over", {how = "game"})
  T.ok("the game takes over: that is one", T.get("arrest") ~= nil)
  s.cuffed = false T.set("arrest", nil)
  begin() T.set("sceneTill", -99999) s.cuffed = true T.wait(600)
  T.ok("without a scene it is one as well", T.get("arrest") ~= nil)
  s.cuffed = false T.set("arrest", nil)
end)

T.case("no arrest", function()
  begin() s.stars = 2 T.wait(300) s.black = true T.wait(1000) s.black, s.stars = false, 0 later()
  T.ok("a dark screen that leaves you where you were", T.panel() == nil and T.get("c") == nil)
  begin() s.arrested = true T.wait(500) s.arrested = false later()
  T.ok("an officer who let go of you", T.panel() == nil and T.get("c") == nil)
  T.toggle("Ask after an arrest", false)
  arrest(true) later()
  T.ok("the question is switched off", T.panel() == nil and T.get("c") == nil)
end)
T.case("what the release test sends", function()
  begin() T.emit("custody_test", {act = "try"}) T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  T.ok("the same as Try it", T.get("c") ~= nil and T.need("c").try and T.need("c").total == 180000)
  T.emit("custody_test", {act = "job"}) T.wait(300)
  T.ok("nothing to do in the middle of the room", T.need("c").job == nil)
  s.at = {x = -2664, y = -3530.5, z = 10.4} T.emit("custody_test", {act = "job"}) T.wait(300)
  T.ok("the floor where you stand", T.need("c").job ~= nil and T.need("c").job.of.id == "floor")
  T.emit("custody_test", 5) T.emit("custody_test")
  local function light() return T.till(6000, function() local c = T.get("c") return c and not c.moving end) end
  begin() T.emit("custody_test", {act = "try", minutes = 6, yard = false}) light()
  local c = T.need("c")
  c.left = 100000 T.wait(800)
  T.ok("six minutes, and it waits in the station", c.total == 360000 and c.place == "station")
  T.emit("custody_test", {act = "yard"})
  T.ok("the yard when it says so", T.till(6000, function() return c.place == "yard" and not c.moving end), where())
  T.emit("custody_test", {act = "station"})
  T.ok("and back", T.till(6000, function() return c.place == "station" and not c.moving end), where())
  T.wait(1000)
  T.ok("where it stays", c.place == "station" and not c.moving)
  begin() T.emit("custody_test", {act = "sentence", minutes = 1, yard = false}) light()
  T.ok("the price is on the page", T.says("Bail right now") == "$500", T.says("Bail right now"))
  T.emit("custody_test", {act = "bail"}) T.wait(300)
  T.ok("the question", T.panel() ~= nil)
  T.emit("custody_test", {act = "answer"}) T.wait(300)
  T.ok("no: nothing is taken, you stay", vh.bank() == 5000 and vh.cash() == 1000 and T.get("c") ~= nil and T.get("panel") == nil)
  T.emit("custody_test", {act = "bail"}) T.wait(300) T.emit("custody_test", {act = "answer", value = "bank"})
  T.ok("yes: paid and free", over() and vh.bank() == 4500 and near(s.at, T.need("GATE")), where() .. ", " .. vh.bank())
  T.emit("custody_test", {act = "answer", value = "bank"}) T.wait(300)
  T.ok("no question, no answer", vh.bank() == 4500)
end)
T.case("when it does not start", function()
  begin() s.mission = true T.press("Try it") T.ok("a mission", T.get("c") == nil and T.told("mission"), T.notices())
  begin() s.stars = 1 T.press("Try it") T.ok("stars", T.get("c") == nil and T.told("after you"), T.notices())
  begin() s.car = true T.press("Try it") T.ok("in a car", T.get("c") == nil and T.told("vehicle"), T.notices())
  begin() s.noRows = true T.press("Try it") T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  T.need("c").left = T.need("c").stationTill T.wait(1500)
  T.ok("a menu without the rows: no yard, the sentence goes on", T.need("c").place == "station" and not T.need("c").moving and near(s.at, T.need("STATION")), where())
  T.toggle("The yard too", false)
  begin(true) T.need("c").left = T.need("c").stationTill T.wait(1500)
  T.ok("the yard switched off", T.need("c").place == "station")
end)

-- ---------------------------------------------------------------------------------------------------- since 0.5: the day in there
local function day(minutes, o)                    -- a sentence with a day in it; the people exist only here
  o = o or {}
  begin()
  s.day = true
  local D, A = T.need("D"), T.need("A")
  local was = {}
  for k, v in pairs(A.my) do was[k] = v end
  T.later(function() s.day = nil T.need("close")("the test is over") for k in pairs(A.my) do A.my[k] = nil end for k, v in pairs(was) do A.my[k] = v end A.my.met = A.my.met or {} A.save() T.need("S").clear("the test is over", "now") A.hide() end)
  for k in pairs(A.my) do A.my[k] = nil end
  A.my.met = {}
  s.people = {}
  T.fakeVh("spawn_ped", function(model, at)
    if s.noSpawn then return nil end
    local e = {who = model, at = xyz(at), DOES_ENTITY_EXIST = true, IS_ENTITY_DEAD = false, IS_PED_USING_SCENARIO_HASH = true, IS_ENTITY_ON_SCREEN = true, HAS_ENTITY_CLEAR_LOS_TO_ENTITY = function() return s.sees ~= false end,
               GET_ENTITY_COORDS = function(q) return xyz(q.at) end, TASK_GO_TO_COORD_ANY_MEANS = function(q, to) q.at = xyz(to) end}
    s.spawned = s.spawned + 1 s.people[#s.people + 1], s.things[e] = e, true
    return e
  end)
  T.fakeVh("release", function(e) s.things[e] = nil return true end)
  -- a prompt or a panel beside somebody who exists only here stands at their place; what a prompt does is kept, there are several at a time
  s.does = {}
  T.fakeVh("prompt", function(q) s.does[q.text] = q.on_use if type(q.entity) == "table" then q.at, q.entity = xyz(q.entity.at), nil end return vh.prompt(q) end)
  T.fakeVh("talk", function(q) if type(q.ped) == "table" then q.ped = nil end return vh.talk(q) end)
  T.fake("PED::IS_PED_USING_SCENARIO_HASH", true)
  local cfg = T.need("cfg")
  for id, r in pairs({day = {"A day with roll call, work and yard", true}, people = {"A guard and inmates", o.people == true}, escape = {"Ways out of the prison", o.escape == true}}) do if cfg[id] ~= r[2] then T.toggle(r[1], r[2]) end end
  T.need("begin")(o.try or false, nil, nil, {minutes = minutes, court = o.court})
  T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  T.mark()
  return T.get("c"), D, A
end
local function jump(D, ms) D.now().elapsed = ms T.wait(300) T.till(4000, function() local c = T.get("c") return not c or not c.moving end) T.wait(260) end
local function luck(fn)                           -- the dice of day.lua, given back at the end of the case
  local env = T.need("_ENV", "=day")
  local real = math
  env.math = setmetatable({random = fn}, {__index = real})
  T.later(function() env.math = real end)
end
local function step(D, id)                        -- use a thing to do, all of its steps
  local list, job = D.jobs() for _, j in ipairs(list) do if j.id == id then job = j end end
  if not job then return false end
  for i = 1, #job.steps do
    local at for _, p in ipairs(D.points()) do if p.icon == job.icon then at = p end end
    if not at then return false end
    s.at = xyz(at)
    if not T.till(1500, function() return T.need("prompts", "=day")[id] ~= nil end) then return false end
    s.does[i > 1 and job.text .. ", step " .. i .. " of " .. #job.steps or job.text]()
    if not D.busy() then return false end
    if id ~= "boxes" or i > 1 then T.need("job", "=day").till = vh.ticks() + 200 end      -- one step in its full length, the others short
    T.till(8000, function() return not D.busy() end)
  end
  return D.now().done[id] == true
end

T.case("the prison's clock", function()
  local D = T.need("D")
  T.ok("a day is ten real minutes", D.DAY == 600000, tostring(D.DAY))
  local names, times = {}, {}
  for _, p in ipairs(D.PARTS) do names[#names + 1] = D.partAt(p.from).name times[#times + 1] = D.clock(p.from) end
  T.ok("from roll call to lock-up", table.concat(names, ", ") == "Roll call, Breakfast, Work, Yard, Dinner, Lock-up", table.concat(names, ", "))
  T.ok("06:00 to 22:00", times[1] == "06:00" and D.clock(599999) == "21:59", table.concat(times, " "))
  local ok = true for _, p in ipairs(D.PARTS) do if D.partAt(p.from + p.ms - 1).id ~= p.id then ok = false end end
  T.ok("each part to its last moment", ok)
end)

T.case("a whole day, part by part", function()
  local c, D = day(20, {people = true})
  T.ok("a long sentence begins with the roll call", D.words():find("06:0", 1, true) ~= nil and D.words():find("Roll call", 1, true) ~= nil, D.words())
  T.ok("the game's clock is not touched", s.minute == 600)
  local from, seen = c.left, {}
  for _, p in ipairs(D.PARTS) do
    jump(D, p.from + 1000)
    seen[#seen + 1] = T.says("The day")
    T.shot("day-" .. p.id)
    T.ok(p.name .. ": in the " .. p.place, c.place == p.place and T.says("The day"):find(p.name, 1, true) ~= nil and (T.task("custody") or ""):find(p.name, 1, true) ~= nil, T.says("The day") .. " / " .. tostring(T.task("custody")))
    if p.id == "rollcall" then T.ok("stand in line", step(D, "line") and D.now().conduct == 56, D.now().conduct) end
    if p.id == "work" then
      local before = c.left
      T.ok("mop the hall: three steps", step(D, "mop"))
      T.ok("a wage and time off", D.now().wage == 45 and D.now().offs == 30000 and before - c.left > 30000, D.now().wage .. ", " .. D.now().offs)
      T.ok("carry the boxes, write the lists", step(D, "boxes") and step(D, "lists") and D.now().wage == 140, "$" .. D.now().wage)
    end
    if p.id == "breakfast" then T.ok("you are fed", step(D, "breakfast") and T.sent("fed") == 1) end
    if p.id == "yard" then T.wait(2500) T.ok("a guard and two inmates", #D.now().people == 3, #D.now().people) T.ok("train: respect", step(D, "train") and D.now().respect == 35, D.now().respect) end
  end
  T.log("day", table.concat(seen, " | "))
  T.ok("good conduct took time off too", D.now().offs > 80000, D.now().offs)
  jump(D, D.DAY + 500) T.ok("the next day begins anew", D.dayNo() == 2 and next(D.now().done) == nil, D.dayNo())
  c.left = 200 T.ok("served: home", over() and near(s.at, T.need("GATE"), 1), where())
  T.ok("the wage is in the wallet", vh.cash() == 1140 and select(2, T.sent("income")).kind == "wage", "$" .. vh.cash())
  T.ok("nobody stays behind", things() == 0, things())
  allBack("a whole day")
end)

T.case("a short sentence has the yard in it", function()
  local c, D = day(3)
  T.ok("it begins in the last minute of the work", D.words():find("Work", 1, true) ~= nil and D.partAt(D.now().elapsed).id == "work", D.words())
  jump(D, D.now().first + 60500) T.ok("then the yard", c.place == "yard", c.place)
  T.press("Stop it") T.ok("stop it in the middle: home at once", over() and near(s.at, s.home), where())
  allBack("the middle of the day")
end)

T.case("the most that can be taken off", function()
  local c, D = day(6)
  T.ok("a third", D.off(c, 90000) == 90000 and D.off(c, 90000) == 30000 and D.off(c, 90000) == 0, D.now().offs)
  T.ok("a sentence of the court is at most 25 minutes", (function() T.emit("verdict", {id = "x", what = "a test", result = "prison", minutes = 90, days = 9}) T.wait(60) return T.need("A").my.due.minutes == 25 end)())
end)

local function withBully(D)
  T.need("cfg").bully = 2
  jump(D, D.PARTS[4].from + 1000) T.till(4000, function() return #D.now().people == 3 end)
  for _, q in ipairs(D.now().people) do if q.o and q.o.kind == "bully" then return q end end
end
T.case("the bully, and four ways out", function()
  local c, D = day(20, {people = true})
  local q = withBully(D)
  if not T.ok("he is in the yard", q ~= nil) then return end
  for _, way in ipairs({"guard", "pay", "away", "firm"}) do
    D.now().alarm = 0
    local respect, conduct, cash = D.now().respect, D.now().conduct, vh.cash()
    D.harass(q, q.o)
    T.ok("first he only looks", D.now().harass.step == 1 and T.panel() == nil or T.panel().kind == "prompt")
    D.now().harass.at = vh.ticks() - 8000 T.wait(300) D.now().harass.at = vh.ticks() - 16000
    T.ok("then he asks", T.till(3000, function() local p = T.panel() return p and p.kind == "talk" end) and #T.panel().options == 4, T.panel() and T.panel().text)
    T.shot("bully-" .. way)
    if way == "firm" then luck(function() return 1 end) end
    T.answer(way) T.wait(300)
    local d = D.now()
    if way == "guard" then T.ok("the guard: less respect, better conduct", d.harass == nil and d.respect == respect - 5 and d.conduct == conduct + 3)
    elseif way == "pay" then T.ok("paid $40", d.harass == nil and cash - vh.cash() == 40 and d.respect == respect - 8, "$" .. cash - vh.cash())
    elseif way == "firm" then T.ok("stood firm: more respect, and he never comes again", d.harass == nil and d.respect == respect + 12 and d.harassed == 99)
    else T.ok("walked away: nearly nothing", d.harass == nil and d.respect == respect - 2) end
    T.ok("nobody was hurt and nothing was taken", s.stars == 0 and s.health == nil and c.left > 0)
  end
end)

T.case("he shoves twice at most", function()
  local _, D = day(20, {people = true}) local q = withBully(D)
  luck(function(a, b) return b or a or 1 end)
  D.harass(q, q.o) D.ask() T.answer("firm") T.wait(100)
  T.ok("he does not go", D.now().harass ~= nil and D.now().harass.tries == 1 and T.told("shoves you"), T.notices())
  D.ask() T.answer("firm") T.wait(100) T.ok("the guard ends it", D.now().harass == nil and T.told("pulls him away"), T.notices())
end)

T.case("the alarm in steps", function()
  local c, D = day(20)
  jump(D, D.PARTS[4].from + 1000)
  D.raise(1, "a test") T.ok("a warning: you stay in the yard", D.now().alarm == 1 and c.place == "yard" and T.says("The alarm") == "a warning", T.says("The alarm"))
  D.now().alarmAt = vh.ticks() - 61000 T.wait(700) T.ok("quiet again after a minute", D.now().alarm == 0, D.now().alarm)
  T.fake("PED::IS_PED_IN_MELEE_COMBAT", true) T.wait(700) T.fake("PED::IS_PED_IN_MELEE_COMBAT", false)
  T.ok("a fight nobody saw: a warning", D.now().alarm == 1, D.now().alarm)
  D.raise(2, "a test") T.ok("a search: into the hall", T.till(4000, function() return c.place == "station" and not c.moving end), c.place)
  D.raise(3, "a test") T.wait(300) T.ok("an alarm: nothing to do any more", #D.jobs() == 0 and c.place == "station" and (T.task("custody") or ""):find("Everybody in", 1, true) ~= nil, tostring(T.task("custody")))
  jump(D, D.DAY + 500) T.ok("a new day, a new start", D.now().alarm == 0 and #D.jobs() == 1, D.now().alarm)
  jump(D, D.DAY + D.PARTS[2].from + 500) T.ok("missing at the roll call is a warning", D.now().alarm == 1)
  jump(D, D.DAY + D.PARTS[4].from + 1000) s.stars = 4
  T.ok("stars in the yard: the station, and the day goes on", T.till(5000, function() return c.place == "station" and not c.moving end) and s.stars == 0 and c.yardShut and T.get("c") == c, where())
end)

T.case("the others in the yard", function()
  local c, D = day(20, {people = true})
  jump(D, D.PARTS[4].from + 1000)
  local d, q = D.now(), {ped = nil}
  local function card(kind) for _, o in ipairs(d.cast) do if o.kind == kind then o.look = "0x5" return o end end end
  D.quiet(q, card("quiet")) T.answer("share") T.ok("the quiet one: a friend", d.met.quiet and d.met.quiet.how == "friend" and d.respect == 36)
  D.dealer(q, card("dealer")) T.answer("gauze") T.ok("the dealer: a bandage for $60", vh.cash() == 940 and T.bag(0xA059B91C) == 1, "$" .. vh.cash()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 60, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  D.oldhand(q, card("oldhand")) T.answer("yes") T.ok("the old hand: a note", d.favour == "carry")
  s.sees = false s.at = xyz({x = -2748.4, y = -2887.2, z = 12.1}) T.wait(300) T.ok("it has arrived: more respect", d.favour == "done" and d.respect == 51, d.respect)
  c.left = 100 over()
  local n = T.sent("known_add") T.ok("you know them outside", n == 3 and #T.need("A").my.met == 3, n)
  T.emit("contacts_ask", {}) T.wait(60) local _, v = T.sent("contacts") local friend
  for _, p in ipairs(v.list) do if p.sub == "A friend from Hamlet" then friend = p end end
  T.emit("contact_call", {from = "prison", id = friend.id, act = "crew"}) T.wait(60)
  local _, add = T.sent("crew_add") T.ok("a friend can join your crew", add and add.name == friend.name)
  T.emit("crew_added", {who = add.who, ok = true}) T.wait(60) T.ok("and says so", T.told("I am in"), T.notices())
end)

T.case("telephone and a visit", function()
  local c, D = day(20, {people = true})
  jump(D, D.PARTS[6].from + 1000)
  D.phone(c) T.answer("partner") T.wait(100) T.ok("one call: calmer", D.now().calls == 1 and T.sent("calm") >= 1)
  D.phone(c) T.ok("and only one a day", T.told("one call a day"), T.notices())
  D.now().conduct = 55 local left = c.left
  T.ok("the lawyer comes", D.visit(c, "lawyer") and D.now().visitor ~= nil, T.notices())
  T.need("S") D.now().visitor.done = nil
  local q = D.now().visitor s.at = xyz(q.at) s.does["Talk to Your lawyer"]() T.wait(100)
  T.ok("45 seconds less", left - c.left >= 45000, left - c.left) T.shot("visit")
  T.ok("not twice a day", D.visit(c, "friend") == false)
end)

T.case("four ways out of the prison", function()
  for _, id in ipairs({"fence", "van", "door", "ill"}) do
    T.purse(5000, 5000)
    local c, D, A = day(20, {escape = true}) T.purse(5000, 5000)
    luck(function(a, b) return b and a or a and 1 or .5 end)
    if id == "fence" then jump(D, D.PARTS[4].from + 1000) elseif id == "van" then jump(D, D.PARTS[3].from + 1000) elseif id == "door" then jump(D, D.PARTS[6].from + 1000) else c.place, c.bed = "infirmary", vh.ticks() + 60000 T.wait(300) end
    D.now().alarm = 0                             -- the roll call was left out
    T.ok(id .. ": open now", D.wayNow(c) == id, tostring(D.wayNow(c)))
    if id == "van" then D.flee(c, id) T.ok("but not before the boxes are carried", T.panel() == nil or T.panel().kind == "prompt") D.now().done.boxes = true end
    D.flee(c, id) T.wait(60) T.shot("way-" .. id) T.answer("go") T.wait(300)
    T.ok("it takes a moment", D.now().way ~= nil and T.get("c") == c)
    D.now().way.till = 0 T.ok("outside", over() and near(s.at, T.need("GATE"), 1), where())
    if id == "fence" then T.wait(2700) T.ok("and three stars", s.stars == 3, s.stars) else T.wait(100) end
    local _, o = T.sent("offence") local _, r = T.sent("record_set")
    T.ok("a warrant and an offence", r.warrant == true and o.grade == 3 and A.my.search ~= nil, o and o.what)
    if id == "door" then T.ok("$2,500 for the door", vh.cash() == 2500, "$" .. vh.cash()) end
    allBack(id)
  end
end)

T.case("a way out that fails, and one that is off", function()
  local c, D = day(20, {escape = true, people = true})
  jump(D, D.PARTS[4].from + 1000) T.till(4000, function() return #D.now().people == 3 end) D.now().alarm, s.sees = 0, false
  D.off(c, 60000) local left = c.left
  D.flee(c, "fence") T.answer("go") T.wait(300) s.sees = true
  for _, q in ipairs(D.now().people) do q.busy = vh.ticks() + 60000 q.ped.at = {x = s.at.x + 5, y = s.at.y, z = s.at.z} end T.wait(400)
  T.ok("the guard sees it: an alarm, the time you earned is gone, no stars", D.now().alarm == 3 and c.left > left + 55000 and s.stars == 0 and T.get("c") == c, D.now().alarm .. ", " .. s.stars)
  T.press("Stop it") over()
  c, D = day(20) jump(D, D.PARTS[4].from + 1000) T.ok("switched off: there is none", D.wayNow(c) == nil)
end)

T.case("probation", function()
  day(3) T.press("Stop it") over()
  local A, clock = T.need("A"), {d = 3, h = 12, m = 0}
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return clock.d end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return clock.h end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return clock.m end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0) T.mark()
  T.emit("verdict", {from = "court", id = "a", what = "theft", result = "probation", days = 4}) T.wait(60)
  T.ok("four days, by letter and in the calendar", A.my.prob and T.sent("mail") == 1 and T.sent("date_add") == 2 and T.says("On probation"):find("4 days left", 1, true) ~= nil, T.says("On probation"))
  local cop = {who = "an officer", GET_ENTITY_COORDS = {x = 15, y = 20, z = 5}, GET_PED_RELATIONSHIP_GROUP_HASH = vh.joaat("cop"), DOES_ENTITY_EXIST = true, IS_ENTITY_DEAD = false, HAS_ENTITY_CLEAR_LOS_TO_ENTITY = true}
  T.fakeVh("nearby_people", function() return {cop} end)
  s.hand = PISTOL T.wait(1200) T.ok("a weapon, and an officer looks: a warning first", A.my.prob.breaches == 0 and T.told("Put it away"), T.notices())
  s.hand = EMPTY T.wait(1300) T.ok("put away in time: nothing", A.my.prob.breaches == 0 and T.get("gunSince", "=after") == nil)
  s.hand = PISTOL T.wait(1200) T.set("gunSince", vh.ticks() - 8100, "=after") T.wait(1100) T.ok("not put away: the first breach is a warning", A.my.prob.breaches == 1 and T.sent("offence") == 0, A.my.prob.breaches)
  s.hand, A.my.prob.breaches = EMPTY, 0
  T.fakeVh("nearby_people", function() return {} end)
  s.at = {x = -1465.6, y = 2857.6, z = 10} T.till(3000, function() local p = T.panel() return p and p.kind == "prompt" end) T.answer("use") T.wait(60)
  T.ok("reported at a station", A.my.prob.reports == 1, A.my.prob.reports) A.report() T.ok("once a day", A.my.prob.reports == 1)
  T.emit("places", {from = "Homes", list = {{name = "A flat", x = 500, y = 500, z = 5}, {name = "For sale: b", x = s.at.x, y = s.at.y, z = 5}}}) T.wait(60)
  clock.d, clock.h = 5, 21 T.wait(1200) T.ok("the evening: told in real minutes", T.told("real minutes from now"), T.notices())
  clock.h = 23 T.wait(1200) T.ok("not at home: a warning", A.my.prob.breaches == 1 and T.sent("offence") == 0, A.my.prob.breaches)
  clock.d, clock.h = 8, 9 T.wait(1200)
  local _, o = T.sent("offence") T.ok("the second report is missing: to court, and over", A.my.prob == nil and o and o.what == "a breach of probation" and o.grade == 2, o and o.what)
  A.probation(3, "a test") T.press("End the probation now") T.ok("it can be ended at any time", A.my.prob == nil)
end)

T.case("the court sends you", function()
  day(3) T.press("Stop it") over()
  local A, clock = T.need("A"), {d = 3}
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return clock.d end)
  T.mark() T.emit("verdict", {from = "court", id = "m1", what = "armed robbery", result = "prison", minutes = 12, days = 2})
  T.till(6000, function() return T.panel() ~= nil end)
  T.ok("asked, not dragged", T.get("c") == nil and T.panel().text:find("12 minutes", 1, true) ~= nil, T.panel() and T.panel().text)
  T.answer("later") T.wait(60) T.ok("it waits on the page", T.says("Sentence of the court"):find("12 min", 1, true) ~= nil)
  T.press("Begin the sentence of the court") T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  local c = T.get("c") T.ok("twelve minutes", c and c.total == 720000 and c.court == "m1" and A.my.due == nil)
  c.left = 100 over() T.ok("probation afterwards", A.my.prob ~= nil and A.my.prob.till - A.my.prob.from == 4)
  A.endProbation() T.mark() T.emit("verdict", {from = "court", id = "m2", what = "theft", result = "prison", minutes = 5}) T.wait(60) A.my.due.asked = true
  clock.d = 5 T.wait(1300) T.ok("not begun in time: a warrant", A.my.due == nil and select(2, T.sent("record_set")).warrant == true)
end)

T.case("the length, the crowd and an old enemy", function()
  day(3) T.press("Stop it") over()
  T.choose("Length after an arrest", "By the stars")
  local len = T.need("minutesNow")
  T.need("most").n, T.need("most").at = 2, vh.ticks() T.ok("two stars: 4 minutes", len() == 4) T.need("most").n = 3 T.ok("three: 10", len() == 10) T.need("most").n = 5 T.ok("five: 20", len() == 20)
  T.need("most").at = -1e9 T.ok("long ago: as set", len() == T.need("cfg").minutes)
  T.toggle("More people in the yard", true) T.slide("How many", 12)
  local _, D = day(20, {people = true}) jump(D, D.PARTS[4].from + 1000) T.till(11000, function() return #D.now().people == 12 end)
  T.ok("twelve at most", #D.now().people == 12, #D.now().people) T.shot("crowd")
  T.press("Stop it") over() T.toggle("More people in the yard", false) T.ok("all of them gone", things() == 0, things())
  local A = T.need("A") A.my.met = {{name = "Tank", model = "0x5", how = "enemy", day = T.need("S").day()}}
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end) T.need("S").seen = function() return false end
  T.ok("he comes", A.enemy() == true) s.people[#s.people].at = {x = s.at.x + 2, y = s.at.y, z = s.at.z} T.wait(1300)
  T.ok("four ways here as well", T.panel() and #T.panel().options == 4, T.panel() and T.panel().text) T.answer("away") T.wait(1700)
  T.ok("and only once", things() == 0 and A.enemy() == false, things())
end)

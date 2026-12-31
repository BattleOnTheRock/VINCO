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
  T.fake("CAM::IS_GAMEPLAY_CAM_RENDERING", function() return not s.film end)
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
  if s.quick then T.fakeVh("wait", function(ms) return vh.wait(math.min(ms, 16)) end) T.fakeVh("after", function(ms, fn) return vh.after(ms >= 2500 and 1000 or ms, fn) end) end   -- the ways are short after the first case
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
  T.need("watchTick")()                          -- the watch has seen a quiet moment
  T.purse(1000, 5000)
  T.mark()
  if T.need("cfg").holding then T.toggle("A cell in the station first", false) end      -- its own case has it
  if T.need("cfg").intake then T.toggle("Intake inside the station", false) end      -- its own case has it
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
local function skipSave() T.till(1500, function() local c = T.get("c") return c and c.down and c.down.calm end) local c = T.get("c") if c and c.down and c.down.calm then c.down.calm = c.down.calm - 9500 end end   -- the first case waits for all of it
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

-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
-- A case of rules: its place, its guards and its arrest are made up, so the game has nothing to add. In the game the time goes to what only
-- the game can answer: pictures, windows, one sentence from beginning to end, "for real".
local function rule(name, fn) panelCase(name, function() if T.rehearsal then fn() else T.skip(name, "checked without the game") end end) end
panelCase("the whole course, as a try", function()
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
-- The rooms of the police station as inside.lua measured them: the game says "inside" at their spots, and an officer stands there.
local function rooms(o)
  o = o or {}
  local function near(p) return p and p.z > 14 and p.z < 17 and math.abs(p.x + 2651.6) < 3 and math.abs(p.y + 3536.7) < 3 end
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 7) T.fake("INTERIOR::IS_INTERIOR_READY", true)
  T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", function() s.pinned = true end) T.fake("INTERIOR::UNPIN_INTERIOR", function() s.pinned = false end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return not o.shut and near(s.at) and 7 or 0 end)
  T.fakeVh("spawn_ped", function(model, at)
    if o.nobody then return nil end
    local e = {who = model, at = xyz(at), DOES_ENTITY_EXIST = true, IS_ENTITY_DEAD = false}
    e.GET_ENTITY_COORDS = function(q) return q.at end
    e.GET_INTERIOR_FROM_ENTITY = function(q) return not o.falls and near(q.at) and 7 or 0 end
    s.things[e], s.officer = true, e
    return e
  end)
  T.fakeVh("release", function(e) s.things[e] = nil return true end)
  T.fakeVh("talk", function(q) s.talker = q.ped q.ped = nil return vh.talk(q) end)
  local R = T.need("R") R.settled() R.failed = nil
end
panelCase("the intake inside the station", function()
  local function into(o) begin() T.toggle("Intake inside the station", true) rooms(o) T.need("S").clear("a new case", "now") T.press("Try it") return T.till(15000, function() local p = T.panel() return p or T.get("c") and not T.get("c").moving end) end
  local function hall() return T.till(15000, function() local c = T.get("c") return c and not c.moving end) and near(s.at, {x = -2654.6, y = -3530.5}) and T.get("c").place == "station" end
  T.fake("WEAPON::HAS_PED_GOT_WEAPON", function(_, k) return k == T.need("arms").list[1][1] end)
  into()
  if not T.ok("the officer asks you", T.panel() ~= nil, where()) then return end
  T.ok("the officer writes down your weapon", T.panel().text:find("Weapons: " .. T.need("arms").list[1][2], 1, true) ~= nil, T.panel().text)
  local R = T.need("R")
  local function emptied() return T.till(3000, function() return R.here() == nil and not s.things[s.officer] and s.pinned ~= true end) end      -- the room looks four times a second whether it is still needed
  T.ok("you stand in the room, with an officer, in the light", R.here() ~= nil and s.at.z > 14 and s.officer ~= nil and s.dark == 0 and s.frozen == false, where())
  T.ok("both rows are on, so nobody comes", s.rows["Never wanted"] == true and s.rows["Police ignore you"] == true)
  s.stars = 2 T.wait(600) T.ok("stars for standing there go again", s.stars == 0 and R.here() ~= nil, s.stars)
  T.shot("intake")
  T.answer("law") T.till(2000, T.panel) T.answer("ok") T.till(2000, T.panel) T.answer("ok") T.till(2000, T.panel) T.answer("ok")
  T.ok("then the hall, and the sentence goes on there", hall() and R.here() == nil and s.dark == 0 and s.frozen == false, where())
  T.ok("the officer is gone and the room is given back", not s.things[s.officer] and s.pinned == false)
  T.press("Stop it") T.ok("stopped: back where you were", over() and near(s.at, s.home), where())
  for _, k in ipairs({{"no room answers", {shut = true}}, {"nobody can be placed", {nobody = true}}, {"the officer falls through the floor", {falls = true}}}) do
    into(k[2]) T.ok(k[1] .. ": the hall, as before", hall() and s.dark == 0 and s.frozen == false and R.here() == nil and s.pinned ~= true, where())
  end
  into() s.mission = true T.ok("a mission begins: home", over() and emptied() and near(s.at, s.home) and R.here() == nil and s.pinned == false and s.dark == 0, where())
  into() T.press("Stop it") T.ok("Stop it: home", over() and emptied() and near(s.at, s.home) and R.here() == nil and not s.things[s.officer], where())
  into() s.dead = true T.wait(700) T.ok("death: the infirmary waits, the room is given back", T.get("c") ~= nil and T.get("c").down ~= nil and R.here() == nil and s.pinned == false) s.dead = nil
  into() T.need("atOnce")() T.ok("switched off: home at once", near(s.at, s.home) and R.here() == nil and s.frozen == false and s.pinned == false and s.dark == 0, where())
  into() local there = {x = s.at.x, y = s.at.y} T.need("atOnce")("load")
  T.ok("the part ends because another save was loaded: you are not moved, and nothing holds you", near(s.at, there) and R.here() == nil and s.frozen == false and s.pinned == false and T.get("c") == nil, where())
  into() T.emit("player_spawned") T.wait(100) T.ok("a load: nothing is left", R.here() == nil and s.pinned == false and T.get("c") == nil)
end)
-- The cell of the station: only here, the people and the way are made up. Whether the floor and the gates are really there says a run of the game.
rule("a cell in the station after the intake", function()
  local function into(walks)
    begin() T.toggle("Intake inside the station", true) if not T.need("cfg").holding then T.toggle("A cell in the station first", true) end
    rooms({}) T.need("S").clear("a new case", "now") T.keep(T.need("C")) T.need("C").stuck = 400
    s.locks = {}
    T.fakeVh("doors_near", function(x) return {{id = x < -2680 and 2 or 1, x = x, y = 0, z = 9, far = 0.1, open = false, locked = true, lockable = true}} end)
    T.fakeVh("door_lock", function(id, on) s.locks[id] = on return true end)
    T.fake("TASK::TASK_GO_TO_COORD_ANY_MEANS", function(e, to) if walks and type(e) ~= "table" then s.at = {x = to.x, y = to.y, z = to.z} end end)
    T.fake("TASK::TASK_GO_TO_ENTITY", nil) T.fake("TASK::TASK_TURN_PED_TO_FACE_COORD", nil)
    T.press("Try it") T.till(15000, T.panel)
    T.answer("law") T.till(2000, T.panel) T.answer("ok") T.till(2000, T.panel) T.answer("ok") T.till(2000, T.panel) T.answer("ok")
    return T.till(20000, function() return (T.need("C").text() or ""):find("In the cell", 1, true) ~= nil end)
  end
  local CELL = {x = -2686.3, y = -3524.24}
  T.ok("the officer walks you there", into(true) and near(s.at, CELL), where())
  T.ok("the gate shuts behind you", s.locks[2] == true, tostring(s.locks[2]))
  local left = T.get("c").left T.wait(450) T.ok("the time counts", T.get("c").left < left - 150, left - T.get("c").left)
  s.at.x = s.at.x + 9 T.till(600, function() return near(s.at, CELL) end) T.ok("nobody walks out of it", near(s.at, CELL), where())
  T.press("Stop it") T.ok("stopped: home, the officer gone, light", over() and near(s.at, s.home) and T.need("C").text() == nil and not s.things[s.officer] and (s.dark or 0) == 0, where())
  T.ok("somebody who gets stuck is put there", into(false) and near(s.at, CELL) and s.dark == 0, where()) T.need("atOnce")()
  T.ok("switched off in the cell: home at once", near(s.at, s.home) and T.need("C").text() == nil and s.dark == 0, where())
end)
local function key(text) for _, i in ipairs((T.screen(T.screen(), ""))) do if i.text == text and i.on then i.on() T.wait(50) return true end end end
windowCase("the questions as windows", function()
  begin() T.need("most").n, T.need("most").at = 2, vh.ticks()
  T.need("ask")() local _, words = T.screen(T.screen(), "") T.shot("arrest window")
  T.ok("the arrest: stars, how long, and the two ways", T.panel() == nil and words:find("Stars; 2", 1, true) ~= nil and words:find("3 min", 1, true) ~= nil and words:find("Serve the sentence", 1, true) ~= nil, words)
  key("Go free") T.ok("free is free", T.screen() == nil and T.get("c") == nil and T.get("question") == nil)
  T.need("ask")() T.screen_close("danger") T.ok("danger: the panel asks on, once", T.panel() ~= nil and T.get("question") ~= nil) T.answer("no") T.ok("and is answered there", T.get("question") == nil and T.get("c") == nil)
  T.emit("prison_offer", {from = "police-supremacy", fine = 250}) T.till(2000, function() return T.screen() ~= nil end) _, words = T.screen(T.screen(), "")
  T.ok("gave yourself up: the fine beside the sentence", words:find("Or the fine; $250", 1, true) ~= nil and words:find("You gave yourself up", 1, true) ~= nil, words) key("Pay the fine")
  T.ok("the fine", T.get("c") == nil and select(2, T.sent("prison_answer")).yes == false)
  T.fake("WEAPON::HAS_PED_GOT_WEAPON", function(_, k) return k == T.need("arms").list[1][1] end)
  T.toggle("Intake inside the station", true) rooms({}) T.need("S").clear("a new case", "now") T.need("begin")(false)
  if not T.ok("the intake comes as a window", T.till(15000, function() return T.screen() ~= nil end)) then return end
  _, words = T.screen(T.screen(), "") T.shot("intake window")
  T.ok("with your weapon and the time on it", words:find(T.need("arms").list[1][2], 1, true) ~= nil and words:find("Sentence", 1, true) ~= nil and words:find("pockets", 1, true) ~= nil, words)
  T.press("Pay bail") T.wait(50) if T.panel() then T.answer(nil) end      -- one question at a time as a window
  T.need("atOnce")() T.till(500, function() return T.screen() == nil end)      -- the window goes a frame later in the game (2026-12-27)
  T.ok("switched off: no window stays", T.screen() == nil and T.panel() == nil and T.need("R").here() == nil)
  T.toggle("Intake inside the station", false) begin() T.need("begin")(false) T.till(3000, function() local c = T.get("c") return c and not c.moving end)
  T.purse(5000, 5000) T.press("Pay bail") _, words = T.screen(T.screen(), "") T.shot("bail window")
  T.ok("bail: what is left, and what you have", words:find("Left of your sentence", 1, true) ~= nil and words:find("In your wallet; $5000", 1, true) ~= nil, words)
  key("Out of the wallet") T.ok("paid", vh.cash() < 5000 and T.screen() == nil, vh.cash()) over()
end)
rule("things to do shorten it", function()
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
rule("the guards come into the yard", function()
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
  T.till(6000, function() return T.need("c").yardShut end)
  T.ok("one who does not let go is enough without stars", T.need("c").yardShut == true, T.notices())
end)
rule("officers in the station", function()
  begin(true)
  T.wait(1500)
  s.stars = 1
  T.ok("without your doing: home, no stars", over() and near(s.at, s.home) and s.stars == 0, where() .. ", " .. s.stars)
  begin(true)
  T.wait(1500)
  s.shoots = true T.wait(300) s.shoots, s.stars = false, 2
  T.ok("you started it: home, but the stars are yours", over() and near(s.at, s.home) and s.stars == 2, where() .. ", " .. s.stars)
  T.wait(900)
  T.ok("and not more of them", s.stars == 2 and not s.raised)
  allBack("after a fight")
end)
rule("an officer who turns on you", function()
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
rule("walking away", function()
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
rule("the ways out", function()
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
  begin(true) toYard() T.emit("player_spawned") s.mission = true T.wait(1400)
  T.ok("a mission in the prison is left alone", near(s.at, T.need("YARD")) and T.get("c") == nil and stored("open") == nil, where())
  begin(true) toYard() T.emit("player_spawned") T.wait(100)
  T.ok("a load that ends in the yard: over", T.get("c") == nil and (stored("open") or {}).x == 10)
  T.ok("and home three seconds later", T.till(9000, function() return near(s.at, s.home) and T.get("c") == nil end), where()) allBack("load")
  T.ok("no place noted any more", stored("open") == nil)
  begin(true) T.emit("player_spawned") s.at = {x = 700, y = 0, z = 5} T.wait(1400)
  T.ok("a load that ends elsewhere: you stay there", s.at.x == 700 and T.get("c") == nil and stored("open") == nil, where())
end)
rule("death in the station", function()
  local c = begin(true)
  T.wait(500)
  local left, moves = c.left, #s.moves
  s.dead = true T.emit("player_died") T.wait(1000)
  T.ok("the sentence does not end", T.get("c") == c and c.down ~= nil and (T.task("custody") or ""):find("infirmary", 1, true) ~= nil, tostring(T.task("custody")))
  T.ok("the game's own course is left alone", #s.moves == moves and s.frozen ~= true and (s.dark or 0) == 0)
  s.black = true T.wait(500)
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
  T.wait(1500)
  T.near("the time in bed counts", (left - c.left) / 1000, 1.5, 0.6)
  T.ok("the medic wants about 20 s", c.bed - vh.ticks() > 14000 and c.bed - vh.ticks() < 19500, tostring(c.bed - vh.ticks()))
  c.bed = vh.ticks() + 2000                       -- the rest of it, but for two seconds, is left out
  T.ok("then back in the station", T.till(6000, function() return c.place == "station" and not c.moving end) and near(s.at, T.need("STATION")) and things() == 0, where())
  T.near("with what is left", (left - c.left) / 1000, 5, 1.5)
  T.ok("the yard is still open, but not at once", not c.yardShut and c.stationTill <= c.left - 15000)
  T.ok("nothing was paid", vh.cash() == 1000 and vh.bank() == 5000)
  c.left = 200
  T.ok("and home at the end, not to the hospital", over() and near(s.at, s.home) and s.hand == PISTOL, where()) allBack("after a death")
end)
rule("killed by the guards, and twice", function()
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
rule("ways out while you are down", function()
  begin(true) die() T.press("Stop it") T.wait(500)
  T.ok("stop it: the game first", T.get("c") ~= nil and near(s.at, HOSPITAL) and T.told("bring you back first"), T.notices())
  skipSave() T.ok("then home", over() and near(s.at, s.home), where()) allBack("stopped while down")
  begin(true) die(function() s.minute = 500 s.at = {x = 700, y = 0, z = 5} end) T.wait(1700)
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
rule("an infirmary without furniture", function()
  begin(true) s.noSpawn = true die() skipSave()
  T.ok("spawning is off: the bare room", inBed() and things() == 0 and near(s.at, T.need("SICKBAY")), where())
  T.need("c").bed = 0
  T.ok("and on it goes", T.till(6000, function() local c = T.get("c") return c and c.place == "station" and not c.moving end), where())
end)
rule("death without a sentence", function()
  begin() local moves = #s.moves T.mark() die() T.wait(2500)
  T.ok("stays the game's business", #s.moves == moves and near(s.at, HOSPITAL) and T.get("c") == nil and T.sent("hospital_bill") == 0 and s.spawned == 0, where())
end)
rule("switched off in the yard", function()
  begin(true) toYard()
  T.need("atOnce")()                             -- what vh.on_stop runs, also after an error: without a moment to wait
  T.ok("home in the same moment", near(s.at, s.home) and s.heading == 1.5 and s.hand == PISTOL, where()) allBack("switched off")
end)
rule("another character", function()
  begin(true) toYard()
  s.other = {who = "the other character", GET_ENTITY_COORDS = {x = 0, y = 0, z = 0}, GET_PLAYER_WANTED_LEVEL = 0}
  T.wait(400)
  T.ok("over, the place is kept for the first one", T.get("c") == nil and (stored("open") or {}).x == 10) allBack("character")
end)
rule("bail is not paid by somebody else", function()
  begin(true) T.wait(400) T.need("c").try = nil T.need("c").left = 55000
  T.purse(5000, 5000) T.press("Pay bail") T.wait(20)
  s.other = {who = "the other character", GET_ENTITY_COORDS = {x = 0, y = 0, z = 0}, GET_PLAYER_WANTED_LEVEL = 0}
  T.answer("wallet") T.ok("the question of the first one costs the other one nothing", vh.cash() == 5000, vh.cash())
  T.wait(400) T.ok("and it is over", T.get("c") == nil) allBack("bail of somebody else")
end)
rule("bail", function()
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
rule("a bank that is slow", function()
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
local function arrest(getter, film)                 -- as the pictures of 2026-12-22 showed it: a scene, dark, set down elsewhere, no stars
  begin()
  s.film = film == true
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
rule("the question after an arrest", function()
  arrest(true) T.wait(1500)
  T.ok("not before the game has saved", T.panel() == nil) T.need("arrest").calm = T.need("arrest").calm - 9000
  T.ok("then a question", T.till(10000, T.panel) and T.panel().name == "Prison", T.notices())
  T.answer("no") T.wait(500)
  T.ok("no is no", T.get("c") == nil and #s.moves == 0)
  arrest(false)
  later()
  T.ok("without the game's word: the dark screen, the way and the money tell it", T.panel() ~= nil)
  T.answer(nil, "timeout") T.wait(300)
  T.ok("no answer is no", T.get("c") == nil and #s.moves == 0)
  arrest(true, true) later()
  T.ok("no question while the game still films you", T.panel() == nil and T.get("arrest") == nil and T.get("waits") ~= nil)
  s.stars = 1
  T.ok("the police after you meanwhile: it is not asked any more", T.till(1500, function() return T.get("waits") == nil end) and T.panel() == nil)
  s.film, s.stars = false, 0
  T.set("waits", vh.ticks())
  T.ok("it comes as soon as you have the camera again", T.till(4000, T.panel), T.notices())
  T.answer("go")
  T.ok("yes starts it", T.till(4000, function() local c = T.get("c") return c and not c.moving end) and near(s.at, T.need("STATION")) and T.need("c").try == false, where())
  T.need("c").left = 100
  T.ok("served: free at the gate, not where the game had put you", over() and near(s.at, T.need("GATE")), where())
  allBack("sentence")
end)
rule("you gave yourself up", function()
  local function answered() local n, v = T.sent("prison_answer") return n, v and v.yes end
  local function offer(quick) T.emit("prison_offer", {from = "police-supremacy", fine = 250}) if quick then T.till(4000, function() return T.panel() or answered() > 0 end) end return T.panel() end
  begin()
  s.stars = 1 T.emit("prison_offer", {from = "police-supremacy", fine = 250}) T.wait(400) s.stars = 0
  T.ok("the question, once the stars are gone", T.till(4000, T.panel) and T.panel().name == "Prison" and answered() == 0, T.notices())
  T.answer("go") T.wait(200)
  local n, yes = answered()
  T.ok("yes: a sentence, and Police Supremacy hears it", T.get("c") ~= nil and not T.get("c").try and n == 1 and yes == true, tostring(yes))
  begin() offer(true) T.answer("fine") T.wait(200)
  n, yes = answered()
  T.ok("the fine: nothing begins", T.get("c") == nil and n == 1 and yes == false, tostring(yes))
  begin() T.toggle("Ask after an arrest", false) offer(true) n, yes = answered()
  T.ok("the question is switched off: the fine", T.get("question") == nil and n == 1 and yes == false, tostring(yes))
  T.toggle("Ask after an arrest", true)
end)

rule("a patrol car brought you", function()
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
  T.emit("prison_offer", {from = "police-supremacy", fine = 250, home = home, how = "shot"}) T.till(4000, T.panel)
  T.ok("shot down: nobody says that you gave yourself up", T.told("The police shot you down. Do you want") and not T.told("You gave yourself up"), T.notices()) T.answer("go")
  T.ok("not in the hall: the dark way there", T.till(4000, function() c = T.get("c") return c and not c.moving end) and #s.moves > 0, #s.moves .. " moves")
  T.emit("player_spawned", {}) T.wait(300)
  begin() T.emit("prison_offer", {from = "police-supremacy", fine = 250, home = {x = "far"}}) T.till(4000, T.panel) T.answer("go") T.wait(300)
  c = T.get("c")
  T.ok("a place that is none: where you stand, as always", c and near(c.home, s.home), c and tostring(c.home.x) or "no sentence")
end)
rule("while you are asked in the hall, nobody goes for you", function()
  local home = {x = 910, y = 820, z = 6, h = 0.5}
  local function hall() begin() s.at = {x = -2654.6, y = -3530.5, z = 10.4} T.emit("prison_offer", {from = "police-supremacy", fine = 250, home = home}) T.wait(100) end
  local function on() return s.rows["Never wanted"] == true and s.rows["Police ignore you"] == true end
  local function off() return s.rows["Never wanted"] == false and s.rows["Police ignore you"] == false end
  hall() T.ok("both rows are on before the question comes", on() and stored("held") ~= nil) T.till(4000, T.panel) T.answer("fine")
  T.ok("the fine: they go back a moment later", T.till(4000, off) and stored("held") == nil)
  hall() T.till(4000, T.panel) T.answer("go") T.wait(300) T.ok("the sentence: they stay on", on() and stored("held") == nil and T.get("c") ~= nil) T.press("Stop it") over() T.ok("and go back with it", off())
  hall() T.till(4000, T.panel) T.need("atOnce")() T.ok("switched off in the middle: back at once", off() and stored("held") == nil and T.panel() == nil)
  begin() s.rows["Never wanted"] = true s.at = {x = -2654.6, y = -3530.5, z = 10.4} T.emit("prison_offer", {from = "police-supremacy", fine = 250, home = home}) T.till(4000, T.panel) T.answer("fine")
  T.ok("one you had on yourself stays on", T.till(4000, function() return s.rows["Police ignore you"] == false end) and s.rows["Never wanted"] == true) s.rows["Never wanted"] = false
  begin() T.emit("prison_offer", {from = "police-supremacy", fine = 250}) T.wait(100) T.ok("asked where you gave up: they are not touched", off()) T.till(4000, T.panel) T.answer("fine") T.wait(200)
end)
rule("your weapons are written down, and stay yours", function()
  local arms = T.need("arms")
  T.ok("62 guns are known", #arms.list == 62, #arms.list)
  local has = {} T.fake("WEAPON::HAS_PED_GOT_WEAPON", function(_, k) return has[k] == true end)
  T.ok("nothing: no words", arms.words(arms.look(nil)) == nil)
  for i = 1, 5 do has[arms.list[i][1]] = true end
  local got = arms.look(nil) T.ok("five: three names and a number", #got == 5 and arms.words(got) == arms.list[1][2] .. ", " .. arms.list[2][2] .. ", " .. arms.list[3][2] .. " and 2 more", arms.words(got))
  T.ok("two", arms.words({got[1], got[2]}) == got[1][2] .. " and " .. got[2][2])
  T.mark() arms.back({guns = got, listed = true}) T.ok("all there afterwards: you hear it", T.told("your weapons are yours again: " .. got[1][2]), T.notices())
  T.mark() has[got[1][1]] = nil arms.back({guns = got, listed = true}) T.ok("one is missing: nothing wrong is said", not T.told("yours again"), T.notices())
  T.mark() arms.back({guns = got}) T.ok("never written down: not a word", not T.told("yours again"))
end)
rule("what the release test sends", function()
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
rule("when it does not start", function()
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
  if o.before then o.before() end
  T.need("begin")(o.try or false, nil, nil, {minutes = minutes, court = o.court})
  T.till(4000, function() local c = T.get("c") return c and not c.moving end)
  T.mark()
  return T.get("c"), D, A
end
local function jump(D, ms)                       -- to that time of the day: until the mod has looked at it, and once more at the place it takes you to
  local function looked() local d = D.now() local at = d and d.elapsed T.till(600, function() local e = D.now() return not e or e ~= d or e.elapsed ~= at end) end
  D.now().elapsed = ms looked()
  local c = T.get("c")
  if c and c.moving then T.till(4000, function() c = T.get("c") return not c or not c.moving end) looked() end
  T.wait(60)
end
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

rule("the prison's clock", function()
  local D = T.need("D")
  T.ok("a day is ten real minutes", D.DAY == 600000, tostring(D.DAY))
  local names, times = {}, {}
  for _, p in ipairs(D.PARTS) do names[#names + 1] = D.partAt(p.from).name times[#times + 1] = D.clock(p.from) end
  T.ok("from roll call to lock-up", table.concat(names, ", ") == "Roll call, Breakfast, Work, Yard, Dinner, Lock-up", table.concat(names, ", "))
  T.ok("06:00 to 22:00", times[1] == "06:00" and D.clock(599999) == "21:59", table.concat(times, " "))
  local ok = true for _, p in ipairs(D.PARTS) do if D.partAt(p.from + p.ms - 1).id ~= p.id then ok = false end end
  T.ok("each part to its last moment", ok)
end)

panelCase("a whole day, part by part", function()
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
    if p.id == "yard" then T.till(2500, function() return #D.now().people == 3 end) T.ok("a guard and two inmates", #D.now().people == 3, #D.now().people) T.ok("train: respect", step(D, "train") and D.now().respect == 35, D.now().respect) end
  end
  T.log("day", table.concat(seen, " | "))
  T.ok("good conduct took time off too", D.now().offs > 80000, D.now().offs)
  jump(D, D.DAY + 500) T.ok("the next day begins anew", D.dayNo() == 2 and next(D.now().done) == nil, D.dayNo())
  c.left = 200 T.ok("served: home", over() and near(s.at, T.need("GATE"), 1), where())
  T.ok("the wage is in the wallet", vh.cash() == 1140 and select(2, T.sent("income")).kind == "wage", "$" .. vh.cash())
  T.ok("nobody stays behind", things() == 0, things())
  allBack("a whole day")
end)

-- A stand-in for Shops and counters: it has these rooms, brings you in and lets you go, as houses.txt has them, in metres around (x, y).
local function shops(rooms, x, y, move, where)
  local o, emit = {went = {}, x = x, y = y}, T.need("_ENV").vh.emit
  local function spot(q) return {x = x + q[1], y = y + q[2], z = 11.3 + (q[4] or 0), h = q[3]} end
  local function later(name, v) vh.after(30, function() T.emit(name, v) end) end
  T.fakeVh("emit", function(name, v)
    if name == "inside_ask" then local list = {} for id in pairs(rooms) do if not o.none then list[#list + 1] = id end end later("inside_state", {from = "shops", list = list})
    elseif name == "inside_go" then
      local spots = {} for id, q in pairs(rooms[v.id] or {}) do spots[id] = spot(q) end
      if o.no or not rooms[v.id] then later("inside_ready", {["for"] = v.from, id = v.id, ok = false, why = o.no or "no such room", spots = {}})
      else
        o.went[#o.went + 1], o.id, o.last, o.back = v.id, v.id, v, o.back or where()
        local at = spots[v.spot] or spot({0, 1, 0}) move({x = at.x, y = at.y, z = at.z + 1})
        later("inside_ready", {["for"] = v.from, id = v.id, ok = true, spots = spots})
      end
    elseif name == "inside_hold" then o.held = (o.held or 0) + 1
    elseif name == "inside_leave" and o.id then
      local id = o.id o.id = nil
      if not v.here then move(v.to and {x = v.to.x, y = v.to.y, z = v.to.z + 1} or o.back) end
      o.back, o.gone = nil, v.here and "drop" or "back"
      later("inside_left", {["for"] = v.from, id = id, why = "done"})
    end
    return emit(name, v)
  end)
  return o
end
local CELLS = {cell = {bed = {0.1, 2.2, 3.1}, door = {1.2, 0.9, 3.1}}, canteen = {table = {-1.45, 2.3, -1.6}, other = {-1.45, 4.9, -1.6}, guard = {1.4, 6.5, 2.4}, mate = {-0.2, 6.5, 3.1}},
  work = {boxes = {-3, 1.6, 3.1}, board = {-1, 0.9, 3.1}, mat = {4.4, 2, 3.1}, window = {0, 3.6, 0}, guard = {5.6, 3.6, 2.1}, mate = {-5.6, 3.4, -2.1}}}
-- Named for the questionnaire (question 474): T.case("cell, canteen and workshop")
rule("cell, canteen and workshop", function()
  T.need("begin") local o
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 0)    -- the block of the game is not there: the rooms of Shops and counters
  local c, D = day(20, {people = true, before = function() o = shops(CELLS, -2850, -2920, function(p) s.at = xyz(p) end, function() return xyz(s.at) end) end})
  T.ok("the roll call is in your cell", c.house ~= nil and c.house.id == "cell" and near(s.at, {x = -2850, y = -2920}, 8), where())
  T.wait(600) T.ok("alone there: no guard, no inmate", #D.now().people == 0, #D.now().people)
  T.ok("the page and the line say it", T.says("The day") ~= nil and (T.task("custody") or ""):find("Roll call", 1, true) ~= nil, tostring(T.task("custody")))
  T.ok("stand in line at the door of the cell", step(D, "line"))
  jump(D, D.PARTS[2].from + 1000) T.till(3000, function() return c.house and c.house.id == "canteen" and not c.moving end) T.till(2500, function() return #D.now().people == 2 end)
  T.ok("breakfast in the canteen", c.house ~= nil and c.house.id == "canteen" and c.place == "station", tostring(c.house and c.house.id))
  T.ok("a guard at the wall and somebody at your table", #D.now().people == 2, #D.now().people) T.ok("you eat", step(D, "breakfast"))
  T.wait(600) T.ok("and nobody brings you back from there", c.house ~= nil and c.outAt == nil)
  jump(D, D.PARTS[3].from + 1000) T.till(3000, function() return c.house and c.house.id == "work" and not c.moving end)
  T.ok("the work is in the workshop", c.house ~= nil and c.house.id == "work", tostring(c.house and c.house.id)) T.ok("mop, carry, write", step(D, "mop") and step(D, "boxes") and step(D, "lists"))
  jump(D, D.PARTS[4].from + 1000) T.ok("the yard is the yard", c.place == "yard" and c.house == nil and o.gone == "drop" and near(s.at, D.PARTS and T.need("PLACES").yard, 3), where())
  jump(D, D.PARTS[5].from + 1000) T.till(3000, function() return c.house and not c.moving end) T.ok("dinner in the canteen again", c.house ~= nil and c.house.id == "canteen")
  jump(D, D.PARTS[6].from + 1000) T.till(3000, function() return c.house and c.house.id == "cell" and not c.moving end) T.ok("lock-up in the cell", c.house ~= nil and c.house.id == "cell") T.ok("rest on your bed", step(D, "rest"))
  o.id = nil T.emit("inside_left", {["for"] = T.need("ID"), id = "cell", why = "fell"}) T.till(6000, function() return near(s.at, T.need("PLACES").station, 3) and not c.moving end)
  T.ok("the room is gone: back to the hall, and there it stays", c.house == nil and c.roomsShut == true and near(s.at, T.need("PLACES").station, 3), where())
  c.left = 200 T.ok("served: out of the gate", over() and near(s.at, T.need("GATE"), 1), where())
  T.ok("nobody stays behind", things() == 0, things()) allBack("a day in the rooms")
end)
rule("the rooms of the prison: no, off, and the ways out", function()
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 0)
  local o local function with(no) return function() o = shops(CELLS, -2850, -2920, function(p) s.at = xyz(p) end, function() return xyz(s.at) end) o.no = no end end
  local c, D = day(20, {before = with("floor")}) T.ok("a room that does not hold: the hall, as before", c.house == nil and c.roomsShut and near(s.at, T.need("PLACES").station, 3), where()) T.wait(600) T.ok("and the roll call is there", step(D, "line"))
  T.press("Stop it") over() allBack("without a room")
  c, D = day(20, {before = with()}) T.ok("in the cell", c.house ~= nil) T.press("Stop it") T.ok("stopped in the cell: home", over() and near(s.at, s.home) and o.id == nil, where()) allBack("stopped in the cell")
  T.toggle("Cell, canteen and workshop", false) c, D = day(20, {before = with()}) T.ok("switched off: the hall, and nobody asks", c.house == nil and #o.went == 0) T.press("Stop it") over() T.toggle("Cell, canteen and workshop", true)
  c, D = day(20, {before = with()}) die() T.ok("death in the cell: the infirmary", inBed() and c.house == nil and o.id == nil) T.press("Stop it") over() allBack("death in the cell")
end)

-- The cell block of the game: a room there, a floor that holds, and what follows when one of them is missing or its guards want you out.
panelCase("the cell block of the game, and what stands in for it", function()
  if not T.rehearsal then return end
  local B, o, pins = T.need("BLOCK"), nil, 0
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 7) T.fake("INTERIOR::IS_INTERIOR_READY", true)
  T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", function() pins = pins + 1 end) T.fake("INTERIOR::UNPIN_INTERIOR", function() pins = pins - 1 end)
  local shut = false
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return not shut and (near(s.at, B.cell, 9) or near(s.at, B.canteen, 9)) and 7 or 0 end)
  local function with() o = shops(CELLS, -2850, -2920, function(p) s.at = xyz(p) end, function() return xyz(s.at) end) end
  local c, D = day(20, {people = true, before = with})
  T.ok("the roll call is in the real cell", c.house ~= nil and c.house.real and c.house.id == "cell" and near(s.at, B.cell, 1) and #o.went == 0, where()) T.ok("you are let go and it is light", s.frozen ~= true and (s.dark or 0) == 0)
  T.wait(600) T.ok("nobody of ours in there", #D.now().people == 0, #D.now().people) T.ok("stand in line at the bars", step(D, "line"))
  jump(D, D.PARTS[2].from + 1000) T.till(3000, function() return c.house and c.house.id == "canteen" and not c.moving end) T.till(2500, function() return #D.now().people == 2 end)
  T.ok("breakfast in the day room", c.house.real and near(s.at, B.canteen, 9), where()) T.ok("a guard and somebody at your table", #D.now().people == 2, #D.now().people) T.ok("you eat", step(D, "breakfast"))
  jump(D, D.PARTS[3].from + 1000) T.till(3000, function() return c.house and c.house.id == "work" and not c.moving end) T.ok("the workshop is still the one of Shops and counters", c.house.id == "work" and not c.house.real and pins == 0, pins)
  jump(D, D.PARTS[6].from + 1000) T.till(3000, function() return c.house and c.house.id == "cell" and not c.moving end) T.ok("lock-up in the real cell", c.house.real) T.ok("rest", step(D, "rest"))
  s.stars = 1 T.till(6000, function() return c.house and not c.house.real and not c.moving end) T.ok("a star in there: the cell of Shops and counters, no star", c.house ~= nil and c.house.id == "cell" and not c.house.real and c.blockShut and s.stars == 0, s.stars)
  T.press("Stop it") over() T.ok("the rooms are given back", pins == 0, pins) allBack("the real cell")
  shut = true c, D = day(20, {before = with}) T.ok("it does not load: the cell of Shops and counters", c.house ~= nil and c.house.id == "cell" and not c.house.real and s.frozen ~= true, where()) T.press("Stop it") over() allBack("no real cell")
  for id, b in pairs(B) do if type(b) == "table" and b.spots then for name, p in pairs(b.spots) do T.ok(id .. ", " .. name .. ": you may stand there without being brought back", math.sqrt((p[1] - b.x) ^ 2 + (p[2] - b.y) ^ 2) < b.reach - 0.5) end end end
end)
panelCase("the cell block of the game without a floor, and no other room", function()
  if not T.rehearsal then return end
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 7) T.fake("INTERIOR::IS_INTERIOR_READY", true) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() s.at.z = 9 return 7 end)
  local c = day(20, {before = function() shops(CELLS, -2850, -2920, function(p) s.at = xyz(p) end, function() return xyz(s.at) end).none = true end}) T.till(6000, function() return not c.moving end)
  T.ok("you are in the hall, and let go", c.house == nil and c.blockShut and c.roomsShut and near(s.at, T.need("PLACES").station, 3) and s.frozen ~= true, where()) T.press("Stop it") over() allBack("no room at all")
end)
-- The same block without anything made up: every place has a floor, it is lit, and with the rows of the menu no star comes. Pictures: cell-block-...
panelCase("the cell block of the game, for real", function()
  local source = vh.read_file("parts/prison/inside.lua") T.ok("the helper for the rooms is there", source ~= nil)      -- in the test the folder is that of Better Life (2026-12-30)
  if T.rehearsal then return T.skip("the cell block of the game", "only in the game") end
  local n, B = vh.native, T.need("BLOCK")
  local me = n("PLAYER::PLAYER_PED_ID")
  if n("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("the cell block of the game", "you are not on foot") end
  local back, turn, rows = n("ENTITY::GET_ENTITY_COORDS", me, true), n("ENTITY::GET_ENTITY_HEADING", me), {}
  local I = load(source, "=inside")()(vh, {n = n, log = function(t) T.log("block", t) end})
  for _, r in ipairs(T.need("ROWS")) do local ok, on = vh.row_state("Wanted", r) if ok and not on then rows[#rows + 1] = r vh.row("Wanted", r, true) end end
  T.later(function()
    I.leave(me, {x = back.x, y = back.y, z = back.z - 1.0, h = turn}, function(ms) vh.wait(ms) return true end)
    n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me)
    for _, r in ipairs(rows) do vh.row("Wanted", r, false) end
  end)
  if not T.ok("Never wanted and Police ignore you can be switched", #rows == 2 or vh.row_state("Wanted", "Never wanted") == true) then return end
  for _, id in ipairs({"cell", "canteen"}) do
    local b, list, stars = B[id], {}, 0
    n("ENTITY::FREEZE_ENTITY_POSITION", me, true) I.put(me, b, b.h) I.ground(me, function(ms) T.wait(ms) return true end)
    local room, why = I.load(b, function(ms) T.wait(ms) return true end)
    if not T.game(id .. ": the room of the game is there", room ~= nil, tostring(why)) then return end
    list[1] = {"entry", b.x, b.y, b.h} for name, p in pairs(b.spots) do list[#list + 1] = {name, p[1], p[2], p[3]} end
    for _, p in ipairs(list) do
      n("ENTITY::FREEZE_ENTITY_POSITION", me, false)
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = p[2], y = p[3], z = b.z}, false, false, false, 0.0) I.face(me, p[4]) T.wait(1500)
      local q = n("ENTITY::GET_ENTITY_COORDS", me, true)
      T.game(id .. ", " .. p[1] .. ": you stand there, on the floor", I.room(me) ~= 0 and math.abs(q.z - b.z) < 0.4 and near(q, {x = p[2], y = p[3]}, 0.5), string.format("%.1f %.1f %.2f, room %s", q.x, q.y, q.z, tostring(I.room(me))))
      T.shot("cell-block-" .. id .. "-" .. p[1])
      stars = math.max(stars, n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0)
    end
    for _ = 1, 20 do T.wait(500) stars = math.max(stars, n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) end
    T.game(id .. ": no star, ten seconds longer", stars == 0, stars)
    local fights = 0 for _, q in ipairs(vh.nearby_people(30) or {}) do local e = type(q) == "table" and (q.ped or q.handle or q[1]) or q if e and n("PED::IS_PED_IN_COMBAT", e, me) == true then fights = fights + 1 end end
    T.game(id .. ": nobody attacks you", fights == 0, fights)
  end
end)

-- The cell of the station as a player meets it, begun with "Try it": the intake, the way, the cell, the prison and home. The way from the arrest to
-- here with City services is a case of the whole mod (better-life/test.lua), because only one part runs while its test does.
do
  local eyes = vh.read_file("parts/city-services/eyes_test.lua") or vh.read_file("better-life/parts/city-services/eyes_test.lua")
  local K = eyes and load(eyes, "=eyes_test.lua")()(T, vh)
  if K then K.real("for real: the cell of the station", function(me)
    local n, cfg, C = K.n, T.need("cfg"), T.need("C")
    if T.get("c") then return T.skip("the cell of the station", "a sentence runs") end
    T.keep(cfg) cfg.intake, cfg.holding = true, true
    T.fakeVh("screen_open", function() return false end)
    T.later(function() T.need("atOnce")() end)
    local home = K.pos(me)
    T.press("Try it")
    if not T.game("the intake comes", T.till(40000, T.panel) ~= nil and T.panel() ~= nil) then return end
    T.wait(1000) T.shot("station-intake")
    for _, a in ipairs({"law", "ok", "ok", "ok"}) do if not T.till(12000, T.panel) then break end T.answer(a) T.wait(300) end
    if not T.game("the officer takes you to a cell", T.till(30000, function() return C.text() ~= nil end)) then return end
    local shots, nextAt, trail = 0, 0, {}
    local inside = T.till(90000, function()
      if vh.ticks() >= nextAt then nextAt, shots = vh.ticks() + 5000, shots + 1 local p = K.pos(me) trail[#trail + 1] = string.format("%.1f %.1f %.2f", p.x, p.y, p.z) if shots <= 5 then T.shot("station-way-" .. shots) end end
      return (C.text() or ""):find("In the cell", 1, true) ~= nil or C.text() == nil
    end) and C.text() ~= nil
    T.value("the way", table.concat(trail, " | "))
    local p = K.pos(me) T.game("in the cell", inside, string.format("%.1f %.1f %.2f", p.x, p.y, p.z))
    for _, d in ipairs(vh.doors_near(-2684.6, -3523.0, 10.4, 9) or {}) do T.log("station door", string.format("%s %.2f %.2f %.2f open %s locked %s fixed %s", tostring(d.id), d.x, d.y, d.z, tostring(d.open), tostring(d.locked), tostring(d.fixed))) end
    if not inside then return end
    T.wait(3000) T.shot("station-cell") K.shot(me, "station-cell-side") p = K.pos(me)
    T.game("you stand on the floor", math.abs(p.z - 10.42) < 0.4, string.format("%.2f", p.z))
    T.game("no stars", (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) == 0)
    T.game("then into the prison", T.till(75000, function() local c = T.get("c") return C.text() == nil and c and not c.moving end) == true)
    T.wait(1500) T.shot("prison-after-the-cell") T.press("Stop it")
    T.game("home again", T.till(20000, function() return T.get("c") == nil and K.far(K.pos(me), home) < 4 end) == true)
  end, function() T.ok("the cell has a way", #T.need("C").WAY == 4) end) end
  -- A real blow in the prison: at somebody who sits there, then at a guard. "Try it": nothing goes into the file of the police.
  if K then K.real("for real: blows in the prison", function(me)
    local n, cfg = K.n, T.need("cfg")
    if T.get("c") then return T.skip("blows in the prison", "a sentence runs") end
    T.keep(cfg) cfg.intake, cfg.holding, cfg.day, cfg.people = false, false, true, true
    T.fakeVh("screen_open", function() return false end)
    T.later(function() T.need("atOnce")() end)
    local home = K.pos(me)
    T.press("Try it")
    if not T.game("you serve", T.till(40000, function() local c = T.get("c") return c and not c.moving end) == true) then return end
    T.wait(4000) T.shot("prison-before")
    local c = T.get("c")
    for _, w in ipairs({{"an inmate", "a_m_m_beach_01", 30000}, {"an officer", "s_m_x_ca_policeambient_00", 60000}}) do
      if T.get("c") ~= c then break end
      local p, q = K.pos(me), nil
      for i = 0, 7 do                            -- on the same floor: before you stands a counter, and on it no blow reached the officer (2026-12-31)
        local a = i * math.pi / 4
        q = K.person(w[2], {x = p.x + math.cos(a) * 1.3, y = p.y + math.sin(a) * 1.3, z = p.z - 1.0})
        local o = q and K.there(q) and K.pos(q)
        if o and math.abs(o.z - p.z) < 0.25 and math.sqrt((o.x - p.x) ^ 2 + (o.y - p.y) ^ 2) < 2.2 then break end
        if q and K.there(q) then vh.delete(q) end
        q = nil
      end
      if q then
        K.face(q, me) K.face(me, q) T.wait(800)      -- first seen unhurt
        local before, extra, health = c.left, c.extra or 0, n("ENTITY::GET_ENTITY_HEALTH", q)
        n("TASK::TASK_COMBAT_PED", me, q, 0, 16, 0, 0)
        local hit = T.till(5000, function() return (c.extra or 0) > extra end)
        if not hit then                          -- in the station the figure strikes nobody by itself (2026-12-31): a blow in your name
          T.value("the blow at " .. w[1], "by the test") n("PED::APPLY_DAMAGE_TO_PED", q, 5, 0, me, true, vh.joaat("WEAPON_UNARMED"))
          hit = T.till(5000, function() return (c.extra or 0) > extra end)
        end
        n("TASK::CLEAR_PED_TASKS", me, true, false)
        T.shot("prison-blow-" .. (w[3] // 1000))
        T.game("a blow at " .. w[1] .. " costs time", hit == true and c.extra - extra >= w[3], string.format("%d s more, %d s left before, %d now, health %s then %s", ((c.extra or 0) - extra) // 1000, before // 1000, c.left // 1000, tostring(health), tostring(n("ENTITY::GET_ENTITY_HEALTH", q))))
        T.game("it is said (" .. w[1] .. ")", T.told("you attacked " .. w[1]) ~= nil and T.told("you attacked " .. w[1]) ~= false, T.notices())
        vh.delete(q) T.wait(3000) T.shot("prison-after-blow-" .. (w[3] // 1000))
      else T.value("a blow at " .. w[1], "nobody could be placed") end
    end
    if T.get("c") then T.press("Stop it") end
    T.game("home again, unhurt and without stars", T.till(20000, function() return T.get("c") == nil and K.far(K.pos(me), home) < 4 end) == true and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) == 0)
  end, function() T.ok("blows are looked at", T.need("X").look ~= nil) end) end
end

rule("a short sentence has the yard in it", function()
  local c, D = day(3)
  T.ok("it begins in the last minute of the work", D.words():find("Work", 1, true) ~= nil and D.partAt(D.now().elapsed).id == "work", D.words())
  jump(D, D.now().first + 60500) T.ok("then the yard", c.place == "yard", c.place)
  T.press("Stop it") T.ok("stop it in the middle: home at once", over() and near(s.at, s.home), where())
  allBack("the middle of the day")
end)

rule("the most that can be taken off", function()
  local c, D = day(6)
  T.ok("a third", D.off(c, 90000) == 90000 and D.off(c, 90000) == 30000 and D.off(c, 90000) == 0, D.now().offs)
  T.ok("a sentence of the court is at most 25 minutes", (function() T.emit("verdict", {id = "x", what = "a test", result = "prison", minutes = 90, days = 9}) T.wait(60) return T.need("A").my.due.minutes == 25 end)())
end)

local function withBully(D)
  T.need("cfg").bully = 2
  jump(D, D.PARTS[4].from + 1000) T.till(4000, function() return #D.now().people == 3 end)
  for _, q in ipairs(D.now().people) do if q.o and q.o.kind == "bully" then return q end end
end
panelCase("the bully, and four ways out", function()
  local c, D = day(20, {people = true})
  local q = withBully(D)
  if not T.ok("he is in the yard", q ~= nil) then return end
  for _, way in ipairs({"guard", "pay", "away", "firm"}) do
    D.now().alarm = 0
    local respect, conduct, cash = D.now().respect, D.now().conduct, vh.cash()
    D.harass(q, q.o)
    T.ok("first he only looks", D.now().harass.step == 1 and (T.panel() == nil or T.panel().kind == "prompt"), D.now().harass.step)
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

rule("he shoves twice at most", function()
  local _, D = day(20, {people = true}) local q = withBully(D)
  luck(function(a, b) return b or a or 1 end)
  D.harass(q, q.o) D.ask() T.answer("firm") T.wait(100)
  T.ok("he does not go", D.now().harass ~= nil and D.now().harass.tries == 1 and T.told("shoves you"), T.notices())
  D.ask() T.answer("firm") T.wait(100) T.ok("the guard ends it", D.now().harass == nil and T.told("pulls him away"), T.notices())
end)

rule("whoever you hit costs you time", function()
  local c, D = day(3)
  local e = {who = 1, at = xyz(s.at), HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = false, GET_PED_RELATIONSHIP_GROUP_HASH = 1, CLEAR_ENTITY_LAST_DAMAGE_ENTITY = function(q) q.HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = false end}
  T.fakeVh("nearby_people", function() return {e} end)
  local X = T.need("X") X.look(c)
  local total = c.total e.HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = true X.look(c)
  T.ok("an inmate: 30 seconds more, and the cell", c.total == total + 30000 and D.now().alarm == 3, c.total - total)
  e.HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = true X.look(c) T.ok("the next blow is the same attack", c.total == total + 30000, c.total - total)
  local g = {} for k, v in pairs(e) do g[k] = v end g.GET_PED_RELATIONSHIP_GROUP_HASH, g.HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = T.need("COP"), true e = g
  T.mark() X.look(c) local _, v = T.sent("offence")
  T.ok("an officer: a minute more, and an entry", c.total == total + 90000 and v ~= nil and v.grade == 2 and v.from == "prison", c.total - total)
  c.extra = 300000 c.hit = {} e.HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = true X.look(c) T.ok("five minutes more at most", c.total == total + 90000, c.total - total)
end)
rule("the alarm in steps", function()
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

rule("the others in the yard", function()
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

windowCase("the plan of the day", function()
  T.press("The plan of the day") T.ok("no sentence, no plan", T.screen() == nil and T.told("no sentence"), T.notices())
  local c, D = day(20) jump(D, D.PARTS[4].from + 1000)
  T.press("The plan of the day") local page, words = T.screen(T.screen(), "") local clock = D.clock(D.now().elapsed)      -- a picture takes a second, and that is a minute in there
  T.shot("plan of the day")
  T.ok("six parts, the yard is on, and how you behave", page ~= nil and page[1].kind == "bar" and page.right == clock and page[3].right == "Roll call" and page[3].tone == "quiet" and page[6].tone == "good" and page[6].right == "Yard", words)
  key("Back to the day") T.ok("away again", T.screen() == nil and T.need("c").ask == nil and T.need("c").leaving == nil)
  jump(D, D.PARTS[6].from + 1000) D.phone(c) page, words = T.screen(T.screen(), "") T.ok("the telephone has it too", words:find("Who is it going to be", 1, true) ~= nil and words:find("Lock-up", 1, true) ~= nil, words) T.shot("telephone window")
  key("Your lawyer") T.ok("one call", D.now().calls == 1 and T.screen() == nil) T.press("Stop it") over()
end)
panelCase("telephone and a visit", function()
  local c, D = day(20, {people = true})
  jump(D, D.PARTS[6].from + 1000)
  D.phone(c) T.answer("partner") T.wait(100) T.ok("one call: calmer", D.now().calls == 1 and T.sent("calm") >= 1)
  D.phone(c) T.ok("and only one a day", T.told("one call a day"), T.notices())
  D.now().conduct = 55 local left = c.left
  T.ok("the lawyer comes", D.visit(c, "lawyer") and D.now().visitor ~= nil, T.notices())
  T.need("S") D.now().visitor.done = nil
  local q = D.now().visitor s.at = xyz(q.at) s.does["Talk to Your lawyer"]() T.wait(100)
  T.ok("45 seconds less, and the diary knows who came", left - c.left >= 45000 and select(2, T.sent("deed")).who == "Your lawyer", left - c.left) T.shot("visit")
  T.ok("not twice a day", D.visit(c, "friend") == false)
end)

panelCase("four ways out of the prison", function()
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
    if id == "door" then T.ok("the door is not paid before it opens", vh.cash() == 5000, "$" .. vh.cash()) end
    D.now().way.till = 0 T.ok("outside", over() and near(s.at, T.need("GATE"), 1), where())
    if id == "fence" then T.wait(1200) T.ok("and three stars", s.stars == 3, s.stars) else T.wait(100) end
    local _, o = T.sent("offence") local _, r = T.sent("record_set")
    T.ok("a warrant and an offence", r.warrant == true and o.grade == 3 and A.my.search ~= nil, o and o.what)
    if id == "door" then T.ok("$2,500 for the door", vh.cash() == 2500, "$" .. vh.cash()) end
    allBack(id)
  end
end)

rule("a way out that fails, and one that is off", function()
  local c, D = day(20, {escape = true, people = true})
  jump(D, D.PARTS[4].from + 1000) T.till(4000, function() return #D.now().people == 3 end) D.now().alarm, s.sees = 0, false
  D.off(c, 60000) local left = c.left
  D.flee(c, "fence") T.answer("go") T.wait(300) s.sees = true
  for _, q in ipairs(D.now().people) do q.busy = vh.ticks() + 60000 q.ped.at = {x = s.at.x + 5, y = s.at.y, z = s.at.z} end T.wait(400)
  T.ok("the guard sees it: an alarm, the time you earned is gone, no stars", D.now().alarm == 3 and c.left > left + 55000 and s.stars == 0 and T.get("c") == c, D.now().alarm .. ", " .. s.stars)
  T.press("Stop it") over()
  c, D = day(20) jump(D, D.PARTS[4].from + 1000) T.ok("switched off: there is none", D.wayNow(c) == nil)
end)

panelCase("the length, the crowd and an old enemy", function()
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

-- ---------------------------------------------------------------------------------------------------- what a second costs
-- Counted, not estimated: every question to the game (vh.native), every look around (nearby_people, nearby_vehicles), every write to the
-- save (vh.store.set) and every event sent, while ten seconds run by themselves. A picture of this test is 50 ms long, 20 a second;
-- "a picture" is what the usual picture costs, and that share grows with the frame rate of the game.
local function meter()
  local v = T.need("_ENV").vh
  local c = {natives = 0, looks = 0, writes = 0, events = 0, per = {}, names = {}, at = 0}
  local function counted(k, fn) return function(a, ...) c[k] = c[k] + 1 if k == "natives" then c.per[c.at] = (c.per[c.at] or 0) + 1 c.names[a] = (c.names[a] or 0) + 1 end return fn(a, ...) end end
  T.fakeVh("native", counted("natives", v.native)) T.fakeVh("emit", counted("events", v.emit))
  T.fakeVh("nearby_people", counted("looks", v.nearby_people)) T.fakeVh("nearby_vehicles", counted("looks", v.nearby_vehicles))
  c.keys = {}                                    -- which ones were written
  local set = v.store.set v.store.set = counted("writes", function(key, ...) c.keys[#c.keys + 1] = tostring(key) return set(key, ...) end) T.later(function() v.store.set = set end)
  function c.run(seconds, each)                    -- so many seconds by themselves; each(picture) may change the world
    c.natives, c.looks, c.writes, c.events, c.per, c.names, c.keys = 0, 0, 0, 0, {}, {}, {}
    local from, i = vh.ticks(), 0                  -- by the clock: a picture of the game is not always 50 ms long
    repeat i = i + 1 c.at = i if each then each(i) end vh.wait(1) until i >= seconds * 20 and vh.ticks() - from >= seconds * 1000
    local took = (vh.ticks() - from) / 1000
    local per = {} for k = 1, i do per[k] = c.per[k] or 0 end
    table.sort(per)
    c.usual, c.most, c.s = per[#per // 2], per[#per], took
    c.long = took * 1000 / i > 60                  -- pictures so long that a timer is due in most of them: then the usual one says nothing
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
panelCase("what a second costs", function()              -- three seconds each: this test has little time left of its five minutes
  begin()
  -- The day of this case is pretended. Between two cases the real one counts, and once a day of the game after.lua writes that you were there: when its
  -- beat fell between them, that one write fell into the three seconds (question 244, 2026-12-30). So a beat of this day goes first.
  T.need("A").my.on = -1 T.need("A").tick(vh.ticks())
  local c = meter()
  c.run(3) c.told("no sentence, the watch for an arrest only")
  T.ok("no sentence: nothing is written to the save", c.writes == 0, c.writes .. " writes in three seconds" .. (#c.keys > 0 and ": " .. table.concat(c.keys, " ") or ""))
  T.ok("and the usual picture asks the game nothing", c.usual == 0 or c.long, c.usual .. " natives in the usual picture")
  T.ok("the watch asks the game about sixty times a second (64 before 2026-12-26)", c.natives - c.most <= 62 * c.s, string.format("%d in %.1f s, %d of them in one picture", c.natives, c.s, c.most))      -- one beat more or less fits into three seconds
  begin(true) c = meter()
  c.run(3) c.told("a sentence in the hall of the station")
  T.ok("the sentence runs", T.get("c") ~= nil and T.get("c").place == "station", T.get("c") and T.get("c").place)
  T.ok("the place you came from is written once, not every second", c.writes <= 1, c.writes .. " writes in three seconds")
  T.press("Stop it") over()
  local _, D = day(20, {people = true}) c = meter()
  jump(D, D.PARTS[4].from + 1000) T.till(4000, function() return #D.now().people == 3 end)
  c.run(3) c.told("a day in there: the yard with a guard and two inmates")
  T.ok("three people of the yard were there while it was counted", #D.now().people == 3, #D.now().people)
  T.ok("a day in there writes the save when something changes, not every second", c.writes <= 2, c.writes .. " writes in three seconds")
  T.press("Stop it") over()
end)

-- On 2026-12-25 the broom stayed in your hand after the work, with the game's own "drop it" at the edge. Which way out of a posture puts it away?
panelCase("hands empty after a posture, for real", function()
  if T.rehearsal then return T.skip("hands empty after a posture", "only in the game") end
  local n = vh.native
  local me = n("PLAYER::PLAYER_PED_ID")
  local using = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not me or using and using ~= 0 then return T.skip("hands empty after a posture", "you are not on foot") end
  local function held()                          -- what the game says you carry, and its name
    local e = n("PED::_GET_FIRST_ENTITY_PED_IS_CARRYING", me)
    if not e or e == 0 or not n("ENTITY::DOES_ENTITY_EXIST", e) then return nil, "nothing" end
    return e, vh.model_name(vh.model_key(e) or 0) or "something"
  end
  T.later(function() n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", me, true, false) end)
  -- Empty means empty. On 2026-12-27 a box from the work before was in the hands all along, and "the same as before" let it pass.
  for _ = 1, 3 do local e = held() if not e then break end T.value("in the hands before, taken away", select(2, held())) n("PED::DETACH_CARRIABLE_ENTITY", e, false, true) T.wait(1000) end
  T.value("in the hands before", select(2, held()))
  -- The five ways were measured on 2026-12-26 and none took the clipboard. This is the way the mod itself goes now, in and out again.
  local S = T.need("S")
  for _, name in ipairs({"sweep", "clipboard", "box_up"}) do
    if S.poses[name] and S.canPose(name) then
      local began = S.pose(me, name)
      local ran = T.till(9000, function() return S.runs(me, began) end)
      T.wait(3000)
      local _, during = held()
      T.shot("hands-" .. name .. "-in")
      S.still(me) T.wait(name == "box_up" and 6000 or 10000)      -- the game gives the tool to you seconds later
      local _, after = held()
      T.value(name, string.format("ran %s as %s, during %s, after %s", tostring(ran), tostring(began), during, after))
      T.game("no tool stays in your hands, after the " .. name, after == "nothing", after)
      T.shot("hands-" .. name .. "-after")
      n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", me, true, false) T.wait(500)
    end
  end
end)

panelCase("a tool the game gives you late is laid down, your own things are not", function()
  if not T.rehearsal then return end
  local S = T.need("S")
  local me, inHand, let, one = S.me(), nil, 0, S.me()
  local CLIPBOARD, WORK = "prop_am_ped_clipboard_prof_01a", "prop_am_box_cardboard_sahara_02a_carry"
  T.fake("ENTITY::DOES_ENTITY_EXIST", true)
  T.fake("PED::_GET_FIRST_ENTITY_PED_IS_CARRYING", function() return inHand and one or 0 end)
  T.fake("PED::DETACH_CARRIABLE_ENTITY", function() let, inHand = let + 1, nil end)
  local offered = {} T.fake("TASK::MAKE_OBJECT_NOT_CARRIABLE", function() offered[#offered + 1] = inHand or "ground" end)
  T.fakeVh("model_key", function() return 1 end) T.fakeVh("model_name", function() return inHand end)
  inHand = CLIPBOARD S.pose(me, "sweep") T.ok("left from an earlier posture: gone", let == 1 and inHand == nil, let)
  S.still(me) inHand = WORK T.wait(1100) T.ok("a box you picked up yourself stays, though it is the one of the work", let == 1 and inHand == WORK, let)
  inHand = CLIPBOARD T.wait(1100) T.ok("given to you two seconds after the end: laid down", let == 2 and inHand == nil, let)
  local ticks, ahead = T.need("_ENV").vh.ticks, 0      -- the watch looks for fifteen seconds: the clock jumps, the test does not wait
  T.fakeVh("ticks", function() return ticks() + ahead end)
  local function later() ahead = ahead + 16000 T.wait(1100) end
  inHand = nil later() S.pose(me, "box_up") S.still(me) inHand = WORK T.wait(1100) T.ok("the box of the work is laid down", let == 3 and inHand == nil, let)
  later() inHand = WORK S.pose(me, "sweep") T.ok("and later on one of your own stays again", let == 3 and inHand == WORK, let)
  T.ok("what lies there is not offered to you again, what you carry is left alone", #offered == 2 and offered[1] == "ground" and offered[2] == "ground", table.concat(offered, ", "))
  local hidden = 0 T.fake("ENTITY::SET_ENTITY_VISIBLE", function(_, on) if on == false then hidden = hidden + 1 end end)
  S.still(me) inHand = nil later() S.pose(me, "box_up") S.still(me, 60000) inHand = WORK T.wait(2100) T.ok("the box stays in your hands on the way to the next step", let == 3 and inHand == WORK, let)
  S.pose(me, "box_down") T.ok("and is still there when you put it down", let == 3 and inHand == WORK, let)
  S.still(me) T.wait(1100) T.ok("afterwards it is gone, out of sight and not on the floor", let == 4 and inHand == nil and hidden >= 1, let .. " " .. hidden)
  later() S.pose(me, "sweep") S.still(me, 60000) inHand = "prop_am_ped_broom_01a" T.wait(1100) T.ok("the broom goes with you to the next place", let == 4 and inHand ~= nil, let)
  S.letGo() T.wait(1100) T.ok("you give the work up: the broom is gone", let == 5 and inHand == nil, let)
end)

rule("the release fund, with a full wallet", function()
  local _, D, A = day(20) T.press("Stop it") over() local B = T.need("B", "=after") B.fresh() local id = next(A.my.fresh.firms) local bank = vh.bank()
  T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.mark() B.parcel() T.ok("the $40 of the parcel go into the account", vh.bank() == bank + 40 and T.told("$40"), vh.bank() - bank)
  bank = vh.bank() T.emit("job_over", {from = id, id = "1", title = "x", pay = 10, good = true, stars = 5, minutes = 5}) T.wait(100) T.ok("what the first job pays more, too", vh.bank() > bank, tostring(id) .. ": " .. vh.bank() - bank)
end)

-- What is no arrest, cuffs of City services, probation, a sentence of the court, what the people who help you afterwards say and do (aid.lua), and the offer of Police Supremacy in all its ways: tests/prison_test.lua.

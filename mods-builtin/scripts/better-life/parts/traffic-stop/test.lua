-- Test of Traffic stop (docs/mod-tests.md). Three kinds of cases: the talk alone (talk.lua, plain Lua), whole stops in a pretended street
-- where the patrol car, the officers and you are numbers with a place, and at the end one real stop that only the game can answer.
-- The pretended street: the road runs north along x = 0 and is five metres wide to each side. What the mod orders happens at once,
-- unless the case says otherwise (w.blocked, w.stuck). Each order still goes through the host, which checks its arguments.
-- As if nobody had come for a long time and no trouble was near: what the shared gap (stage.lua) keeps.
local function long_ago(chunk)
  for _, k in ipairs({"calledAt", "harmAt", "restAt", "sceneAt"}) do T.set(k, -1e9, chunk or "=stage") end
  T.set("turns", {}, chunk or "=stage")
end
local ME, CAR, COPCAR, DRIVER, OFFICER = 900100, 900101, 900102, 900103, 900104
local talk, unit, S = T.need("talk"), T.need("unit"), T.need("S")
local w
local function nolic(v) T.set("nolic", v) end                -- how often without a licence before

local MATH = math
local function throw(random)                                 -- the dice of all files of this mod, until the case is over
  local done = {}
  for _, from in ipairs({"=traffic-stop", "=talk", "=unit"}) do
    local env = T.need("_ENV", from)
    if not done[env] then
      done[env] = true
      local was = rawget(env, "math")
      env.math = setmetatable({random = random}, {__index = MATH})
      T.later(function() env.math = was end)
    end
  end
end
local function copy(p) return {x = p.x, y = p.y, z = p.z} end
local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
-- The street is flat: whatever faces an angle has one direction to its right and one ahead, each one metre long.
local function directions(angle)
  local east, north = math.cos(angle), math.sin(angle)
  return {x = east, y = north}, {x = -north, y = east}
end
local function stepFrom(origin, angle, metres)      -- metres = {right, ahead, up}: the spot in the world that far from the origin
  local side, front = directions(angle)
  return {x = origin.x + metres.right * side.x + metres.ahead * front.x, y = origin.y + metres.right * side.y + metres.ahead * front.y, z = origin.z + metres.up}
end
local function seenFrom(origin, angle, spot)        -- and back: how far to the right and ahead a spot lies
  local side, front = directions(angle)
  local east, north = spot.x - origin.x, spot.y - origin.y
  return {right = east * side.x + north * side.y, ahead = east * front.x + north * front.y}
end
local function where(e)
  local c = w.inside[e]
  if not c then return copy(w.at[e] or w.at[CAR]) end
  local driver = w.seat[e] == -1                      -- on the left, in a right-hand drive car on the right as everybody else here
  return stepFrom(w.at[c], w.h[c] or 0, {right = driver and not w.right and -0.4 or 0.4, ahead = 0.3, up = 0})
end
local function turn(e, to) local a = where(e) w.h[e] = math.atan(-(to.x - a.x), to.y - a.y) end
local WORLD = {
  ["PLAYER::PLAYER_PED_ID"] = function() return ME end,
  ["PLAYER::GET_PLAYER_INDEX"] = function() return 0 end,
  ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return w.stars end,
  ["PLAYER::GET_MAX_WANTED_LEVEL"] = function() return w.most end,
  ["PLAYER::SET_MAX_WANTED_LEVEL"] = function(v) w.most = v end,
  ["PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"] = function(_, v) w.stars = math.max(w.stars, v) end,
  ["PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY"] = function(_, e) return w.aims == e end,
  ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return w.gone[e] ~= true end,
  ["ENTITY::IS_ENTITY_DEAD"] = function(e) return w.dead == e end,
  ["ENTITY::GET_ENTITY_COORDS"] = where,
  ["ENTITY::GET_ENTITY_HEADING"] = function(e) return w.h[w.inside[e] or e] or 0.0 end,
  ["ENTITY::GET_ENTITY_SPEED"] = function(e) return w.speed[w.inside[e] or e] or 0.0 end,
  ["ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS"] = function(thing, offset)
    return stepFrom(where(thing), w.h[thing] or 0, {right = offset.x, ahead = offset.y, up = offset.z or 0})
  end,
  ["ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS"] = function(thing, spot)
    local seen = seenFrom(where(thing), w.h[thing] or 0, spot)
    return {x = seen.right, y = seen.ahead, z = 0}
  end,
  ["ENTITY::SET_ENTITY_COORDS"] = function(e, p) w.at[e] = copy(p) w.put = e end,
  ["ENTITY::SET_ENTITY_HEADING"] = function(e, h) w.h[e] = h end,
  ["ENTITY::FREEZE_ENTITY_POSITION"] = function(e, on) w.fixed[e] = on end,
  ["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY"] = function(e) return w.hit == e end,
  ["ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION"] = function() return not w.bare end,
  ["VEHICLE::IS_VEHICLE_ON_ALL_WHEELS"] = function() return true end,
  ["ENTITY::IS_ENTITY_IN_WATER"] = function() return false end,
  ["ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND"] = function() return w.high or 0.5 end,
  ["PED::GET_VEHICLE_PED_IS_USING"] = function(e) return w.inside[e] end,
  ["PED::SET_PED_INTO_VEHICLE"] = function(e, c, seat) w.inside[e], w.seat[e] = c, seat end,
  ["PED::IS_PED_RAGDOLL"] = function(e) return w.down == e end,
  ["PED::IS_PED_SHOOTING"] = function() return w.shoots or false end,
  ["PED::_GET_PED_DRUNKNESS"] = function() return w.drunk end,
  ["PED::IS_PED_USING_SCENARIO_HASH"] = function() return true end,
  ["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function(c, seat) for e, k in pairs(w.inside) do if k == c and w.seat[e] == seat then return e end end end,
  ["VEHICLE::IS_THIS_MODEL_A_BOAT"] = function() return w.boat or false end,
  ["VEHICLE::IS_VEHICLE_STOLEN"] = function() return w.stolen or false end,
  ["VEHICLE::IS_VEHICLE_TYRE_BURST"] = function(_, i) return w.tyre == i end,
  ["VEHICLE::IS_VEHICLE_WINDOW_INTACT"] = function() return not w.glass end,
  ["VEHICLE::GET_VEHICLE_BODY_HEALTH"] = function() return w.body or w.glass and 0.9 or 1.0 end,
  ["VEHICLE::SET_VEHICLE_ENGINE_ON"] = function(e, on) w.engine[e] = on end,
  ["WEAPON::GET_BEST_PED_WEAPON"] = function() return w.gun or 0x5595784F end,
  ["WEAPON::SET_CURRENT_PED_WEAPON"] = function(_, hash) w.held = hash end,
  ["CAM::GET_GAMEPLAY_CAM_ROT"] = function() return {x = 0, y = 0, z = w.cam or 0} end,
  ["PATHFIND::IS_POINT_ON_ROAD"] = function(p) return math.abs(p.x) < 5 end,
  ["TASK::TASK_VEHICLE_ESCORT"] = function(_, c, to) if not w.stuck then local p, h = w.at[to], w.h[to] or 0 w.at[c] = {x = p.x + math.sin(h) * 20, y = p.y - math.cos(h) * 20, z = p.z} end end,
  ["TASK::TASK_VEHICLE_DRIVE_TO_COORD"] = function(_, c, to) if not w.stuck then w.at[c] = copy(to) end end,
  ["TASK::TASK_LEAVE_ANY_VEHICLE"] = function(e)
    if w.locked == e then return end
    local p = where(e)
    w.inside[e], w.at[e] = nil, {x = p.x + (w.seat[e] == -1 and -1.5 or 1.5), y = p.y, z = p.z}
  end,
  ["TASK::TASK_ENTER_VEHICLE"] = function(e, c, _, seat) w.inside[e], w.seat[e] = c, seat end,
  ["TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS"] = function(e, to) if e == OFFICER and w.blocked and w.blocked(to) then return end w.at[e] = copy(to) end,
  ["TASK::TASK_TURN_PED_TO_FACE_ENTITY"] = function(e, to) turn(e, where(to)) end,
}
local function native(name, ...)
  local a = table.pack(...)
  local mine = WORLD[name] ~= nil
  for i = 1, a.n do if math.type(a[i]) == "integer" and a[i] >= ME and a[i] <= OFFICER then mine = true end end
  if not mine then return vh.native(name, ...) end
  w.did[#w.did + 1] = {name = name:match("::(.*)"), args = a}
  if not w.mute[name] then w.mute[name] = true T.fake(name, nil) end
  local b = table.move(a, 1, a.n, 1, {})                     -- the host still checks the number and the kind of the arguments
  for i = 1, a.n do if math.type(b[i]) == "integer" and b[i] >= ME and b[i] <= OFFICER then b[i] = nil end end
  vh.native(name, table.unpack(b, 1, a.n))
  local f = WORLD[name]
  if f then return f(table.unpack(a, 1, a.n)) end
end
local function did(name, who) local c, last = 0, nil for _, d in ipairs(w.did) do if d.name == name and (not who or d.args[1] == who) then c, last = c + 1, d.args end end return c, last end

local REAL, REAL_STAGE, REAL_ASIDE, REAL_SOBER = T.need("n"), T.need("n", "=stage"), T.need("n", "=aside"), T.need("n", "=sober")
local again = false
local function street(more)                                  -- you drive north on the right side, 12 m/s
  w = {at = {[CAR] = {x = 2.5, y = 0, z = 5}}, h = {}, speed = {[CAR] = 12.0}, inside = {[ME] = CAR}, seat = {[ME] = -1}, fixed = {}, engine = {[CAR] = true}, gone = {}, did = {}, mute = {}, marks = 0,
       released = {}, stars = 0, most = 5, drunk = 0.0, dice = 100, mille = 1000, minute = 100 * 1440 + 600, spawned = 0, says = {}, parts = {}, mission = false}
  for k, v in pairs(more or {}) do w[k] = v end
  T.need("stop") if T.get("stop") then T.need("finish")(T.get("stop"), "the test begins anew") end
  T.set("n", native) T.set("n", native, "=stage") T.set("n", native, "=aside") T.set("n", native, "=sober")
  T.toggle("Walk a line for the officer", false)               -- has a case of its own
  if again then                                              -- after the first stop: no waiting for people to appear, and a look in every picture
    T.fakeVh("wait", function(ms) return vh.wait(w.view and ms or math.min(ms, 16)) end)
    T.fakeVh("every", function(ms, fn) return vh.every(ms == 250 and 50 or ms, fn) end)
    local unit, back = T.need("unit"), T.need("unit").back      -- they sit in their car again: the second they wait there is shorter
    unit.back = function(u, now) if u.backAt and not u.early then u.early = true u.backAt = u.backAt - 400 end return back(u, now) end
    T.later(function() unit.back = back end)
  end
  again = true
  T.later(function() T.set("n", REAL) T.set("n", REAL_STAGE, "=stage") T.set("n", REAL_ASIDE, "=aside") T.set("n", REAL_SOBER, "=sober") end)
  T.fakeVh("road_near", function(p) if w.noRoad then return nil end if w.roads then return w.roads(p) end return {x = 0, y = p.y, z = p.z}, 0 end)
  T.fakeVh("world_to_screen", function() if w.view then return 0.5, 0.5 end return nil end)
  T.fakeVh("find_model", function() return 7, "ped" end)
  T.fakeVh("model_key", function(e) return e == CAR and (w.look or 4711) or 7 end)
  T.fakeVh("spawn_vehicle", function(_, p, h) if w.noCar then return nil end w.at[COPCAR], w.h[COPCAR], w.born = copy(p), h, {x = p.x, y = p.y, h = h} return COPCAR end)
  T.fakeVh("spawn_ped", function(_, p)
    if w.noPeople then return nil end
    w.spawned = w.spawned + 1
    if w.spawned > (w.officers or 2) then return nil end
    local e = w.spawned == 1 and DRIVER or OFFICER
    w.at[e] = copy(p)
    return e
  end)
  T.fakeVh("release", function(e) w.released[e] = true return true end)
  T.fakeVh("delete", function(e) w.released[e] = true return true end)
  T.fakeVh("weapon", function() return w.held or 0x5595784F end)
  T.fakeVh("mission", function() return w.mission end)
  T.fakeVh("marker_add_for", function() w.marks = w.marks + 1 return w.marks end)
  T.fakeVh("marker_colour", function() return true end)
  T.fakeVh("marker_remove", function() w.unmarked = (w.unmarked or 0) + 1 return true end)
  T.fakeVh("say", function(e, line) w.said = line return true end)
  T.fakeVh("dim", function(a, _, text) w.dark, w.dimmed = a, w.dimmed or text end)
  T.fakeVh("talk", function(o) local p = {} for k, v in pairs(o) do p[k] = v end p.ped = nil w.level = o.level return vh.talk(p) end)
  if not w.window then T.fakeVh("screen_open", function() return false end) end      -- the panel; the window has a case of its own
  T.fakeVh("better", {running = function(id) return w.parts[id] == true end})
  T.keep(S)
  S.minute = function() return w.minute end
  S.day = function() return w.minute // 1440 end
  S.hour = function() return w.minute % 1440 // 60 end
  S.room = function() return w.room or 3 end
  S.area = function() return "Vice Beach" end
  throw(function(a, b) if b then return a end return a == 100 and w.dice or a == 1000 and w.mille or 1 end)      -- no luck: every throw of a hundred shows w.dice, every other one its first
  T.later(function()
    if T.get("stop") then T.need("finish")(T.get("stop"), "the case is over") end
    T.need("forget")()
    if T.get("order") then T.need("dropOrder")() end
  end)
  T.need("turn")()                                           -- a case before played the other one: the way back came two seconds later, in the middle of the next case
  T.set("day", nil) T.set("left", nil) T.need("closeOnward")() T.set("lastEnd", -1e9) T.set("born", -1e9) T.set("scene", nil) T.set("offer", nil)
  local heard = T.need("heard") for k in pairs(heard) do heard[k] = nil end
  nolic(0)
  local file = T.need("file") for i = #file.list, 1, -1 do file.list[i] = nil end
  T.set("officers", {}) T.set("bought", {})
  local with = T.need("with") for k in pairs(with) do with[k] = nil end
  local acts = T.need("ACTS") for _, a in pairs(acts) do T.keep(a) a[1] = 40 end      -- nobody has to wait for the officer to read
  T.purse(5000, 0)
  T.mark()
end
local function state() local s = T.get("stop") return s and s.state or "none" end
local function to(what, ms) return T.till(ms or 4000, function() return state() == what end) end
local function halt() w.speed[CAR] = 0.0 end
local function atWindow(row, manner)                         -- straight to the first sentence; the way there has a case of its own
  T.choose("The officer", (manner or 1) + 1)
  if type(row) == "table" then T.need("begin")(row) else T.press(row or "Test: a general check") end
  if not T.till(3000, function() local s = T.get("stop") return s and s.u.state == "driving" end) then return false end
  local s = T.get("stop")
  halt()
  w.at[COPCAR] = {x = 2.5, y = w.at[CAR].y - 9, z = 5}
  for _, e in ipairs({DRIVER, OFFICER}) do w.inside[e] = nil w.at[e] = {x = 1.0, y = w.at[CAR].y - 8, z = 5} end
  T.need("stands")(s)
  s.state, s.since = "walk", vh.ticks()
  return T.till(3000, w.window and T.screen or T.panel) ~= nil
end
local function answer(...)                                   -- one after the other; a list: the first of them that is offered
  for _, want in ipairs({...}) do
    local p = T.till(3000, T.panel)
    if not p then T.fail("a sentence with an answer " .. (type(want) == "table" and want[1] or want), "no panel, " .. state()) return false end
    local pick
    for _, o in ipairs(p.options or {}) do for _, id in ipairs(type(want) == "table" and want or {want}) do if o.id == id then pick = pick or id end end end
    if not pick then
      local has = {} for i, o in ipairs(p.options or {}) do has[i] = o.id end
      T.fail("the answer " .. (type(want) == "table" and want[1] or want) .. " is offered", table.concat(has, ", ")) return false
    end
    T.answer(pick) T.wait(40)
  end
  return true
end
local ANY = {"polite", "admit", "friend", "go", "yes", "thanks", "come", "bye"}
local function chat()                                        -- friendly to the end
  for _ = 1, 8 do
    T.till(1500, function() return T.panel() or state() ~= "talk" end)      -- over: there is nothing to wait for
    if state() ~= "talk" or not T.panel() then return end
    answer(ANY)
    if state() ~= "talk" then return end
  end
end
-- Most of the pretended stops run only outside the game: there they would tell nothing new and take three minutes.
local function street_case(name, fn) if T.rehearsal then T.case(name, fn) end end
local function last(event) return select(2, T.sent(event)) or {} end
local function licence(state_) T.emit("licence", {kinds = {car = state_, gun = "none"}, points = 0}) T.wait(60) end
local function newest() return T.need("file").list[1] or {} end
local function paid() return 5000 - T.purse() end

-- ---------------------------------------------------------------------------------------------------- the talk alone
local function facts(more)
  local f = {officer = {name = "Pike", manner = "calm", warned = {}}, papers = {licence = "valid", registered = true, insured = true}, nolic = 0, drunk = 0, hour = 12, cash = 5000, bribes = true, breath = false,
    arrests = true, fines = 100, damage = {}}
  for k, v in pairs(more or {}) do f[k] = v end
  return f
end
local function luck(value)                                   -- 1: every chance comes true, 100: none
  throw(function() return value end)
end
local function play(f, pick)                                 -- pick(step, options): an id or nil. Answers the case and its steps
  local c, steps = talk.open(f), {}
  while #steps < 12 do
    local s = talk.step(c)
    if not s then break end
    steps[#steps + 1] = s
    talk.answer(c, pick(s, s.options))
  end
  return c, steps
end
local function nice(_, options) for _, id in ipairs(ANY) do for _, o in ipairs(options) do if o.id == id then return id end end end end
-- The kindest answer, in the window or in the small panel, whichever is open. On 2026-12-27, 14:16, the real stop looked for the panel only: three
-- windows ran out unanswered, 40 s each, and the time was up five seconds after the officers had turned to go.
local function answerKindly()
  local p = T.panel()
  if p then local id = nice(nil, p.options) if id then T.answer(id) end return id end
  local s = T.get("stop")
  local id = T.screen() and s and s.step and nice(nil, s.step.options)
  if not id then return end
  local text
  for _, o in ipairs(s.step.options) do if o.id == id then text = o.short or o.text end end
  for _, i in ipairs((T.screen(T.screen(), ""))) do if i.text == text and i.on then i.on() return id end end
end
local SPEED = {key = "speed", what = "speeding", fine = 150, grade = 1}

T.case("what comes of it", function()
  luck(100)
  local function v(f, pick) local c, steps = play(facts(f), pick or nice) return c.verdict, c, #steps end
  local x, c, count = v()
  T.ok("nothing wrong: a word, two steps", x.kind == "word" and x.fine == 0 and count == 2, x.kind .. " " .. count)
  x = v{cause = SPEED} T.ok("speeding: a ticket, $150 and 3 points", x.kind == "ticket" and x.fine == 150 and x.points == 3 and not x.stay, x.kind .. " " .. x.fine)
  luck(1)
  x = v{cause = SPEED} T.ok("with luck a warning, for free", x.kind == "warning" and x.fine == 0 and x.warned == "speed", x.kind)
  x = v{cause = SPEED, officer = {name = "Pike", manner = "calm", warned = {speed = true}}} T.ok("warned today already: it costs", x.kind == "ticket", x.kind)
  x = v{cause = SPEED, fled = true} T.ok("drove off today: no warning", x.kind == "ticket", x.kind)
  x = v{cause = {key = "fast", what = "speeding by far", fine = 400, grade = 2}} T.ok("something bigger is never a warning", x.kind == "ticket" and x.grade == 2, x.kind)
  luck(100)
  x = v{papers = {licence = "none", registered = true, insured = true}}
  T.ok("no licence, the first time: a fine and an order", x.kind == "ticket" and x.fine == 300 and x.order and x.order[1] == "licence" and not x.stay, x.kind)
  x = v{papers = {licence = "none"}, nolic = 1} T.ok("the second time the car stays", x.kind == "ticket" and x.stay == true and not x.order, tostring(x.stay))
  x = v{papers = {licence = "suspended"}, nolic = 2} T.ok("the third time an arrest", x.kind == "arrest" and x.why == "licence", x.kind)
  x = v{papers = {licence = "none"}, nolic = 2, arrests = false} T.ok("arrests switched off: the car stays", x.kind == "ticket" and x.stay == true, x.kind)
  x = v{papers = {licence = "expired"}, nolic = 5} T.ok("run out: half of it and an order, never more", x.kind == "ticket" and x.fine == 150 and x.order ~= nil and not x.stay, x.kind .. " " .. x.fine)
  x = v{papers = {licence = "valid", insured = false}} T.ok("only a paper of the car: bring it", x.kind == "warning" and x.order[1] == "insured" and x.fine == 0, x.kind)
  x = v{papers = {licence = "valid", insured = false}, officer = {name = "Pike", manner = "strict", warned = {}}} T.ok("the strict one wants $150", x.kind == "ticket" and x.fine == 150, x.kind .. " " .. x.fine)
  x = v{papers = {licence = "valid", insured = false}, officer = {name = "Pike", manner = "calm", warned = {papers = true}}} T.ok("the second time today it costs, too", x.kind == "ticket", x.kind)
  x = v{papers = {licence = "valid", card = false}} T.ok("only the card is missing: bring it", x.kind == "warning" and x.order[1] == "card" and x.fine == 0, x.kind)
  luck(1) x = v{papers = {licence = "valid", forged = true}} T.ok("a forged one that is seen: $500", x.kind == "ticket" and x.fine == 500 and x.grade == 2, x.kind)
  luck(100) x = v{papers = {licence = "valid", forged = true}} T.ok("mostly nobody sees it", x.kind == "word", x.kind)
  x = v{warrant = true, cause = SPEED} T.ok("a warrant: an arrest", x.kind == "arrest" and x.why == "warrant", x.kind)
  x = v{stolen = "reported"} T.ok("a stolen car stays here", x.kind == "ticket" and x.stay and x.fine == 750, x.kind)
  x = v{stolen = "reported", officer = {name = "Pike", manner = "strict", warned = {}}} T.ok("the strict one arrests for it", x.kind == "arrest" and x.why == "stolen", x.kind)
  x, c, count = v{stolen = "doubt"} T.ok("not in your name: a question, no fine", x.kind == "word" and count == 3, x.kind .. " " .. count)
  x = v{damage = {tyre = true}} T.ok("a flat tyre: towed off the road", x.kind == "ticket" and x.tow and x.stay, x.kind)
  x = v{damage = {glass = true}} T.ok("a broken window: $100", x.kind == "ticket" and x.fine == 100 and not x.stay, x.fine)
  x, c, count = v{alike = "red, tall car"} T.ok("your car fits a description: cleared up, for nothing", x.kind == "word" and c.cleared and #x.keys == 0 and count == 2, x.kind)
  local _, steps = play(facts{alike = "red, tall car"}, function(s) return s.no == 1 and "why" or "thanks" end)
  T.ok("he says which car, and that it was another one", steps[1].text:find("red, tall car", 1, true) ~= nil and steps[2].text:find("It was not your car", 1, true) ~= nil, steps[1].text)
  x, c = v{alike = "red, tall car", stolen = "reported"} T.ok("the car really is stolen: the old rules", x.kind == "ticket" and x.stay and x.fine == 750 and not c.cleared and c.found[1]:find("the car we look for", 1, true) ~= nil, x.kind)
  x = v{alike = "red, tall car", warrant = true} T.ok("and a warrant is one", x.kind == "arrest" and x.why == "warrant", x.kind)
  x = v{belt = false} T.ok("no seatbelt: $100", x.kind == "ticket" and x.fine == 100, x.fine)
end)

T.case("who has met you before", function()
  luck(100)
  local function past(last, more) local p = {days = 3, last = last} for k, v in pairs(more or {}) do p[k] = v end return {name = "Pike", manner = "calm", warned = {}, past = p} end
  local function first(f) local c = talk.open(facts(f)) return talk.step(c).text, c.patience end
  local text, patience = first{officer = past("warning")} T.ok("a warning is remembered", text:find("let you off with a warning", 1, true) ~= nil and patience == 80, text)
  text, patience = first{officer = past("fled")} T.ok("and that you drove off", text:find("drove off last time", 1, true) ~= nil and patience == 65, text)
  text, patience = first{officer = past("ticket", {lied = true})} T.ok("and a lie", text:find("told me a story", 1, true) ~= nil and patience == 70, text)
  text, patience = first{officer = past("ticket", {honest = true})} T.ok("and that you were honest", patience == 85, patience)
  local function v(f, pick) local c = play(facts(f), pick or nice) return c.verdict, c end
  local x = v{officer = past("word"), damage = {glass = true}} T.ok("a broken window: a favour for somebody they know", x.kind == "warning" and x.favour and x.fine == 0 and x.order[1] == "wreck" and x.warned == "wreck", x.kind)
  x = v{officer = past("word", {lied = true}), damage = {glass = true}} T.ok("not for somebody who lied", x.kind == "ticket", x.kind)
  local o = past("word") o.warned = {wreck = true} x = v{officer = o, damage = {glass = true}} T.ok("and only once", x.kind == "ticket", x.kind)
  x = v{officer = past("word"), damage = {tyre = true}} T.ok("a flat tyre is no favour", x.kind == "ticket" and x.stay, x.kind)
end)

T.case("what you say counts", function()
  luck(100)
  local PACE = {key = "speed", what = "speeding", fine = 150, grade = 1, pace = "58 kph where 48 is the limit"}
  local function say(f, ...) local want, i = {...}, 0 local c, steps = play(facts(f), function(s, o) i = i + 1 return want[i] or nice(s, o) end) return c, steps end
  local c, steps = say({cause = PACE}, "polite", "admit") T.ok("admitted", c.said.admit and not c.said.deny and c.honest, "")
  T.ok("the officer names the numbers", steps[2].text:find("I measured 58 kph where 48 is the limit", 1, true) ~= nil, steps[2].text)
  c, steps = say({cause = PACE}, "polite", "deny") T.ok("denied, and the device knows better: a lie", c.said.lied and not c.honest and steps[3].text:find("The device says something else", 1, true) ~= nil, steps[3].text)
  c = say({cause = SPEED}, "polite", "deny") T.ok("denied, and nothing was measured: only a denial", c.said.deny and not c.said.lied, "")
  c = say({cause = SPEED}, "deny", "admit") T.ok("who admits it in the end has admitted it", c.said.admit and not c.said.deny, "")
  luck(1) c = say({breath = true, drunk = 0.3}, "polite", "no_drop") T.ok("not a drop, says you: a lie", c.said.lied == true, "") luck(100)
  local function v(f) return play(facts(f), nice).verdict end
  local x = v{papers = {licence = "valid", registered = false}, contract = true, officer = {name = "Pike", manner = "strict", warned = {}}}
  T.ok("a car bought days ago: the contract does, for the strict one, too", x.kind == "warning" and x.fresh and x.order[1] == "registered" and x.fine == 0, x.kind)
  x = v{papers = {licence = "suspended"}} T.ok("suspended: $450, the car stays, and nothing to show tomorrow", x.fine == 450 and x.stay and not x.order and x.text == "driving with a suspended licence", x.fine)
  T.ok("the tone of the town", talk.open(facts{tone = 10}).patience == 90 and talk.open(facts{tone = -10}).patience == 70)
  T.ok("with people in the car a big thing weighs more", talk.open(facts{company = true, cause = {key = "fast", what = "speeding by far", fine = 400, grade = 2}}).patience == 75 and talk.open(facts{company = true, cause = SPEED}).patience == 80)
  luck(1) T.mark() c = say({gunLaw = "wrong"}, "polite", "yes") T.wait(30) T.ok("Gun permits runs: it hears of the search and books the gun itself", T.sent("gun_found") == 1 and not c.has.gun and c.verdict.fine == 0, "$" .. tostring(c.verdict.fine))
  luck(100) T.mark() c = say({gunLaw = "wrong", inHand = true, held = 453}, "polite") T.wait(30) local at, seen = T.sent("gun_found") T.ok("a gun in the hand: Gun permits hears of it at once, without a search, and from whom", at == 1 and seen.key == 453 and not seen.searched and seen.who == "Officer Pike", tostring(seen and seen.who))
  luck(1) c = say({gun = true, gunBan = true}, "polite", "yes") T.ok("a gun despite a ban: $750", c.has.gunban and c.verdict.fine == 750 and c.verdict.grade == 2, c.verdict.fine)
  c = say({gun = true, gunBan = true, officer = {name = "Pike", manner = "strict", warned = {}}}, "polite", "yes") T.ok("the strict one arrests you for it", c.verdict.kind == "arrest" and c.verdict.why == "gunban", c.verdict.kind)
end)
T.case("what your register does to a stop", function()
  local function run(more, pick) local c = talk.open(facts(more)) local texts = {} while #texts < 12 do local s = talk.step(c) if not s then break end texts[#texts + 1] = s.text T.need("talk").answer(c, (pick or nice)(s, s.options)) end return c, table.concat(texts, " | ") end
  luck(100) local c, text = run() T.ok("a clean one: nobody looks into the car", not c.searched, text)
  c, text = run({look = true}, function(s) return s.no == 1 and "polite" or "no" end) T.ok("a crime in it: they look, and a no does not help", c.searched and text:find("from the register", 1, true) ~= nil, text)
  c, text = run({armed = 2}) T.ok("your people carry guns: he asks you, too", c.searched and text:find("carry guns", 1, true) ~= nil, text)
  c = run({armed = 2}, function(s) return s.no == 1 and "polite" or "no" end) T.ok("and there a no is your right", not c.searched)
  c, text = run({two = true}) T.ok("two of them", text:find("My colleague stays beside your car", 1, true) ~= nil, text)
  local function warned(by) throw(function() return 20 end) return (run{cause = SPEED, warnBy = by, officer = {name = "Pike", manner = "calm", warned = {}}}).verdict.kind end
  T.ok("a warning for the clean, a ticket for the known", warned(nil) == "warning" and warned(0) == "ticket", warned(nil) .. ", " .. warned(0))
end)

T.case("breath, search and money", function()
  luck(1)
  local function with(f, picks)
    local i = 0
    return play(facts(f), function(s, options) i = i + 1 local want = picks[i] if want then for _, o in ipairs(options) do if o.id == want then return want end end end return nice(s, options) end)
  end
  local c, steps = with({breath = true}, {})
  T.ok("sober: tested, searched, a good journey", c.verdict.kind == "word" and #steps == 4, c.verdict.kind .. " " .. #steps)
  c = with({breath = true, drunk = 0.3}, {"polite", "beer"}) T.ok("too much: $600, 6 points, the car stays", c.verdict.fine == 600 and c.verdict.points == 6 and c.verdict.stay, c.verdict.fine)
  c = with({breath = true}, {"polite", "refuse"}) T.ok("refused: that counts as well", c.verdict.fine == 400 and c.verdict.stay, c.verdict.fine)
  c = with({breath = false, drunk = 0.9}, {}) T.ok("breath tests switched off: nobody asks", c.verdict.kind == "word", c.verdict.kind)
  c = with({gun = true}, {"polite", "yes"}) T.ok("the search finds a gun without a permit", c.has.gun and c.verdict.fine == 250, c.verdict.fine)
  c = with({gun = true}, {"polite", "no"}) T.ok("you may say no, and nothing is found", not c.has.gun and c.verdict.kind == "word", c.verdict.kind)
  c = with({gun = true, inHand = true}, {"polite", "no"}) T.ok("with a gun in the hand there is a reason", c.has.gun == true, tostring(c.has.gun))
  local ticket = {cause = {key = "speed", what = "speeding", fine = 400, grade = 1}, fled = true}
  c, steps = with(ticket, {"polite", "admit", "no", "bribe"}) T.ok("a bribe that is taken: half the fine, no ticket", c.verdict.kind == "bribed" and c.verdict.sum == 200, c.verdict.kind)
  T.ok("six steps at most, and that was one of them", #steps <= 6, #steps)
  luck(100)
  c = with(ticket, {"polite", "admit", "bribe"}) T.ok("not taken: $500 on top", c.verdict.kind ~= "bribed" and c.verdict.fine >= 900 and c.has.bribe, c.verdict.fine)
  ticket.officer = {name = "Pike", manner = "strict", warned = {}}
  c = with(ticket, {"rude", "deny", "bribe"}) T.ok("the strict one arrests you for it", c.verdict.kind == "arrest" and c.verdict.why == "bribe", c.verdict.kind)
  ticket.cash = 10
  local poor = talk.open(facts(ticket)) talk.step(poor) talk.answer(poor, "polite") talk.step(poor) talk.answer(poor, "admit")
  local s = talk.step(poor) local grey for _, o in ipairs(s.options) do if o.id == "bribe" then grey = o.why end end
  T.ok("without the money it is grey", grey ~= nil, tostring(grey))
  ticket.bribes = false c = with(ticket, {}) T.ok("switched off: not among the answers", c.sum == nil, tostring(c.sum))
end)

T.case("patience", function()
  luck(100)
  local function start(f) return talk.open(facts(f)).patience end
  T.ok("the calm one has more of it than the strict one", start() == 80 and start{officer = {name = "Pike", manner = "strict", warned = {}}} == 55, start())
  T.ok("late, in the way and a gun in the hand cost some", start{late = true} == 65 and start{aside = false} == 75 and start{inHand = true} == 60, start{late = true})
  T.ok("driving on to a better place gives some", start{moved = true} == start{} + 8 or start{moved = true} > start{}, start{moved = true})
  local function after(id, manner)
    local c = talk.open(facts{officer = {name = "Pike", manner = manner or "calm", warned = {}}})
    local was = c.patience talk.step(c) talk.answer(c, id) return c.patience - was
  end
  T.ok("hands on the wheel is best", after("hands") == 12 and after("polite") == 5 and after("silent") == -3 and after("deny") == -8 and after(nil) == -12, after("hands"))
  T.ok("the calm one laughs, the strict one does not", after("joke") == 7 and after("joke", "strict") == -9, after("joke") .. " " .. after("joke", "strict"))
  local c = talk.open(facts()) c.patience = 0 T.ok("one mark", talk.level(c) == 1) c.patience = 100 T.ok("five marks", talk.level(c) == 5)
  c = play(facts{cause = SPEED, officer = {name = "Pike", manner = "strict", warned = {}}, papers = {licence = "none"}, late = true, rude = true}, function(_, o) for _, a in ipairs(o) do if a.id == "rude" or a.id == "deny" then return a.id end end end)
  T.ok("at the end of it the fine is a quarter dearer", c.verdict.tone and c.verdict.fine == 562, c.verdict.fine)
end)

T.case("every way through the talk", function()
  local seed = 1
  local function roll(k) seed = (seed * 48271) % 2147483647 return seed % k + 1 end
  throw(function(a, b) if b then return a + roll(b - a + 1) - 1 end return roll(a) end)
  local function flip() return roll(2) == 1 end
  local LIC, KIND = {"valid", "none", "suspended", "expired"}, {word = 0, warning = 0, ticket = 0, arrest = 0, bribed = 0}
  local bad, most, longest = {}, 0, 0
  local function wrong(why) bad[why] = (bad[why] or 0) + 1 end
  local rounds = T.rehearsal and 4000 or 400
  for i = 1, rounds do
    local arrests, f = flip(), nil
    f = facts{officer = {name = "Eastman", manner = talk.ORDER[roll(4)], again = flip(), warned = {speed = flip(), papers = flip()}}, cause = flip() and {key = "speed", what = "driving against the traffic", fine = 150, grade = roll(2)} or nil,
      papers = {licence = LIC[roll(4)], registered = flip(), insured = flip(), forged = roll(5) == 1}, nolic = roll(4) - 1, drunk = roll(10) / 10, belt = roll(4) > 1, stolen = ({"reported", "doubt"})[roll(5)], warrant = roll(12) == 1,
      probation = roll(6) == 1, gun = flip(), inHand = roll(6) == 1, damage = {tyre = roll(8) == 1, glass = roll(6) == 1, body = roll(6) == 1}, fled = roll(5) == 1, rude = roll(5) == 1, bribed = roll(6) == 1, late = flip(), aside = roll(3) > 1,
      alike = roll(5) == 1 and "purple, low sports car" or nil, company = roll(4) == 1, contract = roll(4) == 1, gunBan = roll(9) == 1, tone = (roll(3) - 2) * 10, onFoot = roll(8) == 1, bike = roll(8) == 1, hour = roll(24) - 1, cash = roll(3000), bribes = flip(), breath = flip(), arrests = arrests}
    if flip() then f.officer.past = {days = roll(9), last = ({"word", "warning", "ticket", "fled", "bribed", "arrest"})[roll(6)], lied = flip(), honest = flip()} end
    if f.cause and flip() then f.cause.pace = "158 kph where 105 is the limit" end
    local c, steps = play(f, function(_, options)
      if #options < 1 or #options > 9 then wrong("answers") end
      for _, o in ipairs(options) do if not o.id or #vh.translate(o.text) > 70 then wrong("an answer too long: " .. o.text) end end
      local at = roll(#options + 1)
      return options[at] and not options[at].why and options[at].id or nil
    end)
    most = math.max(most, #steps)
    for _, s in ipairs(steps) do longest = math.max(longest, #s.text) if #s.text > 260 then wrong("too long: " .. s.text:sub(1, 60)) end if #s.text < 3 then wrong("empty") end end
    local v = c.verdict
    if not v or not KIND[v.kind] then wrong("no verdict") else
      KIND[v.kind] = KIND[v.kind] + 1
      if v.kind == "arrest" and not arrests then wrong("an arrest though switched off") end
      if v.kind == "warning" and v.grade > 1 then wrong("a warning for something big") end
      if v.fine < 0 or v.fine > 9000 then wrong("fine " .. v.fine) end
      if v.stay and v.order and not f.damage.tyre then wrong("stays and an order") end
    end
    if c.patience < 0 or c.patience > 100 then wrong("patience " .. c.patience) end
    if i % 100 == 0 then T.wait(0) end
  end
  local list = {} for k, v in pairs(bad) do list[#list + 1] = v .. " x " .. k end
  T.ok(rounds .. " talks, all of them end as they should", #list == 0, table.concat(list, "; "):sub(1, 300))
  T.ok("never more than six steps", most == 6, most)
  T.value("the longest sentence, bytes of 260", longest)
  T.ok("each verdict comes up", KIND.word > 0 and KIND.warning > 0 and KIND.ticket > 0 and KIND.arrest > 0 and (KIND.bribed > 0 or not T.rehearsal), string.format("word %d, warning %d, ticket %d, arrest %d, bribed %d", KIND.word, KIND.warning, KIND.ticket, KIND.arrest, KIND.bribed))
end)

-- ---------------------------------------------------------------------------------------------------- the way there and back
T.case("a general check from the first light to the good journey", function()
  street()
  T.choose("The officer", 2)
  T.press("Test: a general check")
  T.ok("it begins with nothing on the screen", state() == "making" and T.notices() == "" or T.notices() == "nothing", T.notices())
  T.ok("the patrol car is behind you and asks you to pull over", to("signal") and T.told("Pull over to the right"), state() .. ", " .. T.notices())
  T.ok("placed on the road, 75 m behind", did("SET_VEHICLE_FORWARD_SPEED", COPCAR) == 1, did("SET_VEHICLE_FORWARD_SPEED", COPCAR))
  T.ok("it escorts you, from behind", select(2, did("TASK_VEHICLE_ESCORT", DRIVER))[4] == -1, did("TASK_VEHICLE_ESCORT", DRIVER))
  T.wait(600) local _, line = T.task("traffic-stop") T.ok("a line counts the seconds", line ~= nil and line.progress > 0.9 and line.progress <= 1, T.task("traffic-stop"))
  local people = last("stage_people") T.ok("the others hear of two people", people.from == "traffic-stop" and people.n == 2, tostring(people.n))
  T.ok("and that something runs", T.sent("event_running") > 0, T.sent("event_running"))
  halt()
  T.ok("you stand: it stops behind you and is fixed", to("out") and w.fixed[COPCAR] == true, state())
  T.near("nine metres behind you", w.at[CAR].y - w.at[COPCAR].y, 9, 0.5)
  T.ok("both get out, one comes to you", to("face") and not w.inside[DRIVER] and not w.inside[OFFICER], state())
  local panel = T.till(4000, T.panel)
  local s = T.get("stop")
  T.ok("he stands at your window", s.stood ~= nil and s.stood <= 0.9, tostring(s.stood))
  local seat = where(ME) T.ok("on your side", w.at[OFFICER].x < seat.x and math.abs(w.at[OFFICER].y - seat.y) < 0.5, w.at[OFFICER].x - seat.x)
  T.ok("and looks at you", s.looks < 5, tostring(s.looks))
  T.ok("the window goes down", did("ROLL_DOWN_WINDOW", CAR) == 1 and select(2, did("ROLL_DOWN_WINDOW", CAR))[2] == 0)
  T.ok("he greets, patience beside his name", panel ~= nil and #panel.options == 6 and w.level == 5 and w.said == "greet", panel and string.format("%d answers, level %s, %s", #panel.options, tostring(w.level), tostring(w.said)))
  answer("hands") T.wait(300)
  T.ok("engine off, as you said", w.engine[CAR] == false)
  T.ok("the other one stands at his car", far(w.at[DRIVER], w.at[COPCAR]) < 3, far(w.at[DRIVER], w.at[COPCAR]))
  answer("thanks")
  T.ok("over, and he goes back", to("leave") and last("stop_state").state == "over" and last("stop_state").result == nil, tostring(last("stop_state").result))
  T.ok("engine on again, the window up", w.engine[CAR] == true and did("ROLL_UP_WINDOW", CAR) == 1)
  T.ok("both drive away", to("none") and w.inside[DRIVER] == COPCAR and w.inside[OFFICER] == COPCAR and did("TASK_VEHICLE_DRIVE_WANDER", DRIVER) == 1 and w.fixed[COPCAR] == false, state())
  T.ok("all three are given back", w.released[COPCAR] and w.released[DRIVER] and w.released[OFFICER])
  T.ok("nothing on your record, nothing paid", T.sent("offence") == 0 and paid() == 0 and T.says("The last one") == "everything was in order", T.says("The last one"))
  T.wait(60) T.ok("nobody of ours is left", last("stage_people").n == 0 and T.task("traffic-stop") == nil, tostring(last("stage_people").n))
end)

-- Two halves 16 m apart: the points of the right one at x = 8 lead north (0), those of the left one at x = -8 south (180). You drive in the
-- fast lane, beside the other half: the nearest point of a road is over there. In the game a cab and a patrol car began on such a lane.
street_case("a road in two halves", function()
  local function halves(p) if p.x > 0 then return {x = 8, y = p.y, z = p.z}, 0 end return {x = -8, y = p.y, z = p.z}, 180 end
  local function same(a, b) return math.cos(a - b) > 0.99 end
  for _, way in ipairs({{"north", 1, 0}, {"south", -1, math.pi}}) do
    local name, sign, h = table.unpack(way)
    for _, x in ipairs({4, -0.5}) do             -- in your lane, and so far in the middle that the nearest point is the other half
      local where_ = name .. (x > 0 and "" or ", close to the other half")
      street({roads = halves}) w.at[CAR].x, w.h[CAR] = x * sign, h
      T.press("Test: a general check") to("coming")
      local s, b = T.get("stop"), w.born
      T.ok(where_ .. ": it begins on your half, behind you, its way is yours", s ~= nil and b ~= nil and b.x == 8 * sign and (w.at[CAR].y - b.y) * sign > 38 and same(b.h, h), b and string.format("x %.0f, %.0f m behind, heading %.1f", b.x, (w.at[CAR].y - b.y) * sign, b.h) or state())
      if s then                                  -- and it did not get through: the second try, then the third
        for try = 2, 3 do
          w.at[COPCAR] = {x = -8 * sign, y = w.at[CAR].y - 200 * sign, z = 5} s.state = "coming" s.u.told = nil s.u.best, s.u.bestAt = 1, -99999
          T.till(1500, function() return s.u.moved == try - 1 end)
          local put, turned = select(2, did("SET_ENTITY_COORDS", COPCAR)), select(2, did("SET_ENTITY_HEADING", COPCAR))
          T.ok(where_ .. ": try " .. try .. " as well", s.u.moved == try - 1 and put ~= nil and put[2].x == 8 * sign and (w.at[CAR].y - put[2].y) * sign > 38 and same(turned[2], h), put and string.format("x %.0f, %.0f m behind", put[2].x, (w.at[CAR].y - put[2].y) * sign) or "not put anywhere")
        end
      end
    end
  end
  -- Behind you there is only the other half: nobody is put there.
  street({roads = function(p) if p.y > -20 then return halves(p) end return {x = -8, y = p.y, z = p.z}, 180 end}) w.at[CAR].x = 4 w.speed[CAR] = 0.0
  T.press("Test: a general check") T.till(14000, function() return state() == "none" end)
  T.ok("only the other half behind you: no patrol car, and it ends well", w.born == nil and state() == "none" and T.sent("offence") == 0, state())
  -- A road the map knows in one direction only, and you drive the other way: behind you, turned round.
  street({roads = function(p) return {x = 0, y = p.y, z = p.z}, 0 end}) w.at[CAR].x, w.h[CAR] = -2.5, math.pi
  T.press("Test: a general check") to("coming") local b = w.born
  T.ok("one direction for both: behind you all the same", b ~= nil and b.y - w.at[CAR].y > 38 and same(b.h, math.pi), b and b.y - w.at[CAR].y)
  for _, way in ipairs({{"north", 1, 0}, {"south", -1, math.pi}}) do
    street({roads = halves}) w.at[CAR].x, w.h[CAR] = 4 * way[2], way[3] T.press("Test: a checkpoint ahead") to("ahead") b = w.born
    T.ok("a checkpoint stands on your half, " .. way[1], b ~= nil and b.x * way[2] > 8 and (b.y - w.at[CAR].y) * way[2] > 170 and same(b.h, way[3]), b and string.format("x %.1f", b.x) or state())
  end
  street({roads = function(p) return {x = -8, y = p.y, z = p.z}, p.y > 100 and 180 or 0 end}) T.press("Test: a checkpoint ahead") T.wait(300)
  T.ok("ahead only the other half: no checkpoint", w.born == nil and T.told("no road straight ahead"), T.notices())
end)

street_case("in the way: they send you to a better place", function()
  local function start(more)
    street(more) w.at[CAR].x = 0 T.need("begin")({test = true})
    T.till(3000, function() return state() == "signal" end) halt() T.get("stop").stillAt = vh.ticks() - 1600
    return T.till(4000, function() return state() == "move" or state() == "park" end) and state()
  end
  local s = start() == "move" and T.get("stop")
  T.ok("in the middle of the road: not here", s and T.told("you stand in the way") and s.better and s.better.x > 5, T.notices())
  if not s then return end
  w.speed[CAR] = 6.0 T.wait(120) w.at[CAR] = {x = s.better.x, y = s.better.y, z = 5} w.at[COPCAR] = {x = 2, y = s.better.y - 12, z = 5} halt() s.stillAt = vh.ticks() - 1600
  T.ok("there: they like it, and it goes on as always", T.till(4000, function() return state() == "park" or state() == "out" or state() == "walk" end) and T.told("that is better") and s.obeyed and s.aside == true and s.goal == nil, state())
  T.need("finish")(s, "the test")
  s = start() == "move" and T.get("stop") T.mark() s.left = 19 T.wait(280) T.ok("you stay: they ask once more", T.told("move your car, please"), T.notices())
  s.left = 0 T.wait(280) T.ok("and come to you there: it counts as late", state() ~= "move" and s.warned and s.aside == false and s.goal == nil and T.told("then here"), T.notices())
  T.need("finish")(s, "the test")
  s = start() == "move" and T.get("stop") T.mark() w.speed[CAR] = 14.0 w.at[CAR] = {x = 2.5, y = 400, z = 5} w.at[COPCAR] = {x = 2.5, y = 380, z = 5} T.wait(300)
  T.ok("past it and on: the last warning", state() == "signal" and s.warned and T.told("last warning"), state() .. "; " .. T.notices())
  T.need("finish")(s, "the test")
  s = start() == "move" and T.get("stop") w.mission = true T.wait(280) T.ok("a mission: over, and no marker stays", state() == "none" and s.goal == nil, state())
  T.ok("no place to be found: they come where you are", start{roads = function(p) if p.y > 5 then return nil end return {x = 0, y = p.y, z = p.z}, 0 end} ~= "move" and not T.told("not here"), state())
  T.need("finish")(T.get("stop"), "the test")
  T.toggle("They send you to a better place", false) T.ok("switched off: never", start() ~= "move", state()) T.toggle("They send you to a better place", true)
end)

street_case("your car fits a description", function()
  street() local D = T.need("talk").about T.keep(D) local asked = 0
  D.of = function(car) asked = asked + 1 return car == CAR and not w.plain and {colour = "red", kind = "tall car", text = "red, tall car"} or nil end
  local function round(dice, stolen) street() w.dice, w.stolen, w.mille = dice, stolen, 1 long_ago() T.set("lastEnd", -1e9) T.set("born", -1e9) T.need("perhaps")() T.wait(60) return T.get("stop") end
  local s = round(20) T.ok("one general check in four is for a description", s and s.alike == "red, tall car", s and tostring(s.alike) or "no stop")
  s = round(40) T.ok("the others are what they were", s and s.alike == nil) s = round(40, true) T.ok("more often when it really is stolen", s and s.alike ~= nil)
  w.stolen = false T.ok("then it is never only a doubt", T.need("facts")(s).stolen == nil) w.stolen = true w.dice = 100 T.ok("reported it is", T.need("facts")(s).stolen == "reported") w.stolen = false
  w.plain = true street() w.plain, w.dice, w.mille = true, 1, 1 long_ago() T.set("lastEnd", -1e9) T.need("perhaps")() T.wait(60) s = T.get("stop") T.ok("nothing can be said of the car: a general check", s and s.alike == nil)
  T.toggle("Your car fits a description", false) asked = 0 s = round(1) T.ok("switched off", s and s.alike == nil and asked == 0)
  T.toggle("Your car fits a description", true) street() T.press("Test: your car fits a description") s = T.get("stop") T.ok("the button", s and s.alike == "red, tall car")
end)

T.case("asked by the police that saw you", function()
  street()
  T.emit("economy", {papers = {licence = true, registered = true, insured = true}, owe = 0}) T.wait(60)
  T.emit("stop_ask", {id = "ps:1", from = "police-supremacy", what = "speeding", key = "speed", why = "we saw that: speeding", fine = 225, grade = 1, officer = "Officer Boone"})
  T.till(900, function() return T.sent("stop_state") > 0 end)
  T.ok("the answer comes within a second", last("stop_state").id == "ps:1" and last("stop_state").state == "coming", tostring(last("stop_state").state))
  T.ok("it says what for", to("signal") and T.told("speeding. Pull over and stop"), T.notices())
  T.ok("the officer has the name that was given", T.get("stop").officer.name == "Boone", T.get("stop").officer.name)
  halt() T.till(4000, T.panel)
  T.ok("he talks", last("stop_state").state == "talk", last("stop_state").state)
  chat()
  T.ok("a ticket", last("stop_state").state == "over" and last("stop_state").result == "ticket", tostring(last("stop_state").result))
  local b = last("bill") T.ok("as a bill, the sum of the one who asked", T.sent("bill") == 1 and b.amount == 225 and b.kind == "fine" and b.from == "Police" and paid() == 0, tostring(b.amount))
  local o = last("offence") T.ok("on your record", o.from == "traffic-stop" and o.what == "speeding" and o.grade == 1 and o.fine == 225 and o.who == "Officer Boone" and o.seen == "officer", tostring(o.what))
  T.ok("the fine is a bill, still open: whoever keeps the record knows it", o.due == 225 and o.paid == 0 and T.sent("record_set") == 0, tostring(o.due))
  T.ok("the bill belongs to the entry", b.offence == o.id and type(b.t) == "number", tostring(b.offence))
  T.ok("three points wait", T.sent("points") == 0 and T.says("Tickets that wait") == "1, with 3 points", T.says("Tickets that wait"))
  T.press("Accept the newest ticket") T.wait(60) T.ok("accepted, they count, both ways", last("points").points == 3 and last("licence_set").points == 3)
  T.till(4000, function() return state() == "none" end)
  T.emit("stop_ask", {id = "ps:2", from = "police-supremacy", what = "speeding", key = "speed", fine = 150}) T.wait(120)
  T.ok("nobody stops you again right away, and the other one does not either", state() == "none" and last("stop_state").id == "ps:2" and last("stop_state").state == "over", tostring(last("stop_state").state))
end)

street_case("not now", function()
  local function none(name, more, before)
    street(more) if before then before() end
    T.emit("stop_ask", {id = name, from = "x", what = "speeding", key = "speed", fine = 150})
    T.till(1500, function() return last("stop_state").state ~= nil and (state() == "none") end) T.wait(60)
    T.ok(name .. ": the other one does it", last("stop_state").id == name and last("stop_state").state == "none" and state() == "none", tostring(last("stop_state").state) .. " " .. state())
  end
  none("in a mission", {mission = true})
  none("with a star", {stars = 1})
  none("as a passenger", {seat = {[ME] = 0}})
  none("on foot", {inside = {}})
  none("in a boat", {boat = true})
  none("in the air", {high = 40.0})
  none("three people are around already", {room = 0})
  none("the game makes no car", {noCar = true})
  none("the game makes no people", {noPeople = true})
  none("switched off", nil, function() T.toggle("Stops for what the police saw", false) end)
  T.toggle("Stops for what the police saw", true)
  street() atWindow() T.emit("paper_shown", {kind = "car", state = "valid"}) T.wait(60) T.ok("your licence held out of the wallet is an answer", T.get("stop").c.at ~= "greet" and T.get("stop").c.patience > 80, T.get("stop").c.patience)
  street() T.emit("stop_ask", "rubbish") T.emit("stop_ask", {from = "x"}) T.wait(60) T.ok("rubbish is not answered", T.sent("stop_state") == 0, T.sent("stop_state"))
  street({mission = true}) T.press("Test: a general check") T.ok("the row says why", T.told("no stop: a mission runs"), T.notices())
  street({officers = 1, room = 1}) T.press("Test: a general check") to("signal") halt()
  T.ok("one officer alone does it as well", T.till(5000, T.panel) ~= nil and w.spawned == 1, state()) chat()
  T.ok("and drives off", to("none") and w.inside[DRIVER] == COPCAR, state())
end)

street_case("you do not stop", function()
  street()
  T.press("Test: stopped for speeding") to("signal")
  local s = T.get("stop") s.left = 0.1 T.wait(600)
  T.ok("one more warning, with the siren", s.warned and T.told("last warning") and s.u.mode == "loud", T.notices())
  s.left = 0.1 T.wait(600)
  local o = last("offence")
  T.ok("then it is on your record", s.result == "fled" and o.key == "fled" and o.grade == 2 and T.told("you did not stop. That is on your record"), T.notices())
  T.ok("it stays open there", T.sent("record_set") == 0)
  T.ok("no star: you did not ask for that", w.stars == 0 and last("stop_state").result == "ticket" and last("stop_state").fled == true, w.stars)
  T.ok("they drive off", to("none"), state())
  T.ok("the next officer knows", T.need("today")().fled == true)
  street() T.toggle("Driving off brings a star", true)
  T.press("Test: stopped for speeding") to("signal") s = T.get("stop") s.warned, s.left = true, 0.1 T.wait(600)
  T.ok("switched on: one star, said before", w.stars == 1 and last("stop_state").result == "fled" and T.sent("police_called") == 1 and T.told("Now they are after you"), w.stars)
  T.till(4000, function() return w.most == 5 end) T.ok("the most possible is as it was", w.most == 5, w.most)
  T.toggle("Driving off brings a star", false)
  street() T.press("Test: a general check") to("signal") s = T.get("stop")
  local was = s.left T.wait(1000) local fast = was - s.left w.speed[CAR] = 2.0 was = s.left T.wait(1000)
  T.ok("who slows down gets more time", (was - s.left) < fast * 0.6, string.format("%.2f and %.2f", fast, was - s.left))
  w.speed[CAR] = 30.0 w.stuck = true w.at[COPCAR].y = w.at[CAR].y - 230 T.wait(600)
  T.ok("230 m ahead and fast: you got away", s.result == "fled" and T.told("you got away"), T.notices())
end)

street_case("you drive off at the window", function()
  street() T.ok("he stands there", atWindow()) w.speed[CAR] = 9.0 T.wait(600)
  T.ok("on your record", T.get("stop").result == "fled" and last("offence").key == "fled" and T.panel() == nil, T.notices())
  street() atWindow() w.speed[CAR] = 1.0 w.at[CAR].y = w.at[CAR].y + 5 T.wait(900)
  T.ok("a few metres on: he comes after you and goes on", state() == "talk" and T.get("stop").result == nil and T.till(2000, T.panel) ~= nil, state())
  street() atWindow() T.need("unit") w.inside[ME] = nil w.at[ME] = {x = -20, y = -25, z = 5} T.wait(600)
  T.ok("running away on foot is the same", T.get("stop").result == "fled", T.notices())
  street() atWindow() w.inside[ME] = nil w.at[ME] = {x = -6, y = 0, z = 5} T.wait(1500)
  T.ok("getting out is not: he comes to you", state() == "talk" and far(w.at[OFFICER], w.at[ME]) < 1.7, far(w.at[OFFICER], w.at[ME]))
end)

street_case("something is in the officer's way", function()
  street({blocked = function(p) return p.x < 2.5 end})
  T.press("Test: a general check") to("signal") halt() to("walk")
  local s = T.get("stop") T.wait(300) s.u.walk.bestAt = -99999 T.wait(600)
  T.ok("no way to your window: round the other side", s.u.other == true and T.till(3000, T.panel) ~= nil and w.at[OFFICER].x > w.at[CAR].x, w.at[OFFICER].x)
  street({blocked = function() return true end})
  T.press("Test: a general check") to("signal") halt() to("walk") s = T.get("stop") T.wait(300) s.u.walk.bestAt = -99999 T.wait(400) if s.u.walk then s.u.walk.bestAt = -99999 end T.wait(400)
  T.ok("no way at all: he waves you on, nothing on your record", state() == "none" and T.told("waves you on") and T.sent("offence") == 0 and last("stop_state").result == nil, state() .. ", " .. T.notices())
  street() atWindow() w.down = OFFICER T.wait(400) T.get("stop").u.fell = -99999 T.wait(400)
  T.ok("he lies on the ground: over, you are free", state() == "none" and T.told("free to go") and T.sent("offence") == 0 and T.panel() == nil, T.notices())
  street() atWindow() w.dead = OFFICER T.wait(400) T.ok("he is dead: the same", state() == "none" and T.sent("offence") == 0 and T.says("The last one") == "an officer is dead" and T.told("an officer is down. The stop is over") and not T.told("free to go"), T.says("The last one") .. ", " .. T.notices())
  street() atWindow() w.gone[COPCAR] = true T.wait(400) T.ok("the car is gone: the same", state() == "none" and T.sent("offence") == 0, T.says("The last one"))
  street({stuck = true}) T.press("Test: a general check") T.till(2000, function() return state() == "coming" end) w.at[COPCAR].y = -120 T.get("stop").since = vh.ticks() - 80000 T.wait(400)
  T.ok("no patrol car gets through: nothing happened", state() == "none" and T.sent("offence") == 0, state())
  -- 2026-12-27, 11:54 in the game: you turned a corner, the camera still looked down the other street, and the car was never put nearer.
  street({stuck = true, cam = math.pi / 2, roads = function(p) if p.x > 20 then return {x = p.x, y = p.y, z = 5}, 90 end return {x = 0, y = p.y, z = 5}, 0 end})
  T.press("Test: a general check") T.till(3000, function() return state() == "coming" end)
  local u = T.get("stop").u w.at[COPCAR].y, w.put = -200, nil T.wait(300) u.bestAt = -99999 T.wait(500)
  local back = w.at[CAR].y - w.at[COPCAR].y
  T.ok("left behind round a corner: put onto the road behind your car", w.put == COPCAR and back >= 38 and back <= 75, string.format("%.0f m behind, %s", back, w.put == COPCAR and "put there" or "left where it was"))
  T.ok("and near enough to begin", T.till(1500, function() return state() == "signal" end), state())
  -- 2026-12-28: a tow truck of another mod stood where it was put and never drove. The same here: woken, then another car with the same two in it.
  street({stuck = true}) T.press("Test: a general check") T.till(2000, function() return state() == "coming" end)
  u = T.get("stop").u T.till(1500, function() return u.rolls ~= nil end) u.rolls.since = vh.ticks() - 5100 T.wait(400)
  T.ok("it does not roll: woken, and told once more", u.rolls.woken == true and did("ACTIVATE_PHYSICS", COPCAR) >= 2 and (u.changed or 0) == 0, did("ACTIVATE_PHYSICS", COPCAR))
  u.rolls.since, w.released[COPCAR] = vh.ticks() - 16100, nil
  T.ok("still nothing: another one, and both sit in it", T.till(2500, function() return u.changed == 1 and not u.changing end) and w.released[COPCAR] == true and w.inside[DRIVER] == u.car and w.inside[OFFICER] == u.car and w.seat[DRIVER] == -1 and w.seat[OFFICER] == 0, u.changed)
  street({view = true}) T.press("Test: a general check") T.wait(500) T.ok("nothing appears before your eyes", w.at[COPCAR] == nil and state() == "making", state())
end)

street_case("you threaten or hurt them", function()
  street() atWindow() w.aims = OFFICER T.wait(1200)
  T.ok("a weapon at him: over, a grave entry", state() == "none" and last("offence").key == "threat" and last("offence").grade == 3 and w.stars == 0, T.notices())
  T.ok("they are the game's business now", did("TASK_WANDER_STANDARD") == 0 and w.released[OFFICER] == true)
  street() atWindow() w.hit = OFFICER T.wait(400)
  T.ok("your standing car touches him: no attack", state() == "talk" and did("CLEAR_ENTITY_LAST_DAMAGE_ENTITY", OFFICER) >= 1 and T.sent("offence") == 0, state() .. ", " .. T.notices())
  w.speed[CAR] = 5 T.wait(400) T.ok("you drive into him: an attack", state() == "none" and T.told("you attacked an officer"), T.notices())
  street() atWindow() T.wait(200) w.inside[ME], w.hit = nil, OFFICER T.wait(300)
  T.ok("your door touches him as you get out: no attack", T.sent("offence") == 0 and did("CLEAR_ENTITY_LAST_DAMAGE_ENTITY", OFFICER) >= 1, T.notices())
  w.hit = nil T.wait(2700) w.hit = OFFICER T.wait(400) T.ok("on foot, later: an attack", state() == "none" and T.told("you attacked an officer"), state() .. ", " .. T.notices())
  street() T.toggle("Driving off brings a star", true) atWindow() w.held = 0x1B06D571 w.hit = OFFICER T.wait(400)
  T.ok("hit: two stars when you wanted stars", state() == "none" and w.stars == 2, w.stars) T.toggle("Driving off brings a star", false)
  street() atWindow() w.shoots = true T.wait(400) T.ok("a shot: the same", state() == "none" and T.told("you opened fire"), T.notices())
end)

street_case("you end it, or something else does", function()
  street() atWindow("Test: stopped for speeding") answer("hands") T.press("Stop this") T.wait(60)
  T.ok("Stop this: nothing comes of it", state() == "none" and T.panel() == nil and T.sent("offence") == 0 and paid() == 0 and last("stop_state").state == "over" and last("stop_state").result == nil, T.notices())
  T.ok("everything is given back", w.released[COPCAR] and w.released[OFFICER] and w.engine[CAR] == true and T.task("traffic-stop") == nil)
  T.press("Stop this") T.ok("nobody there: it says so", T.told("nobody stops you"), T.notices())
  street() atWindow() w.mission = true T.wait(400) T.ok("a mission begins: gone", state() == "none" and T.panel() == nil and T.sent("offence") == 0, state())
  street() atWindow() w.stars = 2 T.wait(400) T.ok("stars for something else: gone", state() == "none" and T.sent("offence") == 0, state())
  street() atWindow() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: gone", state() == "none" and w.released[COPCAR] == true, state())
  street() atWindow() T.answer(nil, "scene") T.wait(100) T.ok("a scene of the game: gone", state() == "none", state())
  street() T.press("Test: a general check") T.press("Stop this") T.wait(800) T.ok("called off while the game made it: nothing is left", state() == "none" and (w.at[COPCAR] == nil or w.released[COPCAR] == true), state())
end)

street_case("no answer", function()
  street() atWindow("Test: stopped for speeding")
  for _ = 1, 8 do if state() ~= "talk" then break end if T.till(2000, T.panel) then T.answer(nil, "timeout") T.wait(60) end end
  T.ok("silence ends it, too", last("stop_state").result == "ticket", tostring(last("stop_state").result))
  street() atWindow() T.answer(nil, "unseen") T.wait(400) T.ok("a panel that never came up comes again", T.panel() ~= nil and state() == "talk", state())
  street() T.fakeVh("talk", function() return nil end) atWindow() T.get("stop").tries = 100 T.wait(400) T.ok("no panel can come: taken as silence", T.get("stop").c.patience < 80 and state() == "talk", state())
end)

-- ---------------------------------------------------------------------------------------------------- what comes of it
street_case("a warning, a name, a memory", function()
  street({dice = 1}) atWindow("Test: stopped for speeding") chat()
  T.ok("a warning is free", last("stop_state").result == "warning" and paid() == 0 and T.sent("offence") == 0, tostring(last("stop_state").result))
  local d = T.need("today")() T.ok("but kept in mind", d.warned.speed == true and d.warnings == 1 and T.says("Today") == "1 stops, 1 warnings, 0 tickets", T.says("Today"))
  local name = T.get("stop").officer.name T.till(4000, function() return state() == "none" end)
  w.inside[DRIVER], w.inside[OFFICER], w.spawned, w.speed[CAR] = nil, nil, 0, 12.0
  atWindow("Test: stopped for speeding") T.ok("the same one knows you", T.get("stop").officer.name == name and T.get("stop").officer.again == true, T.get("stop").officer.name)
  chat() T.ok("and this time it costs", last("stop_state").result == "ticket" and paid() == 150, "$" .. paid())
  w.minute = w.minute + 1440 T.ok("the next day it is forgotten", T.need("today")().warnings == 0, T.says("Today"))
end)

street_case("a memory over days, for each of the two", function()
  street() atWindow("Test: stopped for speeding") answer("polite", "admit", "thanks")
  local name = T.get("stop").officer.name
  local m = T.get("officers")[name] T.ok("kept: the last stop, and that you were honest", m and m.last == "ticket" and m.honest == true and not m.lied, m and tostring(m.last))
  T.till(4000, function() return state() == "none" end)
  w.minute, w.dice = w.minute + 3 * 1440, 1
  local o = T.need("who")() T.ok("three days later: the same name, the same temper", o.name == name and not o.again and o.past and o.past.days == 3 and o.past.honest, o.name)
  T.need("remember")(name, {manner = "tired", last = "warning"}) T.get("officers")[name].warned.speed = true
  T.ok("a warning of theirs comes once, days later as well", T.need("who")(name).warned.speed == true)
  w.minute = w.minute + 21 * 1440 T.ok("after three weeks you are a stranger", T.need("who")(name).past == nil)
  for i = 1, 14 do w.minute = w.minute + 1 T.need("remember")("Officer" .. i, {manner = "calm", last = "word"}) end
  local many = 0 for _ in pairs(T.get("officers")) do many = many + 1 end T.ok("twelve at most", many == 12, many)
  T.need("setOrder")({car = CAR}, {"licence"}) nolic(2) T.need("put")("nolic", 2)
  local file = T.need("file") local who = file.who T.later(function() file.who = who T.need("turn")() file.turn() end)
  local tickets = #file.list                       -- counted before she comes: the part's own round every two seconds may turn the tickets first
  file.who = function() return "lucia" end T.need("turn")() T.wait(60)
  T.ok("Lucia is a stranger to them", next(T.get("officers")) == nil and T.get("nolic") == 0 and T.get("order") == nil and tickets == 1, T.get("nolic") .. ", " .. tickets)
  file.turn() T.ok("and has no tickets", #file.list == 0)
  file.who = who T.need("turn")() file.turn()
  T.ok("yours are still there", T.get("nolic") == 2 and T.get("order") ~= nil and #file.list == 1, T.get("nolic"))
end)

street_case("the ticket has numbers, and can fall", function()
  street() T.choose("The officer", 2)
  T.emit("stop_ask", {id = "tl:1", from = "traffic-law", what = "speeding", key = "speed", fine = 150, grade = 1, speed = 15.5, limit = 13.4, place = "Ocean Drive, Vice Beach"}) to("signal") halt() T.till(4000, T.panel)
  answer("polite") T.till(2000, T.panel) T.ok("he names them", (T.panel().text:find("56 kph where 48 is the limit", 1, true) or T.panel().text:find("35 mph where 30 is the limit", 1, true)) ~= nil, T.panel().text)
  answer("silent", "thanks") T.wait(60)
  local t, file = newest(), T.need("file")
  T.ok("the file has them", t.place == "Ocean Drive, Vice Beach" and t.speed == 15.5 and t.limit == 13.4 and t.fine == 150, tostring(t.place))
  T.ok("Economy hears of the money", last("expense").sum == 150 and last("expense").kind == "law")
  T.ok("the counter has the matter", last("office_case").id == t.id and last("office_case").office == "police")
  T.emit("office_do", {from = "traffic-stop", id = t.id, act = "object", kind = true}) T.wait(60) T.ok("and takes the objection", last("office_said").ok == true and paid() == 165, tostring(last("office_said").text))
  w.minute, w.dice = w.minute + 121, 41 T.wait(100) file.tick() T.ok("40 % that it stood: it fell, the money is back", t.result == "fallen" and paid() == 15 and T.sent("points") == 0, tostring(t.result) .. " " .. file.chance(t))
  street() T.emit("road_limit", {limit = 11, road = 10}) T.wait(60) T.emit("stop_ask", {id = "ps:9", from = "police-supremacy", what = "speeding", key = "speed", fine = 150}) T.wait(60)
  local c = T.get("stop").cause T.ok("somebody else asks without numbers: measured here", c.speed == 12.0 and c.limit == 10 and c.pace ~= nil, tostring(c.pace))
end)

street_case("a car just bought, a gun and the law, a mended window", function()
  street() T.fakeVh("model_name", function() return "Sentinel", "vehicle" end)
  T.emit("car_bought", {from = "market", model = "sentinel", sum = 9000}) T.emit("car_bought", "rubbish") T.emit("economy", {papers = {licence = true, registered = false, insured = true}}) T.wait(60)
  atWindow(nil, 2) chat() T.ok("the contract does for now", last("stop_state").result == "warning" and T.get("order").keys[1] == "registered" and T.sent("bill") == 0, tostring(last("stop_state").result))
  street({gun = 77, dice = 18}) T.emit("gun_law", {mode = "consequences", classes = {own = "valid", carry = "none"}}) T.emit("licence", {kinds = {car = "valid", gun = "none"}}) T.wait(60)
  atWindow(nil, 3) chat() T.ok("the new gun law knows your class", T.sent("offence") == 0 and paid() == 0, "$" .. paid())
  street({gun = 77, dice = 18}) T.emit("gun_law", {classes = {own = "expired"}, ban = {till = "good", why = "a robbery"}}) T.wait(60)
  atWindow(nil, 3) chat() T.ok("and a ban", last("offence").key == "gunban" and paid() == 750, "$" .. paid())
  T.emit("gun_law", {classes = {own = "none"}, now = {crew = 0, hand = {ok = false}}, ban = {till = "good"}}) T.wait(20) local f = T.need("facts")({ped = vh.native("PLAYER::PLAYER_PED_ID"), car = 900001}) T.ok("with Gun permits the gun is its matter", f.gunLaw == "wrong" and not f.gun and not f.gunBan, tostring(f.gunLaw))
  T.emit("gun_law", {off = true, classes = {}, now = {crew = 0}}) T.wait(20) f = T.need("facts")({ped = vh.native("PLAYER::PLAYER_PED_ID"), car = 900001}) T.ok("and ours again when it is switched off", f.gunLaw == nil, tostring(f.gunLaw))
  street() T.emit("with", {from = "crew", kind = "crew", n = 1, seats = 1}) T.emit("with", {from = "pet", kind = "pet", n = 1, seats = 1}) T.wait(60)
  T.ok("who sits with you", T.need("with").crew == true and T.need("with").pet == nil) T.emit("with", {from = "crew", kind = "crew", n = 0, seats = 0}) T.wait(60) T.ok("and who got out", T.need("with").crew == nil)
  street({glass = true}) atWindow(nil, 2) chat() T.ok("a broken window is seen: $100", paid() == 100 and last("offence").key == "wreck", "$" .. paid())
  street() T.need("setOrder")({car = CAR}, {"wreck"}) w.glass = true T.need("showPapers")("at the station") T.ok("still broken: no", T.get("order") ~= nil and T.told("not mended yet"), T.notices())
  T.need("showPapers")("phone") T.ok("not by phone", T.get("order") ~= nil and T.told("the car itself"), T.notices())
  w.glass = nil T.need("showPapers")("at the station") T.ok("mended: settled", T.get("order") == nil and T.told("that settles it"), T.notices())
end)

street_case("no licence: once, twice, three times", function()
  street() licence("none") atWindow() chat()
  T.ok("the first time: $300 and an order", last("stop_state").result == "ticket" and paid() == 300 and T.get("order") ~= nil and T.says("Still to show") == "licence", "$" .. paid())
  T.ok("with a date in the planner", last("date_add").id == "order" and last("date_add").day == w.minute // 1440 + 1, tostring(last("date_add").day))
  T.ok("and the car goes with you", w.engine[CAR] ~= false and w.marks == 0)
  T.till(4000, function() return state() == "none" end)
  local function again() w.inside[DRIVER], w.inside[OFFICER], w.spawned, w.speed[CAR] = nil, nil, 0, 0.0 T.purse(5000, 0) licence("none") return atWindow() end
  again() chat()
  T.ok("the second time the car stays", last("stop_state").result == "ticket" and T.get("parked") ~= nil and w.engine[CAR] == false and w.marks == 1 and T.told("your car stays here"), T.notices())
  T.till(4000, function() return state() == "none" end)
  T.wait(2200) T.ok("you sit in it, and still may not drive it", T.get("parked") ~= nil and T.told("get a valid licence first"), T.notices())
  licence("valid") T.wait(2200) T.ok("with a licence the mark goes: it is still yours", T.get("parked") == nil and w.unmarked == 1 and w.gone[CAR] == nil, tostring(w.unmarked))
  again() answer("polite", "admit") T.ok("the third time an arrest", answer("come") and T.till(4000, function() return state() == "arrest" or paid() == 500 end)      --[[ over within a few slow frames ]], state())
  T.till(3000, function() return last("stop_state").state == "over" end) T.ok("and $500", T.till(5000, function() return paid() == 500 end), "$" .. paid())
  street() nolic(2) licence("valid") atWindow() chat() T.ok("a valid one: all that is forgotten", T.get("nolic") == 0, T.get("nolic"))
end)

T.case("papers to show within a day", function()
  street() licence("none") atWindow() chat() T.till(4000, function() return state() == "none" end)
  T.emit("place_found", {["for"] = "traffic-stop", list = {{name = "Vice Beach Police", kind = "police", x = 300, y = 40, ground = 6}}}) T.wait(60)
  local order = T.get("order") T.ok("the nearest station", order.name == "Vice Beach Police" and last("date_add").at.x == 300, order.name)
  T.press("Take me to the police station") T.wait(60) T.ok("the way there", last("guide_to").x == 300 and last("guide_to").from == "traffic-stop")
  T.emit("docs_ask", {}) T.wait(60) local doc = last("docs").list[1] T.ok("a paper on the phone", doc and doc.id == "order" and #doc.items == 4, doc and #doc.items)
  T.press("Show my papers") T.ok("not from here", T.told("works at the police station"), T.notices())
  w.at[CAR] = {x = 290, y = 40, z = 5} T.wait(2300) local p = T.panel()
  T.ok("at the station a prompt", p ~= nil and p.kind == "prompt", p and tostring(p.kind) or "no panel")
  T.answer("use") T.wait(60) T.ok("still none: not settled", T.get("order") ~= nil and T.told("still have no valid licence"), T.notices())
  licence("valid") T.answer("use") T.wait(60) T.ok("with one it is", T.get("order") == nil and T.told("that settles it") and T.sent("date_drop") > 0, T.notices())
  T.need("setOrder")({car = CAR}, {"card"}) T.emit("licence", {kinds = {car = "valid"}, card = "lost"}) T.wait(60) T.need("showPapers")("at the station") T.ok("a card that is still lost", T.get("order") ~= nil and T.told("still have no licence card"), T.notices())
  T.emit("licence", {kinds = {car = "valid"}, card = "paper"}) T.wait(60) T.need("showPapers")("at the station") T.ok("a provisional one will do", T.get("order") == nil)
  T.need("setOrder")({car = CAR}, {"insured"}) T.emit("economy", {papers = {licence = true, insured = true, registered = true}}) T.wait(60) w.look = 1
  T.emit("doc_do", {from = "traffic-stop", id = "order", act = "send"}) T.wait(60) T.ok("about a car: come in that car", T.get("order") ~= nil and T.told("the car they stopped you in"), T.notices())
  w.look = nil T.purse(100, 0) T.emit("doc_do", {from = "traffic-stop", id = "order", act = "send"}) T.wait(60) T.ok("sent by phone for $20", T.get("order") == nil and T.purse() == 80, T.purse()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 20, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.need("setOrder")({car = CAR}, {"licence"}) T.need("heard").economy = nil T.purse(1000, 0) T.mark() w.minute = w.minute + 1441 T.need("tickOrder")() T.wait(60)
  T.ok("too late: $150 and an entry", T.get("order") == nil and T.purse() == 850 and last("offence").what == "papers not shown", T.purse())
  T.need("setOrder")({car = CAR}, {"licence"}) w.minute = w.minute - 3 * 1440 T.emit("player_spawned", {}) T.wait(60) T.ok("an older save knows no order", T.get("order") == nil)
end)

street_case("ends that cost money for nothing: the other one's day, a mission, a fine nobody could pay", function()
  street()
  local store, name = T.need("_ENV").vh.store, "Player_Jason"
  T.fakeVh("model_name", function() return name end)
  T.later(function() for _, k in ipairs({"order_jason", "order_lucia", "on_jason", "on_lucia", "left_jason", "left_lucia", "day_jason", "day_lucia", "officers_jason", "officers_lucia"}) do store.set(k, nil) end T.set("whose", nil) end)
  T.need("turn")()
  T.need("setOrder")({car = CAR}, {"licence"}) T.need("heard").economy = nil T.purse(1000, 0) T.mark()
  local till = T.get("order").till
  name = "Player_Lucia" T.need("turn")()
  T.ok("the other one is played: she has no papers to show", T.get("whose") == "lucia" and T.get("order") == nil)
  w.minute = w.minute + 2000 T.wait(2200)
  T.ok("more than a day of hers: nobody is fined", T.purse() == 1000 and T.sent("offence") == 0, T.purse())
  name = "Player_Jason" T.need("turn")() T.wait(60)
  local order = T.get("order")
  T.ok("he is back: his day waited", order ~= nil and order.till == till + 2000 and T.purse() == 1000 and T.sent("offence") == 0, order and order.till - till or "no order, $" .. T.purse())
  if not order then T.need("setOrder")({car = CAR}, {"licence"}) T.purse(1000, 0) T.mark() order = T.get("order") end
  w.minute = order.till + 5 w.mission = true T.need("tickOrder")() T.wait(60)
  T.ok("the day ends in a mission: no fine, no entry, no message", T.get("order") ~= nil and T.purse() == 1000 and T.sent("offence") == 0 and T.notices() == "", T.notices())
  w.mission = false T.need("tickOrder")() T.wait(60)
  T.ok("after it there is a quarter of an hour", T.get("order") ~= nil and T.get("order").till == w.minute + 181 and T.purse() == 1000, T.get("order") and T.get("order").till - w.minute or "fined")
  if T.get("order") then w.minute = w.minute + 182 T.need("tickOrder")() T.wait(60) end
  T.ok("and after that it costs", T.get("order") == nil and T.purse() == 850 and last("offence").what == "papers not shown", T.purse())
  local fined = T.need("fined")
  T.purse(100, 0) T.mark() local _, how, paid = fined(150, "speeding", {})
  T.ok("$100 of $150: the rest stays open on the record", how == "part" and paid == 100 and T.purse() == 0 and last("offence").paid == 100 and last("offence").due == 50, tostring(last("offence").due))
  T.purse(5000, 0) T.mark() T.fakeVh("cash_take", function() return false, "save protection" end) _, how, paid = fined(150, "speeding", {})
  T.ok("the wallet may not be touched: all of it stays open, nothing is forgotten", paid == 0 and T.purse() == 5000 and last("offence").due == 150 and last("offence").paid == 0, tostring(last("offence").due))
  T.fakeVh("cash_take", vh.cash_take) T.mark() _, how, paid = fined(150, "speeding", {})
  T.ok("paid in full: nothing is open", how == "paid" and paid == 150 and last("offence").due == 0 and last("offence").paid == 150, tostring(last("offence").due))
end)

-- The event of the part Licence as it was written down while its own tests ran on 2026-12-24.
local function wallet(car, more)
  local e = {kinds = {car = car, boat = "none", pilot = "none", gun = "none"}, classes = {car = car, bike = "none", heavy = "none", boat = "none", pilot = "none", gun = "none"}, need = "car", allowed = car == "valid",
             points = 0, limit = 12, id_card = true, name = "Lucia", card = "here", forged = {car = false, gun = false}}
  for k, v in pairs(more or {}) do if k == "gun" then e.kinds.gun, e.classes.gun = v, v else e[k] = v end end
  T.emit("licence", e) T.wait(60)
end
street_case("the papers of Licence and wallet", function()
  local FAKE, FAKEGUN = {car = true, gun = false}, {car = false, gun = true}
  local function stopped(car, more, world, manner) street(world) nolic(1) wallet(car, more) local up = atWindow(nil, manner) chat() T.wait(60) return up end
  local function result() return tostring(last("stop_state").result) .. ", $" .. paid() .. ", " .. T.sent("forged_found") .. " found" end
  stopped("valid") T.ok("valid: a good journey, and all is forgotten", last("stop_state").result == nil and paid() == 0 and T.sent("offence") == 0 and T.get("nolic") == 0, result())
  stopped("none") T.ok("none: $300, and the count goes on", last("stop_state").result == "ticket" and paid() == 300 and T.get("nolic") == 2 and T.sent("forged_found") == 0, result())
  stopped("suspended", {suspended = 7, points = 12}) T.ok("suspended: $450, and the car stays the first time", last("stop_state").result == "ticket" and paid() == 450 and T.get("order") == nil and T.get("parked") ~= nil and T.get("nolic") == 2, result())
  local function card(car, more) street() wallet(car, more) return T.need("papers")() end
  local p = card("suspended", {suspended = 7, forged = FAKE}) T.ok("suspended: a forged card does not help, and nobody looks at it", p.licence == "suspended" and not p.forged, p.licence)
  stopped("none", {forged = FAKE}) T.ok("forged, not seen through: like a real one", last("stop_state").result == nil and paid() == 0 and T.sent("offence") == 0 and T.sent("forged_found") == 0, result())
  T.ok("but the count stays", T.get("nolic") == 1, T.get("nolic"))
  T.need("setOrder")({car = CAR}, {"licence"}) T.need("showPapers")("at the station") T.ok("and the station knows better", T.get("order") ~= nil and T.told("still have no valid licence"), T.notices()) T.need("dropOrder")()
  stopped("none", {forged = FAKE}, {dice = 10}, 1) T.ok("forged, seen through: $500, and it is gone", last("stop_state").result == "ticket" and paid() == 500 and T.sent("forged_found") == 1 and last("forged_found").what == "car" and last("offence").key == "forged", result())
  T.ok("no fine for the licence on top", last("offence").what == "forged papers", tostring(last("offence").what))
  p = card("none", {forged = FAKE, card = "lost"}) T.ok("a forged card that is lost is none", p.licence == "none" and not p.forged, p.licence)
  -- A new officer looks into the car at 18 and does not see through a forged paper; at 10 both.
  stopped("valid", {gun = "valid"}, {gun = 77, dice = 18}, 3) T.ok("the search is done", T.get("stop") and T.get("stop").c.searched == true) T.ok("a gun with a permit", paid() == 0 and T.sent("offence") == 0, result())
  stopped("valid", nil, {gun = 77, dice = 18}, 3) T.ok("without one: $250", paid() == 250 and last("offence").key == "gun" and T.sent("forged_found") == 0, result())
  stopped("valid", {forged = FAKEGUN}, {gun = 77, dice = 18}, 3) T.ok("a forged permit, not seen through", T.get("stop").c.searched == true and paid() == 0 and T.sent("forged_found") == 0, result())
  stopped("valid", {forged = FAKEGUN}, {gun = 77, dice = 10}, 3) T.ok("a forged permit, seen through: $500, and it is gone", paid() == 500 and T.sent("forged_found") == 1 and last("forged_found").what == "gun" and last("offence").key == "forged", result())
  stopped("valid", {forged = FAKEGUN}, {dice = 10}, 3) T.ok("no gun: nobody asks for the permit", paid() == 0 and T.sent("forged_found") == 0, result())
  street({dice = 10}) T.need("heard").licence = nil T.emit("economy", {papers = {licence = true, forged = true, gun = true, registered = true, insured = true}}) T.wait(60) atWindow(nil, 1) chat() T.wait(60)
  T.ok("the same from Economy alone", last("forged_found").what == "car" and last("bill").amount == 500, tostring(last("bill").amount))
  T.need("heard").economy = nil
end)

street_case("too much to drink", function()
  street({drunk = 0.7}) T.toggle("Breath tests", true) atWindow() chat()
  T.ok("$600, six points, the car stays", last("stop_state").result == "ticket" and paid() == 600 and newest().points == 6 and T.get("parked") ~= nil and w.engine[CAR] == false, "$" .. paid())
  T.ok("nobody took you out of it", w.inside[ME] == CAR)
  w.speed[CAR] = 9.0 T.wait(400) T.ok("driving on while they look: on your record", last("offence").key == "fled" and T.told("although you may not") and last("stop_state").fled == true, T.notices())
  T.ok("nothing hangs", to("none"), state())
end)

street_case("the officer wants to see how you walk", function()
  local F = T.need("foot")
  local function out(o)                                      -- to the question, with a yes and out of the car
    street(o) T.toggle("Breath tests", true) T.toggle("Walk a line for the officer", true) T.fakeVh("anim_play", function() return false, "not loaded" end)
    atWindow() answer("polite") T.till(1500, T.panel)
  end
  local function line(shift, moves)                          -- you walk it yourself, shift metres beside it; -> the next sentence
    answer("out") w.inside[ME] = nil w.at[ME] = {x = 1.0, y = 0, z = 5} T.till(1000, function() local f = T.get("stop").foot return f and f.phase == "start" end)
    local s = T.get("stop") local f = s.foot
    if not f then return "no test" end
    w.at[ME] = copy(f.a) T.till(1000, function() return f.phase == "walk" end) f.since = f.since - 2000
    for i = 1, 3 do w.at[ME] = {x = f.a.x + (shift or 0), y = f.a.y + i * 2, z = 5} f.last = -1e9 T.wait(60) end
    w.at[ME] = copy(f.b) T.till(1000, function() return f.phase == "leg" end)
    if moves then f.since = vh.ticks() - 2000 for _ = 1, 3 do w.at[ME].x = w.at[ME].x + 0.5 f.last = -1e9 T.wait(60) end end
    f.since = vh.ticks() - 7000 T.till(1000, function() return s.foot == nil end) T.till(3000, function() return T.panel() or state() ~= "talk" end)
    return T.panel() and T.panel().text or ""
  end
  out({dice = 10}) local p = T.panel() T.ok("asked out, with four answers", p and p.text:find("I want to see how you walk", 1, true) ~= nil and #p.options == 4, p and p.text)
  local text = line(0) T.ok("straight and sober: no device", text:find("straight enough", 1, true) ~= nil and T.get("stop") and not T.get("stop").c.has.drunk, text) T.ok("nothing is left of it", T.get("stop").foot == nil and w.unmarked == 2, w.unmarked)
  chat() T.ok("and nobody fines you for it", paid() == 0, "$" .. paid())
  out({dice = 10}) text = line(1.5, true) T.ok("sober and clumsy: the device decides", text:find("the device as well", 1, true) ~= nil, text) answer("go") T.till(1500, T.panel) T.ok("and it says nothing", T.panel() and T.panel().text:find("The device says: nothing", 1, true) ~= nil and not T.get("stop").c.has.drunk, T.panel() and T.panel().text)
  out({drunk = 0.7, dice = 60}) text = line(1.5, true) T.ok("drunk and beside the line: that is enough", text:find("no straight line", 1, true) ~= nil and T.get("stop").c.has.drunk == true, text) chat() T.ok("the car stays", last("stop_state").result == "ticket" and T.get("parked") ~= nil and paid() == 600, "$" .. paid())
  out({drunk = 0.7}) answer("device") T.till(1500, T.panel) T.ok("the device instead: read at once", T.panel() and T.panel().text:find("far too much", 1, true) ~= nil, T.panel() and T.panel().text)
  out({drunk = 0.7}) local was = T.get("stop").c.patience answer("stay") T.till(1500, T.panel) T.ok("you stay: once more, first", T.panel() and T.panel().text:find("once more", 1, true) ~= nil and T.get("stop").c.patience < was, tostring(T.panel() and T.panel().text) .. " " .. was .. " " .. T.get("stop").c.patience)
  answer("stay") T.till(1500, T.panel) p = T.panel() T.ok("then the device, right there", p and p.options[1].id == "go" and w.inside[ME] == CAR, p and p.text) answer("refuse") chat() T.ok("refused as well: it counts like a yes", last("stop_state").result == "ticket" and T.get("parked") ~= nil, tostring(last("stop_state").result))
  out({drunk = 0.7}) answer("run") T.wait(100) T.ok("you step on it: on your record", last("stop_state").fled == true and last("offence").key == "fled" and w.engine[CAR] ~= false, tostring(last("stop_state").result))
  out({drunk = 0.7}) answer("out") T.till(1000, function() return state() == "foot" end) w.locked = ME T.get("stop").foot.since = vh.ticks() - 19000 T.till(3000, T.panel) T.ok("said yes and stayed inside: the device", T.panel() and T.panel().text:find("The device will do as well", 1, true) ~= nil, T.panel() and T.panel().text)
  for _, e in ipairs({{"a mission", function() w.mission = true end}, {"the officer is gone", function() w.gone[OFFICER] = true end}, {"you walk away", function() w.at[ME] = {x = 200, y = 0, z = 5} end}, {"you die", function() w.dead = ME end}, {"ended by you", function() T.press("Stop this") end}}) do
    out({drunk = 0.7}) answer("out") w.inside[ME] = nil w.at[ME] = {x = 1.0, y = 0, z = 5} T.till(1000, function() local f = T.get("stop") and T.get("stop").foot return f and f.phase == "start" end) local s = T.get("stop") local had = w.unmarked or 0
    e[2]() T.wait(300) T.ok("in the middle of it, " .. e[1] .. ": nothing hangs", s.foot == nil and (w.unmarked or 0) > had and state() ~= "foot", state())
  end
end)

local function grounded(o)                                   -- drunk, and the car has to stay; the officers are gone
  street(o or {drunk = 0.7}) T.toggle("Breath tests", true) atWindow() chat() T.till(4000, function() return state() == "none" end) T.wait(60)
end
street_case("a car that has to stay has to stay", function()
  grounded() local p = T.get("parked") T.ok("it knows why", p and p.why == "drunk", p and tostring(p.why))
  T.need("tickParked")(vh.ticks()) T.ok("sitting in it is not driving", T.get("parked") == p and T.get("left") == nil and T.told("sober up first"), T.notices())
  T.mark() w.speed[CAR] = 12.0 w.at[CAR].y = w.at[CAR].y + 60 T.need("tickParked")(vh.ticks()) T.wait(60)
  local left = T.get("left") T.ok("driven off: the next patrol knows it", T.get("parked") == nil and left and left.till == w.minute + 1440 and T.told("The next patrol knows it") and last("deed").seen == "nobody", T.notices())
  T.ok("nobody saw it, so nothing is on your record yet", T.sent("offence") == 0)
  w.inside[DRIVER], w.inside[OFFICER], w.spawned, w.drunk = nil, nil, 0, 0.0 T.purse(5000, 0) T.mark() atWindow() T.answer("polite") T.wait(400)
  T.ok("and they speak of it", T.till(3000, T.panel) and T.panel().text:find("had to stay where we left it", 1, true) ~= nil, T.panel() and T.panel().text) chat()
  T.ok("$200, two points, a heavy entry", last("offence").key == "stayed" and last("offence").grade == 2 and paid() == 200 and newest().points == 2, "$" .. paid())
  T.ok("spoken of: it is over", T.get("left") == nil)
  grounded() w.drunk = 0.1 w.speed[CAR] = 12.0 w.at[CAR].y = w.at[CAR].y + 60 T.need("tickParked")(vh.ticks()) T.ok("sober again: drive on", T.get("parked") == nil and T.get("left") == nil)
  grounded() w.inside[ME], w.seat[ME] = CAR, 0 w.speed[CAR] = 12.0 w.at[CAR].y = w.at[CAR].y + 60 T.need("tickParked")(vh.ticks()) T.ok("somebody else drives: that is allowed", T.get("parked") == nil and T.get("left") == nil)
  grounded() w.minute = w.minute + 1441 w.speed[CAR] = 12.0 T.need("tickParked")(vh.ticks()) T.ok("a day later it is over", T.get("parked") == nil and T.get("left") == nil)
  grounded() w.mission = true w.speed[CAR] = 12.0 w.at[CAR].y = w.at[CAR].y + 60 T.need("tickParked")(vh.ticks()) T.ok("a mission may use it", T.get("parked") == nil and T.get("left") == nil) w.mission = false
  street({tyre = 4}) atWindow() chat() T.till(4000, function() return state() == "none" end) w.tyre = nil T.need("tickParked")(vh.ticks()) T.ok("a new tyre: drive on", T.get("parked") == nil and T.get("left") == nil)
  T.toggle("A car that has to stay has to stay", false) grounded() w.speed[CAR] = 12.0 w.at[CAR].y = w.at[CAR].y + 60 T.need("tickParked")(vh.ticks()) T.ok("switched off: as before", T.get("parked") == nil and T.get("left") == nil)
end)
street_case("the way on without the car", function()
  local function way(o) grounded(o) return T.panel() end
  T.ok("nobody could take you: no question", way() == nil)
  T.emit("places", {from = "Homes", list = {{name = "Flat", x = 500, y = 0, z = 5}, {name = "For sale: Villa", x = 1, y = 0, z = 5}}}) T.wait(60)
  local p = way({drunk = 0.7, parts = {rides = true}}) T.ok("a cab to your nearest home", p and #p.options == 1 and p.options[1].id == "cab" and p.options[1].right == "Flat", p and #p.options)
  T.answer("cab") T.wait(60) T.ok("ordered at Rides", last("ride_ask").x == 500 and last("ride_ask").name == "Flat", tostring(last("ride_ask").name))
  local function mate() T.emit("with", {from = "partner", kind = "partner", n = 1, seats = 1, names = {"Ana"}}) T.wait(60) end
  street({drunk = 0.7, parts = {rides = true}}) mate() T.toggle("Breath tests", true) atWindow() chat() T.till(4000, function() return state() == "none" end) T.wait(60)
  p = T.panel() T.ok("your partner sits beside you", p and #p.options == 2 and p.options[2].id == "partner", p and #p.options)
  T.answer("partner") T.wait(60) T.ok("and is asked to drive", last("drive_me").why == "drunk" and last("drive_me").from == "traffic-stop" and last("drive_me").agreed == true, tostring(last("drive_me").why))
  T.emit("drive_me_state", {ok = false, why = "no"}) T.wait(60) p = T.panel() T.ok("they say no: the cab is left", p and #p.options == 1 and p.options[1].id == "cab", p and #p.options) T.answer("cab") T.wait(60)
  street({drunk = 0.7}) mate() T.toggle("Breath tests", true) atWindow() chat() T.till(4000, function() return state() == "none" end) T.wait(60) T.answer("partner") T.wait(60) T.emit("drive_me_state", {ok = true}) T.wait(1700)
  T.ok("they say yes: that is that", T.panel() == nil and T.get("asks") == nil)
  way({drunk = 0.7, parts = {rides = true}}) T.need("forget")() T.wait(60) T.ok("a load closes the question", T.panel() == nil and T.get("onward") == nil)
  T.toggle("Offer a way on without the car", false) T.ok("switched off: no question", way({drunk = 0.7, parts = {rides = true}}) == nil) T.set("homes", {})
end)
street_case("stolen goods in the car, a passenger in the back", function()
  local function looked(o, find, manner)
    street(o) atWindow({cause = {key = "speed", what = "speeding", fine = 150, grade = 1}, look = true}, manner) answer("polite", "admit") T.answer("yes") T.wait(40)
    local ask = last("search_ask") if find then find.id = ask.id T.emit("search_find", find) end return ask
  end
  local ask = looked({}, {from = "courier", what = "a box of stolen watches", grade = 1}) T.ok("the others are asked", ask.id ~= nil and T.sent("search_ask") == 1, tostring(ask.id))
  local p = T.till(3000, T.panel) T.ok("the officer speaks of it", p and p.text:find("a box of stolen watches", 1, true) ~= nil, p and p.text) chat()
  T.ok("$600 more, on your record", last("offence").what:find("a box of stolen watches", 1, true) ~= nil and paid() == 750, last("offence").what)
  looked({}, {from = "courier", what = "stolen goods", grade = 3}) T.till(3000, T.panel) T.ok("a big thing: an arrest", T.get("stop").c.verdict.why == "goods", tostring(T.get("stop").c.verdict.kind))
  looked({}) p = T.till(3000, T.panel) T.ok("nobody answers: nothing found, a second later", p and p.text:find("Nothing. Thank you.", 1, true) ~= nil and paid() == 0, p and p.text) chat() T.ok("only the speeding", paid() == 150, "$" .. paid())
  T.toggle("They find stolen goods in the car", false) looked({}) T.ok("switched off: nobody is asked", T.sent("search_ask") == 0)
  street() T.emit("with", {from = "taxi", kind = "fare", n = 1, names = {"Mr Hale"}}) T.wait(60) atWindow({cause = {key = "fast", what = "speeding by far", fine = 400, grade = 2}})
  T.ok("a passenger is greeted", T.panel().text:find("Your passenger can stay in the back.", 1, true) ~= nil, T.panel().text)
  T.answer("polite") T.till(3000, function() return T.panel() and T.panel().text:find("passenger in the back", 1, true) end) T.ok("and makes it worse", T.panel() and T.panel().text:find("And with a passenger in the back.", 1, true) ~= nil, T.panel() and T.panel().text)
  T.emit("with", {from = "taxi", kind = "fare", n = 0}) T.wait(60) T.ok("out again", next(T.need("with")) == nil)
end)

street_case("towed off the road, never away", function()
  street({tyre = 4}) w.at[CAR].x = 1.0 atWindow() chat() T.till(4000, function() return state() == "none" end)
  local parked = T.get("parked") T.ok("it waits for the truck", parked and parked.tow == "wait", parked and tostring(parked.tow))
  w.inside[ME] = nil w.at[ME] = {x = -8, y = 0, z = 5} parked.at = -99999 T.need("tickParked")(vh.ticks()) T.wait(60)
  local a = last("service_ask") T.ok("City services is asked", a.kind == "tow" and a.id == "traffic-stop:tow" and a.from == "traffic-stop" and a.at.x == 1.0, tostring(a.kind))
  T.emit("service_state", {id = a.id, state = "coming"}) T.wait(60) T.ok("on the way: nothing moves yet", w.put == nil)
  T.emit("service_state", {id = a.id, state = "working"}) T.wait(60)
  T.ok("there: the car stands beside the road, next to where it was", w.put == CAR and w.at[CAR].x > 5 and w.at[CAR].x < 8 and w.at[CAR].y == 0, w.at[CAR].x)
  T.ok("the truck may go", last("service_done").id == a.id)
  T.ok("the mark stays", T.get("parked") ~= nil and w.marks == 1)
  street({tyre = 4}) w.at[CAR].x = 1.0 atWindow() chat() T.till(4000, function() return state() == "none" end)
  w.inside[ME] = nil w.at[ME] = {x = -8, y = 0, z = 5} parked = T.get("parked") parked.at = -99999 T.need("tickParked")(vh.ticks()) T.wait(60)
  T.emit("service_state", {id = "traffic-stop:tow", state = "none", text = "no"}) T.wait(60) T.need("tickParked")(vh.ticks())
  T.ok("no truck and you stand beside it: it stays", w.put == nil and T.get("parked").tow == "alone", tostring(T.get("parked").tow))
  w.at[ME] = {x = -8, y = 60, z = 5} T.need("tickParked")(vh.ticks()) T.ok("later, unseen, it is put aside", w.put == CAR and w.at[CAR].x > 5, w.at[CAR].x)
end)

street_case("an arrest with City services", function()
  local function taken(parts)
    street({parts = parts}) T.emit("record", {warrant = true, open = 1}) T.wait(60) atWindow() answer("polite", "come")
    T.till(3000, function() return T.sent("own_arrest") > 0 end) T.wait(60)
  end
  taken({["city-services"] = true})
  local a = last("own_arrest") T.ok("you get out, and it is asked for", w.inside[ME] == nil and a.from == "traffic-stop" and a.level == 1 and a.fine == 500 and a.ride == "part", tostring(a.fine))
  T.ok("the asker hears of the arrest after that", last("stop_state").result == "arrest" and paid() == 0, tostring(last("stop_state").result))
  T.emit("own_arrest_state", {state = "coming"}) T.wait(400) T.ok("their car comes, and he waits beside you", state() == "hand over" and a.officer ~= nil and a.lent == true, state())
  T.emit("own_arrest_state", {state = "led"}) T.wait(400) T.ok("the others have you: ours drives off", state() == "leave" or state() == "none", state())
  T.ok("your car stays, marked", T.get("parked") ~= nil and w.marks == 1)
  T.emit("own_arrest_state", {state = "station", place = "street"}) T.wait(100)
  T.ok("at the station: the fine", paid() == 500 and last("own_arrest_end").how == "fine" and last("offence").what == "an open warrant", "$" .. paid())
  T.ok("the warrant is served, and old fines with it", last("record_set").warrant == false and last("record_set").arrest == true)
  taken({["city-services"] = true, prison = true}) T.emit("own_arrest_state", {state = "station", place = "hall"}) T.wait(100)
  T.ok("with Prison its question", last("prison_offer").from == "traffic-stop" and last("prison_offer").fine == 500 and paid() == 0, tostring(last("prison_offer").fine))
  T.emit("prison_answer", {yes = true}) T.wait(60) T.ok("a sentence costs no money", last("own_arrest_end").how == "prison" and paid() == 0, "$" .. paid())
  taken({["city-services"] = true}) T.emit("own_arrest_state", {state = "refused", text = "no road is near you"}) T.wait(4000)
  T.ok("refused: a dark moment and the fine", paid() == 500 and w.dimmed ~= nil and w.dark == 0 and T.sent("own_arrest_end") == 0, "$" .. paid())
  taken({["city-services"] = true}) T.emit("own_arrest_state", {state = "over", how = "ran", text = "you ran"}) T.wait(60)
  T.ok("you ran out of an arrest: on your record, two stars, no fine", last("offence").key == "fled" and w.stars == 2 and paid() == 0, w.stars) w.stars = 0
  taken({["city-services"] = true}) T.mark() T.emit("own_arrest_state", {state = "over", how = "off", text = "you are down", down = true}) T.wait(60)
  T.ok("shot down on the way: they wait at the hospital, no fine here", T.sent("wanted_hurt") == 1 and last("wanted_hurt").died == true and paid() == 0, T.sent("wanted_hurt"))
  taken({["city-services"] = true}) T.get("scene").till = 0 T.wait(5000) T.ok("no word any more: the fine, and it is called off", paid() == 500 and T.sent("own_arrest_stop") == 1, "$" .. paid())
end)

street_case("an arrest without it, and no", function()
  street() T.emit("record", {warrant = true}) T.wait(60) atWindow() answer("polite", "come") T.wait(4500)
  T.ok("a dark moment, $500, you stay here", paid() == 500 and w.dimmed ~= nil and T.sent("own_arrest") == 0 and last("stop_state").result == "ticket", "$" .. paid())
  street() T.emit("record", {warrant = true}) T.wait(60) atWindow() answer("polite", "no") T.wait(300)
  T.ok("no: nine seconds to think about it", state() == "arrest" and w.inside[ME] == CAR and T.task("traffic-stop") ~= nil, state())
  w.speed[CAR] = 12.0 T.wait(400) T.ok("driving off then is driving off", last("stop_state").fled == true and last("offence").key == "fled", tostring(last("stop_state").result))
  street({locked = ME}) T.emit("record", {warrant = true}) T.wait(60) atWindow() answer("polite", "come") T.wait(300) T.get("stop").outAt = -99999 T.till(9000, function() return paid() > 0 end)
  T.ok("the door does not open: settled at the car", paid() == 500, "$" .. paid())
  street() T.toggle("Arrests", false) T.emit("record", {warrant = true}) T.wait(60) atWindow() chat() T.ok("switched off: a ticket and the car stays", last("stop_state").result == "ticket" and T.get("parked") ~= nil, tostring(last("stop_state").result))
  T.toggle("Arrests", true)
end)

street_case("money for nothing seen", function()
  street({dice = 1}) T.emit("record", {probation = 2}) T.wait(60) T.set("day", nil) T.need("today")().warned.speed = true
  atWindow("Test: stopped for speeding", 4) answer("polite")
  for _ = 1, 4 do local p = T.till(2000, T.panel) if not p then break end local has for _, o in ipairs(p.options) do has = has or o.id == "bribe" end if has then break end answer(ANY) end
  answer("bribe") T.ok("he takes it", T.till(2000, T.panel) ~= nil and T.get("stop").c.taken == true, tostring(T.get("stop").c.taken)) answer("bye")
  T.ok("$100 from the wallet, no entry", last("stop_state").result == "bribed" and paid() == 100 and T.sent("offence") == 0 and T.sent("bill") == 0, "$" .. paid())
  T.ok("nobody saw it", last("deed").what == "bribe" and last("deed").seen == "nobody", tostring(last("deed").what))
end)

street_case("without the money", function()
  street() T.purse(40, 1000) atWindow("Test: stopped for speeding") chat() T.wait(100)
  local cash, bank = T.purse() T.ok("the wallet first, then the account", cash == 0 and bank == 890, tostring(cash) .. " and " .. tostring(bank))
  street() T.purse(40, 0) atWindow("Test: stopped for speeding") chat() T.wait(100) T.ok("nothing left: what is there", T.purse() == 0 and last("stop_state").result == "ticket", T.purse())
end)

-- ---------------------------------------------------------------------------------------------------- by itself
street_case("a ticket of the one who is not played waits", function()
  street() T.toggle("Tickets can be objected to", true)
  local file = T.need("file") local who = file.who T.later(function() file.who = who file.turn() end)
  local name = "jason" file.who = function() return name end file.turn() file.tick()
  file.add{id = "p4", what = "speeding", fine = 150, points = 3}
  T.ok("a ticket waits for Jason", #file.list == 1 and file.list[1].state == "open", file.list[1] and file.list[1].state)
  name = "lucia" file.turn() T.wait(60)
  for _ = 1, 3 do w.minute = w.minute + 1440 T.wait(2100) file.tick() end
  T.ok("Lucia has none", #file.list == 0, #file.list)
  T.mark() name = "jason" file.turn() T.wait(2100) file.tick() T.wait(60)
  T.ok("three days as Lucia: Jason's ticket still waits, no points", file.list[1] and file.list[1].state == "open" and T.sent("points") == 0 and not T.told("nobody objected"), (file.list[1] and file.list[1].state or "none") .. ", " .. T.notices())
  w.minute = w.minute + 2 * 1440 T.wait(2100) file.tick() T.wait(60)
  T.ok("two days as Jason: now it stands", file.list[1].state == "over" and file.list[1].result == "late", file.list[1].state)
end)

street_case("general checks now and then", function()
  -- A check that came calls itself a visit (S.called), and for ten minutes nobody else comes. Before 2026-12-26 every "never" below
  -- passed for that reason alone, whatever it was meant to show: now each round begins as if nobody had come for a long time.
  local function fresh(more) street(more) long_ago() T.choose("General checks", 2) w.mille = 1 end
  local function round(more, mille) fresh(more) w.mille = mille or 1 T.need("perhaps")() T.wait(60) return T.get("stop") ~= nil end
  T.ok("seldom, when the time has come", round() and T.sent("uninvited") == 1, state())
  T.ok("and again, a round later: the round itself stands in nobody's way", round(), state())
  T.ok("most of the time nothing", not round(nil, 1000), state())
  T.ok("never in a mission", not round({mission = true}), state())
  T.ok("never as a passenger", not round({seat = {[ME] = 0}}), state())
  T.ok("never while you stand", not round({speed = {[CAR] = 0.0}}), state())
  fresh() T.set("lastEnd", vh.ticks()) T.need("perhaps")() T.ok("not soon after the last one", T.get("stop") == nil, state())
  fresh() T.emit("uninvited", {from = "friends"}) T.wait(60) T.need("perhaps")() T.ok("not when somebody else just came", T.get("stop") == nil, state())
  T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(60)
  T.ok("not in a storm: nobody stands at the roadside for papers", not round(), state())
  T.press("Test: a general check") T.wait(60) T.ok("what is asked for is still done in a storm", T.get("stop") ~= nil, state())
  T.toggle("No general checks in a storm", false) T.ok("the switch off: a storm changes nothing", round(), state())
  T.toggle("No general checks in a storm", true) T.ok("the switch on again: still no check", not round(), state())
  T.emit("storm_state", {state = "over", name = "storm", level = 2}) T.wait(60) T.ok("the storm is over: they stand there again", round(), state())
  T.choose("General checks", 1) street() long_ago() w.mille = 1 T.need("perhaps")() T.ok("switched off: never", T.get("stop") == nil, state())
  T.toggle("Checkpoints at the roadside", true) T.emit("player_spawned", {}) T.wait(60) long_ago() T.need("perhaps")()
  T.ok("checkpoints alone, when only they are on", T.get("stop") ~= nil and T.get("stop").u.post == true, state())
end)

street_case("a checkpoint", function()
  street() T.choose("The officer", 2) T.press("Test: a checkpoint ahead")
  T.ok("it is put up", to("ahead") and w.at[COPCAR].y > 180, state())
  local s = T.get("stop")
  T.ok("the car beside the lane, an officer at the edge", w.at[COPCAR].x > 3 and far(w.at[DRIVER], s.u.at) < 0.1 and w.fixed[COPCAR] == true, w.at[COPCAR].x)
  T.ok("nothing yet", not T.told("checkpoint ahead"), T.notices())
  w.at[CAR].y = s.u.at.y - 100 T.wait(400) T.ok("from 160 m you are told", T.told("a checkpoint ahead") and T.task("traffic-stop") ~= nil, T.notices())
  w.at[CAR].y = s.u.at.y - 6 halt() T.ok("you stop, he comes to your window", T.till(5000, T.panel) ~= nil and s.stood <= 0.9, state())
  chat() T.ok("a good journey, and they pack up", to("none") and T.sent("offence") == 0 and w.released[COPCAR] == true, state())
  street() T.press("Test: a checkpoint ahead") to("ahead") s = T.get("stop") w.at[CAR].y = s.u.at.y - 20 T.wait(400) w.at[CAR].y = s.u.at.y + 50 T.wait(400)
  T.ok("past it: one warning", T.told("that was a checkpoint") and state() == "ahead", T.notices()) s.left = 0.1 T.wait(600)
  T.ok("then it is on your record", s.result == "fled" and last("offence").what == "driving through a checkpoint" and w.stars == 0, T.notices())
  street() T.press("Test: a checkpoint ahead") to("ahead") s = T.get("stop") w.at[CAR].y = s.u.at.y - 90 T.wait(400) w.at[CAR].y = s.u.at.y - 160 T.wait(400)
  T.ok("turning round is no crime, but they saw it", state() == "none" and T.sent("offence") == 0 and T.need("today")().turned == true, T.notices())
end)

-- ---------------------------------------------------------------------------------------------------- what a second costs
-- Counted, not estimated: every question to the game, every look around, every write to the save (vh.store.set) and every event sent,
-- while nothing happens, while the patrol car is behind you, and while the officer stands at your window. The mod's own clocks run as in
-- the game (a look four times a second during a stop); a picture of this test is 50 ms long, 20 a second.
local function meter()
  local v, inner, stage = T.need("_ENV").vh, T.get("n"), T.get("n", "=stage")
  local c = {natives = 0, looks = 0, writes = 0, events = 0, names = {}}
  local function counted(k, fn) return function(a, ...) c[k] = c[k] + 1 if k == "natives" then c.names[a] = (c.names[a] or 0) + 1 end return fn(a, ...) end end
  T.set("n", counted("natives", inner)) T.set("n", counted("natives", stage), "=stage")
  T.later(function() T.set("n", inner) T.set("n", stage, "=stage") end)
  T.fakeVh("emit", counted("events", v.emit)) T.fakeVh("nearby_people", counted("looks", v.nearby_people)) T.fakeVh("nearby_vehicles", counted("looks", v.nearby_vehicles))
  local set = v.store.set v.store.set = counted("writes", set) T.later(function() v.store.set = set end)
  function c.run(seconds) c.natives, c.looks, c.writes, c.events, c.names = 0, 0, 0, 0, {} local from = vh.ticks()      -- by the clock: a picture of the game is not always 50 ms long
    repeat vh.wait(1) until vh.ticks() - from >= seconds * 1000 c.s = (vh.ticks() - from) / 1000 return c end
  function c.told(name)
    local most = {} for k, n in pairs(c.names) do most[#most + 1] = {k, n} end
    table.sort(most, function(a, b) return a[2] > b[2] or a[2] == b[2] and a[1] < b[1] end)
    for i = 1, math.min(#most, 6) do most[i] = string.format("%s %.0f", most[i][1]:match("::(.*)") or most[i][1], most[i][2] / c.s) end
    T.value("cost a second, " .. name, string.format("%.0f natives, %.1f looks around, %.1f writes to the save, %.1f events; most: %s", c.natives / c.s, c.looks / c.s, c.writes / c.s, c.events / c.s, table.concat(most, ", ", 1, math.min(#most, 6))))
  end
  return c
end
T.case("what a second costs", function()
  street()
  local v = T.need("_ENV").vh rawset(v, "every", nil) rawset(v, "wait", nil)      -- the clocks of the game, not the quick ones of the cases before
  local c = meter()
  c.run(6) c.told("you drive, nobody stops you")      -- longer than the slowest clock of the part, five seconds
  T.ok("nobody stops you: nothing is written to the save", c.writes == 0, c.writes .. " writes in six seconds")
  T.ok("and the game is asked less than ten times a second", c.natives / c.s <= 10, c.natives / c.s)
  T.press("Test: a general check")
  if not T.ok("the patrol car is behind you", to("signal", 9000), state()) then return end
  c.run(4) c.told("the patrol car is behind you")
  T.ok("still behind you when it was counted", state() == "signal", state())
  local idle = c.natives / c.s
  T.ok("behind you: under 120 questions a second (129 before 2026-12-26)", idle <= 120, idle)
  halt() T.till(9000, T.panel)
  if not T.ok("the officer stands at your window", state() == "talk" and T.panel() ~= nil, state()) then return end
  c.run(6) c.told("the officer stands at your window and waits for your answer")
  T.ok("he still waits", state() == "talk", state())
  T.ok("while he waits nothing is written to the save", c.writes == 0, c.writes .. " writes in six seconds")
  T.ok("at the window: under 128 questions a second (137 before)", c.natives / c.s <= 128, c.natives / c.s)
  T.value("natives a second behind you and at the window", string.format("%.0f and %.0f", idle, c.natives / c.s))
end)

-- ---------------------------------------------------------------------------------------------------- the real thing
T.case("a real stop", function()
  if T.rehearsal then return T.skip("a real patrol car", "only the game has one") end
  local function real(name, ...) return vh.native(name, ...) end
  local ped = real("PLAYER::PLAYER_PED_ID")
  local home, h = real("ENTITY::GET_ENTITY_COORDS", ped, true), real("ENTITY::GET_ENTITY_HEADING", ped)
  local road, way = vh.road_near(home)
  if not road or far(road, home) > 60 or vh.mission() ~= false then return T.skip("a real stop", "no road near you, or a mission") end
  local key = vh.find_model("stanierg2")
  way = math.rad(way or 0)
  local car = key and vh.spawn_vehicle(key, {x = road.x + math.cos(way) * 2.5, y = road.y + math.sin(way) * 2.5, z = road.z + 0.6}, way)
  if not car then return T.skip("a real stop", "the game made no car") end
  T.later(function()
    if T.get("stop") then T.need("finish")(T.get("stop"), "the test is over") end
    if real("PED::GET_VEHICLE_PED_IS_USING", ped, false) then real("PED::_WARP_PED_OUT_OF_VEHICLE", ped) end
    real("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = home.x, y = home.y, z = home.z}, false, false, false, 0.0)
    real("ENTITY::SET_ENTITY_HEADING", ped, h)
    vh.delete(car)
  end)
  real("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
  real("PED::SET_PED_INTO_VEHICLE", ped, car, -1)
  T.wait(1200)
  real("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
  real("TASK::TASK_VEHICLE_DRIVE_WANDER", ped, car, 12.0, 786603, false)      -- you drive along the road by yourself
  T.wait(4000)
  T.value("you drive, m/s", real("ENTITY::GET_ENTITY_SPEED", car))
  T.set("day", nil) T.choose("The officer", 2)
  T.press("Test: a general check")
  local s = T.get("stop")
  if not s then return T.game("a stop begins", false, T.notices()) end
  local seen, now, began = {}, "", vh.ticks()
  local halted
  local answers, asked = 0, 0
  while T.get("stop") == s and vh.ticks() - began < 160000 do
    if s.state ~= now then
      if now ~= "" then T.value("real stop: " .. now .. ", seconds", string.format("%.1f", (vh.ticks() - seen[now]) / 1000)) end
      now = s.state
      seen[now] = vh.ticks()
      T.wait(now == "walk" and 2500 or now == "leave" and 3000 or 700)
      if T.get("stop") == s then T.shot("traffic stop, " .. now) end
    end
    if now == "signal" and not halted then
      T.value("the patrol car behind you, m", string.format("%.0f", far(real("ENTITY::GET_ENTITY_COORDS", s.u.car, true), real("ENTITY::GET_ENTITY_COORDS", car, true))))
      halted = true
      real("TASK::CLEAR_PED_TASKS", ped, false, false)
      real("VEHICLE::BRING_VEHICLE_TO_HALT", car, 12.0, 6, false, false)
    end
    if s.step then asked = math.max(asked, s.step.no or 0) end
    if now == "talk" and (T.panel() or T.screen()) then
      if not seen.asked then seen.asked = true T.wait(600) T.shot("traffic stop, at the window") end
      if answerKindly() then answers = answers + 1 end
    end
    T.wait(200)
  end
  T.value("real stop: all of it, seconds", string.format("%.1f", (vh.ticks() - began) / 1000))
  local b = s.u.begin
  if b then T.value("it began, m behind you", string.format("%.0f", b.away)) T.value("found how", b.how) end
  T.game("it began on your half, its lane leads your way", b ~= nil and b.off < 73, b and string.format("%.0f degrees", b.off) or tostring(s.u.why))
  T.game("the patrol car comes up behind you", seen.signal ~= nil, now .. ", " .. T.says("The last one"))
  T.game("and stops there", seen.out ~= nil, now)
  T.game("the officer stands within 1.8 m of your window", s.stood ~= nil and s.stood <= 1.8, tostring(s.stood))
  T.game("and faces it", s.looks ~= nil and s.looks <= 30, tostring(s.looks))
  T.game("every question got its answer", asked > 0 and answers >= asked, answers .. " answers to " .. asked .. " questions")
  if seen.leave then T.value("the officers turned to go until it was over, seconds", string.format("%.1f", (vh.ticks() - seen.leave) / 1000)) end
  T.game("it comes to an end by itself", T.get("stop") == nil and seen.leave ~= nil, now .. ", " .. T.says("The last one"))
  T.look("the way to the window, the light, the way they drive off", "pictures: traffic stop")
end)

T.case("the talk as a window beside the officer", function()
  local function press(text) for _, i in ipairs((T.screen(T.screen(), ""))) do if i.text == text and i.on then i.on() T.wait(60) return true end end end
  street{window = true} w.parts.economy = true
  T.emit("economy", {papers = {licence = true, registered = true, insured = false}}) T.wait(20)
  T.fakeVh("native", native)                                  -- the window asks by itself whether the officer is still there: nobody of this test is in the real game
  T.ok("the first sentence is a window", atWindow({cause = {key = "speed", what = "speeding", fine = 150, grade = 1, pace = "90 kph where 72 is the limit"}}) and T.screen() ~= nil, T.screen())
  local s = T.get("stop") local page, words = T.screen(T.screen(), "") T.shot("traffic stop window")
  T.ok("who asks, how they are, and your papers", page.title == "Traffic stop" and page.person.name:find(s.officer.name, 1, true) and page.person.says == s.step.text and page[1].kind == "bar" and words:find("Your licence; valid", 1, true) and words:find("Car; no insurance", 1, true), words)
  T.ok("nothing is found before they have read them", not words:find("Not in order", 1, true), words)
  local n = #s.step.options local count = 0 for _, i in ipairs(page) do if i.on then count = count + 1 end end T.ok("every answer has its key", count == n, count .. " of " .. n)
  T.ok("the test itself can answer a window", answerKindly() == "polite") T.wait(60) T.ok("the answer counts", s.c.patience >= 60, s.c.patience)
  T.till(3000, function() return s.step and s.step.no == 2 and T.screen() end) page, words = T.screen(T.screen(), "")
  T.ok("what they found stands there", words:find("Not in order; no insurance", 1, true) ~= nil and words:find("speeding", 1, true) ~= nil, words)
  T.screen_close("closed") T.till(3000, function() return s.step and s.step.no == 3 and T.screen() end) T.ok("leaving it is saying nothing", s.step and s.step.no == 3 or state() ~= "talk", s.step and s.step.no)
  if state() == "talk" and T.screen() then T.screen_close("danger") T.ok("danger: the small panel asks on, nothing is answered", T.screen() == nil and T.panel() ~= nil and s.panel ~= nil, T.panel() and T.panel().text) T.answer(nil, "scene") T.wait(60) T.ok("a scene ends the stop, as before", state() ~= "talk", state()) end
end)

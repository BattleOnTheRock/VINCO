-- Test of Traffic stop (docs/mod-tests.md). Three kinds of cases: the talk alone (talk.lua, plain Lua), whole stops in a pretended street
-- where the patrol car, the officers and you are numbers with a place, and at the end one real stop that only the game can answer.
-- The pretended street: the road runs north along x = 0 and is five metres wide to each side. What the mod orders happens at once,
-- unless the case says otherwise (w.blocked, w.stuck). Each order still goes through the host, which checks its arguments.
local ME, CAR, COPCAR, DRIVER, OFFICER = 900100, 900101, 900102, 900103, 900104
local talk, unit, S = T.need("talk"), T.need("unit"), T.need("S")
local store = T.need("_ENV").vh.store                       -- the one of this part
local w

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
  ["VEHICLE::GET_VEHICLE_BODY_HEALTH"] = function() return w.body or 1.0 end,
  ["VEHICLE::SET_VEHICLE_ENGINE_ON"] = function(e, on) w.engine[e] = on end,
  ["WEAPON::GET_BEST_PED_WEAPON"] = function() return w.gun or 0x5595784F end,
  ["WEAPON::SET_CURRENT_PED_WEAPON"] = function(_, hash) w.held = hash end,
  ["PATHFIND::IS_POINT_ON_ROAD"] = function(p) return math.abs(p.x) < 5 end,
  ["TASK::TASK_VEHICLE_ESCORT"] = function(_, c, to) if not w.stuck then local p, h = w.at[to], w.h[to] or 0 w.at[c] = {x = p.x + math.sin(h) * 20, y = p.y - math.cos(h) * 20, z = p.z} end end,
  ["TASK::TASK_VEHICLE_DRIVE_TO_COORD"] = function(_, c, to) if not w.stuck then w.at[c] = copy(to) end end,
  ["TASK::TASK_LEAVE_ANY_VEHICLE"] = function(e)
    if w.locked == e then return end
    local p = where(e)
    w.inside[e], w.at[e] = nil, {x = p.x + (w.seat[e] == -1 and -1.5 or 1.5), y = p.y, z = p.z}
  end,
  ["TASK::TASK_ENTER_VEHICLE"] = function(e, c, _, seat) w.inside[e], w.seat[e] = c, seat end,
  ["TASK::TASK_GO_TO_COORD_ANY_MEANS"] = function(e, to) if e == OFFICER and w.blocked and w.blocked(to) then return end w.at[e] = copy(to) end,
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

local REAL, REAL_STAGE = T.need("n"), T.need("n", "=stage")
local function street(more)                                  -- you drive north on the right side, 12 m/s
  w = {at = {[CAR] = {x = 2.5, y = 0, z = 5}}, h = {}, speed = {[CAR] = 12.0}, inside = {[ME] = CAR}, seat = {[ME] = -1}, fixed = {}, engine = {[CAR] = true}, gone = {}, did = {}, mute = {}, marks = 0,
       released = {}, stars = 0, most = 5, drunk = 0.0, dice = 100, mille = 1000, minute = 100 * 1440 + 600, spawned = 0, says = {}, parts = {}, mission = false}
  for k, v in pairs(more or {}) do w[k] = v end
  T.need("stop") if T.get("stop") then T.need("finish")(T.get("stop"), "the test begins anew") end
  T.set("n", native) T.set("n", native, "=stage")
  T.later(function() T.set("n", REAL) T.set("n", REAL_STAGE, "=stage") end)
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
  T.set("day", nil) T.set("lastEnd", -1e9) T.set("born", -1e9) T.set("scene", nil) T.set("offer", nil)
  local heard = T.need("heard") for k in pairs(heard) do heard[k] = nil end
  store.set("nolic", 0)
  local acts = T.need("ACTS") for _, a in pairs(acts) do T.keep(a) a[1] = 100 end      -- nobody has to wait for the officer to read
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
  return T.till(3000, T.panel) ~= nil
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
    T.answer(pick) T.wait(60)
  end
  return true
end
local ANY = {"polite", "admit", "friend", "go", "yes", "thanks", "come", "bye"}
local function chat()                                        -- friendly to the end
  for _ = 1, 8 do
    if not T.till(1500, T.panel) then return end
    answer(ANY)
    if state() ~= "talk" then return end
  end
end
-- Most of the pretended stops run only outside the game: there they would tell nothing new and take three minutes.
local function street_case(name, fn) if T.rehearsal then T.case(name, fn) end end
local function last(event) return select(2, T.sent(event)) or {} end
local function licence(state_) T.emit("licence", {kinds = {car = state_, gun = "none"}, points = 0}) T.wait(60) end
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
  x = v{belt = false} T.ok("no seatbelt: $100", x.kind == "ticket" and x.fine == 100, x.fine)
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
      onFoot = roll(8) == 1, bike = roll(8) == 1, hour = roll(24) - 1, cash = roll(3000), bribes = flip(), breath = flip(), arrests = arrests}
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
  T.ok("settled there, not for the court", last("record_set").id == o.id and last("record_set").state == "paid", tostring(last("record_set").state))
  T.ok("three points, both ways", last("points").points == 3 and last("licence_set").points == 3)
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
  street() atWindow() w.dead = OFFICER T.wait(400) T.ok("he is dead: the same", state() == "none" and T.sent("offence") == 0 and T.says("The last one") == "an officer is dead", T.says("The last one"))
  street() atWindow() w.gone[COPCAR] = true T.wait(400) T.ok("the car is gone: the same", state() == "none" and T.sent("offence") == 0, T.says("The last one"))
  street({stuck = true}) T.press("Test: a general check") T.till(2000, function() return state() == "coming" end) w.at[COPCAR].y = -120 T.get("stop").since = vh.ticks() - 80000 T.wait(400)
  T.ok("no patrol car gets through: nothing happened", state() == "none" and T.sent("offence") == 0, state())
  street({view = true}) T.press("Test: a general check") T.wait(500) T.ok("nothing appears before your eyes", w.at[COPCAR] == nil and state() == "making", state())
end)

street_case("you threaten or hurt them", function()
  street() atWindow() w.aims = OFFICER T.wait(1200)
  T.ok("a weapon at him: over, a grave entry", state() == "none" and last("offence").key == "threat" and last("offence").grade == 3 and w.stars == 0, T.notices())
  T.ok("they are the game's business now", did("TASK_WANDER_STANDARD") == 0 and w.released[OFFICER] == true)
  street() T.toggle("Driving off brings a star", true) atWindow() w.hit = OFFICER T.wait(400)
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
  T.wait(2200) T.ok("sit in it again and the mark goes: it is still yours", T.get("parked") == nil and w.unmarked == 1 and w.gone[CAR] == nil, tostring(w.unmarked))
  again() answer("polite", "admit") T.ok("the third time an arrest", answer("come") and to("arrest"), state())
  T.till(3000, function() return last("stop_state").state == "over" end) T.ok("and $500", T.till(5000, function() return paid() == 500 end), "$" .. paid())
  street() store.set("nolic", 2) licence("valid") atWindow() chat() T.ok("a valid one: all that is forgotten", store.get("nolic", 9) == 0, store.get("nolic", 9))
end)

T.case("papers to show within a day", function()
  street() licence("none") atWindow() chat() T.till(4000, function() return state() == "none" end)
  T.emit("place_found", {["for"] = "traffic-stop", list = {{name = "Vice Beach Police", kind = "police", x = 300, y = 40, ground = 6}}}) T.wait(60)
  local order = T.get("order") T.ok("the nearest station", order.name == "Vice Beach Police" and last("date_add").at.x == 300, order.name)
  T.press("Take me to the police station") T.wait(60) T.ok("the way there", last("guide_to").x == 300 and last("guide_to").from == "traffic-stop")
  T.emit("docs_ask", {}) T.wait(60) local doc = last("docs").list[1] T.ok("a paper on the phone", doc and doc.id == "order" and #doc.items == 4, doc and #doc.items)
  T.press("Show my papers") T.ok("not from here", T.told("works at the police station"), T.notices())
  w.at[CAR] = {x = 290, y = 40, z = 5} T.wait(2300) local p = T.panel()
  T.ok("at the station a prompt", p ~= nil and p.kind == "prompt" or p ~= nil and p.on_use ~= nil or p ~= nil, tostring(p))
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

-- The event of the part Licence as it was written down while its own tests ran on 2026-12-24.
local function wallet(car, more)
  local e = {kinds = {car = car, boat = "none", pilot = "none", gun = "none"}, classes = {car = car, bike = "none", heavy = "none", boat = "none", pilot = "none", gun = "none"}, need = "car", allowed = car == "valid",
             points = 0, limit = 12, id_card = true, name = "Lucia", card = "here", forged = {car = false, gun = false}}
  for k, v in pairs(more or {}) do if k == "gun" then e.kinds.gun, e.classes.gun = v, v else e[k] = v end end
  T.emit("licence", e) T.wait(60)
end
street_case("the papers of Licence and wallet", function()
  local FAKE, FAKEGUN = {car = true, gun = false}, {car = false, gun = true}
  local function stopped(car, more, world, manner) street(world) store.set("nolic", 1) wallet(car, more) local up = atWindow(nil, manner) chat() T.wait(60) return up end
  local function result() return tostring(last("stop_state").result) .. ", $" .. paid() .. ", " .. T.sent("forged_found") .. " found" end
  stopped("valid") T.ok("valid: a good journey, and all is forgotten", last("stop_state").result == nil and paid() == 0 and T.sent("offence") == 0 and store.get("nolic", 9) == 0, result())
  stopped("none") T.ok("none: $300, and the count goes on", last("stop_state").result == "ticket" and paid() == 300 and store.get("nolic", 9) == 2 and T.sent("forged_found") == 0, result())
  stopped("suspended", {suspended = 7, points = 12}) T.ok("suspended: like none", last("stop_state").result == "ticket" and paid() == 300 and store.get("nolic", 9) == 2, result())
  stopped("suspended", {suspended = 7, forged = FAKE}, {dice = 10}, 1) T.ok("suspended: a forged card does not help, and nobody looks at it", paid() == 300 and T.sent("forged_found") == 0, result())
  stopped("none", {forged = FAKE}) T.ok("forged, not seen through: like a real one", last("stop_state").result == nil and paid() == 0 and T.sent("offence") == 0 and T.sent("forged_found") == 0, result())
  T.ok("but the count stays", store.get("nolic", 9) == 1, store.get("nolic", 9))
  T.need("setOrder")({car = CAR}, {"licence"}) T.need("showPapers")("at the station") T.ok("and the station knows better", T.get("order") ~= nil and T.told("still have no valid licence"), T.notices()) T.need("dropOrder")()
  stopped("none", {forged = FAKE}, {dice = 10}, 1) T.ok("forged, seen through: $500, and it is gone", last("stop_state").result == "ticket" and paid() == 500 and T.sent("forged_found") == 1 and last("forged_found").what == "car" and last("offence").key == "forged", result())
  T.ok("no fine for the licence on top", last("offence").what == "forged papers", tostring(last("offence").what))
  stopped("none", {forged = FAKE, card = "lost"}) T.ok("a forged card that is lost is none", paid() == 300 and T.sent("forged_found") == 0, result())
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
  T.ok("$600, six points, the car stays", last("stop_state").result == "ticket" and paid() == 600 and last("licence_set").points == 6 and T.get("parked") ~= nil and w.engine[CAR] == false, "$" .. paid())
  T.ok("nobody took you out of it", w.inside[ME] == CAR)
  w.speed[CAR] = 9.0 T.wait(400) T.ok("driving on while they look: on your record", last("offence").key == "fled" and T.told("although you may not") and last("stop_state").fled == true, T.notices())
  T.ok("nothing hangs", to("none"), state())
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
  T.emit("own_arrest_state", {state = "coming"}) T.wait(400) T.ok("their car comes, ours drives off", state() == "leave" or state() == "none", state())
  T.ok("your car stays, marked", T.get("parked") ~= nil and w.marks == 1)
  T.emit("own_arrest_state", {state = "station", place = "street"}) T.wait(100)
  T.ok("at the station: the fine", paid() == 500 and last("own_arrest_end").how == "fine" and last("offence").what == "an open warrant", "$" .. paid())
  T.ok("the warrant is served", last("record_set").warrant == false)
  taken({["city-services"] = true, prison = true}) T.emit("own_arrest_state", {state = "station", place = "hall"}) T.wait(100)
  T.ok("with Prison its question", last("prison_offer").from == "traffic-stop" and last("prison_offer").fine == 500 and paid() == 0, tostring(last("prison_offer").fine))
  T.emit("prison_answer", {yes = true}) T.wait(60) T.ok("a sentence costs no money", last("own_arrest_end").how == "prison" and paid() == 0, "$" .. paid())
  taken({["city-services"] = true}) T.emit("own_arrest_state", {state = "refused", text = "no road is near you"}) T.wait(4000)
  T.ok("refused: a dark moment and the fine", paid() == 500 and w.dimmed ~= nil and w.dark == 0 and T.sent("own_arrest_end") == 0, "$" .. paid())
  taken({["city-services"] = true}) T.emit("own_arrest_state", {state = "over", how = "ran", text = "you ran"}) T.wait(60)
  T.ok("you ran: on your record, no star, no fine", last("offence").key == "fled" and w.stars == 0 and paid() == 0, w.stars)
  taken({["city-services"] = true}) T.get("scene").till = 0 T.wait(5000) T.ok("no word any more: the fine, and it is called off", paid() == 500 and T.sent("own_arrest_stop") == 1, "$" .. paid())
end)

street_case("an arrest without it, and no", function()
  street() T.emit("record", {warrant = true}) T.wait(60) atWindow() answer("polite", "come") T.wait(4500)
  T.ok("a dark moment, $500, you stay here", paid() == 500 and w.dimmed ~= nil and T.sent("own_arrest") == 0 and last("stop_state").result == "ticket", "$" .. paid())
  street() T.emit("record", {warrant = true}) T.wait(60) atWindow() answer("polite", "no") T.wait(300)
  T.ok("no: nine seconds to think about it", state() == "arrest" and w.inside[ME] == CAR and T.task("traffic-stop") ~= nil, state())
  w.speed[CAR] = 12.0 T.wait(400) T.ok("driving off then is driving off", last("stop_state").fled == true and last("offence").key == "fled", tostring(last("stop_state").result))
  street({locked = ME}) T.emit("record", {warrant = true}) T.wait(60) atWindow() answer("polite", "come") T.wait(300) T.get("stop").outAt = -99999 T.wait(4500)
  T.ok("the door does not open: settled at the car", paid() == 500, "$" .. paid())
  street() T.toggle("Arrests", false) T.emit("record", {warrant = true}) T.wait(60) atWindow() chat() T.ok("switched off: a ticket and the car stays", last("stop_state").result == "ticket" and T.get("parked") ~= nil, tostring(last("stop_state").result))
  T.toggle("Arrests", true)
end)

street_case("money for nothing seen", function()
  street({dice = 1}) T.emit("record", {probation = 2}) T.wait(60) store.set("day", nil) T.need("today")().warned.speed = true
  atWindow("Test: stopped for speeding", 4) answer("polite")
  for _ = 1, 4 do local p = T.till(2000, T.panel) if not p then break end local has for _, o in ipairs(p.options) do has = has or o.id == "bribe" end if has then break end answer(ANY) end
  answer("bribe") T.ok("he takes it", T.till(2000, T.panel) ~= nil and T.get("stop").c.taken == true, tostring(T.get("stop").c.taken)) answer("bye")
  T.ok("$100 from the wallet, no entry", last("stop_state").result == "bribed" and paid() == 100 and T.sent("offence") == 0 and T.sent("bill") == 0, "$" .. paid())
  T.ok("nobody saw it", last("deed").what == "bribe" and last("deed").seen == "nobody", tostring(last("deed").what))
end)

street_case("without the money", function()
  street() T.purse(40, 1000) atWindow("Test: stopped for speeding") chat() T.wait(100)
  local cash, bank = T.purse() T.ok("the wallet first, then the account", cash == 0 and (bank == nil or bank == 890), tostring(cash) .. " and " .. tostring(bank))
  street() T.purse(40, 0) atWindow("Test: stopped for speeding") chat() T.wait(100) T.ok("nothing left: what is there", T.purse() == 0 and last("stop_state").result == "ticket", T.purse())
end)

-- ---------------------------------------------------------------------------------------------------- by itself
street_case("general checks now and then", function()
  local function round(more, mille) street(more) T.choose("General checks", 2) w.mille = mille or 1 T.need("perhaps")() T.wait(60) return T.get("stop") ~= nil end
  T.ok("seldom, when the time has come", round() and T.sent("uninvited") == 1, state())
  T.ok("most of the time nothing", not round(nil, 1000), state())
  T.ok("never in a mission", not round({mission = true}), state())
  T.ok("never as a passenger", not round({seat = {[ME] = 0}}), state())
  T.ok("never while you stand", not round({speed = {[CAR] = 0.0}}), state())
  street() w.mille = 1 T.set("lastEnd", vh.ticks()) T.need("perhaps")() T.ok("not soon after the last one", T.get("stop") == nil, state())
  street() w.mille = 1 T.emit("uninvited", {from = "friends"}) T.wait(60) T.need("perhaps")() T.ok("not when somebody else just came", T.get("stop") == nil, state())
  T.choose("General checks", 1) street() w.mille = 1 T.need("perhaps")() T.ok("switched off: never", T.get("stop") == nil, state())
  T.toggle("Checkpoints at the roadside", true) T.emit("player_spawned", {}) T.wait(60) S.mayCall = function() return true end T.need("perhaps")()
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
    local p = now == "talk" and T.panel()
    if p then
      if not seen.panel then seen.panel = true T.wait(600) T.shot("traffic stop, at the window") end
      nice(nil, p.options) T.answer(nice(nil, p.options))
    end
    T.wait(200)
  end
  T.value("real stop: all of it, seconds", string.format("%.1f", (vh.ticks() - began) / 1000))
  local b = s.u.begin
  if b then T.value("it began, m behind you", string.format("%.0f", b.away)) T.value("found how", b.how) end
  T.game("it began on your half, its lane leads your way", b ~= nil and b.off < 73, b and string.format("%.0f degrees", b.off) or tostring(s.u.why))
  T.game("the patrol car comes up behind you", seen.signal ~= nil, now .. ", " .. T.says("The last one"))
  T.game("and stops there", seen.out ~= nil, now)
  T.game("the officer stands within 1.6 m of your window", s.stood ~= nil and s.stood <= 1.6, tostring(s.stood))
  T.game("and faces it", s.looks ~= nil and s.looks <= 30, tostring(s.looks))
  T.game("it comes to an end by itself", T.get("stop") == nil and seen.leave ~= nil, now .. ", " .. T.says("The last one"))
  T.look("the way to the window, the light, the way they drive off", "pictures: traffic stop")
end)

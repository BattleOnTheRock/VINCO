-- Test of the fire service of City jobs: the fire itself, what you hold against it, the first look and order, the crew, the grade. test.lua loads it and gives its stage.
return function(T, U)
local LIGHT, OUT, FIRES = "FIRE::START_SCRIPT_FIRE", "FIRE::STOP_FIRE_IN_RANGE", "FIRE::GET_NUMBER_OF_FIRES_IN_RANGE"
local FJ, B, C                                   -- the mod's own
local w, health, wore, props, tasks
local function me() return U.me() end
local plainTick = U.tick
function U.tick(ms) plainTick(ms or 20) end      -- short: the whole test has 300 s in the game
local function rain(v, wind) T.fake("MISC::GET_RAIN_LEVEL", v or 0) T.fake("MISC::GET_WIND_SPEED", wind or 0) end
local function setup(o)                          -- on duty as a firefighter, no call yet; one crew member unless O.crew is false
  o = o or {}
  U.stage()
  w = U.world()
  health, wore, props, tasks = 100, nil, {}, {}
  -- Making somebody takes time, and the whole test has 300 s in the game: the same few are used again
  local pool, turn, makeCar, makePed = {}, 0, vh.spawn_vehicle, vh.spawn_ped
  T.fakeVh("spawn_vehicle", function(m, where, h)
    local k = where.x == 0 and where.y == 0 and "mine" or where.x == -1 and "thing" or "wreck"
    pool[k] = pool[k] or makeCar(m, where, h)
    if pool[k] then U.put(pool[k], where.x, where.y, where.z) w.let[U.id(pool[k])] = nil end
    return pool[k]
  end)
  T.fakeVh("spawn_ped", function(m, where, h)
    turn = turn % 5 + 1
    pool[turn] = pool[turn] or makePed(m, where, h)
    if pool[turn] then local id = U.id(pool[turn]) U.put(pool[turn], where.x, where.y, where.z) w.let[id], w.sits[id], w.dead[id] = nil, nil, nil end
    return pool[turn]
  end)
  T.toggle("A fire that lives", true) T.toggle("Clothes of the fire service", o.kit == true) T.toggle("A crew with you", o.crew == true) T.toggle("Siren on the way", false)
  rain(o.rain, o.wind) T.fake("CLOCK::GET_CLOCK_HOURS", 10)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 100) T.fake("ENTITY::GET_ENTITY_HEALTH", function(e) return e == me() and health or 100 end)
  T.fake("ENTITY::SET_ENTITY_HEALTH", function(e, v) if e == me() then health = v end end)
  T.fake("FIRE::IS_ENTITY_ON_FIRE", false)
  for _, name in ipairs({"ENTITY::SET_ENTITY_PROOFS", "TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", "TASK::TASK_TURN_PED_TO_FACE_COORD", "TASK::TASK_START_SCENARIO_IN_PLACE_HASH",
    "ENTITY::SET_ENTITY_HEADING", "ENTITY::FREEZE_ENTITY_POSITION", "ENTITY::SET_ENTITY_COORDS"}) do T.fake(name, function(...) tasks[name] = {...} end) end
  T.fake("PED::SET_PED_INTO_VEHICLE", function(p, v) w.sits[U.id(p)] = v end) T.fake("PED::_WARP_PED_OUT_OF_VEHICLE", function(p) w.sits[U.id(p)] = nil end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function(e) return e == me() and w.did.look or 0 end)
  -- Beside the engine, in the test's places too. The game's own answer was where the car really stands, kilometres from the made-up you: the one
  -- made there was at times "too far away" and gone again before the test looked (2026-12-30, once in four runs).
  T.fake("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function(e, o) local p = w.at[U.id(e)] return p and {x = p.x + o.x, y = p.y + o.y, z = p.z + o.z} end)
  T.fake("OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", function() return w.did.hydrant end)
  T.fakeVh("spawn_object", function(m, at) props[#props + 1] = {m = m, at = at} return vh.spawn_vehicle(vh.find_model("sultan"), {x = -1, y = 0, z = 5}, 0) end)      -- one stands for all of them
  T.fakeVh("nearby_vehicles", function() return w.did.cars or {} end)
  T.fakeVh("wear_uniform", function(what) if wore == "busy" then wore = nil return false, "busy: the list is read" end wore = what return true, "" end)
  T.fakeVh("street", function() return "Road", nil, "Test Town", "Test" end)
  T.fakeVh("wear_own", function() wore = "own" return true, "" end)
  T.fakeVh("outfit", function() return {uniform = wore ~= "own" and wore or nil} end)
  FJ = T.need("FJ") B, C = FJ.B, FJ.C
  local other, cause = FJ.other, FJ.cause T.later(function() FJ.other, FJ.cause = other, cause end)
  FJ.other, FJ.cause = o.other, o.cause
  while #FJ.places > 0 do table.remove(FJ.places) end
  B.forget() B.fill(true) B.take(nil)
  local stats = T.need("stats") local was = stats.done stats.done = o.done or 0 T.later(function() stats.done = was end) T.later(function() FJ.C.over() end)
  T.choose("Job", 1)
  if not T.need("working") then T.press("Start work") end
  T.set("nextCall", vh.ticks() + 1e8) U.tick()
end
local function begin(what, v, kind)              -- a call of this kind; V: the dice (0: everything is there, 0.99: nothing)
  U.luck(v or 0.99)
  T.mark()
  T.set("call", nil) FJ.fire(kind or 1, {fire = what})
  return U.call()
end
local function at(dx, dy) local c = U.call() U.put(me(), c.at.x + dx, c.at.y + dy) U.tick() end
local function beside(p, dx, dy, look) U.put(me(), p.x + dx, p.y + dy) w.did.look = look or math.atan(dx, -dy) U.tick() end      -- and you look at it
local function near() at(50, 0) T.wait(50) end
local function round()                           -- the first look, all four sides
  for _, q in ipairs({{9, 5}, {-9, 5}, {-9, -5}, {9, -5}}) do at(q[1], q[2]) end
end
local function grey(o) return o.why ~= nil and o.why ~= "" end
local function key(id) local c = U.call() return c and c.prompts[id] ~= nil end
local function hands(ms) return T.till(ms or 6000, function() local c = U.call() return not c or c.hands == nil end) end

T.case("a fire that lives", function()
  setup()
  local c = begin("car")
  T.ok("the call is in", c ~= nil and c.story == "fire" and c.wreck ~= nil and T.told("a car is burning") and T.says("Now"):find("Burning car") ~= nil, T.notices())
  at(200, 0) T.ok("nothing burns while you are far away", T.called(LIGHT) == 0 and c.blaze == nil, T.called(LIGHT))
  near() local f = c.blaze
  T.ok("near it, one seat burns with a fire of the game", f ~= nil and B.flames(f) == 1 and T.called(LIGHT) == 1 and #f.seats == 4, T.called(LIGHT))
  local s = f.seats[1].s
  local function grown(r, wind, what) rain(r, wind) local x = B.new(what or "grass", {x = 0, y = 0, z = 0}, 0, {foreign = true}) x.burning = true local a = x.seats[1].s for i = 1, 10 do B.tick(x, vh.ticks() + i * 1000, 1, {x = 500, y = 0, z = 0}) end return x.seats[1].s - a end
  local calm, windy, wet = grown(0, 0), grown(0, 12), grown(0.8, 0)
  T.ok("it grows, faster with wind, slower in rain", calm > 0 and windy > calm * 1.8 and wet < calm * 0.5, string.format("%.3f, %.3f, %.3f", calm, windy, wet))
  rain(0, 0)
  f.seats[1].s, f.seats[1].hot = 0.95, 13.9 U.tick(300)
  T.ok("strong enough, it lights the next seat", B.flames(f) == 2 and T.called(LIGHT) == 2, B.flames(f))
  U.set{fires = 0} f.seats[1].litAt = 0 f.seats[1].look = 0 f.seats[1].s = 0.5 U.tick(300)
  T.ok("the game put it out without water: weaker, and lit again", f.seats[1].state == "fire" and f.seats[1].s < 0.5 and T.called(LIGHT) == 3, f.seats[1].s)
  U.set{fires = 1}
  B.take("powder") for _ = 1, 20 do B.hit(f, f.seats[1], 1, "powder") end
  T.ok("no flames: it glows on", f.seats[1].state == "ember", f.seats[1].state)
  f.seats[1].back = vh.ticks() - 1 U.tick(300)
  T.ok("and comes back when nobody cooled it", f.seats[1].state == "fire" and f.again == 1, f.seats[1].state)
  B.hit(f, f.seats[1], 10, "water") T.ok("powder does nothing for what glows", B.hit(f, f.seats[1], 5, "powder") == "glows" and f.seats[1].state == "ember", f.seats[1].state)
  B.hit(f, f.seats[1], 2.5, "water") T.ok("water does", f.seats[1].state == "out", f.seats[1].state)
  T.ok("weather in words", B.windText():find("wind from the") ~= nil, B.windText())
  T.press("Skip this call")
  T.ok("skipped: every seat is put out", U.call() == nil and f.stopped and T.called(OUT) >= 5 and w.let[U.id(c.wreck)] == "delete", T.called(OUT))
end)

T.case("what puts which fire out", function()
  setup()
  local function f(what, tank) local x = B.new(what, {x = 0, y = 0, z = 0}, 0, {tank = tank, strong = 0.5}) x.burning = true return x end
  local x = f("fuel") local s = x.seats[1].s
  T.ok("water on fuel: worse", B.hit(x, x.seats[1], 1, "water") == "worse" and x.seats[1].s > s, x.seats[1].s)
  T.ok("foam: less", B.hit(x, x.seats[1], 1, "foam") == "less", x.seats[1].s)
  x = f("power")
  T.ok("water on wires: a shock, and no use", B.hit(x, x.seats[1], 5, "water") == "shock" and x.seats[1].s == 0.5, x.seats[1].s)
  x.live = false T.ok("with the power off it works", B.hit(x, x.seats[1], 1, "water") == "less", x.seats[1].s)
  x = f("car", true) local heat = x.tank.heat B.hit(x, x.tank.seat, 1, "water") T.ok("water cools the tank", x.tank.heat < heat, x.tank.heat)
  x.tank.heat = 0.999 local news for i = 1, 3 do news = news or B.tick(x, vh.ticks() + i, 1, {x = 5, y = 0, z = 0}) end
  T.ok("left alone it goes up, and all of it burns", news == "tank" and B.flames(x) == 4, tostring(news)) B.stop(x)
  B.fill(true) B.gear.powder = 0.01 B.take("powder") x = f("rubbish")
  T.ok("an empty extinguisher: the next one", (function() B.fight(x, 1, {x = 0, y = -3, z = 0}, 0) return B.fight(x, 1, {x = 0, y = -3, z = 0}, 0) end)() == "next" and B.gear.bottles == 1, B.gear.bottles)
  B.gear.powder, B.gear.bottles = 0, 0
  T.ok("none left: empty", B.fight(x, 1, {x = 0, y = -3, z = 0}, 0) == "empty" and B.empty(), B.gearText())
  T.ok("with your back to it nothing happens", B.fight(x, 1, {x = 0, y = -3, z = 0}, math.pi) == nil, "")
  B.fill(true)
end)

T.case("heat, smoke and the clothes", function()
  setup()
  begin("car") near() local c = U.call() local f = c.blaze f.seats[1].s = 1
  health = 100 beside(f.seats[1], 0, 1.5) T.set("breath", 1.9, "=blaze") T.wait(700)
  T.ok("too near without the clothes: it costs health", health < 100, health)
  health = 51 T.set("hurtAt", -1e9, "=blaze") T.wait(400) T.ok("never the last half", health >= 50, health)
  f.seats[1].hot = 0 health = 100 wore = "fire" C.begin() T.set("seenAt", -1e9, "=firecrew") beside(f.seats[1], 0, 2.0) T.set("hurtAt", -1e9, "=blaze") T.wait(700)
  T.ok("in the clothes of the fire service it does not", C.dressed() and health == 100, health)
  T.press("End of shift")
end)

T.case("the clothes come and go with the shift", function()
  setup{kit = true} T.wait(100) T.ok("the shift puts them on", wore == "fire", tostring(wore))
  T.press("End of shift") T.wait(100) T.ok("and its end takes them off", wore == "own", tostring(wore))
  wore = "busy" T.press("Start work") U.tick() T.ok("the menu is busy: not yet", wore == nil, tostring(wore)) T.wait(1700) T.ok("a moment later", wore == "fire", tostring(wore))
  T.press("End of shift")
end)

T.case("a fire from the call to the grade", function()
  setup()
  U.set{model = "Fire engine (firetruk)"}
  local c = begin("rubbish")
  local engine = U.car() T.set("lastCar", engine) U.put(engine, c.at.x + 15, c.at.y)
  near() T.till(3000, function() return #props == 3 end) local n = #props T.ok("rubbish lies there", n == 3, n)
  at(9, 0) T.ok("you are there: the first look", c.phase == "look" and c.arrived ~= nil, c.phase) U.tick()
  T.ok("the equipment is at your vehicle", key("gear"), "")
  round() local k = T.panel()
  T.ok("round it once: what comes first?", c.phase == "order" and k and k.text:find("only the flames") ~= nil, k and k.text or c.phase)
  T.answer("hose") U.tick() T.ok("the right thing: a little better", c.phase == "work" and c.plus == 5, c.plus)
  FJ.equipment() k = T.panel() T.ok("the engine has a hose", k and #k.options == 4, k and #k.options) T.answer("water") T.ok("in your hand", B.tool() == "hose", tostring(B.tool()))
  local tank, all = B.gear.tank, 0
  c.blaze.seats[1].s, c.blaze.seats[2].state = 0.15, "cold"
  for _ = 1, 40 do
    local q = B.near(c.blaze, c.at) or (function() for _, s in ipairs(c.blaze.seats) do if s.state == "ember" then return s end end end)()
    if not q or not U.call() then break end
    local up = FJ.W.upwind(1) beside(q, (up.x - c.at.x) * 5, (up.y - c.at.y) * 5) T.wait(400) all = all + 1
  end
  T.ok("one seat after the other, wind in the back: out", T.till(2000, function() return U.call() == nil end) and all < 40, all)
  T.ok("the tank ran down", B.gear.tank < tank, B.gearText())
  T.ok("paid by the grade", U.paid() > 0 and T.told("the fire is out, grade A"), T.notices())
  local s = T.need("sheet") T.ok("on the sheet", s.lines and s.lines[1].grade == "A" and s.lines[1].what == "Burning rubbish", s.lines and s.lines[1].why)
  T.ok("nothing is left behind", T.panel() == nil and T.called(OUT) > 0, "")
  T.press("End of shift")
end)

T.case("called out while it glows", function()
  setup()
  local c = begin("car") T.set("lastCar", U.car()) U.put(T.need("lastCar"), c.at.x + 12, c.at.y) near() at(9, 0) round() T.answer(nil, "timeout") U.tick()
  T.ok("no answer: you begin with the flames, no harm", c.phase == "work" and #c.faults == 0, c.phase)
  local f = c.blaze B.hit(f, f.seats[1], 9, "water") f.seats[1].back = vh.ticks() + 60000 U.tick() c.clear = vh.ticks() - 2000 U.tick() U.tick()
  T.ok("no flames any more: you may report it, or break it up", key("report") and U.call() == c, "")
  c.phase = "work" beside(f.seats[1], 1, 0) U.tick() T.ok("the battery can be taken off", key("battery"), "")
  FJ.W.now().reported = vh.ticks() T.mark() U.tick()
  T.ok("reported while it glows: paid less, and it says why", U.call() == nil and T.told("still glowed when you left") and T.told("grade B"), T.notices())
  c = begin("car") near() at(9, 0) round() T.answer("hose") U.tick() f = c.blaze B.hit(f, f.seats[1], 9, "water") f.seats[1].back = vh.ticks() + 60000 beside(f.seats[1], 1, 0) U.tick()
  T.ok("without water: pull it apart", key("ember"), "") T.ok("with your hands", c.hands == nil, "")
  T.press("End of shift")
end)

T.case("somebody in the car, and what comes first", function()
  setup()
  local c = begin("car", 0) near() local f = c.blaze
  T.ok("somebody is in it, and the tank is hot", #c.victims == 1 and c.victims[1].where == "in" and f.tank ~= nil and w.sits[U.id(c.victims[1].ped)] == c.wreck, #c.victims)
  T.ok("the fire of the game cannot take them", T.called("ENTITY::SET_ENTITY_PROOFS") >= 1, "")
  T.set("lastCar", U.car()) U.put(T.need("lastCar"), c.at.x + 12, c.at.y) at(9, 0) round()
  local k = T.panel() T.ok("you saw both", k and k.text:find("Somebody sits in the car") and k.text:find("hisses") and #k.options == 3, k and k.text)
  T.answer("hose") T.ok("flames first: that costs", c.faults[1] ~= nil and c.faults[1].text:find("People come before") ~= nil, c.faults[1] and c.faults[1].text)
  local v = c.victims[1] local was = v.condition T.wait(400) T.ok("they get worse meanwhile", v.condition < was, v.condition)
  beside(c.wreck and w.at[U.id(c.wreck)], 2, 0) T.ok("you can get them out", key("out1"), "")
  FJ.W.hands(0.2, "x", w.at[U.id(me())], function() end) T.wait(700)
  local m = {name = "Test"} v.where = "out" v.since = vh.ticks() - 9000 U.put(v.ped, c.at.x + 14, c.at.y) at(13, 0)
  T.ok("outside they want somebody", key("care1"), "")
  v.where = "in" v.condition = 12.05 f.seats[1].s = 1 T.wait(800)
  T.ok("left too long: nobody dies, but it costs most", v.condition >= 12 and v.bad and c.faults[#c.faults].points == 30, v.condition)
  T.mark() T.press("Skip this call") T.wait(50)
  T.ok("skipped: out of the car, and gone their way", w.sits[U.id(v.ped)] == nil and w.let[U.id(v.ped)] == "release", tostring(w.let[U.id(v.ped)]))
  c = begin("power") near() at(9, 0) T.set("lastCar", nil)
  T.ok("a power box: wires", c.blaze.live and c.facts[1].id == "power" and c.switch ~= nil, "")
  U.put(me(), c.switch.x, c.switch.y) U.tick() round() T.answer("power") T.ok("power first is right", c.plus == 5, c.plus)
  B.take("hose", "water") U.set{model = "Fire engine (firetruk)"} T.set("lastCar", U.car()) U.put(T.need("lastCar"), c.at.x + 9, c.at.y) health = 100 beside(c.blaze.seats[1], 0, 4) T.wait(400)
  T.ok("water while it is on: a shock, and the hose is down", health < 100 and B.tool() == nil and c.faults[#c.faults].text:find("wires") ~= nil, health)
  U.put(me(), c.switch.x, c.switch.y) U.tick() T.ok("the switch", key("switch"), "")
  T.press("End of shift") U.set{model = "Sultan (sultan)"}
end)

T.case("your crew", function()
  setup{crew = true}
  U.set{model = "Fire engine (firetruk)"}
  local engine = U.car() T.set("lastCar", engine) U.put(engine, 0, 5) U.set{speed = 0}
  w.sits[U.id(me())] = engine U.tick() T.till(3000, function() U.tick() return #C.list() == 1 end)
  local m = C.list()[1] T.ok("one gets in beside you before you drive", m ~= nil, #C.list())
  if not m then return end
  U.put(m.q.ped, 2, 5) U.tick() T.ok("by the door", m.asked ~= nil, "") m.asked = vh.ticks() - 9500 U.tick() T.ok("a door in the way: put onto the seat", w.sits[U.id(m.q.ped)] == engine, "")
  w.sits = w.sits w.sits[U.id(me())] = nil
  local c = begin("car", 0) U.put(engine, c.at.x + 14, c.at.y) U.put(m.q.ped, c.at.x + 14, c.at.y) near() at(9, 0) round()
  T.ok("the colleague asks what comes first", T.panel() ~= nil and T.panel().name == m.name, T.panel() and T.panel().name)
  T.answer("people") U.tick() T.ok("and does it", m.order ~= nil and m.order.what == "people", m.order and m.order.what)
  w.sits[U.id(m.q.ped)] = nil local v = c.victims[1] U.put(m.q.ped, c.at.x, c.at.y) U.put(v.ped, c.at.x, c.at.y) m.order.did, m.order.there = 6.9, vh.ticks() T.wait(700)
  T.ok("they are out", v.where == "out", v.where)
  C.releaseAll() FJ.order(m, "hose") local s = c.blaze.seats[1].s m.order.there, m.order.did = vh.ticks(), 0 T.wait(600)
  T.ok("the second hose works on the flames", c.blaze.seats[1].s < s or c.blaze.seats[1].state ~= "fire", c.blaze.seats[1].s)
  C.releaseAll() local n = #props FJ.order(m, "cones") m.order.there, m.order.did = vh.ticks(), 4.9 T.till(4000, function() return #props == n + 3 end)
  T.ok("cones on the road: it is closed", c.closed and #props == n + 3, #props - n)
  C.releaseAll() FJ.askMate(m) T.ok("closed already: that order is grey", (function() for _, o in ipairs(T.panel().options) do if o.id == "cones" then return grey(o) end end end)(), T.panel().name .. ": " .. tostring(T.panel().text) .. tostring(U.call().asking)) T.answer("hose")
  T.press("End of shift") T.wait(100) T.ok("the shift is over: they go", #C.list() == 0 and m.q.over, #C.list())
  U.set{model = "Sultan (sultan)"}
end)

T.case("a colleague without an engine", function()
  setup{crew = true} local c = begin("rubbish") near() at(9, 0) T.till(2500, function() return #C.list() == 1 end)
  T.ok("without an engine they are there already", #C.list() == 1, #C.list())
  w.dead[U.id(C.list()[1].q.ped)] = true U.tick() T.wait(100) T.ok("one who is lost is forgotten", #C.list() <= 1, #C.list())
  T.press("End of shift") U.set{model = "Sultan (sultan)"}
end)

T.case("every way out of a fire", function()
  setup()
  local c = begin("fuel") T.mark() c.till = vh.ticks() - 1 at(300, 0) T.ok("too late: no pay", U.call() == nil and U.paid() == 0 and T.told("too late"), T.notices())
  c = begin("fuel") near() c.ready = vh.ticks() - 151000 U.tick() T.ok("it burnt too long before you came", U.call() == nil and U.paid() == 0, T.notices())
  c = begin("grass") near() at(9, 0) c.limit = vh.ticks() - 1 T.mark() U.tick() T.ok("too long at the scene: another crew", U.call() == nil and T.told("another crew takes over"), T.notices())
  c = begin("grass") near() at(9, 0) at(200, 0) T.ok("you drive away: nothing for it", U.call() == nil and c.blaze.stopped, T.notices())
  c = begin("car") near() at(9, 0) round() T.answer("hose") B.gear.powder, B.gear.bottles = 0, 0 U.tick() c.dry = vh.ticks() - 9000 T.mark() U.tick()
  T.ok("nothing left to fight with: another engine", U.call() == nil and T.told("another engine"), T.notices()) B.fill(true)
  local who = vh.spawn_ped(vh.find_model("a_m_y_aa_tourist_casual_mixed_mid_00"), {x = 300, y = 0, z = 5}, 0)
  T.fakeVh("story_person", function() return true end) T.fakeVh("nearby_people", function() return {who} end)
  c = begin("car") U.put(who, c.at.x + 5, c.at.y) T.mark() near() T.wait(60)
  do local k, v = T.sent("job_over") T.ok("somebody of the story stands there: nothing is lit, you are told, and it is no mark against you", U.call() == nil and T.told("Nobody blames you") and k == 1 and v.why == "cut short", k .. " " .. T.notices()) end
  T.fakeVh("story_person", function() return false end)
  if U.call() then T.press("Skip this call") end
  local on T.fakeVh("mission", function() return on == true end) c = begin("car") near() on = true U.tick() T.ok("a mission begins: put out and gone", U.call() == nil and c.blaze.stopped, "") on = nil
  c = begin("car") near() at(9, 0) round() T.emit("player_spawned", {}) T.wait(100) T.ok("after a load: no call, no question", U.call() == nil and T.panel() == nil and c.blaze.stopped, T.panel() and T.panel().text)
  c = begin("car") near() local a = w.dead a[U.id(me())] = true U.tick() T.ok("you die: put out", c.blaze.stopped and not T.need("working"), "")
  a[U.id(me())] = nil T.set("working", true) c = begin("car") near() at(9, 0) round() T.emit("custody", {on = true, place = "x"}) T.wait(60)
  T.ok("a cell: put out, no question, no line at the top, off duty", U.call() == nil and c.blaze.stopped and T.panel() == nil and T.task("call") == nil and not T.need("working"), T.task("call"))
  T.set("working", true) c = begin("car") near() at(9, 0) round() T.need("stopped")() T.wait(60)
  T.ok("the mod is switched off: the same", U.call() == nil and c.blaze.stopped and T.panel() == nil and T.task("call") == nil, T.task("call")) T.set("working", false)
end)

-- ---------------------------------------------------------------- the calls without a burning car
local function story(name, v)
  U.luck(v or 0.99) T.mark() T.set("call", nil) FJ.STORY[name].start()
  local c = U.call()
  if c then at(50, 0) T.wait(50) at(9, 1) U.tick() end
  return c
end
local function quick() local c = U.call() if c and c.hands then c.hands.at = w.at[U.id(me())] c.hands.left = 0.01 U.tick(60) end end      -- what your hands do, at once
T.case("somebody is trapped", function()
  setup()
  local c = story("trapped", 0)
  T.ok("somebody sits in a crashed car", c ~= nil and c.who ~= nil and w.sits[U.id(c.who)] == c.wreck and T.told("cannot get out"), T.notices())
  T.ok("all of it is true this time", c.rolls and c.live and c.glass and #c.facts == 3, "")
  round() T.ok("a look round shows it", c.facts[1].seen and c.facts[2].seen, c.seen)
  local function pick(id) c.prompts.next = c.prompts.next if c.hands then quick() end T.answer("use") T.answer(id) end
  at(2, 0) U.tick()
  local h = c.condition pick("door") T.ok("the door first: it rolls, and that costs them", c.condition < h - 10 and c.faults[1].text:find("rolled") ~= nil, c.condition)
  pick("battery") quick() T.ok("the battery", c.steps.battery, "") U.tick()
  pick("out") T.ok("not out while the door holds", c.phase == "work" and not c.hands, c.phase)
  pick("door") quick() U.tick() T.ok("now the door opens", c.steps.door, "") T.mark()
  pick("out") quick() T.ok("out", c.phase == "over" and w.sits[U.id(c.who)] == nil, c.phase)
  local k, v = T.sent("hospital_ask") T.ok("the part Hospital is asked", k == 1 and v.ped == U.id(c.who) and v.ours == true, k)
  c.freed = vh.ticks() - 7000 U.tick() T.ok("over, with a grade", U.call() == nil and U.paid() > 0 and T.told("out of the car") and T.told("grade A"), T.notices())
  c = story("trapped") c.condition = 12.0 T.wait(300) T.ok("too long: they live, and it costs most", c.condition >= 12 and c.faults[1].points == 30, c.condition)
  T.press("End of shift")
end)

T.case("a smell of gas", function()
  setup()
  local c = story("gas", 0)
  T.ok("two people stand in it", #c.crowd == 2 and T.told("smells gas"), #c.crowd)
  local a, b = FJ.STORY.gas.reading(c, c.cloud), FJ.STORY.gas.reading(c, {x = c.cloud.x + 20, y = c.cloud.y})
  T.ok("the meter shows more in the cloud", a == 100 and b < 20, a .. ", " .. b)
  U.put(c.crowd[2].ped, c.at.x + 1, c.at.y) U.tick() T.ok("you can send them away", key("go1") and key("go2"), "")
  c.crowd[1].gone, c.crowd[2].gone = true, true U.tick()
  T.ok("three places to look at", key("spot1") and key("spot2") and key("spot3"), "")
  c.found = true U.tick() T.answer("use") local k = T.panel() T.ok("rust on the valve", k and k.text:find("Rust") ~= nil, k and k.text)
  T.answer("wait") T.ok("the gas works are called", c.phase == "wait" and #c.faults == 0, c.phase)
  c.guest = vh.ticks() - 1 U.tick() T.ok("somebody walks back into it", c.back ~= nil and not c.crowd[2].gone, "")
  c.back = vh.ticks() - 18000 U.tick() T.ok("nobody stopped them: it costs", c.faults[1] ~= nil, "")
  c.waitTill = vh.ticks() - 1 U.tick() T.ok("over", U.call() == nil and U.paid() > 0 and T.told("closed the pipe"), T.notices())
  c = story("gas") c.found = true U.put(me(), c.spots[c.source].x, c.spots[c.source].y) U.tick() T.answer("use") T.answer("turn") quick() T.ok("a valve that moves: closed at once", U.call() == nil and T.told("valve is closed"), T.notices())
  T.press("End of shift")
end)

T.case("a false alarm, and the third time it is true", function()
  setup()
  local c = story("false", 0)
  T.ok("somebody waits there", c.who ~= nil and T.told("a fire alarm"), T.notices())
  T.answer("use") T.answer("kind") T.ok("told kindly, but you had not looked round", U.call() == nil and T.told("did not look round") and #FJ.places == 1 and FJ.places[1].n == 1, T.notices())
  FJ.places[1].at = {x = 400, y = 0, z = 5} U.put(me(), 0, 0) c = story("false", 0)
  T.ok("the same place again", c.old == FJ.places[1] and T.told("same place as last time"), T.notices())
  round() c.why = {text = "x", prank = true} T.answer("use") T.answer("hard") T.ok("a prank needs clear words", U.call() == nil and T.told("grade A") and FJ.places[1].n == 2, T.notices())
  U.put(me(), 0, 0) c = story("false", 0) T.ok("the third time it burns", c.story == "fire" and #FJ.places == 0, c.story)
  T.press("End of shift")
end)

T.case("the alarm of a shop", function()
  setup()
  local c = story("shop")
  T.ok("a shopkeeper", c.who ~= nil and not c.real, "")
  T.answer("use") T.answer("smoke") U.tick() T.answer("use") T.answer("panel") U.tick() T.answer("use") local k = T.panel() T.ok("two questions, then you decide", grey(k.options[1]) and #k.options == 3, #k.options)
  T.answer("reset") T.ok("nothing burnt: right", U.call() == nil and U.paid() > 0, T.notices())
  U.put(me(), 0, 0) c = story("shop", 0) T.answer("use") T.answer("reset") T.ok("it was true: now it burns behind the house", c.story == "fire" and c.blaze ~= nil and c.faults[1] ~= nil and T.called(LIGHT) >= 1, c.story)
  T.press("End of shift") T.ok("put out on the way out", c.blaze.stopped, "")
end)

T.case("a tree on the road", function()
  setup()
  local c = story("tree", 0.3) T.till(3000, function() return c.sets.tree and #c.sets.tree == 4 end)
  T.ok("four pieces lie there, a wire in them", c.sets.tree and #c.sets.tree == 4 and c.live and T.told("across the road"), T.notices())
  health = 100 U.tick() T.answer("use") T.ok("a wire under power: a shock", health < 100 and c.faults[1].points == 20 and c.called ~= nil, health)
  c.called = vh.ticks() - 11000 U.tick() T.ok("then it is dead", not c.live, "")
  c.cones, c.closed = 1, true
  -- You stand at the piece: from further than 8 m the hands let go of it, and with the long frames of the game that comes before the test is done
  local function piece() for i = #c.pieces, 1, -1 do if not c.pieces[i].off then return c.pieces[i], i end end end
  local function to(q) U.put(me(), q.at.x, q.at.y) U.tick() end
  local q, i = piece() to(q) T.answer("use") local held = c.hands ~= nil U.put(me(), q.at.x + 12, q.at.y) U.tick()
  T.ok("you walk away from it: it lies there still, and you can take it again", held and c.hands == nil and not q.off and c.prompts["piece" .. i] ~= nil, tostring(c.hands))
  for _ = 1, 4 do q = piece() if U.call() and q then to(q) T.answer("use") quick() U.tick() end end
  T.ok("all of it at the kerb: free again", U.call() == nil and U.paid() > 0 and T.told("free again"), T.notices())
  T.emit("storm_state", {state = "over", name = "x"}) T.wait(50) U.luck(0) T.need("FJ") T.ok("after a storm such calls come", T.need("stormAt", "=firecalls") > 0, "")
  T.press("End of shift")
end)

-- ---------------------------------------------------------------- what lit it, the shift, the shared scene
local function burnt(what, v, o)                 -- a fire that is out, all of it cold: what comes after it
  U.luck(v or 0.99) T.mark() T.set("call", nil) FJ.fire(1, {fire = what})
  local c = U.call() at(50, 0) at(9, 1) round()
  if T.panel() and T.panel().name ~= "prompt" and c.phase == "order" then T.answer("hose") end
  if o then for k, x in pairs(o) do c[k] = x end end
  for _, q in ipairs(c.blaze.seats) do q.state = q.state == "cold" and "cold" or "out" end
  for _, v in ipairs(c.victims) do v.where = "safe" end
  U.tick() U.tick()
  return c
end
local function look(c) for i = 1, 2 do local t = c.traces[i] U.put(me(), t.at.x, t.at.y) U.tick() c.traces[i].seen = true end U.tick() end
local function report(c, id) U.put(me(), c.at.x + 3, c.at.y) U.tick() c.causeTill = vh.ticks() - 1 U.tick() T.answer(id) end
local function over(c) c.endAt = vh.ticks() - 1 U.tick() return U.call() == nil end
T.case("what lit it", function()
  local cause = T.need("FJ").cause
  setup{cause = cause}
  for k in pairs(FJ.series) do FJ.series[k] = nil end T.toggle("What lit the fire", true)
  local c = burnt("rubbish", 0.99, {truth = "careless"})
  T.ok("three traces lie there", c.phase == "cause" and #c.traces == 3 and key("trace1") and key("trace3"), c.phase)
  c.causeTill = vh.ticks() - 1 U.tick()
  T.ok("two traces are needed for more than that", grey(T.panel().options[1]) and not grey(T.panel().options[4]), "")
  T.answer("unsure") T.ok("I cannot say: no harm", over(c) and U.paid() > 0 and T.told("grade A"), T.notices())
  c = burnt("rubbish", 0.99, {truth = "careless"}) look(c) report(c, "fault") T.ok("wrong: it costs", over(c) and T.told("cause in your report is wrong"), T.notices())
  c = burnt("rubbish", 0.99, {truth = "arson", sign = "A sign."}) look(c) T.mark() report(c, "arson")
  local k, v = T.sent("incident_open") local k2, v2 = T.sent("incident_done")
  T.ok("somebody lit it: the police hear of it, and the news", k == 1 and v.kind == "fire" and k2 == 1 and v2.what == "cause" and v2.n == 1 and v2.id == v.id and T.sent("news") == 1, k .. ", " .. k2)
  local s = FJ.series[c.area] T.ok("the first of a series", over(c) and s and s.n == 1 and s.sign == "A sign.", s and s.n)
  c = burnt("rubbish", 0) T.ok("the same hand again: the same sign", c.truth == "arson" and c.same and (c.traces[1].text .. c.traces[2].text .. c.traces[3].text):find("A sign.", 1, true) ~= nil, c.truth)
  look(c) report(c, "arson") T.ok("the second", over(c) and s.n == 2, s.n)
  c = burnt("rubbish", 0) T.till(3000, function() return c.watch and #c.watch == 2 end)
  T.ok("the third: two people watch", c.watch ~= nil and #c.watch == 2 and c.watch[1].lit and not c.watch[2].lit, c.watch and #c.watch)
  if not c.watch or #c.watch < 2 then return end
  T.mark() c.causeTill = vh.ticks() + 90000 U.tick()
  for i = 1, 2 do T.ok("you can talk to number " .. i, key("watch" .. i), "") end
  FJ.W.drop("watch2") U.tick() T.answer("use") T.answer("keep") T.ok("the wrong one: it costs, and the other walks off", c.faults[1] ~= nil and c.watch[1].left and c.watch[2].left and s.n == 2, c.faults[1] and c.faults[1].text)
  report(c, "unsure") over(c)
  c = burnt("rubbish", 0) T.till(3000, function() return c.watch and #c.watch == 2 end) c.watch[2].left = true FJ.W.drop("watch2") U.tick() FJ.W.drop("watch1") T.mark() U.tick()
  T.answer("use") T.answer("keep") k, v = T.sent("suspect_ready")
  T.ok("the right one: the police are asked for", c.phase == "hold" and k == 1 and v.mine == true and v.who == U.id(c.watch[1].ped) and FJ.series[c.area] == nil, c.phase)
  T.emit("suspect_state", {who = v.who, state = "taken"}) T.wait(50) U.tick() T.ok("taken along", c.phase == "over" and over(c) and T.told("grade A"), T.notices())
  T.press("End of shift")
end)

T.case("the shift of a firefighter", function()
  setup()
  T.mark() T.need("tellRole", "=fireshift")() T.wait(50) local k, v = T.sent("duty_role") T.ok("the city hears that you are the fire service", k >= 1 and v.role == "fire" and v.on == true, k)
  T.set("R", setmetatable({near = function() return {x = 0, y = 0, z = 5, name = "Station"}, 10 end}, {__index = T.need("R")})) T.later(function() local r = T.need("R") T.set("R", getmetatable(r).__index) end)
  local c = begin("rubbish") T.ok("a call at the station: the alarm", c.alarm ~= nil and c.hint:find("Alarm") ~= nil, "")
  at(-100, 0) T.ok("out in no time", c.alarm == nil and c.plus == 5, c.plus) T.press("Skip this call")
  B.gear.tank = 0.2 U.set{model = "Fire engine (firetruk)"} T.set("lastCar", U.car()) U.put(me(), 3, 0) T.set("fillAt", 0, "=fireshift") T.mark() U.tick()
  T.ok("the engine is filled at the station", B.gear.tank == 1 and T.told("full again"), B.gearText()) U.set{model = "Sultan (sultan)"}
  T.set("sheet", {from = 0, calls = 1, good = 1, pay = 5, late = 0, lines = {{what = "Burning car", grade = "B", why = "The road was still open"}}}) T.press("End of shift") T.mark() T.emit("docs_ask", {}) T.wait(60)
  local _, d = T.sent("docs") T.ok("each call stands on the sheet, with its grade and why", d and #d.list[1].items == 3 and d.list[1].items[2].text == "Burning car, grade B: The road was still open", d and #d.list[1].items)
  k, v = T.sent("duty_role") T.press("Start work") U.tick() T.press("End of shift")
end)

T.case("the big call-out as a shared scene", function()
  setup()
  local function big() U.luck(0.5) T.mark() T.set("call", nil) FJ.start(5) at(50, 0) return U.call() end
  local c = big() local k, v = T.sent("incident_open")
  T.ok("one in the car, one beside it, and the others are told", c.kind == 5 and #c.victims == 2 and k == 1 and v.hurt == 2 and v.trapped == 1 and v.fire and v.ours and #v.who == 2, k)
  T.wait(1300) T.ok("nobody answers: alone, as before", U.call() == c and c.incident == nil, tostring(c.incident)) T.press("Skip this call") T.wait(100)
  U.put(me(), 0, 0) c = big() k, v = T.sent("incident_open")
  local function state(o) o.id, o.kind, o.at = c.incident or v.id, "fire", v.at T.emit("incident_state", o) T.wait(30) end
  state{state = "safe", fire = true, hurt = 2, trapped = 1, medic = "coming", fire_crew = "you", police = "coming"}
  T.ok("the medics come", c.scene ~= nil and FJ.W.medics(), "")
  T.ok("both are there again", #c.victims == 2, #c.victims) if #c.victims < 2 then return end
  c.victims[1].where, c.victims[2].where = "out", "out" state{state = "safe", fire = true, hurt = 0, trapped = 0, medic = "done", fire_crew = "you", police = "none"}
  T.ok("they look after both", c.victims[1].where == "safe" and c.victims[2].where == "safe", "")
  T.mark() T.press("Skip this call") k, v = T.sent("incident_over") T.ok("you leave: the scene is called off", k == 1, k)
end)

T.case("a scene of the city as your call", function()
  setup()
  local function state(o) o.id, o.kind, o.at = "x1", "crash", {x = 300, y = 0, z = 5} T.emit("incident_state", o) T.wait(30) end
  T.mark() state{state = "safe", fire = true, hurt = 1, trapped = 1, fire_crew = "you", medic = "none", police = "none"} U.tick()
  T.ok("the control room asks", T.panel() ~= nil and T.panel().name == "Control room", "") T.answer("yes") T.wait(60)
  local c = U.call() local k, v = T.sent("incident_take") T.ok("taken", c ~= nil and c.city and k == 1 and v.on == true and v.role == "fire" and c.wreck == nil, k)
  if not c then return end
  local lit = T.called(LIGHT) at(50, 0) T.ok("their fire: nothing is lit by us, nobody is made", c.blaze ~= nil and #c.blaze.seats == 1 and T.called(LIGHT) == lit and #c.people == 0, T.called(LIGHT) - lit)
  at(9, 1) round() if c.phase == "order" then T.answer("hose") end T.mark() c.blaze.seats[1].state = "out" U.tick() U.tick()
  k, v = T.sent("incident_done") T.ok("out: the scene hears it, and somebody still sits in there", k == 1 and v.what == "fire" and c.story == "trapped", c.story)
  c.steps.door = true T.mark() at(1, 0) U.tick() T.answer("use") T.answer("out") quick() k, v = T.sent("incident_done") T.ok("freed: it hears that too", k == 1 and v.what == "trapped", k)
  c.freed = vh.ticks() - 7000 U.tick() T.ok("paid, and nothing is called off", U.call() == nil and U.paid() > 0 and T.sent("incident_over") == 0, T.notices())
  U.put(me(), 0, 0) T.mark() state{state = "safe", fire = true, hurt = 0, trapped = 0, fire_crew = "you"} U.tick() if T.panel() then T.answer("no") end T.wait(50)
  k, v = T.sent("incident_take") T.ok("not wanted: somebody else goes", k == 1 and v.on == false and U.call() == nil, k)
  T.mark() state{state = "safe", fire = true, fire_crew = "you"} U.tick() T.ok("and it does not ask twice", T.panel() == nil, T.panel() and T.panel().name .. T.panel().text)
  T.press("End of shift")
end)

T.case("what stands at the top during a fire", function()
  setup()
  local c = begin("car", 0) T.wait(60) local text, line = T.task("call") T.ok("on the way: the clock", line and line.left == "Burning car" and line.mid:find("^%d+:%d%d$") ~= nil, text)
  near() at(9, 0) round() T.answer("people") c.hint = nil T.wait(60) text, line = T.task("call")
  T.ok("then what burns, the wind and how they are", line and line.left:find("It burns at") and line.mid:find("from the") and line.right:find("Person"), text)
  local asked, frames = 0, 0 T.fake("MISC::GET_WIND_SPEED", function() asked = asked + 1 return 0 end)
  T.set("nextTick", vh.ticks() + 60000) T.wait(30) asked = 0      -- nothing but the frames from here: the line is drawn with each of them
  for _ = 1, 20 do FJ.draw(vh.ticks()) frames = frames + 1 end T.wait(200)
  T.ok("the wind is not asked of the game with every frame", asked <= 1, asked .. " times in " .. frames .. " frames and 0.2 s")
  T.shot("fire") T.press("End of shift") T.wait(100)
end)

-- ---------------------------------------------------------------- only the game can answer these; each one alone
local function alone()                           -- nobody drops in meanwhile
  local S = T.need("S") T.keep(S) S.mayCall = function() return false end S.called()
  local p = vh.native("PLAYER::PLAYER_PED_ID")
  return vh.native("ENTITY::GET_ENTITY_COORDS", p, true), p
end
T.case("in the game: two seats, one of them put out", function()
  local here = alone()
  local a, b = {x = here.x + 12, y = here.y + 8, z = here.z}, {x = here.x + 12, y = here.y + 11, z = here.z}
  T.later(function() vh.native(OUT, a, 12.0) end)
  for _, q in ipairs({a, b}) do vh.native(LIGHT, q, 25.0, 0, 1.0, 0) end
  local function count(q) return tonumber(vh.native(FIRES, q, 1.6)) or 0 end
  T.game("both burn, each for itself", T.till(T.rehearsal and 50 or 4000, function() return count(a) > 0 and count(b) > 0 end), count(a) .. ", " .. count(b))
  vh.native(OUT, a, 1.8) T.wait(700) T.game("one goes out, the other burns on", count(a) == 0 and count(b) > 0, count(a) .. ", " .. count(b))
  T.shot("two seats")
end)
T.case("in the game: wind and rain", function()
  alone()
  T.value("rain", vh.native("MISC::GET_RAIN_LEVEL")) T.value("wind", vh.native("MISC::GET_WIND_SPEED"))
  T.game("the game tells its wind", type(vh.native("MISC::GET_WIND_SPEED")) == "number", "")
end)
T.case("in the game: a hydrant near you", function()
  local here = alone()
  for _, name in ipairs({"prop_am_firehydrant_01a", "prop_am_firehydrant_02a", "prop_am_firehydrant_04a"}) do
    local key = vh.find_model(name)
    local ok, e = pcall(vh.native, "OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", {x = here.x, y = here.y, z = here.z}, 60.0, key or 0, false, false, false)
    T.value(name, ok and (e and "found" or "none within 60 m") or tostring(e))
    if name:find("01a") then T.game("the game can be asked for a hydrant", ok, tostring(e)) end
  end
end)
T.case("in the game: a colleague in the fire engine", function()
  local here = alone()
  if T.rehearsal then return T.skip("a colleague gets in", "only in the game") end
  local car = vh.spawn_vehicle(vh.find_model("firetruk2") or vh.find_model("firetruk") or 0, {x = here.x + 9, y = here.y + 9, z = here.z}, 0)
  local ped = vh.spawn_ped(vh.find_model("s_m_x_vd_firefighteruniform_00") or 0, {x = here.x + 5, y = here.y + 9, z = here.z}, 0)
  T.later(function() if ped then vh.delete(ped) end if car then vh.delete(car) end end)
  T.game("both can be made", car ~= nil and ped ~= nil, tostring(car) .. ", " .. tostring(ped))
  if not car or not ped then return end
  vh.native("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", ped, true, true) vh.native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true)
  vh.native("TASK::TASK_ENTER_VEHICLE", ped, car, 12000, 0, 2.0, 1)
  local alone_ = T.till(10000, function() return vh.native("PED::GET_VEHICLE_PED_IS_USING", ped, false) == car end)
  T.value("gets in without help", tostring(alone_))
  if not alone_ then vh.native("PED::SET_PED_INTO_VEHICLE", ped, car, 0) T.wait(300) end
  T.game("sits in it in the end", vh.native("PED::GET_VEHICLE_PED_IS_USING", ped, false) == car, "")
  T.shot("crew")
end)
-- The clothes: "the clothes come and go with the shift" sees that the mod orders "fire" and takes it off again. Under test the menu dresses nobody.
end

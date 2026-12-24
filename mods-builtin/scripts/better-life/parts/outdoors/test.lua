-- Test of Outdoors (docs/mod-tests.md): three places, two of them forbidden, a night in the tent, the ranger, the visitor, animals, and
-- a camp that is gone without a trace.
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function camp() return T.need("camp") end
local w
local function stage(gear)
  while T.panel() do T.answer() end
  w = {here = {x = 0, y = 0, z = 5}, road = 200, rain = 0, hour = 22, day = 760001, room = 3, area = "Millport Forest", things = {}, gone = 0}
  local S = T.need("S")
  local was = {}
  for k, f in pairs({day = function() return w.day end, hour = function() return w.hour end, free = function() return not w.busy end, area = function() return w.area end, room = function() return w.room end, passer = function() return 0x1234 end,
    pose = function(_, p) w.pose = p end, still = function() w.pose = nil end, things = function(list) w.list = list w.over = nil return w.empty and {} or {me(), me(), me(), at = list[1].at} end, strike = function(set) if set then w.over = true end end,
    person = function(o) w.person = o w.q = {ped = me(), name = o.name} return w.q end, leave = function(q, _, how) if q then q.over = true w.how = how or "-" end end, there = function(e) return e ~= nil end}) do was[k], S[k] = S[k], f end
  T.later(function() T.need("strike")(true) while T.panel() do T.answer() end for k, f in pairs(was) do S[k] = f end T.set("shops", {}) T.set("company", {}) T.set("busy", false) T.need("build")() end)
  for _, name in ipairs({"my", "seen"}) do                      -- the player's own gear and list come back
    local t, old = T.need(name), {} for k, v in pairs(t) do old[k] = v end
    T.later(function() for k in pairs(t) do t[k] = nil end for k, v in pairs(old) do t[k] = v end vh.store.set(name, t) end)
    for k in pairs(t) do t[k] = nil end
  end
  local my = T.need("my") my.gear, my.wear, my.food, my.nights = gear, 100, 3, 0
  T.set("company", {}) T.set("shops", {}) T.set("wetSince", nil) T.set("lastSeen", {}) T.set("busy", false)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return w.here end) T.fake("ENTITY::GET_ENTITY_HEADING", 0.0) T.fake("ENTITY::IS_ENTITY_DEAD", false) T.fake("ENTITY::DOES_ENTITY_EXIST", true)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car and me() or nil end) T.fake("ENTITY::IS_ENTITY_IN_WATER", function() return w.water == true end) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return w.roof and 7 or 0 end)
  T.fake("MISC::GET_RAIN_LEVEL", function() return w.rain end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PED::IS_PED_IN_COMBAT", false) T.fake("PED::IS_PED_HUMAN", function() return not w.animal end)
  T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", true) T.fake("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", nil) T.fake("GRAPHICS::DRAW_LIGHT_WITH_RANGE", nil) T.fake("FIRE::START_SCRIPT_FIRE", 1) T.fake("FIRE::STOP_FIRE_IN_RANGE", nil)
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", function(h, m) w.slept = h * 60 + m end) T.fake("CLOCK::SET_CLOCK_TIME", nil) T.fake("CLOCK::GET_CLOCK_HOURS", 22) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.fakeVh("road_near", function(v) return {x = v.x + w.road, y = v.y, z = 5}, 0 end) T.fakeVh("delete", function() w.gone = w.gone + 1 return true end)
  T.fakeVh("nearby_people", function() return w.people or {} end) T.fakeVh("model_key", function(e) return e end) T.fakeVh("model_name", function() return w.model end)
  T.fakeVh("mission", function() return w.mission == true end) T.fakeVh("dim", function() return true end)
  T.need("build")() T.mark()
end
local function up() T.press("Put up the camp here") T.wait(200) return camp() ~= nil and camp().set ~= nil end
local function tick(more) T.need("tick")(vh.ticks() + (more or 0)) end
local function at_fire(what) T.need("menu")() T.answer(what) T.wait(100) end

T.case("where a camp may stand", function()
  stage(2) local where = T.need("where")
  T.ok("in the woods", where() == nil, tostring(where()))
  w.road = 40 T.ok("40 m from a road: no", tostring(where()):find("40 m") ~= nil, tostring(where())) w.road = 60 T.ok("60 m: yes", where() == nil) w.road = 200
  T.emit("place_found", {["for"] = "outdoors", list = {{name = "Gas Stop", kind = "gas", x = 50, y = 0}}}) T.wait(50) T.ok("beside a shop: no", tostring(where()):find("Gas Stop") ~= nil) T.set("shops", {})
  w.water = true T.ok("not in water", where() ~= nil) w.water = nil w.roof = true T.ok("not under a roof", where() ~= nil) w.roof = nil w.car = true T.ok("not in a car", where() ~= nil) w.car = nil w.busy = true T.ok("not now", where() == "not now") w.busy = nil
  T.need("my").gear = nil T.ok("not without gear", tostring(where()):find("no gear") ~= nil) T.mark() T.press("Put up the camp here") T.ok("told so", T.told("no gear") and camp() == nil, T.notices())
end)

T.case("gear and provisions", function()
  stage() T.purse(1000) local my = T.need("my") my.food = 0
  T.press("Buy: Small tent and chair") T.ok("bought", my.gear == 2 and my.wear == 100 and vh.cash() < 1000, vh.cash()) local cash = vh.cash() do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 1000 - cash, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.press("Provisions for three meals") T.ok("three meals", my.food == 3 and vh.cash() < cash, my.food) my.wear = 40 T.need("build")() cash = vh.cash() T.press("Mend the gear") T.ok("mended", my.wear == 100 and vh.cash() < cash, my.wear)
  T.purse(0) T.press("Buy: The whole camp") T.ok("not without money", my.gear == 2 and T.told("not bought"), T.notices())
end)

T.case("a camp, a meal, a night, and nothing left", function()
  stage(2) local my = T.need("my")
  T.ok("it stands", up() and #w.list == 4, w.list and #w.list) if not camp() then return end
  T.ok("the tent lies ahead of you", w.list[1].at.y > 4 and math.abs(w.list[1].at.x) < 4) T.ok("the fire burns", camp().fire ~= nil and my.wear == 91, my.wear) T.shot("camp")
  T.mark() tick(61000) T.wait(50) local _, c = T.sent("calm") T.ok("the fire calms", c and c.by > 0, c and c.by)
  T.emit("with", {from = "friends", kind = "friend", n = 1, seats = 1, names = {"Benny"}}) T.wait(50) T.mark() at_fire("story") T.ok("a story for Benny", T.told("Benny listens"), T.notices())
  at_fire("sit") T.ok("you sit", w.pose == "sit") at_fire("sit") T.ok("and get up", w.pose == nil)
  T.mark() at_fire("cook") T.wait(8300) local k, f = T.sent("fed") T.ok("warm food", k == 1 and f.food == 0.55 and my.food == 2, k)
  T.toggle("Somebody may sneak around at night", false) T.emit("with", {from = "friends", kind = "friend", n = 1, seats = 1, names = {"Benny"}}) T.mark() at_fire("sleep") T.wait(7000)
  local n, s = T.sent("slept") T.ok("until six, better in company", n == 1 and w.slept == 480 and math.abs(s.good - 1.05) < 0.01 and s.place == "camp" and my.nights == 1, s and s.good)
  T.ok("Benny remembers it", T.sent("night_over") == 1) T.mark() at_fire("pack") T.ok("packed: every thing deleted", camp() == nil and w.gone == 3 and w.over and my.wear == 91, w.gone)
end)

T.case("rain, the park and what is left behind", function()
  stage(1) T.purse(500) w.area = "Mount Kalaga National Park"
  T.ok("it stands, with a word about the ranger", up() and T.told("ranger may come"), T.notices()) if not camp() then return end
  w.rain = 0.6 tick() tick(31000) T.ok("the rain puts the fire out", camp().fire == nil and T.told("rain has put"), T.notices()) w.rain = 0 at_fire("light") T.ok("lit again when it is dry", camp().fire ~= nil)
  camp().since = vh.ticks() - 200000 tick() T.wait(9500) T.ok("the ranger", w.person and w.person.name == "The ranger" and T.panel() ~= nil, T.panel() and T.panel().text) T.shot("ranger")
  T.answer("pay") T.wait(50) T.ok("a permit for the night", camp().permit and vh.cash() < 500, vh.cash()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.what == "a permit", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  camp().permit, camp().rangerDone = nil, nil tick() T.wait(9500) T.mark() T.answer("no") T.wait(50) local k, o = T.sent("offence") T.ok("refused: an offence", k == 1 and o.grade == 1 and o.fine > 0 and camp().leaveBy ~= nil, k)
  tick(301000) T.ok("cleared away after five minutes", camp() == nil and T.told("cleared away"), T.notices())
  T.need("my").wear = 100 T.need("build")() if up() then w.here = {x = 200, y = 0, z = 5} tick() T.ok("left standing: a quarter of the gear", camp() == nil and T.need("my").wear == 100 - 14 - 25, T.need("my").wear) end
end)

T.case("somebody at the tent", function()
  stage(3) T.purse(500) if not up() then return T.ok("it stands", false, T.notices()) end
  local thief = T.need("thief")
  local function visit(dog) vh.after(0, function() thief(dog) end) T.wait(100) end
  visit(false) T.ok("a rustle", T.panel() ~= nil and T.panel().text:find("rustles") ~= nil) T.answer("shout") T.wait(50) T.ok("shouted at: runs", w.how == "flee" and camp().thief == nil, w.how)
  visit(false) T.mark() T.answer("food") T.wait(50) T.ok("shared", T.need("my").food == 2 and T.sent("deed") == 1) visit(false) T.mark() T.answer("still") T.wait(50) T.ok("lying still costs a little", vh.cash() < 500 and vh.cash() >= 460, vh.cash()) T.ok("Economy hears that it was stolen", T.sent("expense") == 1 and select(2, T.sent("expense")).kind == "lost" and select(2, T.sent("untaxed")).amount == vh.cash() - 500, T.sent("expense"))
  w.q = nil visit(true) T.ok("the dog does it", w.q == nil and T.told("dog barks"), T.notices())
  T.set("busy", true) T.need("menu")() T.ok("no menu while you sleep or cook", camp().panel == nil) T.set("busy", false)
  w.empty = true T.need("strike")(true) T.press("Put up the camp here") T.wait(200) T.ok("nothing could be made: said so, no camp", camp() == nil and T.told("nothing can be put up"), T.notices())
end)

T.case("animals", function()
  stage(1) local seen = T.need("seen") w.people, w.animal, w.model = {me()}, true, "crm_deer_whitetailed_m_00"
  T.need("watch")() T.ok("a deer, for the first time", seen.deer and seen.deer.count == 1 and seen.deer.place == "Millport Forest" and T.told("First seen: Deer"), T.notices())
  T.need("watch")() T.ok("the same one counts once", seen.deer.count == 1) T.set("lastSeen", {}) T.need("watch")() T.ok("five minutes later again", seen.deer.count == 2)
  w.model = "crm_dog_shepherd_m_00" T.need("watch")() w.model = "White-Tailed Deer 1 (crb_heron_bluegreat_m_00)" T.need("watch")() T.ok("a dog is not wild; the short name in brackets works", seen.heron ~= nil and T.need("count")() == 2, T.need("count")())
  T.emit("photo", {what = "animal", name = "Deer", mark = 4}) T.wait(50) T.emit("photo", {what = "animal", name = "Deer", mark = 2}) T.wait(50) T.ok("the best photo stays", seen.deer.photo == 4, seen.deer.photo)
  T.need("build")() T.ok("in the list", T.says("Deer"):find("photo 4 of 5") ~= nil, T.says("Deer"))
  local A = T.need("A") T.ok("night and day", A.awake(A.of("crb_owl_barnamerican"), 23) and not A.awake(A.of("crb_owl_barnamerican"), 12))
end)

T.case("in the game: four things on the ground", function()
  local S = T.need("S")
  local p = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 0, y = 6, z = -0.9})
  local list = {}
  for i, m in ipairs({"prop_am_camping_tent_s_01a", "prop_am_firepit_01a", "prop_am_camping_stove_01a", "prop_am_chair_camping_01a"}) do T.value(m, vh.find_model(m) and "known" or "not known") list[i] = {model = m, at = {x = p.x + i * 2.2 - 5, y = p.y, z = p.z}} end
  local set
  vh.after(0, function() set = S.things(list) or {} end) T.till(6000, function() return set ~= nil end)
  T.later(function() for _, e in ipairs(set or {}) do vh.delete(e) end S.strike(set) end)
  for i, e in ipairs(set or {}) do local ok = vh.native("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", e, true) local q = vh.native("ENTITY::GET_ENTITY_COORDS", e, true) T.value("thing " .. i, string.format("on the ground %s, height %.2f, you %.2f", tostring(ok), q.z, p.z)) end
  T.wait(1500) T.game("all four stand", set and #set == 4, set and #set) T.shot("things")
end)

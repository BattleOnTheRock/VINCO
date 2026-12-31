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
  -- nobody comes to the fire unasked: in the game a passer-by took the ranger's turn, 25.12.2026
  for k, f in pairs({mayCall = function() return false end, keep = function() return "0x1" end, day = function() return w.day end, hour = function() return w.hour end, free = function() return not w.busy end, area = function() return w.area end, room = function() return w.room end, passer = function() return 0x1234 end,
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
  T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", true) T.fake("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", nil) T.fake("GRAPHICS::DRAW_LIGHT_WITH_RANGE", nil) T.fakeVh("hold_lights", function() return true, 0, 0 end) T.fake("FIRE::START_SCRIPT_FIRE", 1) T.fake("FIRE::STOP_FIRE_IN_RANGE", nil)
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
  w.water = true T.ok("not in water", where() ~= nil) w.water = nil w.roof = true T.ok("not under a roof", where() ~= nil) w.roof = nil w.car = true T.ok("not in a car", where() ~= nil) w.car = nil w.busy = true T.ok("not now", where() == "not now")
  w.mission = true T.ok("the no has its reason: a mission", where() == "not during a mission", tostring(where())) w.mission = nil
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 2) T.ok("the police", where() == "not while the police are after you", tostring(where())) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  w.mission = true local no = T.need("site").startHike() T.ok("a walk says it too, as a sentence", no == "Not during a mission", tostring(no)) w.mission = nil
  w.busy = nil
  T.need("my").gear = nil T.ok("not without gear", tostring(where()):find("no gear") ~= nil) T.mark() T.press("Put up the camp here") T.ok("told so", T.told("no gear") and camp() == nil, T.notices())
end)

T.case("gear and provisions", function()
  stage() T.purse(1000) local my = T.need("my") my.food = 0
  T.press("Buy: Small tent and chair") T.ok("bought", my.gear == 2 and my.wear == 100 and vh.cash() < 1000, vh.cash()) local cash = vh.cash() do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 1000 - cash, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.press("Provisions for three meals") T.ok("three meals", my.food == 3 and vh.cash() < cash, my.food) my.wear = 40 T.need("build")() cash = vh.cash() T.press("Mend the gear") T.ok("mended", my.wear == 100 and vh.cash() < cash, my.wear)
  T.purse(0) T.press("Buy: The whole camp") T.ok("not without money", my.gear == 2 and T.told("not bought"), T.notices())
end)

T.case("an older save: what is undone", function()                -- how a load is told and asked about: parts/car-trade/test.lua
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty) empty()
  local function undo(from) for i, e in ipairs(R.list) do if i >= (from or 1) then e.open, e.unpaid = true, true end end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  stage() T.purse(1000) local my = T.need("my") my.food, my.gear, my.wear = 1, 1, 60 T.need("build")()
  T.press("Mend the gear") T.press("Buy: Small tent and chair") T.press("Provisions for three meals") T.ok("all three written down", #R.list == 3 and my.gear == 2 and my.food == 4, #R.list .. " entries")
  undo(2) T.ok("the tent and the food undone: the old set, mended", my.gear == 1 and my.wear == 100 and my.food == 1 and #R.list == 1, tostring(my.gear) .. ", " .. my.wear) undo() T.ok("and worn as it was", my.wear == 60 and #R.list == 0, my.wear)
end)
T.case("a camp, a meal, a night, and nothing left", function()
  stage(2) local my = T.need("my")
  T.ok("it stands", up() and #w.list == 4, w.list and #w.list) if not camp() then return end
  T.ok("the tent lies ahead of you", w.list[1].at.y > 4 and math.abs(w.list[1].at.x) < 4) T.ok("the fire burns", camp().fire ~= nil and my.wear == 91, my.wear) T.shot("camp")
  T.mark() tick(61000) T.wait(50) local _, c = T.sent("calm") T.ok("the fire calms", c and c.by > 0, c and c.by)
  T.emit("with", {from = "friends", kind = "friend", n = 1, seats = 1, names = {"Benny"}}) T.wait(50) T.mark() at_fire("story") T.wait(50) T.ok("Benny asks, you choose what to talk about", T.panel() ~= nil and T.panel().name == "Benny", T.notices()) T.answer("truth") T.wait(60)
  T.ok("an answer, calmer, and a line in the diary", T.sent("calm") == 1 and T.sent("diary_line") == 1 and select(2, T.sent("diary_line")).text:find("secret", 1, true) ~= nil, T.notices())
  at_fire("story") T.ok("one after the other", T.told("one story after the other"), T.notices()) if camp().sit then T.need("sit")() end
  at_fire("sit") T.ok("you sit", w.pose == "sit") at_fire("sit") T.ok("and get up", w.pose == nil)
  T.mark() at_fire("cook") T.wait(8300) local k, f = T.sent("fed") T.ok("warm food", k == 1 and f.food == 0.55 and my.food == 2, k)
  T.toggle("Somebody may sneak around at night", false) T.emit("with", {from = "friends", kind = "friend", n = 1, seats = 1, names = {"Benny"}}) T.mark() at_fire("sleep") T.wait(8600)
  local n, s = T.sent("slept") T.ok("until six, better in company", n == 1 and w.slept == 480 and math.abs(s.good - 1.05) < 0.01 and s.place == "camp" and my.nights == 1, s and s.good)
  T.ok("Benny remembers it", T.sent("night_over") == 1) T.ok("the morning: what now?", T.panel() ~= nil and T.panel().text:find("birds", 1, true) ~= nil) T.mark() T.answer("coffee") T.wait(60)
  T.ok("coffee from the fire", w.pose == "drink" and T.sent("fed") == 1, w.pose) T.wait(7100) T.mark() at_fire("pack") T.ok("packed: every thing deleted", camp() == nil and w.gone == 3 and w.over and my.wear == 91, w.gone)
end)

T.case("an arrest and the camp: left standing as ever, packed when you set it so", function()
  stage(2) local my = T.need("my")
  local scene = "wanted" T.fakeVh("scene", function() return scene end)
  T.ok("from the start the setting is off", T.need("cfg").arrest == false)
  if not T.ok("it stands", up(), T.notices()) then return end
  scene = "arrested" tick() T.emit("own_arrest", {from = "test"}) T.emit("custody", {on = true}) T.wait(60)
  T.ok("arrested, the setting off: the camp stays where it is", camp() ~= nil and w.gone == 0, w.gone)
  w.here = {x = 200, y = 0, z = 5} tick()
  T.ok("they take you away: left standing, a quarter of the gear, as ever", camp() == nil and my.wear == 100 - 9 - 25 and T.told("left it standing"), my.wear)
  T.emit("custody", {on = false}) T.wait(60)
  w.here = {x = 0, y = 0, z = 5} scene = "wanted" my.wear = 100 T.need("build")()
  T.toggle("An arrest packs the camp", true) T.later(function() T.toggle("An arrest packs the camp", false) end)
  if not T.ok("it stands again", up(), T.notices()) then return end
  local wear = my.wear w.gone = 0 T.mark()
  scene = "arrested" tick()
  T.ok("the setting on: the arrest packs it, every thing deleted, nothing lost", camp() == nil and w.gone == 3 and my.wear == wear and T.told("let you take your things"), w.gone .. " deleted, gear " .. my.wear)
  scene = "wanted" my.wear = 100 T.need("build")() if not T.ok("and once more", up(), T.notices()) then return end
  wear, w.gone = my.wear, 0 T.emit("own_arrest", {from = "test"}) T.wait(60)
  T.ok("you gave up to an officer: packed as well", camp() == nil and w.gone == 3 and my.wear == wear, w.gone .. " deleted")
  my.wear = 100 T.need("build")() if not T.ok("a third time", up(), T.notices()) then return end
  wear, w.gone = my.wear, 0 T.emit("custody", {on = true}) T.wait(60)
  T.ok("a cell door closes: packed as well", camp() == nil and w.gone == 3 and my.wear == wear, w.gone .. " deleted")
  T.emit("custody", {on = false}) T.wait(60)
end)

T.case("rain, the park and what is left behind", function()
  stage(1) T.purse(500) w.area = "Mount Kalaga National Park"
  T.ok("it stands, with a word about the ranger", up() and T.told("ranger may come"), T.notices()) if not camp() then return end
  w.rain = 0.6 tick() tick(31000) T.ok("the rain puts the fire out", camp().fire == nil and T.told("rain has put"), T.notices()) w.rain = 0 at_fire("light") T.ok("lit again when it is dry", camp().fire ~= nil)
  camp().since = vh.ticks() - 200000 tick() T.wait(9500) T.ok("the ranger", w.person and w.person.name == "The ranger" and T.panel() ~= nil, T.panel() and T.panel().text) T.shot("ranger")
  T.ok("the ranger asks $40 at the price level of now, as ever", T.panel() and T.panel().options[1].right == "$" .. T.need("S").cost(40), T.panel() and tostring(T.panel().options[1].right))
  T.answer("pay") T.wait(50) T.ok("a permit for the night", camp().permit and vh.cash() < 500, vh.cash()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.what == "a permit", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.slide("Permit of the ranger for a night", 60) T.later(function() T.slide("Permit of the ranger for a night", 40) end)
  camp().permit, camp().rangerDone = nil, nil tick() T.wait(9500)
  T.ok("the permit is a setting: at $60 the ranger asks that", T.panel() and T.panel().options[1].right == "$" .. T.need("S").cost(60), T.panel() and tostring(T.panel().options[1].right))
  T.mark() T.answer(nil, "scene") T.wait(50) T.ok("a scene closes the question: you have refused nothing", T.sent("offence") == 0 and camp().leaveBy == nil) camp().rangerDone = nil tick() T.wait(9500)
  T.slide("Permit of the ranger for a night", 40) T.mark() T.answer("no") T.wait(50) local k, o = T.sent("offence") T.ok("refused: an offence", k == 1 and o.grade == 1 and o.fine > 0 and camp().leaveBy ~= nil, k)
  tick(301000) T.ok("cleared away after five minutes", camp() == nil and T.told("cleared away"), T.notices())
  T.need("my").wear = 100 T.need("build")() if up() then w.here = {x = 200, y = 0, z = 5} tick() T.ok("left standing: a quarter of the gear", camp() == nil and T.need("my").wear == 100 - 14 - 25, T.need("my").wear) end
end)

T.case("somebody asks for a seat, and a wet night", function()
  stage(1) if not up() then return T.ok("it stands", false, T.notices()) end
  local S = T.need("S") local may, called = false, 0 local a, b = S.mayCall, S.called S.mayCall, S.called = function() return may end, function() called = called + 1 end T.later(function() S.mayCall, S.called = a, b end)
  T.fake("TASK::TASK_GO_TO_COORD_ANY_MEANS", nil)
  local keep = S.keep S.keep = function() return "0x1" end T.later(function() S.keep = keep end)
  camp().since = vh.ticks() - 100000 tick() T.wait(100) T.ok("not while others wait their turn", w.q == nil)
  may = true tick() T.wait(9300) T.ok("out of the trees, to the fire", w.q ~= nil and called == 1 and T.panel() ~= nil and T.panel().text:find("saw the light", 1, true) ~= nil, T.notices()) if not T.panel() then return end
  T.mark() T.answer("eat") T.wait(60) local _, k = T.sent("known_add") T.ok("a plate: you know somebody more", T.need("my").food == 2 and k and k.note == "ate at your fire" and T.sent("deed") == 1, k and k.note)
  T.need("strike")(true) T.ok("packed: they go, too", w.q.over == true) T.wait(100)
  w.rain = 0.6 T.need("my").gear = 1 if up() then T.toggle("Somebody may sneak around at night", false) T.mark() at_fire("sleep") T.wait(8600) local _, s = T.sent("slept") T.ok("a blanket in the rain: Needs hears of it", s and s.place == "rain", s and s.place) end
end)
T.case("somebody at the tent", function()
  stage(3) T.purse(500) if not up() then return T.ok("it stands", false, T.notices()) end
  local thief = T.need("thief")
  local function visit(dog) vh.after(0, function() thief(dog) end) T.wait(100) end
  visit(false) T.ok("a rustle", T.panel() ~= nil and T.panel().text:find("rustles") ~= nil) T.answer("shout") T.wait(50) T.ok("shouted at: runs", w.how == "flee" and camp().thief == nil, w.how)
  visit(false) T.mark() T.answer("food") T.wait(50) T.ok("shared", T.need("my").food == 2 and T.sent("deed") == 1) visit(false) T.mark() T.answer("still") T.wait(50) T.ok("lying still costs a little", vh.cash() < 500 and vh.cash() >= 460, vh.cash()) T.ok("Economy hears that it was stolen", T.sent("expense") == 1 and select(2, T.sent("expense")).kind == "lost" and select(2, T.sent("untaxed")).amount == vh.cash() - 500, T.sent("expense"))
  local had = vh.cash() visit(false) T.answer(nil, "scene") T.wait(50) T.ok("a scene closes the question: nothing is taken", vh.cash() == had and w.q.over == true and camp().thief == nil, vh.cash())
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
-- Stories over several parts: the others are switched on for them, and what they keep is borrowed and put back.
local function borrow(name, from, v) local was = T.get(name, from) T.set(name, v, from) T.later(function() T.set(name, was, from) end) return v end
local function with(...) for _, id in ipairs({...}) do T.part(id) local v = T.need("_ENV", "=" .. id).vh local was = rawget(v, "mission") v.mission = function() return false end T.later(function() v.mission = was end) end T.wait(100) end
local function lines() local r = T.get("rec", "=diary") return r and table.concat(r.lines, " | ") or "" end      -- the diary of today
T.case("story: a camp in the rain, a cold, medicine, and a night in a bed", function()
  stage(1) with("needs", "planner") borrow("rec", "=diary", nil) local v, c = T.keep(T.need("values", "=needs")), T.keep(T.need("cfg", "=needs")) c.cold = true v.cold = 0
  if not up() then return T.ok("it stands", false, T.notices()) end w.rain = 0.6 T.toggle("Somebody may sneak around at night", false) T.mark() at_fire("sleep") T.wait(8600)
  local cold = v.cold or 0 T.ok("wet blankets: a cold", cold > 0, cold) T.need("strike")(true)
  local body local id = vh.on("body", function(_, b) body = b end) T.later(function() vh.off(id) end) T.till(4000, function() return body and (body.cold or 0) > 0 end) T.ok("everybody hears that you have one", body ~= nil and (body.cold or 0) > 0, body and body.cold)
  T.emit("medicine", {cold = 6}) T.wait(60) local after = v.cold T.ok("medicine makes it shorter", after < cold, cold .. " to " .. after) T.emit("slept", {hours = 8, good = true, place = "home"}) T.wait(60) T.ok("and a night in a bed even more", v.cold < after, v.cold)
  T.later(function() T.emit("body", {}) end)
end)

-- ------------------------------------------------------------------------------------------------ hunting, tracks, sites
local HUNTER, OTHER = 0xA11CE, 0xB0B
local function wild()                            -- a morning in the woods with a gun in the hand, in the season of the deer
  stage(2)
  w.day, w.hour, w.who, w.dead, w.source, w.hit, w.pos = 28 * 27200 + 2, 8, HUNTER, {}, {}, {}, {}
  local X, C, tr, site, S = T.need("hunt"), T.need("course"), T.need("trail"), T.need("site"), T.need("S")
  local cfg = T.need("cfg") local was = {} for k, v in pairs(cfg) do was[k] = v end T.later(function() for k in pairs(cfg) do cfg[k] = was[k] end end)
  cfg.hunt = true
  local fake = {[HUNTER] = {}, [OTHER] = {}}
  T.fakeVh("model_key", function(e) if e == me() then return w.who end return tostring(e) end)
  T.fakeVh("model_name", function(k) return w.model and w.model[k] or "" end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return w.pos[tostring(e)] or w.here end) T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead[tostring(e)] == true end)
  T.fake("PED::IS_PED_HUMAN", function(e) return not (w.model and w.model[tostring(e)]) end) T.fake("PED::GET_PED_SOURCE_OF_DEATH", function(e) return w.source[tostring(e)] end)
  T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", function(e) return w.hit[tostring(e)] == true end) T.fake("PED::IS_PED_SHOOTING", function() return w.fires == true end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed or 0 end) T.fake("MISC::GET_WIND_SPEED", 2.0) T.fake("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", nil)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_HEALTH", function(e) return w.life and w.life[tostring(e)] or 200 end) T.fake("ENTITY::IS_ENTITY_A_PED", function(e) return w.human == e end)
  T.fakeVh("weapon", function() return w.gun ~= false and 0x1234567 or 0x5595784F end) T.fakeVh("aimed_entity", function() return w.aim end)
  T.fakeVh("marker_add", function(at) w.mark = at return 7 end) T.fakeVh("marker_remove", function() end)
  local may, called, dice, keep = S.mayCall, S.called, X.dice, S.keep
  S.mayCall, S.called, S.keep = function() return w.may == true end, function() end, function() return "0x1" end X.dice = function(a, b) return w.roll or a and b and a or 1 end
  T.later(function() S.mayCall, S.called, X.dice, S.keep = may, called, dice, keep X.forget() C.stop() tr.over() site.stopHike() end)
  for _, k in ipairs({HUNTER, OTHER}) do T.need("_ENV").vh.store.delete("hunt_" .. string.format("%X", k)) T.later(function() T.need("_ENV").vh.store.delete("hunt_" .. string.format("%X", k)) end) end
  T.set("lookAt", 0, "=hunt") T.set("who", nil, "=hunt") T.set("my", nil, "=hunt") T.set("law", nil, "=hunt") T.set("economyAt", -1e9)
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end empty() T.later(empty)
  X.forget() tr.over() site.stopHike() while T.panel() do T.answer() end T.purse(1000, 5000) T.mark()
  return X, C, tr, site
end
local function animal(model, x)                  -- some body that the mod takes for this animal
  local e = vh.spawn_ped(vh.find_model("a_m_y_aa_streetwear_casual_mixed_mid_00"), {x = 0, y = 0, z = 5}, 0)
  if not e then return nil end
  T.later(function() vh.delete(e) end)
  local k = tostring(e) w.model = w.model or {} w.model[k] = model w.pos[k] = {x = x or 40, y = 0, z = 5} w.people = w.people or {} w.people[#w.people + 1] = e
  return e
end
local function asks() local p = T.panel() return p and p.kind ~= "prompt" and p or nil end      -- a question, not a key at a place
local function falls(X, e, how)                  -- a shot, and it lies there
  T.set("lookAt", 0, "=hunt")
  X.tick(vh.ticks() + 2000) w.aim, w.fires = e, true X.shot() w.fires = false
  w.dead[tostring(e)] = true
  if how ~= "unclear" then w.source[tostring(e)] = me() end
  if how == "other" then w.source[tostring(e)] = w.someone end
  X.tick(vh.ticks())
end
local function use() T.answer("use") T.wait(80) end
T.case("a whole hunt: the course, the season, a deer, the pan", function()
  local X, C, tr, site = wild()
  T.ok("no licence yet", X.licence() == "none", X.licence())
  local no = C.start() T.ok("the course begins, paid once", no == nil and vh.cash() < 1000, tostring(no)) local paid = vh.cash()
  for i = 1, 6 do T.ok("question " .. i, T.panel() ~= nil and #T.panel().options == 3, T.notices()) T.answer(i == 1 and "2" or "1") T.wait(500) end
  T.ok("five of six: on to the field", X.my().theory == true and C.running() == nil, T.notices())
  w.road = 40 T.ok("not beside a road", tostring(C.field()):find("40 m") ~= nil) w.road = 200
  T.ok("three targets", C.field() == nil) T.wait(80) T.ok("they stand", w.list and #w.list == 3, w.list and #w.list)
  w.hit[tostring(me())] = true w.fires = true C.shot(vh.ticks()) w.fires = false C.shot(vh.ticks() + 700) T.wait(60) w.hit = {}
  local k, e = T.sent("course_done") T.ok("passed, and told", k == 1 and e.id == "hunting" and X.my().course == w.day and vh.cash() == paid, k) T.ok("the card is the licence", X.licence() == "valid")
  T.mark() T.emit("gun_law", {classes = {hunting = "none"}}) T.wait(60) T.ok("with Gun permits its class counts", X.licence() == "none") T.emit("gun_law", {classes = {hunting = "valid"}}) T.wait(60) T.ok("valid", X.licence() == "valid")
  T.emit("hunt_ask", {}) T.wait(60) local _, h = T.sent("hunt") T.ok("contract 10", h and h.licence == "valid" and #h.season > 8 and type(h.season[1].open) == "boolean" and #h.taken == 0, h and h.licence)
  falls(X, animal("crm_deer_whitetailed_m_00"))
  local f = X.fresh() T.ok("clearly yours, and fair", f and f.clear and #f.bad == 0, f and table.concat(f.bad, ",")) if not f then return end
  w.here = {x = 40, y = 0, z = 5} use() T.wait(5200)
  T.ok("meat and a head", X.portions() == 5 and #X.my().heads == 1 and #X.my().sins == 0, X.portions()) T.ok("one deer a day", X.judge("deer", w.here)[1] == "limit")
  w.here = {x = 0, y = 0, z = 5} T.need("my").food = 0
  if up() then T.mark() at_fire("cook") T.wait(8300) local n, fed = T.sent("fed") T.ok("it goes into the pan before the provisions", n == 1 and fed.food == 0.7 and X.portions() == 4 and T.need("my").food == 0, X.portions()) T.need("strike")(true) end
  do
    local on, had, real, b = false, X.portions(), vh.better, {} for k, v in pairs(type(real) == "table" and real or {}) do b[k] = v end b.running = function(id) if id == "needs" then return on end return real and real.running and real.running(id) end
    T.fakeVh("better", b) T.mark() local meat = {} for k, v in pairs(X.my().meat) do meat[k] = v end
    T.ok("no kitchen without the part Needs: you keep the meat", (X.home() or ""):find("part Needs", 1, true) ~= nil and X.portions() == had and T.sent("groceries") == 0, X.portions())
    on = true T.ok("with it the meat goes home", X.home() == nil and X.portions() == 0 and T.sent("groceries") == 1, X.portions()) X.my().meat = meat
  end
  T.ok("a kitchen wants to be found", X.sell() == "Go to a restaurant or a bar") T.set("shops", {{name = "Diner", kind = "food", x = 0, y = 10}}) local cash = vh.cash() T.mark()
  T.ok("sold", X.sell() == nil and vh.cash() > cash and X.portions() == 0 and T.sent("income") == 1, vh.cash() - cash) T.set("shops", {})
  w.who = OTHER T.ok("the other one has shot nothing, and has no course", X.my().course == nil and #X.my().taken == 0) w.who = HUNTER T.ok("and yours is still yours", X.my().course == w.day and #X.my().taken == 1)
end)
T.case("who did it: an unclear case is nobody's", function()
  local X = wild() X.my().course = w.day
  falls(X, animal("crm_panther_florida_m_00"), "unclear")
  local f = X.fresh() T.ok("asked, not blamed", f and not f.clear and #X.my().sins == 0 and T.told("Was it yours"), T.notices())
  X.tick(vh.ticks() + 250000) T.ok("nothing said: nothing written", X.fresh() == nil and #X.my().sins == 0 and #X.my().taken == 0 and T.sent("offence") == 0, tostring(X.fresh()) .. " " .. #X.my().sins .. " " .. #X.my().taken .. " " .. T.sent("offence"))
  w.someone = animal("crb_owl_barnamerican_00") falls(X, animal("crm_panther_florida_m_00"), "other") T.ok("somebody else's shot", X.fresh() == nil and #X.my().sins == 0)
  local e = animal("crm_panther_florida_m_00") X.tick(vh.ticks() + 4000) w.dead[tostring(e)] = true w.source[tostring(e)] = me() T.set("firedAt", -1e9, "=hunt") X.tick(vh.ticks()) T.ok("without a shot, a car for example: nothing", X.fresh() == nil and #X.my().sins == 0)
  animal(905, "crm_deer_whitetailed_m_00") w.mission = true falls(X, 905) T.ok("nothing in a mission", X.fresh() == nil) w.mission = nil
  T.need("cfg").hunt = false falls(X, animal("crm_deer_whitetailed_m_00")) T.ok("switched off: nobody asks", X.fresh() == nil and T.sent("offence") == 0) T.mark() T.emit("hunt_ask", {}) T.wait(60) T.ok("and no word about it", T.sent("hunt") == 0)
end)
T.case("a protected one: report it, or be found", function()
  local X = wild() X.my().course = w.day
  falls(X, animal("crm_panther_florida_m_00")) local f = X.fresh() T.ok("protected", f and f.clear and f.bad[1] == "protected") if not f then return end
  use() T.ok("what now?", T.panel() and T.panel().text:find("protected") ~= nil and #T.panel().options == 3, T.panel() and T.panel().text) local cash = vh.cash() T.answer("report") T.wait(60)
  T.ok("half, and no record", vh.cash() == cash - T.need("S").cost(300) and T.sent("offence") == 0 and T.sent("licence_set") == 0 and #X.my().sins == 0, cash - vh.cash())
  falls(X, animal("crm_panther_florida_m_00")) use() T.answer("leave") T.wait(60) T.ok("left lying", #X.my().sins == 1) w.roll = 1 T.mark() local words, sum = X.look(1) T.wait(60)
  local n, o = T.sent("offence") T.ok("found: all of it, the record, and the licence rests", n == 1 and o.grade == 2 and sum == T.need("S").cost(600) and T.sent("licence_set") == 1 and X.like(1).like < 0, words)
  T.mark() X.look(1) T.wait(60) T.ok("once", T.sent("offence") == 0)
  w.day = w.day + 18 T.ok("the season is over", X.season("deer") == false and X.judge("deer", w.here)[1] == "closed") falls(X, animal("crm_deer_whitetailed_m_00")) use() T.answer("keep") T.wait(60) T.ok("in the bag, and in the book", X.portions() == 5 and #X.my().sins == 1 and #X.my().heads == 0)
  T.mark() X.look(2) T.wait(60) T.ok("the meat stays with the rangers", X.portions() == 0 and T.sent("offence") == 1)
  w.area = "Mount Kalaga National Park" T.ok("not in a park", X.place(w.here):find("Kalaga") ~= nil) w.area = "Millport Forest" w.hour = 23 T.ok("no rabbits at night, boars yes", X.judge("rabbit", w.here)[1] == "night" and #X.judge("boar", w.here) == 0, table.concat(X.judge("boar", w.here), ",")) w.hour = 8
end)
T.case("a ranger comes to look", function()
  local X = wild() X.my().course = w.day w.may = true
  for _ = 1, 100 do X.tick(vh.ticks()) end T.wait(9300)
  T.ok("after a while with a gun in the wild", w.person ~= nil and T.panel() ~= nil and T.panel().text:find("Licence, please", 1, true) ~= nil, T.notices()) if not T.panel() then return end
  T.answer("show") T.wait(60) local i = X.which() T.ok("all in order, and remembered", X.like(i).met == 1 and X.like(i).like == 1 and T.told("All in order"), T.notices())
  w.person = nil for _ = 1, 100 do X.tick(vh.ticks()) end T.wait(100) T.ok("once a day", w.person == nil)
  X.like(i, 2) vh.after(0, X.visit) T.wait(9300) T.ok("known by now", T.panel() ~= nil and T.panel().text:find("again") ~= nil, T.panel() and T.panel().text) T.answer("ask") T.wait(60) T.ok("a tip", T.told("against the wind"), T.notices())
  T.mark() vh.after(0, X.visit) T.wait(9300) T.answer("walk") T.wait(60) T.ok("walking away is written down", T.sent("offence") == 1)
  X.like(i).away = nil T.mark() vh.after(0, X.visit) T.wait(9300) T.answer(nil, "closed") T.wait(60) T.ok("your back instead of an answer: overlooked once, and you hear it", T.sent("offence") == 0 and T.told("The next time it is written down"), T.notices())
  T.mark() vh.after(0, X.visit) T.wait(9300) T.answer(nil, "timeout") T.wait(60) T.ok("the second time it is a no", T.sent("offence") == 1 and select(2, T.sent("offence")).what == "Walked away from a ranger", T.notices())
  X.like(i).away = true T.mark() vh.after(0, X.visit) T.wait(9300) T.answer(nil, "scene") T.wait(60) T.ok("a scene in between is none", T.sent("offence") == 0 and not T.told("written down"), T.notices())
  w.here = {x = 0, y = 0, z = 5} T.mark() vh.after(0, X.visit) T.wait(100) X.forget() T.wait(9300) T.ok("a load in between: nobody asks anything", asks() == nil and T.sent("offence") == 0, tostring(asks() and asks().text) .. T.sent("offence"))
end)
T.case("a ranger who never reaches you", function()
  local X = wild() X.my().course = w.day w.may = true
  vh.after(0, X.visit) T.wait(300) T.ok("on the way", w.person ~= nil) local v = T.get("visit", "=hunt") if not v then return T.fail("nobody comes") end
  v.q.over = true T.wait(9300) T.ok("something happened to them: the next one can come", T.get("visit", "=hunt") == nil and T.panel() == nil)
end)
T.case("tracks, the wind, the wildlife office", function()
  local X, _, tr = wild()
  T.ok("none here: said so", tr.start() == nil and tr.running() == nil and T.told("from yesterday"), T.notices())
  while w.day % 3 ~= 2 do w.day = w.day + 1 end local deer = tostring(animal("crm_deer_whitetailed_m_00", 100)) T.ok("a trail", tr.start() == nil and tr.running() ~= nil and w.mark and w.mark.x == 30, w.mark and w.mark.x) use() T.wait(3200) T.ok("fresh, and where it went", T.told("Fresh. It went east"), T.notices())
  w.here = {x = 30, y = 0, z = 5} use() T.wait(3200) T.ok("now you stalk it", tr.running() and tr.running().stalk == true) if not tr.running() then return end
  T.ok("the wind has a side", math.abs(tr.blowsTo({x = 0, y = 0}, {x = 10, y = 0}) + tr.blowsTo({x = 0, y = 0}, {x = -10, y = 0})) < 1e-6)
  w.speed = 5 w.here = {x = 60, y = 0, z = 5} for _ = 1, 12 do tr.tick(vh.ticks()) end T.ok("running: it notices", tr.running() == nil and T.told("noticed you"), T.notices())
  w.speed = 0.5 w.pos[deer] = {x = 100, y = 0, z = 5} w.here = {x = 0, y = 0, z = 5} tr.start() local t = tr.running() t.stalk = true w.pos[deer] = {x = 20, y = 0, z = 5} for h = 0, 21, 3 do w.hour = h if tr.blowsTo(w.here, w.pos[deer]) < 0 then break end end
  T.mark() local cash = vh.cash() for _ = 1, 5 do tr.tick(vh.ticks()) end T.wait(60) T.ok("slowly, against the wind: close", tr.running() == nil and T.told("does not know"), T.notices()) T.ok("the order of the day is paid, once", vh.cash() > cash and T.sent("income") == 1 and tr.order().done == true, vh.cash() - cash)
  w.day = w.day + 1 cash = vh.cash() for i = 1, 6 do tr.saw(1000 + i, {"deer", "Deer"}) tr.saw(1000 + i, {"deer", "Deer"}) end T.ok("five different ones counted", tr.order().kind == "count" and tr.order().done and vh.cash() > cash, tr.order().n)
  w.day = w.day + 1 tr.photo(2) T.ok("a bad picture does not count", not tr.order().done) tr.photo(4) T.ok("a good one does", tr.order().done == true)
  w.life = {[deer] = 60} T.mark() T.ok("a hurt animal reported", tr.help() == nil and T.sent("deed") == 1) T.wait(60) T.ok("only once", type(tr.help()) == "string")
  local mine = tostring(animal("crm_deer_whitetailed_m_00", 30)) w.life = {[mine] = 60} T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", true) T.mark()
  T.ok("one you have shot yourself: they look for it, but it is no good deed", tr.help() == nil and T.sent("deed") == 0 and T.told("it was your shot"), T.notices())
end)
T.case("a camp site, a neighbour, a hike, mosquitoes, fish", function()
  local X, _, _, site = wild() w.hour = 19 w.area = "Grassrivers"
  T.emit("place_found", {["for"] = "outdoors-sights", list = {{name = "Three Toe Lake", kind = "sight", x = 0, y = 0, ground = 5}, {name = "Easy Hill", kind = "sight", x = 200, y = 0, ground = 5}, {name = "Cave", kind = "sight", x = 400, y = 0, ground = 5}, {name = "Pelican River", kind = "sight", x = 600, y = 0, ground = 5}, {name = "Mural", kind = "sight", x = 300, y = 0}}}) T.wait(60)
  w.road = 30 T.ok("at a site the road may be nearer", T.need("where")() == nil, tostring(T.need("where")())) T.need("my").gear = 2
  if not T.ok("it stands", up(), T.notices()) then return end T.wait(1700) T.ok("a box for the fee", T.panel() ~= nil and T.panel().text:find("fee") ~= nil) local cash = vh.cash() T.answer("pay") T.wait(60) T.ok("paid", camp().permit == true and vh.cash() < cash, cash - vh.cash())
  T.ok("the fee is the one of ever, $18 at the price level of now", cash - vh.cash() == T.need("S").cost(18) and T.need("cfg").fee == 18 and T.need("cfg").permit == 40, "paid $" .. cash - vh.cash())
  do                                              -- the fee is a setting
    T.need("strike")(true) T.slide("Fee at a camp site", 30) T.later(function() T.slide("Fee at a camp site", 18) end)
    T.need("my").wear = 100 up() T.wait(1700) local had = vh.cash()
    T.ok("set to $30: the box says so", T.panel() ~= nil and T.panel().options[1].right == "$" .. T.need("S").cost(30), T.panel() and tostring(T.panel().options[1].right))
    T.answer("pay") T.wait(60) T.ok("and that is what is paid", had - vh.cash() == T.need("S").cost(30), "paid $" .. had - vh.cash())
    T.slide("Fee at a camp site", 18) T.need("strike")(true) T.need("my").wear = 100 up() T.wait(1700) T.answer("pay") T.wait(60)
  end
  camp().since = vh.ticks() - 60000 site.neighbour() T.wait(100) T.ok("somebody at the next tent, and they wait", w.person ~= nil and w.person.text == "Say hello" and asks() == nil, tostring(w.person) .. " " .. tostring(T.panel() and T.panel().text) .. " " .. tostring(camp().site)) if not w.person then return end
  X.my().meat.deer = 2 T.mark() w.person.on_use() T.wait(60) T.answer("share") T.wait(60) T.ok("shared: a good deed, and an eye on the tent", X.portions() == 1 and T.sent("deed") == 1 and camp().watched == true, X.portions())
  camp().fire = nil T.mark() site.bites(vh.ticks() + 130000, false) T.wait(60) T.ok("mosquitoes", T.sent("calm") == 1 and T.told("mosquitoes")) site.buySpray() T.mark() site.bites(vh.ticks() + 300000, false) T.wait(60) T.ok("not with the spray", T.sent("calm") == 0) T.set("spray", 0, "=site")
  do local cash = vh.cash() site.buySpray() local again = site.buySpray() T.ok("the spray pressed twice: paid once, and the second press says why", cash - vh.cash() == T.need("S").cost(9) and again == "You smell of it already", "paid $" .. cash - vh.cash() .. ", " .. tostring(again)) T.set("spray", 0, "=site") end
  local wear = T.need("my").wear T.emit("storm_state", {state = "on", name = "x", level = 2}) T.wait(60) T.ok("a storm wears the gear", T.need("my").wear == wear - 20) T.ok("and nobody pitches in it", (function() T.need("strike")(true) return T.need("where")() end)() == "not in this storm") T.emit("storm_state", {state = "over"}) T.wait(60)
  T.emit("city_permit", {kind = "camping", till = w.day + 3}) T.wait(60) T.need("my").wear = 100 up() T.wait(1700) T.ok("the permit of the town: no fee", camp() and camp().permit == true and asks() == nil) T.need("strike")(true) T.set("permit", nil, "=site")
  T.ok("a hike of three", site.startHike() == nil and #site.hiking().list == 3 and site.hiking().list[1].name == "Easy Hill", site.hiking() and site.hiking().list[1].name)
  w.here = {x = 200, y = 0, z = 5} w.car = true site.walk() T.ok("the last steps are on foot", T.panel() == nil and T.told("on foot")) w.car = nil
  local stops = site.hiking().list for i, s in ipairs(stops) do w.here = {x = s.x, y = 0, z = 5} site.walk() T.wait(60) T.ok("stop " .. i, T.panel() ~= nil, T.notices()) T.answer(i == 1 and "look" or "go") T.wait(60) end
  T.ok("three stamps", site.hiking() == nil and X.my().stamps["Easy Hill"] ~= nil and X.my().hikes == 1) site.catch("bass", 1) site.catch("bass", 3) site.catch("bass", 2) T.ok("the big one stays in the log", X.my().fish.bass.n == 3 and X.my().fish.bass.best == 3)
end)
T.case("the app, every page", function()
  local X = wild() X.my().course = w.day X.my().meat.deer = 3 X.my().taken[1] = {animal = "deer", day = w.day} X.my().heads[1] = {animal = "deer", mark = 5, day = w.day, area = "x"} X.my().stamps.Cave = w.day
  for _, path in ipairs({"", "h", "s", "b", "f", "p", "nonsense"}) do local p = T.phone("trails", path) T.ok("page \"" .. path .. "\"", type(p) == "table" and #p > 0 and #p <= 80, p and #p) end
  local b = X.board(select(2, X.cycle())) T.ok("your deer is first", b[1].you == true and #b == 4) w.day = w.day + 16 T.set("day", nil, "=hunt") T.mark() local cash = vh.cash() X.tick(vh.ticks()) T.ok("the prize, once", vh.cash() > cash and T.sent("mail") == 1, vh.cash() - cash) T.set("day", nil, "=hunt") cash = vh.cash() X.tick(vh.ticks()) T.ok("not twice", vh.cash() == cash)
  do local bank = vh.bank() T.fakeVh("cash_add", function() return false, "the wallet is full" end) X.my().board = nil T.set("day", nil, "=hunt") X.tick(vh.ticks()) T.ok("a full wallet: into the account", vh.bank() > bank, vh.bank() - bank) end
  do                                              -- L6-51: neither took it, and the season was ticked off all the same
    local bank, add = vh.bank(), T.need("_ENV").vh.bank_add
    T.fakeVh("bank_add", function() return false, "not now" end) X.my().board = nil T.set("day", nil, "=hunt") T.mark() X.tick(vh.ticks())
    T.ok("neither the wallet nor the account takes it: the prize waits", X.my().board == nil and T.sent("mail") == 0 and vh.bank() == bank, tostring(X.my().board))
    T.fakeVh("bank_add", add) w.day = w.day + 1 X.tick(vh.ticks())
    T.ok("the next day it is paid, once", X.my().board ~= nil and vh.bank() > bank and T.sent("mail") == 1, vh.bank() - bank) bank = vh.bank()
    w.day = w.day + 1 X.tick(vh.ticks()) T.ok("and not again", vh.bank() == bank, vh.bank() - bank)
  end
end)
T.case("Economy says that life costs more: the row says what will be taken", function()
  T.emit("economy", {cost = 1.5, pay = 1}) T.wait(1300)
  local row = T.row("Provisions for three meals")
  T.ok("the new price", row and row.label:find("$36", 1, true) ~= nil, row and row.label)
  T.emit("economy", {cost = 1, pay = 1}) T.wait(1300)
end)

-- L6-50: you cook, sleep, drink your coffee or sit down on a hike, and the timer that gets you up again goes with the camp or with the part.
-- Last: the part starts anew here.
T.case("the camp or the part ends while you are in a posture", function()
  stage(2)
  T.ok("it stands", up()) if not camp() then return end
  at_fire("cook") T.ok("you squat at the stove", w.pose == "squat" and T.get("busy") == true, tostring(w.pose))
  w.mission = true tick() T.wait(50)
  T.ok("a mission begins: packed, and you are up", camp() == nil and w.pose == nil, tostring(w.pose))
  w.mission = nil T.wait(8200) T.set("busy", false)
  T.ok("it stands again", up()) if not camp() then return end
  T.need("F").morning(false) T.answer("stretch") T.wait(60)
  T.ok("the morning: you stretch", w.pose == "stretch", tostring(w.pose))
  local function runs() return T.need("running", "@better-life/main.lua").outdoors ~= nil end
  local function turn(on) T.need("switchPart", "@better-life/main.lua")("outdoors", on) T.till(2000, function() return runs() == on end) T.wait(200) end
  T.later(function() if not runs() then turn(true) end end)
  local gone = w.gone
  turn(false)
  T.ok("the part goes off: the camp is packed, and you are up", w.pose == nil and w.gone == gone + 3, tostring(w.pose) .. ", " .. w.gone - gone .. " things deleted")
  turn(true)
end)

T.case("a camper van asks what this place is", function()
  stage(1) local Q = T.need("site") T.keep(Q)
  local function ask() T.mark() T.emit("camp_site_ask", {from = "camper", x = 10, y = 10, z = 5}) T.wait(60) return select(2, T.sent("camp_site")) or {} end
  Q.at = function() end Q.mine = function() end Q.permit = function() end
  local v = ask() T.ok("nowhere: no name, no park, not free", v["for"] == "camper" and v.name == nil and v.park == nil and v.free == false, tostring(v.name))
  Q.at = function() return {name = "Cottonmouth Lake"} end v = ask() T.ok("a camp site and its fee", v.name == "Cottonmouth Lake" and v.fee and v.fee > 0 and v.free == false, tostring(v.fee))
  Q.permit = function() return 5 end v = ask() T.ok("with the permit of the town: free", v.free == true)
  Q.at = function() end w.area = "Millport Forest" v = ask() T.ok("the permit is not good everywhere", v.free == false)
  w.area = "Kalaga State Park" v = ask() T.ok("a park has its name", v.park == "Kalaga State Park" and v.free == true, tostring(v.park))
  Q.permit = function() end Q.mine = function() return {} end v = ask() T.ok("your own ground: free", v.free == true)
end)

-- Test of Camper van (docs/mod-tests.md): which vans count, the night, a camp site, wild camping and the knock, cooking, the box, clothes, and what becomes
-- of the things when the van is gone. The vans, the place and the clock are made up; nothing of yours is moved, and no night passes in your game.
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local MOTORHOME, VAN = "journey", "burrito"
local APPLE, ROPE = 0x0A11CE, 0x0B0B
local wait = T.need("_ENV").vh.wait
local w
-- The setting through its row: the page is built anew now and then, and a value put into the old table would be lost with it.
local function visits(v) T.slide("Wild camping: the police look in", v) T.wait(60) end
local function P() return T.get("panel") and T.panel() or nil end      -- a question of the van; its key is a panel as well
local function clear() if P() then T.answer() T.wait(60) end T.need("close")() end
local function here() return T.get("here") end
local function vans() return T.need("vans") end
local function car(id, model, x, more) local c = {id = id, name = "My " .. model, model = model, state = "parked", x = x, y = 0, z = 5, area = "Hamlet"} for k, v in pairs(more or {}) do c[k] = v end return c end
local function list(...) w.cars = {...} T.emit("my_cars", {from = "market", list = w.cars}) T.wait(60) end
local function look() T.need("look")(vh.ticks()) T.wait(60) T.need("build")() end
local function stage(...)                                    -- the vans that are yours; you stand at the first
  clear()
  T.later(function() T.need("save")() T.need("build")() end)      -- the first one in is the last one out: your own vans are back in their table by then
  w = {at = {x = 3, y = 0, z = 5}, hour = 22, day = 760001, bag = {[APPLE] = 4, [ROPE] = 12}, people = {}, wanted = 0, stands = {}, made = {}, left = {}, rows = {}, minutes = 0}
  local S = T.need("S") T.keep(S)
  for k, f in pairs({day = function() return w.day end, hour = function() return w.hour end, minute = function() return w.day * 1440 end, free = function() return true end, engaged = function() return w.engaged end, room = function() return 3 end, cost = function(v) return v end,
    area = function() return "Hamlet" end, me = function() return me() end, alive = function() return not w.dead end, there = function(e) return e ~= nil end, car = function(p) return w.seat and me() or nil end, pos = function(e) return w.at end, pose = function(_, p) w.pose = p end, still = function() w.pose = nil end,
    person = function(o) local q = {ped = me(), name = o.name, o = o} w.made[#w.made + 1] = q return q end, leave = function(q, _, how) if not q.over then q.over = true w.left[#w.left + 1] = how or "-" if q.o.gone then q.o.gone("over", q) end end end}) do S[k] = f end
  for _, name in ipairs({"vans", "back", "warned", "paid", "missing"}) do T.keep(T.need(name)) for k in pairs(T.need(name)) do T.need(name)[k] = nil end end
  T.set("cars", nil) T.set("here", nil) T.set("site", nil) T.set("night", nil) T.set("visit", nil) T.set("busy", false) T.set("siteAsk", 0) T.set("panel", nil)
  T.later(function() clear() T.set("here", nil) T.set("cars", nil) T.set("site", nil) T.set("night", nil) T.set("visit", nil) end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed or 0 end) T.fake("PED::IS_PED_IN_COMBAT", function() return w.fight or false end)
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7) T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function(_, id) return w.bag[id] or 0 end)
  T.fake("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function() return {x = 1, y = 1, z = 5} end) T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", true)
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", function(h, m) w.minutes = w.minutes + h * 60 + m end) T.fake("CLOCK::SET_CLOCK_TIME", nil) T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.fakeVh("mission", function() return w.mission == true end) T.fakeVh("dim", function(a) w.dark = a return true end) T.fakeVh("nearby_people", function() return w.people end)
  T.fakeVh("nearby_vehicles", function() return w.empty and {} or {me()} end) T.fakeVh("model_key", function() return 5 end) T.fakeVh("model_name", function() local c = w.cars and w.cars[1] return c and (w.bare and c.model or "'83 Some Name (" .. c.model .. ")") end)      -- as the game says it (424, 2026-12-27)
  T.fakeVh("goods", function(group) return group == "food" and {{hash = APPLE, name = "Apple"}} or group == "tools" and {{hash = ROPE, name = "Rope"}} or {} end)
  T.fakeVh("take_item", function(id, k) if w.locked then return false, "the save is locked" end w.bag[id] = (w.bag[id] or 0) - k return true end)
  T.fakeVh("give_item", function(id, k) if w.locked then return false, "the save is locked" end w.bag[id] = (w.bag[id] or 0) + k return true end)
  T.fakeVh("row", function(tab, row) w.rows[#w.rows + 1] = tab .. "/" .. row return not w.noRow, "no such row" end)
  T.fakeVh("wait", function(ms) return wait(math.max(50, ms // 10)) end)
  T.fakeVh("better", {running = function(id) return id == "home" and w.home == true end, level = 2})
  T.purse(2000) list(...) look() visits(0) T.mark()
end
local function luck(v) local was = math.random math.random = function(a, b) if not a then return v / 100 elseif a == 100 and not b then return v end return b and a or 1 end T.later(function() math.random = was end) end
local function menu(id) T.need("menu")() T.wait(60) if id then T.answer(id) T.wait(260) end return P() end
local function night() menu("sleep") T.till(6000, function() return T.sent("slept") > 0 end) T.wait(400) return select(2, T.sent("slept")) end

T.case("which van is a home", function()
  stage(car("a", MOTORHOME, 0), car("b", "blista2", 0))
  T.ok("a motorhome is ready as it is", here() and here().id == "a" and vans().a and vans().a.fit == true, T.says("Your van"))
  T.ok("an ordinary car is none", vans().b == nil)
  T.ok("its key is there on foot", here().prompt ~= nil) w.seat = true list(car("a", MOTORHOME, 0, {state = "you"})) look()
  T.ok("in the seat the key goes, the row stays", here() and here().prompt == nil and menu() ~= nil) T.answer("no")
  w.seat = nil w.at = {x = 60, y = 0, z = 5} look() T.ok("60 m away there is none", here() == nil and T.says("Your van") == "none near you", T.says("Your van"))
  stage(car("a", MOTORHOME, 0, {state = "stolen"})) T.ok("a stolen one is not there", here() == nil)
  stage(car("c", VAN, 0)) T.ok("a van is not fitted out", here() and vans().c == nil and here().prompt == nil, T.says("Your van"))
  T.press("Fit it out, $850") T.wait(60) T.ok("$850, and it is a home", vans().c and vans().c.fit == true and T.purse() == 1150 and T.told("has a bed"), T.notices()) look() T.ok("now with its key", here().prompt ~= nil)
  stage(car("c", VAN, 0)) T.purse(100) T.press("Fit it out, $850") T.wait(60) T.ok("not without the money", vans().c == nil and T.purse() == 100 and T.told("not bought"), T.notices())
end)

T.case("a night in the van", function()
  stage(car("a", MOTORHOME, 0)) local s = night()
  T.ok("nine hours until seven", s and math.abs(s.hours - 9) < .01 and s.place == "camper" and w.minutes == 540, s and s.hours) T.ok("dark, and light again", w.dark == 0, w.dark)
  T.ok("one night more", vans().a.nights == 1, vans().a.nights)
  stage(car("a", MOTORHOME, 0)) w.home = true menu("sleep") T.ok("Home and sleep does it when it runs", T.sent("camper_sleep") == 1 and T.sent("slept") == 0 and w.minutes == 0)
  T.emit("slept", {from = "home", hours = 8, good = 1, place = "camper"}) T.wait(60) T.ok("and the night counts here, too", vans().a.nights == 1, vans().a.nights)
  for _, x in ipairs({{"wanted", 2, "police are after you"}, {"mission", true, "mission"}, {"fight", true, "fighting"}, {"engaged", "work", "not now"}}) do
    stage(car("a", MOTORHOME, 0)) if x[1] == "fight" then w.people = {me()} end w[x[1]] = x[2] T.need("sleep")() T.wait(100) T.ok("no: " .. x[3], T.told(x[3]) and w.minutes == 0 and not T.get("busy"), T.notices())
  end
  stage(car("a", MOTORHOME, 0, {state = "you"})) w.seat, w.speed = true, 9 T.need("sleep")() T.wait(100) T.ok("no: while it rolls", T.told("stop first") and w.minutes == 0, T.notices())
end)

T.case("a camp site", function()
  stage(car("a", MOTORHOME, 0)) T.set("siteAsk", 0) look() T.ok("Outdoors is asked", T.sent("camp_site_ask") == 1, T.sent("camp_site_ask"))
  local function site(more) local v = {from = "outdoors", ["for"] = "camper", name = "Cottonmouth Lake", fee = 18, free = false} for k, x in pairs(more or {}) do v[k] = x end T.emit("camp_site", v) T.wait(60) end
  site() visits(60) T.ok("the page says the fee", T.says("This place") == "Cottonmouth Lake, $18 a night", T.says("This place"))
  night() T.ok("$18, and nobody comes", T.purse() == 1982 and #w.made == 0 and T.need("risk")() == 0, "$" .. T.purse())
  T.wait(100) night() T.ok("once a day", T.purse() == 1982, "$" .. T.purse())
  stage(car("a", MOTORHOME, 0)) site() T.purse(5) T.need("sleep")() T.wait(100) T.ok("no money, no night", w.minutes == 0 and T.told("wants its fee first"), T.notices())
  stage(car("a", MOTORHOME, 0)) site({free = true}) night() T.ok("with the permit, or on your own ground: nothing", T.purse() == 2000, "$" .. T.purse())
  stage(car("a", MOTORHOME, 0, {home = true})) visits(60) T.ok("beside your home nobody minds", T.need("risk")() == 0, T.says("This place"))
end)

T.case("wild camping", function()
  stage(car("a", MOTORHOME, 0)) visits(20)
  T.ok("20 % out here", T.need("risk")() == 20, T.need("risk")()) w.people = {1, 2, 3, 4, 5, 6} T.ok("twice that where many people are", T.need("risk")() == 40, T.need("risk")()) w.people = {}
  luck(1) night() T.till(9000, function() return #w.made > 0 end) T.wait(100)
  T.ok("in the morning somebody knocks", #w.made == 1 and w.made[1].o.name == "Officer" and P() ~= nil, #w.made)
  T.answer("pay") T.wait(60) T.ok("$60, and they go", T.purse() == 1940 and w.left[1] == "walk" and T.get("visit") == nil and T.sent("offence") == 0, "$" .. T.purse())
  T.ok("they remember the place", #T.need("warned") == 1 and T.need("risk")() == 60, T.need("risk")())
  T.wait(100) T.need("knock")() T.wait(60) T.ok("the same excuse twice is none", P() and P().options[2].why ~= nil) T.answer("no") T.wait(60)
  T.ok("to say no is written down", T.sent("offence") == 1 and T.purse() == 1940, T.notices())
  stage(car("a", MOTORHOME, 0)) visits(20) T.mark() T.need("knock")() T.wait(60) T.answer(nil, "scene") T.wait(60)
  T.ok("a scene in the middle of it: they go, and nothing is written down", T.sent("offence") == 0 and T.get("visit") == nil and #T.need("warned") == 0 and w.left[#w.left] == "walk", T.notices())
  stage(car("a", MOTORHOME, 0)) visits(20) T.emit("camp_site", {["for"] = "camper", park = "Kalaga Park", fee = 18}) T.wait(60) T.ok("a park: more likely", T.need("risk")() == 30, T.need("risk")())
  T.need("knock")() T.wait(60) T.ok("and it is the ranger", w.made[1] and w.made[1].o.name == "The ranger", "") luck(1) T.answer("tired") T.wait(60) T.ok("too tired: let off once", T.purse() == 2000 and T.told("this time"), T.notices())
  stage(car("a", MOTORHOME, 0)) visits(0) T.ok("set to 0: nobody ever", T.need("risk")() == 0)
  stage(car("a", MOTORHOME, 0)) w.mission = true T.need("knock")() T.wait(60) T.ok("nobody knocks in a mission", #w.made == 0)
end)

T.case("cooking and clothes", function()
  stage(car("a", MOTORHOME, 0)) T.need("cook")() T.wait(60) T.ok("nothing to cook", T.told("nothing left") and T.sent("fed") == 0, T.notices())
  T.press("Provisions for three meals, $24") T.wait(60) T.ok("three meals for $24", vans().a.food == 3 and T.purse() == 1976, vans().a.food)
  menu("cook") T.ok("you squat down at the stove", w.pose == "squat", tostring(w.pose)) T.till(12000, function() return T.sent("fed") > 0 end) T.wait(60)
  T.ok("one meal less, and you are fed", vans().a.food == 2 and T.sent("fed") == 1 and w.pose == nil, vans().a.food) local _, f = T.sent("fed") T.ok("no alcohol in it", f and f.alcohol == nil)
  for _ = 1, 2 do T.need("provisions")() T.wait(30) end T.need("provisions")() T.wait(60) T.ok("nine at most", vans().a.food == 8 and T.told("full"), vans().a.food)
  menu("dress") T.ok("the wardrobe of the menu", w.rows[1] == "Look/Wardrobe studio", tostring(w.rows[1])) w.noRow = true menu("dress") T.ok("or why not", T.told("does not open"), T.notices())
end)

T.case("the box", function()
  stage(car("a", MOTORHOME, 0)) menu("box") T.ok("it is empty", P() and P().text:find("empty") ~= nil, P() and P().text) T.answer("in") T.wait(60)
  T.ok("what you carry", P() and #P().options == 2 and P().options[2].text == "Rope", P() and #P().options) T.answer("2") T.wait(100)
  T.ok("ten at a time", w.bag[ROPE] == 2 and vans().a.box[1].n == 10 and T.told("10 x Rope"), w.bag[ROPE]) T.till(2000, function() return P() ~= nil end) T.answer("1") T.wait(100)
  T.ok("and out again", w.bag[ROPE] == 12 and #vans().a.box == 0, w.bag[ROPE]) T.till(2000, function() return P() ~= nil end) T.answer("no")
  w.locked = true T.need("store")() T.wait(60) T.answer("1") T.wait(60) T.ok("a locked save: nothing moves, and it says so", w.bag[APPLE] == 4 and #vans().a.box == 0 and T.told("locked"), T.notices()) w.locked = nil
  vans().a.box = {{hash = "0xB0B", name = "Rope", n = 29}} T.need("store")() T.wait(60) T.answer("1") T.wait(60) T.ok("only as many as there is room", vans().a.box[2] and vans().a.box[2].n == 1 and w.bag[APPLE] == 3, w.bag[APPLE])
end)

T.case("when the van is gone", function()
  local function full(id) vans()[id].box = {{hash = "0xB0B", name = "Rope", n = 3}} end
  stage(car("a", MOTORHOME, 0)) full("a") T.emit("garage_gone", {id = "a", why = "sold"}) T.wait(60)
  T.ok("sold: you took your things out", vans().a == nil and T.told("you took your things out") and T.need("back")[1].n == 3, T.notices()) T.need("give")(vh.ticks()) T.ok("they come into your bag", w.bag[ROPE] == 15 and #T.need("back") == 0, w.bag[ROPE])
  stage(car("a", MOTORHOME, 0)) full("a") T.emit("garage_gone", {id = "a", why = "seized"}) T.wait(60) T.ok("seized: gone, and it says what", vans().a == nil and T.told("with it: 3 x Rope") and #T.need("back") == 0, T.notices())
  stage(car("a", MOTORHOME, 0)) full("a") list(car("a", MOTORHOME, 0, {state = "stolen", x = false})) T.ok("stolen: it says what is in it", T.told("is stolen, and your things are in it: 3 x Rope"), T.notices()) T.mark()
  list(car("a", MOTORHOME, 0)) T.ok("found: they are still there", T.told("still in it") and vans().a.box[1].n == 3, T.notices())
  list(car("a", MOTORHOME, 0, {state = "stolen", x = false})) list() T.ok("one list without it is no proof", vans().a ~= nil) for id in pairs(T.need("missing")) do T.need("missing")[id] = vh.ticks() - 20000 end T.mark() T.wait(1500)
  T.ok("stolen for good: gone with it", vans().a == nil and T.told("with it: 3 x Rope") and #T.need("back") == 0, T.notices())
  stage(car("a", MOTORHOME, 0)) full("a") T.emit("garage_gone", {id = "a", why = "undone"}) T.wait(60) T.ok("an older save: without a word", vans().a == nil and T.notices() == "" and #T.need("back") == 0, T.notices())
  stage(car("a", MOTORHOME, 0), car("c", VAN, 500)) vans().c = {model = VAN, name = "The other", fit = true, box = {}, food = 0, nights = 0} full("a") T.ok("each van has its own box", #vans().c.box == 0 and #vans().a.box == 1)
end)

-- What only the game can tell (question 424): the three motorhomes and how a night beside one looks. A vehicle of ours for a moment, nothing is bought.
T.case("the name the game gives a van", function()
  stage(car("a", MOTORHOME, 0)) T.ok("a name with the file's name behind it", here() and here().id == "a", T.says("Your van"))
  w.bare = true T.need("close")() look() T.ok("the file's name alone", here() and here().id == "a", T.says("Your van"))
  w.bare = nil T.fakeVh("model_name", function() return "'95 Trotter (trotter)" end) T.need("close")() look() T.ok("another motorhome in its place is not yours", here() == nil, T.says("Your van"))
end)

T.case("in the game: the camper vans", function()
  if T.rehearsal then return T.skip("the camper vans", "only in the game") end
  local S, n, p = T.need("S"), vh.native, me()
  T.keep(S) S.engaged = function() end
  if not p or S.car(p) then return T.skip("the camper vans", "you are not on foot") end
  local at, h, made = S.pos(p), n("ENTITY::GET_ENTITY_HEADING", p), nil
  local function off() if made and S.there(made) then vh.delete(made) end made = nil end T.later(off)
  T.need("close")()                               -- the key of the van that the cases before made up
  local cam
  local function noCam() if cam then n("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) n("CAM::DESTROY_CAM", cam, false) cam = nil end end T.later(noCam)
  local function shot(name, a, b)                 -- seen from a place beside the van: x to its right, y to its front, z up
    local function to(q) return n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", made, {x = q[1], y = q[2], z = q[3]}) end
    local from, on = to(a), to(b)
    if not from or not on then return T.shot(name) end
    cam = n("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    n("CAM::SET_CAM_ACTIVE", cam, true) n("CAM::SET_CAM_FOV", cam, 60.0) n("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    n("CAM::SET_CAM_COORD", cam, from, false) n("CAM::POINT_CAM_AT_COORD", cam, on) T.wait(500) T.shot(name) noCam()
  end
  for _, model in ipairs({"journey", "moocher", "trotter"}) do
    local key, d = vh.find_model(model), model == "trotter" and 5 or 9 made = key and vh.spawn_vehicle(key, {x = at.x - math.sin(h) * d, y = at.y + math.cos(h) * d, z = at.z + 0.5}, h + math.pi / 2) T.game(model .. " can be made", made ~= nil and made ~= 0)
    if made and made ~= 0 then
      T.wait(3000) T.value(model .. ": seats", tostring(n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", made))) shot(model .. " from the side", {7.5, 1.0, 1.4}, {0.0, 0.0, 0.6})
      for d = 0, 5 do pcall(n, "VEHICLE::SET_VEHICLE_DOOR_OPEN", made, d, false, true) end T.wait(1200) shot(model .. " with every door open", {5.5, 2.5, 1.2}, {0.0, 0.5, 0.6}) shot(model .. " the other side", {-5.5, 2.5, 1.2}, {0.0, 0.5, 0.6}) shot(model .. " from behind", {1.0, -7.5, 1.4}, {0.0, 0.0, 0.6}) shot(model .. " through the door", {2.2, 0.8, 0.9}, {-1.0, -1.5, 0.6}) T.look("is there a way in beside the seats, and an inside behind it?", "pictures '" .. model .. " with every door open', 'the other side', 'from behind' and 'through the door'")
    end
    if model ~= "trotter" then off() T.wait(800) end
  end
  if not made then return end
  local c = S.pos(made) T.later(function() T.need("save")() T.need("build")() end) T.keep(T.need("vans")) T.keep(T.need("warned")) visits(0) T.later(function() T.set("cars", nil) T.need("close")() T.emit("my_cars_ask", {}) end)
  T.fakeVh("better", {running = function() return false end, level = 2}) for _ = 1, 8 do                 -- Market apps may say its own list in between
    T.emit("my_cars", {from = "market", list = {{id = "probe", name = "The probe", model = "trotter", state = "parked", x = c.x, y = c.y, z = c.z, area = "here"}}})
    if T.till(1300, function() return T.get("here") ~= nil and T.get("here").id == "probe" end) then break end
  end
  local near = {} for _, e in ipairs(vh.nearby_vehicles(30, 32)) do near[#near + 1] = string.format("%s %.1f m", tostring(vh.model_name(vh.model_key(e) or 0)), S.far(S.pos(e), c)) end
  T.value("the vehicles near you, by the distance from the van", #near .. ": " .. table.concat(near, ", "))
  T.value("what the part knows", string.format("cars %s, the van %.1f m from you, in a car %s, mission %s", type(T.get("cars")), S.far(S.pos(p), c), tostring(S.car(p) ~= nil), tostring(vh.mission())))
  T.game("the part finds it", T.get("here") ~= nil and T.get("here").id == "probe", T.says("Your van")) T.shot("the key at its side")
  if not T.get("here") then return end
  T.need("menu")() T.wait(1200) T.game("its menu opens", P() ~= nil) T.shot("what to do at the van") T.answer("no") T.wait(500)
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", nil) T.fake("CLOCK::SET_CLOCK_TIME", nil) T.fakeVh("give_item", function() return false end) T.need("sleep")() T.wait(2500) T.shot("the night") T.till(12000, function() return not T.get("busy") end) T.wait(2500)
  T.game("light again, and you stand where you stood", not T.get("busy") and S.far(S.pos(p), at) < 3, string.format("%.1f m", S.far(S.pos(p), at))) T.shot("the morning")
  T.need("knock")() T.wait(4000) T.game("an officer stands at its side", T.get("visit") ~= nil) T.shot("somebody knocks") T.answer("no") T.wait(1500)
end)

T.case("a loaded save", function()
  stage(car("a", MOTORHOME, 0)) vans().a.box = {{hash = "0xB0B", name = "Rope", n = 3}} T.need("save")() vans().a.box[1].n = 9
  local old = {} for _, name in ipairs({"vans", "back", "warned"}) do old[name] = T.need(name) end
  T.later(function() for name, t in pairs(old) do T.set(name, t) end end)      -- loading makes new tables; the old ones are filled again after this
  T.need("load_")() T.ok("the box is as that save has it", T.need("vans").a.box[1].n == 3, T.need("vans").a.box[1].n)
  T.emit("save_loaded", {}) T.wait(60) T.ok("and nothing is held to be gone before the new list is there", T.need("vans").a ~= nil and T.get("cars") == nil and next(T.need("missing")) == nil and T.notices() == "", T.notices())
end)

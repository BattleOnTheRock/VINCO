-- Test of My plane (docs/mod-tests.md): the licence, buying, standing where it was left, the rent and the chain, marks and the tow, ground of
-- your own, the pass at the gate and what ends it, the examination, one hangar each. The planes are real cars of which the test says where
-- they stand; the police and their stars are the test's own. The last cases measure in the game, and they end as they began.
local FIXED, LOCK, MOST, IGNORE = "VEHICLE::SET_VEHICLE_FIXED", "VEHICLE::SET_VEHICLE_DOORS_LOCKED", "PLAYER::SET_MAX_WANTED_LEVEL", "PLAYER::SET_POLICE_IGNORE_PLAYER"
local spawn, delete, name = vh.spawn_vehicle, vh.delete, vh.model_name       -- the menu's own, not the ones of a case
local w
local H = T.need("H")
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function data() return T.need("get")() end
local function first() return data().list[1] end
local function at(x, y, z) w.x, w.y, w.z = x, y, z or 0 end
local function field(id) for _, f in ipairs(T.need("FIELDS")) do if f.id == id then return f end end end
local KEYS = {"deal", "hangar", "hangar_jason", "hangar_lucia", "hangar_taken", "receipts"}
local function of(e) for _, c in ipairs(w.cars) do if c.e == e then return c end end end
local function stage(licence)
  w = {x = 0, y = 0, z = 0, day = 100, minute = 600, most = 5, stars = 0, cars = {}, spawns = {}, deleted = 0, player = "player_jason", hit = 60000}
  local real = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local kept = {} for _, k in ipairs(KEYS) do kept[k] = vh.store.get(k) if k ~= "receipts" then vh.store.delete(k) end end
  for i = 1, 2 do w.cars[i] = {e = spawn(vh.find_model("sultan"), {x = real.x + 8 * i, y = real.y + 4, z = real.z + .5}, 0), gone = true} end
  local cars = w.cars
  H.gate.lift("a test") H.gate.mend() H.exam.stop() H.world.forget()
  T.later(function()
    H.gate.lift("the test is over") H.exam.stop() H.world.forget() T.set("data", nil)
    for _, c in ipairs(cars) do if c.e then delete(c.e) end end
    for _, k in ipairs(KEYS) do vh.store.set(k, kept[k]) end
  end)
  T.set("data", nil) T.set("own", nil) T.set("ownAt", nil) T.set("askedAt", -1e9) T.set("licAt", -1e9) T.set("econAt", -1e9) T.set("started", vh.ticks() - 60000)
  T.set("busy", false, "=world") T.set("fresh", 0, "=world") T.set("gone", {}, "=world") T.set("kept", {}, "=world") T.set("starAt", -1e9, "=gate") T.set("after", nil, "=gate") T.set("sent", nil, "=gate") T.set("outside", {}, "=gate") T.set("asking", nil, "=gate")
  T.fakeVh("mission", function() return w.story == true end) T.fakeVh("units", function() return "metric" end)
  T.fakeVh("model_name", function(key) if key == vh.model_key(me()) then return w.player, "ped" end return name(key) end)
  T.fakeVh("road_near", function(v) return w.road and w.road(v) or nil end) T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end)
  T.fakeVh("street", function() return nil, nil, "Test Field", nil end) T.fakeVh("world_to_screen", function() if w.sees then return 0.5, 0.5 end end)
  T.fakeVh("row_state", function(_, row) return true, w.rows == row end) T.fakeVh("aimed_entity", function() return nil end) T.fakeVh("spawn_ped", function() return nil end)
  T.fakeVh("marker_add_for", function() return 77 end) T.fakeVh("marker_add", function() return 78 end) T.fakeVh("marker_remove", function() return true end)
  T.fakeVh("spawn_vehicle", function(_, p, h)
    if w.refuse then return nil end
    w.spawns[#w.spawns + 1] = p
    for _, c in ipairs(w.cars) do if c.gone then c.x, c.y, c.z, c.h, c.gone, c.body, c.engine, c.wreck, c.wet, c.seat, c.speed = p.x, p.y, p.z - 1 - (w.falls or 0), h, false, 1.0, 1.0, false, false, false, 0 return c.e end end
  end)
  T.fakeVh("delete", function(e) local c = of(e) if c then w.deleted = w.deleted + 1 c.gone = true end return true end) T.fakeVh("release", function(e) local c = of(e) if c then c.gone = true end return true end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) local c = e ~= nil and of(e) return e ~= nil and not (c and c.gone) end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) local c = of(e) return c and c.wreck or false end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) local c = of(e) if c then return {x = c.x, y = c.y, z = c.z} end return {x = w.x, y = w.y, z = w.z} end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function(e) local c = of(e) return c and c.h or 0 end) T.fake("ENTITY::GET_ENTITY_SPEED", function(e) local c = of(e) return c and c.speed or 0 end)
  T.fake("ENTITY::IS_ENTITY_IN_WATER", function(e) local c = of(e) return c and c.wet or false end) T.fake("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", 0) T.fake("ENTITY::GET_ENTITY_UPRIGHT_VALUE", function() return w.slope or 1.0 end)
  T.fake("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", 1.0) T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false)
  local function seat() for _, c in ipairs(w.cars) do if c.seat and not c.gone then return c.e end end return w.other end
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return p == me() and seat() or nil end) T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(e) return e == seat() and me() or nil end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function(e) return of(e).body end) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function(e) return of(e).engine end)
  T.fake("VEHICLE::SET_VEHICLE_BODY_HEALTH", function(e, v) of(e).body = 0.2 + 0.8 * v end) T.fake("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", function(e, v) of(e).engine = math.max(0, 5 * v - 4) end)
  T.fake("VEHICLE::IS_VEHICLE_STOLEN", function(e) return w.stolen == true end)
  for _, k in ipairs({FIXED, LOCK, "VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER", "VEHICLE::SET_VEHICLE_IS_STOLEN", "VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "ENTITY::FREEZE_ENTITY_POSITION", IGNORE, "PLAYER::CLEAR_PLAYER_WANTED_LEVEL"}) do T.fake(k, nil) end
  T.fake("PLAYER::GET_MAX_WANTED_LEVEL", function() return w.most end) T.fake(MOST, function(v) w.most = v end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end)
  T.fake("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", function(_, v) w.stars = math.min(w.most, v) end) T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() w.stars = 0 end) T.fake("LAW::GET_WANTED_SCORE", 0)
  T.fake("PED::IS_PED_SHOOTING", function() return w.shoots == true end) T.fake("PED::IS_PED_IN_MELEE_COMBAT", function() return w.fights == true end) T.fake("PLAYER::_0xA165B007F6008060", function() return w.hit end)
  local S = T.need("S") T.keep(S) S.day = function() return w.day end S.minute = function() return w.day * 1440 + w.minute end S.cost = function(v) return math.floor(v) end
  T.need("whose").check()
  if licence ~= false then data().exam.passed = 1 end
  T.purse(1000, 2000000) T.mark()
end
local function near(id, d) local f = field(id) at(f.x + (d or f.r + 100), f.y, f.z) return f end
local function buy(model, id) local f, k = field(id or "ambrosia"), T.need("kind")({model = model or "duster"}) T.need("buy")(k, f) return first() end
local function comes(p) return T.till(20000, function() return not p.waits and H.world.is(p) end) end
local function there(p) return of(H.world.entity(p)) end
local function shown(id) near(id, 0) at(field(id).x + 100, field(id).y, field(id).z) data().shown[id] = true end

T.case("real airfields and planes", function()
  local bad, ids = {}, {} for _, f in ipairs(T.need("FIELDS")) do if ids[f.id] or f.r < 20 or f.rent <= 0 or f.name == "" then bad[#bad + 1] = f.id end ids[f.id] = true end
  T.ok("ten airfields, the water, eight helipads", #T.need("FIELDS") == 19 and #bad == 0, #T.need("FIELDS") .. " " .. table.concat(bad, ","))
  T.ok("the air station of the military is not among them", not ids.zero and not ids.milezero)
  for _, a in ipairs(H.APRONS) do local f = field(a.name) T.ok("a hangar on the grounds: " .. a.id, f ~= nil and H.flat(a, f) < f.r) end
end)
T.case("fuel", function()
  local ENGINE = "VEHICLE::SET_VEHICLE_ENGINE_ON" local function sec(k) for _ = 1, k do T.need("burn")() end T.wait(30) end local running, air, high = true, false, 1.0
  stage() T.later(function() T.need("F").rest() T.toggle("Fuel for my planes", false) end) T.fake(ENGINE, function(_, on) running = on end) T.fake("ENTITY::IS_ENTITY_IN_AIR", function() return air end) T.fake("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", function() return high end)
  local p = buy() near("ambrosia", 300) comes(p) if not H.world.is(p) then return T.ok("the plane is there", false) end local c = there(p) c.seat = true
  sec(2) T.ok("off: nothing is counted", p.fuel == nil and T.says("Fuel") == "not counted" and T.called(ENGINE) == 0, T.says("Fuel")) T.toggle("Fuel for my planes", true)
  p.fuel = .5 w.story = true sec(30) T.ok("in a mission: nothing is used up", p.fuel == .5, p.fuel) w.story = false
  air, high, c.speed, p.fuel = true, 400, 60, .1002 T.mark() sec(1) T.ok("under 10 %: a word", T.told("Make for an airfield"), T.notices())
  p.fuel = .0001 T.mark() sec(1) T.ok("empty in the air: said", T.told("Land now"), T.notices()) c.speed = 0 sec(8) T.ok("and never switched off up there, not even standing still", running == true and T.called(ENGINE) == 0)
  air, high = false, 3.6 sec(7) T.ok("3.6 m up: not yet", running == true) high = 1.0 sec(3) T.ok("three seconds on the ground: it still runs", running == true) sec(4) T.ok("then it stays off", running == false)
  high, air = 30, true sec(1) T.ok("lifted into the air: it runs again", running == true) high, air = 1.0, false sec(7)
  at(c.x, c.y) T.fakeVh("cash", function() return 0 end) local had = vh.bank() T.press("Refuel") T.wait(200) T.ok("on the airfield: full, $1,200", had - vh.bank() == 1200 and p.fuel > .99 and running == true, had - vh.bank())
  c.x, c.y = 90000, 90000 at(90000, 90000) T.mark() T.press("Refuel") T.ok("in the open: only an empty one", T.told("only when the tank is empty"), T.notices()) p.fuel = 0 had = vh.bank() T.press("Refuel") T.wait(200) T.near("a quarter for twice the price", had - vh.bank(), 600, 1) T.ok("a quarter", p.fuel > .24 and p.fuel <= .25, p.fuel)
  T.ok("a helicopter: $900", T.need("F").price({fuel = 0}, "heli") == 900) at(0, 0) T.mark() T.press("Refuel") T.ok("not from afar", T.told("go to your plane first"), T.notices()) at(c.x, c.y)
  p.fuel = 0 sec(7) T.ok("empty again", running == false) c.seat = false sec(1) T.ok("you get out: nothing is held", running == true)
end)
T.case("no licence, no plane, and the way there", function()
  stage(false)
  T.press("Buy the Duster") T.wait(100) T.ok("not without the licence", T.panel() == nil and T.told("You need a pilot licence"), T.notices())
  local p, words = T.phone("hangar", "") T.ok("the app says why and what comes next", words:find("You need a pilot licence", 1, true) ~= nil and words:find("To the examination", 1, true) ~= nil and words:find("school plane", 1, true) ~= nil, words)
  T.emit("economy", {licences = {pilot = false}}) T.wait(50) local _, _, step = T.need("licence")() T.ok("with Economy it is their test", step.text == "To the licence office") step.open() T.ok("and their page opens", (select(2, T.sent("web_do"))).act == "pilot")
  T.emit("economy", {licences = {pilot = 3}}) T.wait(50) T.ok("theirs counts", T.need("licence")() == true)
  T.emit("licence", {kinds = {pilot = "valid"}, classes = {pilot = "none"}}) T.wait(50) T.ok("the driving school has the last word", T.need("licence")() == false)
  T.need("H").licence() local _, why, s = T.need("licence")() s.open() T.ok("and it opens the wallet", (select(2, T.sent("web_do"))).from == "licence" and why == "You need a pilot licence", why)
  T.emit("licence", {kinds = {pilot = "suspended"}, classes = {pilot = "suspended"}}) T.wait(50) _, why = T.need("licence")() T.ok("suspended is said", why == "Your pilot licence is suspended", why)
  T.emit("licence", {kinds = {pilot = "valid"}, classes = {pilot = "valid"}}) T.wait(50) T.ok("valid", T.need("licence")() == true)
end)
T.case("buy one", function()
  stage() T.purse(100, 200) T.press("Buy the Nimbus") T.wait(100) T.ok("not without the money", T.panel() == nil and T.told("Not enough on your account"), T.notices())
  T.purse(1000, 500000) near("ambrosia", 3000) T.choose("Airfield", 4) T.press("Buy the Duster") T.wait(100) T.ok("asked first", T.panel() ~= nil and T.told("Ambrosia Airfield"), T.notices()) T.answer("yes") T.wait(100)
  local p = first() T.ok("it is yours and waits there", p ~= nil and p.waits == "ambrosia" and p.field == "ambrosia" and vh.bank() == 432000, vh.bank())
  T.ok("nothing stands anywhere yet", #w.spawns == 0) T.ok("somebody hears of the money", (select(2, T.sent("expense"))).sum == 68000)
  local why = T.need("whyNot") T.ok("no plane on a helipad", why(T.need("kind")({model = "duster"}), field("capri")) == "Only a helicopter fits there") T.ok("no wheels on the water", why(T.need("kind")({model = "maverick"}), field("sherwin")) == "It cannot stand on the water")
  T.ok("sold before it came: all of it back", T.need("worth")(p) == 68000)
  w.story = true T.ok("in a mission nothing is bought, and it says why", why(T.need("kind")({model = "duster"}), field("ambrosia")) == "Not during a mission" and H.world.whySchool() == "Not during a mission") w.story = false
  near("ambrosia", 300) T.ok("you come near: there it stands", comes(p), T.notices()) local c = there(p)
  T.ok("on the grounds, not where you are", c and H.flat(c, field("ambrosia")) < 300 and H.flat(c, w) > 25) T.ok("nobody sees it come", w.deleted == 0) T.shot("your plane on the airfield")
  for _ = 1, 3 do buy() end T.ok("four are enough", #data().list == 4 and why(T.need("kind")({model = "duster"}), field("ambrosia")) == "You have 4 already", #data().list)
end)
T.case("others hear who has a plane", function()
  stage() T.mark() T.emit("craft_ask", {}) T.wait(60) local c, v = T.sent("craft") T.ok("nobody has one", c >= 1 and v.kind == "plane" and #v.list == 0, vh.json.encode(v))
  T.purse(1000, 500000) near("ambrosia", 3000) T.choose("Airfield", 4) T.press("Buy the Duster") T.wait(100) T.mark() T.answer("yes") T.wait(1300) c, v = T.sent("craft") T.ok("told by itself", c == 1 and #v.list == 1 and v.list[1].name == "Duster", vh.json.encode(v))
end)
T.case("a place is looked at before it is taken", function()
  stage() local p = buy() w.slope = 0.5 near("ambrosia", 300) T.till(30000, function() return (p.fails or 0) > 0 end)
  T.ok("on a slope it is not left", p.waits == "ambrosia" and w.deleted == #w.spawns and #w.spawns == 9, #w.spawns)
  stage() p = buy() local level = field("ambrosia").level near("ambrosia", 300) T.ok("level ground is known at every airfield", (function() for _, f in ipairs(T.need("FIELDS")) do if f.kind == "air" and not f.level then return false end end return true end)())
  T.fake("ENTITY::GET_ENTITY_UPRIGHT_VALUE", function(e) local c = of(e) return c and H.flat(c, level) < 1 and 1.0 or 0.5 end)
  T.ok("no room anywhere: on the measured ground", T.till(40000, function() return not p.waits and H.world.is(p) end) and #w.spawns == 9 and H.flat(there(p), level) < 1, #w.spawns)
  stage() p = buy() w.refuse = true near("ambrosia", 300) T.till(8000, function() return (p.fails or 0) > 0 end) T.ok("spawning is off: said once", T.told("experimental spawning") and p.waits ~= nil, T.notices())
  stage() p = buy() w.story = true near("ambrosia", 300) T.wait(4000) T.ok("nothing in a mission", #w.spawns == 0)
  w.story = false w.sees = true at(field("ambrosia").x + 20, field("ambrosia").y, 32) T.set("fresh", 0, "=world") T.wait(3000)
  local close = 0 for _, q in ipairs(w.spawns) do if H.flat(q, w) < 180 then close = close + 1 end end T.ok("never before your eyes", close == 0, close)
end)
T.case("it stays where you leave it", function()
  stage() local p = buy() near("ambrosia", 300) comes(p) local c = there(p)
  T.later(function() T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky") H.stormSaid = nil end) T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(100) T.mark()
  c.seat = true T.wait(1100) T.ok("at the controls of your own in a storm: said, not forbidden", T.told("a storm is on. The tower says") and H.world.is(p), T.notices())
  T.mark() T.wait(1100) T.ok("said once", not T.told("a storm is on"), T.notices()) T.emit("storm_state", {state = "over"}) T.wait(100)
  c.x, c.y, c.z, c.h, c.body, c.engine = 3000, 4000, 9, 1.2, 0.7, 0.9 at(3000, 4000, 9) T.wait(1100) T.mark() c.seat = false T.wait(1100)
  T.ok("place, heading and damage are kept", p.x == 3000 and p.y == 4000 and p.h == 1.2 and p.body == 0.7 and p.engine == 0.9, tostring(p.x)) T.ok("without a stand it says so", T.told("It has no stand"), T.notices())
  at(3700, 4000) T.wait(1200) T.ok("700 m away it is out of the world", not H.world.is(p) and c.gone) local n = #w.spawns
  at(3200, 4000) T.ok("back at the place: there it stands", T.till(9000, function() return H.world.is(p) end) and #w.spawns == n + 1 and w.spawns[#w.spawns].x == 3000 and there(p).h == 1.2, #w.spawns - n) T.ok("as damaged as before", there(p).body == 0.7 and math.abs(there(p).engine - 0.9) < 1e-6)
  there(p).gone = true T.till(6000, function() return #w.spawns == n + 2 and H.world.is(p) end) T.ok("the game took it: it comes back", H.world.is(p))
  T.emit("player_spawned", {}) for _, x in ipairs(w.cars) do x.gone = true end T.set("fresh", 0, "=world") T.till(8000, function() return H.world.is(first()) end) p = first() T.ok("after a load it stands there again", p.x == 3000 and H.world.is(p) and p.body == 0.7)
  T.mark() there(p).wreck = true T.wait(1200) T.ok("a wreck", p.wreck == true and T.told("is a wreck"), T.notices()) local k, v = T.sent("news") T.ok("and the paper hears of it", k == 1 and v.text == "A small plane went down near Test Field" and v.big == true and v.kind == "traffic", vh.json.encode(v or {})) T.purse(0, 100000) T.need("rebuild")(p) T.ok("rebuilt for 30 %, it waits on a stand", vh.bank() == 79600 and p.waits == "ambrosia" and not p.wreck, vh.bank())
end)
T.case("you die beside it: the same plane, not a second one", function()
  stage() local p = buy() near("ambrosia", 300) comes(p) local c = there(p)
  local key, S = vh.model_key, T.need("S")
  T.fakeVh("model_key", function(e) if of(e) then return S.model(p.model) end return key(e) end)      -- the test's cars have the model of the plane
  local n = #w.spawns
  T.emit("player_spawned", {}) T.wait(100) T.set("fresh", 0, "=world") T.wait(4000)      -- the hospital: nothing was loaded, it still stands there
  p = first()
  T.ok("it is still the one plane", H.world.is(p) and there(p) == c and #w.spawns == n and not c.gone and w.cars[2].gone, (#w.spawns - n) .. " more")
  c.seat = true T.wait(1100) c.x, c.y = c.x + 40, c.y + 40 c.seat = false T.wait(1200)
  T.ok("and it is still kept as yours", p.x == c.x and p.y == c.y, tostring(p.x))
  p.chained, p.owed = "rent", 500 H.save() H.world.lock(p) T.emit("player_spawned", {}) T.wait(1300) p = first()
  T.ok("a chained one stays chained, and still yours", H.world.is(p) and p.chained == "rent" and #w.spawns == n, #w.spawns - n)
  T.emit("player_spawned", {}) for _, x in ipairs(w.cars) do x.gone = true end T.wait(100) T.set("fresh", 0, "=world")
  T.ok("after a load it is put there again, once", T.till(8000, function() return H.world.is(first()) end) and #w.spawns == n + 1, #w.spawns - n)
  T.fakeVh("model_key", function(e) return key(e) end) T.emit("player_spawned", {}) T.wait(1300)
  T.ok("something else with its number is not taken for it", not H.world.is(first()))
end)
T.case("the rent, the letter, the chain, and free again", function()
  stage() local p = buy() near("ambrosia", 300) comes(p) T.purse(0, 10000) T.wait(1100)
  w.day = 101 T.wait(1200) T.ok("every day by size and airfield", vh.bank() == 10000 - 28 and (select(2, T.sent("expense"))).sum == 28, vh.bank())
  w.day = 104 T.wait(1200) T.ok("three days at once", vh.bank() == 10000 - 4 * 28, vh.bank())
  T.purse(0, 5) w.day = 105 T.mark() T.wait(1200) T.ok("not paid: a letter first", p.owed == 28 and not p.chained and T.told("Your stand is not paid") and T.sent("mail") == 1, T.notices()) T.ok("the pass is gone at once", H.gate.pass(field("ambrosia")) == false)
  w.day = 108 T.mark() T.wait(1200) T.ok("after three days it is chained", p.chained == "rent" and T.told("is chained") and T.last(LOCK) == 2 and p.owed == 4 * 28, T.notices()) T.shot("chained")
  local _, words = T.phone("hangar", "p:" .. p.id) T.ok("the app says why and what helps", words:find("chained because the stand was not paid", 1, true) ~= nil and words:find("Pay what is open", 1, true) ~= nil, words)
  w.day = 160 T.wait(1200) T.ok("it never owes more than thirty days", p.owed <= 30 * 28 and p.owed > 4 * 28, p.owed) T.ok("and is still yours", first() == p)
  T.press("Pay what is open") T.ok("not without the money", p.chained == "rent") T.purse(0, 10000) T.press("Pay what is open") T.ok("paid: free again", not p.chained and not p.owed and T.last(LOCK) == 1 and T.told("free again"), T.notices())
  w.day = 90 T.wait(1200) w.day = 91 T.wait(1200) T.ok("an older save: nothing breaks", data().day == 91, data().day)
end)
T.case("marks in the open, a warning, and the tow", function()
  stage() local luck = math.random math.random = function(a) return a and 1 or 0 end T.later(function() math.random = luck end)
  local p = buy() p.waits, p.field, p.x, p.y, p.z = nil, nil, 3000, 4000, 9 at(9000, 0) T.set("askedAt", -1e9) T.set("ownAt", vh.ticks()) T.set("own", {})
  w.day = 102 T.wait(1200) T.ok("marks", p.body < 1 and p.open == 2, p.body) T.ok("no word yet", not p.warned)
  w.day = 103 T.mark() T.wait(1200) T.ok("a warning after three days", p.warned == true and T.told("is towed to an airfield"), T.notices()) w.day = 107 T.wait(1200)
  local f = field(p.waits or "") T.ok("after a week it is at the nearest airfield, on a chain", p.waits ~= nil and f.kind == "air" and p.chained == "towed" and p.owed >= 1360, tostring(p.owed)) T.purse(0, 10000) T.need("settle")(p) T.ok("paid: yours again", not p.chained)
  stage() p = buy() p.waits, p.field, p.x, p.y, p.z = nil, nil, 3000, 4000, 9 at(9000, 0) T.set("ownAt", vh.ticks()) T.set("own", {}) w.day = 114 T.wait(1200) T.ok("two weeks at once: warned, not towed", p.warned == true and not p.waits)
  T.toggle("Towed after a week", false) w.day = 128 T.wait(1200) T.ok("switched off it stays", not p.waits and p.x == 3000)
end)
T.case("a spot that is only blocked costs nothing", function()
  stage() local p = buy() p.waits, p.x, p.y, p.z = nil, 3000, 4000, 9 local free, wide = H.free, H.free.wide T.later(function() free.wide = wide end)
  free.wide = function() return false, "a vehicle" end at(3200, 4000, 9)
  for _ = 1, 9 do T.set("tryAt", {}, "=world") T.wait(1200) end
  T.ok("nine looks later: no fee, no chain, and it is not at an airfield", not p.owed and not p.chained and not p.waits and (p.fails or 0) == 0 and #w.spawns == 0, tostring(p.fails))
  free.wide = wide T.set("tryAt", {}, "=world") T.ok("the spot is free: there it is", T.till(20000, function() return H.world.is(p) end) and p.x == 3000, tostring(p.x))
end)
T.case("a plane for ground of your own waits until Home has answered", function()
  stage() local p = buy() p.waits, p.x, p.y, p.z, p.field = "own:strip", 3000, 4000, 9, nil at(3300, 4000, 9) T.set("askedAt", vh.ticks())
  T.wait(8000) T.ok("nobody has answered yet: it is not sent away", p.waits == "own:strip" and #w.spawns == 0, tostring(p.waits))
  T.emit("estate_places", {from = "home", who = "jason", list = {{id = "strip", kind = "airstrip", name = "Long Meadow", x = 3010, y = 4000, z = 9, h = 0, r = 80, spots = {{x = 3010, y = 4000, z = 9, h = 0, size = "large"}}, free = true}}})
  T.ok("the answer is there: onto its spot", T.till(20000, function() return not p.waits and H.world.is(p) end) and p.x == 3010, tostring(p.x))
  stage() p = buy() p.waits, p.x, p.y, p.z, p.field = "own:strip", 3000, 4000, 9, nil at(3300, 4000, 9) T.set("askedAt", vh.ticks() - 70000) T.set("askAgain", vh.ticks() + 60000)
  T.ok("no answer in a minute: that ground is not yours any more", T.till(8000, function() return p.waits ~= "own:strip" end) and field(p.waits or "").kind == "air", tostring(p.waits))
end)
T.case("on ground of your own it stands free", function()
  stage() local p = buy() p.waits, p.x, p.y, p.z = nil, 3000, 4000, 9 at(9000, 0) T.set("askAgain", vh.ticks() + 3000) T.mark() T.ok("it asks for your places", T.till(62000, function() return (T.sent("estate_places_ask") or 0) > 0 end))
  T.emit("estate_places", {from = "home", who = "jason", list = {{id = "strip", kind = "airstrip", name = "Long Meadow", x = 3010, y = 4000, z = 9, h = 0, r = 80, spots = {{x = 3010, y = 4000, z = 9, h = 0, size = "large"}}, free = true}, {id = "dock", kind = "dock", name = "Dock", x = 1, y = 1, z = 0, r = 50}}}) T.wait(60)
  T.purse(0, 5000) w.day = 101 T.wait(1200) T.ok("no rent, and the stand is given up", vh.bank() == 5000 and p.own == "own:strip" and p.field == nil and T.told("Its stand is given up"), T.notices())
  local _, g = T.sent("estate_guests") T.ok("the property hears who stands there", g and #g.list == 1 and g.list[1].place == "strip" and g.list[1].name == "Duster", vh.json.encode(g)) T.set("ownAt", vh.ticks()) w.day = 110 T.wait(1200) T.ok("no marks", p.body == 1)
  T.purse(0, 900000) local k = T.need("kind")({model = "duster"}) T.need("buy")(k, H.field("own:strip")) local q = data().list[2] T.ok("a new one can be brought there", q ~= nil and q.waits == "own:strip" and q.field == nil)
  at(3300, 4000, 9) T.ok("onto its spot", T.till(20000, function() return not q.waits and H.world.is(q) end) and q.x == 3010, tostring(q.x))
  at(9000, 0) T.emit("estate_places", {from = "home", who = "jason", list = {}}) w.day = 111 T.mark() T.wait(1200) T.ok("the ground is sold: one word, and it stays", p.own == nil and p.x == 3000 and T.told("no longer yours"), T.notices())
end)
T.case("any ground of yours keeps it, but only some have a stand", function()
  stage() local p, k, h = buy("maverick"), T.need("kind")({model = "maverick"}), T.need("kind")({model = "dodo"}) p.waits, p.x, p.y, p.z = nil, 3000, 4000, 9 at(9000, 0) T.set("askedAt", vh.ticks())
  T.emit("estate_places", {from = "home", who = "lucia", list = {}}) T.wait(60) T.ok("what the other one owns is not yours", T.need("ownAt") == nil)
  T.emit("estate_places", {from = "home", who = "you", list = {{id = "plot", kind = "plot", name = "A plot", x = 3010, y = 4000, z = 9, r = 60}, {id = "dock", kind = "dock", name = "A dock", x = 1, y = 1, z = 0, r = 50}, "rubbish", {id = "nowhere", kind = "airstrip"}}}) T.wait(60)
  T.ok("on your plot it is at home", (H.where(p)) == "own" and #H.own() == 2, (H.where(p))) T.ok("nothing is brought to a plot", not H.takes(H.field("own:plot"), k)) T.ok("to a dock only what swims", H.takes(H.field("own:dock"), h) and not H.takes(H.field("own:dock"), k))
end)
T.case("the pass: shown at the gate, and only there", function()
  stage() local p = buy() near("ambrosia", 300) comes(p) local f = field("ambrosia") at(f.x + 100, f.y, f.z) T.wait(5000)
  T.ok("without showing it nothing is let go", H.gate.up() == nil and w.most == 5 and T.says("Pass") == "not shown yet", T.says("Pass"))
  w.road = function(v) return {x = f.x + 440, y = f.y, z = f.z}, 90 end T.set("gates", {}, "=gate") at(f.x + 450, f.y, f.z) T.ok("a gate is found where a road comes in", T.till(5000, function() return T.panel() ~= nil end) and T.told("Show your pass at the gate"), T.notices())
  T.answer("use") T.wait(100) T.ok("they ask for it", T.told("Only people with"), T.notices()) T.answer("no") T.ok("or not", not H.gate.shown(f)) T.press("Show my pass at the gate") T.wait(100) T.answer("show") T.wait(100)
  local _, v = T.sent("airside") T.ok("the others hear it", H.gate.shown(f) and v and v.who == "jason" and v.fields[1].id == "ambrosia" and v.fields[1].pass == true and v.fields[1].shown == true, vh.json.encode(v)) T.shot("the pass is shown")
  at(f.x + 100, f.y, f.z) T.ok("on the grounds the police let you be", T.till(6000, function() return H.gate.up() ~= nil end) and w.most == 0 and T.last(IGNORE) == 1, w.most)
  at(f.x + 600, f.y, f.z) T.wait(600) T.ok("outside everything is as before", H.gate.up() == nil and w.most == 5 and T.last(IGNORE) == 0, w.most) T.ok("a moment outside costs nothing", H.gate.shown(f))
  at(f.x + 100, f.y, f.z) T.wait(1000) T.ok("inside again", w.most == 0) w.story = true T.wait(600) T.ok("a mission gives it back", w.most == 5) w.story = false T.wait(600) w.stars = 0 T.toggle("The pass keeps the police away", false) T.wait(600) T.ok("switched off: back at once", w.most == 5 and H.gate.up() == nil)
  T.toggle("The pass keeps the police away", true) T.wait(600) local back local id = vh.on("player_spawned", function() back = H.gate.up() == nil and w.most == 5 end) T.later(function() vh.off(id) end)      -- looked at as it is told: you stand on the grounds still, and a moment later they are open again
  T.emit("player_spawned", {}) T.till(2000, function() return back ~= nil end) T.ok("a load gives it back", back)
  at(f.x + 3000, f.y, f.z) T.wait(1200) local o = T.need("outside", "=gate") o.ambrosia = vh.ticks() - 95000 T.wait(1200) T.ok("away for good: shown anew next time", not H.gate.shown(f))
end)
T.case("a crime on the grounds still brings stars", function()
  local function open() shown("ambrosia") data().refused = {} w.stars, w.shoots, w.fights, w.hit, w.stolen, w.other = 0, false, false, 60000, false, nil T.set("starAt", -1e9, "=gate") return T.till(4000, function() return H.gate.up() ~= nil end) end
  stage() buy() T.ok("open", open()) T.mark() w.shoots = true T.wait(300)
  T.ok("a shot: the pass is gone and two stars come", H.gate.up() == nil and w.most == 5 and w.stars == 2 and not H.gate.shown(field("ambrosia")) and T.told("does not cover that"), w.stars) T.ok("the call is told", (T.sent("police_called")) == 1)
  w.shoots, w.stars = false, 0 T.mark() T.press("Show my pass at the gate") T.ok("the gate remembers", T.panel() == nil and T.told("Not today"), T.notices()) w.minute = w.minute + 121 T.ok("for two hours", H.gate.refused(field("ambrosia")) == nil)
  open() w.fights = true T.wait(300) T.ok("a fight: one star", w.stars == 1 and w.most == 5, w.stars) open() T.wait(300) w.hit = 100 T.wait(300) T.ok("somebody run over: one star", w.stars == 1, w.stars)
  open() T.fakeVh("aimed_entity", function() return w.cars[2].e end) w.cars[2].gone = false T.fake("ENTITY::IS_ENTITY_A_PED", function() return true end) T.fake("PLAYER::IS_PLAYER_FREE_AIMING", true) T.wait(300) T.ok("a weapon pointed at somebody: one star", w.stars == 1, w.stars) T.fakeVh("aimed_entity", function() return nil end)
  open() w.stolen, w.other = true, w.cars[2].e w.cars[2].gone = false T.wait(300) T.ok("somebody else's plane: two stars", w.stars == 2, w.stars) w.cars[2].gone = true
  open() T.emit("offence", {from = "police-supremacy", grade = 2}) T.wait(60) T.ok("what others see counts, and they see to the stars", H.gate.up() == nil and w.stars == 0 and w.most == 5)
  open() w.most, w.stars = 1, 1 T.wait(300) T.ok("stars from another mod are left alone", H.gate.up() == nil and w.stars == 1 and w.most == 1) w.most = 0 T.wait(300) T.ok("and its 0 does not stay", w.most == 5, w.most)
end)
T.case("the guards take no notice of the pass: a quiet way back", function()
  stage() buy() shown("ambrosia") T.till(4000, function() return H.gate.up() ~= nil end) w.stars = 4 T.wait(300) T.ok("cleared once", w.stars == 0 and H.gate.up() ~= nil)
  w.stars = 4 T.wait(300) T.ok("the second time it gives up", H.gate.up() == nil and w.most == 5 and w.stars == 4 and T.told("Leave the grounds"), T.notices()) w.stars = 0 T.wait(6000) T.ok("and does not try again here", H.gate.up() == nil and T.says("Pass") == "the guards here do not take it", T.says("Pass"))
  stage() buy() w.rows = "Never wanted" w.most = 0 shown("ambrosia") T.till(4000, function() return H.gate.up() ~= nil end) at(5000, 0) T.wait(600) T.ok("your own row of the menu stays as it is", w.most == 0)
end)
T.case("the pass ends while you stand there: time to leave", function()
  stage() buy() shown("ambrosia") T.till(4000, function() return H.gate.up() ~= nil end) T.mark() first().owed = 28 T.wait(600)
  T.ok("three minutes, not a star", H.gate.up() ~= nil and w.most == 0 and T.told("three minutes"), T.notices()) H.gate.up().last = vh.ticks() - 1 T.wait(600) T.ok("then it is over", H.gate.up() == nil and w.most == 5)
  T.wait(6000) T.ok("and does not begin again", H.gate.up() == nil)
end)
T.case("flying in over the radio", function()
  stage() local p = buy() near("ambrosia", 300) comes(p) local c, f = there(p), field("ambrosia") c.seat, c.speed, c.x, c.y, c.z = true, 40, f.x + 600, f.y, f.z + 80 at(c.x, c.y, c.z) T.wait(1200)
  T.ok("the tower knows your plane", H.gate.shown(f) and T.told("Tower: we see you"), T.notices())
end)
T.case("a stand elsewhere, repairs, insurance, selling", function()
  stage() local p = buy() near("ambrosia", 300) comes(p) T.purse(0, 100000) T.need("book")(p, field("vcia")) T.ok("booked, a day in advance", p.field == "vcia" and vh.bank() == 100000 - 87, vh.bank()) T.ok("no pass where nothing stands", not H.gate.pass(field("vcia")) and not H.gate.pass(field("ambrosia")))
  T.need("giveUp")(p) T.ok("given up", p.field == nil) local c = there(p) c.body = 0.5 T.need("repair")(p) T.ok("half the body: 20 % of half the price", vh.bank() == 100000 - 87 - 6800 and c.body == 1 and T.called(FIXED) == 1, vh.bank())
  H.insure(p, true) c.body = 0.5 H.world.note(p) T.ok("insured: a fifth of that", T.need("repairCost")(p) == 1360, T.need("repairCost")(p)) c.body = 1 T.need("book")(p, field("ambrosia")) T.purse(0, 1000) T.wait(1100) w.day = 101 T.wait(1200) T.ok("rent and premium", vh.bank() == 1000 - 28 - 20, vh.bank())
  H.insure(p, false) T.purse(0, 0) H.world.note(p) T.ok("sold for 55 %", T.need("sell")(p) == true and vh.bank() == 37400 and #data().list == 0 and not H.world.is(p), vh.bank()) T.ok("told as a sale", (select(2, T.sent("income"))).kind == "sale")
end)
T.case("the examination of this mod itself", function()
  stage(false) T.purse(0, 1000) near("ambrosia", 200) T.press("The next step") T.wait(100) T.answer("yes") T.wait(200) local E = H.exam
  T.ok("ten questions", E.quiz() ~= nil and #E.quiz().list == 10 and T.panel() ~= nil and vh.bank() == 980, vh.bank())
  local function right() local e = E.quiz().list[E.quiz().at] for i, a in ipairs(e.order) do if a == 1 then return i end end end
  T.answer(tostring(right())) T.wait(100) T.answer(nil, "closed") for _ = 2, 10 do E.pick(right()) end T.ok("passed", data().exam.theory ~= nil and T.told("Theory test passed"), T.notices())
  T.ok("a plane first", E.why() == "Sit in the school plane first", E.why()) T.press("Bring out a school plane") T.ok("the airfield brings one out", T.till(20000, function() return T.told("the school plane stands") end), T.notices()) T.ok("with a pass", H.gate.pass(field("ambrosia")))
  local c = w.cars[1] c.seat = true T.mark() T.ok("off you go", E.fly() == true, T.notices()) local z = c.z local function go(dz, s, ms) for _ = 1, ms // 250 do c.speed, c.z = s, c.z + dz * 250 / ms c.y = c.y + s / 4 at(c.x, c.y, c.z) T.wait(250) end end
  c.speed = 0 go(0, 4, 250) go(0, 8, 250) go(130, 12, 2500) T.ok("up and high enough", E.run() and E.run().i == 3, E.run() and E.run().i) E.run().task.held = 19 go(0, 12, 1500) T.ok("held", E.run() and E.run().i == 4, E.run() and E.run().i) c.h = c.h + math.pi go(0, 12, 500) T.ok("round", E.run() and E.run().i == 5)
  go(-130, 12, 3000) go(0, 8, 250) go(0, 4, 250) go(0, 0, 3000) T.ok("landed: the licence", E.run() == nil and data().exam.passed ~= nil and T.told("Flight test passed"), T.notices()) T.ok("the hangar is open to you", T.need("licence")() == true)
  c.seat = false T.press("Give the school plane back") T.ok("given back", c.gone and not H.gate.pass(field("ambrosia")))
end)
T.case("let go and back before the menu took it away: the same plane, not a second one", function()
  stage() local p = buy() near("ambrosia", 300) comes(p) local c, n, key, S = there(p), #w.spawns, vh.model_key, T.need("S")
  T.fakeVh("model_key", function(e) if of(e) then return S.model(p.model) end return key(e) end)      -- the test's cars have the model of the plane
  -- Let go, and still there: nobody has looked away yet. As the menu keeps it: what the mod let go of can only be deleted when it was taken back.
  local owns, waits, taken = true, false, 0
  T.fakeVh("release", function(e) if e ~= c.e then return true end if not owns then return false, "not yours" end owns, waits = false, true return true end)
  T.fakeVh("take_back", function(e) taken = taken + 1 if e ~= c.e or not waits then return false, "not yours" end owns, waits = true, false return true end)
  T.fakeVh("delete", function(e) if e == c.e and not owns then return false end local x = of(e) if x then x.gone = true end return true end)
  T.later(function() T.set("gone", {}, "=world") T.set("kept", {}, "=world") vh.store.delete("left") end)
  local function back() T.set("tryAt", {}, "=world") T.set("fresh", 0, "=world") return T.till(8000, function() return H.world.is(p) end) end
  H.world.keep() H.world.clear("jason") T.ok("the other one was played: let go", not H.world.is(p) and not c.gone)
  T.ok("back: the same plane is taken again", back() and H.world.entity(p) == c.e and #w.spawns == n, #w.spawns - n)
  T.ok("and it is the mod's again, for the menu too", owns and not waits and taken == 1, taken)
  H.world.drop(p, true) T.ok("so it can be taken away at once", c.gone == true and not H.world.is(p), tostring(c.gone)) c.gone, owns, waits = false, true, false T.set("gone", {["jason/" .. p.id] = c.e}, "=world") waits, owns = true, false back()
  H.world.stop() local kept = vh.store.get("left")
  T.ok("the mod ends: its number is kept for the next start", type(kept) == "table" and kept["jason/" .. p.id] == tostring(c.e) and not H.world.is(p), vh.json.encode(kept or {}))
  waits = false                                  -- the next start: what the one before let go of is not on its list
  T.set("gone", {}, "=world") T.set("kept", kept, "=world") T.fakeVh("nearby_vehicles", function() return {c.e} end)
  T.ok("the next start finds it by that number, and makes none", back() and H.world.entity(p) == c.e and #w.spawns == n, #w.spawns - n)
  T.ok("the menu keeps that one, and the mod goes on with it", not owns and taken == 3, taken)
  H.world.clear() T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("model_key", function(e) return key(e) end)
  T.ok("something else with its number is not taken for it: then a plane is made", back() and H.world.entity(p) == w.cars[2].e and #w.spawns == n + 1, #w.spawns - n)
end)
T.case("a storm: no lessons, nobody is examined, and a test that runs is broken off for nothing", function()
  stage(false) T.purse(0, 1000) near("ambrosia", 200) local E = H.exam data().exam.theory, data().exam.credit = 100, true
  T.later(function() T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky") H.stormSaid = nil end)
  local function storm(state) T.emit("storm_state", {state = state, name = "storm", level = 2}) T.wait(100) end
  storm("on") T.ok("the school lends nothing", H.world.whySchool() == "No flying lessons in a storm", tostring(H.world.whySchool())) T.ok("and nobody is examined", E.why() == "Nobody is examined in a storm", E.why())
  T.toggle("A word about storms", false) T.ok("switched off: as on any day", H.world.whySchool() == nil and E.why() == "Sit in the school plane first", tostring(E.why())) T.toggle("A word about storms", true)
  storm("over") T.press("Bring out a school plane") T.ok("after it: a school plane", T.till(20000, function() return T.told("the school plane stands") end), T.notices())
  local c = w.cars[1] c.seat = true T.ok("off you go, and it was paid before", E.fly() == true and vh.bank() == 1000 and E.run() ~= nil, T.notices())
  T.mark() storm("on") T.wait(400) T.ok("the storm breaks: broken off, and the next one is free", E.run() == nil and data().exam.credit == true and data().exam.passed == nil and T.effects():find("A storm has come up", 1, true) ~= nil, T.effects())
  storm("over") c.seat = false T.press("Give the school plane back")
end)
T.case("one hangar each, and a sale of an older save", function()
  stage() buy() T.ok("Jason has one", #data().list == 1) w.player = "player_lucia" T.wait(1200) T.ok("Lucia has none", #data().list == 0) w.player = "player_jason" T.wait(1200) T.ok("his is still there", #data().list == 1)
  local r = T.need("receipts") local e = r.list[#r.list] T.ok("a receipt is written", e ~= nil and e.kind == "plane" and e.sum == 68000)
end)
-- The account as the game keeps it: one booking at a time, and it shows 2.5 s later. A save in between may still hold the old balance.
local function slowBank(bank)
  w.bank, w.way, w.took = bank, nil, 0
  T.purse(0, 0) T.fakeVh("cash", function() return 0 end) T.fakeVh("bank", function() return w.bank end)
  local function book(sum) if w.way then return false, "Bank: the last booking is still being processed" end if w.bank + sum < 1 then return false, "Bank: not enough money" end
    w.took = w.took + 1 local way = {} w.way = way vh.after(2500, function() if w.way == way then w.bank, w.way = w.bank + sum, nil end end) return true, "" end
  T.fakeVh("bank_take", function(sum) return book(-sum) end) T.fakeVh("bank_add", function(sum) return book(sum) end)
end
local function stored() local d = vh.store.get("hangar_jason") or vh.store.get("hangar") or {} return d.list or {} end
T.case("the account books later: nothing is yours before", function()
  stage() slowBank(500000) T.mark() buy() T.wait(300) T.ok("not bought yet, neither here nor in the store", #data().list == 0 and #stored() == 0, #stored()) T.ok("and nobody hears of an expense yet", T.sent("expense") == 0, T.sent("expense"))
  T.till(5000, function() return #data().list == 1 end) T.ok("the account shows it: one plane, paid once", #data().list == 1 and w.took == 1 and w.bank == 432000, #data().list .. ", " .. w.bank) local p = first() if not p then return end
  local n, spent = T.sent("expense") T.ok("now the expense is told, once", n == 1 and spent.sum == 68000 and spent.kind == "car", n)
  p.waits, p.wreck = nil, true T.mark() T.press("Lead me to it") T.ok("nobody leads you to a wreck, and it says so", T.sent("guide_to") == 0 and T.told("it is a wreck"), T.notices())
  T.need("rebuild")(p) T.wait(300) T.ok("a wreck until it is paid", p.wreck == true) T.need("rebuild")(p) T.till(5000, function() return not p.wreck end) T.ok("rebuilt, paid once", not p.wreck and w.took == 2, w.took)
  p.owed, p.chained = 500, "rent" T.need("settle")(p) T.wait(300) T.ok("the chain stays until then", p.chained == "rent" and p.owed == 500) T.till(5000, function() return not p.chained end) T.ok("then it is free", not p.chained and not p.owed and w.took == 3)
  T.need("book")(p, field("vcia")) T.wait(300) T.ok("no stand yet", p.field ~= "vcia") T.till(5000, function() return p.field == "vcia" end) T.ok("booked", p.field == "vcia" and w.took == 4)
  p.waits = nil near("ambrosia", 0) p.x, p.y, p.z, p.field = w.x, w.y, w.z, "ambrosia" local before = w.bank T.need("sell")(p) T.wait(300) T.ok("not sold before the money is there", #data().list == 1) T.till(5000, function() return #data().list == 0 end) T.ok("sold, paid once", #data().list == 0 and w.bank > before and w.took == 5, w.bank - before)
end)
T.case("a load, or the end of the mod, before the account shows it", function()
  stage() slowBank(500000) buy() T.wait(300) w.way = nil T.emit("player_spawned", {}) T.wait(5000) T.ok("the save had neither: no plane, nothing paid, and no long wait", not H.busy() and #data().list == 0 and w.bank == 500000 and w.took == 1, #data().list .. ", " .. w.bank)
  data().exam.passed = 1 T.need("save")() buy() T.wait(300) w.way, w.bank = nil, 432000 T.emit("player_spawned", {}) T.wait(3000) T.ok("the save had the new balance: the plane is there", #data().list == 1, #data().list)
  stage() slowBank(500000) buy() T.wait(300) w.player = "player_lucia" local his = w.bank - 68000 w.way, w.bank = nil, 777 T.wait(5000) T.ok("nothing for Lucia", #data().list == 0) w.player, w.bank = "player_jason", his T.till(6000, function() return #data().list == 1 end) T.wait(1200) T.ok("Jason has it, his account paid", #data().list == 1, #data().list)
end)
T.case("two planes, rent and insurance on the same morning", function()
  stage() local p = buy() local q = (buy("duster", "vcia") and data().list[2]) p.ins, q.ins = true, true slowBank(100000) T.mark() w.day = 101 T.till(14000, function() return w.took == 4 and not w.way end) T.wait(2000)
  T.ok("both stay insured, nothing is open", p.ins and q.ins and not p.owed and not q.owed and not T.told("insurance has ended") and not T.told("not paid"), T.notices())
  T.ok("everything booked once", w.took == 4 and w.bank == 100000 - 28 - 87 - 20 - 20, w.took .. ", " .. w.bank)
  vh.bank_take(5) w.day = 102 T.till(16000, function() return w.took == 9 and not w.way end) T.wait(2000) T.ok("somebody else's booking first: it waits its turn", w.took == 9 and p.ins and not p.owed and not q.owed, T.notices())
  slowBank(5) T.mark() w.day = 103 T.wait(3000) T.ok("without money it is owed, and the insurance ends", p.owed == 28 and q.owed == 87 and not p.ins and not q.ins, tostring(p.owed) .. ", " .. tostring(q.owed))
end)
T.case("the examination, paid from the account", function()
  stage(false) slowBank(1000) near("ambrosia", 200) local E = H.exam E.theory() T.wait(300) T.ok("no question before it is paid", E.quiz() == nil) T.wait(4000) T.ok("paid: ten questions", E.quiz() ~= nil and w.bank == 980 and w.took == 1, w.bank)
  E.stop() E.theory() T.wait(300) w.way, w.bank = nil, 960 T.emit("player_spawned", {}) T.wait(3000) T.ok("a load in between: no question jumps at you, and what was paid counts", E.quiz() == nil) E.theory() T.wait(100) T.ok("the next go is free", E.quiz() ~= nil and w.bank == 960, w.bank)
end)
T.case("every page of the app", function()
  stage() local p = buy() p.ins = true local bad = {}
  for _, path in ipairs({"", "school", "exam", "pass", "buy:plane", "buy:heli", "k:duster", "k:maverick", "k:nothing", "p:" .. p.id, "p:p99", "s:" .. p.id, "nowhere"}) do local x = T.phone("hangar", path) if type(x) ~= "table" or type(x.title) ~= "string" or #x < 1 or #x > 80 then bad[#bad + 1] = path end end
  p.wreck = true T.phone("hangar", "p:" .. p.id) p.wreck, p.owed, p.chained = nil, 50, "towed" T.phone("hangar", "p:" .. p.id) T.ok("all of them", #bad == 0, table.concat(bad, ", ")) T.shot("the hangar on the phone")
end)
-- As unkind as the game: a load or the end of the mod just while a plane is put onto the grounds, a road known only near you, a late yes.
T.case("broken off while it is put there", function()
  local function count() local c = 0 for _, x in ipairs(w.cars) do if not x.gone then c = c + 1 end end return c end
  local function begun() return T.till(6000, function() return #w.spawns > 0 end) end
  stage() buy() near("ambrosia", 300) begun() H.world.stop() T.ok("the mod ends: no plane without an owner stays behind", count() == 0, count()) T.wait(2500)
  stage() buy() near("ambrosia", 300) begun() T.ok("one is being put there", count() == 1) T.emit("player_spawned", {}) for _, c in ipairs(w.cars) do c.gone = true end T.wait(100) T.set("fresh", 0, "=world") T.wait(9000)
  T.ok("a load: one plane, not two", count() == 1, count())
  stage() near("ambrosia", 0) at(w.x + 40, w.y, w.z) H.world.school("mammatus") begun() T.emit("player_spawned", {}) T.wait(5000) T.ok("the school plane of before the load does not come", count() == 0 and not T.told("the school plane stands"), T.notices())
end)
T.case("the gate, where roads are known only near you", function()
  stage() local p = buy() near("ambrosia", 300) comes(p) local f = field("ambrosia")
  w.road = function(v) if math.sqrt((v.x - w.x) ^ 2 + (v.y - w.y) ^ 2) > 420 then return nil end local east = v.x > f.x return {x = f.x + (east and f.r or -f.r), y = f.y, z = f.z}, 90 end
  T.set("gates", {}, "=gate") at(f.x + f.r + 60, f.y, f.z) local function gate(way) return T.till(8000, function() local g = T.get("gate", "=gate") return g and (g.at.x - f.x) * way > 0 end) end T.ok("a gate in the east", gate(1))
  at(f.x - f.r - 60, f.y, f.z) T.ok("and one in the west, when you come from there", gate(-1))
end)
T.case("the answer comes late", function()
  stage() local p = buy() p.waits, p.wreck = nil, true T.press("Have it rebuilt") T.wait(100) w.player = "player_lucia" T.wait(1200) T.purse(0, 900000) T.answer("yes") T.wait(100)
  T.ok("another one is played: she does not pay for his", vh.bank() == 900000, vh.bank())
end)

-- In the game: which of them stand, and what the numbers of the place say. Stand on an airfield for it.
T.case("which planes stand on their wheels", function()
  local at_ = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local f = H.fieldAt(at_)
  if not f then return T.skip("measured on an airfield", "stand on an airfield for it") end
  for _, k in ipairs(T.need("KINDS")) do
    local key = vh.find_model(k.model)
    T.game("the model is there: " .. k.name, key ~= nil)
    local e = key and spawn(key, {x = at_.x + 25, y = at_.y, z = at_.z + 1}, 0)
    if e then
      T.wait(1500)
      T.value(k.model, string.format("upright %.2f, height %.2f, wheels %s, water %s", vh.native("ENTITY::GET_ENTITY_UPRIGHT_VALUE", e) or -1, vh.native("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", e, false) or -1, tostring(vh.native("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", e)), tostring(vh.native("ENTITY::IS_ENTITY_IN_WATER", e))))
      delete(e)
      T.wait(200)
    end
  end
end)

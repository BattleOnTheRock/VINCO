-- Test of Hardcore (docs/mod-tests.md): each level and each part alone, what it tells the game, and that Off puts it back.
-- Your health, the car, the police and the people here are stand-ins: nobody is hurt, no star is given.
local REGEN, BREATH, MOVE, LIFE = "PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER", "PED::SET_PED_MAX_TIME_UNDERWATER", "PED::SET_PED_MAX_MOVE_BLEND_RATIO", "ENTITY::SET_ENTITY_HEALTH"
local HEAD, FIRES, DAMAGE, ENGINE = "PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER", "VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES", "VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE", "VEHICLE::SET_FORCE_VEHICLE_ENGINE_DAMAGE_BY_BULLET"
local STAR = "PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"
local cfg = T.need("cfg")
local me = {}                                                -- health (of 200), ms, car, wanted, near (somebody is there), sees, parts, model, name

local function start(level)
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  me = {health = 200, ms = 0, car = false, wanted = 0, near = false, sees = true, parts = {1, 2, 3}, model = 111, name = "s_m_y_police_01"}
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return me.health end)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.fake(LIFE, function(_, v) me.health = v end)
  T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("ENTITY::DOES_ENTITY_EXIST", true)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return me.ms end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return me.car and ped or nil end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return me.wanted end)
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return me.sees end)
  for _, f in ipairs({STAR, HEAD, FIRES, DAMAGE, ENGINE}) do T.fake(f, nil) end
  T.fakeVh("nearby_people", function() return me.near and {ped} or {} end)
  T.fakeVh("nearby_vehicles", function() return me.near and {ped} or {} end)
  T.fakeVh("vehicle_parts", function() local o = {} for i, p in ipairs(me.parts) do o[i] = p end return o, true end)
  T.fakeVh("model_key", function() return me.model end)
  T.fakeVh("model_name", function() return me.name, "ped" end)
  T.fakeVh("units", function() return "metric" end)
  T.later(function() T.need("build")() end)                  -- the page as it was, with the values T.keep puts back
  T.keep(cfg)
  T.later(function() T.press("Forget my car's description") T.set("touched", {}) end)
  T.choose("Level", level) T.toggle("Pay now or by letter", false)
  T.set("lastHealth", nil) T.set("lastFine", 0) T.set("policeAt", -99999) T.set("legAt", -99999) T.set("known", {}, "=police")
  T.purse(5000)
  T.wait(300)
end
local function luck(v)                                       -- math.random() says this until the case is over
  local was = math.random
  math.random = function(...) if select("#", ...) == 0 then return v end return was(...) end
  T.later(function() math.random = was end)
end
local function alone(row, value)                             -- everything off but this one
  start("Off")
  for k in pairs({limp = 1, headshot = 1, nofire = 1, belt = 1, apb = 1, fines = 1}) do cfg[k] = false end
  cfg.regen, cfg.damage, cfg.breath, cfg.bill = 1, 1, 1, 1
  if type(value) == "boolean" then T.toggle(row, value) else T.choose(row, value) end
  T.wait(200)
end

T.case("the levels", function()
  start("Off")
  T.switch("Off: healing as always", REGEN, 1, 1)
  T.choose("Level", "Realistic") T.wait(200)
  T.switch("Realistic: slow healing", REGEN, .25, 1)
  T.switch("Realistic: 20 s of breath", BREATH, 20, 30)
  local on = {}
  for _, r in ipairs({"Slow when badly hurt", "Headshots kill (people around you)", "Shot cars stall instead of exploding", "Seatbelt", "Police remember your car", "Speeding fines"}) do on[#on + 1] = tostring(T.row(r, "toggle").on) end
  T.ok("Realistic switches on every part", table.concat(on, " ") == "true true true true true true" and T.row("Damage you take").value == 2 and T.row("Hospital bill").value == 2, table.concat(on, " "))
  T.choose("Level", "Hardcore") T.wait(200)
  T.switch("Hardcore: no healing", REGEN, 0, 1)
  T.switch("Hardcore: 10 s of breath", BREATH, 10, 30)
  T.ok("Hardcore: double damage and a bill of $2,000", T.row("Damage you take").value == 3 and T.row("Hospital bill").value == 3, "damage " .. T.row("Damage you take").value)
  T.choose("Health regeneration", "Slow") T.wait(200)
  T.ok("one part changed: Custom", T.row("Level", "choice").value == 4 and T.last(REGEN) == .25, "level " .. T.row("Level", "choice").value)
  T.mark()
  T.choose("Level", "Off") T.wait(200)
  T.switch("Off: healing as always again", REGEN, 1, 1)
  T.switch("Off: the breath too", BREATH, 30, 30)
  T.switch("Off: the steps too", MOVE, 3, 3)
  T.ok("the panel says it", T.says("Alive for") == "the level is Off" and T.told("Hardcore: Off"), T.says("Alive for"))
end)

T.case("healing and breath step by step", function()
  alone("Health regeneration", 1)
  for i, v in ipairs({1, .25, 0}) do T.choose("Health regeneration", i) T.wait(100) T.switch("Health regeneration " .. ({"Normal", "Slow", "Off"})[i], REGEN, v, 1) end
  T.choose("Health regeneration", "Normal") T.switch("and back to Normal", REGEN, 1, 1)
  for i, v in ipairs({30, 20, 10}) do T.choose("Breath under water", i) T.wait(100) T.switch("Breath " .. ({"Normal", "20 s", "10 s"})[i], BREATH, v, 30) end
  T.choose("Breath under water", "Normal") T.switch("Breath back to Normal", BREATH, 30, 30)
end)

T.case("damage you take", function()
  for i, want in ipairs({40, 60, 80}) do
    alone("Damage you take", i)
    me.health = 200 T.wait(200)
    me.health = 160 T.wait(400)
    T.ok("a hit of 40 with " .. ({"Normal", "x1.5", "x2"})[i], 200 - me.health == want, 200 - me.health .. " lost")
    me.health = 190 T.wait(200)
    T.ok("healing is left alone", me.health == 190, tostring(me.health))
  end
  T.set("lastHealth", nil) me.health = 30 T.wait(200) me.health = 10 T.wait(200)
  T.ok("never below nothing", me.health == 0, tostring(me.health))
  me.health = 190 T.wait(200) T.emit("bleeding_out", {guard = true, floor = 20, down = false}) T.wait(100)
  T.later(function() T.emit("bleeding_out", {guard = false, floor = 0, down = false}) end)
  local heard = 0
  local id = vh.on("health_taken", function(_, v) heard = heard + v.by end)
  T.later(function() vh.off(id) end)
  me.health = 150 T.wait(300)
  T.ok("with Bleeding out the extra damage is told", me.health == 110 and heard == 40, me.health .. ", " .. heard)
  me.health = 60 T.wait(300)
  T.ok("and ends at its floor", me.health == 20, tostring(me.health))
end)

T.case("the limp", function()
  alone("Slow when badly hurt", true)
  me.health = 72 T.mark() T.wait(300)                        -- 36 %
  T.ok("36 % of the health: you walk as always", T.called(MOVE) == 0, T.called(MOVE) .. " times")
  me.health = 66 T.mark() T.wait(500)                        -- 33 %
  T.ok("33 %: you are slower, frame by frame", T.called(MOVE) >= 5 and math.abs(T.last(MOVE) - 1.5) < .01, T.called(MOVE) .. " times, highest pace " .. tostring(T.last(MOVE)))
  T.emit("wounds", {leg = true}) T.wait(200) T.mark() T.wait(300)
  T.ok("a leg wound of Injuries is slow for itself", T.called(MOVE) == 0, T.called(MOVE) .. " times")
  T.set("legAt", -99999) T.wait(200)
  me.health = 150 T.wait(300)
  T.switch("healed: normal steps", MOVE, 3, 3)
  me.health = 66 T.wait(300)
  T.toggle("Slow when badly hurt", false) T.wait(200)
  T.switch("switched off while you are slow", MOVE, 3, 3)
end)

T.case("the other one is played: the one you leave gets the game's breath and pace back", function()
  start(3) T.wait(300)
  T.ok("Hardcore: ten seconds of breath on you", T.last(BREATH) == 10, tostring(T.last(BREATH)))
  local old, back = "the one you left", {}                   -- a second body that exists only here: what is set on it stays here
  local real = T.need("n") T.later(function() T.set("n", real) if T.has("feltOn") then T.set("feltOn", nil) end end)
  T.set("n", function(name, ...)
    local e, v = ...
    if e == old then if name == "ENTITY::DOES_ENTITY_EXIST" then return true end back[name] = v return end
    return real(name, ...)
  end)
  if T.has("feltOn") then T.set("feltOn", old) end T.mark() T.wait(300)
  T.ok("the next look sees another body: the one you left has the game's breath and pace again", back[BREATH] == 30 and back[MOVE] == 3, vh.json.encode(back))
  T.ok("and the level is set on the one you play", T.called(BREATH) >= 1 and T.last(BREATH) == 10 and (T.has("feltOn") and T.get("feltOn")) ~= old, T.called(BREATH) .. " times, " .. tostring(T.last(BREATH)))
  back = {} if T.has("feltOn") then T.set("feltOn", old) end T.emit("player_spawned", {}) T.wait(60)
  T.ok("the game says so first: the same", back[BREATH] == 30 and back[MOVE] == 3, vh.json.encode(back))
  back = {} if T.has("feltOn") then T.set("feltOn", old) end T.choose("Level", 1) T.wait(100)
  T.ok("switched off in that moment: both are let go", back[BREATH] == 30 and T.last(BREATH) == 30, vh.json.encode(back) .. ", " .. tostring(T.last(BREATH)))
end)
T.case("what a picture costs: nothing while you are well", function()
  start(3) me.health = 200 T.wait(300)
  local list = T.need("frames", "@better-life/main.lua").hardcore or {}
  local V, asked, looks = T.need("_ENV").vh, 0, 0
  local native = V.native
  T.fakeVh("native", function(name, ...) asked = asked + 1 if name == "ENTITY::GET_ENTITY_HEALTH" then looks = looks + 1 end return native(name, ...) end)
  for _, f in ipairs(list) do f() end
  T.ok("on foot and well: the picture asks the game nothing", #list >= 1 and asked == 0, asked .. " natives in " .. #list .. " functions")
  looks = 0 T.wait(1000)
  T.ok("it looks ten times a second, not in every picture", looks >= 8 and looks <= 12, looks .. " looks in a second")
  T.toggle("Slow when badly hurt", true) me.health = 60 T.wait(300) asked = 0
  for _, f in ipairs(list) do f() end
  T.ok("limping: the pace is given in every picture, and nothing else", asked == 2, asked .. " natives")      -- who you are, and the pace
end)
T.case("headshots and shot cars", function()
  alone("Headshots kill (people around you)", true)
  me.near = true T.mark() T.wait(4500)
  T.ok("a person nearby is set up once", T.called(HEAD) == 1 and T.last(HEAD) == 10, T.called(HEAD) .. " times, x" .. tostring(T.last(HEAD)))
  T.ok("cars are left alone", T.called(FIRES) == 0, T.called(FIRES) .. " times")
  T.toggle("Headshots kill (people around you)", false) T.wait(300)
  T.switch("off: headshots as the game has them", HEAD, 1, 1)
  T.toggle("Shot cars stall instead of exploding", true) T.mark() T.wait(2500)
  T.ok("a car nearby: no tank fire, no tank damage, bullets hit the engine", T.last(FIRES) == 1 and T.last(DAMAGE) == 1 and T.last(ENGINE) == 1, T.effects())
  T.toggle("Shot cars stall instead of exploding", false) T.wait(300)
  T.ok("off: cars burn again", T.last(FIRES) == 0 and T.last(DAMAGE) == 0 and T.last(ENGINE) == 0, T.effects())
  T.toggle("Shot cars stall instead of exploding", true) T.toggle("Headshots kill (people around you)", true) T.wait(2500)
  T.ok("both on", T.last(HEAD) == 10 and T.last(FIRES) == 1, T.effects())
  T.choose("Level", "Off") T.wait(300)
  T.ok("the level Off puts both back", T.last(HEAD) == 1 and T.last(FIRES) == 0, "headshots x" .. T.last(HEAD) .. ", no tank fire " .. T.last(FIRES))
end)

T.case("the seatbelt", function()
  alone("Seatbelt", true)
  local texts, light, told = {}, false, 0
  T.fakeVh("draw_text", function(t) texts[t] = true end)
  T.fakeVh("shown", function(v, tell) if v == "belt" and tell then told = told + 1 end return light and v == "belt" end)
  T.key("Seatbelt on / off") T.wait(200)
  T.ok("on foot the key does nothing", T.says("Seatbelt") == "off", T.says("Seatbelt"))
  me.car, me.ms = true, 20 T.wait(400)
  T.ok("BELT stands on the screen", texts.BELT == true, tostring(texts.BELT))
  light = true T.wait(100) texts, told = {}, 0 T.wait(300)
  T.ok("the menu's speedometer has the light: it is told, and the word goes", texts.BELT == nil and told > 0, told .. " times told") light = false
  local last = 0
  for _, c in ipairs({{27, 20, "a bump"}, {20, 10, "10 m/s"}, {25, 5, "20 m/s"}, {35, 5, "30 m/s"}}) do     -- from, to
    me.health = 200 me.ms = c[1] T.wait(400)
    T.mark() me.ms = c[2] T.wait(400)
    local lost = 200 - me.health
    T.value("health lost, " .. c[1] .. " to " .. c[2] .. " m/s", lost)
    if c[3] == "a bump" then T.ok("a bump of 7 m/s costs nothing", lost == 0, lost .. " lost")
    else T.ok("a crash of " .. c[3] .. " costs more than the one before", lost > last and T.told("no seatbelt"), lost .. " of 200 lost") end
    last = lost
  end
  me.health = 60 me.ms = 25 T.wait(400) me.ms = 5 T.wait(400)
  T.ok("20 m/s hurt but do not kill", me.health == 1, me.health .. " left")
  me.health = 60 me.ms = 35 T.wait(400) me.ms = 5 T.wait(400)
  T.ok("a very hard one can kill", me.health == 0, me.health .. " left")
  me.health = 200 me.ms = 35 T.mark()
  T.key("Seatbelt on / off") T.wait(3300)
  local n, b = T.sent("belt")
  T.ok("belted: an officer hears of it", T.says("Seatbelt") == "on" and T.told("seatbelt on") and n >= 1 and b.on == true, T.says("Seatbelt"))
  texts = {} T.wait(200)
  T.ok("BELT is gone", texts.BELT == nil, tostring(texts.BELT))
  me.ms = 5 T.wait(400)
  T.ok("belted, the same crash costs nothing", me.health == 200, 200 - me.health .. " lost")
  me.car = false T.wait(300)
  T.ok("you get out: the belt is off", T.says("Seatbelt") == "off", T.says("Seatbelt"))
end)

-- A mode with rules of its own (Outbreak): its deaths are not yours. It ends with the death, and which of the two is heard first is open.
local function modeOver() T.set("modeAt", -99999) T.set("modeWas", -99999) T.set("modeWas", -99999, "=run") end
T.case("a death in a mode with rules of its own", function()
  T.later(modeOver)
  for _, first in ipairs({"the death", "the end of the mode"}) do
    alone("Hospital bill", 3) T.purse(5000, 0) T.set("loadedAt", -99999) T.set("billed", -99999)
    local deaths = T.says("Deaths")
    T.emit("mode_on", {from = "test", on = true}) T.wait(100)
    if first == "the death" then T.emit("player_died", {}) T.wait(100) end
    T.emit("mode_on", {from = "test", on = false}) T.wait(100)
    if first ~= "the death" then T.emit("player_died", {}) T.wait(100) end
    T.emit("player_spawned", {why = "death"}) T.wait(3600)
    T.ok(first .. " is heard first: no bill, and it does not count", T.purse() == 5000 and T.says("Deaths") == deaths, "$" .. T.purse() .. ", deaths " .. T.says("Deaths"))
  end
end)
T.case("the hospital bill", function()
  for i, sum in ipairs({0, 500, 2000}) do
    alone("Hospital bill", i)
    local deaths = tonumber(T.says("Deaths"))
    T.mark()
    T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(3600)
    T.ok("dying costs $" .. sum, 5000 - T.purse() == sum and tonumber(T.says("Deaths")) == deaths + 1, "paid $" .. 5000 - T.purse() .. ", deaths " .. T.says("Deaths")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", sum == 0 and k == 0 or k > 0 and e.sum == sum and e.kind == "health", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  end
  T.mark() T.emit("player_spawned", {}) T.wait(3600)
  T.ok("only after dying, not after a load", T.purse() == 3000, "$" .. T.purse())
  T.purse(100, 0) T.mark()
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(3600)
  T.ok("too little money, in the account too: what the wallet has, the rest is written off, as the other hospital bills", T.purse() == 0 and T.told("$100 paid, the rest is written off"), T.notices())
  T.purse(100, 9000) T.mark()
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(4800)
  T.ok("the account holds it, but its switch is off (as it is at first): the account is left alone", not cfg.account and T.purse() == 0 and select(2, T.purse()) == 9000 and T.told("$100 paid, the rest is written off"), "$" .. T.purse() .. " and $" .. tostring(select(2, T.purse())))
  local level = cfg.level
  T.toggle("Bills may be paid from the account", true) T.later(function() cfg.account = nil end)
  T.ok("its row switches it on, and the level stays what it was", cfg.account == true and cfg.level == level, tostring(cfg.account) .. ", level " .. tostring(cfg.level))
  T.purse(100, 9000) T.mark()
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(3600) T.till(4000, function() return select(2, T.purse()) == 7000 end) T.wait(1200)
  T.ok("the wallet does not hold it: from the account, once", T.purse() == 100 and select(2, T.purse()) == 7000 and T.told("from your account"), "$" .. T.purse() .. " and $" .. tostring(select(2, T.purse())))
  do local k, e = T.sent("expense") T.ok("and Economy hears of that as well", k == 1 and e.sum == 2000 and e.kind == "health", k .. " times") end
  local refuse = true
  T.fakeVh("cash_take", function(...) if refuse then return false, "the save is protected" end return vh.cash_take(...) end)
  local B = T.need("bills") T.later(function() local l = B.list() for i = #l, 1, -1 do l[i] = nil end vh.store.set("hardcore.bills", nil) end)
  T.purse(5000, 0) T.mark()
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(3600)
  T.ok("the game refuses the payment: the bill waits, and it says why", T.purse() == 5000 and B.open() == 1 and T.told("waits: the save is protected"), T.notices())
  T.ok("the page shows it", T.says("Bills that wait (in testing)"):find("^1, %$%d+: the save is protected$") ~= nil, T.says("Bills that wait (in testing)"))
  -- the wallet has a part of it, and the game refuses that part: nothing was taken, so nothing is written off
  T.purse(40, 0) local how = B.charge("Hospital", "a part", 90) local l = B.list()
  T.ok("the part the wallet has is refused: all of it waits", how == "waits" and T.purse() == 40 and #l == 2 and l[2].sum == 90, tostring(how) .. ", $" .. T.purse()) l[2] = nil T.purse(5000, 0)
  refuse = false B.tick(vh.ticks() + 200000) T.wait(100)
  T.ok("later it goes through, once", T.purse() == 3000 and B.open() == 0, "$" .. T.purse())
  B.tick(vh.ticks() + 400000) T.wait(100) T.ok("and not again", T.purse() == 3000)
  T.purse(5000) T.set("billed", -99999)
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.emit("hospital_bill", {}) T.wait(3600)
  T.ok("no second bill beside the one of Injuries", T.purse() == 5000, "$" .. T.purse())
  T.set("billed", -99999)
end)
local function noLoad() if T.has("loadedAt") then T.set("loadedAt", -99999) end end
T.case("a death that does not count: the level was off, or a save was loaded instead", function()
  alone("Hospital bill", 3) noLoad() T.later(function() noLoad() T.set("died", false) end)
  T.choose("Level", 1) T.wait(200)                 -- "As the game": the part does nothing
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(300)
  alone("Hospital bill", 3) T.purse(5000) T.mark()
  T.emit("player_spawned", {}) T.wait(3600)        -- the next load, with a level again
  T.ok("you died while the level was off: the next load costs nothing", T.purse() == 5000, "$" .. T.purse())
  T.emit("player_died", {}) T.wait(300) T.emit("save_loaded", {matched = true, from = "save 3"}) T.wait(100) T.emit("player_spawned", {}) T.wait(3600)
  T.ok("you load a save while you lie dead: nothing to pay", T.purse() == 5000, "$" .. T.purse())
  noLoad()
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(300) T.emit("save_loaded", {matched = true, from = "save 3"}) T.wait(3600)
  T.ok("the same when the load is told a moment later", T.purse() == 5000, "$" .. T.purse())
  noLoad()
  T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {}) T.wait(3600)
  T.ok("a real death still costs", T.purse() == 3000, "$" .. T.purse())
  -- since 2026-12-26 the menu says why there is a new body
  for _, why in ipairs({"load", "switch"}) do
    noLoad() T.purse(5000) T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {why = why}) T.wait(3600)
    T.ok("the menu says it was a " .. why .. ": nothing to pay", T.purse() == 5000, "$" .. T.purse())
  end
  T.emit("save_loaded", {matched = true, from = "save 3"}) T.wait(100) T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {why = "death"}) T.wait(3600)
  T.ok("it says a death, some seconds after a load: that one costs", T.purse() == 3000, "$" .. T.purse())
  T.purse(5000) T.emit("player_died", {}) T.wait(300) T.emit("player_spawned", {why = "death"}) T.wait(300) T.emit("save_loaded", {matched = true, from = "save 3"}) T.wait(3600)
  T.ok("and a load right after it does not", T.purse() == 5000, "$" .. T.purse())
  T.set("billed", -99999)
end)

T.case("the police remember your car", function()
  alone("Police remember your car", true)
  T.slide("Remember it for", 30)
  local function flee(model, name)                           -- wanted in that car, and they lose you
    me.model, me.name, me.near, me.car, me.wanted = model, name, false, true, 2 T.wait(1300)
    me.wanted = 0 T.wait(1300)
  end
  T.mark() flee(222, "a_m_y_beach_01")
  T.ok("after a chase they have the description", T.told("your car's description for 30 minutes") and T.says("Police look for your car"):find("min more", 1, true) ~= nil, T.says("Police look for your car"))
  T.mark() me.near = true T.wait(1300)
  T.ok("other people do not care", T.called(STAR) == 0, T.called(STAR) .. " times")
  T.press("Forget my car's description") T.wait(100)
  T.ok("the button makes them forget it", T.says("Police look for your car") == "no", T.says("Police look for your car"))
  flee(111, "s_m_y_police_01")
  me.near, me.sees = true, false T.mark() T.wait(1300)
  T.ok("an officer who does not see you", T.called(STAR) == 0, T.called(STAR) .. " times")
  me.sees = true T.mark() T.wait(1300)
  T.ok("an officer who sees the car: a star", T.called(STAR) >= 1 and T.last(STAR) == 1 and T.told("recognised your car"), T.notices())
  me.car = false T.mark() T.wait(1300)
  T.ok("on foot you are nobody", T.called(STAR) == 0, T.called(STAR) .. " times")
  me.car, me.model = true, 333 T.mark() T.wait(1300)
  T.ok("in another car too", T.called(STAR) == 0, T.called(STAR) .. " times")
  me.model, me.parts = 111, {1, 2, 9} T.mark() T.wait(1300)
  T.ok("with other parts they lose it", T.called(STAR) == 0 and T.told("looks different now") and T.says("Police look for your car") == "no", T.notices())
  flee(111, "s_m_y_police_01")
  T.need("apb").till = os.time() - 1
  me.near = true T.mark() T.wait(1300)
  T.ok("after the time is over they forget", T.called(STAR) == 0 and T.says("Police look for your car") == "no", T.effects())
  me.near = false flee(111, "s_m_y_police_01")
  T.toggle("Police remember your car", false) T.wait(100)
  T.ok("switched off: forgotten", T.says("Police look for your car") == "no", T.says("Police look for your car"))
end)

T.case("who is police", function()
  start("Realistic") me.near = true
  local sees = T.need("copSees")
  local function police(name) T.set("known", {}, "=police") me.name = name return sees(35) ~= nil end
  for _, name in ipairs({"s_f_x_ca_policeambient_00", "s_f_x_mc_policedispatch_00", "s_m_x_vb_policebeach_00", "s_m_x_vd_policeairporttacticallight_00", "s_m_x_kc_tacticalheavy_00", "s_m_x_aa_armoredswat_00",
                         "s_m_x_aa_lightarmoredswat_00", "ci_up_mmcops_f_00", "ie_copsc_m_01", "cs_deputy_preci", "s_f_m_dirtycops_00"}) do
    T.ok(name, police(name))
  end
  for _, name in ipairs({"ex_discopa_m_00", "s_m_x_aa_coastguardtacticallight_00", "s_m_x_aa_armoredtruckdriver_00", "cs_fire_marshal", "a_m_y_beach_01", ""}) do
    T.ok("not " .. (name ~= "" and name or "a model without a name"), not police(name))
  end
  me.name = nil T.set("known", {}, "=police") T.ok("nor a model nobody knows", sees(35) == nil)
  me.name = "s_m_x_ca_policeambient_00" T.ok("known later: asked again", sees(35) ~= nil)
  local asked = 0
  T.fakeVh("model_name", function() asked = asked + 1 return me.name, "ped" end)
  sees(35) sees(35) T.ok("one question for each model", asked == 0, asked .. " questions")
  T.fakeVh("model_key", function() end) T.ok("nor somebody without a model", sees(35) == nil)
end)

T.case("speeding fines", function()
  alone("Speeding fines", true)
  T.slide("A fine costs", 250)
  me.car, me.ms = true, 32 luck(.2)                          -- 115 kph
  me.near = true T.mark() T.wait(1300)
  T.ok("115 kph past an officer: nothing", T.purse() == 5000 and T.called(STAR) == 0, "$" .. T.purse())
  me.ms, me.near = 36, false T.wait(1300)                    -- 130 kph
  T.ok("130 kph without police: nothing", T.purse() == 5000 and T.called(STAR) == 0, "$" .. T.purse())
  me.near = true T.mark() T.wait(1300)
  T.ok("130 kph past an officer: a fine of $250", T.purse() == 4750 and T.told("speeding fine: $250 (over 120 kph)"), T.notices()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 250, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.wait(2000)
  T.ok("one a minute", T.purse() == 4750, "$" .. T.purse())
  T.set("lastFine", 0) T.slide("A fine costs", 1000) T.purse(400) T.mark() T.wait(1300)
  T.ok("no money: a star", T.purse() == 400 and T.called(STAR) == 1 and T.told("want a word"), T.notices())
  T.purse(5000) luck(.8) T.set("lastFine", 0) T.mark() T.wait(1300)
  T.ok("or a star at once", T.purse() == 5000 and T.called(STAR) == 1 and T.told("in front of the police"), T.notices())
  T.emit("police_supremacy", {}) T.set("lastFine", 0) T.wait(100) T.mark() T.wait(1300)
  T.ok("Police Supremacy stops you itself", T.called(STAR) == 0 and T.purse() == 5000, T.effects())
  T.set("policeAt", -99999) T.fakeVh("better", {running = function(id) return id == "traffic-law" end}) T.set("lastFine", 0) T.mark() T.wait(1300)
  T.ok("Traffic rules writes the ticket: not two for one moment", T.called(STAR) == 0 and T.purse() == 5000, "$" .. T.purse()) T.fakeVh("better", {running = function() return false end})
  me.wanted = 1 T.set("lastFine", 0) T.mark() T.wait(1300)
  T.ok("no fine while you are wanted", T.called(STAR) == 0 and T.purse() == 5000, T.effects())
end)

T.case("a fine by letter", function()
  alone("Speeding fines", true) T.toggle("Pay now or by letter", true) T.slide("A fine costs", 250) T.fakeVh("better", {running = function(id) return id == "economy" end})
  me.car, me.ms, me.near = true, 40, true luck(.2) T.set("lastFine", 0) T.mark() T.wait(1300)
  T.ok("you are asked", T.panel() ~= nil and T.panel().text:find("144 kph", 1, true) ~= nil and T.purse() == 5000, T.panel() and T.panel().text) T.answer("no") T.wait(80)
  local k, v = T.sent("bill") T.ok("by letter: a fifth more, among your bills", k == 1 and v.amount == 300 and v.kind == "fine" and T.purse() == 5000 and T.called(STAR) == 0, v and v.amount)
  T.set("lastFine", 0) T.wait(1300) T.answer("yes") T.wait(80) T.ok("now: at once", T.purse() == 4750, "$" .. T.purse())
end)
T.case("missions are free", function()
  start("Hardcore") local on = true T.fakeVh("mission", function() return on end) T.set("nextStory", 0) T.set("lastFine", 0) T.wait(200)
  T.ok("a mission: the game's own healing", T.last(REGEN) == 1.0, tostring(T.last(REGEN))) T.wait(100) me.health = 160 T.wait(200) T.ok("and its own damage", me.health == 160, me.health)
  me.car, me.ms, me.near, me.wanted = true, 40, true, 0 T.mark() T.wait(1300) T.ok("no fine and no star", T.purse() == 5000 and T.called(STAR) == 0, T.effects())
  T.emit("player_died", {}) T.wait(100) T.ok("a failed mission brings no bill", T.need("died") == false) me.car = false
  T.emit("player_spawned", {why = "death"}) T.wait(100) T.ok("the mission begins again: still the game's own healing", T.last(REGEN) == 1.0, tostring(T.last(REGEN)))
  on = false T.set("nextStory", 0) T.wait(200) T.ok("afterwards the level counts again", T.last(REGEN) == 0.0, tostring(T.last(REGEN))) me.health = 140 T.wait(200) T.ok("damage as well", me.health < 140, me.health)
  T.set("apb", {model = 111, parts = "", till = os.time() + 900}) T.emit("custody", {on = true, place = "x"}) T.wait(50) T.ok("behind bars: nobody looks for the car", T.get("apb") == nil and T.says("Police look for your car") == "no", T.says("Police look for your car"))
end)
T.case("a mode of its own is left alone", function()
  start("Hardcore") T.fakeVh("mission", function() return false end) T.later(function() T.emit("mode_on", {from = "test", on = false}) T.wait(60) modeOver() end)
  T.emit("mode_on", {from = "test", on = true}) T.set("nextStory", 0) T.wait(200) T.ok("the game's own healing", T.last(REGEN) == 1.0, tostring(T.last(REGEN)))
  T.emit("mode_on", {from = "test", on = false}) T.set("nextStory", 0) T.wait(200) T.ok("afterwards the level counts again", T.last(REGEN) == 0.0, tostring(T.last(REGEN)))
end)
T.case("alive for", function()
  start("Realistic")
  T.set("aliveSince", vh.ticks() - 125 * 60000)
  T.ok("the time since the last death", T.says("Alive for"):find("125 min", 1, true) == 1, T.says("Alive for"))
  T.emit("player_died", {}) T.wait(200) T.emit("player_spawned", {}) T.wait(200)
  T.ok("starts again, the best is kept", T.says("Alive for") == "0 min, best 125 min", T.says("Alive for"))
  T.set("billed", vh.ticks())
end)

-- ---- 0.4.0: one life, the rule book, challenges, jamming
local Z = T.need("runs")
local function life(challenge, money)                               -- a run of its own, and nothing of it stays
  start("Realistic")
  local was, past = T.need("run", "=run"), T.need("past", "=run")
  local kept = {} for i, r in ipairs(past) do kept[i] = r end
  T.keep(T.need("cfg", "=run"))
  T.later(function() T.set("run", was, "=run") for i = #past, 1, -1 do past[i] = nil end for i, r in ipairs(kept) do past[i] = r end T.need("save", "=run")() vh.store.set("hardcore.runs", past) end)
  T.set("run", nil, "=run") for i = #past, 1, -1 do past[i] = nil end T.set("grace", 0, "=run")
  me.day = 10
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 0) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return me.day end)
  if money then T.purse(money) end
  T.choose("Challenge for the next run", challenge)
  T.press("Begin or end a run")
  return function() return T.need("run", "=run") end
end

T.case("one life, and a death that is not real", function()
  T.purse(300)
  local run = life("None")
  T.ok("a run begins", run() ~= nil and T.says("This run") == "0 days, $0 earned, 0 deeds", T.says("This run"))
  me.day = 11 Z.count() me.day = 13 Z.count() me.day = 25 Z.count()
  T.ok("three days; a jump to another save counts none", run().days == 3, run().days .. " days")
  T.emit("income", {from = "test", what = "test", sum = 120, kind = "wage"}) T.emit("deed", {what = "rescue", points = 3}) T.emit("deed", {what = "theft", points = -4}) T.wait(200)
  T.ok("money and deeds count", run().earned == 120 and run().deeds == 2 and run().good == 1 and run().bad == 1, T.says("This run"))
  T.shot("one-life")
  local money, level, story = T.purse(), T.row("Level", "choice").value, vh.store.get("hardcore.cfg", {}).level
  T.emit("mode_on", {from = "test", on = false}) T.wait(60) T.emit("player_died", {}) T.wait(100) T.ok("a death in Outbreak does not end it", run() ~= nil) modeOver()
  T.mark() T.emit("player_died", {}) T.wait(300)
  T.ok("death ends the run", run() == nil and T.says("This run") == "none" and T.told("One life: over"), T.notices())
  T.ok("the best run is kept", T.says("Best run") == "3 days, $120 earned, 2 deeds", T.says("Best run"))
  T.ok("and nothing else: money, level and settings as before", T.purse() == money and T.row("Level", "choice").value == level and vh.store.get("hardcore.cfg", {}).level == story, T.effects())
  T.set("died", false) T.set("billed", vh.ticks())
end)

T.case("a run is written to the disk when something happened, not every five seconds", function()
  local run = life("None")
  local save, writes = T.need("save", "=run"), 0
  T.set("save", function() writes = writes + 1 return save() end, "=run") T.later(function() T.set("save", save, "=run") end)
  if T.has("keptAt", "=run") then T.set("keptAt", vh.ticks(), "=run") end
  for _ = 1, 6 do Z.count() end
  T.ok("half a minute in which nothing happened: no write", writes == 0 and run().minutes > 0.4, writes .. " writes")
  me.day = 11 Z.count()
  T.ok("a new day: written at once", writes == 1 and run().days == 1, writes .. " writes")
  if T.has("keptAt", "=run") then T.set("keptAt", vh.ticks() - 61000, "=run") end Z.count()
  T.ok("and once a minute", writes == 2, writes .. " writes")
end)
T.case("a life is told", function()
  local run = life("An honest life") me.day = 11 Z.count() me.day = 12 T.mark() Z.count() T.ok("two days: nothing yet", T.sent("diary_line") == 0) me.day = 13 Z.count() T.wait(60) T.ok("three: a word of it", T.told("begins to know you") and T.sent("diary_line") == 1, T.notices())
  run().days = 6 me.day = 14 Z.count() T.wait(60) T.ok("a week: the paper, too", T.sent("news") == 1)
  T.emit("deed", {what = "rescue", points = 3}) T.wait(60) T.ok("a good deed is fine", run().strikes == 0) T.emit("deed", {what = "theft", points = -3}) T.wait(60) T.ok("a bad one is a warning", run().strikes == 1, run().strikes)
  for _, c in ipairs({{0, 0, "Hardly anybody"}, {4, 1, "will miss you"}, {1, 4, "Nobody"}, {2, 2, "Some"}}) do T.ok("remembered: " .. c[1] .. " good, " .. c[2] .. " bad", Z.verdict({good = c[1], bad = c[2]}):find(c[3], 1, true) ~= nil, Z.verdict({good = c[1], bad = c[2]})) end
  T.mark() T.emit("player_died", {}) T.wait(200) local k, v = T.sent("life_over") T.ok("the end is told", k == 1 and v.days == 7 and T.told("What stays of it"), T.notices()) T.set("died", false) T.set("billed", vh.ticks())
  run = life("Never wanted") me.wanted = 1 Z.count() T.ok("never wanted: a star is a warning", run().strikes == 1) me.wanted = 0
end)
T.case("each of the two has a life of their own", function()
  local run = life("None") local whose = T.need("whose", "=run") local who = whose.now() local other = who == "lucia" and "jason" or "lucia"
  local kept = whose.get("run", nil, other) T.later(function() whose.set("run", kept, other) T.set("who", who, "=whose") end)
  whose.set("run", {days = 4, last = 10, earned = 0, deeds = 0, good = 0, bad = 0, minutes = 0, challenge = 1, strikes = 0, step = 0}, other) local mine = run()
  T.fakeVh("model_name", function() return "player_" .. other, "ped" end) whose.check() T.ok("the other one's life goes on where it was", run() ~= nil and run().days == 4, run() and run().days)
  T.fakeVh("model_name", function() return "player_" .. (who == "you" and "jason" or who), "ped" end) if who ~= "you" then whose.check() T.ok("and yours", run() ~= nil and run().days == mine.days, run() and run().days) end
end)
T.case("the rule book sets all parts", function()
  start("Off") T.keep(T.need("book", "=run")) T.keep(T.need("book", "=run").parts)
  T.later(function() vh.store.set("hardcore.book", T.need("book", "=run")) end)
  for i, name in ipairs({"Gentle", "Realistic", "Hard", "Merciless"}) do
    T.mark() T.choose("One step for all parts", name) T.wait(150)
    local k, v = T.sent("rules")
    T.ok(name .. ": told to all", k == 1 and v.step == i and v.parts.needs and v.parts.injuries and v.parts.firefights and v.parts["police-supremacy"] and v.parts.economy, tostring(k))
    T.ok(name .. ": this part follows", T.row("Level", "choice").value == ({1, 2, 3, 3})[i], "level " .. T.row("Level", "choice").value)
  end
  T.toggle("Rule book: Economy", false) T.toggle("Rule book: Hardcore itself", false) T.mark() T.choose("One step for all parts", "Gentle") T.wait(150)
  local _, v = T.sent("rules") T.ok("single pieces can be left out", v.parts.economy == false and v.parts.needs == true and T.row("Level", "choice").value == 3, "level " .. T.row("Level", "choice").value)
  T.mark() T.choose("One step for all parts", "Not used") T.wait(150) T.ok("closed: nobody is told anything", T.sent("rules") == 0, T.notices())
end)

T.case("challenges", function()
  local run = life("No firearm") T.mark()
  Z.shot(0) T.ok("a shot: one warning", run().strikes == 1 and not run().lost and T.told("Once more"), T.notices())
  Z.shot(0) T.ok("not twice for one magazine", run().strikes == 1)
  T.set("grace", 0, "=run") T.mark() Z.shot(0) T.ok("the second time it is lost, the run goes on", run().lost == true and run() ~= nil and T.says("Challenge") == "No firearm: lost", T.says("Challenge"))
  run = life("Never at the wheel") T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return me.driver and vh.native("PLAYER::PLAYER_PED_ID") or nil end)
  me.car = true for _ = 1, 4 do Z.count() end T.ok("as a passenger: fine", run().strikes == 0)
  me.driver = true Z.count() T.ok("five seconds at the wheel: not yet", run().strikes == 0) Z.count() T.ok("ten: a warning", run().strikes == 1) me.car = false
  run = life("Start from zero", 500) Z.count() T.ok("what you had is left alone", run().strikes == 0 and T.purse() == 500, "$" .. T.purse())
  T.purse(900) Z.count() T.purse(520) Z.count() T.ok("what you earned may go", run().strikes == 0)
  T.purse(300) Z.count() T.ok("what you had before may not", run().strikes == 1, "$" .. T.purse())
  T.press("Begin or end a run") T.wait(200) T.ok("ending it asks first", T.panel() and T.panel().kind == "decide" and run() ~= nil) T.answer("end") T.wait(200) T.ok("ended", run() == nil)
end)

T.case("a gun that jams", function()
  start("Realistic") local c = T.need("cfg", "=run") T.keep(c)
  local wear = T.need("wear", "=run") T.later(function() T.set("wear", wear, "=run") end)
  T.ok("off from the start", c.jam == false)
  T.fake("WEAPON::MAKE_PED_RELOAD", true) T.fake("PED::IS_PED_RELOADING", true)
  local random = math.random T.later(function() math.random = random end) math.random = function(a) if a then return random(a) end return 0 end
  T.set("wear", 400, "=run") Z.shot(0) T.ok("off: no jam", T.called("WEAPON::MAKE_PED_RELOAD") == 0)
  T.toggle("Guns can jam", true)
  T.set("wear", 0, "=run") local first for i = 1, 400 do Z.shot(0) if T.called("WEAPON::MAKE_PED_RELOAD") > 0 then first = i break end end
  T.value("the first jam at the earliest after, shots", first) T.ok("never in the first 90 shots", first == 91, tostring(first))
  T.set("wear", 400, "=run") T.near("400 shots without cleaning: 4 % a shot", Z.chance(), 4, .01)
  T.set("wear", 200, "=run") T.mark() T.wait(5200) local _, told = T.sent("gun_wear") T.ok("the weapon display hears how dirty it is", told and told.shots == 200 and told.risk > 1, told and told.shots)
  T.press("Clean my guns") T.ok("cleaned: no risk", Z.chance() == 0, T.says("Shots since the last cleaning"))
end)

T.case("an ambulance without Injuries", function()
  start("Realistic") T.purse(1000)
  local real = T.need("runs", "=run") T.later(function() T.set("runs", real, "=run") end) T.set("runs", function(id) return id == "hospital" end, "=run")
  T.set("ride", nil, "=run") T.set("askAt", -999999, "=run") T.fakeVh("mission", function() return false end)
  me.health = 40 T.set("lastHealth", nil) T.mark() T.wait(1300)
  T.ok("nearly dead: a question", T.panel() and T.panel().kind == "call", T.panel() and T.panel().text) T.answer("yes") T.wait(200)
  local k, a = T.sent("hospital_ask") T.ok("the hospital is asked", k == 1 and a.who == "player" and a.hurt >= 75, tostring(a and a.hurt))
  T.emit("hospital_state", {id = a.id, state = "coming"}) T.emit("hospital_state", {id = a.id, state = "treated", cost = 300}) T.wait(300)
  T.ok("treated: healthy, $300", me.health == 200 and T.purse() == 700, me.health .. ", $" .. T.purse())
  do local _, b = T.sent("hospital_bill") T.ok("the others hear the sum under both names", b and b.sum == 300 and b.amount == 300) end
end)

-- the last one: off in the middle of the hardest level
T.case("switched off and on again", function()
  start("Hardcore")
  me.near, me.car, me.health = true, true, 60 T.wait(2500)
  T.key("Seatbelt on / off")
  T.ok("everything is set", T.last(REGEN) == 0 and T.last(BREATH) == 10 and math.abs(T.last(MOVE) - 1.5) < .01 and T.last(HEAD) == 10 and T.last(FIRES) == 1, "healing x" .. T.last(REGEN))
  T.part("hardcore", false)
  T.switch("healing as always", REGEN, 1, 1)
  T.switch("breath as always", BREATH, 30, 30)
  T.switch("steps as always", MOVE, 3, 3)
  T.switch("headshots as always", HEAD, 1, 1)
  T.switch("cars burn as always", FIRES, 0, 0)
  T.mark() me.health = 20 T.wait(1500)
  T.ok("nothing is touched any more", T.effects() == "" and me.health == 20, T.effects())
  T.part("hardcore", true) T.wait(1200)
  T.ok("the level is remembered", T.row("Level", "choice").value == 3 and T.last(REGEN) == 0, "level " .. T.row("Level", "choice").value)
  T.choose("Level", "Off")
end)
-- Badly hurt, and with a hurt leg of Injuries, the game is given a highest pace in every frame. In metres, with the stick and the sprint key held
-- as you do it (question 522 on 2026-12-27: 1.0 is a walk; a walk that is a task was never slower).
T.case("the pace of a hurt leg, in metres", function()
  if T.rehearsal then return end
  T.real(MOVE)
  local me = vh.native("PLAYER::PLAYER_PED_ID")
  local at, way = vh.native("ENTITY::GET_ENTITY_COORDS", me, true), vh.native("ENTITY::GET_ENTITY_HEADING", me)
  local function run(most)
    local from, t0, begun = nil, nil, vh.ticks()
    while vh.ticks() - begun < 3500 do
      vh.native("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat("INPUT_MOVE_UD"), -1.0) vh.native("PAD::SET_CONTROL_VALUE_NEXT_FRAME", 0, vh.joaat("INPUT_SPRINT"), 1.0)
      if most < 3 then vh.native(MOVE, me, most) end
      if not from and vh.ticks() - begun >= 1000 then from, t0 = vh.native("ENTITY::GET_ENTITY_COORDS", me, true), vh.ticks() end
      vh.wait(1)
    end
    local e = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
    local far = math.sqrt((e.x - from.x) ^ 2 + (e.y - from.y) ^ 2) / (vh.ticks() - t0) * 10000
    vh.native(MOVE, me, 3.0) vh.native("TASK::CLEAR_PED_TASKS", me, true, true)
    vh.native("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, at, false, false, false, 0.0) vh.native("ENTITY::SET_ENTITY_HEADING", me, way) T.wait(900)
    return far
  end
  local usual, hurt, broken = run(3), run(1.5), run(.7)
  T.game("a hurt leg slows you down", hurt < usual * .9 and broken < hurt, string.format("%.1f metres in ten seconds, hurt %.1f, broken %.1f", usual, hurt, broken))
end)

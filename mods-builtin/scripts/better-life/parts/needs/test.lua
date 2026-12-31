-- Test of Needs (docs/mod-tests.md): hunger, thirst and sleep go down step by step, and each step must reach the game.
local HEAL, USE, BREATH = "PED::_SET_HEALTH_RECHARGE_MULTIPLIER", "PED::_SET_STAMINA_DEPLETION_MULTIPLIER", "PED::_SET_STAMINA_RECHARGE_MULTIPLIER"
local DRUNK, MOVE, LIFE = "PED::_SET_PED_DRUNKNESS", "PED::SET_PED_MAX_MOVE_BLEND_RATIO", "ENTITY::SET_ENTITY_HEALTH"
local values, cfg = T.need("values"), T.need("cfg")
local GENTLE, REALISTIC, DEADLY = 2, 3, 4

local function fine()                                        -- a rested person without any trouble, fitness 0 so that it counts for nothing
  T.keep(values) T.keep(cfg)
  for k, v in pairs({food = .9, drink = .9, rest = .9, wet = 0, chill = 0, cold = 0, fit = 0, stress = 0, dirt = 0, blood = 0, drunk = 0}) do values[k] = v end
  T.need("warned") T.set("warned", {})
  T.wait(400)
end
local function put(k, v) values[k] = v T.value(k, v) T.wait(700) end

-- one bar, five steps: what the game is told at each, and the way back
local function steps(k, native, rest, want, text)
  fine()
  T.choose("Strictness", REALISTIC)
  T.wait(400)
  for i, v in ipairs({.90, .34, .14, 0}) do
    T.mark()
    put(k, v)
    T.switch(k .. " at " .. math.floor(v * 100) .. " %", native, want[i], rest)
    if i > 1 then T.ok(k .. " at " .. math.floor(v * 100) .. " %: it says so", T.told(text[i - 1]), T.notices()) end
  end
  T.shot(k .. "-empty")
  put(k, .9)
  T.switch(k .. " full again", native, 1, rest)
end
T.case("the half-minute save: only when a bar has moved", function()
  fine()
  local V, writes = T.need("_ENV").vh, 0
  local set = V.store.set
  V.store.set = function(k, v) if tostring(k):find("who_", 1, true) then writes = writes + 1 end return set(k, v) end
  T.later(function() V.store.set = set end)
  T.set("nextSave", 0) T.wait(150) writes = 0
  local was = T.need("FULL_MINUTES") T.set("FULL_MINUTES", {food = 1e12, drink = 1e12, rest = 1e12}) T.later(function() T.set("FULL_MINUTES", was) end)
  local before = vh.json.encode(values)
  T.set("nextSave", 0) T.wait(150) T.set("nextSave", 0) T.wait(150)
  T.ok("nothing moved: nothing is written", vh.json.encode(values) ~= before or writes == 0, writes .. " writes")
  values.food = .5 T.set("nextSave", 0) T.wait(150)
  T.ok("a bar moved: it is written once", writes == 1, writes .. " writes")
end)
T.case("the other one is played: the body you leave gets the game's values back", function()
  fine() T.choose("Strictness", REALISTIC) T.wait(400) put("rest", 0)
  T.ok("you can hardly stand", T.last(BREATH) < 1 and T.last(DRUNK) > 0, tostring(T.last(BREATH)) .. ", " .. tostring(T.last(DRUNK)))
  local old, back = "the one you left", {}                   -- a second body that exists only here: what is asked of it and set on it stays here
  local real = T.need("n") T.later(function() T.set("n", real) if T.has("feltOn") then T.set("feltOn", nil) end put("rest", .9) end)
  local function body(e) if T.has("feltOn") then T.set("feltOn", e) end end
  T.set("n", function(name, ...)
    local e, v = ...
    if e == old then if name == "ENTITY::DOES_ENTITY_EXIST" then return true end back[name] = v return end
    return real(name, ...)
  end)
  body(old) T.wait(400)
  T.ok("the next look sees another body: breath, walk and pace of the one you left are the game's again", back[BREATH] == 1 and back[DRUNK] == false and back[MOVE] == 3, vh.json.encode(back))
  T.ok("and the one you play is tired out as before", T.last(BREATH) < 1 and (T.has("feltOn") and T.get("feltOn")) ~= old, tostring(T.last(BREATH)))
  back = {} body(old) T.emit("player_spawned", {}) T.wait(60)
  T.ok("the game says so first: the same, before anything is forgotten", back[BREATH] == 1 and back[DRUNK] == false, vh.json.encode(back))
end)
T.case("the part is switched off, or you die: breath, walk and pace are the game's again", function()
  fine() T.choose("Strictness", REALISTIC) T.wait(400) put("rest", 0)
  T.ok("you can hardly stand", T.last(BREATH) < 1 and T.last(DRUNK) > 0 and T.last(MOVE) < 3, tostring(T.last(BREATH)) .. ", " .. tostring(T.last(DRUNK)) .. ", " .. tostring(T.last(MOVE)))
  T.later(function() put("rest", .9) end)
  T.mark() T.set("nextTick", vh.ticks() + 60000)             -- its look four times a second would set all of it again at once
  for _, fn in ipairs(T.need("running", "@better-life/main.lua").needs.stops) do fn() end
  T.ok("switched off: all three given back", T.last(BREATH) == 1 and T.last(DRUNK, 3) == 0 and T.last(MOVE) == 3, tostring(T.last(BREATH)) .. ", " .. tostring(T.last(DRUNK, 3)) .. ", " .. tostring(T.last(MOVE)))
  T.set("nextTick", 0) T.wait(400) T.mark() T.set("nextTick", vh.ticks() + 60000)
  T.emit("player_died", {}) T.wait(60)
  T.ok("you die: the same", T.last(BREATH) == 1 and T.last(DRUNK, 3) == 0, tostring(T.last(BREATH)) .. ", " .. tostring(T.last(DRUNK, 3)))
  T.set("nextTick", 0) T.set("died", false)
end)
T.case("you die and wake up fed, but a save loaded meanwhile is as it was", function()
  fine() T.later(function() fine() T.set("died", false) end)
  for _, why in ipairs({"load", "switch", "death"}) do
    T.set("nextTick", vh.ticks() + 60000) put("food", .1) T.emit("player_died", {}) T.wait(60) T.emit("player_spawned", {why = why}) T.wait(60)
    local food = T.need("values").food
    T.ok(why .. (why == "death" and ": the hospital has fed you" or ": as hungry as before"), why == "death" and food >= .5 or why ~= "death" and food <= .1, food)
  end
  T.set("nextTick", 0)
end)
T.case("hunger step by step", function() steps("food", HEAL, 1, {1, .5, 0, 0}, {"getting hungry", "very hungry", "starving"}) end)
T.case("thirst step by step", function() steps("drink", USE, 1, {1, 1.4, 2, 2.5}, {"getting thirsty", "very thirsty", "dying of thirst"}) end)
T.case("tiredness step by step", function() steps("rest", BREATH, 1, {1, .7, .4, .25}, {"getting tired", "very tired", "hardly stand"}) end)

T.case("how it warns you", function()
  fine()
  T.choose("Strictness", REALISTIC)
  local seen = {}
  T.fakeVh("note", function(v) seen[#seen + 1] = v return vh.note(v) end)
  put("food", .34)
  T.ok("where you cannot miss it, under its own title", #seen == 1 and seen[1].kind == "alarm" and seen[1].title == "Your body" and seen[1].text:find("getting hungry", 1, true) ~= nil, #seen .. " times, " .. T.notices())
  put("food", .30) T.wait(1000)
  T.ok("once for each step", #seen == 1, #seen .. " times")
  put("food", .14)
  T.ok("the next step again", #seen == 2 and seen[2].text:find("very hungry", 1, true) ~= nil, #seen .. " times")
  T.emit("fed", {food = .8}) T.wait(700) put("food", .34)
  T.ok("after a meal from the beginning", #seen == 3 and seen[3].text:find("getting hungry", 1, true) ~= nil, #seen .. " times")
  T.toggle("Warn me", false)
  put("food", .14) put("drink", .14) put("rest", .14)
  T.ok("switched off: silent", #seen == 3, #seen .. " times")
end)

T.case("no sleep: you sway, walk slowly and your eyes close", function()
  fine()
  T.choose("Strictness", REALISTIC)
  T.mark()
  put("rest", 0)
  T.switch("swaying at 0 % sleep", DRUNK, .35, 0)
  T.wait(500)
  T.ok("slow steps at 0 % sleep", T.called(MOVE) > 0, T.called(MOVE) .. " times in half a second")
  T.game("the game says you sway", (vh.native("PED::_GET_PED_DRUNKNESS", vh.native("PLAYER::PLAYER_PED_ID")) or 0) > .3, "drunkness " .. tostring(vh.native("PED::_GET_PED_DRUNKNESS", vh.native("PLAYER::PLAYER_PED_ID"))))
  put("rest", .9)
  T.switch("walking straight again", DRUNK, 0, 0)
end)

T.case("frayed nerves: the view stays yours while you aim", function()
  fine()
  T.choose("Strictness", REALISTIC) values.stress = .9
  local look, far = {0.3, -0.1}, 0                           -- where you look: around, up
  T.fake("CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING", function() return look[1] end) T.fake("CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH", function() return look[2] end)
  T.fake("CAM::IS_GAMEPLAY_CAM_RENDERING", true) T.fake("PED::IS_PED_ON_FOOT", true)
  T.fake("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", function(h, p) look[1], look[2] = h, p far = math.max(far, math.abs(h - 0.3), math.abs(p + 0.1)) end)
  T.wait(900) T.ok("steady without aiming", far == 0, far)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", true) T.wait(3600)
  T.ok("while you aim the view is yours alone", far == 0, string.format("%.4f", far))
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", false)
  T.ok("and rests where you looked", T.till(3000, function() return T.need("view").size() == 0 and math.abs(look[1] - 0.3) < 1e-6 and math.abs(look[2] + 0.1) < 1e-6 end), string.format("%.6f", look[1] - 0.3))
end)

T.case("a mission of the game takes nothing", function()
  fine() T.choose("Strictness", REALISTIC) local on = false T.fakeVh("mission", function() return on end) put("food", 0) T.wait(700)
  T.switch("starving outside a mission", HEAL, 0, 1) on = true T.wait(700) T.switch("in a mission you heal as ever", HEAL, 1, 1)
  T.toggle("Pause in missions of the game", false) T.wait(700) T.switch("switched off: hunger counts there, too", HEAL, 0, 1) T.toggle("Pause in missions of the game", true) on = false put("food", .9)  -- not only hunger: a cold, a glass too many and a bad stomach stay outside a mission as well
  cfg.alcohol, cfg.cold = true, true values.cold, values.drunk = 1, .6 T.wait(700)
  T.ok("outside: a cold costs breath, and the glass makes you sway", T.last(BREATH) < 1 and T.last(DRUNK) > .4, tostring(T.last(BREATH)) .. ", " .. tostring(T.last(DRUNK)))
  on = true T.wait(700)
  T.switch("in a mission your breath comes back as ever", BREATH, 1, 1) T.switch("you use it as ever", USE, 1, 1) T.switch("and you walk straight", DRUNK, 0, 0)
  on = false T.wait(700)
  T.ok("after it the cold and the glass count again", T.last(BREATH) < 1 and T.last(DRUNK) > .4, tostring(T.last(BREATH)) .. ", " .. tostring(T.last(DRUNK)))
  values.cold, values.drunk = 0, 0
end)
T.case("a meal with somebody", function()
  fine() cfg.nerves = true values.stress, values.food = .5, .3 local n = 1 local id = vh.on("with_ask", function() vh.emit("with", {from = "friends", kind = "friend", n = n, names = n > 0 and {"Rosa"} or {}}) end) T.later(function() vh.off(id) end) T.mark() T.emit("fed", {food = .6}) T.till(2000, function() return T.sent("diary_line") > 0 end)
  T.ok("it calms, and stands in the diary", values.stress < .42 and T.sent("diary_line") == 1 and select(2, T.sent("diary_line")).text == "Ate with Rosa", string.format("%.2f", values.stress))
  n = 0 T.mark() T.emit("fed", {food = .6}) T.wait(400) T.wait(400) T.ok("alone it is only a meal", T.sent("diary_line") == 0)
end)
T.case("the four levels of strictness", function()
  fine()
  T.choose("Strictness", 1)
  put("food", 0) put("drink", 0)
  T.switch("Display only: healing untouched", HEAL, 1, 1)
  T.switch("Display only: breath untouched", USE, 1, 1)
  T.choose("Strictness", GENTLE)
  T.wait(700)
  T.switch("Gentle: starving only halves healing", HEAL, .5, 1)
  T.switch("Gentle: breath stops at the first step", USE, 1.4, 1)
  T.mark()
  T.wait(5000)
  T.ok("Gentle: no health is lost", T.called(LIFE) == 0, T.called(LIFE) .. " times")
  for _, mode in ipairs({REALISTIC, DEADLY}) do
    T.choose("Strictness", mode)
    T.set("nextLoss", 0)
    T.mark()
    T.wait(5500)
    local times, args = T.called(LIFE)
    T.ok((mode == DEADLY and "Deadly" or "Realistic") .. ": thirst costs health", times >= 1, times .. " times in 5.5 s, last to " .. tostring(args and args[2]))
  end
  T.emit("bleeding_out", {guard = true, floor = 100000, down = false}) T.wait(100)
  T.later(function() T.emit("bleeding_out", {guard = false, floor = 0, down = false}) end)
  T.set("nextLoss", 0) T.mark() T.wait(700)
  T.ok("Deadly with Bleeding out: not below its floor", T.called(LIFE) == 0, T.called(LIFE) .. " times")
  T.emit("bleeding_out", {guard = true, floor = 1, down = false}) T.wait(100)
  T.set("nextLoss", 0) T.mark() T.wait(700)
  T.ok("above it the loss is told", T.called(LIFE) >= 1 and T.sent("health_taken") >= 1, T.sent("health_taken"))
  T.emit("bleeding_out", {guard = true, floor = 1, down = true}) T.wait(100)
  T.set("nextLoss", 0) T.mark() T.wait(700)
  T.ok("lying on the ground nothing is lost here", T.called(LIFE) == 0, T.called(LIFE) .. " times")
  T.shot("starving")
end)

-- an empty bar lays you down: what the clock counts, what it waits for, and what is gone afterwards
local function outOf(k)
  fine() T.choose("Strictness", REALISTIC)
  T.fakeVh("mission", function() return false end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("ENTITY::IS_ENTITY_IN_AIR", false) T.fake("PED::IS_PED_SWIMMING", false) T.fake("PED::IS_PED_RAGDOLL", false)
  T.fakeVh("nearby_people", function() return {} end) T.fakeVh("cash_take", function() return false end)
  T.set("nextLoss", vh.ticks() + 600000) T.later(function() T.set("nextLoss", 0) end)
  values.x.out = nil T.later(function() values.x.out = nil end)
  local W = T.need("W") T.later(function() W.stop() end)
  values[k] = 0 T.mark() T.wait(300)
  return W
end
local function hourOf() return vh.native("CLOCK::GET_CLOCK_HOURS") * 60 + vh.native("CLOCK::GET_CLOCK_MINUTES") end
for k, o in pairs({drink = {180, 3, "pass out from thirst", .25}, food = {360, 3, "pass out from hunger", .25}, rest = {240, 4, "drop off where you are", .25}}) do
  T.case("an empty bar lays you down: " .. k, function()
    local W = outOf(k)
    W.tick(o[1] / 2 - 5) T.wait(300) T.ok("before half of it: nothing", not W.busy() and not T.told("about to"), T.notices())
    W.tick(10) T.ok("at half of it you are warned", T.told("about to"), T.notices())
    local before = hourOf()
    W.tick(o[1]) T.till(2500, function() return W.busy() end)
    T.ok("then you go down, and it says why", W.busy() and T.told(o[3]), T.notices())
    T.ok("you are up again by yourself", T.till(9000, function() return not W.busy() end))
    T.near("hours are gone", (hourOf() - before) % 1440 / 60, o[2], .2)
    T.ok("the bar is off zero, so you do not go down again at once", values[k] >= o[4] and W.due() == nil, string.format("%.2f", values[k]))
    T.ok("and it stands in the diary", T.sent("diary_line") >= 1, T.sent("diary_line"))
    T.ok("nobody took your last health", (T.last(LIFE, 2) or 1) > 0, tostring(T.last(LIFE, 2)))
  end)
end
T.case("passing out waits for a better moment", function()
  local W = outOf("drink") local wanted, speed, car = 2, 0, false
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return wanted end)
  W.tick(400) T.wait(1500) T.ok("not with the police behind you", not W.busy())
  wanted = 0 T.fakeVh("nearby_people", function() return {vh.native("PLAYER::PLAYER_PED_ID")} end) T.fake("PED::IS_PED_IN_COMBAT", true) T.wait(1500)
  T.ok("not in a fight", not W.busy())
  T.fake("PED::IS_PED_IN_COMBAT", false) T.fakeVh("nearby_people", function() return {} end)
  T.ok("then it comes", T.till(2500, function() return W.busy() end)) T.till(9000, function() return not W.busy() end)
end)
T.case("a glass of water in time", function()
  local W = outOf("drink") W.tick(120) values.drink = .5 T.wait(400) W.tick(1) values.drink = 0 W.tick(120) T.wait(1500)
  T.ok("the count begins anew", not W.busy() and W.due() == nil)
end)
T.case("Gentle and Display only never lay you down, Deadly only without sleep", function()
  local W = outOf("drink") values.rest = 0
  for i = 1, 2 do T.choose("Strictness", i) W.tick(2000) T.ok("step " .. i, W.due() == nil) end
  T.choose("Strictness", DEADLY) values.x.out = nil W.tick(2000) T.ok("Deadly: sleep", W.due() == "rest", tostring(W.due()))
end)
T.case("the mod is switched off while you lie there: light and legs come back", function()
  local W = outOf("drink") W.tick(400) T.till(2500, function() return W.busy() end) T.wait(4200)
  W.stop() T.ok("up at once", not W.busy() and T.last("ENTITY::FREEZE_ENTITY_POSITION", 2) ~= true, tostring(T.last("ENTITY::FREEZE_ENTITY_POSITION", 2)))
end)
T.case("Deadly with Bleeding out: at its floor you go down", function()
  fine() T.choose("Strictness", DEADLY) values.drink = 0
  T.later(function() T.emit("bleeding_out", {guard = false, floor = 0, down = false}) T.set("saveMe", false) end)
  T.emit("bleeding_out", {guard = true, floor = 100000, down = false}) T.set("nextLoss", 0) T.mark() T.wait(700)
  T.ok("it is told to lay you down", T.sent("go_down") == 1 and select(2, T.sent("go_down")).why == "thirst", T.sent("go_down"))
  T.emit("bleeding_out", {guard = true, floor = 100000, down = true}) T.wait(60) T.emit("bleeding_out", {guard = true, floor = 100000, down = false}) T.wait(60)
  T.ok("whoever got you up gave you water", values.drink >= .245, string.format("%.4f", values.drink))
end)

T.case("the clock empties the bars", function()
  fine()
  T.choose("Strictness", GENTLE)
  local h = vh.native("CLOCK::GET_CLOCK_HOURS")
  local function pass(speed)
    T.slide("How fast they run down", speed)
    vh.native("CLOCK::SET_CLOCK_TIME", 8, 0, 0, false)
    T.wait(600)
    local f, d, r = values.food, values.drink, values.rest
    for i = 1, 6 do vh.native("CLOCK::SET_CLOCK_TIME", 8, i * 9, 0, false) T.wait(500) end
    f, d, r = f - values.food, d - values.drink, r - values.rest
    T.value("an hour at " .. speed .. " %: food, water, rest", string.format("%.4f %.4f %.4f", f, d, r))
    return f, d, r
  end
  local f1, d1, r1 = pass(100)
  T.ok("an hour costs food, water and rest", f1 > .012 and f1 < .03 and d1 > .018 and d1 < .045 and r1 > .012 and r1 < .03, string.format("food %.3f, water %.3f, rest %.3f", f1, d1, r1))
  local f4, d4 = pass(400)
  T.ok("400 % is four times as fast", f4 > f1 * 3.4 and f4 < f1 * 4.6 and d4 > d1 * 3.2 and d4 < d1 * 4.8, string.format("food x%.1f, water x%.1f", f4 / f1, d4 / d1))
  T.toggle("Hunger", false)
  T.ok("Hunger off: the bar stays full", values.food == 1 and T.says("Food") == "not used", T.says("Food"))
  T.toggle("Hunger", true)
  vh.native("CLOCK::SET_CLOCK_TIME", h, 0, 0, false)
end)

T.case("buying food, drinks, coffee and beer", function()
  fine()
  for _, b in ipairs({{"Buy a meal ($15)", 15, "food", .6}, {"Buy a drink ($4)", 4, "drink", .5}, {"Buy a coffee ($5)", 5, "rest", .18}, {"Buy a beer ($6)", 6, "drunk", .12}}) do
    values.food, values.drink, values.rest, values.drunk = .2, .2, .2, 0
    T.purse(100)
    T.press(b[1])
    T.wait(3600)
    local got = values[b[3]] - (b[3] == "drunk" and 0 or .2)
    T.ok(b[1], math.abs(got - b[4]) < .03 and T.purse() == 100 - b[2], string.format("%s +%.2f, paid $%d", b[3], got, 100 - T.purse()))
  end
  T.purse(3) values.food = .2
  T.mark() T.press("Buy a meal ($15)") T.wait(3600)
  T.ok("without money there is no meal", values.food < .25 and T.purse() == 3 and T.told("not paid"), T.notices())
  T.press("Fill everything") T.wait(300)
  T.ok("Fill everything", values.food == 1 and values.drink == 1 and values.rest == 1, string.format("%.2f %.2f %.2f", values.food, values.drink, values.rest))
end)

T.case("what the game's own food and drink gives", function()
  fine()
  T.toggle("Beer, wine and spirits get to me", true)
  local ITEMS, ALCOHOL, ORDER, use = T.need("ITEMS"), T.need("ALCOHOL"), T.need("ORDER"), T.need("useItem")
  local bad, strong = {}, 0
  for id, v in pairs(ITEMS) do
    local sum = v[1] + v[2] + v[3]
    if not (v[1] >= 0 and v[1] <= .6 and v[2] >= -.1 and v[2] <= .6 and v[3] >= -.1 and v[3] <= .2 and sum >= -.05) then bad[#bad + 1] = string.format("0x%08X", id) end
  end
  for _, a in pairs(ALCOHOL) do strong = strong + 1 if a <= 0 or a > .35 then bad[#bad + 1] = "alcohol " .. a end end
  T.ok("every item within its limits", #ORDER == 68 and strong == 22 and #bad == 0, #ORDER .. " items, " .. strong .. " with alcohol; " .. table.concat(bad, ", "))
  for _, c in ipairs({{"a sandwich", 0xB34B51F9, .35, 0, 0, 0}, {"water", 0x69BC5388, 0, .5, 0, 0}, {"a coffee", 0xB1162090, 0, .15, .18, 0}, {"a beer", 0x9A004546, .03, .2, -.02, .12},
                      {"a whiskey", 0x2A91A3B2, 0, .03, -.05, .3}, {"crisps", 0x590FF684, .12, -.04, 0, 0}}) do
    values.food, values.drink, values.rest, values.drunk = .3, .3, .3, 0
    T.set("usedItem", nil) use(c[2], "test")
    local f, d, r, a = values.food - .3, values.drink - .3, values.rest - .3, values.drunk
    T.ok(c[1], math.abs(f - c[3]) < .001 and math.abs(d - c[4]) < .001 and math.abs(r - c[5]) < .001 and math.abs(a - c[6]) < .001, string.format("food %+.2f, drink %+.2f, rest %+.2f, alcohol %.2f", f, d, r, a))
  end
  values.food = .3 T.set("usedItem", nil) use(0xB34B51F9, "test") use(0xB34B51F9, "one less in your bag")
  T.ok("seen both ways it counts once", math.abs(values.food - .65) < .001, string.format("%.2f", values.food))
  values.food = .3 T.set("usedItem", nil) use(0x3ADCAB33, "test")
  T.ok("anything else gives nothing", values.food == .3, string.format("%.2f", values.food))
end)

T.case("alcohol step by step", function()
  fine()
  T.choose("Strictness", REALISTIC)
  T.toggle("Beer, wine and spirits get to me", true)
  T.set("drunkTold", 0)
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  for i, want in ipairs({{.12, 0, "a little"}, {.24, .20, "you feel it", "feel the alcohol"}, {.42, .40, "drunk", "you are drunk"}, {.72, .65, "very drunk", "very drunk"}}) do
    T.mark()
    T.emit("fed", {food = 0, drink = 0, alcohol = want[1] - values.drunk})
    T.wait(900)
    T.near("alcohol " .. want[1], values.drunk, want[1], .02)
    T.switch("alcohol " .. want[1] .. ": how you walk", DRUNK, want[2], 0, .06)
    T.ok("alcohol " .. want[1] .. ": the panel", T.says("In your blood"):find(want[3], 1, true) ~= nil, T.says("In your blood"))
    if want[4] then T.ok("alcohol " .. want[1] .. ": it says so", T.told(want[4]), T.notices()) end
    if want[2] > 0 then
      local has = vh.native("PED::_GET_PED_DRUNKNESS", ped)
      T.game("alcohol " .. want[1] .. ": the game has it", type(has) == "number" and math.abs(has - want[2]) < .08, "drunkness " .. tostring(has))
    end
  end
  T.shot("very-drunk")
  T.toggle("Beer, wine and spirits get to me", false)
  T.wait(700)
  T.switch("alcohol switched off: you walk straight", DRUNK, 0, 0)
end)

T.case("a cold", function()
  fine()
  T.choose("Strictness", REALISTIC)
  T.toggle("Rain and cold make me ill", true)
  values.chill = 1
  T.mark()
  T.need("catchCold")("test")
  T.wait(700)
  T.ok("the cold comes and says so", values.cold > 47 and T.told("caught a cold"), T.says("Cold"))
  T.switch("with a cold you get your breath back slowly", BREATH, .7, 1)
  T.toggle("Warn me", false) values.cold = 0 T.mark() T.need("catchCold")("test") T.wait(700)
  T.ok("Warn me off: it comes without a word", values.cold > 47 and T.notices():find("cold", 1, true) == nil, T.notices())
  T.toggle("Warn me", true)
  T.purse(100)
  T.press("Buy cold medicine ($25)")
  T.ok("medicine: a day less for $25", values.cold < 25 and T.purse() == 75, T.says("Cold")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 25 and e.kind == "health", k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.emit("medicine", {cold = 48}) T.wait(600)
  T.ok("a clinic cures it", values.cold == 0, T.says("Cold"))
  T.switch("breath as before", BREATH, 1, 1)
end)

T.case("fitness, nerves and looks", function()
  fine()
  T.choose("Strictness", REALISTIC)
  T.toggle("Sport makes me fitter", true)
  for _, f in ipairs({{0, 1}, {50, .9}, {100, .8}}) do values.fit = f[1] T.wait(700) T.switch("fitness " .. f[1], USE, f[2], 1) end
  T.mark()
  T.emit("calm", {by = -.6}) T.wait(1500)
  T.ok("fear frays your nerves and says so", math.abs(values.stress - .6) < .05 and T.told("nerves are fraying"), T.says("Nerves"))
  T.emit("calm", {by = .5}) T.wait(400)
  T.near("quiet settles them", values.stress, .1, .05)
  values.dirt, values.blood = .8, .5
  T.ok("bloody and dirty", T.says("You look"):find("bloody", 1, true) ~= nil, T.says("You look"))
  T.purse(100) T.mark()
  T.press("Pay for a shower ($10)") T.wait(300)
  T.ok("a shower for $10", values.dirt < .001 and values.blood == 0 and T.purse() == 90 and T.called("PED::CLEAR_PED_BLOOD_DAMAGE") == 1, T.says("You look")) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == 10, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
end)

T.case("what other parts hear and say", function()
  fine()
  values.rest, values.wet, values.stress = .2, .8, .4
  T.emit("slept", {hours = 7, place = "home"}) T.wait(500)
  T.ok("seven hours of sleep", values.rest > .95 and values.wet == 0 and values.stress == 0, string.format("rest %.2f, wet %.2f, nerves %.2f", values.rest, values.wet, values.stress))
  T.mark() T.wait(2600)
  local times, body = T.sent("body")
  T.ok("the body tells the others how it is", times >= 1 and type(body) == "table" and body.look ~= nil and body.drunk ~= nil, "body " .. times .. " times")
  T.mark() T.emit("day_ask", {}) T.wait(300)
  local _, day = T.sent("day_line")
  T.ok("the morning report", type(day) == "table" and tostring(day.text):find("food", 1, true) ~= nil, type(day) == "table" and day.text or "nothing")
end)

T.case("rain, a roof and dry again", function()
  fine()
  T.toggle("Rain and cold make me ill", true)
  T.toggle("My clothes count (in testing)", false)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil)
  local hour, minute = 9, 0
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour + minute // 60 end)
  T.fake("CLOCK::GET_CLOCK_MINUTES", function() return minute % 60 end)
  local function pass(minutes) for _ = 1, minutes // 15 do minute = minute + 15 T.wait(300) end end
  T.fake("MISC::GET_RAIN_LEVEL", 0.0) T.wait(600)
  pass(30)
  T.ok("no rain: dry", values.wet == 0, T.says("Clothes"))
  T.fake("MISC::GET_RAIN_LEVEL", 1.0)
  pass(60)
  T.ok("an hour in the rain: soaked", values.wet >= .9, T.says("Clothes") .. string.format(", %.2f", values.wet))
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 7)
  pass(60)
  T.ok("an hour under a roof: dry again", values.wet == 0, T.says("Clothes") .. string.format(", %.2f", values.wet))
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0)
  local need = 0
  while values.cold <= 0 and need < 480 do pass(30) need = need + 30 end
  T.ok("about three hours in the rain bring a cold", need >= 120 and need <= 300, need .. " minutes, " .. T.says("Cold"))
end)

-- The clothes and the weather exist only here; the clock runs by hand, a quarter of an hour at a time.
local COLD, WARM = "MISC::_0x40221393C9671267", "MISC::_0x95870E1A0ED5FA36"
local function outside(from, rain, warm, jacket, cold, hot)
  fine()
  T.toggle("Rain and cold make me ill", true)
  T.toggle("My clothes count (in testing)", true)
  T.toggle("Ask the game about cold weather (in testing)", cold ~= nil)
  T.fakeVh("outfit", function() return {pieces = 4, known = 4, warm = warm, jacket = jacket or false, mask = false} end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil)
  T.fake("PED::IS_PED_SWIMMING", false)
  T.fake("MISC::GET_RAIN_LEVEL", rain)
  T.fake(COLD, cold or false) T.fake(WARM, hot or false)
  local minute = 0
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return (from + minute // 60) % 24 end)
  T.fake("CLOCK::GET_CLOCK_MINUTES", function() return minute % 60 end)
  T.wait(1500)                                               -- the clothes are looked at once a second
  return function(minutes) for _ = 1, minutes // 15 do minute = minute + 15 T.wait(300) end return minute end
end
local function untilCold(...)
  local pass, minutes = outside(...), 0
  while values.cold <= 0 and minutes < 480 do minutes = pass(15) end
  return minutes
end
T.case("light clothes, trousers or a warm jacket in the rain", function()
  local light, usual, thick = untilCold(0, 1.0, .10), untilCold(0, 1.0, .40), untilCold(0, 1.0, .85, true)
  local text = string.format("%d, %d, %d minutes", light, usual, thick)
  T.value("a rainy night, minutes until the cold: light, usual, jacket", text)
  T.ok("the lighter, the sooner the cold", light < usual and usual < thick, text)
  T.ok("a jacket gives at least an hour more", thick - usual >= 60 and thick < 480, text)
end)
T.case("the game's cold and warm days", function()
  local cold, plain, warm = untilCold(9, 1.0, .40, false, true, false), untilCold(9, 1.0, .40, false, false, false), untilCold(9, 1.0, .40, false, false, true)
  T.ok("wet on a cold day: ill sooner, on a warm one later", cold < plain and plain < warm, string.format("%d, %d, %d minutes", cold, plain, warm))
end)
T.case("dry on a cold day", function()
  local pass = outside(9, 0.0, .10, false, true, false)
  T.mark()
  pass(360)
  T.ok("light clothes: you freeze and are told what to do", values.chill >= .5 and T.told("put something warm on"), string.format("chill %.2f, ", values.chill) .. T.notices())
  T.ok("but it brings no cold", values.cold == 0 and values.chill <= .71, T.says("Cold"))
  pass = outside(9, 0.0, .40, false, true, false) pass(360)
  T.ok("trousers and a shirt: no freezing", values.chill < .01, string.format("chill %.2f", values.chill))
end)
T.case("a warm jacket at noon", function()
  local function drunk(warm, jacket, cold)
    local pass = outside(12, 0.0, warm, jacket, cold, false)
    local before = values.drink
    pass(120)
    return before - values.drink
  end
  local shirt, coat, winter = drunk(.40), drunk(.85, true), drunk(.85, true, true)
  T.near("two hours in a warm jacket: thirstier by 1.3", coat / shirt, 1.3, .08)
  T.near("not on a cold day", winter / shirt, 1, .08)
end)

T.case("blood fades by itself in two days", function()
  local CLEAN = "PED::CLEAR_PED_BLOOD_DAMAGE"
  local pass = outside(9, 0.0, .40)
  T.toggle("Dirt and blood stay on me", true)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.mark()
  values.blood = 1
  pass(360)
  T.near("six hours: an eighth is gone", values.blood, .875, .02)
  T.emit("slept", {hours = 8, place = "street"}) T.wait(700)
  T.near("eight hours of sleep in the street count as well", values.blood, .708, .02)
  T.emit("slept", {hours = 24, place = "street"}) T.wait(700)
  T.near("a day later", values.blood, .208, .02)
  T.ok("still some left: the game keeps its blood", T.called(CLEAN) == 0, T.called(CLEAN) .. " times")
  T.emit("slept", {hours = 10, place = "street"}) T.wait(700)
  T.ok("two days: none left, and off your clothes", values.blood == 0 and T.called(CLEAN) == 1, string.format("%.2f, cleaned %d times", values.blood, T.called(CLEAN)))
  values.blood = 1
  T.emit("washed", {}) T.wait(400)
  T.ok("a shower still works at once", values.blood == 0 and T.called(CLEAN) == 2, string.format("%.2f", values.blood))
  values.blood = 1
  T.fake("PED::IS_PED_SWIMMING", true)
  pass(15)
  T.ok("a swim as well", values.blood == 0, string.format("%.2f", values.blood))
end)


-- ---- 0.9.0: what a meal does for hours, coffee, the rhythm, the heat, cooking, a delivery, training, habits. The clock is turned
-- by hand: X.tick is what the part calls for every few minutes of the game's clock.
local X = T.need("X")
local OUT = {sprint = false, swim = false, riding = false, roof = false, rain = 0, wet = 0, warmth = nil}
local function fresh() fine() values.x = {} end
local function hours(h, at, o) local f, d, r = 1, 1, 1 for _ = 1, h * 6 do f, d, r = X.tick(10, at or 20, o or OUT) end return f, d, r end
local function calmStreets()                                 -- nobody after you, on foot, no mission
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fakeVh("mission", function() return false end) T.fakeVh("paused", function() return false end)
  T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", nil) T.fake("TASK::CLEAR_PED_TASKS", nil)
end

T.case("four kinds of food, hour by hour", function()
  fresh()
  for _, k in ipairs({{"snack", 3, .35}, {"fast", 5, .6}, {"meal", 8, .5}, {"cooked", 10, .5}}) do
    values.x = {} values.stress = .5
    X.ate(k[1], k[1])
    local at = {}
    for h = 1, 12 do at[h] = hours(1) end
    local held = 0 for h = 1, 12 do if at[h] < 1 then held = held + 1 end end
    T.value(k[1] .. ": hours it holds", held)
    T.ok(k[1] .. " holds " .. k[2] .. " hours", held == k[2] and math.abs(at[1] - k[3]) < .001, held .. " hours, hunger x" .. at[1])
    if k[1] == "cooked" then T.near("cooked: good for the nerves", values.stress, .3, .001) end
  end
  values.x = {} X.ate("fast") T.ok("fast food makes you sluggish for three hours", X.recover() == .85 and hours(3) and X.recover() == 1, "recovery x" .. X.recover())
  values.x = {} X.ate("meal", "a") X.ate("meal", "b") X.ate("meal", "c") T.near("three different ones hold a quarter longer", values.x.hold, 600, 1)
  values.x = {} X.ate("meal", "a") X.ate("meal", "a") values.x.hold = nil X.ate("meal", "a") T.near("the third time the same: half", values.x.hold, 240, 1)
end)

T.case("coffee: up for four hours, then down", function()
  fresh() values.rest = .5
  X.coffee()
  local _, _, r = hours(3) T.ok("three hours: you do not tire", r == 0 and values.rest == .5, "rest " .. values.rest)
  T.mark() hours(1) T.ok("it says when it ends", T.told("wears off"), T.notices())
  hours(2.5) T.near("then a quarter of the bar goes within two hours", values.rest, .25, .01)
  local before = values.rest hours(2) T.ok("and that is all", values.rest == before)
  X.coffee() local s = values.stress X.coffee() T.ok("one on top of the other: nerves", values.stress > s, tostring(values.stress))
end)

T.case("three nights at the same time", function()
  fresh()
  local day, hour = 100, 7
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 5) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day - 99 end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.mark() X.slept(8) day, hour = 101, 8 X.slept(8) T.ok("two nights: not yet", not X.rhythm())
  day, hour = 102, 7 X.slept(7)
  T.ok("the third within an hour and a half: a rhythm", X.rhythm() and T.told("three nights") and X.breath() == .95, "breath x" .. X.breath())
  local _, _, r = X.tick(10, 20, OUT) T.near("you tire more slowly", r, .85, .001)
  day, hour = 103, 13 X.slept(8) T.ok("one late morning ends it", not X.rhythm())
end)

T.case("the midday heat", function()
  fresh() T.choose("Strictness", REALISTIC)
  local run = {sprint = true, swim = false, riding = false, roof = false, rain = 0, wet = 0}
  local function minutes(warmth, hour, more) values.x = {} local o = {} for k, v in pairs(run) do o[k] = v end for k, v in pairs(more or {}) do o[k] = v end o.warmth = warmth
    for i = 1, 40 do X.tick(2, hour, o) if values.x.dizzy then return i * 2 end end return 99 end
  local light, usual, warm = minutes(.05, 13), minutes(nil, 13), minutes(.9, 13)
  T.ok("dizzy after a long run in the sun, light clothes help, warm ones do not", warm < usual and usual < light and usual >= 24 and usual <= 27, "warm " .. warm .. ", as usual " .. usual .. ", light " .. light .. " minutes")
  T.ok("not in the evening, in the rain or under a roof", minutes(nil, 19) == 99 and minutes(nil, 13, {rain = .5}) == 99 and minutes(nil, 13, {roof = true}) == 99)
  T.mark() minutes(nil, 13) T.wait(600)
  T.switch("you sway", DRUNK, .25, 0) T.ok("it warns first", T.told("too hot") and T.told("dizzy"), T.notices()) T.shot("heat")
  local hot = values.x.heat X.drank(.5) T.near("water helps at once", hot - values.x.heat, .5, .001)      -- it cools down by itself with every minute
  for _ = 1, 4 do X.tick(5, 13, {sprint = false, swim = false, riding = false, roof = true, rain = 0, wet = 0}) end T.wait(600)
  T.switch("shade: steady again", DRUNK, 0, 0)
end)

T.case("cooking", function()
  fresh() calmStreets()
  local day = 10
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 5) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day end)
  T.set("home", nil, "=more") T.later(function() T.set("home", nil, "=more") T.set("busy", nil, "=more") end)
  local good = 0
  for i, r in ipairs(X.RECIPES) do if #r == 5 and r[3] ~= r[4] and r[4] ~= r[5] and r[3] ~= r[5] then good = good + 1 end end
  T.ok("seven recipes of three things", #X.RECIPES == 7 and good == 7, #X.RECIPES .. " recipes")
  T.choose("Recipe", 1) T.purse(100) T.mark()
  T.press("Cook it") T.ok("not without a kitchen", T.told("home with a kitchen"), T.notices())
  T.emit("at_home", {from = "home", id = "starlet", kitchen = true}) T.wait(150) T.mark()
  T.press("Cook it") T.ok("it names what is missing", T.told("missing: eggs, cheese, tomatoes"), T.notices())
  T.emit("groceries", {where = "home", list = {{id = "a1", name = "Farm eggs", n = 6}, {id = "cheese", name = "Cheese", n = 1}, {id = "x", name = "Tomato, red", n = 2}, {id = "y", name = "Chocolate bar", n = 3}}}) T.wait(150)
  T.ok("the market fills the kitchen, what is unknown is a snack", T.says("In the kitchen") == "6 eggs, 1 cheese, 2 tomatoes, 3 snacks", T.says("In the kitchen"))
  values.food = .1 values.stress = .5
  T.press("Cook it") T.wait(1500)
  T.ok("ten seconds, with a way out", T.task("cook") and T.task("cook"):find("Omelette", 1, true) ~= nil, T.task("cook"))
  T.wait(9200)
  T.ok("eaten: 75 %, calmer, and it holds ten hours", values.food > .84 and values.stress < .35 and values.x.hold > 590 and T.says("In the kitchen") == "5 eggs, 1 tomatoes, 3 snacks", T.says("In the kitchen") .. ", food " .. values.food)
  T.mark() T.press("Buy what it needs") T.ok("without the market this page sells them", T.purse() == 91 and T.says("It needs") == "eggs, cheese, tomatoes", "$" .. T.purse() .. "; " .. T.says("It needs"))
  day = 17 T.ok("a week later they are off", T.says("It needs"):find("eggs (off)", 1, true) ~= nil, T.says("It needs"))
  local real = T.need("takes", "=more")
  T.later(function() T.set("takes", real, "=more") end) T.set("takes", function(_, _, _, _, done) done() end, "=more")
  T.set("homeAt", vh.ticks(), "=more") T.press("Cook it") T.wait(200)
  T.emit("groceries", {where = "home", list = {{id = "meat", name = "Boar", n = 2}}}) T.wait(150)
  T.ok("what you hunted is meat, no snack", T.says("In the kitchen"):find("2 meat", 1, true) ~= nil, T.says("In the kitchen"))
  T.ok("cooked all the same: trouble in an hour", (values.x.illIn or 0) > 50, tostring(values.x.illIn))
  T.set("homeAt", vh.ticks(), "=more") T.press("Have a snack from the kitchen") T.ok("a snack", T.says("In the kitchen"):find("2 snacks", 1, true) ~= nil, T.says("In the kitchen"))
end)

T.case("Home and sleep cooks from the same kitchen", function()
  fresh() calmStreets() values.x.pantry = nil T.choose("Recipe", 1)
  local function ask(id) T.mark() T.emit("larder_ask", {from = "home", id = id}) T.wait(60) local k, v = T.sent("larder") return k, v end
  local k, v = ask("a") T.ok("an empty fridge", k == 1 and v.id == "a" and v.ok == false)
  for _, g in ipairs({"rice", "beans", "onions"}) do X.put(g, 1) end X.put("eggs", 2) X.put("cheese", 1) X.put("tomatoes", 1)
  k, v = ask("b") T.ok("the recipe you chose, and the things are gone", v.ok == true and v.what == "Omelette" and T.says("In the kitchen"):find("cheese", 1, true) == nil, T.says("In the kitchen"))
  k, v = ask("c") T.ok("else whatever is there", v.ok == true and v.what == "Rice and beans", v.what) k, v = ask("d") T.ok("one egg is no dinner", v.ok == false)
  T.emit("larder_ask", 5) T.emit("larder_ask", {}) T.wait(60)
end)

T.case("a bad stomach", function()
  fresh() T.purse(100)
  T.need("atItem")("raw", 1) T.mark() hours(1)
  T.ok("raw meat: an hour later it says so", T.told("ate was off") and values.x.ill ~= nil, T.notices())
  local f, d = X.tick(10, 20, OUT) T.ok("hungrier and thirstier, slow to recover", f == 1.3 and d == 1.8 and X.recover() == .7, "food x" .. f .. ", water x" .. d)
  T.press("Buy stomach medicine ($18)") T.ok("medicine ends it", T.purse() == 82 and not values.x.ill, "$" .. T.purse())
  values.x.ill = 900 T.emit("medicine", {cold = 999}) T.wait(150) T.ok("so does a clinic", not values.x.ill)
  values.x.ill = 1440 hours(24) T.ok("or a day", not values.x.ill)
  T.toggle("Food can be off", false) X.bad("test") T.ok("switched off: nothing", not values.x.illIn)
end)

T.case("a delivery, with and without City services", function()
  fresh() calmStreets() T.purse(100) T.later(function() T.set("order", nil, "=more") end)
  T.choose("What to order", 2) values.food = .1 T.mark()
  T.press("Order it to where I am") T.wait(200)
  local _
  local k, a = T.sent("service_ask")
  T.ok("City services is asked", k == 1 and a.kind == "delivery" and a.from == "needs" and a.at.x ~= nil and a.text == "Rice, beans and chicken", tostring(k))
  T.wait(1500) T.ok("nobody answers yet: not paid", T.purse() == 100)
  T.wait(3300) T.ok("then it is there as it always was", T.purse() == 78 and values.food > .7, "$" .. T.purse() .. ", food " .. values.food)
  T.purse(100) values.food = .1 T.mark() T.press("Order it to where I am") T.wait(200)
  _, a = T.sent("service_ask")
  T.emit("service_state", {id = a.id, state = "coming"}) T.wait(1800)
  T.ok("a car is on its way", T.told("on its way") and T.purse() == 100 and T.panel() == nil, T.notices())
  T.emit("service_state", {id = a.id, state = "here", ped = "somebody"}) T.wait(300)
  T.ok("it is here: take it", T.panel() and T.panel().kind == "prompt" and T.panel().text == "Take your food", T.panel() and T.panel().text) T.shot("delivery")
  T.answer("use") T.wait(200)
  T.ok("paid, eaten, and the driver may go", T.purse() == 78 and values.food > .7 and T.sent("service_done") == 1 and T.panel() == nil, "$" .. T.purse())
  T.mark() T.press("Order it to where I am") T.wait(200) _, a = T.sent("service_ask")
  T.emit("service_state", {id = a.id, state = "coming"}) T.wait(150) T.need("order", "=more").since = vh.ticks() - 500000 T.wait(2200)
  T.ok("too long: called off, nothing to pay", T.told("called off") and T.purse() == 78, T.notices())  local function waits() T.mark() T.press("Order it to where I am") T.wait(200) local _, v = T.sent("service_ask") T.emit("service_state", {id = v.id, state = "coming"}) T.wait(150) T.mark() return v.id end
  local id = waits() T.emit("player_spawned", {}) T.wait(300)
  local n, d = T.sent("service_done")
  T.ok("a save is loaded while it is on its way: the driver is sent home, and no order is left", n == 1 and d.id == id and T.get("order", "=more") == nil, n .. " times")
  id = waits() X.stop() T.wait(100) n, d = T.sent("service_done")
  T.ok("the part is switched off: the same", n == 1 and d.id == id and T.get("order", "=more") == nil and T.purse() == 78, n .. " times")
end)

T.case("training", function()
  fresh() calmStreets() T.later(function() T.set("busy", nil, "=more") end)
  local real = T.need("takes", "=more")                      -- the twenty seconds are left out
  T.later(function() T.set("takes", real, "=more") end) T.set("takes", function(_, _, _, _, done) done() end, "=more")
  for _, k in ipairs({"power", "stamina", "lungs"}) do
    T.press("Train " .. (k == "power" and "strength" or k)) T.wait(600)
    T.near(k .. ": a day on the street", values.x[k], 7.2, .8)
  end
  T.mark() T.press("Train strength") T.wait(600) T.ok("once a day", T.told("enough of that for today") and values.x.power < 8, T.notices())
  T.ok("sore until tomorrow", values.x.sore > 700 and X.recover() == .85, "recovery x" .. X.recover())
  values.x = {} T.fakeVh("emit", function(e, v) if e == "place_find" then T.set("gyms", {{name = "Ajax Gym", kind = "gym", x = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true).x, y = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true).y}}, "=more") else vh.emit(e, v) end end)
  T.press("Train strength") T.wait(600) T.near("a gym brings more", values.x.power, 12, .1)
  values.x = {} T.emit("at_home", {from = "home", name = "Home", gym = true}) T.set("gyms", {}, "=more") T.later(function() T.set("home", nil, "=more") end)
  T.press("Train lungs") T.wait(600) T.near("so does the corner at home", values.x.lungs, 12, .1)
  values.x = {stamina = 100.5, lungs = 100.5, power = 100.5} T.choose("Strictness", REALISTIC) T.wait(600)      -- a little over 100: a minute may pass meanwhile, and takes some of it
  T.ok("stamina and lungs", X.breath() == .85 and X.recover() == 1.15, "breath x" .. X.breath() .. ", back x" .. X.recover())
  T.switch("your breath lasts longer", USE, .85, 1)
  T.switch("under water, too", "PED::SET_PED_MAX_TIME_UNDERWATER", 45, 30)
  T.near("and your fists hit harder", T.need("fists", "=more"), 1.3, .001)
  local held = vh.native("_UNNAMED::_0xF5F81D30CBD8EC18", vh.native("PLAYER::PLAYER_PED_ID"), 2)
  T.game("the game's table holds it", type(held) == "number" and math.abs(held - 1.3) < .01, "x" .. tostring(held))
  T.toggle("Training counts", false) T.wait(600)
  T.switch("switched off: the breath under water", "PED::SET_PED_MAX_TIME_UNDERWATER", 30, 30) T.near("and the fists", T.need("fists", "=more"), 1, .001)
  local had = values.x.stamina hours(48) T.near("two days without cost two points", had - values.x.stamina, 2, .1)
end)

T.case("habits: off, and what they do when you want them", function()
  fresh() calmStreets() T.purse(100)
  T.ok("both are off from the start", T.get("cfg").smoke == false and T.get("cfg").wine == false)
  T.mark() T.press("Smoke a cigarette") T.ok("off: nothing", T.told("smoking is switched off") and T.purse() == 100, T.notices())
  X.took("wine", .5) T.ok("nor a glass", values.x.wine == nil)
  T.toggle("Smoking", true) values.stress = .5 T.mark()
  T.press("Smoke a cigarette") T.wait(12600)
  T.ok("one: calmer, a pack for $9", T.purse() == 91 and values.stress < .39 and values.x.pack == 19 and values.x.smoke.deep > .09, "$" .. T.purse() .. ", nerves " .. values.stress)
  T.ok("the game was asked for the posture", T.called("TASK::TASK_START_SCENARIO_IN_PLACE_HASH") >= 1, T.called("TASK::TASK_START_SCENARIO_IN_PLACE_HASH") .. " times")
  values.x.smoke.deep = .8 T.mark() values.stress = .2 hours(6)
  T.ok("a habit: six hours later you want one, and the nerves go", T.told("you want a cigarette") and values.stress > .2 and X.breath() > 1.1, "nerves " .. values.stress .. ", breath x" .. X.breath())
  X.took("smoke", .1) T.ok("one more ends the wish", X.craving("smoke") == 0)
  T.mark() hours(73) T.ok("three days without: free of it", not (values.x.smoke or {}).deep and T.told("free of it"), T.notices())
  T.toggle("Drinking can become a habit", true) T.need("drink")(.5) T.ok("alcohol counts when you want it to", (values.x.wine or {}).deep == .3, tostring((values.x.wine or {}).deep))
end)

T.case("straight from the hand", function()
  fine() put("food", .3) put("drink", .3)
  T.emit("hand_meal", {kind = "food", what = "Beef Burger"}) T.wait(300)
  T.ok("a burger fills", values.food > .6, values.food)
  put("food", .3) put("drink", .3)
  T.emit("hand_meal", {kind = "drink", what = "Sparkling Water"}) T.wait(300)
  T.ok("water is for the thirst", values.drink > .6 and values.food < .4, values.drink .. " / " .. values.food)
  put("food", .3)
  T.emit("hand_meal", {kind = "food", what = ""}) T.wait(300)
  T.ok("something without a name is a snack", values.food > .45 and values.food < .6, values.food)
end)
T.case("another save is loaded", function()
  local was = {values.food, values.drink, values.rest}
  T.later(function() values.food, values.drink, values.rest = was[1], was[2], was[3] end)
  local function empty() values.food, values.drink, values.rest = 0, 0.1, 0.9 end
  local function loaded(matched, older) empty() T.emit("save_loaded", {matched = matched, older = older}) T.wait(50) end
  loaded(true, true) T.ok("a known save: its own values", values.food < 0.05 and values.drink < 0.15, values.food .. " " .. values.drink)
  loaded(false, false) T.ok("unknown, but not older: as it is", values.food < 0.05 and values.drink < 0.15, values.food .. " " .. values.drink)
  loaded(false, true) T.ok("an older one without values: half at least, what is more stays", values.food > 0.45 and values.drink > 0.45 and values.rest > 0.85, values.food .. " " .. values.drink .. " " .. values.rest)
end)

T.case("the rule book sets needs", function()
  T.keep(cfg) T.later(function() T.need("relax")() end)
  for step, want in ipairs({{2, 75}, {3, 100}, {3, 150}, {4, 150}}) do
    T.emit("rules", {step = step}) T.wait(150)
    T.ok("step " .. step, cfg.mode == want[1] and T.row("Strictness").value == want[1] and cfg.speed == want[2], cfg.mode .. ", " .. cfg.speed .. " %")
  end
  T.emit("rules", {step = 1, parts = {needs = false}}) T.wait(150) T.ok("left out in the book", cfg.mode == 4)
end)

T.case("a mode of its own takes nothing", function()
  fine() T.choose("Strictness", REALISTIC) T.fakeVh("mission", function() return false end) T.later(function() T.emit("mode_on", {from = "test", on = false}) end)
  put("food", 0) T.wait(700) T.switch("starving before it", HEAL, 0, 1)
  T.emit("mode_on", {from = "test", on = true}) T.wait(700) T.switch("while it runs you heal as ever", HEAL, 1, 1)
  T.emit("mode_on", {from = "test", on = false}) T.wait(700) T.switch("after it hunger counts again", HEAL, 0, 1)
end)

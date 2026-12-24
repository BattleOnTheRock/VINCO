-- Test of Body feedback (docs/mod-tests.md): what your state does to your character and to the picture, step by step, and that it goes.
local ID, BUNDLE = "body-feel", "@better-life/main.lua"
local SWEAT, SWEAT_NOW, WET, WET_NOW, HIGH, DRY = "PED::SET_PED_SWEAT", "PED::_0x3EBFABE9D5A7677E", "PED::_SET_PED_WETNESS_AMOUNT", "PED::_0x4C68AA237855126A", "PED::SET_PED_WETNESS_HEIGHT", "PED::CLEAR_PED_WETNESS"
local SHAKE, CALM = "CAM::SHAKE_GAMEPLAY_CAM", "CAM::STOP_GAMEPLAY_CAM_SHAKING"
local BLOOD, WASH, FLAG, LOCO = "PED::APPLY_PED_DAMAGE_PACK", "PED::CLEAR_PED_BLOOD_DAMAGE", "PED::SET_PED_CONFIG_FLAG", "PED::_FAKE_SET_PED_LOCO_INJURED"
local FXPLAY, FXSTOP, FXON, FXAMP = "GRAPHICS::_ANIMPOSTFX_PLAY_TAG", "GRAPHICS::_ANIMPOSTFX_STOP_STACKHASH_POSTFX", "GRAPHICS::_ANIMPOSTFX_IS_STACKHASH_PLAYING", "GRAPHICS::_ANIMPOSTFX_SET_STRENGTH"
local USUAL = {["Sweat"] = true, ["Wet clothes"] = true, ["Heavy breath"] = true, ["Shivering, heat, alcohol"] = true, ["Unsteady aim"] = true, ["Heartbeat at the edges"] = true, ["Tint"] = true,
               ["The game's own low-health look"] = false, ["Blood on the body"] = false, ["Bleeding flag"] = false, ["Limp"] = false}
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function flag(id) return vh.native("PED::GET_PED_CONFIG_FLAG", me(), id) end

local w                                                      -- the situation: what the mod is told about you and the world
local function world()
  w = {hp = 200, hour = 9, rain = 0.0, sweat = 0.0, wet = 0.0}
  local function say(native, field) T.fake(native, function() return w[field] end) end
  T.fake("TASK::IS_PED_SPRINTING", function() return w.sprint == true end) T.fake("PED::IS_PED_SWIMMING", function() return w.swim == true end)
  T.fake("ENTITY::IS_ENTITY_IN_WATER", function() return w.water == true end) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return w.roof and 7 or 0 end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car and me() or nil end) T.fake("PLAYER::IS_PLAYER_FREE_AIMING", function() return w.aim == true end)
  say("ENTITY::GET_ENTITY_HEALTH", "hp") T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) say("CLOCK::GET_CLOCK_HOURS", "hour") say("MISC::GET_RAIN_LEVEL", "rain")
  say(SWEAT_NOW, "sweat") say(WET_NOW, "wet")
  T.fake(SWEAT, function(_, v) w.sweat = v end) T.fake(WET, function(_, v) w.wet = v end) T.fake(DRY, function() w.wet = 0.0 end)
end
local function rest()                                        -- a calm, dry, healthy person without a wound
  for k, v in pairs({exertion = 0, wet = 0}) do T.set(k, v) end
  T.set("body", {wet = nil, cold = 0, stress = 0, at = -99999})
  T.set("wounds", {count = 0, open = 0, bleed = 0, leg = false, arm = 0, at = 0, seen = -99999})
end
local function look(ex, wet)                                 -- its look four times a second, now
  if ex then T.set("exertion", ex) end
  if wet then T.set("wet", wet) end
  for _, k in ipairs({"nextSweat", "nextWet", "nextHour"}) do T.set(k, 0) end
  T.need("tick")(vh.ticks())
end
local function begin()
  T.later(function() rest() T.wait(600) end)                 -- with the game's own answers again: everything goes back
  world() rest()
  T.set("shakeOn", false)
  for label, on in pairs(USUAL) do T.toggle(label, on) end
  T.slide("Strength", 100)
  T.fakeVh("better", {level = function(id) return w[id] end, running = function() return true end})
  look()
  T.mark()
end
local function emit(event, v) T.emit(event, v) T.wait(150) end
local function hurt(v) v.count, v.open, v.at = v.count or 1, v.open or 1, v.at or vh.ticks() emit("wounds", v) end

T.case("sweat follows your exertion", function()
  begin()
  for _, s in ipairs({{.02, 0}, {.25, .25}, {.5, .5}, {1, 1}, {.5, .5}, {0, 0}}) do
    look(s[1])
    T.switch(string.format("exertion %d %%", s[1] * 100), SWEAT, s[2], 0, .051)
  end
  w.sweat = .6                                               -- the game's own
  T.mark() look(.3)
  T.ok("the game has more: left alone", T.called(SWEAT) == 0, T.called(SWEAT) .. " times")
  look(.9)
  T.switch("only what is missing is added", SWEAT, .9, 0, .051)
  w.water = true look(.9)
  T.switch("in the water: none", SWEAT, 0, 0)
  w.water, w.sweat = nil, 0.0
  look(.7)
  T.toggle("Sweat", false)
  T.switch("switched off: gone", SWEAT, 0, 0)
  T.mark() look(.7)
  T.ok("and it stays off", T.called(SWEAT) == 0)
end)

T.case("what makes you breathless", function()
  begin()
  local function after(what, from, up)
    T.set("exertion", from)
    T.wait(2000)
    local now = T.need("exertion")
    T.ok(what, up == "same" and math.abs(now - from) < .001 or up == true and now > from + .02 or up == false and now < from - .02, string.format("%.3f -> %.3f in 2 s", from, now))
  end
  w.sprint = true after("sprinting", .3, true)
  w.car = true after("not in a car", .3, false)
  w.sprint, w.car = nil, nil
  w.swim = true after("swimming", .3, true)
  w.swim = nil after("standing", .3, false)
  w.hour = 13 look(0)
  T.near("the midday heat alone", T.need("exertion"), .15, .001)
  w.roof = true look(0)
  T.near("not under a roof", T.need("exertion"), 0, .001)
  T.ok("the page", T.says("Exertion") == "0 %", T.says("Exertion"))
end)

T.case("wet clothes, counted here", function()
  begin()
  w.rain = 1.0
  look(0, .1) T.wait(3000)
  T.ok("rain makes you wet", T.need("wet") > .14, T.says("Wet"))
  w.roof = true
  local was = T.need("wet") T.wait(3000)
  T.ok("under a roof you dry", T.need("wet") < was - .02, T.says("Wet"))
  w.roof, w.car = nil, true
  was = T.need("wet") T.wait(1500)
  T.ok("in a car as well", T.need("wet") < was - .01, T.says("Wet"))
  w.car = nil
  w.roof, w.rain = nil, 0.0
  T.mark()
  for _, s in ipairs({{.19, nil}, {.5, .5}, {1, 1}}) do
    look(0, s[1])
    if s[2] then T.switch("wet " .. s[1], WET, s[2], 0, .03) else T.ok("a few drops: nothing", T.called(WET) == 0) end
  end
  T.switch("over the whole body", HIGH, 1, 0)
  T.mark() look(0, .05)
  T.ok("dry again", T.called(DRY) == 1 and w.wet == 0, T.called(DRY) .. " times")
  w.wet = .45 look(0, 0)
  T.ok("the game says you are wet: it knows better", math.abs(T.need("wet") - .45) < .01 and T.says("Wet"):find("counted here), the game says 45 %", 1, true) ~= nil, T.says("Wet"))
  w.wet = 0.0
  w.water = true T.mark() look(0, 0)
  T.ok("a swim: soaked, the water does the rest", T.need("wet") == 1 and T.called(WET) == 0, T.says("Wet"))
  w.water = nil look()
  T.switch("out of the water: soaked clothes", WET, 1, 0, .03)
  T.mark() T.toggle("Wet clothes", false)
  T.ok("switched off: dry", T.called(DRY) == 1, T.called(DRY) .. " times")
end)

T.case("wet clothes as Needs says", function()
  begin()
  for _, v in ipairs({80, 30}) do
    emit("body", {wet = v}) look()
    T.switch("Needs: " .. v .. " %", WET, v / 100, 0, .03)
    T.ok("Needs: " .. v .. " %: the page", T.says("Wet"):find(v .. " % (from Needs)", 1, true) ~= nil, T.says("Wet"))
  end
  T.mark() emit("body", {wet = 0}) look()
  T.ok("Needs: dry", T.called(DRY) == 1, T.called(DRY) .. " times")
  T.set("body", {wet = 80, cold = 0, stress = 0, at = vh.ticks() - 5001}) look()
  T.ok("Needs is silent for 5 s: counted here again", T.says("Wet"):find("counted here", 1, true) ~= nil, T.says("Wet"))
end)

local function sway() return T.need("shakeOn") and T.need("shakeAmp") or 0 end
T.case("heavy breath sways the view", function()
  begin()
  for _, s in ipairs({{.5, 0}, {.6, 0}, {.8, .2}, {1, .4}, {.8, .2}}) do
    look(s[1])
    T.near(string.format("exertion %d %%", s[1] * 100), sway(), s[2], .02)
  end
  local jolt = vh.joaat("JOLT_SHAKE")
  T.ok("one jolt to begin with, by the one name that works", T.called(SHAKE) == 1 and (T.last(SHAKE, 1) == jolt or T.last(SHAKE, 1) == jolt - 2 ^ 32), T.called(SHAKE) .. " times, last by " .. tostring(T.last(SHAKE, 1)))
  T.ok("the page says so", T.says("Swaying view") == "sways now", T.says("Swaying view"))
  w.hp = 20 T.mark() T.wait(3600)
  T.ok("again every 0.9 s", T.called(SHAKE) >= 3 and T.called(SHAKE) <= 5, T.called(SHAKE) .. " in 3.6 s")
  w.hp = 200
  for _, s in ipairs({{150, .6}, {25, .1}, {100, .4}}) do T.slide("Strength", s[1]) look(1) T.near("strength " .. s[1] .. " %", sway(), s[2], .02) end
  T.mark() look(0)
  T.ok("rested: still again", T.called(CALM) == 1 and sway() == 0, T.called(CALM) .. " times")
  for _, s in ipairs({{60, 0}, {30, .3}, {2, .58}}) do w.hp = s[1] look(0) T.near("health " .. s[1] .. " of 200", sway(), s[2], .02) end
  w.hp = 200
  for _, k in ipairs({"food", "drink", "rest"}) do
    w[k] = .16 look(0) local before = sway()
    w[k] = .14 look(0)
    T.ok(k .. " nearly empty", before == 0 and math.abs(sway() - .25) < .01, string.format("%.2f, then %.2f", before, sway()))
    w[k] = nil look(0)
  end
  look(1) T.mark()
  T.toggle("Heavy breath", false) look(1)
  T.ok("switched off: still", T.called(CALM) >= 1 and sway() == 0, T.called(CALM) .. " times")
end)

T.case("unsteady aim", function()
  begin()
  for _, s in ipairs({{"a hurt arm", 1, 0, .6}, {"a broken arm", 2, 0, 1.2}, {"a little nervous", 0, 54, 0}, {"nervous", 0, 55, .4}, {"nerves gone", 0, 80, .8}, {"a hurt arm and nerves gone", 1, 80, .8}, {"nothing", 0, 0, 0}}) do
    w.aim = nil
    hurt({arm = s[2]}) emit("body", {stress = s[3]}) look(0)
    local calm = sway()
    w.aim = true look(0)
    T.ok(s[1], calm == 0 and math.abs(sway() - s[4]) < .02, string.format("%.2f without aiming, %.2f while aiming, wanted %.2f", calm, sway(), s[4]))
  end
  hurt({arm = 1}) look(0)
  T.slide("Strength", 50) look(0)
  T.near("half the strength", sway(), .3, .02)
  T.toggle("Unsteady aim", false) look(0)
  T.ok("switched off: steady", sway() == 0, sway())
end)

T.case("cold, heat and alcohol: one sign, the strongest", function()
  begin()
  for _, s in ipairs({{"a little chilled", {chill = 50}, 0, "none"}, {"chilled", {chill = 60}, .15, "shivering"}, {"frozen", {chill = 100}, .4, "shivering"}, {"too hot", {heat = 60}, .2, "too hot"}, {"dizzy from the heat", {heat = 100}, .5, "too hot"},
      {"one glass", {drunk = 30}, 0, "none"}, {"drunk", {drunk = 100}, .6, "drunk"}, {"all at once", {chill = 60, heat = 80, drunk = 100}, .6, "drunk"}, {"none of it", {}, 0, "none"}}) do
    emit("body", s[2]) look(0)
    T.ok(s[1], math.abs(sway() - s[3]) < .02 and T.says("The strongest sign") == s[4], string.format("%.2f, %s", sway(), T.says("The strongest sign")))
  end
  emit("body", {chill = 60}) look(1) T.ok("out of breath beats a light shiver", math.abs(sway() - .4) < .02 and T.says("The strongest sign") == "out of breath", T.says("The strongest sign"))
  local function jolts(v) emit("body", v) look(0) T.mark() for _ = 1, 3 do T.wait(1000) T.emit("body", v) end return T.called(SHAKE) end
  local cold, drunk = jolts({chill = 100}), jolts({drunk = 100})
  T.ok("shivering is quick, alcohol slow", cold >= 5 and cold <= 7 and drunk >= 1 and drunk <= 3, cold .. " and " .. drunk .. " in three seconds")
  emit("body", {chill = 100}) T.toggle("Shivering, heat, alcohol", false) look(0) T.ok("switched off: still", sway() == 0)
end)

-- the picture: a full rectangle is the tint, red ones at the edges the heartbeat
local function picture()
  local p, real = {}, vh.draw_rect
  T.fakeVh("draw_rect", function(x, y, wide, high, c)
    if wide == 1 then p.tint = c elseif x == 0 then p.edge, p.beats = math.max(p.edge or 0, c & 0xFF), (p.beats or 0) + (vh.ticks() - (p.at or 0) > 90 and 1 or 0) p.at, p.red = vh.ticks(), c >> 24 end
    return real(x, y, wide, high, c)
  end)
  return p
end
local function watch(p, ms) for k in pairs(p) do p[k] = nil end T.wait(ms) return p end
T.case("heartbeat at the edges", function()
  begin()
  local p, slow = picture(), nil
  w.hp = 60
  T.ok("30 % health: none", not watch(p, 1500).edge)
  w.hp = 58 watch(p, 300)
  slow = watch(p, 3400).beats
  T.ok("29 %: red at the edges", p.edge and p.red == 0xA0, p.edge and string.format("red 0x%X, strength 0x%X, %d beats in 3.4 s", p.red, p.edge, slow) or "nothing drawn")
  local weak = p.edge or 0
  w.hp = 6 watch(p, 300) watch(p, 3400)
  T.ok("3 %: faster and stronger", (p.beats or 0) > (slow or 99) * 1.15 and p.edge > weak, string.format("%d beats, strength 0x%X", p.beats or 0, p.edge or 0))
  T.shot("heartbeat")
  w.hp = 200 hurt({bleed = 1}) watch(p, 300) watch(p, 1500)
  T.ok("a bleeding wound", p.edge ~= nil)
  hurt({bleed = 0, open = 0}) watch(p, 300) watch(p, 1500)
  T.ok("bandaged: none", p.edge == nil)
  w.hp = 20
  T.toggle("Heartbeat at the edges", false) watch(p, 300)
  T.ok("switched off: none", watch(p, 1500).edge == nil)
end)

T.case("the tint", function()
  begin()
  T.toggle("Heartbeat at the edges", false)
  local p = picture()
  local function tint(what, rgb, ex, wet)
    look(ex or 0, wet or 0) watch(p, 100)
    local c = p.tint
    T.ok(what, (c and c >> 8) == rgb and (not c or (c & 0xFF) <= 0x40), c and string.format("0x%08X", c) or "none")
    return c and c & 0xFF or 0
  end
  tint("nothing wrong: none", nil)
  tint("half wet: none", nil, 0, .55)
  tint("soaked: blue", 0x3A6EA5, 0, .95)
  emit("body", {cold = 10}) tint("a cold: blue", 0x3A6EA5) emit("body", {cold = 0})
  tint("overheated: warm", 0xC8782A, .95)
  tint("out of breath in the morning: none", nil, .6)
  w.hour = 13 tint("the same in the midday heat: warm", 0xC8782A, .6) w.hour = 9
  w.food = .1 local full = tint("weak: grey", 0x202020)
  T.slide("Strength", 25)
  T.ok("a quarter of the strength", tint("fainter", 0x202020) < full / 2)
  T.toggle("Tint", false)
  tint("switched off: none", nil)
end)

T.case("in testing: blood", function()
  begin()
  hurt({at = 1})
  T.ok("off: no blood", T.called(BLOOD) == 0)
  hurt({count = 0, open = 0})
  T.toggle("Blood on the body", true)
  for i, pack in ipairs({0xFA2CAD42, 0xD7D636E5, 0x44FEF28F}) do
    T.choose("Blood pack", i)
    T.mark() hurt({at = 100 + i})
    local n, args = T.called(BLOOD)
    T.ok("a new wound, pack " .. i, n == 1 and args[2] == pack and math.abs(args[3] - .55) < .01, n == 1 and string.format("0x%X with %.2f", args[2], args[3]) or n .. " times")
  end
  T.mark() hurt({at = 103})
  T.ok("the same wound again: not twice", T.called(BLOOD) == 0, T.called(BLOOD) .. " times")
  hurt({count = 4, at = 200})
  T.near("four wounds: as much as there is", T.last(BLOOD, 3), 1, .01)
  T.shot("blood")
  T.mark() T.toggle("Tint", false)
  T.ok("another switch goes off: the blood stays", T.called(WASH) == 0, T.called(WASH) .. " times washed")
  T.mark() hurt({count = 4, open = 0, at = 200})
  T.ok("every wound bandaged: gone", T.called(WASH) == 1, T.called(WASH) .. " times")
  T.mark() T.press("Try the blood pack now") T.press("Wash the blood off")
  T.ok("by hand", T.called(BLOOD) == 1 and T.called(WASH) == 1, T.called(BLOOD) .. " and " .. T.called(WASH) .. " times")
  hurt({at = 300}) T.mark()
  T.toggle("Blood on the body", false)
  T.ok("switched off: gone", T.called(WASH) == 1, T.called(WASH) .. " times")
end)

T.case("in testing: bleeding flag and limp", function()
  begin()
  hurt({bleed = 1, leg = true}) look()
  T.ok("off: no flag", T.called(FLAG) == 0, T.called(FLAG) .. " times")
  T.toggle("Bleeding flag", true) look()
  local n, args = T.called(FLAG)
  T.ok("a wound bleeds: flag 117", n == 1 and args[2] == 117 and args[3] == 1, n .. " times")
  T.game("the game has it", flag(117) == true, tostring(flag(117)))
  T.mark() hurt({bleed = 0, open = 0}) look()
  T.switch("bandaged: off", FLAG, 0, 0)
  T.ok("the game has it off", not flag(117))
  T.choose("Limp by", 1) T.toggle("Limp", true)
  hurt({leg = true}) look()
  T.ok("a hurt leg: flag 271", T.last(FLAG, 2) == 271 and T.last(FLAG) == 1, tostring(T.last(FLAG, 2)))
  T.game("the game has that one", flag(271) == true, tostring(flag(271)))
  hurt({count = 0, open = 0}) look()
  T.ok("healed: off", T.last(FLAG, 2) == 271 and T.last(FLAG) == 0 and not flag(271))
  w.hp = 49 look()
  T.ok("under 25 % health", T.last(FLAG) == 1)
  T.choose("Limp by", 2) look()
  T.ok("the other way: the injured walk instead", T.last(FLAG) == 0 and T.last(LOCO, 2) == 1 and T.last(LOCO, 3) == 1, tostring(T.last(LOCO, 2)))
  w.hp = 50 look()
  T.ok("25 %: walks as always", T.last(LOCO, 2) == 0 and T.last(LOCO, 3) == 0)
  T.set("wounds", {count = 1, open = 0, bleed = 0, leg = true, arm = 0, at = 1, seen = vh.ticks() - 15001}) look()
  T.ok("Injuries is silent for 15 s: no limp", T.last(LOCO, 2) == 0)
end)

T.case("in testing: the game's low-health look", function()
  begin()
  local plays = false
  T.fake(FXON, function() return plays end)
  T.fake(FXPLAY, function() plays = true end) T.fake(FXSTOP, function() plays = false end) T.fake(FXAMP, nil)
  T.toggle("The game's own low-health look", true)
  w.hp = 58 look()
  T.ok("under 30 %: it plays", plays and T.called(FXPLAY) == 1)
  local weak = T.last(FXAMP)
  w.hp = 6 look()
  T.ok("stronger with less health", T.last(FXAMP) > weak + .3, string.format("%.2f, then %.2f", weak, T.last(FXAMP)))
  w.hp = 200 look()
  T.ok("well again: it stops", not plays and T.called(FXSTOP) == 1)
  plays = true T.mark() w.hp = 20 look()
  T.ok("the game plays it by itself: left alone", T.called(FXPLAY) == 0)
  w.hp = 200 look()
  T.ok("and not stopped", plays and T.called(FXSTOP) == 0)
  plays = false w.hp = 20 look()
  T.toggle("The game's own low-health look", false)
  T.ok("switched off: it stops", not plays)
end)

local function all()                                         -- everything at once
  for label in pairs(USUAL) do T.toggle(label, true) end
  T.choose("Limp by", 1)
  w.hp = 20
  hurt({bleed = 1, leg = true, at = vh.ticks()})
  look(1, .8)
  return w.sweat > .9 and w.wet > .7 and sway() > .4 and T.need("bloodSet") and T.need("trailSet") and T.need("limpSet") and T.need("fxOn") and T.need("pulse") ~= nil and T.need("tintCol") ~= nil
end
T.case("you die and come back", function()
  begin()
  T.fake(FXON, false) T.fake(FXPLAY, nil) T.fake(FXSTOP, nil) T.fake(FXAMP, nil)
  T.ok("everything at once", all())
  T.fake("ENTITY::IS_ENTITY_DEAD", true) look()
  T.ok("dead: a clear picture", T.get("pulse") == nil and T.get("tintCol") == nil)
  local flags = {[117] = true, [271] = true}
  T.fake(FLAG, function(_, id, on) flags[id] = on end)
  T.mark()
  w.hp = 200 rest()
  emit("player_spawned", {})                                 -- the word of it comes before its next look at you
  T.real("ENTITY::IS_ENTITY_DEAD") T.wait(600)
  T.ok("a new body: the view stands still", T.called(CALM) >= 1 and sway() == 0, T.called(CALM) .. " times")
  T.ok("no flag is left on you", not flags[117] and not flags[271], tostring(flags[117]) .. ", " .. tostring(flags[271]))
  T.later(function() for id in pairs(flags) do vh.native(FLAG, me(), id, false) end end)
  T.ok("rested and dry", T.need("exertion") < .01 and T.need("wet") < .01, T.says("Exertion") .. ", " .. T.says("Wet"))
end)

T.case("the part goes off in the middle", function()
  T.later(function() if not runs() then turn(true) end end)
  begin()
  T.fake(FXON, false) T.fake(FXPLAY, nil) T.fake(FXSTOP, nil) T.fake(FXAMP, nil)
  T.ok("everything at once", all())
  T.mark() turn(false)
  T.ok("sweat and wet clothes gone", w.sweat == 0 and w.wet == 0, w.sweat .. ", " .. w.wet)
  T.ok("the view stands still", T.called(CALM) == 1)
  T.ok("blood and look gone", T.called(WASH) == 1 and T.called(FXSTOP) == 1)
  T.ok("both flags off", T.called(FLAG) == 2 and T.last(FLAG) == 0 and not flag(117) and not flag(271), T.called(FLAG) .. " times")
  turn(true)
  T.ok("the part is on again", runs())
end)

T.case("what the game makes of it", function()
  begin()
  for _, k in ipairs({SWEAT, SWEAT_NOW, WET, WET_NOW, DRY, SHAKE, CALM}) do T.real(k) end
  local ped = me()
  local before = vh.native(SWEAT_NOW, ped)
  look(1, .9) T.wait(700)
  T.set("wet", .9) T.set("exertion", 1)
  local sweat, wet = vh.native(SWEAT_NOW, ped), vh.native(WET_NOW, ped)
  T.game("you sweat", sweat > .8, string.format("%.2f, before %.2f", sweat, before))
  T.game("your clothes are wet", wet > .7, string.format("%.2f", wet))
  -- the game does not say whether the view shakes: the picture's own direction is measured, twenty pictures without and with it
  local function turns()
    local most, was = 0, nil
    for _ = 1, 20 do
      local r = vh.native("CAM::GET_FINAL_RENDERED_CAM_ROT", 2)
      if was and r then most = math.max(most, math.abs(r.x - was.x), math.abs(r.y - was.y)) end
      was = r
      T.wait(20)
    end
    return most
  end
  T.toggle("Heavy breath", false) T.set("exertion", 0) T.wait(1200)
  local still = turns()
  T.toggle("Heavy breath", true) T.set("exertion", 1) T.wait(300) T.set("nextJolt", 0)
  local moved = turns()
  T.game("the view sways", moved > still * 3 and moved > 0, string.format("%.5f from picture to picture, %.5f before", moved, still))
  T.shot("sweat-and-wet")
end)

T.case("how far the view moves, sign by sign", function()   -- for the values only the game has: at full strength, then calm again
  begin() T.real(SHAKE) T.real(CALM)
  local function most(ms)                                     -- the farthest the picture turned away from where it was
    local first, far = vh.native("CAM::GET_FINAL_RENDERED_CAM_ROT", 2), 0
    for _ = 1, ms // 20 do local r = vh.native("CAM::GET_FINAL_RENDERED_CAM_ROT", 2) if r and first then far = math.max(far, math.abs(r.x - first.x), math.abs(r.y - first.y)) end T.wait(20) end
    return far
  end
  T.slide("Strength", 150)
  local still = most(600)
  for _, s in ipairs({{"out of breath", {}, 1}, {"shivering", {chill = 100}, 0}, {"too hot", {heat = 100}, 0}, {"drunk", {drunk = 100}, 0}}) do
    T.set("exertion", s[3]) emit("body", s[2]) T.set("nextJolt", 0)
    local far = most(1000)
    T.value(s[1] .. ": the view moves, degrees", string.format("%.3f", far)) T.game(s[1] .. ": it can be seen", far > still + .1, string.format("%.3f degrees, %.3f when calm", far, still))
    if s[1] == "drunk" then T.shot("sway") end
  end
  T.set("exertion", 0) emit("body", {}) T.wait(1200) local after = most(600)
  T.game("calm afterwards", after <= still + .05, string.format("%.3f degrees", after))
end)

T.case("beside the real Injuries", function()
  T.toggle("Unsteady aim", true) T.slide("Strength", 100)
  T.part("injuries")
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING", true)
  T.set("shakeOn", false)
  T.need("wound", "=injuries")("shot", "arm", .12)
  T.later(function() T.need("healAll", "=injuries")("test") T.wait(300) end)
  T.till(4000, function() return sway() > 0 end)
  T.ok("a shot in the arm: the aim is unsteady", math.abs(sway() - .6) < .03, string.format("%.2f", sway()))
  T.ok("the page counts it", T.says("Wounds"):find("1, 1 without a bandage", 1, true) ~= nil, T.says("Wounds"))
end)

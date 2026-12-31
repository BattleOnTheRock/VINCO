-- Test of Body feedback (docs/mod-tests.md): what your state does to your character and to the picture, step by step, and that it goes.
local ID, BUNDLE = "body-feel", "@better-life/main.lua"
local SWEAT, SWEAT_NOW, WET, WET_NOW, HIGH, DRY = "PED::SET_PED_SWEAT", "PED::_0x3EBFABE9D5A7677E", "PED::_SET_PED_WETNESS_AMOUNT", "PED::_0x4C68AA237855126A", "PED::SET_PED_WETNESS_HEIGHT", "PED::CLEAR_PED_WETNESS"
local AROUND, UP, TURN, THERE = "CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING", "CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH", "CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", "CAM::IS_GAMEPLAY_CAM_RENDERING"
local BLOOD, WASH, FLAG = "PED::APPLY_PED_DAMAGE_PACK", "PED::CLEAR_PED_BLOOD_DAMAGE", "PED::SET_PED_CONFIG_FLAG"
local FXPLAY, FXSTOP, FXON, FXAMP = "GRAPHICS::_ANIMPOSTFX_PLAY_TAG", "GRAPHICS::_ANIMPOSTFX_STOP_STACKHASH_POSTFX", "GRAPHICS::_ANIMPOSTFX_IS_STACKHASH_PLAYING", "GRAPHICS::_ANIMPOSTFX_SET_STRENGTH"
local PUT, STRONG, CLEAR, WHICH = "GRAPHICS::_0xDF6B189FEBC2F881", "GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH", "GRAPHICS::CLEAR_TIMECYCLE_MODIFIER", "GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX"
local USUAL = {["Sweat"] = true, ["Wet clothes"] = true, ["Heavy breath"] = true, ["Shivering, heat, alcohol"] = true, ["Heartbeat at the edges"] = true, ["Tint"] = true,
               ["The game's own low-health look"] = false, ["Stand as you feel"] = false, ["The picture shows how you are"] = false, ["Pause in missions of the game"] = true, ["Blood on the body"] = false, ["Bleeding flag"] = false}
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
  w.view = {.3, -.1, turns = 0}                              -- where you look: around, up
  T.fake(AROUND, function() return w.view[1] end) T.fake(UP, function() return w.view[2] end) T.fake(THERE, function() return w.film ~= true end)
  T.fake(TURN, function(h, p) w.view[1], w.view[2], w.view.turns = h, p, w.view.turns + 1 end) T.fake("PED::IS_PED_ON_FOOT", function() return not w.car end)
  w.has, w.much, w.beats, w.most = -1, 0, 0, 0               -- the game's place for a picture look: which, how strong, how often it beat
  T.fake(PUT, function(h) w.has = h end) T.fake(CLEAR, function() w.has = -1 end) T.fake(WHICH, function() return w.has end)
  T.fake(STRONG, function(v) local rest = select(2, T.need("looks").now()) + .08 if v > rest and w.much <= rest then w.beats = w.beats + 1 end w.much, w.most = v, math.max(w.most, v) end)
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
  -- With the game's own answers again: everything goes back. The look first: it stood in the test's world only, and the part, finding the
  -- game's place empty, put it there for real. On 2026-12-27 "hurt" stayed on like that, and all five pictures waited for it in vain.
  T.later(function() T.need("looks").stop() rest() T.wait(600) end)
  world() rest()
  T.set("shakeOn", false) T.need("view").stop()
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

local function off() return math.max(math.abs(w.view[1] - .3), math.abs(w.view[2] + .1)) end      -- from where you look
local function widest(ms) local far, to = 0, vh.ticks() + ms repeat vh.wait(1) far = math.max(far, off()) until vh.ticks() >= to return far end
local function back() return T.till(3000, function() return T.need("view").size() == 0 and off() < 1e-6 end) end
local function sway() return T.need("shakeOn") and T.need("shakeAmp") or 0 end
T.case("heavy breath sways the view", function()
  begin()
  for _, s in ipairs({{.5, 0}, {.6, 0}, {.8, .2}, {1, .4}, {.8, .2}}) do
    look(s[1])
    T.near(string.format("exertion %d %%", s[1] * 100), sway(), s[2], .02)
  end
  T.ok("the page says so", T.says("Swaying view") == "sways now", T.says("Swaying view"))
  w.hp = 20 look(0) local far = widest(3600)
  T.ok("the view goes to and fro, about half a degree", far > .003 and far < .02, string.format("%.4f", far))
  w.hp = 200
  for _, s in ipairs({{150, .6}, {25, .1}, {100, .4}}) do T.slide("Strength", s[1]) look(1) T.near("strength " .. s[1] .. " %", sway(), s[2], .02) end
  look(0)
  T.ok("rested: still again, and exactly where you looked", sway() == 0 and back(), string.format("%.6f", off()))
  for _, s in ipairs({{60, 0}, {30, .3}, {2, .58}}) do w.hp = s[1] look(0) T.near("health " .. s[1] .. " of 200", sway(), s[2], .02) end
  w.hp = 200
  for _, k in ipairs({"food", "drink", "rest"}) do
    w[k] = .16 look(0) local before = sway()
    w[k] = .14 look(0)
    T.ok(k .. " nearly empty", before == 0 and math.abs(sway() - .25) < .01, string.format("%.2f, then %.2f", before, sway()))
    w[k] = nil look(0)
  end
  look(1) T.wait(600)
  T.toggle("Heavy breath", false) look(1)
  T.ok("switched off: still", sway() == 0 and back(), string.format("%.6f", off()))
end)
T.case("the view is yours", function()
  begin() local V = T.need("view") w.hp = 2 look(0) T.wait(900)
  w.view[1] = w.view[1] + 1.0                                -- you look round meanwhile
  w.hp = 200 look(0) T.till(3000, function() return V.size() == 0 end)
  T.near("you look round meanwhile: that stays", w.view[1], 1.3, 1e-6) w.view[1] = .3
  w.hp = 2 look(0) T.wait(600) w.car = true T.wait(120) local n = w.view.turns T.wait(600)
  T.ok("in a car: left alone", w.view.turns == n, w.view.turns - n) w.car = nil
  w.film = true T.wait(120) n = w.view.turns T.wait(600)
  T.ok("in a film of the game: left alone", w.view.turns == n, w.view.turns - n) w.film = nil
  w.view[1], w.view[2] = 3.14, 0.0 T.wait(2500)
  T.ok("behind you: over the end of the numbers and back", math.abs(w.view[1]) <= math.pi, w.view[1])
end)

T.case("while you aim the view is yours alone", function()
  begin()
  hurt({arm = 2}) emit("body", {stress = 90}) look(1)
  T.ok("out of breath: it sways", sway() > .3, sway())
  w.aim = true look(1)
  T.ok("you aim: nothing turns it", sway() == 0 and T.says("Swaying view") == "steady", sway())
  w.aim = nil look(1)
  T.ok("and afterwards again", sway() > .3, sway())
end)

T.case("cold, heat and alcohol: one sign, the strongest", function()
  begin()
  for _, s in ipairs({{"a little chilled", {chill = 50}, 0, "none"}, {"chilled", {chill = 60}, .15, "shivering"}, {"frozen", {chill = 100}, .4, "shivering"}, {"too hot", {heat = 60}, .2, "too hot"}, {"dizzy from the heat", {heat = 100}, .5, "too hot"},
      {"one glass", {drunk = 30}, 0, "none"}, {"drunk", {drunk = 100}, .6, "drunk"}, {"all at once", {chill = 60, heat = 80, drunk = 100}, .6, "drunk"}, {"none of it", {}, 0, "none"}}) do
    emit("body", s[2]) look(0)
    T.ok(s[1], math.abs(sway() - s[3]) < .02 and T.says("The strongest sign") == s[4], string.format("%.2f, %s", sway(), T.says("The strongest sign")))
  end
  emit("body", {chill = 60}) look(1) T.ok("out of breath beats a light shiver", math.abs(sway() - .4) < .02 and T.says("The strongest sign") == "out of breath", T.says("The strongest sign"))
  local function swings(v)                                   -- how often the view turns round in three seconds
    emit("body", v) look(0) local n, was, way, to = 0, w.view[2], 0, vh.ticks() + 3000
    repeat vh.wait(1) T.set("body", {chill = v.chill or 0, drunk = v.drunk or 0, heat = 0, stress = 0, cold = 0, at = vh.ticks()})
      local d = w.view[2] - was if d ~= 0 then if way * d < 0 then n = n + 1 end way = d end was = w.view[2] until vh.ticks() >= to
    return n
  end
  local cold, drunk = swings({chill = 100}), swings({drunk = 100})
  T.ok("shivering is quick, alcohol slow", cold >= 8 and drunk <= 3, cold .. " and " .. drunk .. " turns in three seconds")
  emit("body", {chill = 100}) T.toggle("Shivering, heat, alcohol", false) look(0) T.ok("switched off: still", sway() == 0)
end)

local function is(k) return w.has == vh.joaat(T.need("looks").LOOKS[k]) end
local function watch(ms) w.beats, w.most = 0, 0 T.wait(ms) return w.beats end
T.case("heartbeat at the edges", function()
  begin()
  w.hp = 60 T.ok("30 % health: none", watch(1500) == 0 and w.has == -1)
  w.hp = 58 watch(2500)
  local slow, calm = watch(3400), T.need("pulse").period      -- how many beats are seen depends on the length of a frame
  T.ok("29 %: the dark edges beat", is("hurt") and slow >= 2, string.format("%d beats in 3.4 s, up to %.2f", slow, w.most))
  local weak = w.most
  w.hp = 6 watch(300) watch(3400)
  T.ok("3 %: faster and stronger", w.beats >= 3 and T.need("pulse").period * 1.15 < calm and w.most > weak + .1 and w.most <= 1, string.format("%d beats, one in %d ms after %d, up to %.2f", w.beats, T.need("pulse").period // 1, calm // 1, w.most))
  T.shot("heartbeat")
  w.has = 7 T.mark() watch(200) T.ok("somebody else's look does not beat", w.has == 7 and T.called(STRONG) == 0) w.has = -1
  w.hp = 200 hurt({bleed = 1}) watch(1500) T.ok("a bleeding wound", watch(1500) > 0)
  hurt({bleed = 0, open = 0}) watch(3000) T.ok("bandaged: none", watch(1500) == 0 and w.has == -1)
  w.hp = 20 watch(2000)
  T.toggle("Heartbeat at the edges", false) watch(3000)
  T.ok("switched off: none", watch(1500) == 0 and w.has == -1)
end)

T.case("the tint", function()
  begin()
  T.toggle("Heartbeat at the edges", false)
  local areas = {}
  T.fakeVh("draw_rect", function(_, _, wide, high, c) areas[#areas + 1] = {wide * high, c} end)
  local function tint(what, name, ex, wet, most)
    for _ = 1, 30 do look(ex or 0, wet or 0) end
    local k, v = T.need("looks").now()
    T.ok(what, k == name and (not k or is(k) and v > .1 and v <= .5), tostring(k) .. string.format(" %.2f", v))
    return v
  end
  tint("nothing wrong: none", nil)
  tint("half wet: none", nil, 0, .55)
  local full = tint("soaked: bluish", "cold", 0, .95)
  T.slide("Strength", 25) T.need("looks").stop() for _ = 1, 9 do look(0, .95) end
  local _, faint = T.need("looks").now() T.ok("a quarter of the strength", faint > 0 and faint < full / 2, string.format("%.2f after %.2f", faint, full)) T.slide("Strength", 100)
  emit("body", {cold = 10}) tint("a cold: bluish", "cold") emit("body", {cold = 0})
  tint("overheated: warmer", "hot", .95)
  tint("out of breath in the morning: none", nil, .6)
  w.hour = 13 tint("the same in the midday heat: warmer", "hot", .6) w.hour = 9 tint("cooler: gone", nil)
  areas = {} T.wait(200) T.ok("no area is drawn for any of it", #areas == 0)
  w.food = .1 look(0, 0) T.wait(200) local a = areas[#areas]
  T.ok("weak: a little darker, black and never a colour", a and a[2] >> 8 == 0 and a[2] > 0 and a[2] <= 0x40, a and string.format("0x%08X", a[2]) or "none")
  T.toggle("Tint", false) look(0, 0) areas = {} T.wait(200)
  T.ok("switched off: none", #areas == 0 and T.need("looks").now() == nil) tint("soaked, and switched off: none", nil, 0, .95)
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

T.case("in testing: the bleeding flag", function()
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
end)

T.case("in testing: the picture shows how you are", function()
  begin()
  local L, has, much, puts = T.need("looks"), -1, 0, 0
  T.fake(PUT, function(h) has, puts = h, puts + 1 end) T.fake(STRONG, function(v) much = v end) T.fake(CLEAR, function() has = -1 end) T.fake(WHICH, function() return has end)
  T.fake("CAM::IS_GAMEPLAY_CAM_RENDERING", function() return not w.film end)
  local function feel(v, times) for _ = 1, times or 25 do if v then T.emit("body", v) T.wait(20) end look() end return L.now() end
  local function is(k) return has == vh.joaat(L.LOOKS[k]) end
  T.toggle("Heartbeat at the edges", false) T.toggle("Tint", false) T.toggle("The picture shows how you are", true)
  T.ok("well: nothing", feel({}) == nil and T.called(PUT) == 0)
  T.ok("tipsy: nothing", feel({drunk = 39}, 3) == nil)
  feel({drunk = 100}, 2) local soon = much feel({drunk = 100})
  T.ok("drunk: a haze that comes slowly, and never all of it", is("drunk") and soon < .2 and math.abs(much - .45) < .01, string.format("%.2f, then %.2f", soon, much))
  T.ok("the page says it", T.says("In the picture now") == "drunk, 45 %", T.says("In the picture now"))
  T.ok("freezing", feel({chill = 100}, 50) == "cold" and is("cold") and math.abs(much - 1) < .01, tostring(much))
  T.ok("too hot", feel({heat = 80}, 50) == "hot" and is("hot"))
  -- on 2026-12-27 "hot" stayed for good at 0.00: 0.6 less ten times 0.06 is not nothing
  for _, k in ipairs({{"heat", "hot"}, {"chill", "cold"}, {"drunk", "drunk"}}) do for v = 62, 100, 2 do
    for i = 1, 90 do L.tick(vh.ticks() + v * 1e5 + i * 250, i > 40 and i <= 43 + v % 7 and {[k[1]] = v} or {}, 1, true) end
    if L.now() ~= nil or has ~= -1 then T.ok("every strength ends: " .. k[2] .. " " .. v, false) return end
  end end
  T.ok("every strength ends", true)
  w.hp = 20 T.ok("badly hurt goes first", feel({drunk = 100, heat = 100}, 50) == "hurt" and is("hurt"))
  w.hp = 200 T.ok("well again: gone, slowly", feel({}, 40) == nil and has == -1, tostring(has))
  hurt({dizzy = true}) T.ok("dizzy", feel({}, 20) == "dizzy" and is("dizzy"))
  hurt({count = 0, open = 0}) feel({}, 40)
  has = 7 T.mark() T.ok("somebody else has the picture: wait", feel({drunk = 100}, 5) == nil and T.called(PUT) == 0)
  has = -1 feel({drunk = 100}, 5) has = 7 T.mark() feel({drunk = 100}, 3)
  T.ok("somebody takes it over: theirs, and not cleared", has == 7 and T.called(CLEAR) == 0 and L.now() == nil)
  has = -1 feel({drunk = 100}, 30) T.emit("apart", {from = "shops.rooms", on = true, why = "room"}) T.wait(60)
  T.ok("in a room of Shops: free for its light", feel({drunk = 100}, 20) == nil and has == -1)
  T.emit("apart", {from = "shops.rooms", on = false}) T.wait(60) T.ok("outside again", feel({drunk = 100}, 20) == "drunk")
  puts = 0 for _ = 1, 40 do has = -1 feel({drunk = 100}, 1) T.wait(250) end
  T.ok("cleared again and again: three tries, then left alone", puts == 3 and has == -1, puts)
  feel({}, 3) T.ok("the next time it is tried again", feel({drunk = 100}, 20) == "drunk" and is("drunk"))
  T.toggle("The picture shows how you are", false) T.ok("switched off: gone at once", has == -1 and L.now() == nil)
end)

-- Pictures of the real thing, one beside the other: the looks at the strength the mod gives them.
T.case("pictures: how you are", function()
  begin() T.set("paused", false)
  for _, k in ipairs({"CAM::IS_GAMEPLAY_CAM_RENDERING", "PED::IS_PED_ON_FOOT", PUT, STRONG, CLEAR, WHICH}) do T.real(k) end
  if T.rehearsal then return end
  T.game("the game's place for a look is free", vh.native(WHICH) == -1, tostring(vh.native(WHICH)))
  T.shot("how-you-are-well") T.toggle("The picture shows how you are", true)
  for _, s in ipairs({{"drunk", {drunk = 100}}, {"cold", {chill = 100}}, {"hot", {heat = 100}}, {"hurt", {}, 20}, {"dizzy", {}, 200, true}}) do
    w.hp = s[3] or 200
    if s[4] then hurt({dizzy = true}) end
    for _ = 1, 44 do T.emit("body", s[2]) T.wait(250) end
    local k, v = T.need("looks").now()
    T.game(s[1] .. ": the look is on", k == s[1] and v > .3, tostring(k) .. string.format(" %.2f", v or 0)) T.shot("how-you-are-" .. s[1])
  end
  w.hp = 200 hurt({count = 0, open = 0}) T.toggle("The picture shows how you are", false) T.wait(500)
  T.game("gone", vh.native(WHICH) == -1, tostring(vh.native(WHICH))) T.shot("how-you-are-well-again")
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
  for label in pairs(USUAL) do T.toggle(label, label ~= "Stand as you feel") end
  w.hp = 20
  hurt({bleed = 1, leg = true, at = vh.ticks()})
  look(1, .8)
  return w.sweat > .9 and w.wet > .7 and sway() > .4 and T.need("bloodSet") and T.need("trailSet") and T.need("fxOn") and T.need("pulse") ~= nil and T.need("looks").now() == "hurt"
end
T.case("you die and come back", function()
  begin()
  T.fake(FXON, false) T.fake(FXPLAY, nil) T.fake(FXSTOP, nil) T.fake(FXAMP, nil)
  T.ok("everything at once", all())
  T.fake("ENTITY::IS_ENTITY_DEAD", true) look()
  T.ok("dead: a clear picture", T.get("pulse") == nil and T.get("tintCol") == nil and w.has == -1)
  local flags = {[117] = true}
  T.fake(FLAG, function(_, id, on) flags[id] = on end)
  T.mark()
  w.hp = 200 rest()
  emit("player_spawned", {})                                 -- the word of it comes before its next look at you
  T.real("ENTITY::IS_ENTITY_DEAD") T.wait(600)
  T.ok("a new body: the view stands still", sway() == 0 and T.need("view").size() == 0)
  T.ok("no flag is left on you", not flags[117], tostring(flags[117]))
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
  T.ok("the view stands still, where you looked", off() < 1e-6, string.format("%.6f", off()))
  T.ok("blood and look gone", T.called(WASH) == 1 and T.called(FXSTOP) == 1)
  T.ok("the flag is off", T.called(FLAG) == 1 and T.last(FLAG) == 0 and not flag(117), T.called(FLAG) .. " times")
  turn(true)
  T.ok("the part is on again", runs())
end)

T.case("a mission looks as the game made it", function()
  begin()
  T.fake(FXON, false) T.fake(FXPLAY, nil) T.fake(FXSTOP, nil) T.fake(FXAMP, nil)
  T.ok("everything at once", all())
  local story = true T.fakeVh("mission", function() return story end) T.mark() T.wait(400)
  T.ok("a mission: all of it gone", T.get("pulse") == nil and T.get("tintCol") == nil and w.has == -1 and sway() == 0 and T.says("You are") == "paused for a mission", T.says("You are"))
  T.ok("the blood of your wounds stays", T.need("bloodSet") == true) story = false T.wait(400) look(1, .8)
  T.ok("afterwards it goes on", sway() > .4 and T.get("pulse") ~= nil) T.toggle("Pause in missions of the game", false) story = true look(1, .8) T.ok("switched off: in missions, too", sway() > .4)
end)
T.case("the other one is played: the body you leave is cleaned, not the new one", function()
  begin()
  T.toggle("Bleeding flag", true)
  hurt({leg = true, bleed = 1, open = 1}) look()
  T.ok("you bleed", T.get("trailSet") == true)
  local old, back = "the one you left", {}                   -- a second body that exists only here
  local real = T.need("n") T.later(function() T.set("n", real) if T.has("bodyOn") then T.set("bodyOn", nil) end end)
  local function body(e) if T.has("bodyOn") then T.set("bodyOn", e) end end
  T.set("n", function(name, ...)
    local e, id, on = ...
    if e == old then if name == "ENTITY::DOES_ENTITY_EXIST" then return true end if name == FLAG then back[id] = on end return end
    return real(name, ...)
  end)
  body(old) T.emit("player_spawned", {}) T.wait(60)
  T.ok("the game says you are another one: the bleeding flag of the one you left is off", back[117] == false, tostring(back[117]))
  hurt({leg = true, bleed = 1, open = 1}) look() body(old) back = {} look()
  T.ok("the look sees it first: the same", back[117] == false and (T.has("bodyOn") and T.get("bodyOn")) ~= old, tostring(back[117]))
  hurt({count = 0, open = 0, bleed = 0}) look()
end)
T.case("in testing: you stand as you feel", function()
  begin()
  local G, S = T.need("G"), T.need("S", "=gesture") local pose, stick, stand = nil, 0, false local was = {} for k, f in pairs({pose = function(_, x) pose = x end, still = function() pose = nil end, canPose = function() return true end, free = function() return true end}) do was[k], S[k] = S[k], f end
  T.later(function() G.stop(me()) for k, f in pairs(was) do S[k] = f end T.set("last", -1e9, "=gesture") end)
  T.fake("PAD::GET_CONTROL_NORMAL", function() return stick end) T.fake("ENTITY::GET_ENTITY_SPEED", 0.0) T.fake("PED::IS_PED_USING_ANY_SCENARIO", function() return stand end)
  for _, s in ipairs({{{ill = 12, drunk = 90}, "ill"}, {{exertion = .9}, "exhausted"}, {{drunk = 75}, "drunk"}, {{chill = 80}, "arms"}, {{stress = 85}, "stressed"}, {{chill = 50, stress = 50}, nil}}) do T.ok("shows " .. tostring(s[2]), G.which(s[1]) == s[2], G.which(s[1]) or "nothing") end
  T.toggle("Stand as you feel", true) T.set("last", -1e9, "=gesture") local t = vh.ticks() local st = {exertion = .9}
  G.tick(me(), t, st) G.tick(me(), t + 3000, st) T.ok("three seconds: not yet", pose == nil) G.tick(me(), t + 4100, st) T.ok("four: out of breath", pose == "exhausted", pose)
  stick = 1.0 G.tick(me(), t + 4400, st) T.ok("a step ends it at once", pose == nil and not G.active()) stick = 0
  G.tick(me(), t + 5000, st) G.tick(me(), t + 20000, st) T.ok("once a minute", pose == nil) G.tick(me(), t + 70000, st) T.ok("then again", pose == "exhausted") G.tick(me(), t + 77100, st) T.ok("and it ends by itself", pose == nil)
  look(.95) T.ok("the page says how you are", T.says("You are") == "out of breath", T.says("You are"))
  -- on the ground, in a hospital bed, in a cell: the others hold your body there, and no posture is struck
  local state = T.need("state") T.set("last", -1e9, "=gesture") T.set("still", nil, "=gesture") T.later(function() T.set("downAt", -1e9) T.emit("custody", {on = false}) T.emit("hospital_state", {who = "player", state = "over"}) end)
  local function stands(name, t0) pose = nil T.set("last", -1e9, "=gesture") T.set("still", nil, "=gesture") G.tick(me(), t0, state()) G.tick(me(), t0 + 4100, state()) return pose end
  T.set("exertion", .95) T.ok("free: the posture comes", stands("free", t + 200000) == "exhausted", tostring(pose))
  G.tick(me(), t + 204200, state()) T.emit("bleeding_out", {guard = true, floor = 20, down = true, left = 60}) T.wait(50) T.set("exertion", .95) G.tick(me(), t + 204400, state())
  T.ok("you go down while it runs: it ends at once", pose == nil and not G.active(), tostring(pose))
  T.ok("down: none", stands("down", t + 300000) == nil, tostring(pose))
  T.emit("bleeding_out", {guard = true, floor = 20, down = false}) T.wait(50) T.set("exertion", .95)
  T.ok("up again: it comes", stands("up", t + 400000) == "exhausted", tostring(pose))
  T.emit("hospital_state", {who = "player", state = "bed"}) T.wait(50) T.set("exertion", .95) T.ok("in a hospital bed: none", stands("bed", t + 500000) == nil, tostring(pose))
  T.emit("hospital_state", {who = "player", state = "over"}) T.emit("custody", {on = true}) T.wait(50) T.set("exertion", .95) T.ok("in a cell: none", stands("cell", t + 600000) == nil, tostring(pose))
  T.emit("custody", {on = false}) T.emit("job_on", {from = "a-test", id = "shift", on = true}) T.wait(50) T.set("exertion", .95) T.ok("at work: it comes", stands("work", t + 700000) == "exhausted", tostring(pose))
  T.emit("job_on", {from = "a-test", id = "shift", on = false})
end)
T.case("what the game makes of it", function()
  begin()
  for _, k in ipairs({SWEAT, SWEAT_NOW, WET, WET_NOW, DRY, AROUND, UP, TURN, THERE, "PED::IS_PED_ON_FOOT", PUT, STRONG, CLEAR, WHICH}) do T.real(k) end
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
  T.toggle("Heavy breath", true) T.set("exertion", 1) T.wait(900)
  local moved = turns()
  T.game("the view sways", moved > still * 3 and moved > 0, string.format("%.5f from picture to picture, %.5f before", moved, still))
  T.shot("sweat-and-wet")
end)

-- How far a fixed place 12 m before the camera moves over the picture, in pixels of a 1920 screen, and how far the camera's own direction does,
-- in what the game says. Two ways, for the direction said 0.000 on 2026-12-24 and 25, shake or no shake.
local function moves(ms)
  local cam, rot = vh.native("CAM::GET_FINAL_RENDERED_CAM_COORD"), vh.native("CAM::GET_FINAL_RENDERED_CAM_ROT", 2)
  local me = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  if not cam or not rot or not me then return 0, 0 end
  local dx, dy = me.x - cam.x, me.y - cam.y
  local d = math.max(0.1, math.sqrt(dx * dx + dy * dy))
  local x, y, z = cam.x + dx / d * 12, cam.y + dy / d * 12, me.z
  local fx, fy, far, turned
  far, turned = 0, 0
  for _ = 1, ms // 20 do
    local sx, sy = vh.world_to_screen(x, y, z)
    if sx and not fx then fx, fy = sx, sy end
    if sx then far = math.max(far, math.abs(sx - fx) * 1920, math.abs(sy - fy) * 1080) end
    local r = vh.native("CAM::GET_FINAL_RENDERED_CAM_ROT", 2)
    if r then turned = math.max(turned, math.abs(r.x - rot.x), math.abs(r.y - rot.y)) end
    T.wait(20)
  end
  return far, turned
end
T.case("how far the view moves, sign by sign", function()   -- for the values only the game has: at full strength, then calm again
  begin() for _, k in ipairs({AROUND, UP, TURN, THERE, "PED::IS_PED_ON_FOOT"}) do T.real(k) end
  local function most(ms) return (moves(ms)) end              -- the farthest the picture moved away from where it was
  T.slide("Strength", 150)
  local still = most(600)
  for _, s in ipairs({{"out of breath", {}, 1}, {"shivering", {chill = 100}, 0}, {"too hot", {heat = 100}, 0}, {"drunk", {drunk = 100}, 0}}) do
    T.set("exertion", s[3]) emit("body", s[2]) T.wait(500)
    local far = most(2000)
    T.value(s[1] .. ": the view moves, pixels", string.format("%.1f", far)) T.game(s[1] .. ": it can be seen", far > still + 2, string.format("%.1f pixels, %.1f when calm", far, still))
    if s[1] == "drunk" then T.shot("sway") end
  end
  T.set("exertion", 0) emit("body", {}) T.wait(1200)
  T.ok("nothing of ours moves it any more", T.need("view").size() == 0, T.need("view").size())
  local after = 9e9                                          -- you shift your weight now and then, and the view goes along: one calm look of three counts
  for _ = 1, 3 do after = math.min(after, most(600)) if after <= still + 2 then break end T.wait(1500) end
  T.game("calm afterwards", after <= still + 2, string.format("%.1f pixels", after))
end)

T.case("beside the real Injuries", function()
  T.slide("Strength", 100)
  T.part("injuries")
  T.need("wound", "=injuries")("shot", "arm", .12)
  T.later(function() T.need("healAll", "=injuries")("test") T.wait(300) end)
  T.ok("the page counts it", T.till(4000, function() return T.says("Wounds"):find("1, 1 without a bandage", 1, true) ~= nil end) and T.says("Wounds"):find("1, 1 without a bandage", 1, true) ~= nil, T.says("Wounds"))
end)

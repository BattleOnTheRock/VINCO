-- Test of Status effects (docs/mod-tests.md): each bar, wound and mood through its steps, and the value of the game it moves.
local ID, BUNDLE = "effects", "@better-life/main.lua"
local HEAL, USE, BREATH = "PED::_SET_HEALTH_RECHARGE_MULTIPLIER", "PED::_SET_STAMINA_DEPLETION_MULTIPLIER", "PED::_SET_STAMINA_RECHARGE_MULTIPLIER"
local HP, MOST, SETHP, SETMOST = "ENTITY::GET_ENTITY_HEALTH", "ENTITY::GET_ENTITY_MAX_HEALTH", "ENTITY::SET_ENTITY_HEALTH", "ENTITY::SET_ENTITY_MAX_HEALTH"
local HOUR, MINUTE = "CLOCK::GET_CLOCK_HOURS", "CLOCK::GET_CLOCK_MINUTES"
local GOOD, WEAK, HURT, TELL = "Good effects", "Long hunger", "Hurt: slower", "Tell me when"
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end

local bars, life                                             -- what the mod sees: the bars of Needs; health, the most of it, the clock
local function begin()
  bars, life = {food = .6, drink = .6, rest = .6}, {hp = 200, most = 200, hour = 12}
  T.keep(T.need("cfg"))
  T.fakeVh("better", {level = function(id) return bars[id] end, running = function() return true end})
  T.fake(HP, function() return life.hp end) T.fake(MOST, function() return life.most end)
  T.fake(SETHP, function(_, v) life.hp = v end) T.fake(SETMOST, function(_, v) life.most = v end)
  T.fake(HOUR, function() return life.hour % 24 end) T.fake(MINUTE, 0)
  local function plain() T.set("hungryHours", 0) T.set("lastClock", nil) T.set("body", {fit = 0, cold = 0, stress = 0, drunk = 0, on = true, at = vh.ticks()}) end
  plain() T.later(plain)
  local fed = T.need("hungry") local old = {} for k, v in pairs(fed) do old[k] = v fed[k] = nil end
  T.later(function() for k in pairs(fed) do fed[k] = nil end for k, v in pairs(old) do fed[k] = v end vh.store.set(ID .. ".hungry", fed) end)
  T.choose("Test", 1)
  for _, s in ipairs({GOOD, WEAK, HURT, TELL}) do T.toggle(s, true) end
  T.wait(1200)
end
local function tick() T.need("tick")() end                    -- its look once a second, now
local function active(name) return T.says("Active"):find(name, 1, true) ~= nil end
local function body(v) v.on = true T.emit("body", v) T.wait(150) tick() end

T.case("the good side: full bars help", function()
  begin()
  for _, b in ipairs({{"food", HEAL, 1.25, "Well fed"}, {"drink", USE, .85, "Hydrated"}, {"rest", BREATH, 1.2, "Well rested"}}) do
    for _, s in ipairs({{.79, false}, {.8, true}, {1, true}, {.5, false}}) do
      T.mark()
      bars[b[1]] = s[1]
      tick()
      T.switch(string.format("%s at %d %%", b[1], s[1] * 100), b[2], s[2] and b[3] or 1, 1, .001)
      T.ok(string.format("%s at %d %%: the page", b[1], s[1] * 100), active(b[4]) == s[2], T.says("Active"))
      if s[1] == .8 then T.ok(b[4] .. ": it says so", T.told("+ " .. b[4]), T.notices()) end
    end
  end
  T.ok("nothing left", T.says("Active") == "nothing", T.says("Active"))
end)

T.case("a bar under 35 % belongs to Needs", function()
  begin()
  for _, b in ipairs({{"food", HEAL}, {"drink", USE}, {"rest", BREATH}}) do
    bars[b[1]] = .9 tick()
    T.mark()
    bars[b[1]] = .3 tick() tick()
    T.ok(b[1] .. " at 30 %: hands off", T.called(b[2]) == 0, T.called(b[2]) .. " times")
    bars[b[1]] = .9 tick()
    T.ok(b[1] .. " full again: set again", T.called(b[2]) == 1, T.called(b[2]) .. " times")
    bars[b[1]] = .6 tick()
  end
end)

T.case("low bars while Needs only displays", function()
  begin()
  for _, b in ipairs({{"food", HEAL}, {"drink", USE}, {"rest", BREATH}}) do
    T.emit("body", {on = false}) T.wait(150)
    bars[b[1]] = 1 tick()
    bars[b[1]] = .1 tick()                                   -- a night, or a day without a meal, in one go
    T.switch(b[1] .. " from full to empty: nobody else has the value, so it goes back", b[2], 1, 1, .001)
    bars[b[1]] = .6 tick()
  end
end)

T.case("without Needs there are no bars", function()
  begin()
  bars = {}
  T.mark() tick()
  T.ok("nothing set, nothing on", T.says("Active") == "nothing" and T.called(HEAL) + T.called(USE) + T.called(BREATH) == 0, T.effects())
  T.ok("the page shows dashes", T.says("Bars seen") == "food -, drink -, rest -", T.says("Bars seen"))
  bars = {food = .456, drink = 1, rest = 0}
  T.ok("and the bars when they are there", T.says("Bars seen") == "food 46 %, drink 100 %, rest 0 %", T.says("Bars seen"))
end)

T.case("hurt: under 30 % health", function()
  begin()
  for _, s in ipairs({{60, false}, {59, true}, {10, true}, {200, false}}) do
    T.mark() life.hp = s[1] tick()
    T.switch("health " .. s[1] .. " of 200", BREATH, s[2] and .6 or 1, 1, .001)
    T.ok("health " .. s[1] .. ": the page", active("Hurt") == s[2], T.says("Active"))
  end
  bars.rest, life.hp = .9, 40 tick()
  T.switch("rested but hurt: slow all the same", BREATH, .6, 1, .001)
  T.ok("not Well rested then", not active("Well rested") and active("Hurt"), T.says("Active"))
  T.toggle(HURT, false) tick()
  T.switch("switched off: rested counts", BREATH, 1.2, 1, .001)
end)

T.case("fitness and a cold", function()
  begin()
  for _, f in ipairs({{0, 1}, {24, 1}, {25, .95}, {50, .9}, {75, .85}, {100, .8}}) do
    body({fit = f[1], cold = 0, stress = 0, drunk = 0})
    T.switch("fitness " .. f[1], USE, f[2], 1, .001)
    T.ok("fitness " .. f[1] .. ": the page", active("Fit") == (f[2] < 1), T.says("Active"))
  end
  bars.drink = .9 body({fit = 100, cold = 0})
  T.switch("fit and hydrated", USE, .68, 1, .001)
  bars.drink = .6
  T.mark() body({fit = 0, cold = 24})
  T.switch("a cold", BREATH, .7, 1, .001)
  T.ok("it says so", T.told("- A cold"), T.notices())
  bars.rest = .9 body({fit = 0, cold = 24})
  T.switch("a cold, well rested", BREATH, .84, 1, .001)
  life.hp = 40 body({fit = 0, cold = 24})
  T.switch("a cold and hurt", BREATH, .42, 1, .001)
  life.hp, bars.rest = 200, .6 body({fit = 100, cold = 24})
  T.wait(5000)
  T.ok("Needs says nothing for some seconds: they stay", active("A cold") and active("Fit"), T.says("Active"))
  T.set("body", {fit = 100, cold = 24, stress = 0, drunk = 0, on = true, at = vh.ticks() - 15000}) tick()
  T.switch("after 15 s they are over: breath", BREATH, 1, 1, .001)
  T.switch("after 15 s they are over: use", USE, 1, 1, .001)
end)

T.case("every effect says why, how long and what helps", function()
  begin()
  local function row(name) for i = 1, 6 do local t = T.says("Effect " .. i) if t:find(name .. ": ", 1, true) == 1 then return t end end end
  local function check(name, set, part)
    set()
    T.ok(name, active(name) and (row(name) or ""):find(part, 1, true) ~= nil, tostring(row(name)))
    bars.food, bars.drink, bars.rest, life.hp = .6, .6, .6, 200 T.set("hungryHours", 0) body({})
  end
  T.ok("nothing on: dashes", T.says("Effect 1") == "-")
  check("Well fed", function() bars.food = .9 tick() end, "food 90 %") check("Hydrated", function() bars.drink = 1 tick() end, "water 100 %")
  check("Well rested", function() bars.rest = .85 tick() end, "rest 85 %") check("Hurt", function() life.hp = 20 tick() end, "health under 30 %")
  check("Weakened", function() bars.food = .1 T.set("hungryHours", 5.5) tick() end, "Eat, it heals")
  for _, e in ipairs({{"Fit", {fit = 50}, "fitness 50"}, {"A cold", {cold = 20}, "20 h more"}, {"Stressed", {stress = 90}, "Friends"}, {"Drunk", {drunk = 60}, "alcohol 60 %"},
      {"Well trained", {stamina = 30, lungs = 20, power = 5}, "stamina 30"}, {"A good rhythm", {rhythm = true}, "three nights"}, {"Wide awake", {awake = 3}, "3 h more"}, {"Coffee gone", {crash = 2}, "sleep helps"},
      {"Sluggish", {heavy = 3}, "fast food"}, {"Sore muscles", {sore = 12}, "12 h more"}, {"A bad stomach", {ill = 24}, "24 h more"}, {"Too hot", {heat = 80}, "Shade"}, {"A craving", {craving = 70}, "Three days"}}) do
    check(e[1], function() body(e[2]) end, e[3])
  end
  T.ok("all gone again", T.says("Active") == "nothing" and T.says("Effect 1") == "-", T.says("Active"))
  body({cold = 20, sore = 5, heat = 90}) T.shot("why")
end)

T.case("what training and food do to your breath", function()
  begin()
  body({breath = .85, recover = 1.15}) T.switch("trained: it lasts longer", USE, .85, 1, .001) T.switch("and comes back faster", BREATH, 1.15, 1, .001)
  body({fit = 100, cold = 24, breath = .85, recover = .85}) T.switch("fit as well", USE, .68, 1, .001) T.switch("a cold on top", BREATH, .595, 1, .001)
  T.toggle(GOOD, false) body({breath = .85, recover = 1.15}) T.switch("good effects off: not the good side", USE, 1, 1, .001)
  body({breath = 1.1, recover = .7}) T.switch("the bad one stays", USE, 1.1, 1, .001) T.switch("both of it", BREATH, .7, 1, .001)
  body({}) T.switch("over: as the game has it", USE, 1, 1, .001)
end)

T.case("nerves and alcohol: shown here, done by Needs", function()
  begin()
  for _, e in ipairs({{"stress", "Stressed", 55, 45}, {"drunk", "Drunk", 40, 30}}) do
    for _, s in ipairs({{e[3] - 1, false}, {e[3], true}, {e[4], true}, {e[4] - 1, false}}) do
      body({[e[1]] = s[1]})
      T.ok(e[2] .. ": " .. e[1] .. " " .. s[1], active(e[2]) == s[2], T.says("Active"))
    end
  end
end)

local function hours(n) for _ = 1, n do life.hour = life.hour + 1 tick() end end
T.case("long hunger costs maximum health", function()
  begin()
  T.mark()
  bars.food = .1 tick()
  T.ok("hungry for a moment: nothing yet", life.most == 200, life.most .. " of 200")
  for _, s in ipairs({{4, 200}, {1, 180}, {5, 160}, {5, 140}, {5, 140}}) do
    hours(s[1])
    T.ok(string.format("%.0f hours hungry", T.need("hungryHours")), life.most == s[2], life.most .. ", wanted " .. s[2])
  end
  T.ok("it said so when it began", T.told("10 % less maximum health") and active("Weakened"), T.notices())
  T.ok("no more health than that", life.hp == 140, life.hp .. " of " .. life.most)
  T.ok("the page tells yours", T.says("Maximum health") == "140 (yours: 200)", T.says("Maximum health"))
  bars.food = .3 hours(3)
  T.ok("a snack stops it, no more", life.most == 140, life.most)
  bars.food = .9 hours(3)
  T.ok("three hours fed: half way back", life.most == 160, life.most)
  hours(5)
  T.ok("fed twice as long as needed for a step: the next", life.most == 200 or life.most == 180, life.most)
  hours(3)
  T.ok("all of it back", life.most == 200 and not active("Weakened") and T.need("base") == nil, life.most)
end)

T.case("long hunger: its switch, and a jump of the clock", function()
  begin()
  bars.food = .1
  hours(5)
  T.ok("weakened", life.most == 180, life.most)
  T.toggle(WEAK, false) tick()
  T.ok("switched off: back at once", life.most == 200, life.most)
  T.toggle(WEAK, true) tick()
  local was = T.need("hungryHours")
  life.hour = life.hour + 9 tick()
  T.ok("a jump of nine hours is not hunger", T.need("hungryHours") == was, T.need("hungryHours") .. " hours")
end)

T.case("Test pretends", function()
  begin()
  T.choose("Test", "All full") tick()
  T.switch("All full: healing", HEAL, 1.25, 1, .001) T.switch("All full: stamina", USE, .85, 1, .001) T.switch("All full: breath", BREATH, 1.2, 1, .001)
  local ped = me()
  local use, breath = vh.native("PED::_GET_STAMINA_DEPLETION_MULTIPLIER", ped), vh.native("PED::_GET_STAMINA_RECHARGE_MULTIPLIER", ped)
  T.game("the game has both", math.abs(use - .85) < .01 and math.abs(breath - 1.2) < .01, string.format("%.2f and %.2f", use, breath))
  T.ok("the page reads the game", T.says("Stamina recovery") == string.format("x %.2f", breath), T.says("Stamina recovery"))
  T.choose("Test", "All low (10 %)") tick()
  T.ok("All low: weakened, nothing good", life.most == 180 and T.says("Active") == "- Weakened", T.says("Active"))
  T.choose("Test", "Hungry only (10 %)") tick()
  T.ok("Hungry only: weakened", life.most == 180 and T.says("Active") == "- Weakened", T.says("Active"))
  T.choose("Test", "Health as if hurt") tick()
  T.switch("As if hurt", BREATH, .6, 1, .001)
  T.ok("maximum health is back", life.most == 200, life.most)
  T.choose("Test", "Off: the real bars") tick()
  T.switch("Off: healing", HEAL, 1, 1) T.switch("Off: stamina", USE, 1, 1) T.switch("Off: breath", BREATH, 1, 1)
  T.ok("Off: nothing", T.says("Active") == "nothing", T.says("Active"))
end)

T.case("its other switches", function()
  begin()
  bars = {food = .9, drink = .9, rest = .9} tick()
  T.toggle(GOOD, false) tick()
  T.switch("no good effects: healing", HEAL, 1, 1) T.switch("stamina", USE, 1, 1) T.switch("breath", BREATH, 1, 1)
  T.ok("none on the page", T.says("Active") == "nothing", T.says("Active"))
  T.toggle(TELL, false) T.toggle(GOOD, true)
  T.mark() tick()
  T.ok("on again, but silent", active("Well fed") and T.notices() == "", T.notices())
end)

T.case("the game's own maximum health, down and up again", function()
  local ped, cfg = me(), T.keep(T.need("cfg"))
  local most, hp = vh.native(MOST, ped, false), vh.native(HP, ped)
  T.later(function() vh.native(SETMOST, ped, most) vh.native(SETHP, ped, hp, nil, false, false) end)
  cfg.weak = true
  T.choose("Test", "Hungry only (10 %)") tick()
  local wanted = math.floor(most * .9 + .5)
  -- either the game takes the lower maximum, or the part holds the health there
  local how = T.till(4000, function() return vh.native(MOST, ped, false) == wanted and "the maximum" or vh.native(HP, ped) <= wanted and "held health" end)
  local now = vh.native(MOST, ped, false)
  T.game("10 % less", how, string.format("maximum %s -> %s, health %s, by %s", most, now, vh.native(HP, ped), how or "nothing"))
  T.choose("Test", "Off: the real bars") tick()
  now = vh.native(MOST, ped, false)
  T.ok("as before", now == most, most .. " -> " .. now)
end)

T.case("switched off in the middle, and after a crash", function()
  T.later(function() if not runs() then turn(true) end end)
  begin()
  bars = {food = .1, drink = .9, rest = .9}
  hours(5)
  T.ok("weakened, hydrated, rested", life.most == 180 and active("Hydrated") and active("Well rested"), T.says("Active"))
  T.mark()
  turn(false)
  T.switch("off: stamina", USE, 1, 1) T.switch("off: breath", BREATH, 1, 1)
  T.ok("off: maximum health", life.most == 200, life.most)
  T.ok("nothing kept for a repair", vh.store.get(ID .. ".max") == nil)
  vh.store.set(ID .. ".max", {base = 200, set = 180})        -- the game ended while you were weakened
  life.most = 180
  vh.store.set(ID .. ".hungry", nil)
  turn(true) tick()
  T.ok("the next start repairs it", life.most == 200 and vh.store.get(ID .. ".max") == nil, life.most)
  turn(false)
  vh.store.set(ID .. ".max", {base = 200, set = 180})
  life.most = 175                                            -- another body by now: not ours
  turn(true) tick()
  T.ok("but only its own value", life.most == 175 and vh.store.get(ID .. ".max") == nil, life.most)
  life.most = 200
end)

T.case("a new body", function()
  begin()
  bars.food = .1 hours(5)
  T.ok("weakened", life.most == 180, life.most)
  life.most, life.hp = 200, 200                              -- the game made a new one
  T.emit("player_spawned", {}) T.wait(150) tick()
  T.ok("still hungry: weakened again, from its own maximum", life.most == 180 and T.need("base") == 200, life.most .. " of " .. tostring(T.need("base")))
end)

T.case("the other one is played: the one you leave gets back what was taken", function()
  begin()
  bars.food = .1 hours(5)
  T.ok("weakened", life.most == 180, life.most)
  local first, other, most, back = me(), "the other one", 200, {}      -- the pretended second body: every native about it is answered here
  local real = T.need("n") T.later(function() T.set("body_", nil) T.set("n", real) end)      -- the pretended body first: the game does not know it
  T.set("n", function(name, ...)
    local e, v = ...
    if name == "PLAYER::PLAYER_PED_ID" then return other end
    if e == other then
      if name == MOST or name == HP then return most elseif name == SETMOST then most = v return end
      return name == "ENTITY::DOES_ENTITY_EXIST"
    end
    if e == first and (name == HEAL or name == USE or name == BREATH) then back[name] = v end
    return real(name, ...)
  end)
  T.fakeVh("model_key", function() return 0xBEEF end)
  bars.food = .6
  T.emit("player_spawned", {}) T.wait(150)
  T.ok("the one you left has the whole health again", life.most == 200, life.most)
  tick()
  T.ok("and the one you play starts from their own", T.get("base") == nil and most == 200, tostring(T.get("base")) .. ", " .. most)
end)

T.case("hungry for days, two people, a mission", function()
  begin()
  bars.food = .1 hours(6)
  local key for k in pairs(T.need("hungry")) do key = k end
  T.ok("five hours are written down", key ~= nil and vh.store.get(ID .. ".hungry")[key] >= 5 and life.most == 180, vh.json.encode(vh.store.get(ID .. ".hungry") or {}))
  T.fakeVh("mission", function() return life.story end) life.story = true T.mark() tick() T.ok("in a mission your health is whole", life.most == 200 and not active("Weakened"), life.most)
  body({cold = 5, breath = 1.3, recover = .8}) T.ok("and your breath, too", T.called(USE) + T.called(BREATH) == 0 and not active("A cold"), T.effects())
  life.story = false body({cold = 0}) T.ok("afterwards it counts again", life.most == 180 and active("Weakened"), life.most)
  T.fakeVh("model_key", function(e) return life.other and 0xABC or 0x111 end) tick()
  life.other = true T.set("body_", nil) tick() T.ok("somebody else has eaten", T.need("weakStep") == 0 and T.get("hungryHours") < 1, tostring(T.get("hungryHours")))
end)

T.case("beside the real Needs", function()
  local cfg = T.keep(T.need("cfg"))
  cfg.good = true
  T.part("needs")
  local values = T.keep(T.need("values", "=needs"))
  values.food, values.drink, values.rest = .95, .95, .95
  T.wait(2500)
  T.ok("its bars arrive", T.says("Bars seen"):find("food 9", 1, true) ~= nil, T.says("Bars seen"))
  T.ok("and count", active("Well fed") and active("Hydrated") and active("Well rested"), T.says("Active"))
  T.switch("healing", HEAL, 1.25, 1, .001)
end)

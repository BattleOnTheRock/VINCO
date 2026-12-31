-- Needs: hunger, thirst and tiredness, counted with the game's clock and by what you do, shown in the menu's "Mod
-- meters" widget. Four levels of strictness: Display only, Gentle, Realistic, Deadly.
--   the values          the mod's own: the game has no native for hunger or thirst, and keeps its own tiredness inside
--                       its story scripts where a mod can't read it. Kept per character in vh.store.
--   eating and drinking TASK::GET_ITEM_INTERACTION_ITEM_ID says which item you use; as a second way the count of the
--                       known food items in your bag goes down (_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID)
--   sleeping            Home and sleep tells this one (event "slept"); a bed: the clock jumps on 4 to 14 hours
--                       while the screen is dark
--   what you feel       _SET_STAMINA_DEPLETION / RECHARGE_MULTIPLIER, _SET_HEALTH_RECHARGE_MULTIPLIER, SET_PED_MAX_MOVE_
--                       BLEND_RATIO, _SET_PED_DRUNKNESS (swaying), the health itself; eyes closing: vh.dim
--   weather and cold    rain (MISC::GET_RAIN_LEVEL) or a swim makes you wet, wet and cold for long brings a cold: tired and
--                       short of breath for up to two days; sleep, food, medicine or a clinic shorten it
--   fitness             0 to 100: sprinting and swimming raise it slowly, doing nothing lowers it; stamina lasts up to
--                       20 % longer. Event "body" {fit, cold, on} tells other mods; Status effects sets its share itself.
--   nerves              0 to 1: shots, wounds and the police fray them, calm time, sleep, a drive at an easy pace and friends
--                       (event "calm" {by}) settle them. Frayed: sleep gives less rest
--   looks               dirt (sweat, days) and blood (your wounds): washed off by a swim, a shower at home or a paid one.
--                       Blood also fades by itself: from full to none in two days of the clock, asleep or awake.
--                       In "body" as look (0 to 100) and blood; Street life and Police Supremacy react to it. The dirt the
--                       game itself put on you counts too (read in the game on 2026-12-22: 0.06 to 1.06)
--   alcohol             beer, wine and spirits from your bag, a round with a friend: 0 to 1, about seven hours of the clock
--                       from full to sober, faster in your sleep. PED::_SET_PED_DRUNKNESS makes you walk like it (confirmed
--                       in the game on 2026-12-22: 0.6 reads back as drunk, level 2). It calms the nerves and makes thirsty;
--                       much of it at bedtime is a headache in the morning. "body" tells it as drunk. This part is the one
--                       owner of that walk while it runs: tiredness and a concussion (Injuries) go through it
--   more                more.lua: what a meal does for hours, coffee, the rhythm of sleep, cooking, a delivery, heat, training, a
--                       bad stomach, and two habits that are off
--   the end             collapse.lua: a bar that stays empty lays you down (Realistic), or kills you (Deadly: with Bleeding out you go
--                       down there first, event "go_down")
-- Everything is put back when you switch the mod off. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS >
-- Library. In testing.

local MODES = {"Display only", "Gentle", "Realistic", "Deadly"}
local LOW, BAD = 0.35, 0.15
local FULL_MINUTES = {food = 2880, drink = 2160, rest = 2880}   -- game minutes from full to empty at rest
local NEEDS = {"food", "drink", "rest"}
local LABEL = {food = "Hunger", drink = "Thirst", rest = "Rest"}
local ICON = {food = "food", drink = "drink", rest = "sleep"}
-- What the game's food and drink gives: the item's id -> {food, drink, rest}, shares of a full bar. The values are ours. ALCOHOL: 1 is as drunk as it gets.
local ITEMS, ALCOHOL = {}, {}
for _, g in ipairs({
  -- meals
  {{0.5, 0.03, 0.02, "meal"}, nil, {0x084E4017, 0xCFA0513A, 0x5CFD3336}},
  -- something warm or filling in the hand
  {{0.35, 0, 0, "fast"}, nil, {0xEF98FD0E, 0x835296DD, 0x342C6FB4, 0xB34B51F9}},
  -- raw meat: only if nothing else is there
  {{0.2, 0, 0, "raw"}, nil, {0xF4FB87A5}},
  -- small bites and bars
  {{0.18, 0, 0.02, "snack"}, nil, {0xB8399391, 0x9ACF60DC, 0x9323DAC4, 0x306775F6, 0x36E74621, 0x2BEDA44A, 0xFB46C2FD, 0x71368DCF, 0x8C89F165}},
  -- fruit
  {{0.12, 0.08, 0, "snack"}, nil, {0xF7680B7A, 0x24EF3D35}},
  -- crisps and sweets: they fill a little and make thirsty
  {{0.12, -0.04, 0, "snack"}, nil, {0x590FF684, 0x016F1802, 0xC2AF49A0, 0xF3B3957B, 0x1BFBEE46, 0xE4679774}},
  -- sauce and coffee powder
  {{0.02, -0.02, 0}, nil, {0xA73AAF14, 0xD36B5C2B}},
  -- water
  {{0, 0.5, 0}, nil, {0x69BC5388}},
  -- sodas
  {{0.03, 0.35, 0.03}, nil, {0x40E3C482, 0x74D97430, 0xAA685F49, 0x140FB29A, 0x65F8D66F, 0xC16EC68A, 0x3F9C09B6}},
  -- an energy drink
  {{0.03, 0.3, 0.12}, nil, {0xF1141769}},
  -- smoothies and shakes
  {{0.18, 0.3, 0.02}, nil, {0x24E8FFC5, 0xB6332257, 0x258B0101, 0x559C7B9F}},
  -- coffee
  {{0, 0.15, 0.18, "coffee"}, nil, {0xB1162090, 0x08C43C79, 0x422829A1, 0x980A7E5E, 0xEB2F2D22, 0xF6F998E4}},
  -- beer; a six-pack counts as the one you drink
  {{0.03, 0.2, -0.02}, 0.12, {0x9A004546, 0xE7DB948F, 0xA3E67035, 0xA8B4C17A, 0x1B91FBFB, 0x1B00D542, 0xAEF4A2D2, 0x367DE062, 0x0C6E5DB4, 0x644970A6,
    0x5377EBC6, 0x6CE9804C, 0xF6267653, 0xA97B9828, 0xBD76596E}},
  -- wine and champagne
  {{0, 0.1, -0.03}, 0.18, {0xC6D70677, 0xB04826AD, 0x4C3A3065, 0x507F402D, 0xDD0AC33A, 0x2E232A99}},
  -- whiskey
  {{0, 0.03, -0.05}, 0.3, {0x2A91A3B2}},
}) do
  for _, id in ipairs(g[3]) do ITEMS[id], ALCOHOL[id] = g[1], g[2] end
end
local ORDER = {}
for id in pairs(ITEMS) do ORDER[#ORDER + 1] = id end
table.sort(ORDER)

local cfg = vh.store.get("cfg", {mode = 3, pace = 2, pause = true})     -- Realistic: Gentle had next to no consequences (the user on 2026-12-26)
cfg.use = type(cfg.use) == "table" and cfg.use or {food = true, drink = true, rest = true}
cfg.speed = tonumber(cfg.speed) or ({50, 100, 200})[cfg.pace] or 100     -- per cent; replaces the three paces
cfg.warn = cfg.warn ~= false
cfg.missions = cfg.missions ~= false                        -- a mission of the game: nothing runs down and nothing is taken
cfg.show = cfg.show ~= false                                -- you eat and drink where you stand
cfg.cold = cfg.cold ~= false
cfg.clothes = cfg.clothes ~= false                          -- what you wear counts for wet, cold and heat (vh.outfit)
cfg.fit = cfg.fit ~= false
cfg.nerves = cfg.nerves ~= false
cfg.looks = cfg.looks ~= false
cfg.alcohol = cfg.alcohol ~= false
cfg.heat = cfg.heat ~= false
cfg.stomach = cfg.stomach ~= false
cfg.train = cfg.train ~= false
cfg.smoke = cfg.smoke == true                               -- two habits, off until the player wants them
cfg.wine = cfg.wine == true
cfg.game = cfg.game == true                                 -- in testing: ask the game about cold weather and dirt
local who, values                       -- the character you play (its model key as text) and its three values
local lastClock, lastTick, nextTick, nextSave, nextLook = nil, 0, 0, 0, 0
local counts, countAt, countPed = {}, 1, nil
local usedItem, usedAt = nil, 0
local darkUntil, warned, felt = 0, {}, {}
local nextBlink, nextLoss, lossRest, swaying, slow = 0, 0, 0, 0, false      -- swaying: the drunkness this part set
local buying = false
local dizzyAt, legAt, drunkTold, dizzySway = -99999, -99999, 0, 0.35      -- from Injuries (event "wounds"); how drunk you were last told
local S, X, W                            -- stage.lua, more.lua and collapse.lua, further down

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
-- The part Bleeding out: you go down at its floor instead of dying. So no health is taken below that, and what is taken is told: it is no hit.
local downAt, downFloor, isDown = -99999, 0, false
local saveMe = false                              -- you went down from hunger or thirst: whoever gets you up gives you something
vh.on("bleeding_out", function(_, v)
  if type(v) == "table" then downAt, downFloor, isDown = vh.ticks(), v.guard and tonumber(v.floor) or 0, v.down == true end
  if saveMe and isDown then saveMe = "down" elseif saveMe == "down" then
    saveMe = false
    if values and n("ENTITY::IS_ENTITY_DEAD", me()) ~= true then values.food, values.drink = math.max(values.food, 0.25), math.max(values.drink, 0.25) end
  end
end)
local function lowest() return vh.ticks() - downAt < 3000 and downFloor or 0 end
local function took(by) if by > 0 and lowest() > 0 then vh.emit("health_taken", {by = by}) end end
local modeAt = -99999                            -- a mode with rules of its own runs (Outbreak): nothing of yours runs down meanwhile
vh.on("mode_on", function(_, v) if type(v) == "table" then modeAt = v.on == true and vh.ticks() or -99999 end end)
local function inMode() return vh.ticks() - modeAt < 10000 end      -- said every three seconds; a mod that ended in the middle says no end
local function story() return inMode() or cfg.missions and vh.has("mission") and vh.mission() == true end
local function lies() return isDown and vh.ticks() - downAt < 3000 end      -- on the ground: nothing of this goes on meanwhile
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function save() if who then vh.store.set("who_" .. who, values) end end
local kept                                        -- what the half-minute save wrote last, as text: the store is a file, and bars that stand still need no new one
local function keepSafe()
  if not who then return end
  local now = who .. vh.json.encode(values)
  if now == kept then return end
  kept = now
  save()
end
local function clock()  -- minutes; the day of the month only tells one midnight from the next
  return n("CLOCK::GET_CLOCK_DAY_OF_MONTH") * 1440 + n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
end
local function show()
  if not values then return end
  for _, k in ipairs(NEEDS) do
    if cfg.use[k] and not inMode() then vh.meter(k, LABEL[k], clamp(values[k], 0, 1), ICON[k]) else vh.meter(k, nil) end
  end
end
local function warn(text) vh.note{kind = "alarm", title = "Your body", text = text} end
-- In testing (cfg.game), named after what the program of build 1.0.2.1 does: MISC::_0x40221393C9671267 and
-- _0x95870E1A0ED5FA36 say whether the weather's temperature is under or over zero on the game's own scale ("is cold",
-- "is warm"; the scripts pick their lines about the weather by them), PED::_0xE9FD50E9639E69CC is how dirty the game
-- has made your character (0 to 1 and more; the scripts test > 0.5; CLEAR_PED_ENV_DIRT empties it).
local TEMP_COLD, TEMP_WARM, DIRT_READ = "MISC::_0x40221393C9671267", "MISC::_0x95870E1A0ED5FA36", "PED::_0xE9FD50E9639E69CC"
local function ask(name, ...) local ok, v = pcall(n, name, ...); if ok then return v end end
local gameTold = {}
local function gameSaid(key, text) if not gameTold[key] then gameTold[key] = true; vh.log("needs: " .. text) end end

-- ---------------------------------------------------------------------------------------------------- the values
local function give(food, drink, rest, text)
  if not values then return end
  values.food = clamp(values.food + food, 0, 1)
  values.drink = clamp(values.drink + drink, 0, 1)
  values.rest = clamp(values.rest + rest, 0, 1)
  for _, k in ipairs(NEEDS) do if values[k] > LOW then warned[k] = nil end end
  save()
  show()
  if text then vh.notify(text) end
end
local STAGE = {"You feel the alcohol", "You are drunk: leave the car where it is", "You are very drunk"}
local function drink(share)
  if not share or share <= 0 or not values or not cfg.alcohol then return end
  values.drunk = clamp(values.drunk + share, 0, 1)
  values.stress = clamp(values.stress - share * 0.5, 0, 1)
  local s = values.drunk >= 0.7 and 3 or values.drunk >= 0.4 and 2 or values.drunk >= 0.2 and 1 or 0
  if s > drunkTold and cfg.warn then warn(STAGE[s]) end
  drunkTold = math.max(s, drunkTold)
  X.took("wine", share * 0.6)
  vh.log(string.format("needs: alcohol %.2f", values.drunk))
  save()
end
local function atItem(kind, id)                             -- what it does for the next hours
  if kind == "coffee" then X.coffee() elseif kind == "raw" then X.bad("raw meat") elseif kind then X.ate(kind, id) end
end
local function useItem(id, how)
  local v = ITEMS[id & 0xFFFFFFFF]
  if not v then return end
  local now = vh.ticks()
  if usedItem == id and now - usedAt < 20000 then return end  -- seen both ways: counted once
  usedItem, usedAt = id, now
  vh.log(string.format("item 0x%08X used (%s)", id & 0xFFFFFFFF, how))
  give(v[1], v[2], v[3])
  atItem(v[4], id)
  X.drank(math.max(0, v[2]))
  drink(ALCOHOL[id & 0xFFFFFFFF])
end
local function fadeBlood(minutes)                           -- of the clock: two days from full to none, so that nobody stays bloody for ever
  if values.blood <= 0 then return end
  values.blood = clamp(values.blood - minutes / 2880, 0, 1)
  local ped = values.blood <= 0 and n("PLAYER::PLAYER_PED_ID")
  if ped then n("PED::CLEAR_PED_BLOOD_DAMAGE", ped) end      -- none left: off your clothes as well
end
local function sleptHours(hours)
  hours = clamp(tonumber(hours) or 0, 0, 24)
  if hours < 1 then return end
  if not values then return end
  local p = cfg.speed / 100
  local calm = cfg.nerves and values.stress >= 0.6 and 0.75 or 1       -- a restless night
  give(-hours * 60 / FULL_MINUTES.food * 0.5 * p, -hours * 60 / FULL_MINUTES.drink * 0.5 * p, hours / 7 * calm,
       calm < 1 and "Needs: you slept badly, your nerves are frayed" or values.rest < 0.95 and "Needs: you feel rested" or nil)
  values.stress = clamp(values.stress - hours / 10, 0, 1)
  if values.drunk >= 0.5 and hours >= 3 then       -- the morning after
    values.drink, values.stress = clamp(values.drink - 0.25, 0, 1), clamp(values.stress + 0.2, 0, 1)
    vh.notify("Needs: your head hurts. Drink some water")
  end
  fadeBlood(hours * 60)
  values.drunk = clamp(values.drunk - hours / 5, 0, 1)
  if values.drunk < 0.2 then drunkTold = 0 end
  X.slept(hours)
  lastClock = nil
end
-- A save from before, whose values nobody wrote down: those of now are from another time, and somebody who starved since starts there with
-- empty bars (the user on 2026-12-26, after days of tests in which nobody ate). So at least half of each. A save that is known brings its own.
local early = false
local function lift()
  if not early or not values then return end
  early = false
  for _, k in ipairs(NEEDS) do values[k] = math.max(values[k], 0.5) end
  warned, lastClock = {}, nil
  save()
  vh.log("an older save without values of its own: hunger, thirst and rest start at half at least")
end
vh.on("save_loaded", function(_, v)
  early = type(v) == "table" and v.matched == false and v.older == true
  lift()
end)
local function load(ped)
  local key = string.format("%X", vh.model_key(ped))
  if key == who then return end
  save()
  who = key
  local v = vh.store.get("who_" .. who, nil)
  values = type(v) == "table" and {food = tonumber(v.food) or .8, drink = tonumber(v.drink) or .8, rest = tonumber(v.rest) or .8}
    or {food = .8, drink = .8, rest = .8}
  local b = type(v) == "table" and v or {}
  values.wet, values.chill = 0, clamp(tonumber(b.chill) or 0, 0, 1)
  values.cold, values.fit = clamp(tonumber(b.cold) or 0, 0, 48), clamp(tonumber(b.fit) or 30, 0, 100)
  values.stress, values.dirt, values.blood = clamp(tonumber(b.stress) or 0, 0, 1), clamp(tonumber(b.dirt) or 0, 0, 1), clamp(tonumber(b.blood) or 0, 0, 1)
  values.drunk, drunkTold = clamp(tonumber(b.drunk) or 0, 0, 1), 0
  values.x = type(b.x) == "table" and b.x or {}  -- more.lua's own
  counts, countAt, warned, lastClock = {}, 1, {}, nil
  felt, swaying, slow = {}, 0, false              -- the other lead has a body of their own: set again what counts
  lift()
  if cfg.rev ~= 2 then                             -- the first time with consequences: bars that stood on zero for days do not lay you down at once
    cfg.rev = 2
    vh.store.set("cfg", cfg)
    for _, k in ipairs(NEEDS) do values[k] = math.max(values[k], 0.5) end
  end
  show()
end

-- ---------------------------------------------------------------------------------------------------- what you feel
local function set(name, ped, value)  -- only when it changes: other mods and rows use the same values
  if felt[name] == value or (felt[name] == nil and value == 1.0) then return end
  n(name, ped, value)
  felt[name] = value ~= 1.0 and value or nil
end
local feltOn                                      -- the body all of this stands on
local function relax(ped)
  ped = ped or me()
  if ped then
    for name in pairs(felt) do n(name, ped, 1.0) end
    if swaying > 0 then n("PED::_SET_PED_DRUNKNESS", ped, false, 0.0) end
    if slow then n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", ped, 3.0) end
    X.back(ped)
  end
  felt, swaying, slow = {}, 0, false
end
-- Another body than the one our values stand on (the other of the two is played, or the game made a new one): the one you left gets the
-- game's values back. Without this the other one kept an empty stomach's breath, the sway and the slow walk for good.
local function sameBody(ped)
  if feltOn and feltOn ~= ped then
    if n("ENTITY::DOES_ENTITY_EXIST", feltOn) == true then relax(feltOn) else felt, swaying, slow = {}, 0, false end
  end
  feltOn = ped
end
-- How you walk: the strongest of alcohol, no sleep at all and a concussion. The game has one value for it, so one part sets it.
-- What the game itself made of you (a drink in a mission) is left alone when it is more.
local function walk(ped, want)
  want = math.floor(want * 20 + 0.5) / 20
  if want == swaying then return end
  if swaying == 0 then
    local has = ask("PED::_GET_PED_DRUNKNESS", ped)
    if type(has) == "number" and has >= want then return end
  end
  n("PED::_SET_PED_DRUNKNESS", ped, want > 0, want)
  swaying = want
end
local STAGES = {
  food = {"You are getting hungry", "You are very hungry: your wounds no longer heal", "You are starving"},
  drink = {"You are getting thirsty", "You are very thirsty: you run out of breath quickly", "You are dying of thirst"},
  rest = {"You are getting tired", "You are very tired: your eyes keep closing", "You can hardly stand: sleep now"},
}
local function stage(v) return v <= 0 and 3 or v <= BAD and 2 or v <= LOW and 1 or 0 end
local blink = false                               -- the eyes are closed for a moment
local USE_BY, BACK_BY = {[0] = 1.0, 1.4, 2.0, 2.5}, {[0] = 1.0, 0.7, 0.4, 0.25}      -- your breath by the step of thirst, and how it comes back by the step of tiredness
local function feel(ped, now)
  local f, d, r = stage(values.food), stage(values.drink), stage(values.rest)
  for k, s in pairs({food = f, drink = d, rest = r}) do
    if s > (warned[k] or 0) then
      warned[k] = s
      local extra = s == 3 and k ~= "rest" and (cfg.mode == 4 and " - it will kill you" or cfg.mode == 3 and " - you will pass out") or ""
      if cfg.warn then warn(STAGES[k][s] .. extra) end
    end
  end
  local concussed = now - dizzyAt < 15000 and dizzySway or 0
  X.strong(ped, now)
  if cfg.mode == 1 then return walk(ped, concussed) end
  if story() then                                -- a mission of the game: its own values, whatever the bars, the cold, a glass or a bad stomach say
    for name in pairs(felt) do n(name, ped, 1.0) end
    if next(felt) then felt = {} end
    if slow then n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", ped, 3.0) slow = false end
    return walk(ped, 0)                          -- only what this part made of your walk; what the mission did to it is left alone
  end
  local hard = cfg.mode >= 3
  -- While a bar is fine and Status effects runs, that part sets breath and recovery (its good effects, with fitness and the cold in them).
  local other = vh.better and vh.better.running and vh.better.running("effects") or false
  local fit = cfg.fit and not (other and d == 0) and 1 - math.floor(math.floor(values.fit + .5) / 25) * 0.05 or 1.0
  local cold = cfg.cold and values.cold > 0 and not (other and r == 0 and d < 2) and 0.7 or 1.0
  -- what more.lua knows (training, a full stomach, a bad one) goes the same two ways
  local breath, recover = not (other and d == 0) and X.breath() or 1, not (other and r == 0 and d < 2) and X.recover() or 1
  -- healing: hunger; breath: thirst; recovery: tiredness. Gentle stops one step earlier.
  local cap = story() and 0 or hard and 3 or 1             -- in a mission no bar slows you down
  local fs, ds, rs = math.min(f, cap), math.min(d, cap), math.min(r, cap)
  set("PED::_SET_HEALTH_RECHARGE_MULTIPLIER", ped, ({[0] = 1.0, 0.5, 0.0, 0.0})[fs])
  set("PED::_SET_STAMINA_DEPLETION_MULTIPLIER", ped, USE_BY[ds] * fit * breath)
  set("PED::_SET_STAMINA_RECHARGE_MULTIPLIER", ped, BACK_BY[math.max(rs, ds - 1, 0)] * cold * recover)
  slow = hard and cap > 0 and (rs >= 3 or fs >= 3)
  local sway = hard and rs >= 3 and n("PED::IS_PED_ON_FOOT", ped) and 0.35 or 0
  local glass = cfg.alcohol and values.drunk >= 0.2 and values.drunk * 0.9 or 0
  walk(ped, math.max(sway, glass, concussed, X.sway()))
  -- the eyes close for a moment: rarely when very tired, often when empty; never in a fight or while wanted
  if hard and rs >= 2 and now >= nextBlink and not story() and not W.busy() then
    nextBlink = now + (rs >= 3 and math.random(18, 30) or math.random(45, 80)) * 1000
    if n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) == 0 and not lies() then
      vh.after(0, function() blink = true; vh.dim(0.85, 350); vh.wait(rs >= 3 and 900 or 500); vh.dim(0, 450); blink = false end)
    end
  end
  -- empty food or water costs health: about 1 % in 4 s (thirst) or 8 s (hunger). Realistic stops at a quarter.
  if hard and (f == 3 or d == 3) and now >= nextLoss and not story() and not W.busy() then
    nextLoss = now + (d == 3 and 4000 or 8000)
    local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
    local health = n("ENTITY::GET_ENTITY_HEALTH", ped)
    local floor = math.max(cfg.mode == 4 and 0 or math.floor(max * 0.25), lowest())
    if health > floor and not lies() then
      local to = math.max(floor, health - math.max(1, math.floor(max / 100 + 0.5)))
      n("ENTITY::SET_ENTITY_HEALTH", ped, to, nil, false, false)
      took(health - to)
    elseif cfg.mode == 4 and lowest() > 0 and not lies() then      -- Bleeding out keeps you at its floor: that is where you go down
      nextLoss = now + 5000
      saveMe = true
      vh.emit("go_down", {from = "needs", why = d == 3 and "thirst" or "hunger"})
    end
  end
end

-- ---------------------------------------------------------------------------------------------------- wet, cold and fit
local COLD_HOURS = 48                                      -- of the game's clock
local shivered, wetNow, nextBody = false, "dry", 0
local warmth, jacket = nil, false                          -- of your clothes, 0 to 1; nil: not used or not readable
local dressed                                              -- the last word of the log about them
local function lookAtClothes(ped)
  local o = cfg.clothes and vh.outfit and vh.outfit(ped) or nil
  warmth, jacket = nil, false
  if not o or (o.pieces or 0) < 1 then return end
  warmth, jacket = clamp(tonumber(o.warm) or 0.4, 0, 1), o.jacket == true
  local word = string.format("needs: clothes %.2f warm, %d pieces (%d known)%s", warmth, o.pieces, o.known or 0, jacket and ", a jacket" or "")
  if word ~= dressed then dressed = word; vh.log(word) end
end
local function dressWord()
  return not warmth and "" or warmth >= 0.6 and ", warm clothes" or warmth < 0.25 and ", light clothes" or ""
end
local function catchCold(why)
  if values.cold > 0 then return end
  values.cold, values.chill = COLD_HOURS, 0
  vh.log("needs: a cold (" .. why .. ")")
  if cfg.warn then warn("You caught a cold: tired and short of breath. Sleep, food and medicine help") end
  save()
end
local function cure(hours, text)
  if not values or values.cold <= 0 then return false end
  values.cold = math.max(0, values.cold - hours)
  if values.cold <= 0 then vh.notify("Your cold is gone") elseif text then vh.notify(text) end
  save()
  return true
end
local function body(ped, passed, hour)                     -- passed: game minutes, 1 to 30
  local riding = n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
  riding = riding and riding ~= 0
  local bike = riding and n("PED::IS_PED_ON_ANY_BIKE", ped)
  local swim = n("PED::IS_PED_SWIMMING", ped)
  lookAtClothes(ped)
  if cfg.cold then
    local rain = tonumber(n("MISC::GET_RAIN_LEVEL")) or 0
    local roof = riding and not bike or (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0
    local rained = rain > 0.15 and not roof
    if swim then values.wet = 1
    elseif rained then values.wet = clamp(values.wet + passed / (jacket and 75 or 45) * math.min(1, rain + 0.3), 0, 1)   -- a jacket keeps the rain off for longer
    else values.wet = clamp(values.wet - passed / (roof and 40 or 90), 0, 1) end
    wetNow = values.wet >= 0.6 and "soaked" or values.wet >= 0.2 and "wet" or "dry"
    local thin = warmth and clamp(1.4 - warmth, 0.5, 1.4) or 1  -- T-shirt, trousers and shoes: 1; a warm jacket over them: about 0.6
    -- three hours soaked in the day bring a cold, two in the night; swimming alone does not, the drying in the night can
    if values.wet >= 0.4 and not swim then
      local worse = ((hour >= 21 or hour < 7) and 1.5 or 1) * ((values.rest <= LOW or values.food <= LOW) and 1.5 or 1) * thin
      if cfg.game then                                      -- the game's own weather: cold days chill faster, warm ones slower
        local coldDay, warmDay = ask(TEMP_COLD) == true, ask(TEMP_WARM) == true
        worse = worse * (coldDay and 1.5 or warmDay and 0.6 or 1)
        gameSaid("temp" .. tostring(coldDay) .. tostring(warmDay), "the game says the weather is " .. (coldDay and "cold" or warmDay and "warm" or "neither cold nor warm") .. ": wet clothes chill you x" .. (coldDay and 1.5 or warmDay and 0.6 or 1))
      end
      values.chill = clamp(values.chill + passed / 180 * worse, 0, 1)
    elseif cfg.game and warmth and warmth < 0.25 and not roof and not swim and ask(TEMP_COLD) == true then
      values.chill = math.max(values.chill, clamp(values.chill + passed / 360, 0, 0.7))   -- dry in light clothes on a cold day: you freeze, but it is no cold yet
    else
      values.chill = clamp(values.chill - passed / 120, 0, 1)
    end
    if values.chill >= 0.5 and not shivered and values.cold <= 0 then
      shivered = true
      if cfg.warn then warn(values.wet >= 0.4 and "You are wet and freezing: find a roof" or "You are freezing: put something warm on") end
    elseif values.chill < 0.2 then shivered = false end
    if values.chill >= 1 then catchCold("wet for too long") end
    if values.cold > 0 then
      values.cold = math.max(0, values.cold - passed / 60 * ((values.food > 0.5 and values.drink > 0.5) and 1.5 or 1))
      if values.cold <= 0 then vh.notify("Your cold is gone"); save() end
    end
  else values.wet, values.chill, values.cold = 0, 0, 0 end
  if cfg.fit then
    local work = swim and 0.09 or n("TASK::IS_PED_SPRINTING", ped) and 0.06 or 0
    values.fit = clamp(values.fit + work * passed * (1.2 - values.fit / 100) - passed / 1440 * 2, 0, 100)
  end
end
local function look() return cfg.looks and math.floor(100 * (1 - clamp(values.dirt * 0.6 + values.blood * 0.8 + values.wet * 0.15, 0, 1)) + .5) or 100 end
local function tellBody()
  local b = {fit = cfg.fit and math.floor(values.fit + .5) or 0, cold = cfg.cold and math.ceil(values.cold) or 0, on = cfg.mode > 1,
                   drunk = cfg.alcohol and math.floor(values.drunk * 100 + .5) or 0,
                   stress = cfg.nerves and math.floor(values.stress * 100 + .5) or 0, look = look(), blood = cfg.looks and math.floor(values.blood * 100 + .5) or 0,
                   wet = cfg.cold and math.floor(values.wet * 100 + .5) or nil, dirt = cfg.looks and math.floor(values.dirt * 100 + .5) or nil,   -- wet, dirt, chill: for Body feedback
                   chill = cfg.cold and math.floor(values.chill * 100 + .5) or nil}
  X.tell(b)
  vh.emit("body", b)
end

-- ---------------------------------------------------------------------------------------------------- nerves and looks
local view = vh.has("read_file") and vh.read_file("sway.lua")      -- the view sways while you aim
view = view and _ENV.load(view, "=sway")()(vh) or {ask = function() end, frame = function() end, stop = function() end}
local lastHealth, lastPedSeen, nerveTold, nextTremble, nextNerves = nil, nil, 0, 0, 0
local shot = false                                          -- looked at four times a second: a shot is short
local function calm(by)                                     -- by: 0 to 1, negative frays them
  if not values or not cfg.nerves then return end
  values.stress = clamp(values.stress - by, 0, 1)
  if values.stress < 0.45 then nerveTold = 0 end
end
local function washed(text)
  if not values then return end
  values.dirt, values.blood = 0, 0
  local ped = me()
  if ped then n("PED::CLEAR_PED_BLOOD_DAMAGE", ped); n("PED::CLEAR_PED_ENV_DIRT", ped) end
  save()
  if text then vh.notify(text) end
end
local function strain(ped, now)                             -- once a second, in real time: a fight does not wait for the clock
  local health = n("ENTITY::GET_ENTITY_HEALTH", ped)
  local lost = 0
  if lastHealth and ped == lastPedSeen and health < lastHealth then
    lost = (lastHealth - health) / math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false))
  end
  lastHealth, lastPedSeen = health, ped
  if cfg.looks and lost >= 0.05 and not n("PED::IS_PED_SWIMMING", ped) then values.blood = clamp(values.blood + lost * 1.5, 0, 1) end
  if not cfg.nerves then return end
  local wanted = n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped)
  local up = lost * 0.6 + (shot and 0.02 or 0) + math.min(wanted, 5) * 0.0012
  shot = false
  if up > 0 then calm(-up) end
  local s = values.stress >= 0.8 and 2 or values.stress >= 0.55 and 1 or 0
  if s > nerveTold then
    nerveTold = s
    if cfg.warn then warn(s == 2 and "Your hands shake: you need quiet, a bed or company" or "Your nerves are fraying") end
  end
end
local function settle(ped, passed)                          -- game minutes without trouble; what a day does to your looks
  if cfg.nerves and n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) == 0 then
    local riding = n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
    local speed = riding and riding ~= 0 and n("ENTITY::GET_ENTITY_SPEED", riding) or 0
    local inside = (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0
    calm(passed / ((inside or speed > 4 and speed < 22) and 300 or 600) * (values.rest <= LOW and 0.5 or 1))
  end
  if not cfg.looks then values.dirt, values.blood = 0, 0; return end
  if n("PED::IS_PED_SWIMMING", ped) then
    if values.blood > 0 then n("PED::CLEAR_PED_BLOOD_DAMAGE", ped) end
    values.dirt, values.blood = clamp(values.dirt - passed / 10, 0, 1), clamp(values.blood - passed / 5, 0, 1)
  else values.dirt = clamp(values.dirt + passed / 4320 + (n("TASK::IS_PED_SPRINTING", ped) and passed / 900 or 0), 0, 1); fadeBlood(passed) end
  -- mud and dust the game put on you count too. A blood pack adds a whole 1.0 to that reading: what is over 1 is not dirt
  local g = ask(DIRT_READ, ped)
  if type(g) == "number" and g >= 0 and g <= 2 then
    if g >= 1 then g = g - 1 end
    if g > values.dirt + 0.05 then
      gameSaid("dirt", string.format("the game says your character is %.2f dirty, this part had %.2f: the game's value counts", g, values.dirt))
      values.dirt = clamp(g, 0, 1)
    end
  end
end
local function tremble(now)                                 -- frayed nerves: the view sways while you aim
  if now < nextTremble then return end
  nextTremble = now + 250
  -- Body feedback does it when it runs: one owner
  local want = cfg.mode ~= 1 and cfg.nerves and values.stress >= 0.55 and not (vh.better and vh.better.running("body-feel"))
    and n("PLAYER::IS_PLAYER_FREE_AIMING", n("PLAYER::GET_PLAYER_INDEX")) and true or false
  view.ask(want and (values.stress >= 0.8 and 0.8 or 0.4) or 0, 900)
end

-- The other two files. Without them (an incomplete copy) the part runs as it did before them.
do
  local stage, more = _ENV.load(vh.read_file("stage.lua") or "", "=stage"), _ENV.load(vh.read_file("more.lua") or "", "=more")
  stage, more = stage and stage(), more and more()
  S = stage and stage(vh, "needs")
  if S and more then
    X = more(vh, {S = S, cfg = cfg, clamp = clamp, me = me, warn = warn, save = save, give = give, calm = calm, values = function() return values end})
  else
    vh.log("needs: stage.lua or more.lua is missing: no cooking, no training, no delivery")
    local nothing = {word = function() return "-" end, tick = function() return 1, 1, 1 end, breath = function() return 1 end, recover = function() return 1 end, sway = function() return 0 end, KIND = {}}
    X = setmetatable(nothing, {__index = function() return function() end end})
  end
  local last = _ENV.load(vh.read_file("collapse.lua") or "", "=collapse")
  last = S and last and last()
  if last then W = last(vh, {S = S, cfg = cfg, clamp = clamp, me = me, warn = warn, values = function() return values end, moved = function() lastClock = nil save() show() end})
  else W = {tick = function() end, look = function() end, stop = function() end, busy = function() return false end} vh.log("needs: collapse.lua is missing: nobody passes out") end
end

-- ---------------------------------------------------------------------------------------------------- the clock
local function loads(ped)  -- a cutscene, a loading screen or a switch: nothing runs down
  return n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") or n("CAM::IS_SCREEN_FADED_OUT")
end
-- The part Inventory takes what you eat or put down there out of the bag by itself. It says so before ("item_leaves"), so that the count going
-- down is not taken for a meal, and says "item_used" when one was really eaten.
local leaves = {}                                  -- hash -> until when its count means nothing
vh.on("item_leaves", function(_, v)
  local id = type(v) == "table" and math.tointeger(v.hash)
  if id then leaves[id & 0xFFFFFFFF] = vh.ticks() + (v.n == 0 and 6000 or 130000) end
end)
vh.on("item_used", function(_, v)
  local id = type(v) == "table" and math.tointeger(v.hash)
  if id and values then usedItem = nil useItem(id, "in your inventory") end
end)
vh.on("stock_ask", function()                      -- what can be eaten and drunk there
  local t = {}
  for id, v in pairs(ITEMS) do
    local drinks = v[2] > v[1] or ALCOHOL[id] ~= nil
    t[#t + 1] = {hash = id, word = drinks and "Drink" or "Eat", icon = drinks and (id == 0x69BC5388 and "water" or "soda") or v[4] == "snack" and "bar" or "burger"}
  end
  vh.emit("stock", {from = "needs", list = {}, uses = t})
end)
local function lookAtBag(ped)  -- four known items a step, the whole list in about four seconds
  local inv = n("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", ped)
  if not inv or inv == 0 then return end
  if countPed ~= ped then counts, countPed = {}, ped end
  for _ = 1, 4 do
    local id = ORDER[countAt]
    countAt = countAt % #ORDER + 1
    local c = n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", inv, id, false)
    if c and c >= 0 then
      if counts[id] and c == counts[id] - 1 and vh.ticks() > (leaves[id] or 0) then useItem(id, "one less in your bag") end
      counts[id] = c
    end
  end
end

vh.on_frame(function()
  local now = vh.ticks()
  if slow and lastTick > 0 and cfg.mode >= 3 then
    local p = me()
    if p and now - legAt > 15000 and n("PED::IS_PED_ON_FOOT", p) then n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, 2.0) end   -- a hurt leg: Injuries does it
  end
  view.frame(now)
  if now < nextTick then return end
  nextTick = now + 250
  local ped = me()
  if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then lastClock = nil; view.ask(0) return end
  sameBody(ped)
  load(ped)
  local dark = loads(ped)
  if dark then darkUntil = now + 4000 end
  local t = clock()
  local passed = lastClock and t - lastClock or 0
  if passed < -1440 then passed = passed % 1440 end          -- the first of a month
  if lastClock and passed >= 240 and passed <= 840 and now < darkUntil then
    vh.log(string.format("the clock moved %d minutes in the dark: slept", passed))
    sleptHours(passed / 60)
    lastClock = t
    return
  end
  lastClock = t
  if passed < 0 or passed > 30 then passed = 0 end           -- the menu or a mission set the clock
  if dark then return end
  lastTick = now
  -- the item in your hand, by the game's own word
  if n("TASK::IS_PED_RUNNING_TASK_ITEM_INTERACTION", ped, true) then
    local id = n("TASK::GET_ITEM_INTERACTION_ITEM_ID", ped, true)
    if id and id ~= 0 then useItem(id, "in your hand") end
  end
  lookAtBag(ped)
  if passed > 0 and not story() and not (cfg.pause and n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) > 0) then
    local hour = n("CLOCK::GET_CLOCK_HOURS")
    local f, d, r = 1.0, 1.0, 1.0
    if n("TASK::IS_PED_SPRINTING", ped) then f, d, r = 2.0, 3.0, 1.5
    elseif n("PED::IS_PED_SWIMMING", ped) then f, d, r = 2.0, 1.5, 1.5
    elseif n("PED::GET_VEHICLE_PED_IS_USING", ped, false) then f, d, r = 0.8, 0.9, 1.0 end
    if hour >= 11 and hour < 17 and values.wet < 0.2 then d = d * 1.25 end   -- the heat of the day
    if warmth and warmth >= 0.6 and hour >= 10 and hour < 18 and values.wet < 0.2 and n("MISC::GET_RAIN_LEVEL") < 0.15
       and not (cfg.game and ask(TEMP_COLD) == true) then d = d * 1.3 end   -- and a warm jacket in it
    if cfg.cold and values.cold > 0 then d, r = d * 1.2, r * 1.4 end
    if hour >= 23 or hour < 5 then r = r * 1.3 end             -- the night
    if values.drunk > 0 then
      d = d * (1 + values.drunk * 0.6)                          -- alcohol makes thirsty
      values.drunk = cfg.alcohol and clamp(values.drunk - passed / 420, 0, 1) or 0
      if values.drunk < 0.15 then drunkTold = 0 end
    end
    local car = n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
    local xf, xd, xr = X.tick(passed, hour, {sprint = n("TASK::IS_PED_SPRINTING", ped), swim = n("PED::IS_PED_SWIMMING", ped), riding = car and car ~= 0,
      roof = (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) ~= 0, rain = tonumber(n("MISC::GET_RAIN_LEVEL")) or 0, wet = values.wet, warmth = warmth})
    f, d, r = f * xf, d * xd, r * xr
    local p = cfg.speed / 100 * passed
    values.food = clamp(values.food - f * p / FULL_MINUTES.food, 0, 1)
    values.drink = clamp(values.drink - d * p / FULL_MINUTES.drink, 0, 1)
    values.rest = clamp(values.rest - r * p / FULL_MINUTES.rest, 0, 1)
    body(ped, passed, hour)
    settle(ped, passed)
    for _, k in ipairs(NEEDS) do if not cfg.use[k] then values[k] = 1 end end   -- a need you switched off stays full
    if not lies() and not W.busy() then W.tick(p) end
  end
  feel(ped, now)
  if not lies() then W.look(ped, now) end
  shot = shot or n("PED::IS_PED_SHOOTING", ped)
  if now >= nextNerves then nextNerves = now + 1000; strain(ped, now) end
  tremble(now)
  if now >= nextLook then nextLook = now + 1000; show() end
  if now >= nextBody then nextBody = now + 2000; tellBody() end
  if now >= nextSave then nextSave = now + 30000; keepSafe() end
end)

vh.on("slept", function(_, v)
  local t = type(v) == "table" and v or {}
  sleptHours(t.hours)
  if values and (t.place == "home" or t.place == "bed" or t.place == "sofa") then washed() end   -- the shower in the morning
  if not values or not cfg.cold then return end
  if t.place == "rain" and (tonumber(t.hours) or 0) >= 1 then return catchCold("a night in the rain") end
  values.wet, values.chill = 0, 0
  cure(clamp(tonumber(t.hours) or 0, 0, 24) * 2)
end)
vh.on("medicine", function(_, v)                  -- a clinic, the medicine cabinet at home
  local hours = clamp(type(v) == "table" and tonumber(v.cold) or 0, 0, 999)
  cure(hours, "The medicine helps: your cold gets shorter")
  X.cure(hours * 60)                              -- a bad stomach too
end)
vh.on("calm", function(_, v) calm(clamp(type(v) == "table" and tonumber(v.by) or 0, -1, 1)) end)   -- friends, a quiet evening
vh.on("washed", function() washed() end)          -- the shower of Home and sleep
vh.on("day_ask", function(_, v)                   -- the morning report of Home and sleep; peek: only a look at it
  if not values then return end
  local function pct(k) return cfg.use[k] and math.floor(values[k] * 100 + .5) .. " %" or "-" end
  if type(v) == "table" and v.peek then return vh.emit("day_line", {from = "Body", text = "food " .. pct("food") .. ", water " .. pct("drink") .. ", rest " .. pct("rest")}) end
  vh.emit("day_line", {from = "Body", text = string.format("food %s, water %s%s%s", pct("food"), pct("drink"),
    (cfg.fit and ", fitness " .. math.floor(values.fit + .5) or "") .. (cfg.nerves and values.stress >= 0.55 and ", nerves frayed" or ""), (values.cold > 0 and ", a cold for " .. math.ceil(values.cold) .. " h" or "") .. ((values.x and values.x.ill or 0) > 0 and ", a bad stomach" or ""))})
end)
local company = nil               -- who is with you: a meal with somebody is worth more than one alone
vh.on("with", function(_, v)
  if type(v) == "table" and v.kind ~= "pet" and v.kind ~= "crew" and v.kind ~= "fare" then
    company = (tonumber(v.n) or 0) > 0 and (type(v.names) == "table" and type(v.names[1]) == "string" and v.names[1] or "somebody") or company
  end
end)
local function together(food)
  if food < 0.3 then return end
  company = nil
  vh.emit("with_ask", {})                         -- asked now: whoever left without a word is not at the table
  for _ = 1, 4 do vh.wait(150) if company then break end end      -- the answer takes two pictures: with slow ones longer than 150 ms
  if not company then return end
  calm(0.1)
  vh.emit("diary_line", {from = "needs", text = company == "somebody" and "Did not eat alone" or "Ate with " .. company:sub(1, 30)})
end
vh.on("fed", function(_, v)                       -- a meal from another mod (the kitchen of Home and sleep, Friends)
  if type(v) ~= "table" then return end
  local food = clamp(tonumber(v.food) or 0, 0, 1)
  give(food, clamp(tonumber(v.drink) or 0, 0, 1), 0)
  X.ate(X.KIND[v.kind] and v.kind or food >= 0.5 and "meal" or food >= 0.15 and "snack" or "", v.what)
  drink(clamp(tonumber(v.alcohol) or 0, 0, 0.5))
  vh.after(0, function() together(food) end)
end)
-- Straight from the hand, from a shelf or a stall: it never lies in the bag, so it was a meal that filled nobody (2026-12-29). The menu sees it.
local FILLS = {{0.4, 0.05, "meal", "burger", "pizza", "sandwich", "taco", "hot dog", "burrito", "wrap", "chicken", "fries", "noodle"}, {0.05, 0.4, "", "water", "soda", "cola", "juice", "coffee", "tea", "shake", "energy"}}
vh.on("hand_meal", function(_, v)
  if type(v) ~= "table" or not values then return end
  local what = type(v.what) == "string" and v.what or ""
  local f = v.kind == "drink" and FILLS[2] or {0.2, 0.0, "snack"}
  for _, x in ipairs(FILLS) do for i = 4, #x do if what:lower():find(x[i], 1, true) then f = x break end end end
  give(f[1], f[2], 0)
  X.ate(f[3], what ~= "" and what or nil)
  vh.log(string.format("needs: from the hand: %s, food %.2f, drink %.2f", what ~= "" and what or tostring(v.kind), f[1], f[2]))
  vh.after(0, function() together(f[1]) end)
end)
vh.on("wounds", function(_, v)                    -- Injuries: a concussion makes you sway, a hurt leg limps there
  if type(v) ~= "table" then return end
  dizzyAt, dizzySway = v.dizzy == true and vh.ticks() or -99999, clamp(tonumber(v.sway) or 0.35, 0.05, 0.35)
  if v.leg == true then legAt = vh.ticks() end
end)
local died = false
local modeWas = -99999                            -- a death in a mode with rules of its own ends it, and you are as hungry as before
vh.on("mode_on", function(_, v) if type(v) == "table" then modeWas = vh.ticks() end end)
vh.on("player_died", function() died, saveMe = vh.ticks() - modeWas >= 10000, false; W.stop(); if values then relax() end end)
vh.on("player_spawned", function(_, v)
  local why = type(v) == "table" and v.why or nil      -- a save loaded while you lay dead: no hospital has fed you, you are as hungry as in that save
  if why == "load" or why == "switch" then died = false end
  local ped = me()
  if ped then sameBody(ped) end                   -- before what we know is forgotten
  counts, countPed, lastClock, felt, swaying, slow, lastHealth = {}, nil, nil, {}, 0, false, nil
  dizzyAt = -99999
  X.stop() X.reload() W.stop()
  if died and values then  -- the hospital: nobody wakes up starving
    for _, k in ipairs(NEEDS) do values[k] = math.max(values[k], 0.5) end
    values.dirt, values.blood, values.stress, values.drunk = 0, 0, math.min(values.stress, 0.5), 0
    warned = {}
    show()
  end
  died = false
end)
vh.on_stop(function() X.stop(); W.stop(); save(); relax(); view.stop(); if blink then vh.dim(0, 300) end end)      -- switched off while the eyes were closed: they open

-- ---------------------------------------------------------------------------------------------------- page
local function buy(name, price, food, water, rest, alcohol, kind)
  if buying then return vh.notify("Needs: one thing at a time") end
  local ped = me()
  if not ped or not values then return end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) > 0 then return vh.notify("Needs: not while the police are after you") end
  local ok, why = vh.cash_take(price)
  if not ok then return vh.notify("Needs: not paid - " .. tostring(why)) end
  vh.emit("expense", {from = "needs", what = name, sum = price})
  buying = true
  local pose = kind == "meal" and "eat" or "drink"
  if cfg.show and S and not S.car(ped) and S.free() and S.canPose(pose) then
    S.pose(ped, pose)
    vh.after(6000, function() if me() == ped then S.still(ped) end end)
  end
  vh.after(3000, function()
    buying = false
    give(food, water, rest, string.format("Needs: %s, $%d", name, price))
    if water > 0 then X.drank(water) end
    atItem(kind, name)
    drink(alcohol)
  end)
end
local page = vh.page("Needs")
local function percent(k) return function()
  if not cfg.use[k] then return "not used" end
  if not values then return "-" end
  local v = math.floor(values[k] * 100 + .5)
  return v .. " %" .. (values[k] <= BAD and ", very low" or values[k] <= LOW and ", low" or "")
end end
page:section("Status")
page:status("Food", percent("food"))
page:status("Water", percent("drink"))
page:status("Rest", percent("rest"))
page:help("The bars on the screen: HUD > Mod meters.")
page:section("How strict")
local modeRow = page:choice("Strictness", MODES, cfg.mode, function(i)
  relax()
  cfg.mode = i
  vh.store.set("cfg", cfg)
  vh.notify("Needs: " .. MODES[i])
end)
page:help("Gentle: low bars slow healing and breath. Realistic: also slower, tired eyes, health down to a quarter, and you pass out when a bar stays empty. Deadly: empty food or water kills within minutes.")
local speedRow = page:slider("How fast they run down", 25, 400, 25, cfg.speed, function(v) cfg.speed = v; vh.store.set("cfg", cfg) end, "%")
page:help("100 %: food lasts two days of the game's clock, water one and a half, rest two.")
vh.on("rules", function(_, v)                    -- Hardcore's rule book: one step for all parts
  local step = type(v) == "table" and math.tointeger(v.step)
  if not step or step < 1 or step > 4 or type(v.parts) == "table" and v.parts.needs == false then return end
  relax()
  cfg.mode, cfg.speed = ({2, 3, 3, 4})[step], ({75, 100, 150, 150})[step]
  vh.store.set("cfg", cfg)
  if modeRow then page:set(modeRow, cfg.mode) end
  if speedRow then page:set(speedRow, cfg.speed) end
  vh.log("needs: rule book, step " .. step .. ": " .. MODES[cfg.mode] .. ", " .. cfg.speed .. " %")
end)
page:toggle("Pause while the police are after me", cfg.pause, function(v) cfg.pause = v; vh.store.set("cfg", cfg) end)
page:toggle("Pause in missions of the game", cfg.missions, function(v) relax(); cfg.missions = v; vh.store.set("cfg", cfg) end)
page:help("In testing. In a mission nothing runs down, slows you or takes health. Afterwards it goes on where it was.")
page:toggle("Warn me", cfg.warn, function(v) cfg.warn = v; vh.store.set("cfg", cfg) end)
page:section("Which needs")
for _, k in ipairs(NEEDS) do
  page:toggle(({food = "Hunger", drink = "Thirst", rest = "Tiredness"})[k], cfg.use[k], function(v)
    cfg.use[k] = v
    if values and not v then values[k] = 1 end
    vh.store.set("cfg", cfg)
    show()
  end)
end
page:section("Eat, drink, rest")
page:toggle("I eat and drink where I stand", cfg.show, function(v) cfg.show = v; vh.store.set("cfg", cfg) end)
page:help("In testing: what you buy here is eaten or drunk on foot for some seconds. Not seen in the game yet.")
page:action("Buy a meal ($15)", function() buy("a meal", 15, .6, .1, 0, nil, "meal") end)
page:action("Buy a drink ($4)", function() buy("a drink", 4, 0, .5, 0) end)
page:action("Buy a coffee ($5)", function() buy("a coffee", 5, 0, .2, .18, nil, "coffee") end)
page:action("Buy a beer ($6)", function() buy("a beer", 6, .03, .15, -.05, .12) end)
page:action("Fill everything", function() give(1, 1, 1, "Needs: all full") end)
X.eatPage(page)
page:section("Weather and cold")
page:status("Clothes", function() return cfg.cold and wetNow .. dressWord() or "not used" end)
page:status("Cold", function()
  if not cfg.cold then return "not used" end
  if not values then return "-" end
  return values.cold > 0 and math.ceil(values.cold) .. " hours left" or values.chill >= 0.5 and "you are freezing" or "no"
end)
page:toggle("Rain and cold make me ill", cfg.cold, function(v) relax(); cfg.cold = v; vh.store.set("cfg", cfg) end)
page:help("Hours in the rain or in wet clothes bring a cold: you tire faster and get your breath back slowly, for up to two days of the game's clock. A roof, a car, sleep and food help.")
page:toggle("My clothes count (in testing)", cfg.clothes, function(v) cfg.clothes = v; if not v then warmth, jacket = nil, false end; vh.store.set("cfg", cfg) end)
page:help("Warm clothes slow a cold down and a jacket keeps the rain off for longer. Light clothes do the opposite. A thick jacket in the midday heat makes you thirsty.")
page:toggle("Ask the game about cold weather (in testing)", cfg.game, function(v) cfg.game = v; gameTold = {}; vh.store.set("cfg", cfg) end)
page:help("The game has a temperature for its weather. With this on, cold days chill wet clothes faster and warm days slower. The log says what the game answered.")
page:action("Buy cold medicine ($25)", function()
  if not values or values.cold <= 0 then return vh.notify("Needs: you have no cold") end
  local ok, why = vh.cash_take(25)
  if not ok then return vh.notify("Needs: not paid - " .. tostring(why)) end
  vh.emit("expense", {from = "needs", what = "cold medicine", sum = 25, kind = "health"})
  cure(24, "The medicine helps: your cold gets shorter")
end)
X.healthPage(page)
page:section("Fitness")
page:status("Fitness", function() return not cfg.fit and "not used" or values and math.floor(values.fit + .5) .. " of 100" or "-" end)
page:toggle("Sport makes me fitter", cfg.fit, function(v) relax(); cfg.fit = v; vh.store.set("cfg", cfg) end)
page:help("Sprinting and swimming raise it, days without either lower it. At 100 your stamina lasts 20 % longer.")
X.sportPage(page)
page:section("Nerves")
page:status("Nerves", function()
  if not cfg.nerves then return "not used" end
  if not values then return "-" end
  local s = values.stress
  return (s >= 0.8 and "your hands shake" or s >= 0.55 and "frayed" or s >= 0.25 and "tense" or "calm") .. string.format(" (%d of 100)", math.floor(s * 100 + .5))
end)
page:toggle("Stress gets to me", cfg.nerves, function(v) cfg.nerves = v; vh.store.set("cfg", cfg) end)
page:help("Shots, wounds and the police fray your nerves: you sleep badly. Sleep, an easy drive, a quiet hour under a roof and friends settle them.")
page:section("Alcohol")
page:status("In your blood", function()
  if not cfg.alcohol then return "not used" end
  if not values then return "-" end
  local v = values.drunk
  return (v >= 0.7 and "very drunk" or v >= 0.4 and "drunk" or v >= 0.2 and "you feel it" or v > 0 and "a little" or "sober") .. string.format(" (%d of 100)", math.floor(v * 100 + .5))
end)
page:toggle("Beer, wine and spirits get to me", cfg.alcohol, function(v) cfg.alcohol = v; if values then values.drunk, drunkTold = 0, 0 end; vh.store.set("cfg", cfg) end)
page:help("Three or four beers and you walk like it. It settles your nerves and makes you thirsty; seven hours of the clock and it is gone, faster in your sleep. Officers notice a drunk driver (Police Supremacy, Traffic rules).")
X.habitPage(page)
page:section("Looks")
page:status("You look", function()
  if not cfg.looks then return "not used" end
  if not values then return "-" end
  local v = look()
  return (values.blood >= 0.3 and "bloody" or v >= 75 and "well-kept" or v >= 45 and "scruffy" or "filthy") .. string.format(" (%d of 100)", v)
end)
page:toggle("Dirt and blood stay on me", cfg.looks, function(v) cfg.looks = v; vh.store.set("cfg", cfg) end)
page:help("Sweat, days and wounds show. With Street life people pay you less and keep away from blood, with Police Supremacy officers ask questions. A swim, a night or a shower at home makes you clean. Blood also fades by itself within two days of the clock.")
page:action("Pay for a shower ($10)", function()
  if not values then return end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me()) > 0 then return vh.notify("Needs: not while the police are after you") end
  local ok, why = vh.cash_take(10)
  if not ok then return vh.notify("Needs: not paid - " .. tostring(why)) end
  vh.emit("expense", {from = "needs", what = "a shower", sum = 10})
  washed("Needs: clean again, $10")
end)
page:section("Keys")
page:key("meal", "Buy a meal", nil, function() buy("a meal", 15, .6, .1, 0, nil, "meal") end)
page:key("drink", "Buy a drink", nil, function() buy("a drink", 4, 0, .5, 0) end)

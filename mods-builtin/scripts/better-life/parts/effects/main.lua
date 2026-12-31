-- Status effects. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0).
-- Your state does something, good and bad, and every effect is bound to a value of the game:
--   Well fed      (food 80 % or more)   health comes back 25 % faster      PED::_SET_HEALTH_RECHARGE_MULTIPLIER 1.25
--   Hydrated      (drink 80 % or more)  stamina lasts 15 % longer          PED::_SET_STAMINA_DEPLETION_MULTIPLIER 0.85
--   Well rested   (rest 80 % or more)   stamina comes back 20 % faster     PED::_SET_STAMINA_RECHARGE_MULTIPLIER 1.2
--   Weakened      (food 15 % or less for five game hours)  10 % less maximum health, then 20 % and 30 %
--                                                                          ENTITY::SET_ENTITY_MAX_HEALTH
--   Fit           (fitness 25 or more)  stamina lasts 5 to 20 % longer     PED::_SET_STAMINA_DEPLETION_MULTIPLIER
--   A cold                              stamina comes back 30 % slower     PED::_SET_STAMINA_RECHARGE_MULTIPLIER
--   Stressed      (nerves 55 or more)  the view trembles while you aim   shown here, done by Needs
--   Drunk         (alcohol 40 or more)  you sway                          shown here, done by Needs
--   and from Needs since 0.9: well trained, a good rhythm, sluggish after fast food, sore muscles, a bad stomach, coffee and what
--                 comes after it, too hot, a craving. Needs sends what they do to your breath as two factors (event "body":
--                 breath, recover), and this part puts them into the values it sets
--   Hurt          (health under 30 %)   stamina comes back slower          PED::_SET_STAMINA_RECHARGE_MULTIPLIER 0.6
-- The bad effects of low bars themselves (no healing when hungry, short breath when thirsty, slow recovery, heavy
-- legs and closing eyes when tired, health loss when empty) are the Needs part's; this part adds the good side, the
-- long-term cost and the list. It never sets a value Needs is setting at that moment (a bar under 35 %).
-- The bars come from the Needs part of Better Life (vh.better.level). Without it only "Hurt" can happen, and "Test"
-- lets you try every effect.

local page = vh.page("Status effects")
local function n(name, ...) return vh.native(name, ...) end
local cfg = vh.store.get("cfg", {good = true, weak = true, hurt = true, tell = true, test = 1})
cfg.test = 1   -- a test never outlives the session
local function save() vh.store.set("cfg", cfg) end
local TEST = {"Off: the real bars", "All full", "All low (10 %)", "Hungry only (10 %)", "Health as if hurt"}
local LOW = 0.35   -- under this the Needs part sets the value itself

-- The part Bleeding out: you go down at its floor instead of dying. So no health is taken below that, and what is taken is told: it is no hit.
local downAt, downFloor = -99999, 0
vh.on("bleeding_out", function(_, v)
  if type(v) == "table" then downAt, downFloor = vh.ticks(), v.guard and tonumber(v.floor) or 0 end
end)
local function lowest() return vh.ticks() - downAt < 3000 and downFloor or 0 end
local function took(by) if by > 0 and lowest() > 0 then vh.emit("health_taken", {by = by}) end end
local function me()
  local p = n("PLAYER::PLAYER_PED_ID")
  return p and p ~= 0 and p or nil
end
local function level(id)
  if cfg.test == 2 then return 1 end
  if cfg.test == 3 then return 0.1 end
  if cfg.test == 4 then return id == "food" and 0.1 or 0.6 end
  return vh.better and vh.better.level(id) or nil
end

local set = {}        -- native -> the value this part set (nil: not ours now)
local active = {}     -- effect id -> true
local order = {}
local EFFECTS = {}
local function effect(id, name, good, what) EFFECTS[id] = {name = name, good = good, what = what}; order[#order + 1] = id end
effect("fed", "Well fed", true, "health comes back 25 % faster")
effect("hydrated", "Hydrated", true, "stamina lasts 15 % longer")
effect("rested", "Well rested", true, "stamina comes back 20 % faster")
effect("weak", "Weakened", false, "less maximum health")
effect("hurt", "Hurt", false, "stamina comes back slower")
effect("fit", "Fit", true, "stamina lasts longer")
effect("cold", "A cold", false, "stamina comes back 30 % slower")
effect("stressed", "Stressed", false, "your aim trembles, you sleep badly")
effect("drunk", "Drunk", false, "you sway, and officers notice a drunk driver")
effect("trained", "Well trained", true, "your breath lasts longer and comes back faster")
effect("rhythm", "A good rhythm", true, "you tire more slowly")
effect("awake", "Wide awake", true, "the coffee keeps you up")
effect("crash", "Coffee gone", false, "you get tired faster now")
effect("heavy", "Sluggish", false, "stamina comes back 15 % slower")
effect("sore", "Sore muscles", false, "stamina comes back 15 % slower")
effect("ill", "A bad stomach", false, "hungry, thirsty and slow to recover")
effect("hot", "Too hot", false, "you get dizzy if you go on running")
effect("craving", "A craving", false, "your nerves suffer")
local body = {fit = 0, cold = 0, stress = 0, drunk = 0, on = false, at = -99999}      -- from Needs (event "body")
local MORE = {"heat", "ill", "sore", "heavy", "awake", "crash", "power", "stamina", "lungs", "craving"}
vh.on("body", function(_, v)
  if type(v) ~= "table" then return end
  body = {fit = tonumber(v.fit) or 0, cold = tonumber(v.cold) or 0, stress = tonumber(v.stress) or 0, drunk = tonumber(v.drunk) or 0, on = v.on == true, at = vh.ticks()}
  for _, k in ipairs(MORE) do body[k] = tonumber(v[k]) or 0 end
  body.rhythm = v.rhythm == true
  body.breath, body.recover = math.max(0.5, math.min(1.5, tonumber(v.breath) or 1)), math.max(0.4, math.min(1.5, tonumber(v.recover) or 1))
end)
-- What an effect comes from, how long it stays and what helps. Hours are hours of the game's clock.
local function pct(id) return math.floor((level(id) or 0) * 100 + 0.5) .. " %" end
local WHY = {
  fed = function() return "food " .. pct("food"), "until it falls under 80 %" end,
  hydrated = function() return "water " .. pct("drink"), "until it falls under 80 %" end,
  rested = function() return "rest " .. pct("rest"), "until it falls under 80 %" end,
  weak = function() return "hungry for a long time", "eat, it heals twice as fast" end,
  hurt = function() return "health under 30 %", "bandage yourself, rest or find a clinic" end,
  fit = function() return "fitness " .. math.floor(body.fit), "keep running and swimming" end,
  cold = function() return "you were cold and wet", math.ceil(body.cold) .. " h more, medicine or a clinic helps" end,
  stressed = function() return "fights, police, a craving", "friends, a swim or good food help" end,
  drunk = function() return "alcohol " .. math.floor(body.drunk) .. " %", "time and sleep help, leave the car" end,
  trained = function() return string.format("strength %d, stamina %d, lungs %d", (body.power or 0) // 1, (body.stamina or 0) // 1, (body.lungs or 0) // 1), "train once a day" end,
  rhythm = function() return "three nights at the same time", "wake up at the same time again" end,
  awake = function() return "coffee", (body.awake or 0) // 1 .. " h more" end,
  crash = function() return "the coffee is gone", (body.crash or 0) // 1 .. " h more, sleep helps" end,
  heavy = function() return "fast food", (body.heavy or 0) // 1 .. " h more" end,
  sore = function() return "training", (body.sore or 0) // 1 .. " h more, sleep helps" end,
  ill = function() return "something you ate", (body.ill or 0) // 1 .. " h more, medicine or a clinic helps" end,
  hot = function() return "running in the midday sun", "shade, water or a swim help" end,
  craving = function() return "a habit", "three days without end it" end,
}

local function put(ped, native, value)   -- value nil: give it back (1.0), but only if it is ours
  if value == nil then
    if set[native] ~= nil then n(native, ped, 1.0); set[native] = nil; vh.log("effects: " .. native .. " = 1.0") end
  elseif set[native] ~= value then
    n(native, ped, value); set[native] = value
    vh.log("effects: " .. native .. " = " .. value)
  end
end
local news = {}                                  -- what began in this second: one message for all of it
local function mark(id, on, detail)
  on = on and true or false
  if (active[id] or false) == on then return end
  active[id] = on or nil
  local e = EFFECTS[id]
  vh.log("effects: " .. e.name .. (on and " on" or " off") .. (detail and (" (" .. detail .. ")") or ""))
  if cfg.tell and on then news[#news + 1] = {(e.good and "+ " or "- ") .. e.name, detail or e.what} end
end

-- Weakened: the maximum health the character really has, and what this part made of it.
local base, weakStep, hungrySince = nil, 0, nil
local kept = vh.store.get("max", nil)       -- {base, set}: left over from a run that did not end cleanly
local function maxBack(ped)
  if base and ped then
    local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
    if type(max) == "number" and max < base then
      n("ENTITY::SET_ENTITY_MAX_HEALTH", ped, base)
      vh.log("effects: maximum health back to " .. base)
    end
  end
  base, weakStep = nil, 0
  vh.store.delete("max")
end
local function gameHours()
  local h, m = n("CLOCK::GET_CLOCK_HOURS"), n("CLOCK::GET_CLOCK_MINUTES")
  return (type(h) == "number" and h or 0) + (type(m) == "number" and m or 0) / 60
end
local lastClock, heldTold = nil, false
-- How long each of the two has been hungry, in game hours: kept, so that a new start of the game does not feed anybody.
local hungry = vh.store.get("hungry", {})
if type(hungry) ~= "table" then hungry = {} end
local hungryHours, who, body_ = 0, nil, nil       -- of the one you are now; the key of that one; the body the values were set on
local function person(ped)
  if ped == body_ then return end
  local was = body_
  if was and n("ENTITY::DOES_ENTITY_EXIST", was) == true then      -- the other one goes on without you, and without what we did
    for native in pairs(set) do n(native, was, 1.0) end
    maxBack(was)
  end
  set, base, weakStep, heldTold = {}, nil, 0, false
  body_ = ped
  local key = vh.model_key(ped)
  key = math.type(key) == "integer" and string.format("%X", key) or "?"
  if key ~= who then who, hungryHours, lastClock = key, math.max(0, math.min(40, tonumber(hungry[key]) or 0)), nil end
end
local function keepHunger()
  local hours = math.floor(hungryHours)
  if not who or (hungry[who] or 0) == hours then return end
  hungry[who] = hours > 0 and hours or nil
  vh.store.set("hungry", hungry)
end

local FROM_NEEDS = {"awake", "crash", "heavy", "sore", "ill"}      -- what Needs tells of your body ("body"): shown here, done there
local function share(v) return v ~= 1 and v or nil end        -- 1 is the game's own value: nothing to set
local function tick()
  local ped = me()
  if not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then return end
  if kept and type(kept) == "table" and tonumber(kept.base) then   -- repair once after an unclean end
    local max = n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
    if type(max) == "number" and max == tonumber(kept.set) then
      n("ENTITY::SET_ENTITY_MAX_HEALTH", ped, tonumber(kept.base))
      vh.log("effects: maximum health repaired to " .. kept.base)
    end
    vh.store.delete("max")
  end
  kept = nil
  person(ped)
  local story = vh.has("mission") and vh.mission() == true      -- a mission is played with the health and the breath it was made for
  local food, drink, rest = level("food"), level("drink"), level("rest")
  local health, max = n("ENTITY::GET_ENTITY_HEALTH", ped), n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
  local hurt = cfg.hurt and not story and (cfg.test == 5 or (type(health) == "number" and type(max) == "number" and max > 1 and health / max < 0.30))

  local fresh = body.on and vh.ticks() - body.at < 15000       -- Needs says nothing while you sleep: the effects stay
  local fit = fresh and cfg.good and 1 - math.floor(body.fit / 25) * 0.05 or 1
  local ill = fresh and body.cold > 0
  local breath, recover = fresh and body.breath or 1, fresh and body.recover or 1      -- what Needs knows of training, food and habits
  if not cfg.good then breath, recover = math.max(1, breath), math.min(1, recover) end
  if story then ill, breath, recover = false, math.min(1, breath), math.max(1, recover) end
  fit = fit * breath
  local cold = (ill and 0.7 or 1) * recover
  local theirs = cfg.test == 1 and body.on                      -- Needs sets low bars itself: not in a test, not on "Display only"
  -- the good side
  local fed = cfg.good and food ~= nil and food >= 0.8
  local hydrated = cfg.good and drink ~= nil and drink >= 0.8
  local rested = cfg.good and rest ~= nil and rest >= 0.8 and not hurt
  if fed then put(ped, "PED::_SET_HEALTH_RECHARGE_MULTIPLIER", 1.25)
  elseif not theirs or food == nil or food > LOW then put(ped, "PED::_SET_HEALTH_RECHARGE_MULTIPLIER", nil)
  else set["PED::_SET_HEALTH_RECHARGE_MULTIPLIER"] = nil end          -- Needs has it now
  if hydrated then put(ped, "PED::_SET_STAMINA_DEPLETION_MULTIPLIER", 0.85 * fit)
  elseif not theirs or drink == nil or drink > LOW then put(ped, "PED::_SET_STAMINA_DEPLETION_MULTIPLIER", share(fit))
  else set["PED::_SET_STAMINA_DEPLETION_MULTIPLIER"] = nil end
  local needsHasRecharge = theirs and ((rest ~= nil and rest <= LOW) or (drink ~= nil and drink <= 0.15))
  if needsHasRecharge then set["PED::_SET_STAMINA_RECHARGE_MULTIPLIER"] = nil
  elseif hurt then put(ped, "PED::_SET_STAMINA_RECHARGE_MULTIPLIER", 0.6 * cold)
  elseif rested then put(ped, "PED::_SET_STAMINA_RECHARGE_MULTIPLIER", 1.2 * cold)
  else put(ped, "PED::_SET_STAMINA_RECHARGE_MULTIPLIER", share(cold)) end
  mark("fed", fed); mark("hydrated", hydrated); mark("rested", rested)
  mark("hurt", hurt and not needsHasRecharge); mark("cold", ill); mark("fit", fresh and cfg.good and body.fit >= 25)
  mark("trained", fresh and cfg.good and math.max(body.stamina or 0, body.lungs or 0, body.power or 0) >= 10)
  mark("rhythm", fresh and cfg.good and body.rhythm)
  for _, id in ipairs(FROM_NEEDS) do mark(id, fresh and (body[id] or 0) > 0) end
  mark("hot", fresh and (body.heat or 0) >= (active.hot and 45 or 60))
  mark("craving", fresh and (body.craving or 0) >= 60)
  mark("drunk", fresh and body.drunk >= (active.drunk and 30 or 40))
  mark("stressed", fresh and body.stress >= (active.stressed and 45 or 55))   -- Needs does what it does to you

  -- the long-term cost of hunger: counted in game hours, 10 % of the maximum health for every five, at most 30 %
  local now = gameHours()
  if lastClock then
    local passed = (now - lastClock) % 24
    if passed > 0 and passed < 2 then
      if food ~= nil and food <= 0.15 then hungryHours = hungryHours + passed
      elseif food == nil or food > LOW then hungryHours = math.max(0, hungryHours - passed * 2) end   -- eating heals twice as fast
    end
  end
  lastClock = now
  keepHunger()
  local step = cfg.weak and not story and math.min(3, math.floor(hungryHours / 5)) or 0
  if cfg.test == 3 or cfg.test == 4 then step = cfg.weak and not story and 1 or 0 end
  if step ~= weakStep and type(max) == "number" and max > 1 then
    if step == 0 then maxBack(ped)
    else
      base = base or max
      local to = math.floor(base * (1 - 0.1 * step) + 0.5)
      n("ENTITY::SET_ENTITY_MAX_HEALTH", ped, to)
      if type(health) == "number" and health > to then n("ENTITY::SET_ENTITY_HEALTH", ped, to, nil, false, false) took(health - to) end
      vh.store.set("max", {base = base, set = to})
      vh.log("effects: maximum health " .. base .. " -> " .. to)
      weakStep = step
    end
  end
  if weakStep > 0 and base then
    -- Your own character keeps its maximum on this build (200 stayed 200 on 2026-12-22): then the health is held at the lower mark.
    local to, is = math.floor(base * (1 - 0.1 * weakStep) + 0.5), n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
    if type(is) == "number" and is > to then
      if not heldTold then heldTold = true; vh.log("effects: the game kept its maximum of " .. is .. ", the health is held at " .. to) end
      local has = n("ENTITY::GET_ENTITY_HEALTH", ped) or 0
      if has > to then n("ENTITY::SET_ENTITY_HEALTH", ped, to, nil, false, false) took(has - to) end
    end
  end
  mark("weak", weakStep > 0, weakStep > 0 and (weakStep * 10 .. " % less maximum health") or nil)
  if #news > 0 then
    if #news < 3 then for _, t in ipairs(news) do vh.notify(t[1] .. ": " .. t[2]) end
    else
      local names = {}
      for i, t in ipairs(news) do names[i] = t[1] end
      vh.notify(table.concat(names, ",  "))
    end
    news = {}
  end
end
vh.every(1000, tick)
vh.on("player_spawned", function()
  local was, now = body_, me()
  if was and now and was ~= now and n("ENTITY::DOES_ENTITY_EXIST", was) == true then      -- a change of the character: the other one walks on, without what we did
    for native in pairs(set) do n(native, was, 1.0) end
    maxBack(was)
  end
  set, base, weakStep, body_ = {}, nil, 0, nil   -- a new body: the game gave it its own values
end)

local function relax()
  local ped = me()
  if ped then
    for native in pairs(set) do n(native, ped, 1.0) end
    maxBack(ped)
  end
  set, active = {}, {}
end

if page.section then page:section("Now") end
if page.status then
  page:status("Active", function()
    local t = {}
    for _, id in ipairs(order) do if active[id] then t[#t + 1] = (EFFECTS[id].good and "+ " or "- ") .. EFFECTS[id].name end end
    return #t > 0 and table.concat(t, ",  ") or "nothing"
  end)
  page:status("Bars seen", function()
    local function pct(v) return v and (math.floor(v * 100 + 0.5) .. " %") or "-" end
    return "food " .. pct(level("food")) .. ", drink " .. pct(level("drink")) .. ", rest " .. pct(level("rest"))
  end)
  page:status("Stamina recovery (read from the game)", function()
    local ped = me()
    local v = ped and n("PED::_GET_STAMINA_RECHARGE_MULTIPLIER", ped)
    return type(v) == "number" and string.format("x %.2f", v) or "-"
  end)
  page:status("Maximum health", function()
    local ped = me()
    local max = ped and n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
    return type(max) == "number" and (tostring(max) .. (base and (" (yours: " .. base .. ")") or "")) or "-"
  end)
end
if page.section and page.status then             -- one row for each effect: cause, how long, what helps
  page:section("Why, how long, what helps")
  for i = 1, 6 do
    page:status("Effect " .. i, function()
      local at = 0
      for _, id in ipairs(order) do
        if active[id] then at = at + 1 end
        if active[id] and at == i then
          local why, help = WHY[id]()
          return EFFECTS[id].name .. ": " .. why .. ". " .. help:sub(1, 1):upper() .. help:sub(2)
        end
      end
      return "-"
    end)
  end
  if page.help then page:help("Hours are hours of the game's clock.") end
end
if page.section then page:section("What counts") end
page:toggle("Good effects (well fed, hydrated, rested)", cfg.good, function(on) cfg.good = on; save() end)
page:toggle("Long hunger lowers your maximum health", cfg.weak, function(on) cfg.weak = on; save() end)
page:toggle("Hurt: slower stamina recovery under 30 % health", cfg.hurt, function(on) cfg.hurt = on; save() end)
page:toggle("Tell me when an effect starts", cfg.tell, function(on) cfg.tell = on; save() end)
if page.section then page:section("Test") end
page:choice("Test", TEST, cfg.test, function(i) cfg.test = i; save(); tick() end)
if page.help then page:help("Test pretends the bars are full or low, so you can see each effect at once. Every change is written to the log as \"effects: ...\" with the value set. Put it back to Off when you are done.") end
if not (vh.better and vh.better.level) then page:info("The bars come from the Needs part of Better Life. Without it only Hurt and Test work.") end

if vh.has("on_stop") then vh.on_stop(relax) end

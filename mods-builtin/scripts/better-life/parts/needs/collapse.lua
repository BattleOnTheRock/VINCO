-- Needs, the end of an empty bar: you pass out from thirst or hunger, and without sleep you drop off where you are.
--   when                a bar that stands on zero is counted by the game's clock (values.x.out, kept with the character). Realistic: water
--                       three hours, food six, sleep four; that is six, twelve and eight minutes at the speed of 100 %. Deadly: only sleep,
--                       for food and water kill there by themselves (main.lua). At half of it you are warned
--   not now             a mission, the police, a cell, a hospital bed, a fight, water, a fall, a vehicle that moves: it waits until that is over
--   what happens        you lie down, it gets dark, hours are gone. Whoever finds you gives you a little to drink and eat, maybe your
--                       pockets are lighter, and with Economy the paramedics send a bill. It never takes your last health
-- Seen in the game: nothing of it yet.

return function(vh, C)
  local S, cfg, clamp, me = C.S, C.cfg, C.clamp, C.me
  local function n(name, ...) return vh.native(name, ...) end
  local LAST = {drink = 180, food = 360, rest = 240}      -- minutes of the clock at zero
  local ORDER = {"drink", "food", "rest"}
  local SOON = {drink = "You are about to pass out: drink something", food = "You are about to pass out: eat something", rest = "You are about to drop off: lie down somewhere"}
  local FALL = {drink = "You pass out from thirst", food = "You pass out from hunger", rest = "You drop off where you are"}
  local AFTER = {drink = "You passed out from thirst. Somebody gave you water", food = "You passed out from hunger. Somebody gave you something to eat", rest = "You dropped off from exhaustion"}
  local DIARY = {drink = "Passed out from thirst", food = "Passed out from hunger", rest = "Dropped off in the middle of the day"}
  local W = {LAST = LAST}
  local out                                       -- {ped, held, dark}: you lie there
  local round = 0                                 -- a stop in the middle: what still waits knows that it is over

  local function counted(k) return LAST[k] and (cfg.mode == 3 or cfg.mode == 4 and k == "rest") end
  local function store()
    local v = C.values()
    if not v then return end
    if type(v.x) ~= "table" then v.x = {} end
    if type(v.x.out) ~= "table" then v.x.out = {} end
    return v.x.out, v
  end
  function W.tick(minutes)                        -- the clock went on, and nothing stands in the way
    local t, v = store()
    if not t then return end
    for _, k in ipairs(ORDER) do
      if v[k] > 0 or not counted(k) or cfg.use[k] == false then t[k] = nil
      else
        local was = tonumber(t[k]) or 0
        t[k] = math.min(LAST[k], was + minutes)
        if was < LAST[k] / 2 and t[k] >= LAST[k] / 2 and t[k] < LAST[k] then C.warn(SOON[k]) end
      end
    end
  end
  function W.due()
    local t, v = store()
    if not t then return end
    for _, k in ipairs(ORDER) do if counted(k) and v[k] <= 0 and (tonumber(t[k]) or 0) >= LAST[k] then return k end end
  end
  function W.busy() return out ~= nil end
  local function whyNot(ped)                      -- why it has to wait, for the log
    if not S.free() then return "not free" end
    local held = S.engaged()
    if held == "custody" or held == "hospital" then return held end
    if n("ENTITY::IS_ENTITY_IN_AIR", ped) or n("PED::IS_PED_SWIMMING", ped) or n("PED::IS_PED_RAGDOLL", ped) then return "in the air, in the water or falling" end
    local car = S.car(ped)
    if car and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) > 1 then return "driving" end
    if car and n("ENTITY::IS_ENTITY_IN_AIR", car) then return "flying" end
    for _, p in ipairs(vh.nearby_people(40, 24)) do
      if S.alive(p) and n("PED::IS_PED_IN_COMBAT", p, ped) then return "a fight" end
    end
  end
  local function up()                             -- light and legs again, whatever happened
    local o = out
    out = nil
    if not o then return end
    if o.held and n("ENTITY::DOES_ENTITY_EXIST", o.ped) == true then n("ENTITY::FREEZE_ENTITY_POSITION", o.ped, false) end
    if o.posed and S.alive(o.ped) then S.still(o.ped) end
    if o.dark then vh.dim(0, 1200) end
  end
  function W.stop() round = round + 1 up() end
  local function passTime(minutes)                -- as Home and sleep does it
    local want = (n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES") + minutes) % 1440
    n("CLOCK::ADD_TO_CLOCK_TIME", minutes // 60, minutes % 60, 0)
    local off = (n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES") - want) % 1440
    if off > 3 and off < 1437 then n("CLOCK::SET_CLOCK_TIME", want // 60, want % 60, 0, false) end
  end
  local function lighter(ped)                     -- somebody went through your pockets
    if S.car(ped) or math.random(100) > 35 then return end
    local sum = math.random(2, 12) * 10
    if not vh.cash_take(sum) then return end
    vh.emit("untaxed", {amount = -sum, what = "stolen"})
    vh.emit("expense", {from = "needs", what = "stolen from you", sum = sum, kind = "lost", free = true})
    return sum
  end
  local nextTry, told = 0, nil
  function W.look(ped, now)                       -- four times a second
    if out or now < nextTry then return end
    nextTry = now + 1000
    local k = W.due()
    if not k then told = nil return end
    local no = whyNot(ped)
    if no then
      if told ~= no then told = no vh.log("needs: " .. DIARY[k] .. ": waits, " .. no) end
      return
    end
    told = nil
    W.go(k, ped)
  end
  function W.go(k, ped)
    if out then return end
    round = round + 1
    local mine = round
    local o = {ped = ped}
    out = o
    local function gone() return round ~= mine or me() ~= ped or not S.alive(ped) end
    vh.log("needs: " .. DIARY[k])
    S.called()                                    -- nobody drops in on you now
    vh.after(0, function()
      vh.emit("going_home", {from = "needs", how = "sleep"})      -- whoever is with you hears it before the dark
      C.warn(FALL[k])
      if not S.car(ped) and S.canPose("out_cold") then o.posed = true S.pose(ped, "out_cold") end
      vh.wait(1500)
      if gone() then if round == mine then up() end return end
      o.dark = true
      vh.dim(1, 1500, k == "rest" and "You sleep ..." or "You are out cold ...")
      vh.wait(2200)
      if gone() then if round == mine then up() end return end
      if not S.car(ped) then o.held = true n("ENTITY::FREEZE_ENTITY_POSITION", ped, true) end
      local hours = k == "rest" and 4 or 3
      passTime(hours * 60)
      local t, v = store()
      if v then
        if k == "rest" then
          local rain = not S.car(ped) and (tonumber(n("MISC::GET_RAIN_LEVEL")) or 0) > 0.15 and (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) == 0
          vh.emit("slept", {from = "needs", hours = hours * 0.6, good = 0.6, place = S.car(ped) and "car" or rain and "rain" or "street"})
          v.rest = math.max(v.rest, 0.3)
        else                                      -- a little of both: else the other bar lays you down again at once
          v.drink, v.food = math.max(v.drink, k == "drink" and 0.3 or 0.16), math.max(v.food, k == "food" and 0.3 or 0.16)
          v.stress = clamp((tonumber(v.stress) or 0) + 0.2, 0, 1)
        end
        for _, id in ipairs(ORDER) do t[id] = nil end
      end
      C.moved()
      local stolen = lighter(ped)
      if k ~= "rest" and vh.better and vh.better.running("economy") then
        vh.emit("bill", {from = "Paramedics", what = "care after you passed out", amount = S.cost(120), kind = "medical"})
      end
      vh.emit("diary_line", {from = "needs", text = DIARY[k]})
      vh.wait(1200)
      if round ~= mine then return end
      up()
      vh.notify(string.format("%s. %d hours are gone", AFTER[k], hours))
      if stolen then vh.notify("Someone went through your pockets meanwhile: $" .. stolen .. " are gone") end
    end)
  end
  return W
end

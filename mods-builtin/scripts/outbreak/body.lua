-- Hunger, thirst and sleep of the campaign. They are the mode's own: the part Needs stands still meanwhile, and nothing of this gets there.
return function(vh, H)
  local n, S = H.n, H.S
  local B = {}
  local EACH = {food = 4, water = 6, sleep = 4}     -- what an hour of the day takes from 100
  local HELP = {food = "eat something", water = "drink something", sleep = "sleep at your shelter in the evening"}
  local NAMES = {food = "Food", water = "Drink", sleep = "Sleep"}
  B.EACH = EACH

  function B.new() return {food = 80, water = 80, sleep = 90} end
  function B.clean(t) local o = B.new() for k, v in pairs(o) do o[k] = math.max(0, math.min(100, type(t) == "table" and tonumber(t[k]) or v)) end return o end
  -- After `hours`: awake, or asleep (then sleep comes back). Pure.
  function B.after(t, hours, asleep, more)
    local o = {}
    for k, by in pairs(EACH) do o[k] = math.max(0, t[k] - by * hours * (more or 1) * (asleep and k ~= "sleep" and 0.5 or 1)) end
    if asleep then o.sleep = math.min(100, t.sleep + 9 * hours) end
    return o
  end
  local function mine() local r = H.run return r and r.body and H.cfg.hunger and r.body or nil end
  local function more(k, by)
    local t = mine()
    if not t or t[k] >= 98 then return false end
    t[k] = math.min(100, t[k] + by)
    if H.changed then H.changed() end
    return true
  end
  function B.eat() return more("food", 45) end
  function B.drink() return more("water", 45) end
  function B.text()
    local t = mine()
    if not t then return "only counted in the campaign" end
    local out = {}
    for _, k in ipairs({"food", "water", "sleep"}) do out[#out + 1] = string.format("%s %.0f %%", NAMES[k], t[k]) end
    return table.concat(out, ", ")
  end
  local shown, hurt = 0, 0
  local function away() for _, k in ipairs({"food", "water", "sleep"}) do vh.meter("outbreak_" .. k) end H.tired = nil end
  function B.pass(r, minutes)                       -- called by the campaign with the minutes of the clock that went by
    local t = mine()
    if not t then if r.bodyShown then r.bodyShown = nil away() end return end
    for k, v in pairs(B.after(t, minutes / 60)) do t[k] = v end
    H.tired = t.sleep < 15 and 1.3 or nil           -- whoever is dead tired makes more noise
    local now = vh.ticks()
    if now - shown < 1000 and r.bodyShown then return end
    shown, r.bodyShown = now, true
    vh.meter("outbreak_food", "Food", t.food / 100, "food")
    vh.meter("outbreak_water", "Drink", t.water / 100, "drink")
    vh.meter("outbreak_sleep", "Sleep", t.sleep / 100, "sleep")
    r.bodyTold = r.bodyTold or {}
    for k, v in pairs(t) do
      local step = v <= 0 and 2 or v < 25 and 1 or 0
      if step > (r.bodyTold[k] or 0) then vh.notify("Outbreak: " .. NAMES[k]:lower() .. (step == 2 and " is used up, " or " runs low, ") .. HELP[k]) end
      r.bodyTold[k] = step
    end
    if (t.food <= 0 or t.water <= 0) and now - hurt > 10000 then      -- it wears you down, it never kills
      hurt = now
      local me = S.me()
      local most, is = me and n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false) or 200, me and n("ENTITY::GET_ENTITY_HEALTH", me) or 0
      if me and is > most * 0.35 then
        n("ENTITY::SET_ENTITY_HEALTH", me, math.floor(is - most * 0.02), nil, false, false)
        vh.emit("health_taken", {by = most * 0.02})
      end
    end
  end
  H.closing[#H.closing + 1] = away
  return B
end

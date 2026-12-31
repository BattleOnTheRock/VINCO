-- The mode's own bag: six things and the antidote. It has nothing to do with the bag of the game, and nothing in it ever gets there.
return function(vh, H)
  local n, S = H.n, H.S
  local B = {}
  local KINDS = {"food", "water", "medicine", "material", "ammo", "fuel"}
  local NAMES = {food = "Food", water = "Water", medicine = "Medicine", material = "Material", ammo = "Ammunition", fuel = "Fuel", antidote = "Antidote"}
  local MOST = {food = 8, water = 8, medicine = 6, material = 12, ammo = 6, fuel = 4, antidote = 1}
  local ROUNDS = 24                                 -- what one ammunition is worth in the weapon in your hand
  B.KINDS, B.NAMES, B.MOST, B.ROUNDS = KINDS, NAMES, MOST, ROUNDS

  function B.empty() local t = {antidote = 0} for _, k in ipairs(KINDS) do t[k] = 0 end return t end
  -- A bag out of a file: only what fits. Pure.
  function B.clean(t, most)
    local out = B.empty()
    for k in pairs(out) do local v = type(t) == "table" and math.tointeger(tonumber(t[k])) if v then out[k] = math.max(0, math.min(v, most or MOST[k])) end end
    return out
  end
  local function bag() return H.run and H.run.bag end
  function B.count(k) return bag() and bag()[k] or 0 end
  function B.give(k, c)                             -- -> how many fitted in
    local t = bag()
    if not t then return 0 end
    local fits = math.max(0, math.min(c, MOST[k] - t[k]))
    t[k] = t[k] + fits
    if H.changed then H.changed() end
    return fits
  end
  function B.take(k, c)
    local t = bag()
    c = c or 1
    if not t or t[k] < c then return false end
    t[k] = t[k] - c
    if H.changed then H.changed() end
    return true
  end
  function B.text()
    local t = bag()
    if not t then return "only while the mode runs" end
    local out = {}
    for _, k in ipairs(KINDS) do if t[k] > 0 then out[#out + 1] = string.format("%s %d", NAMES[k], t[k]) end end
    if t.antidote > 0 then out[#out + 1] = "Antidote" end
    return #out > 0 and table.concat(out, ", ") or "empty"
  end
  local function heal(share)
    local me = S.me()
    local most, now = me and n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false) or 200, me and n("ENTITY::GET_ENTITY_HEALTH", me) or 0
    if not me or now <= 0 or now >= most then return false end
    n("ENTITY::SET_ENTITY_HEALTH", me, math.min(most, math.floor(now + most * share)), nil, false, false)
    return true
  end
  -- What using one of them does; answers why not. In the campaign body.lua counts hunger and thirst as well.
  local USE = {
    food = function() local fed = H.body and H.body.eat() if not heal(0.12) and not fed then return "You are not hungry" end end,
    water = function() local drunk = H.body and H.body.drink() if not heal(0.08) and not drunk then return "You are not thirsty" end end,
    medicine = function() local better = H.sick.lower(25) if not heal(0.25) and not better then return "You do not need any" end end,
    antidote = function() if not H.sick.lower(100) then return "You are not infected" end end,
    ammo = function() if not H.B.load(ROUNDS) then return "Take a gun into your hand first" end end,
    fuel = function() if not H.fuel then return "Only the campaign needs that" end return H.fuel.fill() end,
    material = function() return "For your shelter in the campaign" end,
  }
  function B.use(k)
    if not H.run or H.run.ending then return vh.notify("Outbreak: only while the mode runs") end
    if B.count(k) < 1 then return vh.notify("Outbreak: you have none") end
    local why = USE[k]()
    if why then return vh.notify("Outbreak: " .. why) end
    B.take(k)
    vh.notify("Outbreak: used, " .. NAMES[k]:lower() .. " left: " .. B.count(k))
  end
  return B
end

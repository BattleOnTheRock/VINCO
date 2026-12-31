-- Car care, what comes from outside: the state of a car you buy, and what a storm does to it.
--   car_owned   Market apps tells what a car of yours is like when you buy it, when it was put right and when the police found it
--               {key, state 0 to 100, miles, faults, fuel, why = "bought", "fixed" or "found"}. Then the record here says the same instead of a guess.
--               One record for each model stays the limit. The car's own miles stay with Market: here it is counted since it is yours
--   a storm     more dirt while it lasts. At level 3 and more a car left outside can be hit: a letter, and the insurance answers. Without one you
--               decide: have it mended, or leave it, and then it counts like a crash
-- H: {n, cfg, record, cars, again, keep, pay, tell, note, parked, outside, hex, economy}
return function(vh, H)
  local M = {}
  local ID, OWN, CHANCE = "car-care", 50, 0.25    -- what the insurance leaves to you; how likely a car outside is hit
  local storm                                     -- {level} while one is on
  M.dice = math.random
  local function clamp(v, a, b) return v < a and a or v > b and b or v end

  vh.on("car_owned", function(_, v)
    if not H.cfg.owned or type(v) ~= "table" or v.key == nil or not tonumber(v.state) then return end
    local key = tostring(v.key)
    local new = H.cars[key] == nil
    local r, worn, has = H.record(key), 1 - clamp(tonumber(v.state) / 100, 0, 1), {}
    for _, f in ipairs(type(v.faults) == "table" and v.faults or {}) do has[f] = true end
    local want = {wear = clamp(worn * 0.7 + (has.engine and 0.2 or 0), 0, 0.9), tyres = has.tyres and 0.9 or worn * 0.6, brakes = has.gears and 0.8 or worn * 0.6, oil = worn * 0.6,
      battery = has.electrics and 0.85 or worn * 0.5, dirt = worn * 0.8}
    local how = v.why == "fixed" and math.min or v.why == "found" and math.max or nil
    for k, x in pairs(want) do r[k] = how and not new and how(tonumber(r[k]) or 0, x) or x end
    if tonumber(v.fuel) then r.fuel = clamp(tonumber(v.fuel), 0, 1) end
    if not how then r.km, r.crashes, r.services, r.starts, r.seen, r.rain, r.wax = 0, 0, 0, 0, {}, nil, nil end
    H.again(key)
    H.keep()
    vh.log(string.format("car-care: %s says how a car of yours is (%s): state %d, fuel %d %%, wear %d %%", tostring(v.from), tostring(v.why or "bought"), math.floor(tonumber(v.state)), math.floor(r.fuel * 100), math.floor(r.wear * 100)))
  end)

  -- ---------------------------------------------------------------- a storm
  function M.dirt() return storm and H.cfg.storm and 2 or 1 end
  local function covered(key)
    local e = H.economy()
    local p = e and e.insured
    if type(p) ~= "table" then return false end
    return p.every == true or p.car == true and type(p.cars) == "table" and p.cars[H.hex(key)] == true
  end
  local function hit(c)
    local r = H.cars[c.key]
    if not r then return end
    local sum = H.price(200 + 50 * math.floor(M.dice() * 9))
    r.dirt = clamp((r.dirt or 0) + 0.2, 0, 1)
    vh.log("car-care: the storm hit " .. tostring(c.model) .. ", $" .. sum)
    local first = "A branch came down on your car in the storm. "
    if covered(c.key) then
      vh.emit("bill", {from = "Car care", what = "storm damage, your share", amount = OWN, kind = "car"})
      vh.emit("car_claim", {from = ID, fault = "other", sum = sum - OWN})
      vh.emit("mail", {from = ID, id = "storm-" .. vh.ticks(), sender = "Car insurance", subject = "Storm damage", text = first .. "It is mended already. We pay the $" .. sum .. ", and $" .. OWN .. " of it are yours. Your premium stays as it is: nobody can help the weather."})
      return
    end
    local id = "storm-" .. vh.ticks()
    vh.store.set("storm", {id = id, key = c.key, sum = sum})
    r.wear, r.crashes = clamp((r.wear or 0) + 0.08, 0, 1), (r.crashes or 0) + 1
    H.note(r, "storm")
    H.tell(c.key, r, c.model)
    H.keep()
    vh.emit("mail", {from = ID, id = id, sender = "Roadside service", subject = "Storm damage", text = first .. "It is not insured, so this is up to you. We mend it for $" .. sum .. ". Or leave it as it is: it drives, but it is worth less.",
      replies = {{id = "mend", text = "Mend it, $" .. sum}, {id = "leave", text = "Leave it"}}})
  end
  function M.mend()                              -- the letter's answer, or the row on the page when there was no money for it
    local s = M.damage()
    if not s then return vh.notify("Car care: no storm damage is left to mend") end
    local r = H.cars[s.key]
    if r then
      if not H.pay(s.sum, "storm damage") then return end
      r.wear, r.crashes = math.max(0, r.wear - 0.08), math.max(0, (r.crashes or 1) - 1)
      H.tell(s.key, r)
      H.again(s.key)
      H.keep()
      vh.notify("Car care: the storm damage is mended ($" .. s.sum .. ")")
    end
    vh.store.set("storm", nil)
  end
  vh.on("mail_reply", function(_, v)
    local s = M.damage()
    if type(v) ~= "table" or v.from ~= ID or not s or v.id ~= s.id then return end
    if v.reply == "mend" then M.mend() else vh.store.set("storm", nil) end
  end)
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" then return end
    local level = math.max(0, math.floor(tonumber(v.level) or 1))
    if v.state == "on" then storm = {level = math.max(level, storm and storm.level or 0)}
    elseif v.state == "over" and storm then
      local was = storm
      storm = nil
      local c = H.parked()
      if not H.cfg.storm or not c or not H.outside(c) then return end
      local r = H.cars[c.key]
      if r and H.cfg.dirt then r.dirt = clamp(r.dirt + 0.15, 0, 1) end
      if was.level >= 3 and M.dice() < CHANCE then hit(c) else H.keep() end
    end
  end)
  function M.damage() local s = vh.store.get("storm", nil) return type(s) == "table" and s or nil end
  function M.stop() storm = nil end
  return M
end

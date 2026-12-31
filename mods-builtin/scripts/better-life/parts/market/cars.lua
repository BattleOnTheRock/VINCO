-- Market apps, the cars: the list of cars.txt, what one costs new and used, and what can be wrong with one. No game in here.

return function(vh, H)
  local C = {classes = {}, list = {}}
  local class, byModel = {}, {}
  local function rounded(v) local s = v >= 200000 and 5000 or v >= 5000 and 500 or v >= 500 and 50 or 5; return math.max(5, math.floor(v / s + 0.5) * s) end
  C.rounded = rounded

  for line in (vh.read_file("cars.txt") or ""):gmatch("[^\r\n]+") do
    local a, b, c, d, e = line:match("^(%w+) | ([%w_]+) | (.-) | ([%d.]+) | ([%d.]+)$")
    if a == "class" then
      class[b] = {id = b, name = c, base = tonumber(d), mph = tonumber(e), cars = {}}
      C.classes[#C.classes + 1] = class[b]
    elseif a and class[a] then
      local k = class[a]
      local r = {model = b, name = c, mph = tonumber(d), class = k}
      r.price = rounded(k.base * (r.mph / k.mph) ^ 2 * tonumber(e))
      k.cars[#k.cars + 1], C.list[#C.list + 1], byModel[b] = r, r, r
    end
  end
  function C.class(id) return class[id] end
  function C.get(model) return byModel[model] end

  -- What can be wrong. cost: the share of the new price to put it right, off: what a buyer takes off. drive: shows on the road only.
  local FAULTS = {
    {id = "engine", text = "The engine is tired", hint = "It runs a little rough when it is cold", cost = 0.08, off = 0.16, drive = true},
    {id = "frame", text = "The frame was bent once", hint = "One gap at the bonnet is wider than the other", cost = 0.10, off = 0.18},
    {id = "tank", text = "The tank leaks", hint = "There is a faint smell of petrol", cost = 0.03, off = 0.07},
    {id = "tyres", text = "All the tyres are done", hint = "The tyres are of four different makes", cost = 0.02, off = 0.05},
    {id = "electrics", text = "The electrics have a mind of their own", hint = "A light on the dashboard was on last week", cost = 0.04, off = 0.09, drive = true},
    {id = "gears", text = "The gearbox slips and the brakes pull to one side", hint = "It drives best on a straight road", cost = 0.06, off = 0.14, drive = true, theirs = true},      -- Car trade and the dealers have it; our own offers do not
  }
  C.FAULTS = FAULTS
  local fault = {}
  for _, f in ipairs(FAULTS) do fault[f.id] = f end
  function C.fault(id) return fault[id] end
  function C.repair(car)                         -- what it costs to put everything right: dents by the state, faults by their share
    local r = byModel[car.model]
    local share = (100 - (car.state or 100)) / 100 * 0.25
    for _, id in ipairs(car.faults or {}) do share = share + (fault[id] and not (car.hidden and car.hidden[id]) and fault[id].cost or 0) end
    return share > 0 and math.max(20, rounded((r and r.price or 20000) * share)) or 0
  end
  -- What Car care has told of a car since you bought it (car.life, yard.lua): the share of its worth that this leaves, and why.
  -- Each crash takes 3 %, 15 at most; each 80 km without a service 4 %, 8 at most. Looked after and hardly a crash: 3 % more.
  function C.history(l)
    if type(l) ~= "table" then return 1 end
    local crashes, services = l.crashes or 0, l.services or 0
    local missed = math.max(0, math.floor((l.km or 0) / 80) - services)
    local off = math.min(15, 3 * crashes) + math.min(8, 4 * missed)
    if off > 0 then
      local why = {}
      if crashes > 0 then why[1] = crashes == 1 and "one crash" or crashes .. " crashes" end
      if missed > 0 then why[#why + 1] = services == 0 and "never serviced" or "a service is missing" end
      return 1 - off / 100, table.concat(why, ", ") .. ": " .. off .. " % less"
    end
    if services > 0 then return 1.03, "well looked after: 3 % more" end
    return 1
  end
  -- KNOWN: only the faults that somebody knows of; nil counts all of them.
  function C.value(car, known)
    local r = byModel[car.model]
    local v = (r and r.price or 20000) * (0.30 + 0.55 * H.clamp(car.state or 100, 0, 100) / 100) * (1 - math.min(0.3, (car.miles or 0) / 500000))
    for _, id in ipairs(car.faults or {}) do if fault[id] and (not known or known[id]) then v = v * (1 - fault[id].off) end end
    return rounded(v * C.history(car.life))
  end
  -- One of yours when you sell it: never much more than you have put into it. Car trade has prices of its own, and a classic it sells for
  -- $70,000 is worth $280,000 by our list: without this the way from one to the other prints money.
  function C.worth(car)
    local v = C.value(car)
    return car.paid and math.min(v, rounded((car.paid + (car.spent or 0)) * 1.25)) or v
  end
  function C.dealer(car)
    local v = C.value(car) * 0.76
    return rounded(car.paid and math.min(v, (car.paid + (car.spent or 0)) * 0.95) or v)
  end
  function C.stateText(s) return s >= 90 and "like new" or s >= 75 and "good" or s >= 55 and "used" or s >= 35 and "rough" or "poor" end

  -- The used cars of a day: drawn with the dice of that day, so a load does not bring others.
  local SELLERS = {"Marla", "Otis", "Gwen", "Tito", "Renee", "Vic", "Paloma", "Dwight", "Asha", "Lonnie", "Carmen", "Hugo"}
  local SHARE = {every = 30, pickup = 16, suv = 14, van = 8, muscle = 14, classic = 10, sport = 6, lux = 6, offroad = 6, bike = 10}
  local function pick(d, shares)                 -- a class by its share, a car of it
    local all = 0
    for _, k in ipairs(C.classes) do all = all + (shares[k.id] or 0) end
    local at = d() * all
    for _, k in ipairs(C.classes) do
      at = at - (shares[k.id] or 0)
      if at < 0 then return k.cars[1 + math.floor(d() * #k.cars)] end
    end
    return C.list[1]
  end
  C.pick = pick
  function C.offers(day)
    local d, out = H.dice(day * 7919 + 17), {}
    for i = 1, 8 do
      local r = pick(d, SHARE)
      local o = {id = day .. "-" .. i, model = r.model, name = r.name, state = 35 + math.floor(d() * 58), miles = 4000 + math.floor(d() * d() * 170) * 1000, seller = SELLERS[1 + math.floor(d() * #SELLERS)],
                 faults = {}, hints = {}}
      for _, f in ipairs(FAULTS) do if not f.theirs then
        local bad = d() < 0.16 + (o.miles > 80000 and 0.12 or 0)
        if bad then o.faults[#o.faults + 1] = f.id end
        if d() < (bad and 0.7 or 0.08) then o.hints[#o.hints + 1] = f.id end      -- a hint can be wrong, and a fault can come without one
      end end
      o.price = rounded(C.value(o, {}) * (0.92 + d() * 0.2))
      o.floor = rounded(o.price * (0.86 + d() * 0.1))                            -- as far as the seller goes down
      out[i] = o
    end
    return out
  end
  return C
end

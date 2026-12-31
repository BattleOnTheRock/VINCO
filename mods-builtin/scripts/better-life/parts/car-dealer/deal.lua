-- Car dealers, the rules: what stands in the house, what it costs, how far they go down, what a car of yours is worth to them, the advice,
-- and what happens to a car after you have it. All of it is drawn with dice of the day or of the deal, so loading a save changes nothing.
-- No game in here, and no money: that is Market's (garage.lua over there).

return function(vh, H)
  local D = {}
  local P = H.folk
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  function D.round(v) local s = v >= 200000 and 1000 or v >= 5000 and 100 or v >= 500 and 10 or 5 return math.max(5, math.floor(v / s + 0.5) * s) end
  function D.seed(...)                           -- a number for some words
    local h = 5381
    for _, w in ipairs({...}) do w = tostring(w) for i = 1, #w do h = (h * 33 + w:byte(i)) % 4294967296 end h = (h * 33 + 7) % 4294967296 end
    return h
  end
  function D.dice(...)
    local s = (D.seed(...) * 2654435761 + 1013904223) % 4294967296
    return function()
      s = (s * 1664525 + 1013904223) % 4294967296
      local x = s ~ (s >> 15)
      return (x * 2246822519 % 4294967296) / 4294967296
    end
  end

  -- What can be wrong with one, in the words of Market apps. drive: shows on the road; off: what it takes off the price
  D.FAULTS = {
    engine = {text = "The engine is tired", off = 0.16, drive = true}, frame = {text = "The frame was bent once", off = 0.18}, tank = {text = "The tank leaks", off = 0.07},
    tyres = {text = "All the tyres are done", off = 0.05}, electrics = {text = "The electrics have a mind of their own", off = 0.09, drive = true}, gears = {text = "The gearbox slips and the brakes pull to one side", off = 0.14, drive = true},
  }
  local ORDER = {"engine", "frame", "tank", "tyres", "electrics", "gears"}
  D.ORDER = ORDER
  -- What a kind of car is good for, 0 to 1: room for people and things, easy in the city, off the road
  D.KINDS = {
    every = {"Everyday car", 0.6, 0.8, 0.2}, lux = {"Fine saloon", 0.7, 0.5, 0.1}, suv = {"SUV", 0.9, 0.4, 0.6}, pickup = {"Pickup", 0.8, 0.3, 0.8}, van = {"Van", 1.0, 0.3, 0.3}, muscle = {"Muscle car", 0.4, 0.5, 0.2},
    classic = {"Classic", 0.4, 0.5, 0.1}, sport = {"Sports car", 0.2, 0.6, 0.1}, super = {"Supercar", 0.1, 0.4, 0.0}, offroad = {"Off the road", 0.3, 0.5, 1.0}, bike = {"Motorcycle", 0.1, 1.0, 0.2}, pedal = {"Bicycle", 0.0, 1.0, 0.2},
  }
  function D.bars(o, was)                        -- WAS: the car you would give for it
    local k, w = D.KINDS[o.class] or D.KINDS.every, was and D.KINDS[was.class]
    local function bar(name, i) return {name = name, value = k[i], was = w and w[i] or nil} end
    return {{name = "Speed", value = clamp((o.mph or 100) / 210, 0, 1), was = was and was.mph and clamp(was.mph / 210, 0, 1) or nil}, bar("Room", 2), bar("In the city", 3), bar("Off the road", 4), {name = "Condition", value = (o.state or 100) / 100, was = was and (was.state or 100) / 100 or nil}}
  end

  -- ---------------------------------------------------------------- what stands in the house
  -- SHOP: rows of Market {model, name, class, mph, price, worth on the next day}. New ones change every week, used ones every three days.
  local function pick(d, list, n)
    local left, out = {table.unpack(list)}, {}
    while #out < n and #left > 0 do out[#out + 1] = table.remove(left, 1 + math.floor(d() * #left)) end
    return out
  end
  local function faults(d, n)
    local left, out = {table.unpack(ORDER)}, {}
    for i = 1, n do out[i] = table.remove(left, 1 + math.floor(d() * #left)) end
    return out
  end
  function D.stock(h, shop, day)
    local t, out, by = P.temper(h), {}, {}
    for _, r in ipairs(shop) do for _, c in ipairs(h.sells) do if r[3] == c then by[#by + 1] = r end end end
    if #by == 0 then return out end
    local function row(r, kind, id) return {id = id, kind = kind, model = r[1], name = r[2], class = r[3], mph = r[4], list = r[5], worth = r[6]} end
    if not h.yard then
      local d = D.dice(h.id, "new", day // 7)
      for i, r in ipairs(pick(d, by, h.used and 3 or 8)) do
        local o = row(r, "new", h.id .. "-n" .. day // 7 .. "-" .. i)
        o.state, o.miles, o.faults, o.hidden, o.price = 100, 0, {}, {}, D.round(o.list * t.top)
        out[#out + 1] = o
      end
    end
    local d = D.dice(h.id, "used", day // 3)
    for i, r in ipairs(pick(d, by, h.used and 6 or h.yard and 3 or 2)) do
      local o = row(r, h.yard and "yard" or "used", h.id .. "-u" .. day // 3 .. "-" .. i)
      o.state = h.yard and 45 + math.floor(d() * 30) or 78 + math.floor(d() * 17)
      o.miles = h.yard and 60000 + math.floor(d() * 90) * 1000 or 5000 + math.floor(d() * 45) * 1000
      o.faults, o.hidden = faults(d, h.yard and 1 + math.floor(d() * 3) or not h.yard and d() < 0.35 and 1 or 0), {}
      local v = o.worth * (0.30 + 0.55 * o.state / 100) / 0.85 * (1 - math.min(0.3, o.miles / 500000))
      if h.yard then                             -- he names one thing, so that you believe him the rest
        for j = 2, #o.faults do o.hidden[#o.hidden + 1] = o.faults[j] end
        if #o.faults == 1 and d() < 0.5 then o.hidden[1] = o.faults[1] end
        v = v * 0.78
      end
      for _, id in ipairs(o.faults) do local hid = false for _, x in ipairs(o.hidden) do hid = hid or x == id end if not hid then v = v * (1 - D.FAULTS[id].off) end end
      o.price = D.round(v * 1.12 * t.top)
      out[#out + 1] = o
    end
    return out
  end

  -- ---------------------------------------------------------------- the advice
  D.USES = {{id = "work", text = "For work, it has to carry things", class = {pickup = 3, van = 3, suv = 1}}, {id = "family", text = "For more than two people", class = {suv = 3, every = 2, lux = 2, van = 1}}, {id = "city", text = "For the city, small and cheap", class = {every = 3, bike = 2, offroad = 1}},
    {id = "fun", text = "For the fun of it", class = {sport = 3, super = 3, muscle = 3, classic = 2, bike = 2}}}
  D.BUDGETS = {{"Under $15,000", 15000}, {"Under $30,000", 30000}, {"Under $60,000", 60000}, {"Under $150,000", 150000}, {"Money is not the question", 1e9}}
  function D.advise(h, stock, use, most)         -- the car, and what they say to it. Whoever pushes shows one above what you said
    local t, best, score = P.temper(h), nil, -1e9
    local top = t.push and most < 1e9 and most * 1.15 or most
    for _, o in ipairs(stock) do
      if o.price <= top then
        local s = (use.class[o.class] or 0) * 10 + (o.kind == "new" and 2 or 0)
        s = s + (t.push and o.price / top * 6 or -o.price / math.max(top, 1) * 3)
        if s > score then best, score = o, s end
      end
    end
    if not best then return nil, h.yard and "For that I have a bicycle, and it is not mine." or "Honestly? For that money I have nothing here today. Look at my used ones in three days, or lease one." end
    local fits = (use.class[best.class] or 0) > 0
    return best, (fits and "Then I would take the " or "I have nothing made for that, but look at the ") .. best.name .. "." .. (best.price > most and " It is a little above what you said, but you will not regret it." or "")
  end

  -- ---------------------------------------------------------------- bargaining
  -- A deal: {ref, house, o = the car, less = share off, asked, extras = {}, swap = {id, name, off, ...}, how = "cash", "loan" or "lease", days}
  function D.most(h, deal)                       -- how far they go for you today
    local t, m = P.temper(h), P.of(h)
    local v = t.most + clamp(m.like, -3, 5) * 0.004 + (H.monthEnd() and 0.015 or 0) + (t.late and H.hour() >= 17 and 0.02 or 0)
    for id in pairs(deal.known or {}) do v = v + D.FAULTS[id].off * 0.9 end      -- what you found is not in the price yet
    return clamp(v, 0, 0.45)
  end
  D.WAYS = {less = 0, rival = 12, walk = 18}     -- odds on top
  function D.odds(h, deal, way)
    local t, m, found = P.temper(h), P.of(h), 0
    for _ in pairs(deal.known or {}) do found = found + 1 end
    return clamp(t.odds + D.WAYS[way] + m.like * 4 + found * 15 - (deal.asked or 0) * 14 - (deal.driven and 0 or 5), 5, 95)
  end
  function D.bargain(h, deal, way)               -- "yes", "no", "last" (they do not go further), "gone" (you got up and nobody ran after you)
    local most = D.most(h, deal)
    if (deal.asked or 0) >= 4 or (deal.less or 0) >= most - 0.002 then return "last" end
    deal.asked = (deal.asked or 0) + 1
    local d = D.dice(deal.ref, "bargain", deal.asked, way)
    if d() * 100 > D.odds(h, deal, way) then
      if way == "walk" then return "gone" end
      if way == "rival" and d() < 0.4 then P.like(h, -1) end      -- they know the prices of the others better than you do
      return "no"
    end
    deal.less = math.min(most, (deal.less or 0) + most * (way == "walk" and 0.7 or 0.45) + 0.002)
    return "yes"
  end
  D.EXTRAS = {{id = "service", text = "Ten more days of warranty"}, {id = "first", text = "The first repair is on them, whatever breaks"}, {id = "plates", text = "They do the papers: five more days on the temporary plate"}}
  function D.extra(h, deal)                      -- instead of money: one, or two from whoever rather gives things
    deal.extras = deal.extras or {}
    local most = (P.temper(h).extra and 2 or 1)
    if h.yard or #deal.extras >= most then return end
    for _, e in ipairs(D.EXTRAS) do
      local has = false
      for _, id in ipairs(deal.extras) do has = has or id == e.id end
      if not has and not (e.id == "service" and deal.o.kind == "yard") then deal.extras[#deal.extras + 1] = e.id return e end
    end
  end
  function D.price(h, deal) return D.round(deal.o.price * (1 - (deal.less or 0)) * (1 - P.regular(h)) * (deal.written and 1.03 or 1)) end
  function D.swapOff(h, car, price)              -- what a car of yours takes off. Second: why not
    if car.why then return 0, car.why end
    if car.near and H.sits(car) then return 0, "Get out of it first" end
    local off = math.floor(car.swap * P.temper(h).look / 10) * 10
    if off < 10 then return 0, car.left and "What is still to pay eats it up" or "They do not want it" end
    if off > price * 0.9 then return 0, "It is worth more than this one. Sell it with the app Forecourt" end
    return off
  end
  function D.sum(h, deal, terms)                 -- {price, off, rest, now, each, days, keep, total}: the same sums as Market reckons
    local price = D.price(h, deal)
    local off = deal.swap and deal.swap.off or 0
    local s = {price = price, off = off, rest = price - off, now = price - off, total = price - off}
    if deal.how == "loan" and terms then
      for _, t in ipairs(terms.loan) do if t.days == deal.days then
        s.now, s.days = math.ceil(s.rest * terms.down), t.days
        s.each = math.ceil((s.rest - s.now) * (1 + t.share) / t.days)
        s.total = s.now + s.each * t.days
      end end
    elseif deal.how == "lease" and terms then
      for _, t in ipairs(terms.lease) do if t.days == deal.days then
        s.now, s.keep, s.days = math.ceil(price * terms.leaseDown), math.ceil(price * terms.leaseRest), t.days
        s.each = math.ceil(((price - s.now) * (1 + t.share) - s.keep) / t.days)
        s.total = s.now + s.each * t.days
      end end
    end
    return s
  end

  -- ---------------------------------------------------------------- the contract, and the weeks after it
  D.WARRANTY = {new = 20, used = 8, yard = 0}
  function D.contract(h, deal, car, day, sum)
    local has = {}
    for _, e in ipairs(deal.extras or {}) do has[e] = true end
    local c = {ref = deal.ref, car = car, house = h.id, name = deal.o.name, model = deal.o.model, kind = deal.o.kind, day = day, price = sum.price, how = deal.how or "cash", swap = deal.swap and deal.swap.name or nil, off = sum.off > 0 and sum.off or nil,
      each = sum.each, days = sum.days, keep = sum.keep, written = not h.yard or deal.written == true, till = day + D.WARRANTY[deal.o.kind] + (has.service and 10 or 0), plate = day + 3 + (has.plates and 5 or 0), first = has.first or nil}
    if h.yard then c.till = nil end
    local d = D.dice(deal.ref, "life")
    if deal.o.kind == "new" and d() < 0.4 then c.recall = {day = day + 4 + math.floor(d() * 7), fault = ({"electrics", "tank", "gears"})[1 + math.floor(d() * 3)]} end
    return c
  end
  function D.missed(row) return math.max(0, math.floor((row.km or 0) / 80) - (row.services or 0)) end      -- services that were due and never done, as Car care counts them
  function D.trouble(c, row, day)                -- does something break today? The fault, or nothing. Crashes and missed services make it likelier
    local d = D.dice(c.ref, "trouble", day)
    local chance = (c.kind == "new" and 0.02 or 0.04) + 0.01 * math.min(4, row.crashes or 0) + 0.015 * math.min(4, D.missed(row))
    if day <= c.day + 1 or d() >= chance then return end
    local id = ORDER[1 + math.floor(d() * #ORDER)]
    for _, f in ipairs(row.faults or {}) do if f.id == id then return end end
    return id
  end
  function D.covered(c, row, day)                -- the warranty: true, or false and why
    if not c.till then return false, "There is no warranty from " .. P.BY[c.house].who end
    if day > c.till then return false, "The warranty has run out" end
    if D.missed(row) > 0 then return false, "A service is missing, so the warranty does not count" end
    return true
  end
  return D
end

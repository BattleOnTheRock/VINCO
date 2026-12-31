-- Market apps, the desk for the dealers: the papers of all cars of the player are kept here, so whoever sells a car as well (the part Car
-- dealers, the Backroom) comes to this file. There is no second list and no second payment. Where a car stands: yard.lua.
--   garage_ask {classes, from}         -> garage {cars = yours, shop = what new cars there are, terms = what the bank says, busy, closed}
--   garage_show {id, car, seller}      -> garage_view {id, what = "here" (with x, y, z), "no" (with why), "looked", "driving", "driven", "back" (with lost),
--                                         "over" (with why)}: their car stands beside the road near you, and three minutes at the wheel are yours
--   garage_show_end {id}                  the salesperson takes it away again
--   garage_buy {id, from, car, price, sum, each, days, lease, swap, off, at}
--                                      -> garage_state {id, state = "busy", "yours" or "failed", why, car}. swap: the id of a car of yours in part
--                                         exchange, off: what it takes off the price. Paid, the new one there and the old one gone in one moment
--   garage_do {car, act, fault, from}     "fix": a fault put right on the house (warranty, a recall); "fault": something is broken now;
--                                         "found": somebody has found what was hidden
--   garage_gone {id, ref, why}, garage_lease_over {id, ref, name, rest, till}, garage_found {id, ref, fault, text}
--   car_bought {from, model, sum, stolen, at}   a car sold elsewhere that stands at "at": it is one of yours from here on
-- The same id is never sold twice: the car keeps it as ref.

return function(vh, H)
  local G = {}
  local S, C, Y, B, F = H.S, H.cars, H.yard, H.book, H.forecourt
  local FIND = 3                                 -- miles until a hidden fault shows by itself
  local show                                     -- {id, car}: the dealer's car that stands before you
  local function text(v, most) return tostring(v):sub(1, most) end
  local function whole(v) return math.floor(tonumber(v) or 0) end

  -- A deal that a crash or an older save has cut off: the car you wanted to give for it is yours to use again.
  for _, c in ipairs(Y.cars) do
    if c.held then
      local d = vh.store.get("deal", false)
      if not (type(d) == "table" and d.swap == c.id) then c.held = nil Y.save() end
    end
  end

  local function row(c)
    local faults, less, past = {}, C.history(c.life)
    for _, id in ipairs(c.faults or {}) do local f = not (c.hidden and c.hidden[id]) and C.fault(id) if f then faults[#faults + 1] = {id = id, text = f.text} end end
    return {id = c.id, ref = c.ref, model = c.model, name = c.name, state = math.floor(c.state or 100), miles = math.floor(c.miles or 0), faults = faults, worth = C.worth(c), swap = F.dealer(c), less = less, past = past,
      km = c.life and math.floor(c.life.km or 0) or 0, crashes = c.life and whole(c.life.crashes) or 0, services = c.life and whole(c.life.services) or 0, day = c.day,
      why = c.held and "It is part of another deal" or c.lot and "It stands at the auction house" or c.wreck and "It is a wreck" or c.hot and "It has no papers. Sit in it, and the app Gavel takes it as parts" or c.stolen and c.stolen.seen and "It was stolen" or c.lease and "It is leased" or (c.ready or 0) > H.live() and "It is not ready yet" or nil,
      each = c.loan and c.loan.each, left = c.loan and c.loan.n, missed = c.loan and c.loan.missed, lease = c.lease and c.lease.rest, over = c.lease and c.lease.over, near = Y.stands(c), where = Y.where(c)}
  end
  local function tell(classes)
    local cars, shop = {}, nil
    for i, c in ipairs(Y.cars) do if i <= 40 then cars[i] = row(c) end end
    if type(classes) == "table" then
      shop = {}
      for _, id in ipairs(classes) do
        local k = C.class(id)
        for _, r in ipairs(k and k.cars or {}) do if #shop < 90 then shop[#shop + 1] = {r.model, r.name, k.id, r.mph, r.price, C.value({model = r.model})} end end
      end
    end
    vh.emit("garage", {from = "market", cars = cars, shop = shop, terms = F.terms(), busy = B.busy(), closed = H.closed(), out = Y.out() and Y.out().kind or nil})
  end
  vh.on("garage_ask", function(_, v) tell(type(v) == "table" and v.classes) end)

  -- ---------------------------------------------------------------- a car to look at
  local function said(what, more)
    local v = {from = "market", what = what}
    for k, x in pairs(more or {}) do v[k] = x end
    return v
  end
  local function sane(car)                       -- a car as somebody else describes it: only what we know how to keep
    if type(car) ~= "table" or type(car.model) ~= "string" then return end
    local r = C.get(car.model)
    local faults = F.known(car.faults)
    local out = {model = car.model, name = text(car.name or r and r.name or car.model, 40), state = H.clamp(whole(car.state or 100), 5, 100), miles = math.max(0, whole(car.miles)), faults = faults[1] and faults or nil}
    if type(car.hidden) == "table" then
      for _, id in ipairs(car.hidden) do for _, f in ipairs(faults) do if f == id then out.hidden = out.hidden or {} out.hidden[id] = true end end end
    end
    return out
  end
  vh.on("garage_show", function(_, v)
    if type(v) ~= "table" or not v.id then return end
    local id = text(v.id, 60)
    local function answer(what, more) more = more or {} more.id = id vh.emit("garage_view", said(what, more)) end
    local car = sane(v.car)
    if not car then return answer("no", {why = "This game does not know that car"}) end
    car.seller = text(v.seller or "The dealer", 24)
    local why = not S.model(car.model) and "This game does not know that car" or Y.view(car, car.seller, {
      here = function(p) answer("here", {x = p.x, y = p.y, z = p.z}) end, looked = function() answer("looked") end, driven = function() answer("driven") end, back = function(lost) answer("back", {lost = lost}) end,
      talk = function() end, over = function(how) if show and show.id == id then show = nil end answer("over", {why = how}) end}, true)
    if why then return answer("no", {why = why}) end
    show = {id = id, car = car}
  end)
  vh.on("garage_show_end", function(_, v)
    if type(v) == "table" and show and show.id == text(v.id, 60) and Y.viewing(show.car) then Y.endView("off") end
  end)

  -- A car somebody else sold you, with the place where it stands (the Backroom): from here on it is one of yours, like all the others.
  vh.on("car_bought", function(_, v)
    if type(v) ~= "table" or v.from == "market" or type(v.at) ~= "table" or not (tonumber(v.at.x) and tonumber(v.at.y)) then return end
    if type(v.model) ~= "string" or not S.model(v.model) then return end
    local e = S.me() and S.car(S.me())
    if e and (vh.model_key(e) ~= vh.find_model(v.model) or S.far(S.pos(e), v.at) > 60) then e = nil end
    if e and Y.inside() then return end          -- told twice
    local r = C.get(v.model)
    local car = Y.add({id = Y.newId(), model = v.model, name = text(r and r.name or v.model, 40), state = 85, miles = 30000, paid = math.max(0, whole(v.sum)), day = S.day(), hot = v.stolen == true or nil,
      at = {x = v.at.x, y = v.at.y, z = tonumber(v.at.z) or 0, h = tonumber(v.at.h) or 0}})
    if not car then return end
    if e then
      -- Whoever sold it holds it until this event is over: then it is asked once more.
      if not vh.has("adopt") then H.n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
      elseif vh.adopt(e) ~= true then vh.after(500, function()
        local o = Y.of(car)
        if not o or o.e ~= e then return end
        local ok, why = vh.adopt(e)
        if ok ~= true then H.log("%s is not held: %s", car.model, tostring(why)) end
      end) end
      local o = {e = e, key = vh.model_key(e), car = car, was = true, since = vh.ticks(), last = S.pos(e)}
      Y.measure(o)
      Y.keep(car, o)
    end
    H.log("%s bought from %s, %s", car.model, tostring(v.from), e and "you sit in it" or "it stands there")
    H.note("Forecourt", car.name .. " is yours. It stays where you park it. The app Forecourt names the part of town")
  end)

  -- ---------------------------------------------------------------- the sale
  local function owned(id) for _, c in ipairs(Y.cars) do if c.ref == id then return c end end end
  local function place(v)                        -- "at" of the seller, else some dealer's
    local at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and v.at
    if at then return {kind = "dealer", name = text(at.name or "The dealer", 40), x = at.x, y = at.y, z = tonumber(at.z) or 0} end
    return H.lost.pick(v.at == "seller" and "seller" or "dealer")
  end
  vh.on("garage_buy", function(_, v)
    if type(v) ~= "table" or not v.id then return end
    local id = text(v.id, 60)
    local function answer(state, why, car) vh.emit("garage_state", {id = id, state = state, why = why, car = car}) end
    local old = owned(id)
    if old then return answer("yours", nil, old.id) end      -- asked twice: it is yours already, and nothing is paid
    local car, price = sane(v.car), whole(v.price)
    if not car or price < 5 or price > 2000000 then return answer("failed", "That is no offer") end
    local swap = v.swap and Y.byId(math.tointeger(tonumber(v.swap)))
    if v.swap and not swap then return answer("failed", "The car you give is not yours any more") end
    local off = 0
    if swap then
      local why = row(swap).why
      off = whole(v.off)
      if not why and off > math.min(F.dealer(swap) * 1.05, price * 0.9) + 1 then why = "The price for your car has changed. Let them look at it again" end
      if why then return answer("failed", why) end
    end
    local rest, sum = price - off, price - off
    car.id, car.ref, car.paid, car.day = Y.newId(), id, price, S.day()
    local days = whole(v.days)
    if days > 0 then
      local known = false
      for _, t in ipairs(v.lease and F.terms().lease or F.terms().loan) do if t.days == days then known = true end end
      local why = not known and "The bank does not offer that" or v.lease and swap and "A lease goes without a part exchange" or F.noLoan(rest)
      if why then return answer("failed", why) end
      local down, each, keep = F.plan(rest, days)
      if v.lease then down, each, keep = F.lease(price, days) car.lease = {rest = keep} end
      sum, car.loan = down, {each = each, n = days, from = S.day()}
      if v.each and math.abs(whole(v.each) - each) > 1 then return answer("failed", "The bank has changed its terms. Look at them again") end
    end
    if v.sum and math.abs(whole(v.sum) - sum) > 1 then return answer("failed", "The price has changed. Look at it again") end
    if show and show.id == id then car.miles = math.floor(show.car.miles or car.miles)
    else car.pick, car.ready = place(v), H.live() + 60 end      -- not outside yet: it waits in front of the house
    local why = B.why(sum) or swap and Y.take(swap)      -- the money first: nobody takes your car for nothing
    if why then return answer("failed", why) end
    if swap then swap.held = true Y.save() end
    why = B.pay(sum, {kind = "car", text = "Car: " .. car.name, car = car, price = price, ref = id, swap = swap and swap.id, dealer = v.from and text(v.from, 30) or nil, show = show and show.id == id or nil})
    if why then
      if swap then swap.held = nil Y.save() end
      return answer("failed", why)
    end
    if B.busy() then answer("busy") end
  end)
  function G.done(d, car)                        -- from the booking: the new one is yours, the old one is not
    if show and show.id == d.ref and Y.viewing(show.car) then show = nil Y.bought(car) end
    H.log("sold by %s: %s for %d, %s", d.dealer or "a dealer", car.model, d.price, d.swap and "with a part exchange" or "without one")
    vh.emit("garage_state", {id = d.ref, state = "yours", car = car.id})
  end

  -- ---------------------------------------------------------------- afterwards
  vh.on("garage_do", function(_, v)
    local car = type(v) == "table" and Y.byId(math.tointeger(tonumber(v.car)))
    local f = car and C.fault(v.fault)
    if not f then return end
    if v.act == "fix" then
      if Y.mend(car, f.id) then Y.renew(car) H.log("%s: %s put right by %s", car.model, f.id, tostring(v.from)) Y.save() end
    elseif v.act == "fault" then
      for _, id in ipairs(car.faults or {}) do if id == f.id then return end end
      car.faults = car.faults or {}
      car.faults[#car.faults + 1] = f.id
      Y.save()
    elseif v.act == "found" and car.hidden and car.hidden[f.id] then G.find(car, f.id) end
  end)
  function G.find(car, id)
    car.hidden[id] = nil
    if not next(car.hidden) then car.hidden = nil end
    Y.save()
    local f = C.fault(id)
    H.note("Forecourt", car.name .. ": " .. f.text, "alarm")
    vh.emit("garage_found", {id = car.id, ref = car.ref, name = car.name, fault = id, text = f.text, cost = C.repair({model = car.model, faults = {id}})})
  end
  function G.tick()                              -- what is hidden shows on the road
    local o = Y.inside()
    local car = o and o.kind == "mine" and o.car
    if not car or not car.hidden then return end
    car.hiddenAt = car.hiddenAt or (car.miles or 0) + FIND
    if car.miles < car.hiddenAt then return end
    car.hiddenAt = car.miles + FIND * 2
    for _, f in ipairs(C.FAULTS) do if car.hidden[f.id] then return G.find(car, f.id) end end
  end
  return G
end

-- Owning a home: wear, repairs, builders and what they build, running costs, insurance, guests by the night, letters, your address.
-- Part of parts/home (estate.lua loads it and shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   wear       0 to 100, a little every day, more with tenants and most with guests. Up to 20 nobody minds; above it lowers what the
--              home is worth and what a guest thinks. Paint and small repairs set it back
--   builders   three firms: dearer is surer. A stage takes days and is done at noon. Everything counts for the price, by less than it cost
--   costs      0.1 % of the price a day (motel rooms: none), half of it with panels on the roof. They come off the rent first; what is
--              left is asked for once it is $100: a bill with Economy, else from your money. Nothing is taken twice: "acct" is saved
--   guests     by the night instead of a tenant: the price you ask and your stars decide whether somebody comes
--   a car      nothing to do here: your cars stand where you left them, that is Market's. It hears of your homes by "home_folk" and lets nobody
--              steal one within SAFE metres (trust.lua). An older save may still have a note in "car": it is left alone
return function(vh, A)
  local H, S, K = A.H, A.S, {}
  local state = vh.store.get("state", {})         -- home key -> {wear, up, ext = {}, build = {what, firm, till, days}, acct, insured, guests = {level, stars, stays, notes}, bought, warmed, car, post = {}}
  local address = vh.store.get("address", nil)    -- the home key your papers name
  local function keep() A.save("state", state) end
  local function of(k) local s = state[k]; if type(s) ~= "table" then s = {}; state[k] = s end return s end
  K.of = of
  local function on() return H.cfg().faults ~= false end
  local function base(h) return h.price or H.spot end
  local function round10(v) return math.max(20, math.floor(v / 10 + 0.5) * 10) end

  -- ---------------------------------------------------------------- what can be built
  K.UP = {"Kitchen and bath", "Windows and cooling"}
  K.UPLAND = {"Fence and gate", "Power and light"}      -- the two stages of land, docks and shops
  function K.ups(h) return h.land and K.UPLAND or K.UP end
  K.EXT = {                                       -- id, name, what it does, share of the price, at least, kinds
    {"workshop", "Workshop corner", "Your own repairs cost a third less.", 0.02, 1500, {trailer = true, house = true, villa = true}},
    {"studio", "Studio to let", "A quarter more rent.", 0.12, 6000, {house = true, villa = true}},
    {"cameras", "Cameras at the door", "Burglars take half, the insurance costs half.", 0.01, 900, {room = true, trailer = true, house = true, flat = true, villa = true}},
    {"panels", "Panels on the roof", "Running costs are cut in half.", 0.04, 1200, {trailer = true, house = true, villa = true, hangar = true, boathouse = true, shop = true}},
    {"gate", "Cameras at the gate", "You see who comes, and the insurance costs half.", 0.01, 900, {airstrip = true, helipad = true, hangar = true, dock = true, boathouse = true, shop = true, plot = true}},
    {"second", "Room for one more", "One more plane or boat of yours stands here free of charge.", 0.15, 8000, {airstrip = true, hangar = true, dock = true, boathouse = true}},
    {"jetty", "A jetty of your own", "One small boat of yours lies here free of charge.", 0.3, 6000, {plot = true}},
  }
  K.FIRMS = {                                     -- name, price, days, % that something goes wrong, what they say of themselves
    {"Keller and Daughter", 1, 3, 8, "Solid work, three days"},
    {"Fast Eddie", 0.8, 2, 30, "Two days, a fifth less, no promises"},
    {"Ocean Craft", 1.25, 3, 0, "The best there is, and they know it"},
  }
  local UP, UPWORTH, EXTWORTH = 0.08, 0.1, 0.6    -- a stage costs and adds this share of the price; an extension adds this share of its cost
  function K.upCost(h, f) return round10(base(h) * UP * K.FIRMS[f][2] * (of(H.keyOf(h)).coupon and 0.9 or 1)) end
  local function extOf(id) for _, e in ipairs(K.EXT) do if e[1] == id then return e end end end
  function K.extCost(h, id, f) local e = extOf(id); return round10(math.max(e[5], base(h) * e[4]) * (f and K.FIRMS[f][2] or 1) * (f and of(H.keyOf(h)).coupon and 0.9 or 1)) end
  function K.has(h, id) local s = state[H.keyOf(h)]; return type(s) == "table" and type(s.ext) == "table" and s.ext[id] == true end
  function K.fits(h, id) return h.kind ~= nil and extOf(id)[6][h.kind] == true and (id ~= "jetty" or h.fits ~= nil) end      -- a jetty wants water
  function K.worth(h)                             -- what all of it adds to the price, and what wear and known faults take off
    local s, v = of(H.keyOf(h)), 0
    v = v + (s.up or 0) * UPWORTH * base(h)
    for id in pairs(s.ext or {}) do if extOf(id) then v = v + K.extCost(h, id) * EXTWORTH end end
    if on() then
      v = v - math.max(0, (s.wear or 0) - 20) / 100 * 0.25 * base(h)
      if A.looks and h.id then v = v - A.looks.sum(h) end
    end
    return A.rounded(v)
  end
  function K.whyNoBuild(h, cost)
    local s = of(H.keyOf(h))
    return A.busy() or A.toDo(h) and "Not before the work on it is done" or s.build and "The builders are at work" or A.have() < cost and "Not enough money" or nil
  end
  function K.build(h, what, f)                    -- "up" or an extension
    local cost = what == "up" and K.upCost(h, f) or K.extCost(h, what, f)
    local why = K.whyNoBuild(h, cost)
    why = why or A.pay(cost, {kind = "build", k = H.keyOf(h), what = what, firm = f, text = "Builders: " .. A.short(h)})
    if why then return A.say("no builders - " .. why) end
  end
  function A.DONE.build(d, ok)
    local h = A.byKey(d.k)
    if not h or of(d.k).build then return "back" end
    if not ok then return A.say("no builders - the bank did not book the payment") end
    local s, days = of(d.k), K.FIRMS[d.firm][3]
    s.build, s.coupon = {what = d.what, firm = d.firm, till = S.day() + days, days = days}, nil
    keep()
    A.say(K.FIRMS[d.firm][1] .. " - at work at " .. A.short(h) .. ", done at noon in " .. days .. " days")
  end
  function K.building(h) local s = state[H.keyOf(h)]; return type(s) == "table" and s.build or nil end
  K.keepWorks = keep
  local function built(k, s, h)
    local b = s.build
    if S.day() < b.till then return end
    if not b.late and math.random(100) <= K.FIRMS[b.firm][4] // (b.coffee and 2 or 1) then      -- whoever got coffee is careful
      b.late, b.till = true, S.day() + 1
      s.wear = math.min(100, (s.wear or 0) + 5)
      return A.letter("a small mishap", A.short(h) .. ": " .. K.FIRMS[b.firm][1] .. " hit a pipe. It is done tomorrow.", "up:" .. k)
    end
    s.build = nil
    if b.what == "up" then s.up, s.wear = (s.up or 0) + 1, math.max(0, (s.wear or 0) - 25)
    else s.ext = s.ext or {}; s.ext[b.what] = true end
    vh.note{kind = "receipt", title = A.short(h), text = (b.what == "up" and K.ups(h)[s.up] or extOf(b.what)[2]) .. ": finished", amount = A.money(A.value(h))}
  end

  -- ---------------------------------------------------------------- repairs
  local OWN, SHOP = 0.6, 0.4                      -- with your own hands; with a workshop corner
  function K.fixCost(h, id, own) return round10(A.looks.cost(h, id) * (own and (K.has(h, "workshop") and SHOP or OWN) or 1)) end
  function K.freshCost(h, own) return round10(base(h) * 0.06 * (of(H.keyOf(h)).wear or 0) / 100 * (own and (K.has(h, "workshop") and SHOP or OWN) or 1)) end
  function K.here(h) local ped, p = A.me(); local at = p and (h.land and h or H.door(h)); return at ~= nil and at ~= false and A.flat(p, at) <= math.max(30, h.r or 0) and not S.car(ped) and not H.wanted() end
  function K.whyNoFix(h, cost, own) return A.busy() or own and not K.here(h) and A.w(h, "On foot at this home only", "On foot at this place only") or own and H.busy() and "One moment" or A.have() < cost and "Not enough money" or nil end
  function K.fix(h, id, own)                      -- id: a fault, or "fresh" for the wear
    local cost = id == "fresh" and K.freshCost(h, own) or K.fixCost(h, id, own)
    local why = K.whyNoFix(h, cost, own) or A.pay(cost, {kind = "fix", k = H.keyOf(h), what = id, own = own, text = "Repairs: " .. A.short(h)})
    if why then return A.say("not repaired - " .. why) end
  end
  local function fixed(k, id)
    local h, s = A.byKey(k), of(k)
    if not h then return end
    if id == "fresh" then s.wear = 0 elseif A.looks then A.looks.fixed(h, id) end
    s.fixing = nil
    keep()
    A.say(A.short(h) .. " - repaired")
  end
  function A.DONE.fix(d, ok)
    local h = A.byKey(d.k)
    if not h then return "back" end
    if not ok then return A.say("not repaired - the bank did not book the payment") end
    if d.own then return H.labour("Repairs ...", K.has(h, "workshop") and 120 or 240, function() fixed(d.k, d.what) end) end
    local s = of(d.k)
    s.fixing = s.fixing or {}
    s.fixing[d.what] = true
    keep()
    A.say(A.short(h) .. " - somebody comes, done at noon tomorrow")
  end
  function K.fixing(h, id) local s = of(H.keyOf(h)); return s.fixing and s.fixing[id] == true end

  -- ---------------------------------------------------------------- what it costs to have one
  function K.costs(h)                             -- a day: running costs, insurance
    if not on() or h.kind == "room" or not h.kind then return 0, 0 end
    local s = of(H.keyOf(h))
    return math.ceil(base(h) * 0.001 * (K.has(h, "panels") and 0.5 or 1)), s.insured and math.max(5, math.ceil(base(h) * 0.0005 * ((K.has(h, "cameras") or K.has(h, "gate")) and 0.5 or 1))) or 0
  end
  function K.owe(k, sum) local s = of(k); s.acct = (s.acct or 0) + sum; keep() end      -- on the account of the home
  function K.account(k) return of(k).acct or 0 end
  function K.settle(rent)                         -- noon: the rent pays first -> what is left of it
    if not on() then return rent end
    for _, h in ipairs(H.all()) do
      local s = of(H.keyOf(h))
      local run, insured = K.costs(h)
      s.acct = (s.acct or 0) + run + insured
      local part = math.min(rent, s.acct)
      s.acct, rent = s.acct - part, rent - part
      if s.acct >= 100 then s.due = true end
    end
    keep()
    return rent
  end
  function K.pay(k)                               -- by hand, or when it has come together
    local h, sum = A.byKey(k), math.floor(K.account(k))
    if not h or sum < 1 then return end
    local why = A.pay(sum, {kind = "acct", k = k, text = "Running costs: " .. A.short(h)})
    if why then A.say("running costs not paid - " .. why) end
    return why
  end
  function A.DONE.acct(d, ok)
    local s = of(d.k)
    if not A.byKey(d.k) then return "back" end
    s.due = nil
    if ok then s.acct = math.max(0, (s.acct or 0) - d.sum); keep() end
  end
  function K.tick()                               -- one home after the other
    if A.busy() or H.busy() then return end
    for k, s in pairs(state) do
      if type(s) == "table" and s.due and A.byKey(k) then
        s.due = nil
        if A.economy() then
          local sum = math.floor(s.acct or 0)
          s.acct = s.acct - sum
          keep()
          return vh.emit("bill", {from = "Leonida Homes", what = "running costs: " .. A.short(A.byKey(k)):sub(1, 40), amount = sum})
        end
        K.pay(k)
        return
      end
    end
  end

  -- ---------------------------------------------------------------- insurance and burglars
  function K.insure(k) local s = of(k); s.insured = not s.insured or nil; keep() end
  function K.robbed(h, lost)                      -- burglars took LOST -> what they got after the cameras; the insurance sends half of it later
    local k = H.keyOf(h)
    if K.has(h, "cameras") then lost = lost // 2 end
    if of(k).insured and lost >= 2 then
      A.owe(lost // 2, "Insurance: " .. A.short(h))
      A.letter("your claim", A.short(h) .. ": we pay " .. A.money(lost // 2) .. " of what the burglars took.", "up:" .. k)
    end
    return lost
  end

  -- ---------------------------------------------------------------- the rent of a home, and guests by the night
  K.LEVELS = {{"Cheap", 1.3, 85}, {"Fair", 1.8, 60}, {"Dear", 2.5, 32}}      -- times the usual rent, % that somebody comes with three stars
  local PRAISE = {"Everything was as in the pictures.", "The neighbours said hello. We come back.", "Clean, quiet, and good coffee next door."}
  local SCOLD = {"The paint has seen better days.", "Something drips at night.", "We expected more for the money."}
  function K.guests(h) return of(H.keyOf(h)).guests end
  function K.setGuests(h, level)                  -- nil: no more guests
    local s = of(H.keyOf(h))
    if not level then s.guests = nil else s.guests = s.guests or {stars = 3, stays = 0, notes = {}}; s.guests.level = level end
    keep()
  end
  function K.stars(h)                             -- what a guest would give now: 1 to 5
    local s = of(H.keyOf(h))
    local v = 3.6 + (s.up or 0) * 0.5 + (H.has(h, "bed") and 0.3 or 0) + (H.has(h, "kitchen") and 0.3 or 0) - math.max(0, (s.wear or 0) - 20) / 25
    if on() and A.looks and h.id then for _, f in ipairs(A.looks.known(h)) do v = v - (f.id == "noise" and 0.5 or 0.7) end end
    local g = s.guests
    return math.max(1, math.min(5, v - (g and g.level == 3 and 0.4 or g and g.level == 1 and -0.3 or 0)))
  end
  function K.rent(h, rent)                        -- RENT: what it would bring with a tenant, or as usual
    local s = of(H.keyOf(h))
    local plus = 1 + (s.up or 0) * 0.05 + (K.has(h, "studio") and 0.25 or 0)
    local g = s.guests
    if not g then return math.floor(rent * plus) end
    local usual, level = H.people and H.people.base(h) or rent, K.LEVELS[g.level or 2]
    if math.random(100) > level[3] + (g.stars - 3) * 15 then g.last = 0; return 0 end
    local got = K.stars(h) + (math.random() - 0.5)
    local note = math.max(1, math.min(5, math.floor(got + 0.5)))
    g.stars, g.stays = (g.stars * math.min(9, g.stays + 1) + note) / (math.min(9, g.stays + 1) + 1), g.stays + 1
    table.insert(g.notes, 1, {note, note >= 4 and PRAISE[math.random(#PRAISE)] or SCOLD[math.random(#SCOLD)]})
    g.notes[6] = nil
    s.wear = on() and math.min(100, (s.wear or 0) + 1.5) or s.wear
    if on() and math.random(100) <= 5 then
      local harm = round10(base(h) * 0.004)
      if s.insured then A.letter("a broken lamp", A.short(h) .. ": your guests broke something. The insurance pays it.", "up:" .. H.keyOf(h))
      else s.acct = (s.acct or 0) + harm; A.letter("a broken lamp", A.short(h) .. ": your guests broke something, " .. A.money(harm) .. ". It is on the account of the home.", "up:" .. H.keyOf(h)) end
    end
    local clean = math.min(S.cost(25), usual)
    g.last = math.max(0, math.floor(usual * plus * level[2]) - clean)
    return g.last
  end

  -- ---------------------------------------------------------------- letters, the address, a housewarming
  local POST = {                                  -- sender, text, what it does
    {"Next door", "Welcome to the street! The bins go out on Monday.", nil},
    {"Building market", "For new owners: 10 % off your next work with any firm.", "coupon"},
    {"Leonida Homes", "We have buyers for homes like yours. Look at the page Sell in the app.", nil},
    {"The city", "The street is swept on Thursday. Please do not park at the kerb.", nil},
    {"A child from the street", "We play ball on Sunday. If a window breaks, it was the wind.", nil},
  }
  function K.letters(k) local s = state[k]; local c = 0; for _, p in ipairs(type(s) == "table" and s.post or {}) do if not p.read then c = c + 1 end end return c end
  function K.post(k, from, text, gift)
    local s = of(k)
    s.post = s.post or {}
    table.insert(s.post, 1, {from = from, text = text, gift = gift, day = S.day()})
    s.post[9] = nil
    keep()
  end
  function K.read(k)                              -- all of them; a coupon counts once it is read
    local s = of(k)
    for _, p in ipairs(s.post or {}) do
      if not p.read and p.gift == "coupon" then s.coupon = true end
      p.read = true
    end
    keep()
  end
  function K.open(k)
    local s = of(k)
    local p = s.post and s.post[1]
    if not p then return A.say("the letterbox is empty") end
    K.read(k)
    vh.note{title = p.from, text = p.text, seconds = 10}
    if vh.has("phone_open") and #s.post > 1 then vh.phone_open("estate", "post:" .. k) end
  end
  function K.address() return address and A.byKey(address) and address or nil end
  local function tellAddress()                    -- for whoever shows your papers
    local h = K.address() and A.byKey(address)
    if h then vh.emit("address", {from = "home", name = A.short(h), area = h.area}) end
  end
  vh.on("docs_ask", tellAddress)
  function K.setAddress(k)
    address = k
    A.save("address", k)
    tellAddress()
    A.letter("your new address", "Your papers name " .. A.short(A.byKey(k)) .. " now.", "up:" .. k)
  end
  K.WARM = 120
  function K.whyNoWarming(h)
    local s = of(H.keyOf(h))
    if s.warmed or not s.bought or S.day() - s.bought > 14 then return "Within two weeks after you bought it, once" end
    return not K.here(h) and "On foot at this home only" or S.hour() < 15 and "From 15:00 on" or (vh.cash() or 0) < S.cost(K.WARM) and "Not enough money" or nil
  end
  function K.warming(h)                           -- everybody from next door; it lasts
    if K.whyNoWarming(h) then return end
    local ok, why = vh.cash_take(S.cost(K.WARM))
    if not ok then return A.say("no party - " .. tostring(why)) end
    vh.emit("expense", {from = "home", what = "a housewarming", sum = S.cost(K.WARM), kind = "fun"})
    local k = H.keyOf(h)
    of(k).warmed = true
    local a, b = "Next door", nil
    if A.P then a, b = A.P.neighbour(k, 1), A.P.neighbour(k, 2); A.P.mood(k, 25) end
    vh.emit("calm", {by = 0.3})
    vh.emit("fed", {food = 0.4, drink = 0.4})
    K.post(k, a, "What a nice evening! The cake tin is yours, keep it.", nil)
    A.say("a housewarming with " .. a .. (b and " and " .. b or "") .. ". They like you now")
    if A.P then A.P.guests(h) end
  end
  -- ---------------------------------------------------------------- when it comes, day by day, and goes
  function K.bought(h)
    local k = H.keyOf(h)
    state[k] = {wear = h.kind == "room" and 0 or h.worn and 40 or math.random(5, 20), bought = S.day()}
    keep()
    if h.kind ~= "room" and not h.land then K.post(k, POST[1][1], POST[1][2]) end
  end
  function K.again()
    local day = S.day()
    for _, s in pairs(state) do
      if s.build and s.build.till > day + s.build.days then s.build.till = day + s.build.days end
      if s.bought and s.bought > day then s.bought = day end
      if s.ask and s.ask.till > day + 2 then s.ask.till = day + 2 end      -- grounds.lua: who asks for the place
      if s.walked and s.walked > day then s.walked = nil end
    end
    keep()
  end
  function K.renewed(k) of(k).wear = 0; keep() end      -- the last job of a home that needed work
  function K.noted(k, back) if back then state[k] = back; keep() end return state[k] end      -- for the receipts
  function K.forget(k)
    state[k] = nil
    if address == k then address = nil; vh.store.delete("address") end
    if A.looks then A.looks.gone(k) end
    keep()
  end
  function K.noon()
    for _, h in ipairs(H.all()) do
      local k = H.keyOf(h)
      local s = of(k)
      if s.build then built(k, s, h) end
      if s.fixing then local list = s.fixing; for id in pairs(list) do fixed(k, id) end end
      if on() and h.kind and h.kind ~= "room" then
        s.wear = math.min(100, (s.wear or 0) + (A.P and A.P.tenant(k) and 1 or 0.6))
        if s.bought and not h.land and math.random(100) <= 14 then local p = POST[math.random(2, #POST)]; K.post(k, p[1], p[2], p[3]) end
      end
    end
    keep()
  end
  return K
end

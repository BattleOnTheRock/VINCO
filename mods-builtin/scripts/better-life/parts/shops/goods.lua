-- Shelves: supermarket, snack bar, restaurant, bar, pharmacy, electronics, and the shops you walk into, from the café to the hairdresser. What lies there are goods of the game (vh.goods, in the
-- language of the game: into the bag with vh.give_item) and things of our own that are eaten, drunk or used on the spot ("fed",
-- "medicine", "calm"). prices.txt holds both, with every price and rule.
return function(vh, H)
  local G = {}
  local my, S, cfg, P, T = H.my, H.S, H.cfg, H.people, H.till
  my.gadgets = type(my.gadgets) == "table" and my.gadgets or {}

  -- ---------------------------------------------------------------- prices.txt
  local R = {kind = {}, area = {}, group = {}, good = {}, own = {}, only = {}, never = {}, more = {}}
  G.rules = R
  for line in (vh.read_file("prices.txt") or ""):gmatch("[^\r\n]+") do
    if line:sub(1, 1) ~= "#" then
      local f = {}
      for x in (line .. "|"):gmatch("%s*(.-)%s*|") do f[#f + 1] = x end
      local what, id = f[1], f[2]
      if what == "kind" and tonumber(f[3]) then
        local groups = {}
        for g in (f[4] or ""):gmatch("%S+") do groups[#groups + 1] = g end
        R.kind[id] = {factor = tonumber(f[3]), groups = groups}
      elseif what == "area" and tonumber(f[3]) then R.area[id] = tonumber(f[3])
      elseif what == "group" and tonumber(f[3]) then R.group[id] = {base = tonumber(f[3]), name = f[4] or id}
      elseif what == "good" and tonumber(id) and tonumber(f[3]) then R.good[math.tointeger(tonumber(id))] = tonumber(f[3])
      elseif (what == "only" or what == "not") and f[4] then      -- which goods of a group this kind of shop has, or has not; * for every kind
        local set, to = {}, what == "only" and R.only or R.never
        for h in f[4]:gmatch("%S+") do if tonumber(h) then set[math.tointeger(tonumber(h))] = true end end
        for k in id:gmatch("%S+") do to[k .. " " .. f[3]] = set end
      elseif what == "more" and tonumber(f[3]) and f[5] then
        R.more[id] = R.more[id] or {}
        table.insert(R.more[id], {hash = math.tointeger(tonumber(f[3])), group = f[4], name = f[5]})
      elseif what == "own" and tonumber(f[4]) and f[6] and H.BY[id] then
        local a = {id = f[3], price = tonumber(f[4]), group = f[5], name = f[6]}
        for k, x in (f[7] or ""):gmatch("(%w+)=(%S+)") do a[k] = tonumber(x) or x end
        R.own[id] = R.own[id] or {}
        table.insert(R.own[id], a)
      else H.log("prices.txt: a line that does not fit: %s", line:sub(1, 80)) end
    end
  end
  local LEVEL = {0.75, 1, 1.35}
  function G.area(place)                           -- the dearest part of town that fits; prices are made for the place, not for you
    if place.factor then return place.factor end
    local best = 1
    if vh.has("street") then
      local at = {x = place.x, y = place.y, z = place.z or 10}
      local names, one = {vh.street(at)}, nil
      for i = 3, 4 do one = names[i] and R.area[names[i]] if one and (best == 1 or one > best) then best = one end end
      place.factor = best
    end
    return best
  end
  function G.price(base, kind, place) return math.max(1, math.floor(base * (R.kind[kind] and R.kind[kind].factor or 1) * G.area(place) * (LEVEL[cfg.price] or 1) + 0.5)) end

  -- ---------------------------------------------------------------- what is there today
  local GROUP_MOST, LINES_MOST, EACH = 14, 8, 10
  local function special(seed, a)                  -- one thing in nine is a special of the day, one in eleven is gone
    if a.does then return end
    if cfg.specials and seed % 9 == 0 then a.old = a.price; a.price = math.max(1, math.floor(a.price * 0.7 + 0.5)); if a.price == a.old then a.old = nil end end
    if cfg.soldout and not a.old and (seed // 100) % 11 == 0 then a.gone = true end
  end
  function G.stock(kind, place)                    -- answers the list, and whether the game's goods are still being read
    local list, wait = {}, false
    local day, spot = S.day(), place.key
    for _, o in ipairs(R.own[kind] or {}) do
      if not (o.alcohol and not cfg.alcohol) then
        local a = {}
        for k, x in pairs(o) do a[k] = x end
        a.price, a.here = G.price(o.price, kind, place), true
        special(H.mix(spot, day, a.id), a)
        list[#list + 1] = a
      end
    end
    for _, m in ipairs(vh.has("goods") and R.more[kind] or {}) do      -- goods of the game that it puts in no group
      local rule = R.group[m.group] or {base = 10, name = m.group}
      local a = {id = string.format("%X", m.hash), hash = m.hash, name = m.name, group = rule.name, from = m.group, price = G.price(R.good[m.hash] or rule.base, kind, place)}
      special(H.mix(spot, day, a.id), a)
      list[#list + 1] = a
    end
    for _, g in ipairs(R.kind[kind] and R.kind[kind].groups or {}) do
      local goods, why
      if vh.has("goods") then goods, why = vh.goods(g) end
      if not goods then wait = wait or why == "reading" end
      local some, only, never, all = {}, R.only[kind .. " " .. g], R.never[kind .. " " .. g], R.never["* " .. g]
      for _, i in ipairs(goods or {}) do if i.name and i.name ~= "" and (not only or only[i.hash]) and not (never and never[i.hash]) and not (all and all[i.hash]) then some[#some + 1] = {i = i, rank = H.mix(spot, string.format("%X", i.hash))} end end      -- each shop carries its own part of all there is
      table.sort(some, function(a, b) return a.rank < b.rank end)
      for n = 1, math.min(GROUP_MOST, #some) do
        local i, rule = some[n].i, R.group[g] or {base = 10, name = g}
        local a = {id = string.format("%X", i.hash), hash = i.hash, name = i.name, group = rule.name, from = g,
          price = G.price(R.good[i.hash] or rule.base * (0.6 + i.hash % 81 / 100), kind, place)}
        special(H.mix(spot, day, a.id), a)
        list[#list + 1] = a
      end
    end
    return list, wait
  end
  local function fill(v)
    local list, wait = G.stock(v.k.id == "pump" and "snack" or v.k.id, v.place)
    if v.stock and wait then return end
    v.stock, v.reading, v.basket = list, wait, v.basket or {}
    local f = P.factor(v)
    local kept = v.k.staff ~= false and P.regular(P.of(v.place))
    for _, a in ipairs(list) do
      if f ~= 1 then a.price = math.max(1, math.floor(a.price * f + (f > 1 and 0.99 or 0.5))) end
      if a.gone and kept then a.gone, a.kept = nil, true end      -- something is always put aside for them
      if a.does and my.gadgets[a.does] then a.owned = true end
    end
  end
  function G.fresh(v) if not v.paying then v.stock = nil; fill(v); H.refresh() end end
  vh.on("goods_changed", function() local v = H.visit if v and v.stock and v.reading then G.fresh(v) end end)

  local function lines(v)                          -- what is in the basket, and what it comes to
    local out, sum = {}, 0
    for _, a in ipairs(v.stock or {}) do
      local c = v.basket[a.id] or 0
      if c > 0 then out[#out + 1] = {a = a, n = c, sum = a.price * c}; sum = sum + a.price * c end
    end
    local off = 0
    if v.k.staff ~= false and cfg.stamps and P.of(v.place).stamps >= 10 and sum > 0 then off = math.min(10, sum - 1) end      -- a full stamp card
    return out, sum - off, off
  end
  G.lines = lines
  local MEDICINE = {[0x3ADCAB33] = 2}              -- packs a day
  local function taken(a) local m = my.medicine return m and m.day == S.day() and m[a.id] or 0 end
  function G.lock(v, a)                            -- why this cannot be bought now, or nil
    if a.owned then return "You have it already" end
    if a.gone then return "Sold out today" end
    if a.alcohol and cfg.enough and (tonumber(P.body().drunk) or 0) >= 0.6 then return "You have had enough. Have some water, or come back later" end
    if a.hash and MEDICINE[a.hash] and cfg.medicine and taken(a) >= MEDICINE[a.hash] then return "Two packs a day. Come back tomorrow, or see a doctor" end
  end
  local function most(a) return a.does and 1 or a.hash and MEDICINE[a.hash] and cfg.medicine and math.max(0, MEDICINE[a.hash] - taken(a)) or a.alcohol and 3 or EACH end
  local function change(v, a, c)
    if v.paying then return end
    c = math.floor(H.clamp(tonumber(c) or 0, 0, most(a)))
    if c > 0 and (v.basket[a.id] or 0) == 0 then
      local kinds = 0
      for _, x in pairs(v.basket) do if x > 0 then kinds = kinds + 1 end end
      if kinds >= LINES_MOST then return H.tell("Eight different things at a time, the bag is full") end
    end
    v.basket[a.id] = c > 0 and c or nil
    H.refresh()
  end

  -- ---------------------------------------------------------------- the till
  local function bagOf() local p = S.me() local inv = p and H.n("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", p) return inv and inv ~= 0 and inv or nil end
  G.bagOf = bagOf
  function G.count(inv, hash) return inv and math.tointeger(tonumber((H.n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", inv, hash, false)))) or nil end
  -- The game puts a thing into the bag a moment later, one after the other. So it is counted, and what never came is paid back.
  local open = 0
  function G.waiting() return open end             -- how many purchases are still being counted
  local function watch(list)
    if #list == 0 then return end
    local tries = 0
    open = open + 1
    local function again()
      tries = tries + 1
      local inv = bagOf()
      for i = #list, 1, -1 do
        local w = list[i]
        local now = inv == w.inv and G.count(inv, w.hash) or nil
        if now then w.most = math.max(w.most or 0, now) end      -- what was there once came: eaten or given away since, it is not paid back
        if now == nil or now >= w.before + w.n then table.remove(list, i)      -- it is there; or it cannot be told any more, then the game's yes counts
        elseif tries >= 8 then
          local missing = w.n - math.max(0, w.most - w.before)
          H.log("%s: %d of %d never came, %d dollars back", w.name, missing, w.n, w.price * missing)
          T.back(w.price * missing, "Not handed over: " .. w.name)
          table.remove(list, i)
        end
      end
      if #list > 0 then vh.after(H.pace, again) else open = open - 1 end
    end
    vh.after(H.pace, again)
  end
  local function hand(got, share)                  -- share: what of the price was really paid (a stamp card)
    local eat, some, list = {food = 0, drink = 0, alcohol = 0, cold = 0, calm = 0, clean = 0}, false, {}
    local must = {}
    for _, l in ipairs(got) do
      local a = l.a
      if a.does then
        my.gadgets[a.does] = true
        H.receipts.bought("gadget", l.sum, a.name:match("^[^:]+"), {id = a.does}, "gadget-" .. a.does)
      elseif a.here then
        for _, k in ipairs({"food", "drink", "alcohol", "cold", "calm", "clean"}) do eat[k] = eat[k] + (a[k] or 0) * l.n end
        some = true
        if a.kind and (not eat.kind or a.kind == "meal") then eat.kind = a.kind end
        eat.what = eat.what or a.name
      else
        local inv = bagOf()
        local before = G.count(inv, a.hash)
        local ok, why = vh.give_item(a.hash, l.n)
        if not ok then H.log("%s not given: %s", a.name, tostring(why)); T.back(l.sum * share, "Not handed over: " .. a.name)
        else
          if MEDICINE[a.hash] then
            if not my.medicine or my.medicine.day ~= S.day() then my.medicine = {day = S.day()} end
            my.medicine[a.id] = (my.medicine[a.id] or 0) + l.n
          end
          if before then list[#list + 1] = {hash = a.hash, n = l.n, before = before, inv = inv, price = a.price * share, name = a.name}; must[#must + 1] = {hash = a.hash, n = l.n, count = before + l.n, price = a.price * share} end
        end
      end
    end
    if some then
      if eat.food + eat.drink + eat.alcohol > 0 then vh.emit("fed", {food = math.min(1, eat.food), drink = math.min(1, eat.drink), alcohol = math.min(0.5, eat.alcohol), kind = eat.kind, what = eat.what}) end
      if eat.cold > 0 then vh.emit("medicine", {cold = eat.cold}) end
      if eat.calm > 0 then vh.emit("calm", {by = math.min(0.4, eat.calm)}) end
      if eat.clean > 0 then vh.emit("washed", {from = H.ID}) end
    end
    watch(list)
    H.save()
    return must
  end
  G.hand = hand
  local OF = {food = "food", snack = "food", cafe = "food", bar = "fun", pharmacy = "health", market = "food", pump = "food", fast = "food", liquor = "fun", vape = "fun", gifts = "fun", books = "fun", salon = "health", tattoo = "fun"}
  function G.pay(v)
    if v.paying then return end
    local got, sum, off = lines(v)
    if #got == 0 then return H.tell("There is nothing in the basket") end
    local drink = 0
    for _, l in ipairs(got) do
      local no = G.lock(v, l.a)
      if no then return H.tell(l.a.name .. ": " .. no, "bad") end
      drink = drink + (l.a.alcohol or 0) * l.n
    end
    if cfg.enough and drink > 0.5 then return H.tell("That is too much for one evening. Take less", "bad") end
    v.paying = true
    local why = T.pay{sum = sum, what = v.place.name, kind = OF[v.k.id], how = v.how, done = function(ok, no)
      v.paying = nil
      if not ok then return P.broke(v, no) end
      local text = {}
      for i, l in ipairs(got) do text[i] = {text = l.a.name, right = H.money(l.sum), sub = l.n > 1 and l.n .. " x " .. H.money(l.a.price) or nil} end
      if off > 0 then text[#text + 1] = {text = "Stamp card", right = "-" .. H.money(off)}; P.of(v.place).stamps = 0 end
      v.receipt = {title = v.place.name, lines = text, total = H.money(sum)}
      v.basket = {}
      P.bought(v, sum, got[1].a.here and got[1].a.name or nil)
      local must = hand(got, sum / (sum + off))
      vh.note{kind = "receipt", title = v.place.name, text = #got == 1 and got[1].a.name or #got .. " things", amount = "- " .. H.money(sum)}
      if H.visit == v then G.fresh(v) end
      return #must > 0 and {items = must} or nil
    end}
    if why then v.paying = nil; return P.broke(v, why) end
    if v.paying then H.tell("The card is being checked ...") end
  end

  -- ---------------------------------------------------------------- the page
  local function item(v, a)
    local lock = G.lock(v, a)
    return {text = a.name, price = a.price, old_price = a.old, picture = a.hash or a.pic and "good_" .. a.pic or nil, sub = a.here and not a.does and "Here and now" or a.does and "Yours to keep" or nil,
      tag = a.old and "Special" or a.kept and "Kept for you" or a.owned and "Yours" or nil, lock = lock, why = lock, count = v.basket[a.id] or 0,
      on_count = function(c) change(v, a, c) end, on = function() if not lock then change(v, a, (v.basket[a.id] or 0) < most(a) and (v.basket[a.id] or 0) + 1 or 0) end end}
  end
  function G.view(v, path)
    if not v.stock or v.reading then fill(v) end
    local names, seen = {}, {}
    for _, a in ipairs(v.stock) do if not seen[a.group] then seen[a.group] = true; names[#names + 1] = a.group end end
    local at = path:match("^g(%d+)$")
    at = at and names[tonumber(at)]
    local got, sum, off = lines(v)
    local p = {title = v.place.name, groups = {}}
    for i, g in ipairs(names) do p.groups[i] = {text = g, open = "g" .. i, on = g == at} end
    local bill = {}
    for i, l in ipairs(got) do bill[i] = {text = l.a.name, sub = l.n > 1 and l.n .. " x " .. H.money(l.a.price) or nil, right = H.money(l.sum)} end
    if off > 0 then bill[#bill + 1] = {text = "Stamp card", right = "-" .. H.money(off)} end
    p.basket = {lines = bill, total = H.money(sum), why = #got == 0 and "The basket is empty" or T.why(sum, v.how), pay = function() G.pay(v) end}
    if at then
      for _, a in ipairs(v.stock) do if a.group == at then p[#p + 1] = item(v, a) end end
    else
      for _, a in ipairs(v.stock) do if a.old and #p < 4 then p[#p + 1] = item(v, a) end end
      if #p > 0 then table.insert(p, 1, {kind = "section", text = "Specials of the day"}) end
      p[#p + 1] = {kind = "section", text = "On the shelves"}
      for i, g in ipairs(names) do p[#p + 1] = {text = g, open = "g" .. i} end
      if #names == 0 then p[#p + 1] = {kind = "text", text = v.reading and "The shelves are being filled. One moment." or "The shelves are empty today."} end
    end
    p[#p + 1] = {kind = "section", text = "At the till"}
    p[#p + 1] = T.ways(v)
    if v.k.staff ~= false then
      p[#p + 1] = P.talkRow(v)
      local _, note = P.factor(v)
      if note then p[#p + 1] = {kind = "text", tone = "quiet", text = note} end
    end
    p[#p + 1] = {kind = "text", tone = "quiet", text = H.fresh(H.economyAt or -1e9, 60000) and "Prices without tax. Economy adds it." or "Prices without tax."}
    return p
  end
  function G.special(v)
    if not v.stock then fill(v) end
    for _, a in ipairs(v.stock) do if a.old then return a.name .. ". Only " .. H.money(a.price) .. " today." end end
  end
  vh.on("economy", function() H.economyAt = vh.ticks() end)
  for _, id in ipairs({"market", "snack", "food", "bar", "pharmacy", "electronics", "cafe", "fast", "liquor", "vape", "gifts", "books", "tools", "wear", "salon", "tattoo"}) do
    local k = H.BY[id]
    k.view, k.special, k.fresh, k.enter = G.view, G.special, G.fresh, function(v) v.basket, v.stock = {}, nil end
  end
  -- The bargain finder: specials of the shops around you, for the part's page.
  local found, foundAt = "", -1e9
  function G.bargains()
    if my.gadgets.finder and H.fresh(foundAt, 15000) then return found end
    local p = S.me() and S.pos(S.me())
    if not my.gadgets.finder then return "needs the Bargain finder of an electronics shop" end
    if not p then return "-" end
    local out = {}
    for _, s in ipairs(H.places()) do
      if #out >= 3 then break end
      if R.own[s.kind] or R.kind[s.kind] and #R.kind[s.kind].groups > 0 then
        for _, a in ipairs((G.stock(s.kind, s))) do if a.old then out[#out + 1] = a.name .. " " .. H.money(a.price) .. " (" .. s.name .. ")" break end end
      end
    end
    found, foundAt = #out > 0 and table.concat(out, ", ") or "nothing special around here", vh.ticks()
    return found
  end
  return G
end

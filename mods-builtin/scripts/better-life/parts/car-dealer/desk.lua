-- Car dealers, the desk: the same pages twice, as a screen in the house (vh.screen) and as the app Showroom on the phone.
--   ""        the houses you know, your contracts        h:<house>  what stands there
--   c:<car>   one car: looks, price, bargaining, your old car, how you pay, and the pen
--   x:<car>   which of your cars you give for it         k:<ref>    a contract, and what there is to do about it

return function(vh, H)
  local K = {}
  local S, P, D, A = H.S, H.folk, H.deal, H.after
  local money, inHouse = H.money, nil            -- inHouse: the house whose screen is open
  local function add(p, i) p[#p + 1] = i return i end
  local function press(why, who) if why then H.note(who or "Car dealers", why, "error") return false, why end return true end
  local function houseOf(id) for _, h in ipairs(P.HOUSES) do for _, o in ipairs(H.stock(h)) do if o.id == id then return h end end end end
  local function find(id)                        -- the house and the deal of a car
    local d = H.my().deals[id]
    local h = d and P.BY[d.house] or id:match("^rudy%-") and P.RUDY or houseOf(id)
    return h, h and (d or H.dealOf(h, id))
  end
  K.find = find

  local HOW = {{"cash", 0, "All at once"}, {"loan", 5, "5 instalments"}, {"loan", 10, "10 instalments"}, {"loan", 20, "20 instalments"}, {"lease", 10, "Lease, 10 days"}, {"lease", 20, "Lease, 20 days"}}
  local function wayWhy(h, deal, how, terms)      -- why this way of paying is not to be had
    if how == "cash" then return end
    if h.yard then return "He takes cash and nothing else" end
    if not terms then return "The bank does not answer" end
    if terms.no then return terms.no end
    if how == "lease" and deal.swap then return "A lease goes without a part exchange" end
    if how == "lease" and deal.o.kind ~= "new" then return "Only new cars are leased" end
    if D.price(h, deal) - (deal.swap and deal.swap.off or 0) < terms.least then return "Not under " .. money(terms.least) end
  end
  local function kindText(o) return o.kind == "new" and "New" or o.kind == "used" and "Used, " .. H.miles(o.miles) or H.miles(o.miles) .. ", as seen" end

  local function pageHouse(h, screen)
    local g = H.garage()
    local p = {title = h.place, sub = h.who, person = {name = h.who, says = P.greet(h)}, right = money(vh.cash() or 0)}
    if not g then add(p, {kind = "text", tone = "warn", text = H.noMarket() .. "."}) return p end
    local m = P.of(h)
    if m.cold and S.day() < m.cold then add(p, {kind = "text", tone = "warn", text = h.who .. " does not deal with you for another " .. H.days(m.cold - S.day()) .. "."}) return p end
    if screen then p.groups = {{id = "new", text = "New"}, {id = "used", text = "With a history"}} else add(p, {kind = "text", text = h.who .. ": " .. P.greet(h)}) add(p, {kind = "text", tone = "quiet", text = P.knows(h)}) end
    local swap                                    -- your best car, for the bars
    for _, c in ipairs(g.cars) do if c.class and not c.why and (not swap or c.worth > swap.worth) then swap = c end end
    local stock = H.stock(h)
    table.sort(stock, function(a, b) if a.price ~= b.price then return a.price < b.price end return a.id < b.id end)
    for _, o in ipairs(stock) do
      local d = H.my().deals[o.id]
      local price = d and D.price(h, d) or D.round(o.price * (1 - P.regular(h)))
      add(p, {text = o.name, sub = (D.KINDS[o.class] or D.KINDS.every)[1] .. ", " .. kindText(o), right = not screen and money(price) or nil, picture = o.model, price = price, old_price = price < o.price and o.price or nil, bars = D.bars(o, swap),
        tag = K.tip == o.id and "Their tip" or d and (d.driven and "Driven" or d.less > 0 and "Bargained") or nil, group = o.kind == "new" and "new" or "used", open = "c:" .. o.id})
    end
    if #stock == 0 then add(p, {kind = "text", text = "Nothing today. Come back in some days."}) end
    return p
  end

  local function pageCar(id, screen)
    local h, deal = find(id)
    if not deal then return {title = "Showroom", {kind = "text", text = "That car is gone."}} end
    local g, o = H.garage(), deal.o
    local terms = g and g.terms
    local face = screen or h.yard or not H.floor.known(h)      -- bargaining is done face to face, where there is a face to go to
    local away = not face and "Go there: that is done face to face" or nil
    -- A paper is changed only by a word of Market that is new: an old one may still call your car held by a booking that is long over,
    -- and without any word nobody knows the terms or whether the car is yours (until 2026-12-26 a page drawn in the second after a
    -- load, before Market had answered, took the part exchange and the instalments out of the paper).
    local fresh = H.fresh()
    if fresh and wayWhy(h, deal, deal.how, terms) then deal.how, deal.days = "cash", nil end
    local row = deal.swap and H.car(deal.swap.id)
    if deal.swap and fresh then
      local off, no = 0, not row and "gone" or nil
      if row then off, no = D.swapOff(h, row, D.price(h, deal)) end
      if no then deal.swap = nil else deal.swap.off = off end
    end
    local s, busy = D.sum(h, deal, terms), deal.signed and "The bank is booking your payment" or nil
    local p = {title = o.name, sub = h.place, person = {name = h.who, says = deal.says or P.temper(h).push and "You have an eye for it. That is the one everybody asks for." or "Ask me whatever you like."}, right = money(vh.cash() or 0), receipt = A.receipt()}
    add(p, {kind = "card", text = (D.KINDS[o.class] or D.KINDS.every)[1], right = money(s.price), sub = o.name, picture = o.model, price = s.price, old_price = s.price < o.price and o.price or nil, bars = D.bars(o, row), tag = o.kind == "new" and "New" or nil,
      fields = {{"Price", money(s.price)}, {"Top speed", "about " .. H.speed(o.mph)}, {"Condition", o.state .. " %"}, {"Driven", H.miles(o.miles)}, {"Warranty", D.WARRANTY[o.kind] > 0 and H.days(D.WARRANTY[o.kind]) or "none"}}})
    if deal.why then add(p, {kind = "text", tone = "warn", text = deal.why .. "."}) end
    for _, f in ipairs(o.faults) do
      local hid = false
      for _, x in ipairs(o.hidden) do hid = hid or x == f end
      if not hid then add(p, {text = D.FAULTS[f].text, sub = h.who .. " says so, and it is in the price", tone = "warn"}) end
    end
    for f in pairs(deal.known) do add(p, {text = D.FAULTS[f].text, sub = "You found it. It speaks for a lower price", tone = "warn"}) end
    add(p, {kind = "section", text = "Look at it"})
    add(p, {text = "Have it brought outside", sub = "You may drive it for three minutes", right = deal.driven and "driven" or deal.looked and "seen" or nil, why = busy or H.closed() or H.noMarket() or away or H.floor.showWhy(), on = function() H.floor.show(h, deal) return true end})
    if h.yard then
      add(p, {text = "Bring somebody who knows engines", sub = "Ines looks at all of it", right = "$120", why = busy or deal.checked and "She has looked at it" or (vh.cash() or 0) < 120 and "Not enough money in the wallet" or H.closed(), on = function() return press(H.floor.expert(deal)) end})
      add(p, {text = "I want it in writing", sub = "Costs a little more. The court likes paper", right = deal.written and "yes" or "+ 3 %", why = busy or deal.written and "He writes it down" or nil, on = function() deal.written = true H.save() return true end})
    end
    add(p, {kind = "section", text = "The price"})
    for _, w in ipairs({{"less", "That is too much"}, {"rival", "Another house is cheaper"}, {"walk", "Get up and go"}}) do
      add(p, {text = w[2], right = D.odds(h, deal, w[1]) .. " in 100", why = busy or away or (deal.asked >= 4 or deal.final) and "That was the last word" or nil, confirm = w[1] == "walk" and "Nobody may run after you. Then this car is off the table until tomorrow." or nil, on = function() return H.floor.bargain(h, deal, w[1]) end})
    end
    if not h.yard then add(p, {text = "Then throw something in", sub = #deal.extras > 0 and K.extras(deal) or "Instead of money", why = busy or away or #deal.extras >= (P.temper(h).extra and 2 or 1) and "That is all there is" or nil, on = function() return H.floor.extra(h, deal) end}) end
    add(p, {kind = "section", text = "Your old car"})
    add(p, {text = deal.swap and deal.swap.name or "Give one in part exchange", sub = deal.swap and (row and row.past or "Taken off the price") or "They look at what it went through", right = deal.swap and "- " .. money(deal.swap.off) or nil, open = "x:" .. id, why = busy or h.yard and "He does not take any" or nil})
    add(p, {kind = "section", text = "How you pay"})
    for _, w in ipairs(HOW) do
      local on = deal.how == w[1] and (deal.days or 0) == w[2]
      local why = wayWhy(h, deal, w[1], terms)
      local t = not why and D.sum(h, {ref = deal.ref, o = o, less = deal.less, written = deal.written, swap = deal.swap, how = w[1], days = w[2]}, terms)
      add(p, {text = w[3], sub = t and t.each and "Then " .. money(t.each) .. " a day" .. (t.keep and ", and " .. money(t.keep) .. " to keep it" or ", " .. money(t.total) .. " in all") or nil, right = on and "chosen" or t and money(t.now) or nil, tone = on and "good" or nil, why = busy or why,
        on = function() deal.how, deal.days = w[1], w[2] > 0 and w[2] or nil H.save() return true end})
    end
    local lines = {{text = o.name, right = money(o.price)}}
    if s.price < o.price then lines[2] = {text = P.regular(h) > 0 and "Bargained, and a price for regulars" or "Bargained", right = "- " .. money(o.price - s.price)} end
    if deal.swap then lines[#lines + 1] = {text = deal.swap.name .. " in exchange", right = "- " .. money(s.off)} end
    if s.each then lines[#lines + 1] = {text = "Then " .. s.days .. " times", right = money(s.each)} end
    local why = busy or H.closed() or H.noMarket() or g and g.busy and "One moment, the bank is busy" or K.poor(s.now)
    local function pen() return press(H.sign(h, deal), h.who) end
    local sure = "Sign for " .. money(s.now) .. (s.each and " now and " .. s.days .. " times " .. money(s.each) or "") .. "?" .. (deal.driven and "" or " You have not driven it.") .. (h.yard and not deal.written and " Nothing is in writing." or "")
    if screen then p.basket = {lines = lines, total = s.now, pay = pen, button = "Sign", confirm = sure, why = why}
    else
      add(p, {kind = "section", text = "The contract"})
      for _, l in ipairs(lines) do add(p, {text = l.text, right = l.right}) end
      add(p, {kind = "button", text = "Sign, " .. money(s.now) .. " now", confirm = sure, why = why, on = pen})
    end
    return p
  end
  function K.extras(deal) local t = {} for _, id in ipairs(deal.extras) do for _, e in ipairs(D.EXTRAS) do if e.id == id then t[#t + 1] = e.text end end end return table.concat(t, ". ") end
  function K.poor(sum)                           -- the same pots as Market: the wallet up to $5,000, else the account
    local b = (vh.has("bank") and vh.bank() or 0) - 1
    return not (sum <= 5000 and (vh.cash() or 0) >= sum or b >= sum) and (sum > 5000 and "Not enough money in the account" or "Not enough money") or nil
  end

  local function pageSwap(id)
    local h, deal = find(id)
    local p = {title = "Your old car"}
    if not deal then return p end
    p.person = {name = h.who, says = "Let me see what it has been through."}
    local price = D.price(h, deal)
    for _, c in ipairs(H.garage() and H.garage().cars or {}) do
      local off, why = D.swapOff(h, c, price)
      add(p, {text = c.name, sub = (c.past or c.crashes == 0 and "no crash we can see") .. (c.left and ", still to pay: " .. money(c.left * c.each) or ""), right = off > 0 and "- " .. money(off) or nil, picture = c.model, price = off > 0 and off or nil, why = why, open = off > 0 and "c:" .. id or nil,
        on = function() deal.swap = {id = c.id, name = c.name, off = off} if deal.how == "lease" then deal.how, deal.days = "cash", nil end H.save() return true end})
    end
    if #p == 0 then add(p, {kind = "text", text = "You have no car to give."}) end
    if deal.swap then add(p, {text = "I keep my car", open = "c:" .. id, on = function() deal.swap = nil H.save() return true end}) end
    return p
  end

  local function pageContract(ref)
    local c = A.find(ref)
    if not c then return {title = "Contract", {kind = "text", text = "There is no such contract any more."}} end
    local h, row, day = P.BY[c.house], H.byRef(c.ref), S.day()
    local p = {title = c.name, {kind = "card", text = h.place, right = money(c.price), sub = c.name, picture = c.model, fields = {{"Seller", h.who}, {"Bought", c.day == day and "today" or H.days(day - c.day) .. " ago"}, {"Warranty", c.till and (day <= c.till and H.days(c.till - day + 1) .. " left" or "run out") or "none"},
      {"Temporary plate", day <= c.plate and H.days(c.plate - day + 1) .. " left" or "run out"}, {"In writing", c.written and "yes" or "no"}}}}
    if not row then add(p, {kind = "text", text = H.garage() and "The car is not yours any more." or H.noMarket() .. "."}) return p end
    if row.where then add(p, {kind = "text", text = tostring(row.where):sub(1, 1):upper() .. tostring(row.where):sub(2) .. "."}) end
    if row.left then add(p, {text = row.left .. " instalments to go", sub = (row.missed or 0) > 0 and row.missed .. " missed. After three they fetch the car" or "In the app Forecourt you can pay the rest at once", right = money(row.each)}) end
    if row.lease then add(p, {text = row.over and "The lease is over" or "Leased", sub = "Keep it or give it back: app Forecourt, My cars", right = money(row.lease)}) end
    add(p, {text = "What it went through", sub = H.miles(row.km / 1.609) .. " driven, " .. (row.crashes == 1 and "1 crash" or row.crashes .. " crashes") .. ", " .. (row.services == 1 and "1 service" or row.services .. " services"), right = row.past and "- value" or "good"})
    if D.missed(row) > 0 and c.till and day <= c.till then add(p, {kind = "text", tone = "warn", text = "A service is due (Car care, any workshop). Until then the warranty does not count."}) end
    local r = c.recall
    if r and r.told and not r.done then add(p, {kind = "button", text = "Have the recall done", right = "free", why = H.closed() or row.why, on = function() return press(A.recall(c)) end}) end
    local list = A.claims(c)
    if #list > 0 then add(p, {kind = "section", text = "What is wrong with it"}) end
    for _, f in ipairs(list) do add(p, {text = f.text, sub = f.free and (f.first and "The first repair is on them" or "The warranty pays") or f.why .. ". The app Forecourt has a workshop", right = f.free and "Put it right" or nil, why = not f.free and f.why or H.closed(), on = function() return press(A.repair(c, f.id)) end}) end
    for _, f in ipairs(c.found or {}) do
      add(p, {kind = "section", text = f.text})
      add(p, {text = "Ring " .. h.who, sub = f.paid and "He paid " .. money(f.paid) or f.rang and "He did not pay" or "Half of it, with some luck", why = f.rang and "You have rung him about that" or nil, on = function() return press(A.ring(c, f)) end})
      add(p, {text = "Go to the small claims court", sub = c.written and "You have it in writing" or "Your word against his", right = money(f.cost - (f.paid or 0)), why = f.court and "The court has it already" or nil, on = function() return press(A.court(c, f)) end})
    end
    return p
  end

  local function start()
    local p = {title = "Showroom"}
    if H.noMarket() then add(p, {kind = "text", tone = "warn", text = H.noMarket() .. "."}) end
    local mine = A.mine()
    if #mine > 0 then
      add(p, {kind = "section", text = "My contracts"})
      for i, c in ipairs(mine) do if i <= 12 then local r = c.recall add(p, {text = c.name, sub = P.BY[c.house].place, right = r and r.told and not r.done and "recall" or c.till and S.day() <= c.till and "warranty" or nil, open = "k:" .. c.ref}) end end
    end
    add(p, {kind = "section", text = "The houses"})
    for _, h in ipairs(P.HOUSES) do add(p, {text = h.place, sub = h.who .. ". " .. P.knows(h), open = "h:" .. h.id}) end
    if H.floor.rudy() then add(p, {text = P.RUDY.place, sub = "Cash, keys, goodbye", open = "h:rudy"}) end
    add(p, {kind = "text", tone = "quiet", text = "Here you see what stands where, and you can sign. For a better price you go there."})
    return p
  end
  function K.view(path, screen)
    H.want()
    local kind, rest = path:match("^(%w):(.+)$")
    local h = kind == "h" and P.BY[rest]
    if h then
      if not H.garage() or #H.stock(h) == 0 then H.ask(h) end
      return pageHouse(h, screen)
    end
    if kind == "c" then return pageCar(rest, screen) elseif kind == "x" then return pageSwap(rest) elseif kind == "k" then return pageContract(rest) end
    if screen and inHouse then return pageHouse(inHouse, true) end
    return start()
  end

  if vh.has("phone_app") then vh.phone_app{id = "showroom", name = "Showroom", icon = "car", colour = 0x7A4E2D, view = function(path) return K.view(path, false) end} end
  local screen = vh.has("screen") and vh.screen{id = "showroom", name = "Car dealer", look = "shelf", icon = "car", colour = 0x7A4E2D, view = function(path) return K.view(path, true) end, on_close = function() K.open_now = false H.floor.closed() end} or nil
  function K.open(h, path)                       -- the screen in the house; when it may not open, the app does it. Answers why not
    inHouse = h
    if not screen then return "The screens need a newer menu. The app Showroom on the phone has it all" end
    local ok, why = vh.screen_open(screen, path or "h:" .. h.id)
    K.open_now = ok == true
    return not ok and tostring(why or "Not now") or nil
  end
  function K.close() if screen and K.open_now then K.open_now = false vh.screen_close(screen) end end
  return K
end

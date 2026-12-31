-- Licence and wallet, somebody orders in your name. Loaded by main.lua.
--   notice     a letter from a shop you never bought from. You say so, or you pay. As long as nobody stops them, more come, and dearer ones
--   report     at a police counter (City services), or in the wallet on the phone: that counts from the next day. With the number of
--              the report the shops let you go
--   block      in the wallet, at once: from then on nobody can order with your papers, and you cannot show them either
--   new papers at the town hall, or on the phone for a little more: a provisional paper for three days, and other numbers
--   nothing    a shop that hears nothing, or only that it was not you, takes it to small claims
-- At most once in twenty days for each character; a card that was lost makes it likelier. Now and then the thief is caught.
-- H: {S, L, my = fn, cfg, pay, changed, holder, days, n}

return function(vh, H)
  local S, L, Q = H.S, H.L, {}
  local EVERY, MOST, DUE = 20, 4, 4               -- days between two; orders; days to answer one
  local SHOPS = {{"Tideline Electronics", "a television, 65 inches"}, {"Marlow Watches", "a watch with a steel band"}, {"Sofa Republic", "a corner sofa in green"}, {"Reef and Rod", "a boat trailer"}, {"Night Owl Delivery", "forty pizzas"}, {"Bellamy Shoes", "nine pairs of shoes, all left at one address"}}
  local PRICE = {hall = 40, phone = 55}
  Q.PRICE = PRICE
  local function my() return H.my() end
  local function now() local m = my() return m and type(m.theft) == "table" and m.theft or nil end      -- {since, orders = {{id, shop, what, sum, due, state}}, report = day, number, blocked, paid, look}
  Q.now = now
  local function say(text) vh.notify("Wallet: " .. text) end
  local function log(...) H.log("theft: " .. string.format(...)) end
  local function reported(t) return t.report ~= nil and S.day() >= t.report end
  local function letter(o, text)
    L.send{id = o.id, sender = o.shop, subject = "Your order, $" .. o.sum, due = o.due, app = "licence.wallet", path = "theft", answers = {{id = "no", text = "I did not order this"}, {id = "pay", text = "I pay it"}},
      text = text or "Thank you for your order: " .. o.what .. ", $" .. o.sum .. ", delivered yesterday to " .. H.holder() .. ". You find our account below. Please pay within " .. DUE .. " days."}
  end
  local function order(t)                         -- one more, a little dearer each time
    local i = #t.orders + 1
    local s = SHOPS[(t.first + i) % #SHOPS + 1]
    local o = {id = "order:" .. S.day() .. ":" .. i, shop = s[1], what = s[2], sum = S.cost(math.random(6, 14) * 10 + i * 45), due = S.day() + DUE, state = "open"}
    t.orders[i] = o
    letter(o)
    log("order %d: %s, $%d", i, s[1], o.sum)
  end
  function Q.start()                              -- -> true
    local m = my()
    if not m or now() then return false end
    m.theft = {since = S.day(), first = math.random(0, #SHOPS - 1), orders = {}, paid = 0}
    order(m.theft)
    H.changed()
    return true
  end
  local function finish(text)                     -- all of it is behind you
    local m = my()
    m.theft, m.theftNext = nil, S.day() + EVERY
    say(text)
    H.changed()
  end
  local function look(t)                          -- is anything left to do?
    for _, o in ipairs(t.orders) do if o.state == "open" or o.state == "no" then return end end
    if t.new or t.caught and not my().blocked then finish("nobody uses your name any more") end
  end

  -- ---------------------------------------------------------------- what you do
  local function byId(id) local t = now() for _, o in ipairs(t and t.orders or {}) do if o.id == id then return o, t end end end
  function Q.dispute(o)
    if o.state ~= "open" then return end
    local t = now()
    o.state = "no"
    L.drop(o.id)
    if reported(t) then o.state = "off" say(o.shop .. " has the number of your report. You owe nothing")
    else say(o.shop .. " wants the number of a police report. Report it at a police counter, or here in the wallet") end
    look(t)
    H.changed()
  end
  function Q.settle(o)                            -- paid: it is over with this one, and the thief sees that it works
    if o.state ~= "open" and o.state ~= "no" then return end
    local t = now()
    local ok = (vh.cash() or 0) >= o.sum and vh.cash_take(o.sum, o.what) == true or (vh.bank() or 0) >= o.sum and vh.bank_take(o.sum, o.what) == true
    if not ok then return say("you do not have $" .. o.sum) end
    vh.emit("expense", {from = "licence", what = "an order in your name", sum = o.sum, kind = "law"})
    o.state, t.paid = "paid", (t.paid or 0) + o.sum
    L.drop(o.id)
    say("paid. Whoever ordered it will be glad")
    look(t)
    H.changed()
  end
  function Q.whyNoReport() local t = now() return not t and "Nobody uses your name" or t.report and (reported(t) and "You did, number " .. t.number or "They write it down until tomorrow") or nil end
  function Q.report(here)                         -- here: at the counter, it counts at once
    local why = Q.whyNoReport()
    if why then return say(why:gsub("^%u", string.lower)) end
    local t = now()
    t.report, t.number = S.day() + (here and 0 or 1), 1000 + (S.day() * 37 + #t.orders * 11) % 9000
    S.deed("report", {points = 1, seen = "officer"})
    say("reported, number " .. t.number .. (here and ". The shops hear of it" or ". It counts from tomorrow on"))
    Q.cleared(t)
    H.changed()
    return t.number
  end
  function Q.cleared(t)                           -- the shops you told that it was not you let go
    if not reported(t) then return end
    for _, o in ipairs(t.orders) do if o.state == "no" then o.state = "off" L.drop(o.id) end end
    look(t)
  end
  function Q.whyNoBlock() local m, t = my(), now() return not t and "Nobody uses your name" or t.new and "You have new ones already" or m.blocked and "They are blocked" or nil end
  function Q.block()
    local why = Q.whyNoBlock()
    if why then return say(why:gsub("^%u", string.lower)) end
    my().blocked, now().blocked = true, true
    say("your papers are blocked. Nobody orders with them any more. New ones come from the town hall")
    H.changed()
  end
  function Q.whyNoPapers() return not my().blocked and "Block the old ones first" or nil end
  function Q.papers(price)                        -- new numbers, and a provisional paper until the card is there
    local why = Q.whyNoPapers()
    if why then say(why:gsub("^%u", string.lower)) return false end
    if not H.pay(price, "new papers") then return false end
    local m, t = my(), now()
    m.blocked, m.serial = nil, (tonumber(m.serial) or 0) + 1
    H.papers.reissue()
    if m.lic.car or m.lic.bike or m.lic.heavy then m.card, m.paper = "paper", 3 end
    if t then t.blocked, t.new = nil, true look(t) end
    say("new papers with other numbers. The card comes in three days, until then the provisional one counts")
    H.changed()
    return true
  end

  -- ---------------------------------------------------------------- the days
  local function sue(o, t)                        -- a shop that waited long enough
    o.state = "court"
    L.drop(o.id)
    if L.claim{id = o.id, by = o.shop, about = "something ordered in your name", sum = o.sum, proof = o.said and 40 or 60, kind = "goods"} then return say(o.shop .. " goes to the small claims court") end
    -- nobody looks after small claims: the shop books it, at the price it wrote (o.sum has the prices of the day in it already)
    if H.economy() then vh.emit("bill", {from = o.shop, what = "an order in your name", amount = o.sum, kind = "licence"})
    elseif (vh.cash() or 0) >= o.sum and vh.cash_take(o.sum, o.what) == true or (vh.bank() or 0) >= o.sum and vh.bank_take(o.sum, o.what) == true then
      vh.emit("expense", {from = "licence", what = "an order in your name", sum = o.sum, kind = "law"})
      t.paid = (t.paid or 0) + o.sum
    else return say(o.shop .. " finds nothing to take from you, and writes it off") end
    say(o.shop .. " takes the money without asking you again")
  end
  function Q.owed()                               -- what came back from the thief and found no way into the account: once more
    local m = my()
    local sum = m and math.floor(tonumber(m.back) or 0) or 0
    if sum < 1 then if m then m.back = nil end return end
    if not vh.bank_add(sum, "from the thief") then return end
    m.back = nil
    vh.emit("untaxed", {amount = sum, what = "from the thief"})
    H.save()
  end
  function Q.day()                                -- once for each day that went by
    local m, t = my(), now()
    if not m then return end
    if not t then
      if H.cfg.theft == false then return end
      m.theftNext = m.theftNext or S.day() + 6      -- not in the first days
      if S.day() < m.theftNext or not S.free() then return end
      if math.random(100) <= (m.card == "lost" and 25 or 7) then Q.start() end
      return
    end
    Q.cleared(t)
    if not now() then return end
    for _, o in ipairs(t.orders) do
      if (o.state == "open" or o.state == "no") and S.day() > o.due then o.said = o.state == "no" sue(o, t) end
    end
    if t.report and reported(t) and not t.caught and math.random(100) <= 12 then
      t.caught = true
      local back = (t.paid or 0) // 2
      if back > 0 then m.back = (tonumber(m.back) or 0) + back Q.owed() end      -- written down first: an account that says no now gets it later
      L.send{id = "caught:" .. S.day(), sender = "Police", subject = "Somebody was arrested", text = "A man with a notebook full of names. Yours was the fourth. " .. (back > 0 and "Half of what you paid was still there: $" .. back .. ". " or "") .. "Get new papers all the same.", app = "licence.wallet", path = "theft"}
      S.news("The police found a notebook with forty names in a storage unit", {kind = "police"})
    end
    if not m.blocked and not t.new and not t.caught and #t.orders < MOST and math.random(100) <= 60 then order(t) end
    look(t)
    if now() and S.day() - t.since > 14 then      -- nobody cared: it dries up by itself
      local left = false
      for _, o in ipairs(t.orders) do left = left or o.state == "open" or o.state == "no" end
      if not left then my().blocked = nil finish("no more letters from shops. It seems to be over") end
    end
  end
  function Q.earlier()                            -- an older save: nothing lies further ahead than it can
    local m, t = my(), now()
    if m and m.theftNext then m.theftNext = math.min(m.theftNext, S.day() + EVERY) end
    if not t then return end
    if type(t.orders) ~= "table" or not tonumber(t.since) or not tonumber(t.first) then m.theft = nil return end
    t.since = math.min(t.since, S.day())
    if t.report then t.report = math.min(t.report, S.day() + 1) end
    for _, o in ipairs(t.orders) do o.due = math.min(tonumber(o.due) or 0, S.day() + DUE) end
  end
  L.answered(function(id, what) local o = byId(id) if o then if what == "pay" then Q.settle(o) else Q.dispute(o) end end end)

  -- ---------------------------------------------------------------- at the counters of City services
  local shown = {}
  local function office()
    local t, m, list = now(), my(), {}
    if t and not t.report then list.report = {office = "police", title = "Somebody orders in your name", text = "Shops write to you about things you never bought.", acts = {{act = "report", text = "Report it"}}} end
    if m and m.blocked then list.papers = {office = "licence", title = "New papers", text = "The old ones are blocked.", acts = {{act = "papers", text = "Order new papers", right = "$" .. S.cost(PRICE.hall)}}} end
    for id, c in pairs(list) do c.from, c.id = "licence", "theft:" .. id vh.emit("office_case", c) end
    for id in pairs(shown) do if not list[id] then vh.emit("office_case_drop", {from = "licence", id = "theft:" .. id}) end end
    shown = list
  end
  Q.office = office
  vh.on("office_ask", office)
  vh.on("office_do", function(_, v)
    if type(v) ~= "table" or v.from ~= "licence" then return end
    local text, ok = "That is settled already.", false
    if v.act == "report" and not Q.whyNoReport() then text, ok = "Report number " .. Q.report(true) .. ". Send it to every shop that writes. And block your papers.", true
    elseif v.act == "papers" and my() and not Q.whyNoPapers() then
      ok = Q.papers(PRICE.hall)
      text = ok and "Here is the provisional one. The card comes in three days." or "That costs $" .. S.cost(PRICE.hall) .. "."
    end
    vh.emit("office_said", {from = "licence", id = v.id, text = text, ok = ok})
  end)

  -- ---------------------------------------------------------------- the page in the wallet
  local STATE = {open = "asks for money", no = "wants a report", off = "settled", paid = "you paid", court = "small claims"}
  function Q.page()
    local t, m = now(), my()
    local p = {title = "Orders in your name"}
    local function add(i) p[#p + 1] = i end
    if not t and not m.blocked then add({kind = "text", text = "Nobody uses your name, as far as anybody knows. If a shop writes to you about something you never bought, it stands here."}) return p end
    if t then
      for _, o in ipairs(t.orders) do
        add({kind = "card", text = o.shop, sub = o.what:gsub("^%l", string.upper), right = "$" .. o.sum, tone = (o.state == "off" or o.state == "paid") and "quiet" or "warn", fields = {{"Now", STATE[o.state] or "-"}, {"Until", o.due <= S.day() and "tonight" or "in " .. H.days(o.due - S.day())}}})
        if o.state == "open" then add({kind = "button", text = "I did not order this", on = function() Q.dispute(o) end}) end
        if o.state == "open" or o.state == "no" then add({kind = "button", text = "Pay it", right = "$" .. o.sum, on = function() Q.settle(o) end}) end
      end
      add({kind = "section", text = "What helps"})
      add({kind = "button", text = "Report it to the police", sub = t.report and nil or "From here it counts tomorrow. At a police counter at once", why = Q.whyNoReport(), on = function() Q.report(false) end})
      add({kind = "button", text = "Block your papers", sub = "No more orders, but you cannot show them either", why = Q.whyNoBlock(), on = Q.block})
    end
    add({kind = "button", text = "Order new papers", sub = "At the town hall it costs $" .. S.cost(PRICE.hall), right = "$" .. S.cost(PRICE.phone), why = Q.whyNoPapers(), on = function() Q.papers(PRICE.phone) end})
    return p
  end
  function Q.note()                               -- a line at the top of the wallet, or nil
    local t, m = now(), my()
    if m and m.blocked then return "Your papers are blocked", "bad" end
    if not t then return nil end
    for _, o in ipairs(t.orders) do if o.state == "open" or o.state == "no" then return "Somebody orders in your name", "bad" end end
    return not t.new and "Get new papers: they still have the old ones" or nil, "warn"
  end
  function Q.stop() local t = now() for _, o in ipairs(t and t.orders or {}) do if o.state == "open" then L.drop(o.id) end end for id in pairs(shown) do vh.emit("office_case_drop", {from = "licence", id = "theft:" .. id}) end end
  return Q
end

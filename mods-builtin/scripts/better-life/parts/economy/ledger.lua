-- Economy, sixth file: the account book. The menu writes down every booking of every mod (vh.ledger), this file reads it. Loaded by
-- more.lua, which gives it E and M as the others get them, G (the money at a glance) and C (credit).
--   who paid it      what a mod books without saying "income" or "expense" is not "Unexplained" or "Shopping" any more: the book has its
--                    name. What no mod booked comes from the game itself, and there the bank and the tax office go on asking
--   four pots        cash, account, tied up (invested, held by the bank, at the laundrette, noted by others such as bail), unexplained
--                    (the part of your cash nobody has a word for: a mark on it, no second purse)
--   after a load     the money of the save against the last known money and what was booked since. Is something missing, or too much, you
--                    are asked what it was. The answer is a note in the book and nothing else: this never books by itself
--   the laundrette   unexplained cash goes in, a part of it comes out into the account a day later, as the income of a shop, and is taxed
-- Without the menu's book (an older menu) everything here stays quiet, and the rest of Economy is as it was.

return function(vh, S, E, M, G, C)
  local L = {}
  local money = E.money
  local on = type(vh.ledger) == "function" and type((select(2, vh.ledger{max = 0}))) == "table"
  L.on = on
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function log(...) vh.log("economy: " .. string.format(...)) end
  local DARK = {backroom = true, ["big-jobs"] = true}
  local FEE, FEE_KNOWN, WASH_MOST, WASH_LEAST = 0.20, 0.30, 20000, 200      -- the laundrette's part; with an open police record
  local SMALL = 100                              -- after a load less than that is not worth a question
  L.FEE, L.DARK = FEE, DARK

  local function note(pot, sum, why) if on and sum ~= 0 then vh.ledger_note(pot, sum, why) end end
  local function mine(t)                         -- a question about your own bookings
    local who = E.whose()
    if who == "jason" or who == "lucia" then t.who = who end
    return t
  end

  function L.fresh(my, s)
    local w = type(s.wash) == "table" and whole(s.wash.sum) > 0 and s.wash or nil
    my.wash = w and {sum = whole(w.sum), back = clamp(whole(w.back), 0, whole(w.sum)), day = whole(w.day), seen = w.seen == true or nil} or nil
    local g = type(s.gap) == "table" and whole(s.gap.sum) ~= 0 and s.gap or nil
    my.gap = g and {sum = whole(g.sum), cash = whole(g.cash), bank = whole(g.bank), at = whole(g.at)} or nil
  end

  -- ---------------------------------------------------------------- who paid it, whom you paid
  local moved = {}                               -- booked by another mod and not named by an event yet: {mod, sum, till}; below 0: you paid
  L.moved = function() return moved end
  local function old() for i = #moved, 1, -1 do if vh.ticks() > moved[i].till then table.remove(moved, i) end end end
  -- An event has named SUM (below 0: spent) of FROM: it is not looked for any more. The very sum first, then what the same mod booked.
  function L.named(from, sum, income)             -- INCOME: the entry of more.lua, its "open" gets smaller by what was found
    old()
    local function found(part) if income then income.open = math.max(0, income.open - part) end end
    for i = #moved, 1, -1 do if moved[i].sum == sum then table.remove(moved, i) found(math.abs(sum)) return 0 end end
    for i = #moved, 1, -1 do
      local m = moved[i]
      if m.mod == from and (m.sum > 0) == (sum > 0) and sum ~= 0 then
        local part = math.min(math.abs(m.sum), math.abs(sum)) * (sum > 0 and 1 or -1)
        m.sum, sum = m.sum - part, sum - part
        found(math.abs(part))
        if m.sum == 0 then table.remove(moved, i) end
      end
    end
    return sum                                    -- what is not in the book yet
  end
  function L.take(sum)                           -- the money moved by SUM and no event says why -> {{mod, part}, ...}, what is left of it
    old()
    local out, i = {}, 1
    while sum ~= 0 and moved[i] do
      local m = moved[i]
      if (m.sum > 0) == (sum > 0) then
        local part = math.min(math.abs(m.sum), math.abs(sum)) * (sum > 0 and 1 or -1)
        out[#out + 1] = {m.mod, math.abs(part)}
        m.sum, sum = m.sum - part, sum - part
      end
      if m.sum == 0 then table.remove(moved, i) else i = i + 1 end
    end
    return out, sum
  end
  vh.on("ledger_new", function(_, v)
    if type(v) ~= "table" or v.mod == "economy" or v.pot ~= "cash" and v.pot ~= "bank" then return end
    local sum, mod = whole(v.sum), tostring(v.mod)
    if sum > 0 then sum = M.booked(mod, sum) else sum = -G.booked(mod, -sum) end      -- told before it was booked
    for i = #moved, 1, -1 do                     -- there and back again: a deposit, or a booking that did not go through
      local m = moved[i]
      if sum ~= 0 and m.mod == mod and (m.sum > 0) ~= (sum > 0) then
        local both = m.sum + sum
        if (both > 0) == (m.sum > 0) and both ~= 0 then m.sum, sum = both, 0 else sum = both; table.remove(moved, i) end
      end
    end
    if sum == 0 then return end
    moved[#moved + 1] = {mod = mod, sum = sum, till = vh.ticks() + 60000}
    if #moved > 40 then table.remove(moved, 1) end
  end)
  -- What nobody has a word for is written into the book as well, gathered: one line for what you found in a quarter of a minute.
  local odd, oddAt = 0, 0
  function L.odd(sum) if odd == 0 then oddAt = vh.ticks() + 15000 end odd = odd + sum end

  -- Receipts for the tax office: what your firms bought in the last DAYS days, whether they paid it or a bill of theirs was paid here.
  -- nil: the book cannot say.
  function L.goods(days, firms)
    local list, sum, from = on and vh.ledger(mine{max = 2000}) or {}, 0, S.day() - days
    local first = list[#list]
    if not first or not first.day or first.day > from then return nil end      -- the book does not go back that far: nobody is blamed for it
    for _, e in ipairs(list) do
      if (e.day or 0) >= from and e.sum < 0 and (firms[e.mod] or e.mod == "economy" and e.why:find("Trade office", 1, true)) then sum = sum - e.sum end
    end
    return sum
  end

  -- ---------------------------------------------------------------- the four pots
  local function notedTied()                     -- by the other parts and mods, such as bail
    if not on then return 0 end
    local _, all = vh.ledger(mine{max = 0})
    return math.max(0, all.tied - (E.my().wash and E.my().wash.sum or 0))
  end
  function L.pots()
    local my = E.my()
    local cash = vh.cash() or 0
    return {cash = cash, bank = vh.has("bank") and vh.bank() or 0, unexplained = math.max(0, cash - my.clean),
            tied = math.floor(E.invested()) + my.held + (my.wash and my.wash.sum or 0) + notedTied()}
  end
  local function tiedPage()
    local my, p = E.my(), {title = "Tied up", {kind = "text", text = "Still yours, but not in your hands."}}
    local function add(text, sum, sub) if sum >= 1 then p[#p + 1] = {text = text, sub = sub, right = money(sum)} end end
    add("Invested", math.floor(E.invested()), "Savings, funds, fixed deposits and shares")
    add("Held by the bank", my.held, "It comes back after the investigation")
    if my.wash then add("At the laundrette", my.wash.sum, "Comes back tomorrow, less its part") end
    if on then
      local by, order = {}, {}
      for _, e in ipairs((vh.ledger(mine{pot = "tied", max = 2000}))) do
        if e.mod ~= "economy" then
          local id = e.mod .. "\n" .. e.why
          if not by[id] then by[id] = {mod = e.mod, why = e.why, sum = 0}; order[#order + 1] = by[id] end
          by[id].sum = by[id].sum + e.sum
        end
      end
      for i, t in ipairs(order) do if i <= 30 then add(t.why ~= "" and t.why or M.source(t.mod), t.sum, t.why ~= "" and M.source(t.mod) or nil) end end
    end
    if #p == 1 then p[2] = {kind = "text", text = "Nothing at the moment.", tone = "quiet"} end
    return p
  end

  -- ---------------------------------------------------------------- after a load
  -- known: the money as it stood last and the sums of the book then, in a store of its own because it changes with every dollar.
  local compare, calm, waitTill = true, 0, vh.ticks() + 60000
  local known, knownOf
  local function key() return "book_" .. E.who() end
  local function sums() local _, s = vh.ledger(mine{max = 0}) return s end
  local function remember(c, b, s)
    known = {cash = c, bank = b, cashSum = s.cash, bankSum = s.bank}
    vh.store.set(key(), known)
  end
  local function look(c, b)                       -- true: done, nil: not clear yet
    local st = vh.has("save_state") and vh.save_state() or nil
    if not st and vh.ticks() < waitTill then return end
    local s = sums()
    if s.waits > 0 then return end
    local k = known
    if st and st.matched and k and E.cfg.compare ~= false then
      local dc, db = c - (k.cash + s.cash - k.cashSum), b - (k.bank + s.bank - k.bankSum)
      local sum = dc + db
      log("account book: the save has %d and %d, the book says %d and %d", c, b, c - dc, b - db)
      if math.abs(sum) >= SMALL then
        local my = E.my()
        my.gap = {sum = sum, cash = dc, bank = db, at = S.minute()}
        E.save()
        vh.note{kind = "info", title = "Account book", text = (sum < 0 and "Something is missing: " or "Something is too much: ") .. money(math.abs(sum)) .. ". What was it? The app Bank asks, under Account book"}
      end
    elseif k then log("account book: goes on from the money of this save") end
    remember(c, b, s)
    return true
  end
  -- Once a second with money that stands still. BUSY: a booking of our own is on its way.
  function L.steady(c, b, busy)
    if not on then return end
    if knownOf ~= key() then
      knownOf, calm = key(), 0
      local k = vh.store.get(knownOf, nil)
      known = type(k) == "table" and tonumber(k.cash) and tonumber(k.bank) and tonumber(k.cashSum) and tonumber(k.bankSum) and k or nil
    end
    if busy then calm = 0 return end
    if compare then
      calm = calm + 1
      if calm >= 4 and S.free() and look(c, b) then compare = false end
      return
    end
    if known and known.cash == c and known.bank == b then return end
    local s = sums()
    if s.waits == 0 then remember(c, b, s) end
  end
  vh.on("save_loaded", function() compare, calm, waitTill, knownOf, moved, odd = true, 0, vh.ticks() + 60000, nil, {}, 0 end)
  function L.broke()                             -- bankrupt: what the laundrette has is gone as well
    local my = E.my()
    if my.wash then note("tied", -my.wash.sum, "Bankruptcy"); my.wash = nil end
  end
  function L.still() calm = 0 end                 -- a new body, or a load that is only just over

  local ANSWERS = {
    less = {"Spent in the game", "Lost or stolen", "I played without the mods", "I do not know"},
    more = {"Earned in the game", "Found or won", "I played without the mods", "I do not know"},
  }
  local function answered(text)
    local my = E.my()
    local g = my.gap
    if not g then return end
    my.gap = nil
    note("unexplained", g.sum, "After a load: " .. text)
    E.save()
    vh.notify("Account book: noted. Your money stays as it is")
  end
  local function gapPage()
    local g = E.my().gap
    if not g then return {title = "After loading", {kind = "text", text = "The book and your money agree."}} end
    local p = {title = "After loading", {kind = "head", text = g.sum < 0 and "Something is missing" or "Something is too much", right = money(math.abs(g.sum)), tone = "warn"},
      {text = "Cash", right = (g.cash < 0 and "- " or "+ ") .. money(math.abs(g.cash)), tone = "quiet"}, {text = "Account", right = (g.bank < 0 and "- " or "+ ") .. money(math.abs(g.bank)), tone = "quiet"},
      {kind = "text", text = "Compared with the last known money and what the mods have booked since. What was it? Your answer is a note in the book: no money moves."}}
    for _, a in ipairs(g.sum < 0 and ANSWERS.less or ANSWERS.more) do p[#p + 1] = {kind = "button", text = a, on = function() answered(a) end} end
    return p
  end

  -- ---------------------------------------------------------------- the laundrette
  E.ARRIVED.wash = function(w, got, amount)
    local my = E.my()
    if got < amount then                          -- the account took only a part, or nothing: the rest comes with the next try
      my.wash = {sum = got < 1 and whole(w.sum) or amount - got, back = amount - got, day = my.days - 1, seen = true}
    end
    if got < 1 then return end
    my.inToday, my.src.shop = my.inToday + got, my.src.shop + got
    G.income("laundrette", got, "shop")
    note("tied", -(whole(w.sum) - (my.wash and my.wash.sum or 0)), "At the laundrette")
    E.book("laundrette: " .. money(got) .. " into the account")
    vh.note{kind = "receipt", title = "Laundrette", text = "Your part, as the income of a shop", amount = "+ " .. money(got)}
  end
  function L.fee() return M.record() and FEE_KNOWN or FEE end
  function L.risk(sum) return clamp(0.02 + sum / 200000 + (M.record() and 0.1 or 0), 0, 0.3) end      -- that the police look into the machines
  function L.whyWash(sum)
    local my = E.my()
    if not on then return "This needs the account book of the menu" end
    if E.cfg.wash == false then return "Switched off on the page of the mod" end
    if my.wash then return "They still have the last one" end
    if my.frozen > 0 then return "Not while the account is frozen" end
    if E.busy() then return "A payment is on its way" end
    if sum < WASH_LEAST then return "Only from " .. money(WASH_LEAST) end
  end
  function L.wash(sum)
    local my = E.my()
    local why = L.whyWash(sum)
    if not why then
      local ok, no = vh.cash_take(sum, "To the laundrette")
      if not ok then why = tostring(no) end
    end
    if why then vh.notify("Laundrette: " .. why) return why end
    E.mine(-sum)
    my.wash = {sum = sum, back = math.floor(sum * (1 - L.fee())), day = my.days}
    note("unexplained", -sum, "To the laundrette")
    note("tied", sum, "At the laundrette")
    E.book("laundrette: " .. money(sum) .. " handed over")
    vh.notify("Laundrette: come back tomorrow. " .. money(my.wash.back) .. " will be in your account")
    E.save()
  end
  function L.newDay()
    local my = E.my()
    local w = my.wash
    if not w or w.seen or my.days <= w.day then return end
    w.seen = true
    if math.random() >= L.risk(w.sum) then return end
    my.wash = nil
    note("tied", -w.sum, "Taken by the police")
    G.expense("economy", w.sum, "lost", true)
    E.book("the police have emptied the laundrette: " .. money(w.sum) .. " are gone")
    E.mail("Laundrette: bad news", "The police were here and opened every machine. " .. money(w.sum) .. " of yours are gone, and they had a list of names.", "bank", "ledger")
    M.offence("money laundering", 2, 60, math.max(100, w.sum // 4))
    E.save()
  end
  local washAt = 0
  local function washTick(now)
    local my = E.my()
    local w = my.wash
    if not w or my.days <= w.day or my.frozen > 0 or now < washAt or not S.free() then return end
    washAt = now + 20000
    my.wash = nil                                 -- what is on its way is in my.sent, and that is saved with it
    if E.transfer(false, math.max(1, w.back), {kind = "wash", sum = w.sum, name = "Laundrette"}) then my.wash = w end
  end
  local pick = 1
  local PARTS = {{1, "all of it"}, {0.5, "half of it"}, {0.25, "a quarter of it"}}
  local function washPage()
    local my = E.my()
    local have = L.pots().unexplained
    local p = {title = "Unexplained money", {kind = "head", text = "In your wallet", right = money(have), tone = have > 0 and "warn" or "good", sub = "The rest of your cash has a name"},
      {kind = "text", text = "Nobody has a word for this money. In cash you can spend it anywhere. Paid in, it makes the bank ask questions, and the tax office counts it as income."}}
    local function add(i) p[#p + 1] = i end
    add{kind = "section", text = "The laundrette, in testing"}
    if my.wash then
      add{text = "They have", right = money(my.wash.sum), sub = "Back tomorrow: " .. money(my.wash.back)}
      return p
    end
    local sum = math.min(WASH_MOST, math.floor(have * PARTS[pick][1]))
    local back = math.floor(sum * (1 - L.fee()))
    add{kind = "step", text = "How much", right = PARTS[pick][2], sub = money(WASH_MOST) .. " at a time", on = function(dir) pick = (pick - 1 + dir) % #PARTS + 1 end}
    add{text = "They keep", right = money(sum - back), sub = math.floor(L.fee() * 100 + 0.5) .. " %, and what comes back is taxed like the income of a shop", tone = "quiet"}
    add{text = "The police find it", right = math.floor(L.risk(sum) * 100 + 0.5) .. " in 100", sub = "Then all of it is gone, and it goes into your record", tone = "quiet"}
    add{kind = "button", text = "Hand over " .. money(sum), danger = true, why = L.whyWash(sum), confirm = "Give them " .. money(sum) .. "? Tomorrow " .. money(back) .. " are in your account.", on = function() L.wash(sum) end}
    return p
  end

  -- ---------------------------------------------------------------- the book itself
  local TIMES = {{"Today", 0}, {"Three days", 2}, {"Seven days", 6}, {"All of it", nil}}
  local POTS = {{"All pots", nil}, {"Cash", "cash"}, {"Account", "bank"}, {"Tied up", "tied"}, {"Unexplained", "unexplained"}}
  local POT = {cash = "Cash", bank = "Account", tied = "Tied up", unexplained = "Unexplained"}
  local time, pot, mod, more = 1, 1, nil, 1       -- mod: a folder, nil is all of them
  L.TIMES, L.POTS = TIMES, POTS
  local function wish(max, everyMod)
    return mine{since = TIMES[time][2] and S.day() - TIMES[time][2] or nil, pot = POTS[pot][2], from = not everyMod and mod or nil, max = max}
  end
  local shown, shownAt = nil, -1e9                 -- the menu asks for each of its rows: once in a third of a second is enough
  local function lines(max)
    if vh.ticks() - shownAt > 300 then shown, shownAt = {L.list(max)}, vh.ticks() end
    return shown[1], shown[2]
  end
  function L.list(max) if not on then return {}, {cash = 0, bank = 0, tied = 0, unexplained = 0, count = 0, waits = 0} end return vh.ledger(wish(max)) end
  local function mods()                           -- the names in what is shown, by the alphabet
    local seen, out = {}, {}
    if not on then return out end
    for _, e in ipairs((vh.ledger(wish(2000, true)))) do if not seen[e.mod] then seen[e.mod] = true; out[#out + 1] = e.mod end end
    table.sort(out, function(a, b) return M.source(a) < M.source(b) end)
    return out
  end
  local function nextMod(dir)
    local all, at = mods(), 0
    for i, id in ipairs(all) do if id == mod then at = i end end
    at = (at + dir) % (#all + 1)
    mod, more = all[at], 1
  end
  local function signed(sum) return (sum < 0 and "- " or "+ ") .. money(math.abs(sum)) end
  local function when(e)
    if not e.day then return "Time not known" end
    local days = S.day() - e.day
    return string.format("%s %02d:%02d", days == 0 and "Today" or days == 1 and "Yesterday" or days > 1 and days .. " days ago" or "Later", e.minute // 60, e.minute % 60)
  end
  local function tone(e) return e.pot == "unexplained" and "warn" or e.pot == "tied" and "quiet" or e.sum > 0 and "good" or nil end
  local function receipt(id)
    for _, e in ipairs((vh.ledger{max = 2000})) do
      if e.id == id then
        return {title = "Receipt", {kind = "card", text = e.why ~= "" and e.why or M.source(e.mod), sub = M.source(e.mod), right = signed(e.sum), tone = tone(e), fields = {
          {"Number", tostring(e.id)}, {"When", when(e)}, {"Pot", POT[e.pot]}, {"Booked by", e.mod}, {"Whose", e.who == "jason" and "Jason" or e.who == "lucia" and "Lucia" or "-"}, {"State", e.waits and "still on its way" or "booked"}}},
          {kind = "text", tone = "quiet", text = (e.pot == "cash" or e.pot == "bank") and "Written by the menu when the money moved." or "A note: no money moved with it."}}
      end
    end
    return {title = "Receipt", {kind = "text", text = "This entry is not in the book any more."}}
  end
  function L.page(path)                           -- "ledger", "ledger:12" (a receipt), "tied", "gap", "wash"
    if path == "tied" then return tiedPage() elseif path == "gap" then return gapPage() elseif path == "wash" then return washPage() end
    local id = on and tonumber(path:match("^ledger:(%d+)"))
    if id then return receipt(id) end
    if path ~= "ledger" then return end
    local my, have = E.my(), L.pots()
    local p = {title = "Account book", {kind = "head", text = "All of yours", right = money(have.cash + have.bank + have.tied), sub = "In testing"}}
    local function add(i) p[#p + 1] = i end
    if my.gap then add{text = my.gap.sum < 0 and "Something is missing" or "Something is too much", sub = "What was it?", right = money(math.abs(my.gap.sum)), tone = "warn", open = "gap"} end
    add{text = "Cash", right = money(have.cash)}
    add{text = "Account", right = money(have.bank)}
    add{text = "Tied up", right = money(have.tied), open = "tied"}
    add{text = "Unexplained", sub = "Part of your cash", right = money(have.unexplained), tone = have.unexplained > 0 and "warn" or "quiet", open = "wash"}
    add{kind = "section", text = "Bookings"}
    if not on then add{kind = "text", text = "This needs the account book of the menu."} return p end
    add{kind = "step", text = "Time", right = TIMES[time][1], on = function(dir) time, more = (time - 1 + dir) % #TIMES + 1, 1 end}
    add{kind = "step", text = "Pot", right = POTS[pot][1], on = function(dir) pot, more = (pot - 1 + dir) % #POTS + 1, 1 end}
    add{kind = "step", text = "Booked by", right = mod and M.source(mod) or "everybody", on = nextMod}
    local list, all = L.list(more * 20)
    add{text = all.count == 1 and "1 entry" or all.count .. " entries", right = signed(all.cash + all.bank), sub = "Cash and account together", tone = "quiet"}
    for _, e in ipairs(list) do add{text = e.why ~= "" and e.why or M.source(e.mod), sub = when(e) .. ", " .. M.source(e.mod), right = signed(e.sum), tone = tone(e), open = "ledger:" .. e.id} end
    if #list == 0 then add{kind = "text", text = "Nothing was booked."} end
    if all.count > #list and more < 3 then add{kind = "button", text = "Show more", on = function() more = more + 1 end} end
    add{text = "Notes of the bank", open = "book"}
    return p
  end

  local LINES = 8
  function L.menu(page)
    local function pots(id) return function() return E.my() and money(L.pots()[id]) or "-" end end
    page:section("Four pots")
    page:status("Cash", pots("cash"))
    page:status("Account", pots("bank"))
    page:status("Tied up", pots("tied"))
    page:status("Unexplained", pots("unexplained"))
    page:help("In testing. Tied up is invested, held by the bank or out as bail. Unexplained is the part of your cash nobody has a word for: spend it in cash, or see the app Bank, Account book.")
    page:section("After loading")
    page:status("Book and money", function()
      local g = E.my() and E.my().gap
      return not on and "the menu keeps no book" or g and (g.sum < 0 and money(-g.sum) .. " are missing" or money(g.sum) .. " are too much") or compare and "not compared yet" or "they agree"
    end)
    page:action("What was it?", function()
      local g = E.my() and E.my().gap
      if not g then return vh.notify("Account book: the book and your money agree") end
      local list, all = {}, g.sum < 0 and ANSWERS.less or ANSWERS.more
      for i, a in ipairs(all) do list[i] = {id = tostring(i), text = a} end
      vh.decide{title = "Account book", text = (g.sum < 0 and "Something is missing: " or "Something is too much: ") .. money(math.abs(g.sum)) .. ". What was it?", note = "Your answer is a note in the book. No money moves.",
        options = list, on_answer = function(id) if id and E.my() and E.my().gap == g then answered(all[tonumber(id)]) end end}
    end)
    page:help("After loading a save its money is compared with the book. This never books anything by itself.")
    page:section("Bookings")
    local names, kinds = {}, {}
    for i, t in ipairs(TIMES) do names[i] = t[1] end
    for i, k in ipairs(POTS) do kinds[i] = k[1] end
    page:choice("Time", names, time, function(i) time = i end)
    page:choice("Pot", kinds, pot, function(i) pot = i end)
    page:status("Booked by", function() return mod and M.source(mod) or "everybody" end)
    page:action("The next mod", function() nextMod(1) end)
    page:status("Together", function() if not E.my() then return "-" end local _, s = lines(LINES) return s.count .. ", " .. signed(s.cash + s.bank) end)
    for i = 1, LINES do
      page:status(tostring(i), function()
        local e = E.my() and lines(LINES)[i]
        return e and when(e) .. "  " .. signed(e.sum) .. "  " .. (e.why ~= "" and e.why .. ", " or "") .. M.source(e.mod) or "-"
      end)
    end
    page:help("All of it, with a receipt for each, is in the app Bank on the phone.")
  end

  function L.tick(now)
    if odd > 0 and now >= oddAt then note("unexplained", odd, "Not booked by a mod"); odd = 0 end
    washTick(now)
  end
  function L.stop() if odd > 0 then note("unexplained", odd, "Not booked by a mod"); odd = 0 end end
  return L
end

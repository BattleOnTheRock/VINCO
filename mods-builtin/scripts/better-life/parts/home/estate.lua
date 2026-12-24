-- The agency of Home and sleep: homes on the market, viewings, buying in full or with a mortgage, letting, selling, the app Homes
-- on the phone, and what you see of it in the world. Part of parts/home (main.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work.
-- Homes are sold on the phone, with keys at
-- the door, selling through an agent, homes that need work, no stars in your own home. The real doors: vh.doors_near (NOTICE.md).
-- What came with 0.10 stands in files of its own, which E.extend() loads and hands the table A: town (prices by part of town, hours of
-- work), looks (faults, surveys, agents, appointments), talks (haggling, other buyers, a deposit, part exchange), hammer (forced
-- sales), loans, keep (wear, repairs, builders, guests, letters), sales (buyers at your door), steps (goals), pages (the app).
--   money     pay() takes it from the wallet or, when that is not enough, from the account; above $5,000 always from the account, but
--             a home of up to $20,000 may be paid in cash. A booking of the account is only asked for; what it was for (DONE) happens
--             when the account shows it. "deal" is saved before the bank is asked: a crash, a death or a load loses nothing and pays
--             nothing twice. A booking given up is watched for three more minutes ("late"): should it come after all, it counts.
--             DONE answers "back" when what was paid for cannot be had any more: then the money comes back
--   for you   owe() keeps what you are to get ("owed_out") until it really is booked, with a full wallet and over a restart too
--   events    "untaxed" {amount, what} tells Economy that a home is neither shopping nor income; "bill" sends it the instalments
--   keys      a home bought on the phone has no arrival point until you were at its door: nobody is put where nobody stood
return function(vh, H)
  local n = vh.native
  local E = {}
  local KINDS = {{"room", "Motel rooms", "Motel room"}, {"trailer", "Mobile homes", "Mobile home"}, {"house", "Houses", "House"}, {"flat", "Apartments", "Apartment"}, {"villa", "Villas", "Villa"}}
  local ONE = {}
  for _, k in ipairs(KINDS) do ONE[k[1]] = k[3] end
  local DOWN, FEE = 0.2, 0.03                     -- the part you pay yourself with a mortgage; the agent's share of a sale
  local MISSED = 5                                -- so many instalments in a row not paid: the bank takes the home
  local MOST = 2000000                            -- the bank moves no more at a time
  local ASK, CHANCE = {90, 100, 110, 120}, {65, 45, 25, 12}      -- % of the value asked, % chance of an offer a day
  local loans = vh.store.get("loans", {})         -- home key -> {left, days, rate, amount, open, missed, due}
  local sale = vh.store.get("sale", {})           -- home key -> {ask = 1..4, offer, days}
  local works = vh.store.get("works", {})         -- home key -> {done = 0..5, hired}: a home that needed work when you bought it
  local JOBS = {"Roof and walls", "Wiring", "Water and drains", "Kitchen and bath", "Paint and floors"}
  local WORN, GAIN, OWN, FIRM = 0.6, 0.08, 0.05, 0.08            -- of the full price: what it costs worn, what a job adds, what it costs done by yourself or by builders
  local fav = vh.store.get("fav", {})             -- home id -> true: remembered
  local market = vh.store.get("market", {})       -- kind -> index (1 = as listed), hist: the average of the last days
  local deal = vh.store.get("deal", false)        -- a booking of the account on its way: {kind, k, sum, from, into, ...}
  local late, lateTill = vh.store.get("late", nil), vh.ticks() + 60000      -- one that was given up; the bank may still book it
  local owed, nextOwe = vh.store.get("owed_out", {}), 0      -- money for you: {sum, text, income = kind for Economy, or nil}
  local A = {}                                    -- what the files of E.extend share
  local strict, till = true, vh.ticks() + 20000   -- after a load only the exact amount counts: it may be another save's account
  local econ, econAt = nil, -99999                -- what Economy says of you
  local DONE = {}
  local app                                       -- the page being looked at

  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function money(v)
    local s = tostring(math.floor(math.abs(v) + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
    return (v < -0.5 and "-$" or "$") .. s
  end
  local function save(what, v) vh.store.set(what, v) end
  local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p, p and n("ENTITY::GET_ENTITY_COORDS", p, true) end
  local function short(h) return (h.name:gsub(" %(.*%)$", "")) end
  local function say(text) vh.notify("Homes: " .. text) end
  local function letter(subject, text, path) vh.emit("mail", {from = "home", sender = "Leonida Homes", subject = subject, text = text, app = "home.estate", path = path}) end
  local function bank() return vh.has("bank") and vh.bank() or nil end
  local function economy() return vh.ticks() - econAt < 12000 and econ or nil end
  vh.on("economy", function(_, v) if type(v) == "table" then econ, econAt = v, vh.ticks() end end)
  local function sizeText(m2)
    if vh.has("units") and vh.units() == "imperial" then return math.floor(m2 * 10.764 / 10 + 0.5) * 10 .. " sq ft" end
    return m2 .. " m²"
  end
  local function rooms(h) return h.rooms == 1 and "1 room" or h.rooms .. " rooms" end
  local function about(h) return ONE[h.kind] .. " · " .. rooms(h) .. " · " .. sizeText(h.size) end      -- words first: the translation takes two pieces apart
  local function byKey(k) for _, h in ipairs(H.mine()) do if H.keyOf(h) == k then return h end end end
  local function byId(id) for _, h in ipairs(H.list) do if h.id == id then return h end end end

  -- -------------------------------------------------------------------------------------------------- what a home costs
  local function index(h)                         -- the market of its kind, and of its part of town
    if H.cfg().market == false or not h.kind then return 1 end
    return math.max(0.7, math.min(1.5, (tonumber(market[h.kind]) or 1) * (A.town and A.town.index(h) or 1)))
  end
  local function rounded(v) local s = v >= 100000 and 1000 or v >= 10000 and 100 or 50; return math.floor(v / s + 0.5) * s end
  local function whole(h) local i = index(h); return i == 1 and (h.price or H.spot) or rounded((h.price or H.spot) * i) end
  local function listed(h) return h.worn and rounded(whole(h) * WORN) or whole(h) end
  local function price(h) return A.talks and A.talks.agreed(h) or listed(h) end      -- what you agreed on, as long as it holds
  local function toDo(h) local w = h.worn and works[H.keyOf(h)]; return w and w.done < #JOBS and w or nil end      -- yours, and not finished
  E.works = toDo
  local function value(h)                         -- what a buyer would pay for yours
    local w = toDo(h)
    return math.max(50, (w and rounded(whole(h) * (WORN + GAIN * w.done)) or whole(h)) + H.furniture(h) + (A.keep and A.keep.worth(h) or 0))
  end
  E.price = price
  local function rentOf(sum) return math.min(5000, math.floor(sum * (H.cfg().rent or 0) / 100)) end
  local function forSale(p, most)                 -- not yours, the nearest first
    local list = {}
    for _, h in ipairs(H.list) do if not H.owned()[h.id] and not (A.talks and A.talks.gone(h)) then list[#list + 1] = h end end
    if p then table.sort(list, function(a, b) return flat(p, a) < flat(p, b) end) end
    for i = #list, (most or #list) + 1, -1 do list[i] = nil end
    return list
  end
  E.forSale = forSale
  function E.onMap(p)                             -- those near you, and what you remembered
    local list, seen = forSale(p, 12), {}
    for _, h in ipairs(list) do seen[h.id] = true end
    for id in pairs(fav) do local h = byId(id); if h and not seen[id] and not H.owned()[id] then list[#list + 1] = h end end
    return list
  end
  local function marketDay()
    if H.cfg().market == false then return end
    local sum = 0
    for _, k in ipairs(KINDS) do
      local v = tonumber(market[k[1]]) or 1
      v = v + (1 - v) * 0.04 + (math.random() + math.random() - 1) * 0.045
      market[k[1]] = math.max(0.75, math.min(1.35, v))
      sum = sum + market[k[1]]
    end
    market.hist = type(market.hist) == "table" and market.hist or {100}
    table.insert(market.hist, sum / #KINDS * 100)
    if #market.hist > 30 then table.remove(market.hist, 1) end
    save("market", market)
  end
  local function change(v) return string.format("%s%.1f %%", v < 1 and "-" or "+", math.abs(v - 1) * 100) end

  -- -------------------------------------------------------------------------------------------------- the money
  local function pay(sum, what)                   -- why not, or nil: paid, or on its way
    if deal then return "Your last payment is still on its way" end
    sum = math.floor(sum)
    if sum < 1 then return "Nothing to pay" end
    what.sum = sum
    if sum <= (what.kind == "buy" and 20000 or 5000) and (vh.cash() or 0) >= sum then
      local ok, why = vh.cash_take(sum)
      if not ok then return tostring(why) end
      vh.emit("untaxed", {amount = -sum, what = what.text})
      vh.emit("expense", {from = "home", what = tostring(what.text), sum = sum, kind = "home", free = true})
      if DONE[what.kind](what, true) == "back" then A.owe(sum, "Money back: " .. tostring(what.text)) end
      return
    end
    local b = bank()
    if not b or not vh.has("bank_take") then return "Not enough in your wallet" end
    if b <= sum then return "Not enough money: neither in the wallet nor in the account" end
    if sum > MOST then return "The bank moves " .. money(MOST) .. " at a time" end
    what.from = b
    deal, strict, till = what, false, vh.ticks() + 15000
    save("deal", deal)
    local ok, why = vh.bank_take(sum)
    vh.log("home: " .. what.kind .. ", " .. sum .. " from the account: " .. tostring(why))
    if not ok then deal = false; vh.store.delete("deal"); return tostring(why) end
    vh.emit("untaxed", {amount = -sum, what = what.text})
    vh.emit("expense", {from = "home", what = tostring(what.text), sum = sum, kind = "home", free = true})
  end
  local function payOut(sum, what)                -- into the account
    if deal then return "Your last payment is still on its way" end
    local b = bank()
    if not b or not vh.has("bank_add") then return "The account can't be reached" end
    sum = math.min(MOST, math.floor(sum))
    if sum < 1 then return "Nothing to pay" end
    what.sum, what.from, what.into = sum, b, true
    deal, strict, till = what, false, vh.ticks() + 15000
    save("deal", deal)
    local ok, why = vh.bank_add(sum)
    vh.log("home: " .. what.kind .. ", " .. sum .. " into the account: " .. tostring(why))
    if not ok then deal = false; vh.store.delete("deal"); return tostring(why) end
    if what.income then vh.emit("income", {from = "home", what = what.text, sum = sum, kind = what.income, cost = what.cost}) end      -- told before the account shows it
    if what.income ~= "rent" then vh.emit("untaxed", {amount = sum, what = what.text}) end      -- a sale goes through a notary; rent is income like any other
  end
  local function settle(d, there)                 -- what it was for happens now, or not at all
    if DONE[d.kind] and DONE[d.kind](d, there) == "back" and there and not d.into then A.owe(d.sum, "Money back: " .. tostring(d.text)) end
  end
  local function dealTick(now)
    if not deal then return end
    local b = bank()
    if not b then return end
    local moved = deal.into and b - deal.from or deal.from - b
    local there
    if strict then there = moved == deal.sum
    elseif moved ~= deal.sum and moved * 2 >= deal.sum then      -- something else may be booked in the same moment; or it is a load: then "player_spawned" comes now
      deal.seen = deal.seen or now
      there = now - deal.seen >= 1500
      if not there then return end
    else there, deal.seen = moved == deal.sum, nil end
    if not there and now <= till then return end
    local d = deal
    deal = false
    vh.store.delete("deal")
    vh.log("home: " .. d.kind .. ", " .. d.sum .. (there and " booked" or " never came"))
    if not there then late, lateTill = d, vh.ticks() + 180000; save("late", d)
    elseif late then late.from = late.from + (d.into and d.sum or -d.sum); save("late", late) end
    settle(d, there)
  end
  local function lateTick(now)                    -- the bank took its time: to the dollar, or it was something else
    if not late or deal then return end
    local b = bank()
    if not b then return end
    local d = late
    local came = (d.into and b - d.from or d.from - b) == d.sum
    if not came and now <= lateTill then return end
    late = nil
    vh.store.delete("late")
    if came then vh.log("home: " .. d.kind .. ", " .. d.sum .. " booked after all"); settle(d, true) end
  end
  function A.owe(sum, text, income)               -- for you, as soon as the wallet or the bank takes it
    sum = math.floor(sum)
    if sum < 1 then return end
    owed[#owed + 1] = {sum = math.min(MOST, sum), text = text, income = income}
    save("owed_out", owed)
  end
  function DONE.owed(d, ok)
    if ok then table.remove(owed, 1); save("owed_out", owed); say(tostring(d.text) .. ", " .. money(d.sum)) else nextOwe = lateTill end
  end
  local function oweTick(now)
    if #owed == 0 or deal or now < nextOwe then return end
    nextOwe = now + 5000
    local o = owed[1]
    if o.sum <= 5000 and vh.cash_add(o.sum) then
      vh.emit(o.income and "income" or "untaxed", o.income and {from = "home", what = o.text, sum = o.sum, kind = o.income} or {amount = o.sum, what = o.text})
      return DONE.owed(o, true)
    end
    if payOut(o.sum, {kind = "owed", text = o.text, income = o.income}) then nextOwe = now + 60000 end      -- a full wallet: into the account
  end
  local function again()                          -- a load: it may be the account of another save
    if deal then strict, till = true, vh.ticks() + 20000 end
    if late then lateTill = math.min(lateTill, vh.ticks() + 60000) end
  end
  vh.on("player_spawned", again)

  -- -------------------------------------------------------------------------------------------------- buying
  local function rate() local e = economy(); local s = e and tonumber(e.score) or 640; return s >= 740 and 0.004 or s >= 640 and 0.006 or 0.009 end
  local function noLoan(h)                        -- why the bank says no
    local e = economy()
    if price(h) < 10000 then return "No mortgage under $10,000" end
    if A.talks and h.id and A.talks.cashOnly(h) then return "You said you pay in full" end
    if e and e.broke then return "Not so soon after a bankruptcy" end
    if e and e.late then return "Not with late bills" end
    local c = 0
    for _ in pairs(loans) do c = c + 1 end
    return c >= 2 and "Two mortgages are the most" or nil
  end
  function E.buy(h, days, at, o)                  -- days: a mortgage over so many days; at: where you stand, if at its door; o: {down, rate} of a mortgage you worked out
    if H.owned()[h.id] then return say(short(h) .. " - already yours") end
    if H.wanted() then return say("not while the police are after you") end
    if A.talks and A.talks.gone(h) then return say(short(h) .. " - sold to somebody else") end
    local p, held = price(h), A.talks and A.talks.held(h) or 0      -- held: your deposit, it counts
    local down = days and math.ceil(p * (o and o.down or DOWN)) or p
    local why = days and noLoan(h)
    why = why or pay(math.max(1, down - held), {kind = "buy", k = h.id, price = p, days = days, down = down, rate = days and (o and o.rate or rate()) or nil, at = at and {x = at.x, y = at.y, z = at.z}, text = "Home bought: " .. short(h)})
    if why then return say("not bought - " .. why) end
    if deal then say(short(h) .. " - the money is on its way") end
  end
  function DONE.buy(d, ok)
    local h = byId(d.k)
    if not h then return "back" end
    if not ok then return say("not bought - the bank did not book the payment") end
    if H.owned()[h.id] then return "back" end       -- paid once more by a booking that came late
    H.gain(h, d.price, d.at)
    if h.worn then works[d.k] = {done = 0}; save("works", works) end
    if d.days then
      local rest = d.price - (d.down or d.sum)
      loans[d.k] = {left = rest, days = d.days, rate = d.rate, amount = rest, open = 0, missed = 0}
      save("loans", loans)
      letter("your mortgage", string.format("%s: %s, in %d daily instalments with %.1f %% interest a day on what is left.", short(h), money(rest), d.days, d.rate * 100), "my:" .. d.k)
    end
    if A.bought then A.bought(h, d) end
    if fav[h.id] then fav[h.id] = nil; save("fav", fav) end
    if E.viewing and E.viewing.h == h then E.stopViewing() end
    if E.seeing and E.seeing.h == h then E.seeing = nil end
    vh.note{kind = "receipt", title = short(h), text = d.at and "The home is yours - welcome home" or "The home is yours - the keys wait at the door", amount = "- " .. money(d.sum)}
  end
  function E.lost(k)                              -- sold or taken: nothing of it stays here
    loans[k], sale[k], works[k] = nil, nil, nil
    if A.keep then A.keep.forget(k) end
    save("works", works)
    save("loans", loans)
    save("sale", sale)
  end
  function E.loanOf(k) return loans[k] end

  -- the mortgage: one instalment a day. With Economy it is a bill like any other; without it, the bank takes it itself.
  local function finished(k, h)
    loans[k] = nil
    letter("your mortgage is paid off", short(h) .. ": the last instalment has arrived. The home belongs to you alone now.", "my:" .. k)
  end
  local function missed(k, h, l)
    l.missed = (l.missed or 0) + 1
    if l.missed >= MISSED then
      if A.loans then A.loans.taken(h, l) end
      H.lose(h)
      letter("we took the home back", short(h) .. ": " .. MISSED .. " instalments were not paid. The home belongs to the bank now, and the debt is gone.")
      return say(short(h) .. " - the bank has taken it back")
    end
    local open, more = l.open, A.loans and A.loans.step(k, h, l) or ""      -- the step may add a fee: the letter names what was open before it
    letter("your instalment is missing", string.format("%s: %s is open. After %d missed instalments the bank takes the home. Missed so far, %d.", short(h), money(open), MISSED, l.missed) .. (more ~= "" and " " .. more or ""), "my:" .. k)
    say(short(h) .. " - no money for the mortgage")
  end
  function DONE.instalment(d, ok)
    local l, h = loans[d.k], byKey(d.k)
    if not l or not h then return end
    if ok then l.open, l.missed = math.max(0, l.open - d.sum), 0 elseif not d.told then missed(d.k, h, l) end
    if loans[d.k] and l.left <= 0 and l.open <= 0 then finished(d.k, h) end
    save("loans", loans)
  end
  function DONE.payoff(d, ok)
    local h = byKey(d.k)
    if not loans[d.k] or not h then return "back" end
    if not ok then return say("the bank did not book the payment") end
    finished(d.k, h)
    save("loans", loans)
    vh.note{kind = "receipt", title = short(h), text = "The mortgage is paid off", amount = "- " .. money(d.sum)}
  end
  local function loanDay()
    local any
    for k, l in pairs(loans) do
      any = true
      if A.loans and A.loans.pausing(l) then      -- a pause you asked for: the interest goes on
      elseif l.left > 0 then
        local part, interest = math.ceil(l.left / math.max(1, l.days)), math.ceil(l.left * l.rate)
        l.left, l.days = l.left - part, math.max(0, l.days - 1)
        local h = byKey(k)
        if economy() and h then
          vh.emit("bill", {from = "Leonida Homes", what = "mortgage: " .. short(h):sub(1, 40), amount = part + interest})
          if l.left <= 0 and l.open <= 0 then finished(k, h) end
        else l.open = l.open + part + interest end
      end
      if l.open > 0 then l.due = true end
      local h = economy() and byKey(k)
      if h and A.loans then A.loans.watched(k, h, l, econ.late == true) end
    end
    if any then save("loans", loans) end
  end
  local function loanTick()                       -- one after the other, once a day each
    if deal then return end
    for k, l in pairs(loans) do
      local h = l.due and byKey(k)
      if h then
        l.due = nil
        if pay(l.open, {kind = "instalment", k = k, text = "Mortgage: " .. short(h)}) then missed(k, h, l); save("loans", loans) end
        return
      end
    end
  end

  -- -------------------------------------------------------------------------------------------------- a home that needs work
  local function jobCost(h, hire) return rounded(whole(h) * (hire and FIRM or OWN)) end
  local function jobDone(k, h)
    local w = works[k]
    if not w then return end
    w.done, w.hired = w.done + 1, nil
    save("works", works)
    if w.done < #JOBS then return say(short(h) .. " - done, " .. #JOBS - w.done .. " to go") end
    if A.keep then A.keep.renewed(k) end
    vh.note{kind = "receipt", title = short(h), text = "The renovation is finished. Now it is worth its full price", amount = money(value(h))}
  end
  local function job(h, hire)                     -- the next one: with your own hands (three hours) or by builders (until noon tomorrow)
    local w, k = toDo(h), H.keyOf(h)
    if not w or w.hired then return end
    local why = pay(jobCost(h, hire), {kind = "job", k = k, hire = hire, text = "Renovation: " .. short(h)})
    if why then return say("no renovation - " .. why) end
    if deal then say(short(h) .. " - the money is on its way") end
  end
  function DONE.job(d, ok)
    local h = byKey(d.k)
    local w = h and toDo(h)
    if not w then return "back" end
    if not ok then return say("no renovation - the bank did not book the payment") end
    H.invest(h, d.sum)
    if d.hire then
      w.hired = true
      save("works", works)
      return say(short(h) .. " - the builders are at work, done at noon tomorrow")
    end
    H.labour(JOBS[w.done + 1] .. " ...", 180, function() jobDone(d.k, h) end)
  end
  local function worksDay()
    for k, w in pairs(works) do local h = w.hired and byKey(k); if h then jobDone(k, h) end end
  end

  -- -------------------------------------------------------------------------------------------------- selling
  local function left(k) local l = loans[k]; return l and l.left + l.open or 0 end
  local function fee(k, offer) return sale[k] and sale[k].own and 0 or math.floor(offer * FEE) end      -- sold by yourself: nobody else earns
  local function net(k, offer) return offer - fee(k, offer) - left(k) end
  local function saleDay()
    for k, s in pairs(sale) do
      local h = byKey(k)
      if not h then sale[k] = nil
      elseif A.sales and A.sales.day(k, s, h) then      -- you sell it yourself, or the buyer waits for the bank
      elseif s.offer then
        s.days = s.days - 1
        if s.days <= 0 then s.offer, s.cond, s.tried = nil, nil, nil; letter("the offer is gone", short(h) .. ": the buyer did not want to wait any longer.", "my:" .. k) end
      elseif math.random(100) <= CHANCE[s.ask] then
        s.offer, s.days = rounded(value(h) * ASK[s.ask] / 100 * (0.94 + math.random() * 0.06)), 3
        s.limit, s.tried = math.floor(s.offer * (1 + math.random() * 0.06)), nil      -- what they would give at the most
        letter("an offer for your home", short(h) .. ": " .. money(s.offer) .. " are offered. The buyer waits three days for your answer.", "my:" .. k)
        say(short(h) .. " - an offer of " .. money(s.offer))
      end
    end
    save("sale", sale)
  end
  local function offers() local c = 0; for _, s in pairs(sale) do if s.offer then c = c + 1 end end return c end
  local function badge() if vh.has("phone_badge") then vh.phone_badge("estate", offers()) end end
  local function accept(k)
    local h, s = byKey(k), sale[k]
    if not h or not s or not s.offer then return end
    if H.lastSafe(h) then return say("empty the safe first") end
    if A.sales and A.sales.waits(k, s, h) then return end
    local sum = net(k, s.offer)
    local why = sum < 1 and "The mortgage is higher than the offer" or payOut(sum, {kind = "sell", k = k, text = "Home sold: " .. short(h), income = "sale", cost = math.min(sum, H.paid(h)), offer = s.offer, fee = fee(k, s.offer), bank = left(k)})
    if why then return say("not sold - " .. why) end
    say(short(h) .. " - the money is on its way")
  end
  function DONE.sell(d, ok)
    local h = byKey(d.k)
    if not h then return end
    if not ok then return say("not sold - the bank did not book the payment") end
    if A.sales then A.sales.done(h, d) end
    H.lose(h)
    badge()
    vh.note{kind = "receipt", title = short(h), text = "Sold. All the best to the new owner", amount = "+ " .. money(d.sum)}
  end
  function E.day()
    marketDay()
    loanDay()
    saleDay()
    worksDay()
    if A.day then A.day() end
    badge()
  end

  -- -------------------------------------------------------------------------------------------------- in the world
  function E.stopViewing(there)
    local v = E.viewing
    if not v then return end
    E.viewing = nil
    if v.on then vh.emit("guide_off", {from = "Homes"}) end
    if vh.has("task_line") then vh.task_line("home.estate") end
    if there then
      E.seeing = {h = v.h, till = vh.ticks() + 600000}      -- its doors are open for ten minutes, or until you leave
      say(short(v.h) .. " - look around, the key at the door shows the offer")
    end
  end
  -- Real doors: of homes of yours, and of the one you view. A script of the game may lock them again, so they are looked at
  -- every 0.8 s while you are near; what was unlocked is locked again once you are away.
  local open, doorAt, counted = {}, 0, {}         -- door id -> {h, x, y, tries}; home id -> doors with a lock around it
  local function reach(h) return h.kind == "room" and 7 or h.kind == "flat" and 9 or math.min(24, math.sqrt(h.size or 60) * 0.85 + 3) end
  local function lockAgain(all, p, mayOpen)
    for id, d in pairs(open) do
      if all or not mayOpen(d.h) or flat(p, d) > 60 then vh.door_lock(id, true); open[id] = nil end
    end
  end
  function E.doors(now)
    if now < doorAt or not vh.has("doors_near") then return end
    doorAt = now + 800
    local _, p = me()
    if not p then return end
    if E.seeing and (now > E.seeing.till or flat(p, E.seeing.h) > 60) then E.seeing = nil end
    local function mayOpen(h) return H.cfg().doors ~= false and (H.owned()[h.id] and H.door(h) ~= nil or E.seeing ~= nil and E.seeing.h == h) end
    if next(open) then lockAgain(false, p, mayOpen) end
    if H.busy() then return end
    for _, h in ipairs(H.list) do
      if flat(p, h) <= 50 and mayOpen(h) then
        local at = (h.kind == "room" or h.kind == "flat") and H.door(h) or h      -- a motel: only the door at your own room
        local list, most, c = vh.doors_near(at.x, at.y, at.z, reach(h)), h.kind == "room" and 1 or h.kind == "flat" and 2 or 12, 0
        for _, d in ipairs(list or {}) do
          if d.lockable and math.abs(d.z - at.z) <= 7 and c < most then
            c = c + 1
            local mine = open[d.id]
            if d.locked and (not mine or mine.tries < 40) then
              if vh.door_lock(d.id, false) then
                open[d.id] = mine or {h = h, x = d.x, y = d.y, tries = 0}
                open[d.id].tries = open[d.id].tries + 1
              end
            elseif not d.locked and mine then mine.tries = 0 end
          end
        end
        if list and counted[h.id] ~= c then counted[h.id] = c; vh.log("home: " .. h.id .. ", " .. c .. " real doors of " .. #list .. " near") end
      end
    end
  end
  vh.on_stop(function() if next(open) then lockAgain(true) end end)

  -- Stars that begin inside your own home: the game takes you for a burglar there. At most once a minute, never in a mission.
  local stars, quiet = false, 0
  function E.police(now)
    local before = stars
    stars = H.wanted() or false
    if not stars or before or now < quiet or H.cfg().private == false or (vh.has("mission") and vh.mission() ~= false) then return end
    local ped, p = me()
    if not p or (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0) == 0 then return end
    for _, h in ipairs(H.mine()) do
      if h.id and H.door(h) and flat(p, h) <= 25 and math.abs(p.z - h.z) <= 8 then
        n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped)
        quiet, stars = now + 60000, false
        vh.log("home: stars that began in " .. h.id .. " cleared")
        return say("this is your home - the police leave again")
      end
    end
  end

  function E.view(h)                              -- an appointment: the way there, and the line at the top
    E.stopViewing()
    local _, p = me()
    E.viewing = {h = h, from = math.max(50, p and flat(p, h) or 50), on = true}
    vh.emit("guide_to", {name = short(h), x = h.x, y = h.y, z = h.z, from = "Homes"})
    say(short(h) .. " - follow the route to your viewing")
  end
  local function offerPanel(h)
    local p, _, at = price(h), me()
    local down, no, r = math.ceil(p * DOWN), noLoan(h), rate()
    local have = math.max(vh.cash() or 0, (bank() or 0) - 1)
    local options = {{id = "full", text = "Pay in full", right = money(p), why = have < p and "Not enough money" or nil}}
    for _, days in ipairs({10, 30}) do
      options[#options + 1] = {id = "loan" .. days, text = "Mortgage over " .. days .. " days", right = money(down) .. " now", why = no or have < down and "Not enough money" or nil}
    end
    options[#options + 1] = {id = "fav", text = fav[h.id] and "Forget it again" or "Remember it"}
    if A.talks then options[#options + 1] = {id = "less", text = "Make an offer", right = A.talks.state(h) and "agreed" or nil, why = A.talks.state(h) and "You have a price already" or A.talks.left(h) == 0 and "They have heard enough for today" or nil} end
    if A.looks and h.kind ~= "room" then options[#options + 1] = {id = "look", text = "Look around"} end
    vh.decide{title = short(h), text = (h.worn and "Needs work" or ONE[h.kind]) .. " · " .. rooms(h) .. " · " .. sizeText(h.size) .. " · " .. h.area, options = options, confirm = "Choose", cancel = "Not now",
      note = string.format("Rent about %s a day. Mortgage: %.1f %% interest a day.", money(rentOf(p)), r * 100),
      on_answer = function(id)
        if id == "full" then E.buy(h, nil, at)
        elseif id == "loan10" or id == "loan30" then E.buy(h, id == "loan10" and 10 or 30, at)
        elseif id == "fav" then E.remember(h)
        elseif id == "less" then A.talks.panel(h)
        elseif id == "look" then say(A.looks.look(h)) end
      end}
  end
  local function homePanel(h)                     -- six at the most: what this home has not got makes room first
    local function need(what) return not H.has(h, what) and "Not in this home yet" or nil end
    local a, cash = H.actions, vh.cash() or 0
    local options = {{id = "rest", text = "Sleep"}, {id = "eat", text = "Eat something", why = need("kitchen")}, {id = "shower", text = "Take a shower"},
        {id = "medicine", text = "Medicine cabinet", why = need("cabinet")}, {id = "put", text = "Money into the safe", right = money(math.min(cash, H.cfg().amount or 0)), why = need("safe") or cash < 1 and "No cash in your wallet" or nil},
        {id = "take", text = "Money out of the safe", right = money(H.safe()), why = need("safe") or H.safe() < 1 and "The safe is empty" or nil}}
    local w, post = toDo(h), A.keep and A.keep.letters(H.keyOf(h)) or 0
    if post > 0 then table.insert(options, 1, {id = "post", text = "Letterbox", right = tostring(post)}) end
    if w then table.insert(options, 1, {id = "job", text = JOBS[w.done + 1], right = money(jobCost(h)), why = w.hired and "The builders are at work" or deal and "One moment, the bank is busy" or nil}) end
    while #options > 6 do
      local out = #options
      for i = #options, 1, -1 do if options[i].why and options[i].id ~= "job" then out = i break end end
      table.remove(options, out)
    end
    vh.decide{title = short(h), text = "What would you like to do?", confirm = "Do it", cancel = "Nothing", options = options,
      on_answer = function(id) if id == "job" then job(h) elseif id == "post" then A.keep.open(H.keyOf(h)) elseif a[id] then a[id]() end end}
  end
  function E.remember(h)
    fav[h.id] = not fav[h.id] or nil
    save("fav", fav)
    H.placeMarks()
  end
  local key                                       -- the key on offer: {id, what, h}
  local function close() if key then vh.note_close(key.id); key = nil end end
  E.close = close
  local function offer(what, h, spec)
    if key and key.what == what and key.h == h then return end
    close()
    local id = vh.prompt(spec)
    if id then key = {id = id, what = what, h = h} end
  end
  local signs = {}                                -- the homes whose sign may be drawn now
  local function look(now)                        -- twice a second
    local ped, p = me()
    if not p then signs = {}; return close() end
    local cfg, best, bestD = H.cfg(), nil, nil
    signs = {}
    local range = cfg.signs or 0
    local function see(h, own)
      local at = own and H.door(h) or h
      local d = flat(p, at)
      if d < range then signs[#signs + 1] = {h = h, own = own, x = at.x, y = at.y, z = at.z, d = d} end
      if math.abs(p.z - at.z) <= 8 and (not bestD or d < bestD) then best, bestD = {h = h, own = own}, d end
    end
    for _, h in ipairs(H.mine()) do see(h, true) end
    for _, h in ipairs(H.list) do if not H.owned()[h.id] then see(h, false) end end
    table.sort(signs, function(a, b) return a.d < b.d end)
    for i = #signs, 5, -1 do signs[i] = nil end
    if E.viewing and flat(p, E.viewing.h) < 25 then E.stopViewing(true) end
    if vh.has("task_line") then
      local v = E.viewing
      if v then
        local d = flat(p, v.h)
        vh.task_line("home.estate", {left = "Viewing: " .. short(v.h), mid = H.far(d), right = money(price(v.h)), progress = math.max(0, math.min(1, 1 - d / v.from))})
      elseif range > 0 and best and best.own and bestD <= 30 and toDo(best.h) then
        local w = toDo(best.h)
        vh.task_line("home.estate", {left = "Renovation: " .. short(best.h), mid = w.hired and "The builders are at work" or JOBS[w.done + 1], right = w.done .. " of " .. #JOBS, progress = w.done / #JOBS})
      elseif range > 0 and best and not best.own and bestD <= 30 then
        vh.task_line("home.estate", {left = "For sale: " .. short(best.h), mid = rooms(best.h) .. " · " .. sizeText(best.h.size), right = money(price(best.h))})
      end
    end
    if cfg.key == false or not vh.has("prompt") or not best or H.busy() or H.wanted() or not n("PED::IS_PED_ON_FOOT", ped) then return close() end
    local h = best.h
    if best.own and not H.door(h) then
      if bestD > 20 then return close() end
      offer("keys", h, {text = "Take the keys", on_use = function()
        close()
        local _, at = me()
        if at and flat(at, h) <= 25 then H.setDoor(h, at); vh.note{kind = "receipt", title = short(h), text = "The keys are yours. Here you arrive from now on"} end
      end})
    elseif best.own then
      if bestD > 4 then return close() end
      offer("home", h, {text = "At home", on_use = function() homePanel(h) end})
    else
      if bestD > 15 then return close() end
      offer("sale", h, {text = "View and buy", price = money(price(h)), on_use = function() offerPanel(h) end})
    end
  end
  local canDraw = vh.has("draw_icon") and vh.has("world_to_screen") and vh.has("draw_text")
  local function clamp(v) return math.max(0, math.min(1, v)) end
  function E.draw()                               -- a sign over the home: whose it is, what it costs, how far
    if #signs == 0 or not canDraw then return end
    local _, p = me()
    if not p then return end
    local range, drawn = H.cfg().signs or 0, {}
    for _, s in ipairs(signs) do
      local d = flat(p, s)
      local x, y = vh.world_to_screen(s.x, s.y, s.z + 4 + math.min(6, d * 0.02))
      local free = x and x > 0.04 and x < 0.96 and y > 0.06 and y < 0.88
      for _, o in ipairs(drawn) do if free and math.abs(o.x - x) < 0.09 and math.abs(o.y - y) < 0.085 then free = false end end
      local a = free and clamp((d - 5) / 6) * clamp((range - d) / (range * 0.4 + 1)) or 0
      if a > 0.06 then
        drawn[#drawn + 1] = {x = x, y = y}
        local alpha, size = math.floor(235 * a), 0.028 + 0.012 * clamp(1 - d / 150)
        vh.draw_icon("home", x, y, size, 0xFFFFFF00 | alpha, (s.own and 0x2F6F9F00 or 0x2E8B5700) | alpha)
        local below = y + size * 0.56
        for _, t in ipairs({{short(s.h), 0.016, 0}, {(s.own and "" or money(price(s.h)) .. " · ") .. H.far(d), 0.015, 0.018}}) do
          vh.draw_text(t[1], x + 0.0006, below + t[3] + 0.001, t[2], alpha * 3 // 4, 1)
          vh.draw_text(t[1], x, below + t[3], t[2], 0xF2F5F900 | alpha, 1)
        end
      end
    end
  end
  function E.tick(now)
    dealTick(now)
    lateTick(now)
    loanTick()
    oweTick(now)
    if A.tick then A.tick(now) end
    look(now)
    E.police(now)
    E.doors(now)
  end

  -- -------------------------------------------------------------------------------------------------- the app
  local BUDGETS = {{"Any price", 1e9}, {"Up to $10,000", 10000}, {"Up to $50,000", 50000}, {"Up to $150,000", 150000}, {"Up to $400,000", 400000}, {"What I can pay", 0}}
  local SORTS = {"Nearest first", "Cheapest first", "Dearest first", "Largest first"}
  local find = {kind = 0, budget = 1, sort = 1}
  local askAt = 2                                 -- the price asked on the page of a home of yours
  local roads = {}
  local function road(h)                          -- the street, asked once
    local k = H.keyOf(h)
    if roads[k] == nil then roads[k] = vh.has("street") and (vh.street({x = h.x, y = h.y, z = h.z})) or false end
    return roads[k] or nil
  end
  local function add(p, ...) for _, i in ipairs({...}) do p[#p + 1] = i end return p end
  local function step(text, names, at, set) return {kind = "step", text = text, right = names[at], on = function(dir) set((at - 1 + dir) % #names + 1) end} end
  local function row(h, p) return {text = short(h), sub = (h.worn and "Needs work" or ONE[h.kind]) .. " · " .. sizeText(h.size) .. " · " .. h.area .. (p and " · " .. H.far(flat(p, h)) or ""), right = money(price(h)), open = "h:" .. h.id} end
  local function waitRow(p) if deal then add(p, {kind = "text", tone = "warn", text = deal.into and "The bank is booking the money for your home." or "The bank is booking your payment."}) end end
  local function listPage(p)
    local names, top = {"All homes"}, math.max(vh.cash() or 0, (bank() or 0) - 1)
    for i, k in ipairs(KINDS) do names[i + 1] = k[2] end
    names[#names + 1] = "Needs work"
    local budgets = {}
    for i, b in ipairs(BUDGETS) do budgets[i] = b[1] end
    local list, limit, kind = {}, BUDGETS[find.budget][2], KINDS[find.kind]
    if limit == 0 then limit = top end
    for _, h in ipairs(forSale(p)) do if (find.kind == 0 or kind and h.kind == kind[1] or find.kind > #KINDS and h.worn) and price(h) <= limit then list[#list + 1] = h end end
    if find.sort > 1 then                         -- each price asked once: an offer that ends while the list is sorted must not change its order
      local by = {}
      for i, h in ipairs(list) do by[h] = {find.sort == 4 and -h.size or price(h) * (find.sort == 3 and -1 or 1), i} end
      table.sort(list, function(a, b) a, b = by[a], by[b]; if a[1] ~= b[1] then return a[1] < b[1] end return a[2] < b[2] end)
    end
    local page = {title = "For sale", step("What", names, find.kind + 1, function(i) find.kind = i - 1 end), step("Price", budgets, find.budget, function(i) find.budget = i end), step("Order", SORTS, find.sort, function(i) find.sort = i end),
      {kind = "section", text = #list == 1 and "1 home" or #list .. " homes"}}
    for i, h in ipairs(list) do if i <= 70 then add(page, row(h, p)) end end
    if #list == 0 then add(page, {kind = "text", text = "Nothing fits. Try another price or kind."}) end
    return page
  end
  local WORDS = {room = "One room, a bed and a door that locks. The cheapest way to have an address.", trailer = "Small, simple and yours. The neighbours hear everything.",
    house = "A house of your own with a real way in. The game keeps some doors locked: have a look before you buy.",
    flat = "You own the address. The entrance hall is there, the flat behind it is not.", villa = "Space, quiet and people who greet you first. Have a look before you buy: some have guests of their own."}
  local function homePage(h, p)
    local cost, r = price(h), rate()
    local down, no = math.ceil(cost * DOWN), noLoan(h)
    local have = math.max(vh.cash() or 0, (bank() or 0) - 1)
    local fields = {{"Area", h.area}}
    local street = road(h)
    if street then fields[2] = {"Street", street} end
    add(fields, {"Size", sizeText(h.size)}, {"Rooms", tostring(h.rooms)}, {"Rent", rentOf(cost) > 0 and not h.worn and "about " .. money(rentOf(cost)) .. " a day" or "$0"}, {"Property tax", money(cost * 0.01) .. " a week"})
    local page = {title = short(h), {kind = "card", text = ONE[h.kind], sub = p and H.far(flat(p, h)) or nil, right = money(cost), tone = "good", fields = fields}, {kind = "text", text = WORDS[h.kind]}}
    waitRow(page)
    if h.worn then
      add(page, {text = "Needs work", sub = "Five jobs, then it is worth its full price", right = money(whole(h)), tone = "warn"},
        {text = "A job by your own hands", sub = "Three hours each, at the home", right = money(jobCost(h)), tone = "quiet"}, {text = "A job by builders", sub = "One a day, done at noon", right = money(jobCost(h, true)), tone = "quiet"})
    end
    if index(h) ~= 1 then add(page, {text = "Since it was listed", right = change(index(h)), tone = index(h) > 1 and "warn" or "good"}) end
    add(page, E.viewing and E.viewing.h == h and {kind = "button", text = "Call the viewing off", on = function() E.stopViewing() end} or {kind = "button", text = "Go and see it", on = function() E.view(h) end},
      {text = "Remember it", sub = "Its marker stays on the map", right = fav[h.id] and "on" or "off", tone = fav[h.id] and "good" or "quiet", on = function() E.remember(h) end})
    if A.pages then A.pages.home(page, h) end
    add(page, {kind = "section", text = "Buy"},
      {kind = "button", text = "Pay in full, " .. money(cost), why = deal and "One moment, the bank is busy" or have < cost and "Not enough money" or nil, confirm = "Buy this home for " .. money(cost) .. "?", on = function() E.buy(h) end})
    for _, days in ipairs({10, 30}) do
      local rest = cost - down
      add(page, {kind = "button", text = "Mortgage over " .. days .. " days", why = deal and "One moment, the bank is busy" or no or have < down and "Not enough money" or nil, on = function() E.buy(h, days) end,
        confirm = string.format("Pay %s now and borrow %s? The first instalment is %s, one a day.", money(down), money(rest), money(math.ceil(rest / days) + math.ceil(rest * r)))})
    end
    return add(page, {kind = "text", text = "What the wallet can't pay comes from your account. Bought from here, the keys wait at the door."})
  end
  local function myPage(k, p)
    local h, page = byKey(k), {}
    if not h then return {title = "My homes", {kind = "text", text = "This home is not yours any more."}} end
    local now, l, s = value(h), loans[k], sale[k]
    local paid = H.paid(h)
    local up = now - paid - H.furniture(h)
    page = {title = short(h), {kind = "card", text = h.kind and ONE[h.kind] or "Your own spot", sub = p and H.far(flat(p, h)) or nil, right = "yours", tone = "good",
      fields = {{"Paid", money(paid)}, {"Worth now", money(now)}, {"Rent", H.let(h) and not toDo(h) and rentOf(H.letWorth(h)) > 0 and money(rentOf(H.letWorth(h))) .. " a day" or "$0"}, {"Mortgage", l and money(left(k)) or "$0"}}}}
    waitRow(page)
    if math.abs(up) >= 50 then add(page, {text = up > 0 and "Gained since you bought it" or "Lost since you bought it", right = money(up), tone = up > 0 and "good" or "bad"}) end
    if not H.door(h) then add(page, {kind = "text", tone = "warn", text = "The keys still wait at the door. Go there once, then you can always come home."}) end
    add(page, {kind = "button", text = "Lead me there", on = function() vh.emit("guide_to", {name = short(h), x = h.x, y = h.y, z = h.z, from = "Homes"}) end},
      {kind = "button", text = "Arrive where I stand now", why = not (p and flat(p, h) <= 40 and n("PED::IS_PED_ON_FOOT", (me()))) and "On foot at this home only" or nil, on = function() local _, at = me(); if at then H.setDoor(h, at); say("here you arrive from now on") end end},
      {text = "Let it while I am away", sub = "The rent comes at noon", right = H.let(h) and "on" or "off", tone = H.let(h) and "good" or "quiet", on = function() H.setLet(h, not H.let(h)) end})
    if (counted[h.id] or 0) > 0 then add(page, {text = "Real doors", sub = "They open for you and lock behind you", right = tostring(counted[h.id]), tone = "good"}) end
    local w = toDo(h)
    if w then
      local own, firm, stand = jobCost(h), jobCost(h, true), p and H.door(h) and flat(p, H.door(h)) <= 30 and n("PED::IS_PED_ON_FOOT", (me()))
      local cash = math.max(vh.cash() or 0, (bank() or 0) - 1)
      local busy = w.hired and "The builders are at work" or deal and "One moment, the bank is busy" or nil
      add(page, {kind = "section", text = "Renovation"}, {kind = "bar", text = "Finished", right = w.done .. " of " .. #JOBS, value = w.done / #JOBS, tone = "good"}, {text = "Next job", sub = JOBS[w.done + 1], tone = "quiet"},
        {kind = "button", text = "Do it myself, " .. money(own), why = busy or not stand and "On foot at this home only" or cash < own and "Not enough money" or nil, confirm = "Buy the material for " .. money(own) .. " and work for three hours?", on = function() job(h) end},
        {kind = "button", text = "Send builders, " .. money(firm), why = busy or cash < firm and "Not enough money" or nil, confirm = "Pay the builders " .. money(firm) .. "? They finish at noon tomorrow.", on = function() job(h, true) end},
        {kind = "text", text = "It brings no rent before that is finished."})
    end
    if l then
      local sum = left(k)
      add(page, {kind = "section", text = "Mortgage"},
        {kind = "bar", text = "Paid back", right = money(l.amount - l.left) .. " of " .. money(l.amount), value = clamp((l.amount - l.left) / math.max(1, l.amount)), tone = "good"},
        {text = "Instalments to go", right = tostring(l.days), tone = "quiet"})
      if l.open > 0 then add(page, {text = "Not paid yet", right = money(l.open), tone = "bad"}) end
      add(page, {kind = "button", text = "Pay it off, " .. money(sum), why = deal and "One moment, the bank is busy" or math.max(vh.cash() or 0, (bank() or 0) - 1) < sum and "Not enough money" or nil, confirm = "Pay the whole mortgage off for " .. money(sum) .. "?",
        on = function() local why = pay(sum, {kind = "payoff", k = k, text = "Mortgage paid off: " .. short(h)}); if why then say(why) end end})
    end
    if A.pages then A.pages.mine(page, k, h) end
    add(page, {kind = "section", text = "Furniture"})
    for _, e in ipairs(H.extras) do
      local got = H.has(h, e[1])
      add(page, {text = e[2], sub = e[4], right = got and "yours" or money(e[3]), tone = got and "quiet" or nil, confirm = not got and "Have it delivered for " .. money(e[3]) .. "?" or nil, on = not got and function() H.furnish(e, h) end or nil})
    end
    add(page, {kind = "section", text = "Sell"})
    if s and s.offer then
      local sum = net(k, s.offer)
      add(page, {kind = "head", text = "Offer", right = money(s.offer), sub = s.days == 1 and "Until tomorrow" or "For " .. s.days .. " more days", tone = "good"},
        {text = "Agent, 3 %", right = money(-fee(k, s.offer)), tone = "quiet"})
      if l then add(page, {text = "Mortgage", right = money(-left(k)), tone = "quiet"}) end
      add(page, {kind = "button", text = "Accept, " .. money(sum) .. " for you", why = deal and "One moment, the bank is busy" or sum < 1 and "The mortgage is higher than the offer" or nil, confirm = "Sell this home? " .. money(sum) .. " go to your account.", on = function() accept(k) end},
        {kind = "button", text = "Decline", on = function() s.offer, s.cond, s.wait = nil, nil, nil; save("sale", sale); badge() end})
    elseif s then
      add(page, {text = "On the market for", right = money(rounded(now * ASK[s.ask] / 100)), sub = "An offer can come every day at noon"},
        {kind = "button", text = "Take it off the market", on = function() if A.sales then A.sales.stop(k) else sale[k] = nil; save("sale", sale) end end})
    else
      local names = {}
      for i, a in ipairs(ASK) do names[i] = money(rounded(now * a / 100)) end
      add(page, step("Asking price", names, askAt, function(i) askAt = i end), {kind = "text", text = "The more you ask, the longer it takes. The agent gets 3 %."},
        {kind = "button", text = "Put it on the market", on = function() sale[k] = {ask = askAt}; save("sale", sale); say(short(h) .. " - on the market now") end})
    end
    if A.pages then A.pages.sell(page, k, h, askAt) end
    return page
  end
  local function minePage(p)
    local page, worth, rent = {title = "My homes"}, 0, 0
    for _, h in ipairs(H.mine()) do worth = worth + value(h); if H.let(h) and not toDo(h) then rent = rent + math.floor(H.letWorth(h) * (H.cfg().rent or 0) / 100) end end
    if #H.mine() == 0 then return add(page, {kind = "text", text = "You have no home yet."}) end
    add(page, {kind = "head", text = "Worth now", right = money(worth), sub = "Rent up to " .. money(math.min(5000, rent)) .. " a day"})
    if A.keep then
      local debt, costs = 0, 0
      for _, h in ipairs(H.mine()) do local run, insured = A.keep.costs(h); debt, costs = debt + left(H.keyOf(h)), costs + run + insured end
      if debt > 0 then add(page, {text = "Owed to the bank", right = money(debt), tone = "quiet"}) end
      if costs > 0 then add(page, {text = "Running costs", right = money(costs) .. " a day", tone = "quiet"}) end
    end
    waitRow(page)
    for _, h in ipairs(H.mine()) do
      local k = H.keyOf(h)
      local s = sale[k]
      add(page, {text = short(h), sub = s and s.offer and "An offer is waiting" or s and "On the market" or toDo(h) and "Needs work" or not H.door(h) and "The keys wait at the door" or p and H.far(flat(p, h)) or nil, right = money(value(h)), tone = s and s.offer and "good" or nil, open = "my:" .. k})
    end
    return page
  end
  local function marketPage()
    local hist = type(market.hist) == "table" and #market.hist > 1 and market.hist or nil
    local page = {title = "The market", hist and {kind = "chart", text = "All homes, thirty days", points = hist} or {kind = "text", text = "Prices move a little every day at noon. Come back tomorrow."}}
    for _, k in ipairs(KINDS) do
      local v = H.cfg().market ~= false and tonumber(market[k[1]]) or 1
      add(page, {text = k[2], right = change(v), tone = v > 1.02 and "bad" or v < 0.98 and "good" or "quiet"})
    end
    return add(page, {kind = "text", text = "Compared with the price they were listed at. Low: a good day to buy. High: a good day to sell."})
  end
  function app(path)
    local _, p = me()
    local more = A.pages and A.pages.page(path, p)      -- a page of its own
    if more then return more end
    local h = byId(path:match("^h:(.+)$"))
    if h then return H.owned()[h.id] and myPage(H.keyOf(h), p) or homePage(h, p) end
    local k = path:match("^my:(.+)$")
    if k then return myPage(k, p) end
    if path == "list" then return listPage(p) elseif path == "mine" then return minePage(p) elseif path == "market" then return marketPage() end
    if path == "fav" then
      local page = {title = "Remembered"}
      for _, x in ipairs(forSale(p)) do if fav[x.id] then add(page, row(x, p)); local t = A.pages and A.pages.note(x.id); if t then add(page, {kind = "text", text = t, tone = "quiet"}) end end end
      return #page > 0 and page or add(page, {kind = "text", text = "Nothing yet. Choose Remember it on the page of a home."})
    end
    local list, marked = forSale(p), 0
    for id in pairs(fav) do if byId(id) and not H.owned()[id] then marked = marked + 1 end end
    local page = {title = "Homes", {kind = "head", text = "Homes for sale", right = tostring(#list), sub = "All over Leonida"}}
    waitRow(page)
    if E.viewing then add(page, {text = "Your viewing", sub = short(E.viewing.h), right = p and H.far(flat(p, E.viewing.h)) or nil, tone = "good", open = "h:" .. E.viewing.h.id}) end
    if A.pages then A.pages.start(page) end
    add(page, {text = "Find a home", open = "list"}, {text = "My homes", sub = offers() > 0 and "An offer is waiting" or nil, right = tostring(#H.mine()), tone = offers() > 0 and "good" or nil, open = "mine"},
      {text = "Remembered", right = tostring(marked), open = "fav"}, {text = "The market", right = type(market.hist) == "table" and change(market.hist[#market.hist] / 100) or nil, open = "market"})
    if A.pages then A.pages.more(page) end
    if #list > 0 then add(page, {kind = "section", text = "Near you"}) end
    for i = 1, math.min(4, #list) do add(page, row(list[i], p)) end
    return page
  end
  -- What came with 0.10, once main.lua has the people: files that share the table A. One that is missing is simply not there.
  function E.extend(S, P)
    for k, v in pairs({H = H, E = E, S = S, P = P, DONE = DONE, KINDS = KINDS, ONE = ONE, MISSED = MISSED, DOWN = DOWN, ASK = ASK, CHANCE = CHANCE, loan = loans, sale = sale, works = works, fav = fav, market = market,
      flat = flat, money = money, save = save, me = me, short = short, say = say, letter = letter, bank = bank, economy = economy, byKey = byKey, byId = byId, rounded = rounded, whole = whole, listed = listed, price = price,
      value = value, toDo = toDo, index = index, change = change, rentOf = rentOf, forSale = forSale, pay = pay, payOut = payOut, rate = rate, noLoan = noLoan, left = left, fee = fee, net = net, accept = accept, badge = badge,
      sizeText = sizeText, about = about, add = add, step = step, row = row, waitRow = waitRow, homePage = homePage, myPage = myPage, clamp = clamp}) do A[k] = v end
    function A.busy() return deal and "One moment, the bank is busy" or nil end
    function A.have() return math.max(vh.cash() or 0, (bank() or 0) - 1) end
    local files = {"town", "looks", "talks", "hammer", "loans", "keep", "sales", "steps", "pages"}
    for _, f in ipairs(files) do
      local code = load(vh.read_file(f .. ".lua") or "", "=" .. f)
      code = code and code()
      if code then A[f] = code(vh, A) end
    end
    local function all(what, ...) for _, f in ipairs(files) do local g = A[f] and A[f][what]; if g then g(...) end end end
    function A.day() all("noon") end
    function A.bought(h, d) all("bought", h, d) end
    local nextOne = 0
    function A.tick(now)                           -- in a mission nobody waits, comes or bids: what was planned moves on ("postpone")
      if now < nextOne then return end
      nextOne = now + 1000
      all(vh.has("mission") and vh.mission() == true and "postpone" or "tick", now)
    end
    vh.on("player_spawned", function() vh.after(1500, function() all("again") end) end)      -- an older save has an earlier date: no wait gets longer by that
    E.more = A
  end
  -- what main.lua asks; without the files above everything is as it was
  function E.rentFrom(h, rent) return A.keep and A.keep.rent(h, rent) or rent end
  function E.settle(rent) return A.keep and A.keep.settle(rent) or rent end      -- running costs come off the rent
  function E.robbed(h, lost) return A.keep and A.keep.robbed(h, lost) or lost end
  function E.record(h, sum) if A.sales then A.sales.done(h, {sum = sum, offer = sum}) end end      -- a quick sale, for the list
  function E.address(k) return A.keep ~= nil and A.keep.address() == k end
  function E.workshop(h) return A.keep ~= nil and A.keep.has(h, "workshop") end
  E.owe = A.owe
  if vh.has("phone_app") then vh.phone_app{id = "estate", name = "Homes", icon = "home", colour = 0x4C7A3D, view = app} end
  badge()
  return E
end

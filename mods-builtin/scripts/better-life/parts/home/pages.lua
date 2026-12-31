-- The pages of the app Homes that came with 0.10, and what the older pages got added. Part of parts/home (estate.lua loads it and
-- shares the table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   paths   f: what is known, o: the offer, m: the mortgage, x: part exchange, v: the viewing (each with a home id) - up: upkeep, loan:,
--           guests:, post:, sell:, ask:, furn: (each with the key of something of yours) - cmp, areas, area:, hammer, agents, goals, sold, dates
return function(vh, A)
  local H, S, G = A.H, A.S, {}
  local add, step, money, short = A.add, A.step, A.money, A.short
  local notes = vh.store.get("notes", {})         -- home id -> your own words
  local cmp = vh.store.get("cmp", {})             -- the two homes to compare
  local pick = {cut = 1, why = 1, down = 2, days = 2, extra = 2, refi = 2, second = 1, firm = 1, slot = 3}      -- what the steps stand at
  local function text(t, tone) return {kind = "text", text = t, tone = tone} end
  local function section(t) return {kind = "section", text = t} end
  local function button(t, on, o) o = o or {}; return {kind = "button", text = t, why = o.why, confirm = o.confirm, on = on} end
  local function percent(v) return string.format("%s%.1f %%", v < 0 and "-" or "+", math.abs(v) * 100) end
  local function stars(v) return string.format("%.1f of 5", v) end
  local function on() return H.cfg().faults ~= false end
  local function save(what, v) A.save(what, v) end
  local ONE = A.ONE
  local function surety(page)                     -- after a conviction: what it costs, and who vouches
    local line = A.trust and A.trust.text()
    if line then add(page, section("Your register"), text(line, "warn"), button("Ask somebody to vouch for you", A.trust.ask, {why = A.trust.whyNoAsk()})) end
  end

  -- ---------------------------------------------------------------- open things: what waits for you, the most urgent first
  function G.waiting()
    local list = {}
    local function row(t, sub, path, tone) list[#list + 1] = {text = t, sub = sub, tone = tone, open = path} end
    for _, h in ipairs(H.all()) do
      local k = H.keyOf(h)
      local l, s, st = A.loan[k], A.sale[k], A.keep.of(k)
      if l and ((l.missed or 0) > 0 or (l.late or 0) >= 3) then row("An instalment is missing", short(h) .. ", " .. money(l.open or 0), "loan:" .. k, "bad") end
      if s and s.offer then row(A.w(h, "An offer for your home", "An offer for your property"), short(h) .. ", " .. money(s.offer), "my:" .. k, "good") end
      if s and s.visit then row("A buyer comes", string.format("%s, %02d:00, ", s.visit.name, s.visit.hour) .. short(h), "my:" .. k, "good") end
      if (st.acct or 0) >= 100 then row("Running costs are open", short(h) .. ", " .. money(st.acct), "up:" .. k, "warn") end
      if h.land and st.ask then row("Somebody asks for it", short(h) .. ", " .. money(st.ask.sum) .. " a day", "ask:" .. k, "good") end
      if A.keep.letters(k) > 0 then row("A letter for you", short(h), "post:" .. k) end
      if on() and A.looks and h.id and #A.looks.known(h) > 0 then row("Something is broken", short(h) .. ", " .. money(A.looks.sum(h)), "up:" .. k, "warn") end
    end
    local v = A.looks and A.looks.visit()
    local h = v and A.byId(v.id)
    if h then row("Your appointment", A.looks.when(v) .. ", " .. short(h), "v:" .. h.id, "good") end
    for _, x in ipairs(H.list) do
      local s = A.talks and not H.owned()[x.id] and A.talks.state(x)
      if s then row(s.held and "Reserved for you" or "A price you agreed on", short(x) .. ", " .. money(A.price(x)), "h:" .. x.id, "good") end
      if A.talks and A.talks.rival(x) then row("Somebody else wants it", short(x), "o:" .. x.id, "warn") end
    end
    local lot = A.hammer and A.hammer.home()
    local RANK = {bad = 1, good = 2, warn = 3}
    if lot and A.hammer.lot().state ~= "over" then row("Forced sale", short(lot) .. (A.hammer.open() and ", it is on now" or A.hammer.lot().day > S.day() and ", tomorrow from 14:00" or ", today from 14:00"), "hammer", "warn") end
    for i, x in ipairs(list) do x.at = (RANK[x.tone] or 4) * 1000 + i end
    table.sort(list, function(a, b) return a.at < b.at end)
    for _, x in ipairs(list) do x.at = nil end
    return list
  end

  -- ---------------------------------------------------------------- what the older pages get
  function G.start(page)                          -- the first page
    local list = G.waiting()
    if #list > 0 then add(page, section("Waiting for you")) end
    for i = 1, math.min(5, #list) do add(page, list[i]) end
    if #list > 5 then add(page, {text = "All of them", right = tostring(#list), open = "dates"}) end
    local what, how, path = A.steps.next()
    if what then add(page, section("Your next step"), {text = what, sub = how, open = path}) end
    add(page, section("The agency"))
  end
  function G.more(page)                           -- the first page, under the four rows it always had
    local at = A.steps.at()
    add(page, {text = "Compare two homes", right = #cmp > 0 and #cmp .. " of 2" or nil, open = "cmp"}, {text = "Prices by part of town", open = "areas"},
      {text = "Forced sales", sub = A.hammer.home() and short(A.hammer.home()) or "None at the moment", open = "hammer"}, {text = "The agents", open = "agents"},
      {text = "What you have reached", right = (at and at - 1 or #A.steps.LADDER) .. " of " .. #A.steps.LADDER, open = "goals"}, {text = "Sold homes", right = tostring(#A.sales.sold()), open = "sold"})
  end
  function G.home(page, h)                        -- a home for sale, over "Buy"
    local L, R = A.looks, A.talks
    local s, r = R.state(h), R.rival(h)
    add(page, {text = A.town.work(A.price(h)), sub = "By what you earn in an hour", tone = "quiet"}, text("The price is all of it: the agent and the papers are in it."))
    if s then add(page, {text = s.held and "Reserved for you" or "Agreed price", sub = s.till <= S.day() and "Until tonight" or s.till == S.day() + 1 and "Until tomorrow night" or "For " .. s.till - S.day() .. " more days", right = money(s.deal), tone = "good"}) end
    if r then add(page, {text = r.name .. " wants it too", sub = "Without an answer it is sold at noon tomorrow", right = money(r.bid), tone = "warn", open = "o:" .. h.id}) end
    if A.furnish and A.furnish.has(h) then add(page, {text = "Furnishing of your choice", sub = "Choose from " .. #A.furnish.LOOKS .. " once it is yours", tone = "quiet"}) end
    add(page, section("Before you buy"), {text = "Meet the agent", sub = L.AGENTS[L.agent(h)][1] .. " · " .. L.AGENTS[L.agent(h)][2], open = "v:" .. h.id})
    if h.kind ~= "room" and on() then
      local n = #L.known(h)
      add(page, {text = "What is wrong with it", sub = L.survey(h) == true and "The survey is done" or L.survey(h) and "The surveyor is there" or A.w(h, "Nobody has looked behind the walls", "Nobody has looked closer"), right = n > 0 and money(L.sum(h)) or nil, tone = n > 0 and "warn" or nil, open = "f:" .. h.id})
    end
    add(page, {text = "Make an offer", sub = R.why(h), open = "o:" .. h.id}, {text = "Work out a loan", sub = "Down payment, days and rate as you like", open = "m:" .. h.id})
    if #H.mine() > 0 and not h.land then add(page, {text = "Give a home of mine for it", open = "x:" .. h.id}) end
    add(page, {text = "Compare it", right = (cmp[1] == h.id or cmp[2] == h.id) and "on" or "off", tone = "quiet", on = function() G.compare(h.id) end})
    local function write(t) if t then notes[h.id] = #t > 0 and utf8.len(t) and t:sub(1, (utf8.offset(t, 61) or #t + 1) - 1) or nil; save("notes", notes) end end
    if vh.has("phone_call") then add(page, {kind = "input", text = "My note", sub = "Your own words about it", value = notes[h.id] or "", max = 60, on = write})      -- written in the phone
    elseif vh.has("ask_text") then add(page, {text = "My note", sub = notes[h.id] or "Your own words about it", on = function() vh.ask_text("Note", notes[h.id] or "", write) end}) end
  end
  function G.note(id) return notes[id] end
  function G.mine(page, k, h)                     -- a home of yours, over "Furniture"
    local s, l = A.keep.of(k), A.loan[k]
    local post = A.keep.letters(k)
    if A.grounds then A.grounds.here(page, h) end
    add(page, section("The home"))
    add(page, {text = "Upkeep and builders", sub = s.build and "The builders are at work" or on() and h.kind and h.kind ~= "room" and "Wear " .. math.floor(s.wear or 0) .. " of 100" or nil, right = (s.acct or 0) >= 1 and money(s.acct) or nil, open = "up:" .. k})
    if A.furnish and A.furnish.has(h) then add(page, {text = "Furnishing", sub = A.furnish.name(h), open = "furn:" .. k}) end
    if A.decor and A.decor_share then add(page, {text = "Furniture you place", sub = A.decor.open(k) and "The bill is open" or "One by one, where you like", right = #A.decor.live(k) > 0 and tostring(#A.decor.live(k)) or nil, tone = A.decor.open(k) and "warn" or nil, open = "decor:" .. k}) end
    if h.id then add(page, {text = "Mortgage and loan", right = l and money(A.left(k)) or "none", tone = not l and "quiet" or nil, open = "loan:" .. k}) end
    add(page, {text = "Guests by the night", right = s.guests and stars(s.guests.stars) or "off", tone = s.guests and "good" or "quiet", open = "guests:" .. k}, {text = "Letterbox", right = post > 0 and tostring(post) or nil, open = "post:" .. k})
    if A.shelter then A.shelter.row(page, k, h) end
    if H.people then add(page, {text = "Tenant", sub = H.people.status(h), tone = "quiet"}) end
    if A.resident then add(page, {text = "Who lives here", sub = A.resident.lives(h) and A.resident.text() or "Nobody", open = "who:" .. k}) end
    if vh.has("phone_open") then add(page, {text = "The deed", sub = "In your Documents", on = function() vh.phone_open("phone.docs", "d:home|" .. k) end}) end
  end
  function G.sell(page, k, h, askAt)              -- under "Sell"
    local s = A.sale[k]
    local X = A.sales
    if not s then
      return add(page, {text = "Until an offer", sub = "On average, with this price", right = X.days(askAt) == 1 and "1 day" or X.days(askAt) .. " days", tone = "quiet"},
        button("Sell it yourself", function() X.start(k, askAt) end), text("By yourself you keep the 3 %. Buyers want to see it first, and you have to be there."))
    end
    if s.offer then
      if s.cond then add(page, {text = "Their condition", sub = X.COND[s.cond], tone = "warn"}) end
      if s.wait then add(page, text("The buyer waits for the bank.", "warn")) end
      if not s.tried and not s.wait then
        for _, p in ipairs({2, 4}) do add(page, button("Ask for " .. p .. " % more", function() X.more(k, p) end, {confirm = "You can ask once. Ask for " .. money(A.rounded(s.offer * (1 + p / 100))) .. "?"})) end
      end
    elseif s.visit then add(page, {text = s.visit.name .. " wants to see it", sub = string.format("%s %02d:00, be at the door", s.visit.day <= S.day() and "Today" or "Tomorrow", s.visit.hour), tone = "good"})
    elseif s.own then add(page, text("You sell it yourself. Buyers write to you before they come.")) end
  end

  -- ---------------------------------------------------------------- before you buy
  local P = {}
  function P.v(h)
    local L = A.looks
    local i, v = L.agent(h), L.visit()
    local a = L.AGENTS[i]
    local page = {title = "The viewing", {kind = "card", text = a[1], sub = a[2], right = L.trust(i) >= 70 and "trusts you" or L.trust(i) < 35 and "does not trust you" or nil, tone = "good", fields = {{A.w(h, "Home", "Place"), short(h)}, {"Area", h.area}}}}
    if v and v.id == h.id then
      return add(page, {text = "Your appointment", right = L.when(v), tone = "good"}, button("Lead me there", function() A.E.view(h) end), button("Cancel it", L.cancel))
    end
    if v then add(page, text("You have an appointment somewhere else. A new one replaces it.", "warn")) end
    return add(page, step("When", L.SLOTS, pick.slot, function(x) pick.slot = x end), button("Make the appointment", function() L.book(h, pick.slot) end),
      text("The agent waits from an hour before until two hours after. If you can't come, call it off."))
  end
  function P.f(h)
    local L = A.looks
    local list, seen, sv = L.known(h), L.seen(h), L.survey(h)
    local page = {title = "What is wrong with it"}
    if h.kind == "room" or not on() then return add(page, text("Nothing to look for here. The motel keeps it in order.")) end
    for _, f in ipairs(list) do add(page, {text = f.name, sub = f.repair and "Can be repaired" or "Nobody can repair that", right = money(f.cost), tone = "warn"}) end
    if #list == 0 then add(page, text(sv == true and A.w(h, "The survey found nothing. The home is sound.", "The survey found nothing. It is sound.") or "Nothing is known yet.", sv == true and "good" or nil)) end
    if #list > 0 then add(page, text("A good reason for a lower price: tell the seller.")) end
    local _, p = A.me()
    local near = p and A.flat(p, h) < math.max(30, h.r or 0) and not H.wanted()
    add(page, section("Look for yourself"), {text = "By day", right = seen and seen.day and "done" or "not yet", tone = "quiet"}, {text = "In the evening", sub = "Some things show only then", right = seen and seen.night and "done" or "not yet", tone = "quiet"},
      button("Look around now", function() A.say(L.look(h)) end, {why = not near and A.w(h, "On foot at this home only", "On foot at this place only") or nil}), section("A survey"))
    if sv == true then add(page, text("It is done. There is nothing it did not find."))
    elseif sv then add(page, text("The surveyor is there. The report comes as a letter."))
    else add(page, button("Order a survey, " .. money(L.price(h)), function() L.order(h) end, {confirm = "Order the survey for " .. money(L.price(h)) .. "?", why = A.busy() or A.have() < L.price(h) and "Not enough money" or nil}), text(A.w(h, "It finds everything, within three hours. What nobody found comes to light once the home is yours.", "It finds everything, within three hours. What nobody found comes to light once it is yours."))) end
    return page
  end
  function P.o(h)
    local R = A.talks
    local s, r = R.of(h), R.rival(h)
    local page = {title = "Your offer", {kind = "head", text = short(h), right = money(A.listed(h)), sub = "The listed price"}, text(R.why(h))}
    if r then
      add(page, section("Somebody else wants it"), {text = r.name, sub = "The highest offer", right = money(r.bid), tone = "warn"})
      for _, c in ipairs({2, 5}) do local sum = R.next(c); add(page, button("Offer " .. money(sum), function() R.bid(h, sum) end)) end
      return add(page, button("Let them have it", function() R.leave(h, 4) end), text("Their limit is fixed. Whoever is above it has the home. At noon tomorrow it goes to them."))
    end
    if R.state(h) then
      add(page, {text = s.held and "Reserved for you" or "Agreed price", right = money(s.deal), tone = "good"})
      if not s.held then add(page, button("Reserve it for three days, " .. money(R.deposit(h)), function() R.hold(h) end, {confirm = "Reserve it for " .. money(R.deposit(h)) .. "? Without a purchase the seller keeps the money.", why = R.whyNot(h)}), text("The deposit counts when you buy. If you don't, the seller keeps it.")) end
      if s.cash then add(page, text("You said you pay in full. No mortgage at this price.", "warn")) end
      return add(page, {text = A.w(h, "To the home", "To its page"), open = "h:" .. h.id})
    end
    local cuts, says, list = {}, {}, R.reasons(h)
    for i, c in ipairs(R.CUTS) do cuts[i] = money(A.rounded(A.listed(h) * (1 - c / 100))) end
    for i, x in ipairs(list) do says[i] = x.text end
    if pick.why > #list then pick.why = 1 end
    if s.said then add(page, {text = "The seller", sub = s.said, tone = "quiet"}) end
    local left = R.left(h)
    if s.counter then add(page, button("Take it for " .. money(s.counter), function() R.take(h) end)) end
    add(page, section("What you say"), step("You offer", cuts, pick.cut, function(i) pick.cut = i end), {kind = "text", text = R.CUTS[pick.cut] .. " % less than the listed price"},
      {kind = "button", text = "Another reason", on = function() pick.why = pick.why % #list + 1 end}, text(says[pick.why] .. "."),
      button("Make this offer", function() local how, price = R.offer(h, R.CUTS[pick.cut], list[pick.why].id); R.tell(h, how, price) end, {why = left == 0 and "They have heard enough for today" or nil}),
      {text = "Offers left today", right = tostring(left), tone = "quiet"}, button("Reserve it for three days, " .. money(R.deposit(h)), function() R.hold(h) end, {confirm = "Reserve it for " .. money(R.deposit(h)) .. "? Without a purchase the seller keeps the money.", why = R.whyNot(h)}))
    surety(page)
    return add(page, text("An honest reason helps. A number without one does not."))
  end
  function P.m(h)
    if A.trust and pick.down < #A.loans.DOWNS and A.loans.DOWNS[pick.down] < A.trust.least() then pick.down = pick.down + (A.loans.DOWNS[pick.down + 1] < A.trust.least() and 2 or 1) end
    local L, cost = A.loans, A.price(h)
    local share, days = L.DOWNS[pick.down], L.TERMS[pick.days]
    local down, rate = math.ceil(cost * share / 100), L.rate(share, days)
    local rest = cost - down
    local downs, terms = {}, {}
    for i, v in ipairs(L.DOWNS) do downs[i] = v .. " %, " .. money(math.ceil(cost * v / 100)) end
    for i, v in ipairs(L.TERMS) do terms[i] = v .. " days" end
    local rent = A.rentOf(cost)
    return A.add({title = "Work out a loan", {kind = "head", text = short(h), right = money(cost)}}, step("Down payment", downs, pick.down, function(i) pick.down = i end), step("Paid back in", terms, pick.days, function(i) pick.days = i end),
      {text = "Interest a day", sub = A.economy() and "Your score is " .. math.floor(L.score()) or nil, right = string.format("%.1f %%", rate * 100)}, {text = "First instalment", sub = "They get smaller every day", right = money(L.first(rest, days, rate))},
      {text = "All interest", right = money(L.interest(rest, days, rate)), tone = "quiet"}, {text = "Rent if you let it", right = money(rent) .. " a day", tone = rent >= L.first(rest, days, rate) and "good" or "quiet"},
      button("Buy it like this, " .. money(math.max(1, down - A.talks.held(h))) .. " now", function() A.E.buy(h, days, nil, {down = share / 100, rate = rate}) end, {why = A.busy() or L.why(h, share) or A.have() < down and "Not enough money" or nil, confirm = string.format("Pay %s now and borrow %s? One instalment a day.", money(down), money(rest))}),
      text(A.w(h, "Five missed instalments in a row, and the bank takes the home. You are warned each time.", "Five missed instalments in a row, and the bank takes it. You are warned each time.")))
  end
  function P.x(h)
    local R = A.talks
    local page = {title = "Part exchange", {kind = "head", text = short(h), right = money(A.price(h))}, text("The agency takes a home of yours for 92 % of its worth. The mortgage on it is paid from that. It goes in one step.")}
    for _, o in ipairs(H.mine()) do
      local why, rest = R.whyNoSwap(h, o), A.price(h) - R.held(h) - R.credit(o)
      add(page, section(short(o)), {text = "They count", right = money(R.credit(o)), tone = "quiet"}, button("Swap it, " .. money(math.max(0, rest)) .. " to pay", function() R.swap(h, o) end, {why = why, confirm = not why and "Give " .. short(o) .. " away and pay " .. money(rest) .. "?" or nil}))
    end
    return page
  end

  -- ---------------------------------------------------------------- a home of yours
  local M = {}
  function M.who(k, h) return A.resident.page(k, h) end
  function M.up(k, h)
    local K, s = A.keep, A.keep.of(k)
    local firms, list = {}, h.id and on() and A.looks.known(h) or {}
    local page = {title = "Upkeep", {kind = "head", text = short(h), right = money(A.value(h)), sub = "Worth now"}}
    if on() and h.kind and h.kind ~= "room" then
      add(page, {kind = "bar", text = "Wear", right = math.floor(s.wear or 0) .. " of 100", value = A.clamp((s.wear or 0) / 100), tone = (s.wear or 0) > 50 and "bad" or (s.wear or 0) > 20 and "warn" or "good"})
      local run, insured = K.costs(h)
      add(page, {text = "Running costs", sub = "They come off the rent first", right = money(run) .. " a day"},
        {text = "Insurance", sub = A.w(h, "Half of what burglars take, and what guests break", "Half of what your guests break"), right = s.insured and money(insured) .. " a day" or "off", tone = s.insured and "good" or "quiet", on = function() K.insure(k) end})
      if (s.acct or 0) >= 1 then add(page, button("Pay what is open, " .. money(s.acct), function() K.pay(k) end, {why = A.busy() or A.have() < s.acct and "Not enough money" or nil})) end
    end
    local function fix(id, name, own, firm)
      if K.fixing(h, id) then return add(page, {text = name, sub = "Somebody comes, done at noon tomorrow", tone = "good"}) end
      add(page, button(name .. ", yourself, " .. money(own), function() K.fix(h, id, true) end, {why = K.whyNoFix(h, own, true)}), button(name .. ", by a firm, " .. money(firm), function() K.fix(h, id, false) end, {why = K.whyNoFix(h, firm, false)}))
    end
    if #list > 0 or on() and (s.wear or 0) >= 10 and h.kind ~= "room" and h.kind then add(page, section("Repairs")) end
    for _, f in ipairs(list) do
      if f.repair then fix(f.id, f.name, K.fixCost(h, f.id, true), K.fixCost(h, f.id, false)) else add(page, {text = f.name, sub = "Nobody can repair that", right = money(-f.cost), tone = "quiet"}) end
    end
    if on() and (s.wear or 0) >= 10 and h.kind and h.kind ~= "room" then fix("fresh", A.w(h, "Paint and small repairs", "Small repairs"), K.freshCost(h, true), K.freshCost(h, false)) end
    if h.kind and h.kind ~= "room" then
      add(page, section("Builders"))
      if s.build then
        local days = math.max(1, s.build.till - S.day())
        add(page, {kind = "bar", text = K.FIRMS[s.build.firm][1], right = days == 1 and "1 day to go" or days .. " days to go", value = A.clamp(1 - days / math.max(1, s.build.days)), tone = "good"})
      else
        for i, f in ipairs(K.FIRMS) do firms[i] = f[1] end
        add(page, step("Firm", firms, pick.firm, function(i) pick.firm = i end), text(K.FIRMS[pick.firm][5] .. "."))
        if s.coupon then add(page, text("Your coupon: 10 % off the next work.", "good")) end
        local UP = K.ups(h)
        if (s.up or 0) < #UP then
          local cost = K.upCost(h, pick.firm)
          add(page, button(UP[(s.up or 0) + 1] .. ", " .. money(cost), function() K.build(h, "up", pick.firm) end, {why = K.whyNoBuild(h, cost), confirm = "Pay " .. money(cost) .. " to " .. K.FIRMS[pick.firm][1] .. "?"}), text(A.w(h, "The home is worth a tenth more, and brings 5 % more rent.", "It is worth a tenth more, and brings 5 % more rent.")))
        end
        for _, e in ipairs(K.EXT) do
          if K.fits(h, e[1]) and not K.has(h, e[1]) then
            local cost = K.extCost(h, e[1], pick.firm)
            add(page, button(e[2] .. ", " .. money(cost), function() K.build(h, e[1], pick.firm) end, {why = K.whyNoBuild(h, cost), confirm = "Pay " .. money(cost) .. " to " .. K.FIRMS[pick.firm][1] .. "?"}), text(e[3]))
          end
        end
      end
      for i = 1, s.up or 0 do add(page, {text = K.ups(h)[i], right = "done", tone = "good"}) end
      for _, e in ipairs(K.EXT) do if K.has(h, e[1]) then add(page, {text = e[2], sub = e[3], right = "done", tone = "good"}) end end
    end
    if h.land then return add(page, text("Work on it is seen in its price, not in the place itself.")) end
    add(page, section("You and this home"), {text = "My address", sub = "Your papers name it", right = K.address() == k and "here" or "off", tone = K.address() == k and "good" or "quiet", on = K.address() ~= k and function() K.setAddress(k) end or nil},
      button("Have a housewarming, " .. money(S.cost(K.WARM)), function() K.warming(h) end, {why = K.whyNoWarming(h)}))
    if vh.better and vh.better.running("market") then add(page, text("Leave your car before the house or in the driveway. It stands there until you drive it away, and nobody steals it so near to your door.")) end
    return add(page, text("Work on a home is seen in its price, not in the building."))
  end
  function M.loan(k, h)
    local L, l = A.loans, A.loan[k]
    local page = {title = "Mortgage", {kind = "head", text = short(h), right = l and money(A.left(k)) or money(0), sub = l and "Still to pay" or "Nothing is owed on it"}}
    A.waitRow(page)
    if l then
      add(page, {kind = "bar", text = "Paid back", right = money(l.amount - l.left) .. " of " .. money(l.amount), value = A.clamp((l.amount - l.left) / math.max(1, l.amount)), tone = "good"},
        {text = "Interest a day", right = string.format("%.1f %%", l.rate * 100)}, {text = "Next instalment", right = money(L.first(l.left, math.max(1, l.days), l.rate))}, {text = "Instalments to go", right = tostring(l.days), tone = "quiet"})
      if (l.missed or 0) > 0 then add(page, {kind = "bar", text = "Missed in a row", right = l.missed .. " of " .. A.MISSED, value = A.clamp(l.missed / A.MISSED), tone = "bad"}, {text = "Not paid yet", right = money(l.open), tone = "bad"}) end
      if (l.late or 0) > 0 then add(page, {kind = "bar", text = "Days with late bills", right = l.late .. " of 8", value = A.clamp(l.late / 8), tone = "bad"}, text("Pay your late bills in the bank app.")) end
      if L.canQuick(k) then
        local sum = L.quick(k)
        add(page, button("Sell it to the bank, " .. money(math.max(0, sum)) .. " for you", function() L.sellQuick(k) end, {why = A.busy(), confirm = A.w(h, "The bank pays 80 % of its worth and keeps the debt. The home is gone.", "The bank pays 80 % of its worth and keeps the debt. It is gone.")}))
      end
      add(page, button("Pause for three days", function() L.pause(k) end, {why = L.whyNoPause(k)}))
      if l.left > 0 then
        local parts, names = {0.1, 0.25, 0.5}, {}
        for i, v in ipairs(parts) do names[i] = money(math.ceil(l.left * v)) end
        local sum = math.ceil(l.left * parts[pick.extra])
        add(page, section("Pay back early"), step("How much", names, pick.extra, function(i) pick.extra = i end), button("Pay " .. money(sum) .. " now", function() L.extra(k, sum) end, {why = A.busy() or A.have() < sum and "Not enough money" or nil}))
        local days, terms = L.TERMS[pick.refi], {}
        for i, v in ipairs(L.TERMS) do terms[i] = v .. " days" end
        add(page, section("A new rate"), step("Paid back in", terms, pick.refi, function(i) pick.refi = i end), {text = "Today you would get", right = string.format("%.1f %%", L.better(k, days) * 100), tone = L.better(k, days) < l.rate and "good" or "quiet"}, {text = "First instalment", right = money(L.first(l.left, days, L.better(k, days)))},
          button("Change it, " .. money(L.fee(k)) .. " fee", function() L.refinance(k, days) end, {why = A.busy() or (l.missed or 0) > 0 and "First pay what is open" or A.have() < L.fee(k) and "Not enough money" or nil}))
      end
    end
    local room, names = L.room(k), {}
    add(page, section(A.w(h, "Money on the home", "Money on the place")))
    if room >= 5000 then
      local parts = {0.25, 0.5, 1}
      for i, v in ipairs(parts) do names[i] = money(math.floor(room * v)) end
      local sum = math.floor(room * parts[pick.second])
      add(page, step("How much", names, pick.second, function(i) pick.second = i end), button("Borrow " .. money(sum), function() L.second(k, sum) end, {why = L.whyNoSecond(k), confirm = A.w(h, "Borrow " .. money(sum) .. " on this home? It is paid back in daily instalments.", "Borrow " .. money(sum) .. " on it? It is paid back in daily instalments.")}))
    end
    return add(page, text(A.w(h, "The bank lends up to 60 % of what a home is worth, from $5,000, all loans on it together.", "The bank lends up to 60 % of what it is worth, from $5,000, all loans on it together.")))
  end
  function M.guests(k, h)
    local K = A.keep
    local g, levels = K.guests(h), {}
    local tenant = H.people and H.people.tenant(k)
    local page = {title = "Guests by the night", {kind = "head", text = short(h), right = g and stars(g.stars) or "off", sub = g and (g.stays == 1 and "1 stay so far" or g.stays .. " stays so far") or "Nobody is invited"}}
    for i, v in ipairs(K.LEVELS) do levels[i] = v[1] end
    if not g then return add(page, text("Instead of a tenant: more on a good day, nothing on a bad one. Your stars decide."), button("Open it for guests", function() K.setGuests(h, 2) end, {why = tenant and "A tenant lives here" or not H.let(h) and "Let it first" or A.toDo(h) and "Not before the work on it is done" or nil})) end
    add(page, step("Price for a night", levels, g.level or 2, function(i) K.setGuests(h, i) end), {text = "Last night", right = g.last and money(g.last) or "nobody yet"}, {text = "A guest would give now", sub = "Wear, faults, bed, kitchen and price count", right = stars(K.stars(h)), tone = K.stars(h) >= 4 and "good" or K.stars(h) < 2.5 and "bad" or "quiet"}, section("What they wrote"))
    for _, x in ipairs(g.notes) do add(page, {kind = "text", text = x[2], tone = x[1] >= 4 and "good" or "warn"}) end
    if #g.notes == 0 then add(page, text("Nobody has written yet.")) end
    return add(page, button("No more guests", function() K.setGuests(h, nil) end), text("The money comes with the rent at noon. While you are at the home nobody comes."))
  end
  function M.post(k, h)
    local list = A.keep.of(k).post or {}
    local page = {title = "Letterbox", {kind = "head", text = short(h), right = tostring(#list)}}
    for _, p in ipairs(list) do add(page, section(p.from), text(p.text)) end
    if #list == 0 then add(page, text("The letterbox is empty.")) else add(page, button("I have read them", function() A.keep.read(k) end, {why = A.keep.letters(k) == 0 and "All of them are read" or nil})) end
    return page
  end

  function M.furn(k, h) return A.furnish and A.furnish.has(h) and A.furnish.page(k, h) or {title = "My homes", text("This home keeps the furniture it has.")} end

  for _, what in ipairs(A.decor_share and A.decor_share.PATHS or {}) do M[what] = function(k, h) return A.decor_share.page(what, k, h) end end      -- furniture you place (decor.lua)

  function M.ask(k, h) return h.land and A.grounds and A.grounds.ask(h) or {title = "My homes", text("Nobody asks for it at the moment.")} end

  -- ---------------------------------------------------------------- the rest
  function G.compare(id)
    for i, v in ipairs(cmp) do if v == id then table.remove(cmp, i); return save("cmp", cmp) end end
    if #cmp >= 2 then table.remove(cmp, 1) end
    cmp[#cmp + 1] = id
    save("cmp", cmp)
  end
  local function compare()
    local page, homes = {title = "Compare two homes"}, {}
    for _, id in ipairs(cmp) do local h = A.byId(id); if h then homes[#homes + 1] = h end end
    if #homes < 2 then return add(page, text("Choose Compare it on the pages of two homes. " .. #homes .. " of 2 so far.")) end
    local a, b = homes[1], homes[2]
    local function both(what, f, low)
      local x, y = f(a), f(b)
      add(page, {text = what, sub = x[1] .. "  ·  " .. y[1], right = x[2] ~= y[2] and short((x[2] < y[2]) == low and a or b):sub(1, 36) or "the same", tone = "quiet"})
    end
    add(page, {text = short(a), right = money(A.price(a)), open = "h:" .. a.id}, {text = short(b), right = money(A.price(b)), open = "h:" .. b.id}, section("Who is better"))
    both("Price", function(h) return {money(A.price(h)), A.price(h)} end, true)
    both("Size", function(h) return {A.sizeText(h.size), h.size} end, false)
    both("Price for its size", function(h) return {money(A.price(h) / h.size), A.price(h) / h.size} end, true)
    both("Rent a day", function(h) return {money(A.rentOf(A.price(h))), A.rentOf(A.price(h))} end, false)
    if on() then both("Known repairs", function(h) local v = A.looks.sum(h); return {money(v), v} end, true) end
    both("Prices there, one week", function(h) local v = A.town.trend(h.area); return {percent(v), v} end, false)
    return add(page, button("Start again", function() cmp[1], cmp[2] = nil, nil; save("cmp", cmp) end))
  end
  local function areas()
    local page = {title = "Prices by part of town", text("At noon they move: what the news say about a place, and your name there.")}
    for _, a in ipairs(A.town.areas) do
      local v = H.cfg().market ~= false and A.town.of(a).i or 1
      add(page, {text = a, right = percent(v - 1), tone = v > 1.02 and "bad" or v < 0.98 and "good" or "quiet", open = "area:" .. a})
    end
    return page
  end
  local function area(name)
    local t, page = A.town.of(name), {title = name}
    if #t.hist > 1 then add(page, {kind = "chart", text = "Thirty days, 100 is as listed", points = t.hist}) end
    add(page, {text = "Against a week ago", right = percent(A.town.trend(name))})
    if t.why then add(page, {text = "What moved it", sub = t.why, tone = "quiet"}) end
    add(page, section("For sale here"))
    local c = 0
    for _, h in ipairs(A.forSale(nil, nil, "all")) do if h.area == name then c = c + 1; add(page, A.row(h)) end end
    if c == 0 then add(page, text("Nothing at the moment.")) end
    return page
  end
  local function hammer()
    local M2 = A.hammer
    local lot, h = M2.lot(), M2.home()
    local page = {title = "Forced sale"}
    if not h or lot.state == "over" then return add(page, text("No forced sale at the moment. When there is one, a letter tells you a day before.")) end
    add(page, {kind = "head", text = short(h), right = money(lot.bid), sub = lot.by == "you" and "Your bid" or lot.by and lot.by .. " bids" or "It starts at", tone = lot.by == "you" and "good" or "warn"},
      {text = ONE[h.kind], sub = A.sizeText(h.size) .. " · " .. h.area, right = money(A.whole(h)), tone = "quiet"})
    if lot.by == "you" and M2.open() then add(page, {kind = "bar", text = "The hammer", right = (lot.calls or 0) .. " of 3", value = A.clamp((lot.calls or 0) / 3), tone = "warn"}) end
    add(page, button("Bid " .. money(M2.next()), M2.bid, {why = M2.why()}), section("The others"))
    for _, o in ipairs(lot.others) do add(page, {text = o.name, right = o.limit < lot.bid + lot.step and lot.by ~= o.name and "is out" or "is there", tone = "quiet"}) end
    return add(page, text(lot.day > S.day() and "Tomorrow from 14:00 to 18:00, wherever you are. Paid in full and at once." or "Today from 14:00 to 18:00, wherever you are. Paid in full and at once."), text("Nobody lets you in before. More is broken than elsewhere, and up to 6 % of unpaid fees may come with it.", "warn"))
  end
  local function agents()
    local page = {title = "The agents"}
    for i, a in ipairs(A.looks.AGENTS) do
      local c, t = 0, A.looks.trust(i)
      for _, h in ipairs(A.forSale()) do if A.looks.agent(h) == i then c = c + 1 end end
      add(page, {kind = "bar", text = a[1], right = c .. " homes", value = A.clamp(t / 100), tone = t >= 70 and "good" or t < 35 and "bad" or nil}, text(a[2] .. "."))
    end
    return add(page, text("Come to your appointments and they trust you. Who trusts you tells you what a seller would take."))
  end
  local function goals()
    local page = {title = "What you have reached", section("From a room to a villa")}
    for i, s in ipairs(A.steps.LADDER) do add(page, {text = s[1], sub = "Title: " .. s[2], right = A.steps.done(i) and "done" or i == A.steps.at() and "next" or nil, tone = A.steps.done(i) and "good" or i ~= A.steps.at() and "quiet" or nil}) end
    local c = A.steps.parts()
    add(page, section("A home in every part of town"), {kind = "bar", text = "Parts of town", right = c .. " of " .. #A.town.areas, value = A.clamp(c / #A.town.areas), tone = "good"})
    for _, s in ipairs(A.steps.SHELF) do add(page, {text = s[2], right = s[1] .. " parts", tone = c >= s[1] and "good" or "quiet"}) end
    for _, a in ipairs(A.town.areas) do add(page, {text = a, right = A.steps.has(a) and "done" or nil, tone = A.steps.has(a) and "good" or "quiet", open = "area:" .. a}) end
    return page
  end
  local function soldPage()
    local page, all = {title = "Sold homes"}, 0
    for _, s in ipairs(A.sales.sold()) do all = all + s.sum + s.bank - s.paid end
    if #A.sales.sold() == 0 then return add(page, text("You have not sold a home yet.")) end
    add(page, {kind = "head", text = "Profit in all", right = money(all), tone = all >= 0 and "good" or "bad", sub = "After the mortgage and the agent"})
    for _, s in ipairs(A.sales.sold()) do
      local up = s.sum + s.bank - s.paid
      add(page, {kind = "card", text = s.name, sub = s.taken and "Taken by the bank" or s.area, right = money(up), tone = up >= 0 and "good" or "bad", fields = {{"Sold for", money(s.offer)}, {"Paid", money(s.paid)}, {"To the bank", money(s.bank)}, {"Agent", money(s.fee)}, {"For you", money(s.sum)}}})
    end
    return page
  end
  local function dates()
    local page = {title = "Waiting for you"}
    for i, x in ipairs(G.waiting()) do if i <= 70 then add(page, x) end end
    return #page > 0 and page or add(page, text("Nothing waits for you."))
  end
  local PLAIN = {cmp = compare, areas = areas, hammer = hammer, agents = agents, goals = goals, sold = soldPage, dates = dates}
  function G.page(path)                           -- nil: one of the older pages
    if PLAIN[path] then return PLAIN[path]() end
    local animals = A.shelter and A.shelter.page(path)
    if animals then return animals end
    local kind, id = path:match("^(%a+):(.+)$")
    if not kind then return end
    if kind == "area" then return area(id) end
    if M[kind] then
      local h = A.byKey(id)
      return h and M[kind](id, h) or {title = "My homes", text("This home is not yours any more.")}
    end
    local h = A.byId(id)
    local gone = h and not H.owned()[id] and A.talks.gone(h)      -- asked once: a new day may begin between two answers
    if P[kind] or kind == "h" and gone then
      if not h or H.owned()[id] then return {title = "Homes", text(A.w(h, "This home is yours already.", "This is yours already.")), {text = A.w(h, "To the home", "To its page"), open = "my:" .. id}} end
      if gone then return {title = short(h), text("Somebody else has it. Now and then such a home comes back after a few days.")} end
      return P[kind](h)
    end
  end
  return G
end

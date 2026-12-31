-- Forced sales: now and then the court sells a home to whoever bids most. Part of parts/home (estate.lua loads it and shares the
-- table A). VINCO (PolyForm Noncommercial 1.0.0), own work.
--   when     told at noon, held the next day from 14:00 to 18:00 in the app Homes, wherever you are. Nothing has to be answered
--   bids     three others, each with a limit that is set when the sale is told and never changes: 55 to 88 % of the price. It starts
--            at half. After your bid one of them goes on within seconds, or the hammer falls after three calls
--   risk     paid in full, at once, and nobody lets you in before: more faults than elsewhere, and unpaid fees of up to 6 %
return function(vh, A)
  local H, S, M = A.H, A.S, {}
  local lot = vh.store.get("lot", nil)            -- {id, day, bid, by = "you" | name, step, fees, others = {{name, limit}}, calls, state}
  local nextAt = 0
  local whose = load(vh.read_file("whose.lua"), "=whose")()(vh)
  local NAMES = {"Harlan Voss", "Mrs. Tindall", "Coastline Estates", "Rey Okafor", "The man in the hat", "Sunbelt Holdings"}
  local FROM, TO = 14, 18
  M.FROM, M.TO = FROM, TO
  local function keep() if lot then A.save("lot", lot) else vh.store.delete("lot") end end
  function M.lot() return lot end
  function M.home() return lot and A.byId(lot.id) end
  function M.open() return lot ~= nil and lot.state ~= "over" and S.day() == lot.day and S.hour() >= FROM and S.hour() < TO end
  function M.set(h, limits, fees)                 -- told today, held tomorrow
    local list, names = A.whole(h), {table.unpack(NAMES)}
    lot = {id = h.id, day = S.day() + 1, bid = A.rounded(list * 0.5), step = math.max(50, A.rounded(list * 0.02)), fees = math.floor(list * fees), others = {}}
    for i, l in ipairs(limits) do lot.others[i] = {name = table.remove(names, math.random(#names)), limit = A.rounded(list * l)} end
    keep()
    S.date("lot", "Forced sale: " .. A.short(h), lot.day, FROM)
    A.letter("a forced sale", A.short(h) .. " in " .. h.area .. ", tomorrow from 14:00 to 18:00 in the app. It starts at " .. A.money(lot.bid) .. ". Paid in full, bought as it is.", "hammer")
    S.news("The court sells " .. A.short(h) .. " tomorrow", {kind = "city", area = h.area})
  end
  vh.on("date_ask", function() local h = M.home(); if h and lot.state ~= "over" then S.date("lot", "Forced sale: " .. A.short(h), lot.day, FROM) end end)
  function M.next() return lot.by and lot.bid + lot.step or lot.bid end
  function M.why()                                -- why you can't bid now
    if not M.open() then return "Not before 14:00 on the day" end
    if lot.by == "you" then return "The highest bid is yours" end
    return A.busy() or A.have() < M.next() and "Not enough money" or nil
  end
  function M.bid()
    local no = M.why()
    if no then return A.say(no) end
    lot.bid, lot.by, lot.calls, lot.who = M.next(), "you", 0, whose.now()
    nextAt = vh.ticks() + math.random(2, 5) * 1000
    keep()
  end
  local function over(h, text)
    lot.state = "over"
    keep()
    S.undate("lot")
    if text then A.say(A.short(h) .. " - " .. text) end
  end
  local function won(h)
    if A.busy() then return end                   -- another payment is on its way: the hammer falls when the bank is done
    local sum = lot.bid
    if A.looks then A.looks.draw(h, 45) end       -- as it is
    over(h)
    local why = A.pay(sum, {kind = "hammer", k = h.id, price = sum, fees = lot.fees, text = "Forced sale: " .. A.short(h)})
    if why then return A.say("not bought - " .. why) end
    A.say("the hammer falls. " .. A.short(h) .. " for " .. A.money(sum))
  end
  function A.DONE.hammer(d, ok)
    local h = A.byId(d.k)
    if not h or H.owned()[h.id] then return "back" end
    if not ok then return A.say("not bought - the bank did not book the payment") end
    if A.talks then A.talks.back(h) end           -- a deposit from before the sale does not count here: you get it back
    A.DONE.buy({kind = "buy", k = d.k, price = d.price, sum = d.sum, text = d.text}, true)
    if (d.fees or 0) > 0 and A.keep then
      A.keep.owe(d.k, d.fees)
      A.letter("fees nobody paid", A.w(h, A.short(h) .. ": " .. A.money(d.fees) .. " came with the home. They are on its account now.", A.short(h) .. ": " .. A.money(d.fees) .. " came with it. They are on its account now."), "up:" .. d.k)
    end
  end
  function M.tick(now)
    if not lot or lot.state == "over" then return end
    local h = M.home()
    if not h or H.owned()[lot.id] then lot = nil; return keep() end
    if S.day() > lot.day or S.day() == lot.day and S.hour() >= TO then
      if lot.by == "you" and (not lot.who or lot.who == whose.now()) then return won(h) end   -- the hour was up before the third call
      if A.talks then A.talks.leave(h, 5) end
      return over(h, "sold at the forced sale to somebody else")
    end
    if lot.by ~= "you" or now < nextAt or vh.paused() then return end
    if lot.who and lot.who ~= whose.now() then     -- another one is played: whoever bid is not there any more, and nobody pays for somebody else's hand
      A.say("your bid is off. You are somebody else now")
      lot.by, lot.who = lot.others[1] and lot.others[1].name or NAMES[1], nil
      return keep()
    end
    for _, o in ipairs(lot.others) do             -- whoever still can goes on
      if o.limit >= lot.bid + lot.step then
        lot.bid, lot.by, lot.calls = lot.bid + lot.step, o.name, 0
        keep()
        return A.say(o.name .. " bids " .. A.money(lot.bid))
      end
    end
    lot.calls = (lot.calls or 0) + 1
    nextAt = now + 3000
    if lot.calls >= 3 then return won(h) end
    A.say(lot.calls == 1 and "going once ..." or "going twice ...")
  end
  function M.postpone() if lot and lot.state ~= "over" and S.day() >= lot.day then lot.day = S.day() + 1; keep(); S.date("lot", "Forced sale: " .. A.short(M.home()), lot.day, FROM) end end      -- a mission: a day later
  function M.again() if lot and lot.day > S.day() + 1 then lot.day = S.day() + 1; keep() end end
  function M.noon()
    if lot and (lot.state == "over" or S.day() > lot.day) then lot = nil; keep() end
    if lot or H.cfg().rivals == false or math.random(100) > 9 then return end
    local list = {}
    for _, h in ipairs(A.forSale(nil, nil, "all")) do
      if h.kind ~= "room" and not h.worn and h.price < 200000 and not (A.talks and A.talks.state(h)) and not A.fav[h.id] then list[#list + 1] = h end
    end
    if #list > 0 then M.set(list[math.random(#list)], {0.55 + math.random() * 0.12, 0.62 + math.random() * 0.14, 0.7 + math.random() * 0.18}, math.random(0, 6) / 100) end
  end
  return M
end

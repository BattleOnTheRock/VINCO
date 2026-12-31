-- bills.lua: a bill of a part that the part Economy does not take. The same file lies in Injuries, Hospital, Bleeding out, Hardcore and
-- City services, each with purse.lua (the account) and whose.lua (who is played) beside it. In testing: the way through the account and a
-- bill that waits have not been seen in the game yet.
--   local B = load(vh.read_file("bills.lua"), "=bills")()(vh, "my-part", {economy = function() return is Economy on end, minute = S.minute, kind = "medical", paid = function(bill, how) end,
--     account = function() return may the account pay end, whose = the part's own whose.lua, when it has one})
--   B.charge(from, what, sum, more) -> how, paid, why          more.kind: the kind of this bill ("fine") instead of the part's; it stays with it
--     "economy"   Economy has the bill now (event "bill")
--     "wallet"    paid from the wallet
--     "account"   the wallet does not hold it, the account does, and o.account() allows it (the part's setting "Bills may be paid from
--                 the account"): asked of the bank. Should the booking never come, the bill waits
--     "part"      neither holds the sum, or the account may not pay: what the wallet has is taken (paid), the rest is written off, as it always was
--     "none"      neither holds a dollar of it: written off, as it always was
--     "waits"     the game refused the payment though the money is there (why): the bill is kept, tried again every minute and after a
--                 load, and never written off
--     "nothing"   the sum is below a dollar
--   B.say(how, paid, why) -> the sentence for it      B.open() -> how many wait, and their sum      B.list() -> the bills that wait
--   B.word() -> the same for a row of the page: "none", or "2, $670: the save is protected"
-- The bills that wait are kept in the store ("bills"; the booking of the account in "deal" of purse.lua): a load or a crash loses nothing,
-- and nothing is paid twice. o.paid(bill, how) is called once for each payment that went through, also for one that waited.
-- A bill belongs to the one of the two who got it: while the other one is played it waits, and the other never pays it.
-- Whenever the bills that wait change, and after a load while some wait: event "bills_waiting" {from = the part, count, sum}. The other
-- parts with bills hear it: a page with no bill of its own says how many wait elsewhere.
return function(vh, ID, o)
  o = o or {}
  local B, DONE = {}, {}
  local MOST, EVERY, WALLET, BANK = 20, 60000, 20000, 2000000      -- bills kept; ms between two tries; what vh.cash_take and vh.bank_take move at a time
  local wait = vh.store.get("bills", {})          -- {from, what, sum, who, why}
  if type(wait) ~= "table" then wait = {} end
  for i = #wait, 1, -1 do local b = wait[i]; if type(b) ~= "table" or not tonumber(b.sum) or tonumber(b.sum) < 1 then table.remove(wait, i) end end
  local P = load(vh.read_file("purse.lua"), "=purse")()(vh, ID, DONE, o.minute)
  local timer, nextTry, lateTill = nil, 0, 0
  local tick
  local function log(...) vh.log(ID .. ": " .. string.format(...)) end
  local function watch() timer = timer or vh.every(1000, function() tick(vh.ticks()) end) end
  local function open() local sum = 0 for _, b in ipairs(wait) do sum = sum + b.sum end return #wait, sum end
  local function tell() local count, sum = open() vh.emit("bills_waiting", {from = ID, count = count, sum = sum}) end
  local function save() vh.store.set("bills", wait) tell() end
  local others = {}                               -- what waits in the other parts: from -> {count, sum}
  vh.on("bills_waiting", function(_, v)
    if type(v) ~= "table" or type(v.from) ~= "string" or v.from == ID then return end
    local count = math.floor(tonumber(v.count) or 0)
    others[v.from] = count > 0 and {count = count, sum = math.floor(tonumber(v.sum) or 0)} or nil
  end)
  local function elsewhere()                      -- nothing waits here: "none here, 2 in other parts ($450)", or nil
    local count, sum = 0, 0
    for _, x in pairs(others) do count, sum = count + x.count, sum + x.sum end
    if count > 0 then return "none here, " .. count .. " in other parts ($" .. sum .. ")" end
  end
  local W = o.whose                               -- whose.lua: the part's own, else one is made when the first bill has to wait
  local function who()                            -- each of the two has a wallet and an account; nil: somebody else, or not known yet
    W = W or load(vh.read_file("whose.lua"), "=whose")()(vh)
    local w = W.look()
    return (w == "jason" or w == "lucia") and w or nil
  end
  local function paid(b, how) if o.paid then o.paid(b, how) end end
  local function keep(from, what, sum, why, kind, whom)
    if #wait >= MOST then                         -- never dropped: the last one takes it as well
      local b = wait[#wait]
      b.sum, b.what = b.sum + sum, "several bills"
    else wait[#wait + 1] = {from = tostring(from), what = tostring(what), sum = sum, who = whom or who(), why = why, kind = kind} end
    save()
    nextTry = vh.ticks() + EVERY
    log("the bill of %s waits, $%d: %s", tostring(from), sum, tostring(why))
    watch()
  end
  local function try(from, what, sum, waited, kind)      -- -> "wallet", "account", "waits" and why, or "short" and what the wallet has
    local cash = math.floor(vh.cash() or 0)
    if cash >= sum and sum <= WALLET then
      local ok, why = vh.cash_take(sum, what)
      if ok then return "wallet", sum end
      return "waits", 0, tostring(why or "the wallet did not give it")
    end
    local bank = o.account and o.account() and vh.has("bank") and vh.has("bank_take") and vh.bank() or nil
    if bank and bank > sum and sum <= BANK then
      local no = P.pay(sum, {kind = "bill", account = true, text = what, bfrom = tostring(from), bwhat = tostring(what), bkind = kind, waited = waited or nil})
      if no then return "waits", 0, tostring(no) end
      watch()
      return "account", sum
    end
    return "short", cash
  end
  function B.charge(from, what, sum, more)
    sum = math.floor(tonumber(sum) or 0)
    if sum < 1 then return "nothing", 0 end
    if o.economy and o.economy() then
      vh.emit("bill", {from = from, what = what, amount = sum, kind = more and more.kind or o.kind or "medical", t = o.minute and o.minute() or nil})
      return "economy", sum
    end
    local kind = more and more.kind or nil          -- kept with the bill: Economy and o.paid get it, whenever it is paid
    local how, got, why = try(from, what, sum, nil, kind)
    if how == "wallet" then paid({from = from, what = what, sum = sum, kind = kind}, how) return how, got end
    if how == "account" then return how, got end
    if how == "waits" then keep(from, what, sum, why, kind) return how, 0, why end
    local part = math.min(got, WALLET)            -- neither holds it: what the wallet has
    if part < 1 then return "none", 0 end
    local ok, no = vh.cash_take(part, what)
    if not ok then keep(from, what, sum, tostring(no or "the wallet did not give it"), kind) return "waits", 0, tostring(no) end
    paid({from = from, what = what, sum = part, kind = kind}, "wallet")
    return "part", part
  end
  function B.say(how, got, why)
    if how == "economy" then return "The bill goes to Economy." end
    if how == "wallet" then return "Paid from your wallet." end
    if how == "account" then return "Paid from your account." end
    if how == "part" then return "Paid with $" .. got .. ", the rest is written off." end
    if how == "waits" then return "The bill waits: " .. tostring(why) .. "." end
    if how == "nothing" then return "Nothing to pay." end
    return "Your wallet is empty: the bill is written off."
  end
  B.open = open
  function B.list() return wait end
  function B.word()                               -- for a row of the page: how many wait, their sum, and why the first one does
    if #wait == 0 then return P.busy() and "one is being booked from your account" or elsewhere() or "none" end
    local count, sum = open()
    local me, other = who(), nil
    for _, b in ipairs(wait) do
      if not b.who or b.who == me then return count .. ", $" .. sum .. (b.why and ": " .. tostring(b.why) or "") end
      other = other or b.who
    end
    return count .. ", $" .. sum .. ": " .. (other == "jason" and "they wait for Jason" or "they wait for Lucia")
  end
  function DONE.bill(d, ok)                       -- the account has answered
    local b = {from = d.bfrom or ID, what = d.bwhat or d.text or "a bill", sum = d.sum, kind = d.bkind}
    if ok then
      log("the bill of %s, $%d: booked from the account", b.from, b.sum)
      if d.waited then vh.note{kind = "receipt", title = b.from, text = "The bill that waited is paid: " .. b.what .. ".", amount = "$" .. b.sum} end
      return paid(b, "account")
    end
    lateTill = vh.ticks() + 130000                -- purse.lua turns a booking back that comes after all: it needs its clock for that
    keep(b.from, b.what, b.sum, "the bank did not book it", b.kind, d.payer)
    vh.note{kind = "info", title = b.from, text = "The bank did not book $" .. b.sum .. ". The bill waits and is tried again."}
  end
  local function settled(i, b, how)
    table.remove(wait, i)
    save()
    log("the bill of %s that waited, $%d: %s", b.from, b.sum, how)
    if how ~= "wallet" then return end              -- the account says so itself, once it is booked (DONE.bill)
    paid(b, how)
    vh.note{kind = "receipt", title = b.from, text = "The bill that waited is paid: " .. b.what .. ".", amount = "$" .. b.sum}
  end
  function tick(now)
    P.tick(now)
    if #wait == 0 then
      if not P.busy() and now > lateTill and timer then vh.cancel(timer) timer = nil end
      return
    end
    if now < nextTry or P.busy() then return end
    nextTry = now + EVERY
    local ped = vh.native("PLAYER::PLAYER_PED_ID")
    if not ped or ped == 0 or vh.native("ENTITY::IS_ENTITY_DEAD", ped) or vh.has("paused") and vh.paused() or vh.has("mission") and vh.mission() == true then return end
    if o.economy and o.economy() then              -- Economy was switched on meanwhile: it keeps them from now on
      for _, b in ipairs(wait) do vh.emit("bill", {from = b.from, what = b.what, amount = b.sum, kind = b.kind or o.kind or "medical", t = o.minute and o.minute() or nil}) end
      log("%d bills that waited go to Economy", #wait)
      wait = {}
      return save()
    end
    local me = who()
    for i, b in ipairs(wait) do
      if not b.who or b.who == me then              -- the first one of the one who is played: a bill of the other one waits for them
        local how, _, why = try(b.from, b.what, b.sum, true, b.kind)
        if how == "wallet" or how == "account" then return settled(i, b, how) end
        b.why = why or "not enough money"
        tell()                                    -- said again at every try: a listener forgets a part that says nothing for minutes
        return
      end
    end
  end
  B.tick = function(now) return tick(now) end
  vh.on("player_spawned", function() nextTry = vh.ticks() + 5000 if #wait > 0 then watch() tell() end end)
  if #wait > 0 or P.busy() then watch() end
  return B
end

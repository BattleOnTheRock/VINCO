-- Market apps, the app Conch: a made-up coin. It has nothing to do with any real currency.
--   the price     every two minutes played it moves by a step that goes up as often and as far as down: the expected price is always
--                 the price now, so nobody can foresee it. Seldom there is news, and the price jumps with it: up or down, even
--                 chances again. News and jump come in the same moment, so knowing the news helps nobody
--   the fee       1.5 % when you buy and when you sell. So on average every plan loses a little; test.lua plays 10,000 days of six plans
--   no floor      a floor would be a gift. Below $4 ten old coins become one new one, above $4,000 one becomes ten: worth the same
--   limit orders  buy or sell when the price gets there, at the price of that moment, not at a better one
--   units         whole thousandths of a coin, always rounded against you

return function(vh, H)
  local K = {}
  local S, B, money, add = H.S, H.book, H.money, H.add
  local APP = "Conch"
  local FEE, WAVE, NEWS = 0.015, 0.024, 1 / 45   -- the fee, the widest ordinary step, how often a step comes with news
  local EVERY = 120                              -- seconds played between two steps
  local SUMS = {50, 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000}
  local UP = {"A cruise line takes the Conch at its bars", "A radio host swears by the Conch", "A rich collector buys Conches by the bucket", "Two diners in the Keys take the Conch", "The Conch gets its own billboard"}
  local DOWN = {"A Conch exchange is offline for an hour", "A senator calls the Conch a toy", "A big holder has sold", "Somebody lost the key to a million Conches", "The Conch billboard has fallen over"}
  local c = vh.store.get("coin", nil)
  if type(c) ~= "table" or not tonumber(c.price) or c.price <= 0 then c = {price = 40.0, units = 0, spent = 0, hist = {40.0}, days = {40.0}, orders = {}, next = 0, no = 0} end
  local talk                                     -- a headline of the city, as the occasion of the next news
  local order = {side = 1, off = 2, sum = 4}     -- the page with the limit order
  local sum = 4

  local function save() vh.store.set("coin", c) end
  local function note(text, kind) H.note(APP, text, kind) end
  local function coins(units) return string.format("%.3f", units / 1000) end
  local function price(v) return string.format("$%.2f", v) end

  -- ---------------------------------------------------------------- the rules, without the game: the test plays with these very functions
  -- One step: what the price is multiplied by, and whether it came with news. R: a function that gives 0 to below 1.
  function K.move(r)
    local by = 1 + WAVE * (r() + r() - 1)        -- the middle is 1, and as far up as down
    local news = r() < NEWS
    if news then
      local jump = 0.05 + r() * 0.10
      by = by + (r() < 0.5 and jump or -jump)
    end
    return by, news
  end
  function K.unitsFor(dollars, at) return math.floor(dollars * (1 - FEE) / at * 1000) end
  function K.dollarsFor(units, at) return math.floor(units / 1000 * at * (1 - FEE)) end
  function K.fold(at)                            -- ten old ones become one, or one becomes ten: the factor of the price, or nil
    return at < 4 and 10 or at > 4000 and 0.1 or nil
  end

  -- ---------------------------------------------------------------- a step in the game
  vh.on("headlines", function(_, v)
    local first = type(v) == "table" and type(v.list) == "table" and v.list[1]
    talk = type(first) == "table" and type(first.text) == "string" and first.text:sub(1, 80) or nil
  end)
  local function fold()
    local by = K.fold(c.price)
    if not by then return end
    c.price, c.units = c.price * by, math.floor(c.units / by)
    for i, v in ipairs(c.hist) do c.hist[i] = v * by end
    for i, v in ipairs(c.days) do c.days[i] = v * by end
    for _, o in ipairs(c.orders) do o.at = o.at * by; if o.units then o.units = math.floor(o.units / by) end end
    if c.units > 0 then note(by == 10 and "Ten old Conches became one new one. It is worth the same." or "One old Conch became ten new ones. They are worth the same.") end
  end
  local function move()
    local by, news = K.move(math.random)
    c.price = c.price * by
    c.hist[#c.hist + 1] = c.price
    if #c.hist > 60 then table.remove(c.hist, 1) end
    if news then
      local up = by > 1
      local list = up and UP or DOWN
      c.news = {text = talk and "After the news: " .. talk or list[math.random(#list)], by = (by - 1) * 100, at = H.live()}
      if H.cfg.news and c.units > 0 then note(string.format("%s. The Conch %s %.0f %%.", c.news.text, up and "gains" or "loses", math.abs(c.news.by)), up and "info" or "alarm") end
    end
    fold()
  end
  K.step = move

  -- ---------------------------------------------------------------- buying and selling. free: a deposit, no shopping and no wage
  B.DONE.coin = function(d, ok)
    if not ok then return note("Not bought: the bank did not book the payment", "error") end
    c.units, c.spent = c.units + d.units, c.spent + d.sum
    save()
    vh.note{kind = "receipt", title = APP, text = coins(d.units) .. " Conch at " .. price(d.at), amount = "- " .. money(d.sum)}
  end
  function K.buy(dollars)                        -- answers why not
    local units = K.unitsFor(dollars, c.price)
    if units < 1 then return "Too little for the smallest piece" end
    return B.pay(dollars, {kind = "coin", free = true, text = "Conch bought", units = units, at = c.price})
  end
  function K.sell(units)
    units = math.min(math.floor(units), c.units)
    local back = K.dollarsFor(units, c.price)
    if units < 1 or back < 1 then return "Too little to sell" end
    if H.closed() then return H.closed() end
    c.spent = units == c.units and 0 or c.spent - math.floor(c.spent * units / c.units)
    c.units = c.units - units
    save()
    B.give(back, {app = APP, free = true, text = coins(units) .. " Conch at " .. price(c.price)})
  end
  local function orders()                        -- after a step: whatever the price has reached
    for i = #c.orders, 1, -1 do
      local o = c.orders[i]
      if o.side == "sell" and c.price >= o.at then
        table.remove(c.orders, i)
        local why = K.sell(o.units)
        note(why and "Your order to sell fell through: " .. why or "Your order was carried out: sold at " .. price(c.price))
      elseif o.side == "buy" and c.price <= o.at and not B.busy() then
        table.remove(c.orders, i)
        local why = K.buy(o.sum)
        note(why and "Your order to buy fell through: " .. why or "Your order was carried out: bought at " .. price(c.price))
      end
    end
  end
  function K.order(side, at, much)               -- much: dollars to buy for, units to sell. Answers why not
    if #c.orders >= 5 then return "Five orders are the most" end
    c.no = (c.no or 0) + 1
    c.orders[#c.orders + 1] = {no = c.no, side = side, at = at, sum = side == "buy" and much or nil, units = side == "sell" and much or nil}
    save()
  end
  function K.tick()
    if H.live() < (c.next or 0) then return end
    c.next = H.live() + EVERY
    move()
    orders()
    save()
  end
  local lastDay
  function K.day(day)
    if lastDay and day ~= lastDay then c.days[#c.days + 1] = c.price; if #c.days > 60 then table.remove(c.days, 1) end end
    lastDay = day
  end

  -- ---------------------------------------------------------------- the app
  local function change(list) local a = list[1]; return a and a > 0 and (c.price / a - 1) * 100 or 0 end
  local function signed(v) return string.format("%s%.1f %%", v < 0 and "- " or "+ ", math.abs(v)) end
  local function press(why) if why then note(why, "error") end end
  local function turn(list, get, set) return function(by) set((get() - 1 + (by == 0 and 1 or by)) % #list + 1) end end
  local OFFS = {2, 5, 10, 15, 20, 30}
  local function start()
    local hour = change(c.hist)
    local worth = K.dollarsFor(c.units, c.price)
    local p = {title = APP, {kind = "head", text = "One Conch", right = price(c.price), sub = signed(hour) .. " on this chart", tone = hour < 0 and "bad" or "good"},
      {kind = "chart", text = "The last steps", right = signed(hour), points = c.hist, tone = hour < 0 and "bad" or "good"}}
    if c.news then add(p, {kind = "text", text = c.news.text .. ": " .. signed(c.news.by), tone = c.news.by < 0 and "bad" or "good"}) end
    add(p, {text = "My Conches", sub = c.units > 0 and "worth " .. money(worth) .. " after the fee, paid " .. money(c.spent) or "you hold none", right = coins(c.units), open = "sell"})
    add(p, {kind = "step", text = "For", right = money(SUMS[sum]), on = turn(SUMS, function() return sum end, function(v) sum = v end)})
    add(p, {kind = "button", text = "Buy " .. coins(K.unitsFor(SUMS[sum], c.price)), why = B.why(SUMS[sum]), confirm = "Buy Conches for " .. money(SUMS[sum]) .. "? The fee is 1.5 %.", on = function() press(K.buy(SUMS[sum])) end})
    add(p, {text = "Limit orders", sub = "Buy or sell at a price you name", right = tostring(#c.orders), open = "orders"})
    if #c.days > 1 then add(p, {kind = "chart", text = "The last days", right = signed(change(c.days)), points = c.days}) end
    add(p, {kind = "text", tone = "warn", text = "Nobody can foresee this price: on average you lose the fees, and you can lose nearly everything. A made-up coin, no real money."})
    return p
  end
  local function pageSell()
    local p = {title = "My Conches", {kind = "head", text = "You hold", right = coins(c.units), sub = "worth " .. money(K.dollarsFor(c.units, c.price)) .. " after the fee"}}
    for _, part in ipairs({{25, "A quarter"}, {50, "Half of them"}, {100, "All of them"}}) do
      local units = c.units * part[1] // 100
      add(p, {text = part[2], sub = coins(units), right = money(K.dollarsFor(units, c.price)), why = c.units < 1 and "You hold none" or K.dollarsFor(units, c.price) < 1 and "Too little to sell" or H.closed(),
        confirm = "Sell " .. coins(units) .. " Conch for " .. money(K.dollarsFor(units, c.price)) .. "?", on = function() press(K.sell(units)) end})
    end
    return p
  end
  local function pageOrders()
    local p = {title = "Limit orders"}
    for i, o in ipairs(c.orders) do
      add(p, {text = o.side == "buy" and "Buy for " .. money(o.sum) or "Sell " .. coins(o.units), sub = "Choose it to take it back", right = "waits for " .. price(o.at), on = function() if c.orders[i] == o then table.remove(c.orders, i); save() end end})
    end
    if #c.orders == 0 then add(p, {kind = "text", text = "No orders."}) end
    add(p, {kind = "section", text = "A new one"})
    local buy = order.side == 1
    local at = c.price * (1 + (buy and -1 or 1) * OFFS[order.off] / 100)
    add(p, {kind = "step", text = "I want to", right = buy and "buy" or "sell", on = function() order.side = 3 - order.side end})
    add(p, {kind = "step", text = buy and "When it falls by" or "When it rises by", right = OFFS[order.off] .. " %", on = turn(OFFS, function() return order.off end, function(v) order.off = v end)})
    if buy then add(p, {kind = "step", text = "For", right = money(SUMS[order.sum]), on = turn(SUMS, function() return order.sum end, function(v) order.sum = v end)}) end
    add(p, {kind = "button", text = (buy and "Buy at " or "Sell all at ") .. price(at), why = not buy and c.units < 1 and "You hold none" or #c.orders >= 5 and "Five orders are the most" or nil,
      on = function() press(K.order(buy and "buy" or "sell", at, buy and SUMS[order.sum] or c.units)) end})
    add(p, {kind = "text", tone = "quiet", text = "It is carried out at the price of that moment, and only if the money is there. An order pays nothing in advance."})
    return p
  end
  if vh.has("phone_app") then
    vh.phone_app{id = "conch", name = APP, icon = "chart", colour = 0xB5566E, view = function(path)
      if path == "sell" then return pageSell() elseif path == "orders" then return pageOrders() end
      return start()
    end}
  end
  function K.line() return price(c.price) .. (c.units > 0 and ", you hold " .. coins(c.units) or "") end
  K.data = c
  return K
end

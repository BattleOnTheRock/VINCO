-- Market apps, the app Larder: groceries and small things for daily life.
--   for the kitchen   goes to the part Needs ("groceries", where = "home"), which keeps it and cooks with it
--   for your bag      real things of the game, given by the menu (vh.give_item); only those the game's own list knows
--   the way           paid at once, packed for two and a half minutes. The bag comes with a driver of City services ("service_ask"); when
--                     nobody is free, or that part is off, a box stands beside you instead
--   the order         kept in the store until you have it: packing > coming or box > yours. After a load it is packed again, not paid again
--   standing order    a basket that comes by itself every day, every third or every seventh; without the money it is left out

return function(vh, H)
  local L = {}
  local S, B, n, money, add = H.S, H.book, H.n, H.money, H.add
  local APP = "Larder"
  local PACK, BOX = 150, "prop_am_box_cardboard_01a"
  local WAY, FREE, PASS = 6, 60, 45              -- the delivery, free from this sum on; the pass for seven days
  local KITCHEN = {{"eggs", "Eggs", 4}, {"cheese", "Cheese", 5}, {"tomatoes", "Tomatoes", 3}, {"rice", "Rice", 3}, {"beans", "Beans", 2}, {"onions", "Onions", 2}, {"chicken", "Chicken", 8}, {"tortillas", "Tortillas", 3},
    {"peppers", "Peppers", 3}, {"shrimp", "Shrimp", 11}, {"pasta", "Pasta", 2}, {"fish", "Fish", 10}, {"potatoes", "Potatoes", 3}, {"bread", "Bread", 3}, {"pork", "Pork", 9}, {"snacks", "Snacks", 5}}
  -- The ids of the game's things are those of the parts Needs and Backroom.
  local BAG = {{"meal", "A hot meal", 14, 0x084E4017}, {"warm", "Something warm for the hand", 8, 0xEF98FD0E}, {"bar", "Snack bar", 3, 0x2BEDA44A}, {"fruit", "Fruit", 2, 0xF7680B7A}, {"crisps", "Crisps", 3, 0x590FF684},
    {"water", "Water", 2, 0x69BC5388}, {"soda", "Soda", 2, 0x74D97430}, {"smoothie", "Smoothie", 6, 0x24E8FFC5}, {"coffee", "Coffee", 4, 0xB1162090}, {"energy", "Energy drink", 4, 0xF1141769},
    {"gauze", "Gauze", 18, 0xA059B91C}, {"pills", "Painkillers", 25, 0x3ADCAB33}}
  local SHOPS = {kitchen = {name = "For the kitchen", goods = KITCHEN}, bag = {name = "For my bag", goods = BAG}}
  local EVERY = {1, 3, 7}
  local function often(days) return days == 1 and "every day" or string.format("every %d days", days) end
  local good = {}
  for id, shop in pairs(SHOPS) do for _, g in ipairs(shop.goods) do good[g[1]] = {id = g[1], name = g[2], price = g[3], hash = g[4], shop = id} end end

  local st = vh.store.get("larder", nil)         -- {orders, kept = baskets, plan, pass = the last day of it, no}
  if type(st) ~= "table" then st = {} end
  st.orders, st.kept, st.no = type(st.orders) == "table" and st.orders or {}, type(st.kept) == "table" and st.kept or {}, tonumber(st.no) or 0
  st.tips = type(st.tips) == "table" and st.tips or {}
  local basket = {kitchen = {}, bag = {}}
  local every = 3
  local at                                       -- the order that is being brought: {order, place, prompt, set, heard, since}

  local talking                                  -- the driver who still says a word: the id for City services

  local function save() vh.store.set("larder", st) end
  local function again()                         -- whoever brought it, or the box, went with the world before: it is packed again
    local some
    for _, o in ipairs(st.orders) do if o.state ~= "packing" then o.state, some = "packing", true end end
    if some then save() end
  end
  again()
  local function note(text, kind) H.note(APP, text, kind) end
  local function needs() return vh.has("better.running") and vh.better.running("needs") == true end

  -- ---------------------------------------------------------------- what there is and what it costs
  local known, knownAt                           -- hash -> the name the game gives it
  local function goods()
    if known and vh.ticks() - knownAt < 60000 then return known end
    if not vh.has("goods") then return nil end
    local all, some = {}, false
    for _, group in ipairs({"food", "health"}) do
      local list = vh.goods(group)
      for _, g in ipairs(type(list) == "table" and list or {}) do all[g.hash] = g.name; some = true end
    end
    if some then known, knownAt = all, vh.ticks() end
    return some and all or nil
  end
  vh.on("goods_changed", function() known = nil end)
  local function pass() return (st.pass or -1) >= S.day() end
  local function priceOf(g) return S.cost(g.price) end
  local function sums(list)                      -- things, their price, the delivery
    local count, sum = 0, 0
    for id, much in pairs(list) do if good[id] and much > 0 then count, sum = count + much, sum + priceOf(good[id]) * much end end
    if pass() then sum = math.ceil(sum * 0.95) end
    return count, sum, count > 0 and sum < FREE and not pass() and S.cost(WAY) or 0
  end
  L.sums = sums
  local function words(list)                     -- "Eggs, Rice and 3 more", in the order of the shelf
    local names, more = {}, 0
    for _, shop in ipairs({KITCHEN, BAG}) do for _, g in ipairs(shop) do if (list[g[1]] or 0) > 0 then if #names < 2 then names[#names + 1] = g[2] else more = more + 1 end end end end
    return table.concat(names, ", ") .. (more > 0 and string.format(" and %d more", more) or "")
  end
  local function copy(list) local t = {} for id, much in pairs(list) do if good[id] and much > 0 then t[id] = much end end return t end

  -- ---------------------------------------------------------------- ordering
  B.DONE.basket = function(d, ok)
    if not ok then return note("Not ordered: the bank did not book the payment", "error") end
    st.no = st.no + 1
    st.orders[#st.orders + 1] = {no = st.no, shop = d.shop, list = d.list, sum = d.sum, state = "packing", ready = H.live() + PACK}
    save()
    vh.note{kind = "receipt", title = APP, text = words(d.list) .. (d.auto and ", your standing order" or ""), amount = "- " .. money(d.sum)}
  end
  function L.whyNot(shop, list)
    local count, sum, way = sums(list)
    if count == 0 then return "The basket is empty" end
    if shop == "kitchen" and not needs() then return "Switch on the part Needs, it keeps the kitchen" end
    if shop == "bag" and not goods() then return "The game's list of goods is still being read" end
    if #st.orders >= 3 then return "Three orders are on their way already" end
    return B.why(sum + way)
  end
  function L.buy(shop, list, auto)               -- answers why not
    local why = L.whyNot(shop, list)
    if why then return why end
    local _, sum, way = sums(list)
    return B.pay(sum + way, {kind = "basket", shop = shop, list = copy(list), auto = auto, text = "Groceries"})
  end
  B.DONE.pass = function(d, ok)
    if not ok then return note("No pass: the bank did not book the payment", "error") end
    st.pass = math.max(S.day() - 1, st.pass or 0) + 7
    save()
    vh.note{kind = "receipt", title = APP, text = "Free delivery for seven days", amount = "- " .. money(d.sum)}
  end

  -- ---------------------------------------------------------------- bringing it
  local function drop(o) for i, x in ipairs(st.orders) do if x == o then table.remove(st.orders, i) end end save() end
  local function close(done)                     -- nobody waits with it any more
    local a = at
    at = nil
    if not a then return end
    if a.prompt then vh.note_close(a.prompt) end
    if a.set then S.strike(a.set) end
    if a.heard then if done == "word" then talking = a.id else vh.emit("service_done", {id = a.id}) end end
    if not done and a.order.state ~= "packing" then a.order.state = "packing"; save() end
    if vh.has("phone_badge") then vh.phone_badge("larder", 0) end
  end
  local function go() if talking then vh.emit("service_done", {id = talking}); talking = nil end end
  local function word(o)                         -- the driver hands it over: a word, a tip, and it is remembered
    local tips = st.tips
    local name, tip = H.faces.driver(o.no, tips), S.cost(5)
    local bag = o.shop == "bag" and (tips[name] or 0) >= 2 and good.bar
    if bag and goods() and goods()[bag.hash] ~= nil and vh.give_item(bag.hash, 1) then note(name .. " put a snack bar on top, on the house") end
    local shown = vh.talk{name = name, text = H.faces.hello(name, tips), seconds = 20,
      options = {{id = "thanks", text = "Thank you"}, {id = "tip", text = "Keep the change", right = money(tip), why = B.why(tip)}, {id = "day", text = "How is the day?"}},
      on_answer = function(id)
        if id == "tip" then
          local no = H.faces.tip(name, tip)
          if no then H.note(name, no) else tips[name] = math.min(9, (tips[name] or 0) + 1); save(); H.note(name, "Thank you! I will remember this door.") end
        elseif id == "day" then H.note(name, H.faces.dayOf(o.no + S.day())) end
        go()
      end}
    if not shown then go() else vh.after(25000, go) end
  end
  local function take(o)                         -- off the list first: whatever happens then, it is not there twice
    if not at or at.order ~= o then return end
    drop(o)
    local driver = at.heard and H.cfg.people
    close(driver and "word" or true)
    local back = 0
    for id, much in pairs(o.list) do
      local g = good[id]
      if g and g.hash then
        local ok, why = vh.give_item(g.hash, math.min(10, much))
        if not ok then back = back + priceOf(g) * much; H.log("%s refused: %s", id, tostring(why)) end
      end
    end
    if back > 0 then
      B.give(math.min(back, o.sum), {app = APP, free = true, text = "What did not fit into your bag"})
    else note("In your bag: " .. words(o.list)) end
    if driver then word(o) end
  end
  function L.order(no) for _, o in ipairs(st.orders) do if o.no == no then return o end end end
  function L.undo(no)                            -- an older save: ordered after it
    local o = L.order(no)
    if not o then return end
    if at and at.order == o then close(true) end
    drop(o)
  end
  function L.nextNo() return st.no + 1 end
  function L.passFor(days) if days then st.pass = (st.pass or 0) + days; save() end return (st.pass or 0) >= S.day() end
  local function here(a, place, radius)
    a.place = place
    a.prompt = vh.prompt{text = "Take your shopping", at = place, radius = radius, on_use = function() take(a.order) end}
    if vh.has("phone_badge") then vh.phone_badge("larder", 1) end
  end
  local function box(o)                          -- without a driver: it stands two metres from you
    local p = S.pos(S.me())
    local h = n("ENTITY::GET_ENTITY_HEADING", S.me()) or 0
    local place = {x = p.x - math.sin(h) * 1.8, y = p.y + math.cos(h) * 1.8, z = p.z - 0.9}
    local a = {order = o, since = vh.ticks()}
    at = a
    o.state = "box"
    save()
    here(a, {x = place.x, y = place.y, z = p.z}, 3)
    note("Your shopping stands beside you")
    vh.after(0, function()
      local set = S.things({{model = BOX, at = place}})      -- without spawning there is only the key
      if at == a then a.set = set elseif set then S.strike(set) end
    end)
  end
  local function send(o)
    local p = S.pos(S.me())
    local a = {order = o, id = "market-" .. o.no .. "-" .. vh.ticks(), since = vh.ticks(), place = {x = p.x, y = p.y, z = p.z}}
    at = a
    o.state = "coming"
    save()
    vh.emit("service_ask", {id = a.id, from = "market", kind = "delivery", at = {x = p.x, y = p.y, z = p.z}, text = "Your shopping"})
    vh.after(1500, function() if at == a and not a.heard then at = nil; box(o) end end)
  end
  vh.on("service_state", function(_, v)
    local a = at
    if not a or type(v) ~= "table" or v.id ~= a.id then return end
    if v.state == "none" then a.heard = false; at = nil; return box(a.order) end
    if not a.heard then a.heard = true; note("A driver is on the way with your shopping") end
    if v.state == "here" and not a.prompt then
      note("Your shopping is here")
      here(a, a.place, 12)
    elseif v.state == "gone" then a.heard = false; a.order.ready = H.live() + 60; a.order.tries = (a.order.tries or 0) + 1; close(false) end
  end)
  function L.tick(now)
    local p = S.me()
    local free = p and S.free() and not S.car(p) and not H.locked
    if at then
      local far = p and S.far(S.pos(p), at.place) or 0
      if far > (at.heard and 250 or 80) or now - at.since > 420000 then
        at.order.ready = H.live() + 60
        close(false)
        note("Your shopping comes again in a minute")
      end
    end
    for _, o in ipairs(st.orders) do
      if o.state == "packing" and H.live() >= o.ready then
        if o.shop == "kitchen" then
          if not needs() then o.ready = H.live() + 30 return end
          local list = {}
          for _, g in ipairs(KITCHEN) do if o.list[g[1]] then list[#list + 1] = {id = g[1], name = g[2], n = o.list[g[1]]} end end
          drop(o)
          vh.emit("groceries", {list = list, where = "home"})     -- Needs says that it is there
          return
        elseif not at and free then
          if H.cfg.rider and (o.tries or 0) < 2 and (n("ENTITY::GET_ENTITY_SPEED", p) or 0) < 3 then send(o) else box(o) end
          return
        end
      end
    end
    local plan = st.plan
    if plan and S.day() >= plan.next and not B.busy() then
      plan.next = S.day() + plan.every
      save()
      local why = L.buy(plan.shop, plan.list, true)
      if why then note("Your standing order was left out: " .. why) end
    end
  end
  function L.loaded() close(false) again() end   -- the box is gone with the world before; it is packed again and costs nothing
  function L.stop() close(false); go() end

  -- ---------------------------------------------------------------- the app
  local function press(why) if why then note(why, "error") end end
  local function pageShop(id)
    local shop, list = SHOPS[id], basket[id]
    local count, sum, way = sums(list)
    local names = id == "bag" and goods() or {}
    local why = L.whyNot(id, list)
    local p = {title = shop.name, {kind = "head", text = "Basket", right = money(sum + way), sub = (count == 1 and "1 thing" or string.format("%d things", count)) .. (count > 0 and (way > 0 and ", " .. money(way) .. " of it for the delivery" or ", free delivery") or "")},
      {kind = "button", text = "Order it", why = why, confirm = "Order for " .. money(sum + way) .. "?", on = function()
        local no = L.buy(id, list)
        if no then return press(no) end
        st.last = {shop = id, list = copy(list)}
        basket[id] = {}
        save()
      end}}
    if count > 0 then
      add(p, {text = "Keep this basket", sub = "To order it again with one choice", why = #st.kept >= 4 and "Four baskets are the most" or nil, on = function() st.kept[#st.kept + 1] = {shop = id, list = copy(list)}; save(); note("Basket kept") end})
      add(p, {text = "As a standing order", open = "plan:" .. id})
      add(p, {text = "Empty it", on = function() basket[id] = {} end})
    end
    add(p, {kind = "section", text = "On the shelf"})
    for _, row in ipairs(shop.goods) do
      local g = good[row[1]]
      if id == "kitchen" or names and names[g.hash] ~= nil then
        add(p, {kind = "step", text = g.name, picture = g.hash or "good_" .. g.id, sub = money(priceOf(g)), right = tostring(list[g.id] or 0), on = function(by) basket[id][g.id] = H.clamp((basket[id][g.id] or 0) + (by == 0 and 1 or by), 0, 10) end})
      end
    end
    if id == "bag" and not names then add(p, {kind = "text", text = "The game's list of goods is still being read."}) end
    return p
  end
  local function pagePlan(id)
    local list = SHOPS[id] and basket[id]
    local p = {title = "Standing order"}
    if st.plan then
      add(p, {kind = "card", text = "Runs", right = often(st.plan.every), sub = words(st.plan.list), fields = {{"Next", math.max(0, st.plan.next - S.day()) == 0 and "today" or "in " .. st.plan.next - S.day() .. " days"}, {"About", money(select(2, sums(st.plan.list)))}}})
      add(p, {kind = "button", text = "End the order", danger = true, on = function() st.plan = nil; save() end})
    end
    if list and next(copy(list)) then
      add(p, {kind = "section", text = words(list)})
      add(p, {kind = "step", text = "How often", right = often(EVERY[every]), on = function(by) every = (every - 1 + (by == 0 and 1 or by)) % #EVERY + 1 end})
      add(p, {kind = "button", text = "Start it", on = function() st.plan = {shop = id, list = copy(list), every = EVERY[every], next = S.day() + EVERY[every]}; save(); note(EVERY[every] == 1 and "Your standing order runs. The first one comes tomorrow." or string.format("Your standing order runs. The first one comes in %d days.", EVERY[every])) end})
    elseif not st.plan then add(p, {kind = "text", text = "Fill a basket first, then choose As a standing order."}) end
    return p
  end
  local function start()
    local p = {title = APP}
    for _, o in ipairs(st.orders) do
      local left = o.ready - H.live()
      add(p, {kind = "bar", text = words(o.list), right = o.state == "box" and "beside you" or o.state == "coming" and "on the road" or left > 0 and "in " .. H.time(left) or o.shop == "bag" and "when you are on foot" or "in a moment",
        value = o.state == "packing" and H.clamp(1 - left / PACK, 0, 1) * 0.7 or o.state == "coming" and 0.85 or 1})
    end
    for _, id in ipairs({"kitchen", "bag"}) do
      local count = sums(basket[id])
      add(p, {text = SHOPS[id].name, sub = id == "kitchen" and "Cook with it at home" or "Brought to where you are", right = count > 0 and tostring(count) or nil, open = "s:" .. id})
    end
    if st.last or #st.kept > 0 then add(p, {kind = "section", text = "Again"}) end
    local function again(b, name)
      local _, sum, way = sums(b.list)
      add(p, {text = name, sub = words(b.list), right = money(sum + way), why = L.whyNot(b.shop, b.list), confirm = "Order for " .. money(sum + way) .. "?", on = function() press(L.buy(b.shop, b.list)) end})
    end
    if st.last then again(st.last, "The last one") end
    for i, b in ipairs(st.kept) do again(b, "Basket " .. i) end
    if #st.kept > 0 then add(p, {text = "Throw the kept baskets away", on = function() st.kept = {}; save() end}) end
    add(p, {kind = "section", text = "Regularly"})
    add(p, {text = "Standing order", right = st.plan and often(st.plan.every) or "none", open = "plan"})
    local left = (st.pass or 0) - S.day() + 1
    add(p, {text = "Free delivery for seven days", sub = "And 5 % off every basket", right = left > 0 and "still " .. left .. " days" or money(S.cost(PASS)), why = left > 0 and "It still runs" or B.why(S.cost(PASS)),
      confirm = "Buy it for " .. money(S.cost(PASS)) .. "?", on = function() press(B.pay(S.cost(PASS), {kind = "pass", text = "Delivery pass"})) end})
    return p
  end
  if vh.has("phone_app") then
    vh.phone_app{id = "larder", name = APP, icon = "bag", colour = 0x4F8A4B, view = function(path)
      local id = path:match("^s:(%w+)$")
      if id and SHOPS[id] then return pageShop(id) end
      if path:find("^plan") then return pagePlan(path:match("^plan:(%w+)$")) end
      return start()
    end}
  end
  function L.today() return #st.orders > 0 and #st.orders .. " deliveries on their way" or nil end
  function L.line() return #st.orders > 0 and #st.orders .. " on their way" or st.plan and "a standing order runs" or "nothing ordered" end
  L.state = st
  return L
end

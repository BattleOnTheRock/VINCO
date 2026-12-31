-- Small businesses, a street stall: a table on the pavement, your own voice and a permit from the town hall. Loaded by main.lua.
--   permit     City services sells it ("city_permit" {kind = "stall", till}): seven days, 8 to 20. Without City services nobody asks for one
--   goods      twelve pieces of one kind, bought when the table goes up; what is left goes into the bag for the next time
--   customers  a dozen a day at most, one every ten seconds or so. They name a price: take it, ask for more, or send them away. Who is asked
--              for too much walks on. Rain and an empty street make it slower; the town meeting may open the city for stalls
--   inspector  now and then. With a permit it is a nod. Without one: a fine, or you pack up fast and hope
-- E: {say, cfg, rebuild}; L: letters.lua

return function(vh, S, E, L)
  local T = {}
  local GOODS = {
    {id = "mango", name = "Mangoes", one = "a mango", worth = 6, cost = 30, prop = "prop_am_produce_stall_l_mango_01a"},
    {id = "melon", name = "Watermelons", one = "a watermelon", worth = 9, cost = 48, prop = "prop_am_produce_stall_l_watermelon_01a", hot = true},
    {id = "coconut", name = "Coconuts", one = "a coconut", worth = 8, cost = 42, prop = "prop_am_produce_stall_l_coconut_01a", hot = true},
    {id = "shades", name = "Sunglasses", one = "the sunglasses", worth = 14, cost = 80, prop = "prop_am_table_plastic_folding_01a", hot = true},
  }
  local FULL, DAY, FROM, TO, FAR = 12, 12, 8, 20, 9      -- pieces; customers a day; hours; metres you may walk away
  local FINE, BRIBE = 180, 40
  local LINES = {"What do you want for %s?", "Is %s any good?", "My sister sent me. She wants %s.", "I have seen %s cheaper on the beach.", "Give me %s, and be quick.", "Is %s from here?"}
  local TYPES = {{0.75, 1.15}, {0.9, 1.3}, {1.0, 1.55}, {0.6, 1.0}, {1.1, 1.9}}      -- of what it is worth: what they offer, and what they would pay
  T.GOODS, T.TYPES = GOODS, TYPES
  local my = vh.store.get("stall", {})            -- {day, met, left = {id = pieces}, sold, earned}
  if type(my) ~= "table" then my = {} end
  my.left = type(my.left) == "table" and my.left or {}
  local permit, rule, choice, open, nextLook = nil, nil, 1, nil, 0
  local function save() vh.store.set("stall", my) end
  local function log(...) vh.log("business: stall: " .. string.format(...)) end
  local function money(v) return "$" .. math.floor(v + 0.5) end
  local function low(s) return s:sub(1, 1):lower() .. s:sub(2) end
  local function today() local d = S.day() if my.day ~= d then my.day, my.met = d, 0 end return my end
  local function hall() return L.runs("city-services") end
  local function allowed() return not hall() or permit ~= nil and permit >= S.day() end
  local function ruled(id) return rule ~= nil and rule.id == id and rule.till >= S.day() end
  T.my, T.open, T.allowed, T.ruled = function() return my end, function() return open end, allowed, ruled
  vh.on("city_permit", function(_, v) if type(v) == "table" and v.kind == "stall" then permit = tonumber(v.till) end end)
  vh.on("town_rule", function(_, v) if type(v) == "table" then rule = v.id and {id = v.id, till = tonumber(v.till) or 0} or nil end end)
  vh.on("town_rule_ask", function() vh.emit("town_rule_obey", {from = "business", ids = {"stalls", "quiet"}}) end)
  local function ask() permit = nil vh.emit("city_permit_ask", {}) end      -- each character has a permit of their own
  T.ask = ask
  vh.after(2500, function() ask() vh.emit("town_rule_ask", {}) end)
  vh.on("save_loaded", function() my = vh.store.get("stall", {}) if type(my) ~= "table" then my = {} end my.left = type(my.left) == "table" and my.left or {} vh.after(500, ask) end)
  function T.factor(s) return (s.kind == "bar" or s.kind == "club") and ruled("quiet") and 0.85 or 1 end      -- closing time at eleven

  -- ---------------------------------------------------------------- the table
  local function rain() return (tonumber(vh.native("MISC::GET_RAIN_LEVEL")) or 0) > 0.2 end
  local function pause()                          -- until the next customer
    local s = 9 * (rain() and 1.8 or 1) * (ruled("stalls") and 0.7 or 1) * (open.goods.hot and not rain() and S.hour() >= 11 and S.hour() < 17 and 0.8 or 1)
    return vh.ticks() + math.floor(math.min(25, s) * 1000)
  end
  function T.why()                                -- why no table now, or nil
    local h = S.hour()
    if open then return "It stands already" end
    if not S.free() then return vh.has("mission") and vh.mission() ~= false and "Not during a mission" or (tonumber(vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me())) or 0) > 0 and "Not while the police are after you" or "Not now" end
    if vh.native("PED::IS_PED_ON_FOOT", S.me()) ~= true then return "On foot only" end
    if E.A and E.A.shut() then return "Not in this storm" end
    if h < FROM or h >= TO then return "From 8 to 20 o'clock" end
    if today().met >= DAY then return "Enough for today, the street has seen you" end
  end
  local function close(why)
    local o = open
    if not o then return end
    open = nil
    if o.panel then vh.note_close(o.panel) end
    if o.q then S.leave(o.q, "closed") end
    if o.set then S.strike(o.set) end
    vh.task_line("stall")
    my.left[o.goods.id] = o.left > 0 and o.left or nil
    save()
    E.say(string.format("%s. %d sold, %s taken", why or "the stall is packed up", o.sold, money(o.taken)))
    vh.emit("job_over", {from = "business", id = "stall", title = "Street stall", pay = o.taken, good = o.sold >= 6, stars = math.min(5, o.sold // 2), minutes = (vh.ticks() - o.since) / 60000,
      why = o.sold < 6 and "cut short" or nil})      -- your own table: nobody waited for you there, whoever closes it early breaks nothing off
    log("closed: %d of %d customers, %d dollars", o.sold, o.met, o.taken)
    E.rebuild()
  end
  T.close = close
  function T.start(i)
    local why = T.why()
    if why then return E.say(low(why)) end
    local g = GOODS[i or choice]
    local left = math.min(FULL, math.max(0, math.floor(tonumber(my.left[g.id]) or 0)))
    local cost = math.floor(S.cost(g.cost) * (FULL - left) / FULL)
    if cost > 0 then
      local ok, no = vh.cash_take(cost, "Goods for the stall")
      if not ok then return E.say("no goods: " .. tostring(no)) end
      vh.emit("expense", {from = "business", what = "goods for the stall", sum = cost, t = S.minute()})
    end
    local me = S.me()
    local p = S.pos(me)
    local at, way = {x = p.x, y = p.y, z = p.z}, vh.native("ENTITY::GET_ENTITY_HEADING", me) or 0      -- radians
    local front = {x = at.x - math.sin(way) * 1.3, y = at.y + math.cos(way) * 1.3, z = at.z - 1.0}
    open = {goods = g, left = FULL, sold = 0, taken = 0, met = 0, at = at, front = front, way = way, since = vh.ticks(), look = math.random(100) <= (allowed() and 25 or 60) and 1 + math.random(5) or nil}
    my.left[g.id] = FULL
    save()
    open.next = pause()
    local o = open
    if E.cfg().people and vh.has("spawn_object") then
      vh.after(0, function()
        local set = S.things({{model = g.prop, at = front, heading = way}})
        if open == o then o.set = set elseif set then S.strike(set) end
        log("table: %s", set and #set > 0 and "there" or "not placed")
      end)
    end
    E.say("the stall stands" .. (allowed() and "" or ". You have no permit: somebody may ask for it") .. ". Stay beside it")
    E.rebuild()
  end

  -- ---------------------------------------------------------------- those who stop
  local function talk(o, name, text, options, done)
    o.panel = vh.talk{ped = o.q and S.alive(o.q.ped) and o.q.ped or nil, name = name, seconds = 20, text = text, options = options, on_answer = function(id)
      if open ~= o then return end
      o.panel = nil
      done(id)
      if open == o then
        o.next = pause()
        if o.q then local q = o.q o.q = nil S.leave(q, "done") end
      end
    end}
    if not o.panel then o.next = pause() end
  end
  local function book(o, sum)
    local paid = S.wage(sum)
    if not vh.cash_add(paid, "Street stall") then return E.say("your pockets are full, they left") end
    vh.emit("income", {from = "business", what = "the street stall", sum = paid, kind = "shop", t = S.minute()})
    if hall() and not allowed() then vh.emit("untaxed", {amount = paid, what = "a stall without a permit"}) end
    o.left, o.sold, o.taken = o.left - 1, o.sold + 1, o.taken + paid
    my.left[o.goods.id], my.sold, my.earned = o.left, (my.sold or 0) + 1, (my.earned or 0) + paid
    save()
  end
  local function customer(o)
    local kind, line = TYPES[math.random(#TYPES)], LINES[math.random(#LINES)]
    local worth = o.goods.worth * 2
    local offer, most = math.max(1, math.floor(worth * kind[1])), math.floor(worth * kind[2])
    local more, dear = math.floor(offer * 1.25 + 1), math.floor(offer * 1.7 + 2)
    o.met = o.met + 1
    today().met = my.met + 1
    save()
    talk(o, "Customer", string.format(line, o.goods.one) .. " I'd say " .. money(offer) .. ".", {
      {id = "take", text = "It is yours", right = money(offer)}, {id = "more", text = "A little more, and it is yours", right = money(more)},
      {id = "dear", text = "Look at it. It is worth this", right = money(dear)}, {id = "no", text = "Not at that price"}}, function(id)
      local price = id == "take" and offer or id == "more" and more or id == "dear" and dear
      if not price then return end
      if price <= most then return book(o, price) end
      if id == "more" and math.random(100) <= 35 then return book(o, offer) end      -- all right, but for what they said
      E.say("they shake their head and walk on")
    end)
  end
  local function inspector(o)
    o.look = nil
    if not hall() then return end
    if allowed() then
      return talk(o, "Inspector", "Town hall. Your permit for the table, please.", {{id = "show", text = "Here it is"}, {id = "joke", text = "Would you like " .. o.goods.one .. "?"}}, function(id)
        E.say(id == "joke" and "not on duty, they say, and smile" or "all in order until " .. (permit - S.day() == 0 and "tonight" or "in " .. (permit - S.day()) .. " days"))
      end)
    end
    talk(o, "Inspector", "Town hall. A table on the pavement needs a permit. Where is yours?", {
      {id = "pay", text = "I have none. I pay the fine", right = money(S.cost(FINE))}, {id = "bribe", text = "Perhaps we can settle it here", right = money(S.cost(BRIBE))}, {id = "run", text = "Pack up and go"}}, function(id)
      local fine = S.cost(FINE)
      if id == "bribe" then
        if math.random(100) <= 50 and vh.cash_take(S.cost(BRIBE), "Street stall") then
          vh.emit("expense", {from = "business", what = "an envelope for the inspector", sum = S.cost(BRIBE), kind = "dark", t = S.minute()})
          S.deed("bribe", {points = -2, seen = "nobody"})
          return E.say("they look the other way, for today")
        end
        fine = fine + S.cost(FINE) // 2
      elseif id == "run" and math.random(100) <= 55 then
        my.left[o.goods.id], o.left = nil, 0      -- the goods stay where they are
        return close("you are gone, the goods are not")
      end
      L.send{id = "stall:" .. S.day(), sender = "Town hall", subject = "A stall without a permit", text = "You had a table on the pavement in " .. S.area(o.at) .. " without a permit. The fine is " .. money(fine) .. ". A permit costs less: you get it at the town hall, or by phone."}
      -- The game may refuse a booking for a few seconds after the last one: then it is a bill, not a fine nobody paid
      if (vh.cash() or 0) >= fine and vh.cash_take(fine, "A fine for the stall") then vh.emit("expense", {from = "business", what = "a fine for the stall", sum = fine, kind = "law", t = S.minute()})
      else E.bill({from = "Town hall", what = "a stall without a permit", amount = fine, kind = "fine", t = S.minute()}) end
      close("the stall is closed, " .. money(fine))
    end)
  end
  local function comes(o)                         -- somebody to look at, when a place out of sight is near; else only the voice
    if not E.cfg().people or S.room() < 2 or not vh.has("spawn_ped") then return end
    local a = o.way + math.pi + (math.random() - 0.5)      -- behind your back, and then round the table
    local at = {x = o.at.x - math.sin(a) * 7, y = o.at.y + math.cos(a) * 7, z = o.at.z}
    if S.seen(at) then return end
    local look = S.passer(110)
    if not look then return end
    local q = S.person{model = look, at = at, heading = a + math.pi, name = "Customer", stay = 40000, gone = function(_, q) if o.q == q then o.q = nil end end}
    if not q then return end
    o.q = q
    vh.native("TASK::TASK_GO_TO_COORD_ANY_MEANS", q.ped, {x = o.front.x - math.sin(o.way) * 0.9, y = o.front.y + math.cos(o.way) * 0.9, z = o.at.z}, 1.0, nil, false, 0, -1.0)
  end
  function T.tick(now)                            -- once a second
    local o = open
    if not o then return end
    local me = S.me()
    if not S.free() then return close("not now, the stall is packed up") end
    if S.far(S.pos(me), o.at) > FAR then return close("you walked away, the stall is packed up") end
    if o.left <= 0 then return close("sold out") end
    if E.A and E.A.shut() then return close("the storm is here, the stall is packed up") end
    if S.hour() >= TO or S.hour() < FROM then return close("it is late, the stall is packed up") end
    if today().met >= DAY and not o.panel then return close("that was the last one for today") end
    vh.task_line("stall", {left = "Street stall", mid = o.panel and "A customer" or rain() and "It rains, few people stop" or "Somebody will stop", right = o.left .. " left, " .. money(o.taken), progress = o.met / DAY})
    if o.panel then return end
    if now >= o.next - 4000 and not o.asked then o.asked = true vh.after(0, function() if open == o then comes(o) end end) end
    if now >= o.next then
      o.asked = nil
      if o.look and o.met >= o.look then inspector(o) else customer(o) end
    end
  end
  function T.stop() if open then local o = open open = nil if o.panel then vh.note_close(o.panel) end if o.set then S.strike(o.set) end my.left[o.goods.id] = o.left > 0 and o.left or nil save() vh.task_line("stall") end end
  vh.on("player_spawned", function() if open then close("the stall is gone") end ask() end)

  -- ---------------------------------------------------------------- the page and the phone
  function T.status()
    return not hall() and "nobody asks for one" or not permit and "none" or permit < S.day() and "run out" or permit == S.day() and "until tonight" or "for " .. permit - S.day() + 1 .. " days"
  end
  function T.build(page)
    page:section("Street stall")
    local names = {}
    for i, g in ipairs(GOODS) do names[i] = g.name end
    page:choice("Goods", names, choice, function(i) choice = i end)
    page:status("Permit", T.status)
    page:status("At the stall today", function() return today().met .. " of " .. DAY .. " customers" end)
    page:action("Put up the stall here", function() T.start() end)
    page:help("In testing. On foot, from 8 to 20 o'clock. You pay the goods, then people stop and name a price. The permit comes from the town hall, seven days.")
    page:action("Pack it up", function() if open then close() else E.say("no stall stands") end end)
  end
  function T.contacts(list)
    if not open and not (hall() and allowed()) then return end      -- with a permit in your pocket, or while it stands
    local why = T.why()
    list[#list + 1] = {id = "stall", name = "Street stall", sub = "Permit: " .. T.status(), acts = {
      open and {act = "stall pack", text = "Pack it up"} or {act = "stall up", text = "Put it up where I stand", right = GOODS[choice].name, why = why}}}
  end
  function T.call(id, act)
    if id ~= "stall" then return false end
    if act == "stall pack" then close() elseif act == "stall up" then T.start() end
    return true
  end
  return T
end

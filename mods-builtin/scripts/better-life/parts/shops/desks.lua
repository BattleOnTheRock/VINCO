-- Desks: the pawn shop, the hotel and the hire cars.
--   pawn      buys out of your bag, or keeps a thing for five days against a loan. What looks stolen brings less, and a question
--   jewel     the jeweller: only valuables and finds, at a better price, and nothing that looks stolen
--   fence     in an empty shop, at night: takes what looks stolen without a question, and pays little
--   flat      a motel room or a holiday flat: the same as the hotel, but you stand in it
--   hotel     a room for one to seven nights: sleep in it ("slept"), a shower ("washed"), breakfast in the morning ("fed")
--   rental    a car for some days with a deposit (cars.txt). Damage and late days come off it. free.lua and stand.lua find its place
return function(vh, H)
  local D = {}
  local my, S, cfg, T, P, G = H.my, H.S, H.cfg, H.till, H.people, H.goods
  local function n(...) return H.n(...) end
  my.no = math.floor(tonumber(my.no) or 0)
  local function number() my.no = my.no + 1 return my.no end

  -- ---------------------------------------------------------------- the pawn shop
  local GROUPS = {{"valuables", 160}, {"loot", 90, true}, {"finds", 110}, {"cards", 40}, {"films", 30}, {"reading", 12}}      -- what we think one is worth; true: looks stolen
  local A_DAY, BACK = 6, 1.15                      -- things a day; what it costs to get a pledge back
  local function keepDays() return math.max(3, math.min(14, math.floor(tonumber(cfg.keep) or 5))) end      -- days a pledge is kept: a setting, 5 as before. One that is kept already keeps its day
  my.pledges = type(my.pledges) == "table" and my.pledges or {}      -- {no, hash, name, sum, till, key}
  local pawn, selling = H.BY.pawn, false
  local function sold() local d = my.pawned return d and d.day == S.day() and d.n or 0 end
  local TERMS = {pawn = {share = 0.45, hot = 0.6}, jewel = {share = 0.6, only = {valuables = true, finds = true}}, fence = {share = 0.3, hot = 1, silent = true}}      -- what of its worth they pay; for what looks stolen
  local function terms(v) return TERMS[v.k.id] or TERMS.pawn end
  function D.bag(v)                                -- what they would take, looked up every four seconds at most
    if v.bag and H.fresh(v.bagAt, 4000) then return v.bag end
    v.bag, v.bagAt = {}, vh.ticks()
    local inv = vh.has("goods") and G.bagOf()
    if not inv then return v.bag end
    for _, g in ipairs(GROUPS) do
      for _, i in ipairs((not terms(v).only or terms(v).only[g[1]]) and vh.goods(g[1]) or {}) do
        if #v.bag >= 30 then return v.bag end
        local sheet = g[1] == "reading" and G.rules.only["books reading"]      -- papers of the story stay with you: notes, clues, safe codes
        local c = (not sheet or sheet[i.hash]) and G.count(inv, i.hash) or 0
        if c > 0 then v.bag[#v.bag + 1] = {hash = i.hash, name = i.name, n = c, worth = g[2] * (0.6 + i.hash % 81 / 100), hot = g[3]} end
      end
    end
    return v.bag
  end
  local function share(v)                          -- what of its worth they pay
    local m = cfg.moods and P.of(v.place) or nil
    return terms(v).share + (m and (m.like - 40) / 400 or 0) - (m and m.angry > 0 and 0.1 or 0)
  end
  function D.offer(v, t) return math.max(1, math.floor(t.worth * share(v) * (t.hot and terms(v).hot or 1) + 0.5)) end
  local function handOver(v, t, done)              -- out of the bag, and only when it is really gone is anything paid
    local why = selling and "One moment" or sold() >= A_DAY and "Enough for today" or H.inMission() and "Not in a mission" or nil
    if why then return H.tell(why, "bad") end
    local inv = G.bagOf()
    local before = inv and G.count(inv, t.hash) or 0
    if before < 1 then v.bag = nil; return H.tell("It is not in your bag any more", "bad") end
    local ok, no = vh.take_item(t.hash, 1)
    if not ok then return H.tell("That stays with you: " .. tostring(no), "bad") end
    selling = true
    local tries = 0
    local function look()
      tries = tries + 1
      local now = G.bagOf() == inv and G.count(inv, t.hash) or before
      if now >= before and tries < 6 then return vh.after(1500, look) end
      selling, v.bag = false, nil
      H.log("pawn: %s, %d before, %d now", t.name, before, now)
      if now >= before then return H.tell("It did not come out of your bag, so nothing is paid", "bad") end
      my.pawned = {day = S.day(), n = sold() + 1}
      done()
      H.save()
      H.refresh()
    end
    vh.after(1500, look)
  end
  local function reported(v, t)                    -- a hot thing, and what you said about it
    if not cfg.suspicion or not t.hot or terms(v).silent then return end
    local m = P.of(v.place)
    if P.regular(m) then return end                -- they look the other way
    if v.story == "lie" and H.mix(v.place.key, S.day(), t.name) % 3 > 0 or v.story == "true" then return end
    vh.emit("offence", {id = H.ID .. ":" .. S.minute() .. ":" .. my.no, from = H.ID, what = "selling something stolen", grade = 1, seen = "witness", evidence = 40, who = v.who, fine = 200, area = S.area(), day = S.day()})
    S.deed("fence", {points = -2, seen = "witness", who = v.who})
    vh.note{kind = "info", title = v.place.name, text = v.who .. " wrote your name into the book, and the thing beside it. The police read that book"}
  end
  function D.sell(v, t)
    local sum = D.offer(v, t)
    handOver(v, t, function()
      number()
      T.give(sum, {what = t.name .. ", sold", kind = t.hot and "dirty" or "sale"})
      reported(v, t)
      P.bought(v, 5)
      H.tell("Here you are, " .. H.money(sum))
    end)
  end
  function D.pledge(v, t)
    local sum = math.max(1, math.floor(D.offer(v, t) * 0.8 + 0.5))
    handOver(v, t, function()
      local e = {no = number(), hash = t.hash, name = t.name, sum = sum, till = S.day() + keepDays(), key = v.place.key}
      my.pledges[#my.pledges + 1] = e
      T.give(sum, {what = "Loan on: " .. t.name, free = true})
      H.receipts.sold("pledge", sum, t.name, {no = e.no}, "pledge-" .. e.no)
      S.date("pledge-" .. e.no, "Last day to fetch your " .. t.name .. " at " .. v.place.name, e.till, 10, v.place)
      H.tell("I keep it for " .. keepDays() .. " days. After that it goes into the window")
    end)
  end
  function D.dropPledge(no) for i, e in ipairs(my.pledges) do if e.no == no then table.remove(my.pledges, i); H.save() return true end end return true end
  function D.fetch(v, e)
    if v.paying then return end
    v.paying = true
    local sum = math.floor(e.sum * BACK + 0.5)
    local why = T.pay{sum = sum, what = "Fetched: " .. e.name, how = v.how, free = true, done = function(ok, no)
      v.paying = nil
      if not ok then return P.broke(v, no) end
      local got, not_ = vh.give_item(e.hash, 1)
      if not got then H.log("pledge not given: %s", tostring(not_)); T.back(sum, "Not handed over: " .. e.name) return H.tell("I can't find it right now. Your money is back, it stays here for you", "bad") end
      D.dropPledge(e.no)
      S.undate("pledge-" .. e.no)
      H.tell("There it is. Not a scratch")
      local n = H.goods.count(H.goods.bagOf(), e.hash)      -- the game puts it into the bag a moment later
      return n and {items = {{hash = e.hash, n = 1, count = n + 1, price = sum}}} or nil
    end}
    if why then v.paying = nil; P.broke(v, why) end
  end
  function pawn.enter(v) v.bag, v.story = nil, nil end
  function pawn.view(v, path)
    local at = math.tointeger(tonumber(path:match("^t(%d+)$") or ""))
    local bag = D.bag(v)
    if at then
      local t
      for _, x in ipairs(bag) do if x.hash == at then t = x end end
      if not t then return {title = v.place.name, {kind = "text", text = "It is not in your bag any more."}} end
      local p = {title = t.name, {kind = "head", text = t.name, right = H.money(D.offer(v, t)), sub = t.hot and "This looks like it belonged to somebody" or "You have " .. t.n}}
      if t.hot and cfg.suspicion and not terms(v).silent and not v.story then
        p[#p + 1] = {kind = "text", text = "Where did you get that?"}
        p[#p + 1] = {kind = "button", text = "From my aunt", sub = "A story. Some believe it", on = function() v.story = "lie"; H.tell("Your aunt. Sure") end}
        p[#p + 1] = {kind = "button", text = "I found it", sub = "The truth, more or less. It costs you some of the price", on = function() v.story = "true"; H.tell("At least you are honest. Then it is worth less to me") end}
        p[#p + 1] = {kind = "button", text = "That is my business", on = function() v.story = "none"; H.tell("Fine. Then I write it into my book") end}
        return p
      end
      local why = sold() >= A_DAY and "Enough for today" or selling and "One moment" or nil
      p[#p + 1] = {kind = "button", text = "Sell it", right = H.money(D.offer(v, t)), why = why, on = function() D.sell(v, t) end}
      if not t.hot and v.k == pawn then p[#p + 1] = {kind = "button", text = keepDays() == 5 and "Pawn it for five days" or "Pawn it for " .. keepDays() .. " days", sub = "You get it back for 15 % more", right = H.money(D.offer(v, t) * 0.8), why = why or #my.pledges >= 6 and "Six things at a time" or nil, on = function() D.pledge(v, t) end} end
      return p
    end
    local p = {title = v.place.name, {kind = "head", text = "What have you got?", sub = string.format("They buy %d more things today", math.max(0, A_DAY - sold()))}}
    for _, e in ipairs(my.pledges) do
      if e.key == v.place.key then p[#p + 1] = {kind = "button", text = "Fetch: " .. e.name, sub = "They keep it for " .. math.max(0, e.till - S.day()) .. " more days", right = H.money(e.sum * BACK), why = T.why(math.floor(e.sum * BACK + 0.5), v.how), on = function() D.fetch(v, e) end} end
    end
    p[#p + 1] = {kind = "section", text = "In your bag"}
    for _, t in ipairs(bag) do p[#p + 1] = {text = t.name, picture = t.hash, sub = t.n > 1 and "You have " .. t.n or nil, right = H.money(D.offer(v, t)), tag = t.hot and "Hm" or nil, open = "t" .. t.hash} end
    if #bag == 0 then p[#p + 1] = {kind = "text", text = v.k.id == "jewel" and "Nothing they would buy. They take jewellery and finds, with a clean story." or "Nothing they would buy. They take jewellery, finds, cards, films and old papers."} end
    p[#p + 1] = T.ways(v)
    p[#p + 1] = P.talkRow(v)
    return p
  end
  H.BY.jewel.view, H.BY.jewel.enter = pawn.view, pawn.enter
  H.BY.fence.view, H.BY.fence.enter = pawn.view, function(v) pawn.enter(v); v.says = "No names. Put it on the table." end
  local function pledges()                         -- what was not fetched in time is theirs
    for i = #my.pledges, 1, -1 do
      local e = my.pledges[i]
      if S.day() > e.till then table.remove(my.pledges, i); H.save(); H.say(e.name .. " was not fetched in time and is in the window now") end
    end
  end

  -- ---------------------------------------------------------------- the hotel
  local hotel, sleeping = H.BY.hotel, false
  local FLAT = {{id = "room", name = "The room", factor = 1, good = 1}}      -- you stand in it: there is only this one
  local ROOMS = {{id = "small", name = "Small room", factor = 1, good = 0.85}, {id = "room", name = "Room with a view", factor = 1.7, good = 1}, {id = "suite", name = "Suite", factor = 4, good = 1.1}}
  local function cheap(place) local s = place.name:lower() return s:find("motel") or s:find("inn") or s:find("guest") end
  function D.night(place, r) return G.price((cheap(place) and 45 or 90) * (0.8 + H.mix(place.key, "stars") % 60 / 100) * r.factor, "hotel", place) end
  local function mine(place) return my.room and my.room.key == place.key and my.room or nil end
  function D.book(v, r, nights)
    if v.paying then return end
    v.paying = true
    local sum = math.floor(D.night(v.place, r) * nights * P.factor(v) + 0.5)
    local why = T.pay{sum = sum, what = v.place.name, kind = "home", how = v.how, done = function(ok, no)
      v.paying = nil
      if not ok then return P.broke(v, no) end
      my.room = {no = number(), key = v.place.key, name = v.place.name, kind = r.id, good = r.good, till = S.day() + nights, x = v.place.x, y = v.place.y, fed = S.day()}
      H.save()
      H.receipts.bought("room", sum, "A room at " .. v.place.name, {no = my.room.no})
      v.receipt = {title = v.place.name, lines = {{text = r.name, sub = nights .. (nights == 1 and " night" or " nights"), right = H.money(sum)}}, total = H.money(sum)}
      P.bought(v, sum)
      H.tell("Your key. Breakfast is from six to ten")
    end}
    if why then v.paying = nil; return P.broke(v, why) end
    if v.paying then H.tell("The card is being checked ...") end
  end
  local function clock() return S.hour() * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0) end
  function D.sleep(v, hours)
    local room = mine(v.place)
    if sleeping or not room then return end
    local me = S.me()
    if not S.free() then return H.tell("Not now", "bad") end
    sleeping = true
    H.leave()
    vh.emit("going_home", {from = H.ID, how = "sleep"})      -- whoever is with you says good night first
    vh.after(300, function()
      vh.dim(1, 1500, "Sleeping at " .. room.name .. " ...")
      vh.wait(2500)
      if S.me() ~= me or not S.alive(me) or H.inMission() then vh.dim(0, 500); sleeping = false return end
      local minutes = hours * 60
      local want = (clock() + minutes) % 1440
      n("CLOCK::ADD_TO_CLOCK_TIME", hours, 0, 0)
      vh.wait(200)
      local off = (clock() - want) % 1440
      if off > 3 and off < 1437 then n("CLOCK::SET_CLOCK_TIME", want // 60, want % 60, 0, false) end
      vh.emit("slept", {from = H.ID, hours = hours * room.good, good = room.good, place = "bed"})
      H.log("slept %d hours at %s", hours, room.name)
      vh.wait(1000)
      vh.dim(0, 1500)
      sleeping = false
    end)
  end
  function hotel.view(v, path)
    local room = mine(v.place)
    local p = {title = v.place.name}
    if room then
      local left = room.till - S.day()
      p[1] = {kind = "head", text = "Your room", sub = left <= 0 and "Until noon today" or left == 1 and "One more night" or left .. " more nights"}
      local hours = (7 - S.hour()) % 24
      if S.hour() >= 20 or S.hour() < 4 then p[#p + 1] = {kind = "button", text = "Sleep until the morning", right = hours .. " h", why = sleeping and "One moment" or nil, on = function() D.sleep(v, math.max(3, hours)) end} end
      p[#p + 1] = {kind = "button", text = "Lie down for a while", right = "3 h", on = function() D.sleep(v, 3) end}
      p[#p + 1] = {kind = "button", text = "Have a shower", on = function() vh.emit("washed", {from = H.ID}); H.tell("Clean towels are in the room") end}
      local early = S.hour() >= 6 and S.hour() < 10
      p[#p + 1] = {kind = "button", text = "Breakfast", sub = "Part of the room", why = room.fed == S.day() and "You had yours already" or not early and "From six to ten in the morning" or nil, on = function()
        room.fed = S.day()
        H.save()
        vh.emit("fed", {food = 0.5, drink = 0.4, kind = "meal", what = "breakfast at the hotel"})
        H.tell("Coffee is on the table, help yourself")
      end}
      p[#p + 1] = {kind = "button", text = "Give the key back", danger = true, confirm = "Give the room back? The rest is not paid back.", on = function() my.room = nil; H.save(); H.tell("Have a good trip") end}
    elseif my.room then p[1] = {kind = "text", text = "You have a room at " .. my.room.name .. ". Give the key back there first."}
    else
      v.nights = v.nights or 1
      p[1] = {kind = "head", text = "A room?", sub = (tonumber(P.body().drunk) or 0) > 0.4 and "Quietly up the stairs, please" or "Breakfast is part of it"}
      p[2] = {kind = "step", text = "Nights", right = tostring(v.nights), on = function(d) v.nights = H.clamp(v.nights + (d or 1), 1, 7); H.refresh() end}
      local full = cfg.soldout and H.mix(v.place.key, S.day(), "full") % 14 == 0 and not P.regular(P.of(v.place))
      for i, r in ipairs(v.k == hotel and ROOMS or FLAT) do
        if not (i == 3 and cheap(v.place)) then
          local sum = math.floor(D.night(v.place, r) * v.nights * P.factor(v) + 0.5)
          p[#p + 1] = {kind = "button", text = r.name, sub = H.money(D.night(v.place, r)) .. " a night", right = H.money(sum), why = full and i < 3 and "Taken tonight" or T.why(sum, v.how), on = function() D.book(v, r, v.nights) end}
        end
      end
      p[#p + 1] = T.ways(v)
    end
    if v.k.staff ~= false then p[#p + 1] = P.talkRow(v) end
    return p
  end
  H.BY.flat.view = hotel.view
  local function roomTick()
    local r = my.room
    if r and (S.day() > r.till or S.day() == r.till and S.hour() >= 12) and not sleeping then my.room = nil; H.save(); H.say("your time at " .. r.name .. " is over. The key was picked up") end
  end

  -- ---------------------------------------------------------------- hire cars
  local rental = H.BY.rental
  local free = load(vh.read_file("free.lua"), "=free")()(vh, S)
  local stand = load(vh.read_file("stand.lua"), "=stand")()(vh, S, function(t) H.log("%s", t) end)
  local CARS = {}
  for line in (vh.read_file("cars.txt") or ""):gmatch("[^\r\n]+") do
    local model, name, day, deposit, sub = line:match("^([%w_]+) | (.-) | (%d+) | (%d+) | (.+)$")
    if model then CARS[#CARS + 1] = {model = model, name = name, day = tonumber(day), deposit = tonumber(deposit), sub = sub} end
  end
  D.cars = CARS
  local papers, papersAt = {}, -1e9
  vh.on("licence", function(_, v) if type(v) == "table" then papers, papersAt = v, vh.ticks() end end)
  local entity, making, mark, awayAt               -- the car itself; my.rent = {no, model, name, day, deposit, due, key, place, x, y, body, at, who}
  local function part(v) return H.clamp(tonumber(v) or 1, 0, 1) end
  local function health(e) return part(n("VEHICLE::GET_VEHICLE_BODY_HEALTH", e)) * 0.6 + part(n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", e)) * 0.4 end
  local function unmark() if mark then vh.marker_remove(mark); mark = nil end end
  local function letGo(delete)
    unmark()
    local e = entity
    entity = nil
    if not S.there(e) then return end
    if delete and S.car(S.me()) ~= e then vh.delete(e) else vh.release(e) end
  end
  function D.rentText()
    local r = my.rent
    if not r then return "none" end
    local left = r.due - S.day()
    return r.name .. (left > 0 and ", " .. left .. (left == 1 and " more day" or " more days") or left == 0 and ", back today" or ", " .. -left .. " days late")
  end
  function D.rentWhy(c, days, v)
    if my.rent then return "You have a car of ours already" end
    if making then return "One moment" end
    if not vh.has("spawn_vehicle") then return "This version of VINCO cannot bring a car" end
    if cfg.paper then
      local card = H.fresh(papersAt, 30000) and type(papers.kinds) == "table" and papers.kinds.car or nil
      if card and card ~= "valid" then return card == "suspended" and "Your licence is suspended. We can't give you a car" or "Without a licence we can't give you a car. The driving school helps" end
    end
    if P.of(v.place).lost and S.day() < P.of(v.place).lost then return "You did not bring the last one back. Ask again in " .. P.of(v.place).lost - S.day() .. " days" end
    return T.why(c.day * days + c.deposit, v.how)
  end
  local function price(c, v) return G.price(c.day, "rental", v.place) end
  function D.rent(v, c, days)
    local why = D.rentWhy(c, days, v)
    if why then return P.broke(v, why) end
    if v.paying then return end
    v.paying = true
    local fee = math.floor(price(c, v) * days * P.factor(v) + 0.5)
    why = T.pay{sum = fee, what = v.place.name, kind = "car", how = v.how, done = function(ok, no)
      if not ok then v.paying = nil; return P.broke(v, no) end
      -- the deposit is money you get back: no shopping, so it is taken by itself
      local no2 = T.pay{sum = c.deposit, what = "Deposit for the hire car", how = v.how, free = true, done = function(ok2, no3)
        v.paying = nil
        if not ok2 then T.back(fee, "Hire car, not handed over"); return P.broke(v, no3) end
        making = {c = c, fee = fee}
        H.tell("It is being brought round. Wait at the road")
        vh.after(500, function() D.bring(v.place, c, days, fee) end)
      end}
      if no2 then v.paying = nil; T.back(fee, "Hire car, not handed over"); P.broke(v, no2) end
    end}
    if why then v.paying = nil; return P.broke(v, why) end
    if v.paying then H.tell("The card is being checked ...") end
  end
  function D.bring(place, c, days, fee)
    local this = making                            -- another one, or none: switched off while the car was on its way, the money is back already
    local function never(why)
      if making ~= this then return end
      making = nil
      H.log("no hire car: %s", why)
      T.back(fee + c.deposit, "Hire car, not handed over")
      H.tell("There is no room for the car out there. All of your money is back", "bad")
    end
    local me = S.me()
    if not me or H.inMission() then return never("not now") end
    local here = S.pos(me)
    local road, degrees = vh.road_near(here)
    if not road or S.far(road, here) > 120 then return never("no road near") end
    local r = math.rad(degrees or 0)
    local at, way, point = free.near(road, r, 5, 40)
    if not at then return never(tostring(point or way or "no place")) end
    local key = S.model(c.model)
    local e = key and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.5}, way)
    if not e or e == 0 then return never(c.model .. " could not be made") end
    if making ~= this then vh.delete(e) return end
    entity = e
    stand(e, point, way, function(ok)
      if making ~= this then return end
      making = nil
      if not ok or not S.there(e) then entity = nil; return never("the car is gone") end
      my.rent = {no = number(), model = c.model, name = c.name, day = c.day, deposit = c.deposit, due = S.day() + days, key = place.key, place = place.name, x = place.x, y = place.y, body = health(e), at = S.minute(), who = T.who()}      -- who: whose deposit it is
      H.save()
      unmark()
      mark = vh.marker_add_for(e, "friendly")
      if mark and vh.has("marker_name") then vh.marker_name(mark, "Your hire car") end
      S.date("rental", "Bring back the " .. c.name .. " to " .. place.name, my.rent.due, 18, place)
      H.log("hire car %s stands there", c.model)
      H.tell("The " .. c.name .. " stands at the road. Bring it back in one piece")
    end, free)
  end
  local function settle(kept, why)                 -- the deposit, less what was broken or late
    local r = my.rent
    my.rent, awayAt = nil, nil
    H.save()
    S.undate("rental")
    if r.at and S.minute() < r.at then               -- an older save: the money for it is still in there
      H.log("hire car gone: %s, hired %d minutes later than this save, nothing to give back", why, r.at - S.minute())
      return 0, true
    end
    local back = math.max(0, r.deposit - kept)
    if back > 0 then T.back(back, "Deposit for the hire car", r.who) end      -- to the one who paid it, whoever brings the car back (no who: a store from before 1.1, whoever is played)
    if kept > 0 then vh.emit("expense", {from = H.ID, what = "Damage to a hire car", sum = math.min(kept, r.deposit), kind = "car", free = true}) end
    H.log("hire car back: %s, %d dollars kept, %d back", why, kept, back)
    return back
  end
  function D.bill(r, e)                            -- dollars for damage, dollars for late days
    local lost = e and math.max(0, (r.body or 1) - health(e)) or 1
    return lost < 0.03 and 0 or math.floor(r.deposit * math.min(1, lost * 2.5) + 0.5), math.max(0, S.day() - r.due) * r.day * 2
  end
  function D.giveBack(v)
    local r = my.rent
    if not r then return end
    local e = S.there(entity) and entity or nil
    if not e or S.far(S.pos(e), v.place) > 60 then return H.tell("I don't see it. Bring it here", "bad") end
    local broken, late = D.bill(r, e)
    local back = settle(math.min(r.deposit, broken + late), "brought back")
    letGo(true)
    if broken == 0 and late == 0 then P.of(v.place).like = math.min(100, P.of(v.place).like + 5) end
    v.receipt = {title = v.place.name, lines = {{text = "Deposit", right = H.money(r.deposit)}, {text = "Damage", right = "-" .. H.money(broken)}, {text = "Late", right = "-" .. H.money(late)}}, total = H.money(back)}
    H.tell(broken + late == 0 and "Not a scratch. Come again" or "I see. That comes off your deposit")
  end
  local setAt                                     -- since when the clock stands before the hire, with the car still there
  local function rentTick(now)
    local r = my.rent
    if not r or making then return end
    if not S.there(entity) then                    -- after a load or a long way off: the firm fetched it, nobody is punished for that
      awayAt = awayAt or now
      if now - awayAt < 10000 then return end
      unmark()
      entity = nil
      local _, older = settle(0, "the car is not there any more")
      if older then return end                     -- in this save you never hired it
      return H.say("the hire car was picked up by the firm. Your deposit is back")
    end
    awayAt = nil
    -- A load takes the car away. So when it stands there and the clock is before the hire, somebody set the clock back (the menu can, and
    -- so does the time of the PC): the hire moves along, or the deposit would be lost as if an older save had been loaded.
    if r.at and S.minute() < r.at and n("DLC::GET_IS_LOADING_SCREEN_ACTIVE") ~= true then
      setAt = setAt or now
      if now - setAt >= 4000 then
        H.log("the clock was set back %d minutes past the hire: it moves along", r.at - S.minute())
        r.at, setAt = S.minute(), nil
        H.save()
      end
    else setAt = nil end
    if not S.alive(entity) or health(entity) <= 0.05 then
      letGo()
      settle(r.deposit, "wrecked")
      return vh.note{kind = "error", title = r.place, text = "The hire car is a wreck. They keep your deposit, and that settles it"}
    end
    if S.day() - r.due >= 3 and not H.inMission() then
      vh.emit("offence", {id = H.ID .. ":" .. S.minute(), from = H.ID, what = "not bringing back a hire car", grade = 1, seen = "witness", evidence = 60, who = r.place, fine = 300, area = S.area(), day = S.day()})
      local place = {key = r.key, name = r.place}
      P.of(place).lost = S.day() + 14
      P.wrong(place, 2, "a car that never came back")
      letGo()
      settle(r.deposit, "never brought back")
      vh.note{kind = "error", title = r.place, text = "Three days late: they have reported the car. The deposit is gone, and so is their patience"}
    end
  end
  function rental.enter() vh.emit("licence_ask", {from = H.ID}) end
  function rental.offer(s, inCar)
    local r = my.rent
    if inCar then return r and S.there(entity) and S.car(S.me()) == entity and r.key == s.key and "Give the car back" or nil end
    if cfg.hours and s.open == false and not r then return end
    return rental.ask
  end
  function rental.view(v)
    local p, r = {title = v.place.name}, my.rent
    if r then
      local e = S.there(entity) and entity or nil
      local broken, late = D.bill(r, e)
      p[1] = {kind = "head", text = r.name, sub = D.rentText(), right = "Deposit " .. H.money(r.deposit)}
      if e then p[2] = {kind = "bar", text = "Its state", value = health(e)} end
      p[#p + 1] = {text = "Damage", right = H.money(e and broken or 0)}
      p[#p + 1] = {text = "Late days", right = H.money(late)}
      p[#p + 1] = {kind = "button", text = "Give it back", why = r.key ~= v.place.key and "It belongs to " .. r.place or not e and "The car is not there" or S.far(S.pos(e), v.place) > 60 and "Bring the car here first" or nil, on = function() D.giveBack(v) end}
      p[#p + 1] = {kind = "button", text = "One day longer", right = H.money(r.day), why = T.why(r.day, v.how), on = function()
        local why = T.pay{sum = r.day, what = r.place, kind = "car", how = v.how, done = function(ok, no)
          if not ok then return P.broke(v, no) end
          r.due = r.due + 1
          H.save()
          S.date("rental", "Bring back the " .. r.name .. " to " .. r.place, r.due, 18, {x = r.x, y = r.y, z = v.place.z or 10})
          H.tell("One day more, fine")
        end}
        if why then P.broke(v, why) end
      end}
    else
      v.days = v.days or 1
      p[1] = {kind = "step", text = "Days", right = tostring(v.days), on = function(d) v.days = H.clamp(v.days + (d or 1), 1, 7); H.refresh() end}
      for _, c in ipairs(CARS) do
        local key = S.model(c.model)
        if key then
          local fee = math.floor(price(c, v) * v.days * P.factor(v) + 0.5)
          p[#p + 1] = {text = c.name, sub = c.sub .. ". Deposit " .. H.money(c.deposit), picture = key, price = fee, why = D.rentWhy(c, v.days, v), confirm = "Take the " .. c.name .. "? " .. H.money(fee) .. " and " .. H.money(c.deposit) .. " deposit.",
            on = function() D.rent(v, c, v.days) end}
        end
      end
      if #p == 1 then p[2] = {kind = "text", text = "All cars are out today."} end
    end
    p[#p + 1] = T.ways(v)
    p[#p + 1] = P.talkRow(v)
    return p
  end
  rental.stopped = function()                      -- off: the car stays with you, the deposit comes back
    if my.rent then settle(0, "the part was switched off") end
    local m = making
    making = nil
    if m then T.back(m.fee + m.c.deposit, "Hire car, not handed over") end      -- paid, and it does not stand there yet
    letGo(m ~= nil)
  end
  D.entity = function(e) if e ~= nil then entity = e or nil end return entity end
  hotel.stopped = function() if sleeping then vh.dim(0, 500); sleeping = false end end
  local slow = 0
  H.tick[#H.tick + 1] = function(now)
    if now < slow then return end
    slow = now + 2000
    if not S.me() then return end
    rentTick(now)
    roomTick()
    pledges()
  end
  return D
end

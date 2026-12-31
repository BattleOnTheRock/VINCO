-- Market apps, the app Gavel: an auction house for cars.
--   the lots      three to six each day of the game, one after the other, each with an end in minutes PLAYED
--   the bidders   three to six for each lot. What each would pay at the most is drawn when the lot is made and kept with it; it never
--                 changes, whatever you do. So the lot goes to whoever would pay the most, for one step more than the second would. How they
--                 bid (early, steady, late, in jumps) changes the way there, not the end
--   a word        they are people with names and tempers (faces.lua) who come again. One may be asked what a car is worth to them, be
--                 bluffed out of a lot, or leave it to you for a promise. Each once a lot; the promise is kept or remembered
--   your bid      one step, or an amount up to which the app bids for you. You pay when you win, once, and only then
--   the end       a bid in the last half minute gives everybody another half minute
--   selling       your own cars, with a reserve if you like; and once a day the car you sit in, as scrap and without papers

return function(vh, H)
  local G = {}
  local S, C, Y, B, F, money, add = H.S, H.cars, H.yard, H.book, H.faces, H.money, H.add
  local APP = "Gavel"
  local LAST, MORE = 30, 30                      -- a bid this late, and what it adds, in seconds
  local FEE = 0.05                               -- of a sale of yours
  local SHARE = {every = 20, pickup = 10, suv = 9, muscle = 16, classic = 20, sport = 11, super = 5, lux = 7, bike = 8, offroad = 4}
  local HABITS = {"early", "steady", "late", "jumps"}
  local state = vh.store.get("lots", {})         -- {day, list, scrap = the day a car without papers was taken, no = the last number}
  if type(state) ~= "table" or type(state.list) ~= "table" then state = {day = 0, list = {}, no = 100} end
  state.no, state.day = math.tointeger(state.no) or 100, tonumber(state.day) or 0
  local dirty, savedAt = false, 0

  local function save() vh.store.set("lots", state); dirty = false; savedAt = H.live() end
  local function note(text, kind) H.note(APP, text, kind) end
  local function stepOf(value) return value >= 400000 and 10000 or value >= 100000 and 2500 or value >= 40000 and 1000 or value >= 10000 and 500 or value >= 2000 and 100 or 25 end
  local function need(l) return l.high == 0 and l.start or l.high + l.step end      -- the least the next bid has to be
  G.need = need

  -- D: dice. LOW, HIGH: what the bidders would pay, as shares of what the car is worth.
  local function draw(d, value, count, low, high)
    local list, ids = {}, F.draw(d, count)
    for i = 1, count do list[i] = {who = ids[i], name = F.name(ids[i]), limit = math.floor(value * (low + d() * (high - low))), habit = HABITS[1 + math.floor(d() * #HABITS)], next = 0} end
    return list
  end
  local function number() state.no = (state.no or 100) + 1 return state.no end
  function G.make(d, car, ends)
    local value = C.value(car)
    return {no = number(), model = car.model, name = car.name, state = car.state, miles = car.miles, faults = {}, value = value, start = C.rounded(value * 0.35), step = stepOf(value), reserve = C.rounded(value * 0.78),
            high = 0, who = 0, bids = 0, ends = ends, bidders = draw(d, value, 3 + math.floor(d() * 4), 0.55, 1.08)}
  end
  function G.day(day)
    if state.day == day then return end
    state.day = day
    local open = 0
    for _, l in ipairs(state.list) do if not l.mine then open = open + 1 end end
    local d = H.dice(day * 6011 + 5)
    local at = H.live()
    for _ = 1, math.max(0, 3 + math.floor(d() * 4) - open) do
      local r = C.pick(d, SHARE)
      at = at + 420 + math.floor(d() * 600)      -- one after the other, 7 to 17 minutes apart
      state.list[#state.list + 1] = G.make(d, {model = r.model, name = r.name, state = 45 + math.floor(d() * 54), miles = 3000 + math.floor(d() * d() * 120) * 1000}, at)
    end
    save()
  end

  -- ---------------------------------------------------------------- bidding. who: 0 nobody, -1 you, else the number of a bidder
  local function bid(l, who, amount)
    l.high, l.who, l.bids = amount, who, l.bids + 1
    if l.ends - H.live() < LAST then l.ends = H.live() + MORE end
    dirty = true
  end
  local function want(l, i)                      -- the bid this bidder makes now, or nil: they stop at their limit
    local b, least = l.bidders[i], need(l)
    if l.who == i or b.out or b.limit < least then return end
    return b.habit == "jumps" and math.min(b.limit, least + l.step * 2) or least
  end
  local function answer(l)                       -- the app bids for you up to your amount
    if l.max and l.who ~= -1 and l.who ~= 0 then
      if l.max >= need(l) then bid(l, -1, need(l))
      else
        l.max = nil
        dirty = true
        if H.cfg.outbid then note("You were outbid: " .. l.name .. ", " .. money(l.high)) end
      end
    end
  end
  local function others(l, now)
    local left = l.ends - now
    for i, b in ipairs(l.bidders) do
      if now >= b.next and (b.habit ~= "late" or left <= 60) then
        local amount = want(l, i)
        if amount then
          bid(l, i, amount)
          b.next = now + (left <= 60 and 3 + math.random(0, 6) or b.habit == "early" and math.random(15, 40) or math.random(40, 110))
          return true
        end
      end
    end
  end
  local function last(l)                         -- the hammer is raised: is there anybody left who would go higher? Late ones speak up now
    for i in ipairs(l.bidders) do
      local amount = want(l, i)
      if amount then bid(l, i, amount); return true end
    end
  end
  local function mineHigh() local s = 0 for _, l in ipairs(state.list) do if l.who == -1 or l.max then s = s + math.max(l.max or 0, l.who == -1 and l.high or 0) end end return s end
  function G.offerBid(l, amount)                 -- you. Answers why not
    if l.mine then return "It is your own car" end
    if l.over or H.live() >= l.ends then return "It is over" end
    if H.closed() then return H.closed() end
    if amount < need(l) then return "The next bid is " .. money(need(l)) end
    if state.ban and S.day() <= state.ban then return "You did not pay the last time. Tomorrow again." end
    local before = math.max(l.max or 0, l.who == -1 and l.high or 0)
    if not B.funds(mineHigh() + B.promised("lot") - before + amount) then return "Not enough money for all your bids" end      -- what you won and have not paid yet counts too
    l.max, l.yours, l.by = amount, true, H.who()      -- whoever bids pays, also when the hammer falls while you are the other one
    for _, b in ipairs(l.bidders) do             -- a promise broken
      local m = b.who and F.of(b.who)
      if m and m.owe and m.owe ~= l.no then
        m.owe = nil
        F.trust(b.who, -4)
        b.limit = math.floor(math.max(b.limit, math.min(b.limit * 1.06, l.value * 1.12)))
        note(b.name .. ": So much for your word. The next one was mine.", "alarm")
      end
    end
    if l.who ~= -1 then bid(l, -1, need(l)) end
    save()
  end

  -- ---------------------------------------------------------------- a word with somebody in the room. Each answers why not
  function G.wordWhy(l, i, kind)
    local b = l.bidders[i]
    if not b or not b.who then return "Nobody knows who that is" end
    if l.over or H.live() >= l.ends then return "It is over" end
    if H.closed() then return H.closed() end
    if b.out then return "Has left this lot" end
    if b[kind] then return "You have tried that" end
    if kind == "asked" then return F.of(b.who).trust <= -3 and "Does not talk to you" or nil end
    if l.mine then return "Not for your own car" end
    if l.who == i then return "Leads: nobody walks away from that" end
    if kind == "bluffed" then return (l.bluffs or 0) >= 2 and "Nobody in the room listens to you any more" or nil end
    local m = F.of(b.who)
    if m.trust < 2 then return "You do not know each other well enough" end
    if m.owe then return "You owe a lot already" end
  end
  local function says(b, text) note(b.name .. ": " .. text) end
  function G.ask(l, i)                           -- what the car is worth to somebody. Some say less than they mean: you learn who
    local why, b = G.wordWhy(l, i, "asked"), l.bidders[i]
    if why then return why end
    local m, t = F.of(b.who), F.temper(b.who)
    b.asked = C.rounded(b.limit * t.tells)
    m.met = m.met + 1
    if m.met % 2 == 0 and m.trust < 3 then m.trust = m.trust + 1 end
    F.save()
    save()
    says(b, m.trust >= 2 and "For you? About " .. money(b.asked) .. ", then I am out." or "I would go to " .. money(b.asked) .. " or so.")
  end
  function G.odds(l, i)                          -- of a bluff
    local b = l.bidders[i]
    local m = F.of(b.who)
    local rich = B.funds(math.floor(l.value * 0.8)) and 0 or -0.25
    return H.clamp(F.temper(b.who).bluff + m.trust * 0.03 - m.cold * 0.2 + rich, 0.02, 0.8)
  end
  function G.bluff(l, i)                         -- "I go as high as it takes"
    local why, b = G.wordWhy(l, i, "bluffed"), l.bidders[i]
    if why then return why end
    local odds = G.odds(l, i)
    b.bluffed, l.bluffs = true, (l.bluffs or 0) + 1
    if math.random() < odds then
      b.out = true
      says(b, "Then it is yours, I have no time for this.")
    else
      local more = F.temper(b.who).more
      if more > 0 then b.limit = math.floor(math.max(b.limit, math.min(b.limit * (1 + more), l.value * 1.12))) end
      b.next = 0
      says(b, more > 0 and "Is that so? Now I want it even more." or "Then do it. I am listening.")
    end
    save()
  end
  function G.deal(l, i)                          -- this one for you, the next one for them
    local why, b = G.wordWhy(l, i, "dealt"), l.bidders[i]
    if why then return why end
    b.out, b.dealt = true, true
    F.of(b.who).owe = l.no
    F.save()
    save()
    says(b, "Fine, this one is yours. But you keep your hands off the next lot I sit in.")
  end
  local function after(l)                        -- what stays of a lot with those who sat in it
    if l.mine then return end
    for _, b in ipairs(l.bidders) do
      if b.who then
        local m = F.of(b.who)
        if m.owe and m.owe ~= l.no and not l.yours then m.owe = nil; F.trust(b.who, 1); says(b, "You kept your word. I like that.") end
        if b.bluffed and b.out then
          if l.who == -1 then m.cold = 0 else m.cold = math.min(3, m.cold + 1); F.trust(b.who, -1) end      -- big words and no car
        end
      end
    end
    F.save()
  end

  -- ---------------------------------------------------------------- the end of a lot
  B.DONE.lot = function(d)                       -- not booked: book.lua tries again by itself
    local car = Y.add(d.car)
    if not car then return end
    vh.note{kind = "receipt", title = APP, text = car.name, amount = "- " .. money(d.sum)}
    H.letter(APP, "Your lot: " .. car.name, "You won lot " .. d.no .. " for " .. money(d.sum) .. "." .. (d.second and " " .. d.second .. " would have gone as far as " .. money(d.far) .. "." or "") .. " It waits for you at the pick-up place of the auction. The app Forecourt says where, under My cars.", "forecourt", "m:" .. car.id)
  end
  B.FAIL.lot = function(d)
    state.ban = S.day()
    save()
    note(string.format("Lot %d", d.no) .. " was not paid and goes to somebody else. No bids until tomorrow.", "alarm")
  end
  local function hammer(l)
    l.over = true
    local most = l.who == -1 and l.max or l.who > 0 and l.bidders[l.who].limit or 0
    if l.high < (l.reserve or 0) and most >= l.reserve then l.high = l.reserve end      -- who would give the reserve gives it
    for i = #state.list, 1, -1 do if state.list[i] == l then table.remove(state.list, i) end end
    local sold = l.who ~= 0 and l.high >= (l.reserve or 0)
    after(l)
    state.past = state.past or {}
    table.insert(state.past, 1, {name = l.name, high = l.high, sold = sold, you = l.who == -1, by = l.who > 0 and l.bidders[l.who] and l.bidders[l.who].name or nil, mine = l.mine and true or nil})
    state.past[6] = nil
    save()
    if l.mine then
      local car = l.mine ~= true and Y.byId(l.mine) or nil
      if sold then
        local sum = math.floor(l.high * (1 - FEE))
        if car then Y.remove(car) end
        B.give(sum, {app = APP, who = l.seller, text = l.name .. " sold", kind = l.mine == true and "dirty" or "sale", sold = car and {kind = "sold", data = {car = car}, key = "car-" .. tostring(car.id)} or nil})
        note(l.name .. " sold for " .. money(l.high) .. ". You get " .. money(sum) .. ".")
      else
        if car then car.lot = nil Y.move(car, H.lost.pick("auction")) end
        note(l.name .. " did not reach your reserve" .. (car and ", it waits for you at the auction's pick-up place" or ""))
      end
    elseif l.who == -1 and sold then
      local car = {id = Y.newId(), model = l.model, name = l.name, state = l.state, miles = l.miles, faults = {}, paid = l.high, day = S.day(), pick = H.lost.pick("auction")}
      local second, far                          -- told when it is yours: so you learn who means what
      for _, b in ipairs(l.bidders) do if b.who and (not far or b.limit > far) then second, far = b.name, b.limit end end
      B.owe(l.high, {kind = "lot", who = l.by, no = l.no, second = second, far = far, text = "Auction: " .. l.name, car = car, till = H.live() + 600})
      note("Lot " .. l.no .. " is yours: " .. l.name .. " for " .. money(l.high))
    elseif l.who == -1 then note(l.name .. " was withdrawn: " .. money(l.high) .. " is below the reserve") end
  end
  function G.step(l, now)                        -- one second of a lot
    if now >= l.ends then
      if last(l) then return answer(l) end
      return hammer(l)
    end
    if others(l, now) then answer(l) end
  end
  function G.tick()
    local now = H.live()
    for i = #state.list, 1, -1 do local l = state.list[i]; if l then G.step(l, now) end end
    if dirty and now - savedAt >= 10 then save() end
    if vh.has("phone_badge") then
      local c = 0
      for _, l in ipairs(state.list) do if l.who == -1 or l.max then c = c + 1 end end
      if c ~= G.badge then G.badge = c; vh.phone_badge("gavel", c) end
    end
  end

  -- ---------------------------------------------------------------- selling
  local RESERVES = {{"No reserve", 0}, {"Half its worth", 0.5}, {"Two thirds of its worth", 0.66}}
  local reserve = 1
  local function put(car, value, mine, low, high)
    local d = H.dice(math.floor(vh.ticks()) + number() * 31)
    local l = {no = number(), model = car.model, name = car.name, state = car.state, miles = car.miles or 0, faults = {}, value = value, start = C.rounded(value * 0.25), step = stepOf(value), reserve = mine ~= true and RESERVES[reserve][2] > 0 and C.rounded(value * RESERVES[reserve][2]) or 0,
               high = 0, who = 0, bids = 0, ends = H.live() + 480, mine = mine, seller = H.who(), bidders = draw(d, value, 3 + math.floor(d() * 4), low, high)}
    state.list[#state.list + 1] = l
    save()
    return l
  end
  function G.offer(car)                          -- one of your cars. Answers why not
    if H.closed() then return H.closed() end
    if car.lot then return "It stands at the auction house" end
    if car.loan or car.lease then return "Pay it off first" end
    if car.held then return "It is part of a deal" end
    if car.wreck then return "Nobody bids for a wreck" end
    local why = Y.take(car)
    if why then return why end
    car.lot = true
    Y.save()
    put(car, C.worth(car), car.id, 0.5, 0.88).past = select(2, C.history(car.life))
    save()
    note(car.name .. " comes under the hammer in 8 min")
  end
  function G.withdraw(car)                       -- an older save: it is not yours any more
    for i = #state.list, 1, -1 do if state.list[i].mine == car.id then table.remove(state.list, i) end end
    save()
  end
  function G.scrapWhy()                          -- the car you sit in, when it is not one of yours
    if H.closed() then return H.closed() end
    local mine, v = Y.inside()
    if not v then return "Sit in the car first" end
    if mine and mine.kind == "view" then return "It is not yours" end
    if mine and not mine.car.hot then return "That one is yours: sell it with its papers" end
    if H.n("PLAYER::GET_PLAYER_WANTED_LEVEL", S.me()) ~= 0 then return "Not while the police are after you" end
    if state.scrap == S.day() or H.live() < (state.scrapLive or 0) then return "One a day, not more" end
  end
  function G.scrap()                             -- a car without papers brings what its parts are worth, never more than $2,500
    local why = G.scrapWhy()
    if why then return why end
    local mine, v = Y.inside()
    local key = vh.model_key(v)
    local name = tostring(key and vh.model_name(key) or "Car"):gsub(" %b()$", "")
    local r
    for _, c in ipairs(C.list) do if key and vh.find_model(c.model) == key then r = c end end
    local value = S.wage(H.clamp((r and r.price or 20000) * 0.05, 100, 2900))
    state.scrap, state.scrapLive = S.day(), H.live() + 2400      -- a day that was lived, 40 minutes of play: not one slept away
    pcall(H.n, "VEHICLE::SET_VEHICLE_ENGINE_ON", v, false, true, true)
    pcall(H.n, "VEHICLE::SET_VEHICLE_DOORS_LOCKED", v, 2)
    H.n("TASK::TASK_LEAVE_ANY_VEHICLE", S.me(), 0, 0)
    put({model = r and r.model or "", name = name, state = 50}, value, true, 0.4, 0.9)
    if mine then Y.remove(mine.car) end
    S.deed("theft", {points = -2, seen = "nobody"})
    note(name .. " is taken away. Without papers it goes as parts.")
  end

  -- ---------------------------------------------------------------- the app
  local function lot(no) for _, l in ipairs(state.list) do if l.no == no then return l end end end
  G.lot = lot
  local function status(l) return l.mine and "yours" or l.who == -1 and "you lead" or l.max and "you bid" or nil end
  local ahead = {}                               -- lot -> steps above the least, for "bid up to"
  local function press(why) if why then note(why, "error") end end
  local function pageBidder(l, i)
    local b = l and l.bidders[i]
    if not b or not b.who then return {title = APP, {kind = "text", text = "That lot is over."}} end
    local p = {title = b.name, {kind = "card", text = b.name, right = b.out and "out" or l.who == i and "leads" or "in the room", sub = l.name, fields = {{"Says", b.asked and "about " .. money(b.asked) or "not asked yet"}}}}
    add(p, {kind = "text", text = F.knows(b.who) .. "."})
    add(p, {kind = "button", text = "Ask what it is worth to them", why = G.wordWhy(l, i, "asked"), on = function() press(G.ask(l, i)) end})
    if not l.mine then
      add(p, {kind = "button", text = "Say you go as high as it takes", why = G.wordWhy(l, i, "bluffed"), on = function() press(G.bluff(l, i)) end})
      add(p, {kind = "button", text = "Leave me this one, the next is yours", why = G.wordWhy(l, i, "dealt"), on = function() press(G.deal(l, i)) end})
      add(p, {kind = "text", tone = "quiet", text = "A bluff can also make them angry, and they remember one with nothing behind it. A promise to stay out is broken by your next bid against them."})
    end
    return p
  end
  local function pageLot(l)
    if not l then return {title = APP, {kind = "text", text = "That lot is over."}} end
    local left, r = l.ends - H.live(), C.get(l.model)
    local p = {title = "Lot " .. l.no, {kind = "head", text = l.name, right = l.high > 0 and money(l.high) or "no bid yet", sub = left > 0 and H.time(left) .. string.format(" to go, %d bids", l.bids) or "going, going ..."}}
    add(p, {kind = "card", picture = l.model, text = r and r.class.name or "Car", right = C.stateText(l.state), sub = l.name, fields = {{"Worth about", money(l.value)}, {"Driven", H.miles(l.miles)}, {"Reserve", l.reserve == 0 and "none" or l.high >= l.reserve and "reached" or "not reached"},
      {"Highest bid", l.who == 0 and "nobody" or l.who == -1 and "you" or l.bidders[l.who] and l.bidders[l.who].name or "somebody"}}})
    if l.past then add(p, {kind = "text", tone = "quiet", text = "The bidders know what it went through: " .. l.past .. "."}) end
    local function room()
      add(p, {kind = "section", text = "In the room"})
      for i, b in ipairs(l.bidders) do
        if b.who then add(p, {text = b.name, sub = F.knows(b.who), right = b.out and "out" or l.who == i and "leads" or b.asked and "about " .. money(b.asked) or nil, open = "b:" .. l.no .. ":" .. i}) else add(p, {text = b.name}) end
      end
    end
    if l.mine then room() return p end
    if l.who == -1 then add(p, {kind = "text", tone = "good", text = "You lead." .. (l.max and " The app goes up to " .. money(l.max) .. " for you." or "")}) end
    local least = need(l)
    local up = least + l.step * (ahead[l.no] or 0)
    add(p, {kind = "button", text = "Bid " .. money(least), why = l.who == -1 and "You lead already" or nil, on = function() local why = G.offerBid(l, need(l)); if why then note(why, "error") end end})
    add(p, {kind = "step", text = "Go up to", right = money(up), on = function(by) ahead[l.no] = H.clamp((ahead[l.no] or 0) + (by == 0 and 1 or by), 0, 60) end})
    add(p, {kind = "button", text = "Bid for me up to " .. money(up), on = function() local why = G.offerBid(l, math.max(up, need(l))); if why then note(why, "error") end end})
    room()
    add(p, {kind = "text", tone = "quiet", text = "You pay when you win. What the others would give was fixed before the first bid. Only a word with them can change it."})
    return p
  end
  local function pageSell()
    local p = {title = "Sell a car", {kind = "step", text = "Reserve", right = RESERVES[reserve][1], on = function(by) reserve = (reserve - 1 + (by == 0 and 1 or by)) % #RESERVES + 1 end}}
    for _, c in ipairs(Y.cars) do
      local why = c.lot and "It stands here already" or c.hot and "It has no papers. Sit in it, and the app Gavel takes it as parts" or c.loan and "Pay it off first" or c.wreck and "Nobody bids for a wreck" or H.closed()
      local _, past = C.history(c.life)
      add(p, {text = c.name, sub = "worth about " .. money(C.worth(c)) .. (past and ". " .. past:sub(1, 1):upper() .. past:sub(2) or ""), why = why, confirm = "Send " .. c.name .. " to the auction? We keep 5 % of the price.", on = function() local no = G.offer(c); if no then note(no, "error") end end})
    end
    add(p, {kind = "section", text = "Without papers"})
    add(p, {text = "The car I sit in", sub = "As parts, up to $2,500, one a day", why = G.scrapWhy(), confirm = "Give this car away for parts?", danger = true, on = function() local no = G.scrap(); if no then note(no, "error") end end})
    return p
  end
  if vh.has("phone_app") then
    vh.phone_app{id = "gavel", name = APP, icon = "tax", colour = 0x8E5A2B, view = function(path)
      if path == "sell" then return pageSell() end
      local no = path:match("^l:(%d+)$")
      if no then return pageLot(lot(tonumber(no))) end
      local at, who = path:match("^b:(%d+):(%d+)$")
      if at then return pageBidder(lot(tonumber(at)), tonumber(who)) end
      local p = {title = APP, {kind = "head", text = "Lots", right = tostring(#state.list), sub = "They end one after the other"}}
      table.sort(state.list, function(a, b) return a.ends < b.ends or a.ends == b.ends and a.no < b.no end)
      for _, l in ipairs(state.list) do
        add(p, {text = l.name, sub = (l.high > 0 and money(l.high) or "from " .. money(l.start)) .. " · " .. H.time(l.ends - H.live()), right = status(l), tone = l.who == -1 and "good" or nil, open = "l:" .. l.no})
      end
      if #state.list == 0 then add(p, {kind = "text", text = "No lots any more today. New ones come tomorrow."}) end
      add(p, {text = "Sell a car", open = "sell"})
      if state.past and #state.past > 0 then
        add(p, {kind = "section", text = "Last lots"})
        for _, o in ipairs(state.past) do add(p, {text = o.name, sub = o.you and "yours" or o.mine and "sold by you" or o.sold and o.by and "went to " .. o.by or nil, right = o.sold and money(o.high) or "not sold", tone = "quiet"}) end
      end
      return p
    end}
  end
  function G.today() return #state.list > 0 and #state.list .. " lots" or nil end
  function G.line()
    if #state.list == 0 then return "no lots any more today" end
    local first = state.list[1]
    for _, l in ipairs(state.list) do if l.ends < first.ends then first = l end end
    return #state.list .. " lots, the next ends in " .. H.time(first.ends - H.live())
  end
  G.state = state
  return G
end

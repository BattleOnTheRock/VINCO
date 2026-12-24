-- Backroom, second file: the eight sellers as people. Loaded by main.lua, which gives it E: its own functions. Without it (an old
-- menu) the market is what it was: eight names with a percentage.
--   sellers    a field, a manner, and a history with you: good deals, bad ones, days late. It moves their trust by up to 15
--   haggling   three steps, each with its odds; how often depends on who sells
--   credit     15 % more, one real day of the game's clock (about two real hours) to pay it back; late: a quarter on top, twice
--   meeting    from the third good deal, at night, 15 % cheaper, and you see what you buy. A trap shows by small signs: turn back
--   wishes     some cars have to be whole, or come by night, or within minutes. A colour can't be asked for: the game gives it
--              only through addresses, which Lua can't read
--   the street where the police of the part Street life say a street has a bad name, somebody wants a tenth
--   loot       what a big job or the dog brings: one large thing and three small ones, sold at once for less or to a buyer for more
--   fence      off by default: takes doubles and valuables out of the bag for 30 to 60 % of what we think they are worth (the game
--              tells Lua no prices), and pays only when the game's own count went down
-- In testing: nobody has seen a meeting or the fence in the game yet. The log says what happened.

return function(vh, S, E)
  local M = {}
  local SELLERS, BY, say, tell, money, log = E.SELLERS, E.BY, E.say, E.tell, E.money, E.log
  local function my() return E.my() end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
  local function pick(t) return t[math.random(#t)] end
  local function tens(v) return math.max(10, math.floor(v / 10 + 0.5) * 10) end

  -- ---------------------------------------------------------------- who they are, in the order of SELLERS
  local WHO = {
    {field = "guns", tries = 2, about = "Old and polite, never in a hurry. Sells guns. You may ask twice for a better price.", chat = "In my day a deal was a handshake. Mind your fingers with that one."},
    {field = "aid", credit = 1, about = "Was a nurse for thirty years. Sells what a clinic would ask questions about. Gives credit after one good deal.", chat = "You look thin. Do you eat? Eat something."},
    {field = "tips", bold = 15, about = "Loves a haggle more than the money. Sells tips. Ask for too much, it is half the fun.", chat = "Nine lanterns, eight of them broken. Guess which one you got."},
    {field = "any", fixed = true, safe = true, about = "Says a price once and means it. No haggling. Has cheated hardly anybody.", chat = "Price is the price. You know that."},
    {field = "papers", nervous = true, about = "Prints papers in a cellar and is afraid of everything. Never comes in person, and is dearer when they watch you.", chat = "Did somebody follow you? Did they?"},
    {field = "cars", punctual = true, about = "Cars, and always on the minute. Being late counts twice with them, being on time as well.", chat = "You are on time. Good. Most people are not."},
    {field = "guns", greedy = true, about = "Two brothers and a cousin. Cheap guns, loud voices. Ask, they always come down a little.", chat = "Family price! For you! My cousin will be angry with me."},
    {field = "words", talks = true, about = "Knows everybody at headquarters and talks about it, so more people hear of you. Tells you when a place is watched.", chat = "You did not hear it from me, but they change shifts at two."},
  }
  local FIELD = {pistol = "guns", revolver = "guns", shotgun = "guns", smg = "guns", rifle = "guns", special = "guns", vest = "aid", aid = "aid",
                 licence = "papers", permit = "papers", points = "papers", word = "words", tip = "tips", car = "cars"}
  local FIELDS = {guns = "guns", aid = "armour and medicine", tips = "tips", any = "a bit of everything", papers = "papers", cars = "cars", words = "words in the right ear"}
  M.WHO = WHO
  local function hist(i)
    local m = my()
    m.people = m.people or {}
    local h = m.people["s" .. i]
    if not h then h = {deals = 0, bad = 0, late = 0}; m.people["s" .. i] = h end
    return h
  end
  M.hist = hist
  function M.friend(i)                             -- what is between you: -20 to 15
    local h, w = hist(i), WHO[i]
    return clamp(h.deals * (w.punctual and 3 or 2) - h.bad * 3 - h.late * (w.punctual and 10 or 5), -20, 15)
  end
  function M.bond(i)                               -- the same in words, and 1 to 5 for the panel
    local f, h = M.friend(i), hist(i)
    if f <= -8 then return "bad blood", 1 elseif f < 0 then return "careful with you", 2 elseif h.deals == 0 then return "a stranger", 3 elseif f < 6 then return "knows you", 3 elseif f < 12 then return "likes you", 4 end
    return "trusts you", 5
  end
  local function fits(i, id) return WHO[i].field == FIELD[id] or WHO[i].field == "any" end
  function M.offer(o, roll)                        -- a new day: who sells it, and what they think of you
    if o.id ~= "special" and roll(1, 100) <= 60 then      -- most things come from somebody who knows about them
      local who = {}
      for i in ipairs(WHO) do if fits(i, o.id) then who[#who + 1] = i end end
      local new = who[roll(1, #who)]
      o.trust, o.seller = o.trust + SELLERS[new][2] - SELLERS[o.seller][2], new
    end
    local w = WHO[o.seller]
    o.trust = clamp(o.trust + M.friend(o.seller) + (fits(o.seller, o.id) and 5 or 0), 30, w.safe and 97 or 95)
    if w.nervous and my().heat >= 25 then o.price = tens(o.price * 1.1) end
    if w.greedy then o.price = tens(o.price * 0.92) end
  end
  function M.over(j, how)                          -- a deal ended: "good", "cheat", "late", "trap"
    if not j.seller or j.kind == "order" and how ~= "good" and how ~= "late" then return end
    local h, w = hist(j.seller), WHO[j.seller]
    if how == "good" then
      h.deals, h.last = h.deals + 1, S.day()
      if w.talks then my().heat = math.min(100, my().heat + 3) end
    elseif how == "cheat" then h.bad = h.bad + 1
    elseif how == "late" then h.late = h.late + 1 end
    if j.credit and (how == "trap" or how == "off") then my().credit = nil; S.undate("credit") end      -- nothing came of it: nothing is owed
    if how == "trap" then
      S.deed("black_market", {points = -3, seen = "officer"})
      vh.emit("offence", {id = "backroom:" .. S.minute(), from = "backroom", what = "caught at a black market deal", grade = 2, seen = "officer", evidence = 60, fine = 400, area = S.area(), day = S.day()})
      S.news("Police sent a parcel, and somebody came for it", {kind = "crime"})
    end
  end

  -- ---------------------------------------------------------------- haggling
  local STEPS = {{10, 75}, {20, 48}, {30, 22}}     -- percent less, odds
  M.STEPS = STEPS
  function M.haggleWhy(o)
    local w = WHO[o.seller]
    if w.fixed then return "They say a price once" end
    if (o.hag or 0) >= (w.tries or 1) then return "You have asked already" end
  end
  function M.odds(o, i) return clamp(math.floor(STEPS[i][2] + M.friend(o.seller) * 1.5 + my().standing // 10 + (WHO[o.seller].bold or 0)), 5, 95) end
  function M.haggle(o, i)                          -- what they say to it
    if M.haggleWhy(o) or my().sold[o.id] then return "No." end
    o.hag = (o.hag or 0) + 1
    if math.random(100) <= M.odds(o, i) then
      o.price = tens(o.price * (1 - STEPS[i][1] / 100))
      o.said = pick({"All right. Because it is you.", "Fine. Don't tell anybody.", "You drive me into the poorhouse. Done."})
    elseif i == 3 and math.random(100) <= 40 then
      my().sold[o.id] = true
      o.said = "You want it for nothing? Then go and find it for nothing. Not today any more."
    else o.said = pick({"No. The price stays.", "I have others who ask.", "It costs what it costs."}) end
    log(string.format("haggle: %s, %d %%, %s, now %d", o.id, STEPS[i][1], my().sold[o.id] and "gone" or "asked", o.price))
    E.save()
    return o.said
  end

  -- ---------------------------------------------------------------- credit
  local MOST, MORE, LATER = 3000, 1.15, 1.25
  function M.creditSum(o) return tens(o.price * MORE) end
  function M.creditWhy(o)
    local need = WHO[o.seller].credit or 2
    if my().credit then return "Pay your debt first" end
    if hist(o.seller).deals < need or M.friend(o.seller) < 0 then return need == 1 and "After a good deal with them" or "After two good deals with them" end
    return M.creditSum(o) > MOST and "Not for that much" or nil
  end
  local function creditDate()
    local c = my() and my().credit
    if c then S.date("credit", "Pay " .. SELLERS[c.seller][1] .. " " .. money(c.sum), c.due // 1440, c.due // 60 % 24) end
  end
  vh.on("date_ask", creditDate)
  function M.lend(o)                               -- the deal is on: from now on you owe it
    my().credit = {sum = M.creditSum(o), seller = o.seller, id = o.id, due = S.minute() + 1440, late = 0}
    creditDate()
    log(string.format("credit: %d for %s, due at minute %d", my().credit.sum, o.id, my().credit.due))
  end
  function M.repay()
    local c = my() and my().credit
    if not c then return say("you owe nobody anything") end
    local ok, why = vh.cash_take(c.sum)
    if not ok then return say("not paid: " .. tostring(why)) end
    vh.emit("expense", {from = "backroom", what = "a debt, " .. SELLERS[c.seller][1], sum = c.sum})
    my().credit = nil
    S.undate("credit")
    local h = hist(c.seller)
    if c.late == 0 then h.deals = h.deals + 1; E.grow(2) end      -- in time: it counts like a deal
    log("credit: paid back, late " .. c.late)
    E.save()
    tell(SELLERS[c.seller][1], c.late == 0 and "All of it, and in time. I like that." or "At last. We don't talk about it again.")
  end
  local asking
  function M.debt()                                -- every two seconds: is it time?
    local c, now = my().credit, S.minute()
    if not c then return end
    if c.due - now > 2 * 1440 then c.due = now + 1440; E.save() end      -- an older save: the day begins again
    if c.late == 0 and not c.warned and c.due - now < 180 then
      c.warned = true
      E.save()
      return tell(SELLERS[c.seller][1], "I get " .. money(c.sum) .. " from you, in about fifteen minutes. In the app, under your debt.")
    end
    if now < c.due then return end
    if c.late < 2 then
      c.late, c.due, c.sum = c.late + 1, now + 1440, tens(c.sum * LATER)
      hist(c.seller).late = hist(c.seller).late + 1
      E.grow(-6)
      log("credit: late " .. c.late .. ", now " .. c.sum)
      creditDate()
      E.save()
      return tell(SELLERS[c.seller][1], "You are late. Now it is " .. money(c.sum) .. ". Until then I don't sell to you" .. (c.late == 2 and ", and nobody else gives you anything on credit." or "."))
    end
    if c.asked or asking or not S.mayCall() then return end
    asking = vh.call{name = SELLERS[c.seller][1], text = "You still owe me " .. money(c.sum) .. ". Do we end this now?", yes = "Pay now", no = "Not now", on_answer = function(id) asking = nil; if id == "yes" and my() and my().credit == c then M.repay() end end}
    if asking then c.asked = true; S.called(); E.save() end
  end
  function M.refuses(o) local c = my().credit return c and c.late > 0 and c.seller == o.seller and "Pay your debt first" or nil end

  -- ---------------------------------------------------------------- wishes for the car
  local WISH = {
    good = {pay = 1.25, text = "At least 80 % of it in one piece."},
    night = {pay = 1.2, text = "Only by night, between 21:00 and 05:00."},
    fast = {pay = 1.3, text = "They are in a hurry: you have a little more than half the time."},
  }
  M.WISH = WISH
  local function night() local h = S.hour() return h >= 21 or h < 5 end
  function M.wish(o, roll)
    local r = roll(1, 100)
    o.wish = r <= 25 and "good" or r <= 45 and "night" or r <= 65 and "fast" or nil
    if o.wish then o.pay = tens(o.pay * WISH[o.wish].pay) end
  end
  function M.wishText(o) return WISH[o.wish] and WISH[o.wish].text or nil end
  function M.wishWhy(o) return o.wish == "night" and not night() and "They take it between 21:00 and 05:00" or nil end
  function M.wishNo(o, state)                      -- it stands there: what is wrong with it
    if o.wish == "good" and state < 0.8 then return string.format("too battered: %d %% of it in one piece, they want 80", math.floor(state * 100)) end
    if o.wish == "night" and not night() then return "not by day. They take it between 21:00 and 05:00" end
  end

  -- ---------------------------------------------------------------- a meeting
  local BAD = {"Two cars with their engines on, and nobody gets out.", "They keep looking past you, at the same dark window.", "A radio crackles somewhere, and stops at once.",
               "A van without a name on it, the windows black.", "Their shoes are far too clean for this street.", "The street lamp above them has been switched off."}
  local CALM = {"They are alone, and a little bored.", "A car drives by and does not slow down.", "Somebody sings behind a window. Nobody cares about you.", "A cat sits on the wall and washes itself."}
  local ANY_LOOK = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_f_x_aa_genpop_casual_mixed_mid_00"}      -- when nobody walks by whose look would fit
  M.BAD, M.CALM = BAD, CALM
  function M.meetPrice(o) return tens(o.price * 0.85) end
  function M.meetWhy(o)
    if WHO[o.seller].nervous then return "They never come in person" end
    if hist(o.seller).deals < 3 then return "After three good deals with them" end
    if not night() then return "Only between 21:00 and 05:00" end
  end
  local function lineFor(j)
    local w, word = WHO[j.seller], M.bond(j.seller)
    return ({["trusts you"] = "There you are. I kept the good one for you.", ["likes you"] = "Good to see you again.", ["knows you"] = "You came. Quick, before somebody looks."})[word] or w.chat
  end
  local function talk(j, text)
    if E.job() ~= j or j.asking then return end
    if E.wanted() > 0 then return say("not with the police behind you") end
    local o, cash = j.offer, vh.cash() or 0
    j.asking = vh.talk{name = SELLERS[j.seller][1], ped = j.q and j.q.ped, level = select(2, M.bond(j.seller)), text = text or lineFor(j),
      options = {{id = "pay", text = "Take " .. BY[j.id].short, right = money(j.cost), why = cash < j.cost and "Not enough cash in your wallet" or nil},
                 {id = "less", text = "Ask for 10 % less", why = M.haggleWhy(o)},
                 {id = "chat", text = "How is business?", why = j.chatted and "You have asked already" or nil},
                 {id = "go", text = "Leave without it"}},
      on_answer = function(id)
        j.asking = nil
        if E.job() ~= j then return end
        if id == "pay" then
          local ok, why = vh.cash_take(j.cost)
          if not ok then return talk(j, "That is not enough. " .. tostring(why)) end
          vh.emit("expense", {from = "backroom", what = BY[j.id].name, sum = j.cost})
          j.price = j.cost
          my().sold[j.id] = true
          my().heat = math.min(100, my().heat + BY[j.id].heat)
          local i = j.seller
          vh.emit("known_add", {from = "backroom", who = "backroom:" .. i, name = SELLERS[i][1], model = hist(i).look, note = "Sells " .. FIELDS[WHO[i].field]})
          return E.outcome()
        elseif id == "less" then
          local said = M.haggle(o, 1)
          j.cost = M.meetPrice(o)
          return vh.after(200, function() talk(j, said) end)
        elseif id == "chat" then
          j.chatted = true
          return vh.after(200, function() talk(j, WHO[j.seller].chat) end)
        elseif id == "go" then return M.turnBack("nothing bought") end
      end}
    if not j.asking then say("not now, come back in a moment") end
  end
  M.talk = talk
  function M.turnBack(text)
    local j = E.job()
    if not j then return end
    E.endJob()
    log("meeting: turned back, trap " .. tostring(j.trap))
    E.say(text)
    if j.trap then
      if j.kind ~= "loot" then my().sold[j.id] = true end
      E.grow(3)
      tell(SELLERS[j.seller][1], "Good that you did not come closer. That was not me, somebody had my phone. Two officers sat in the car.")
    end
    E.save()
  end
  function M.tickMeet(j, d)
    if d < 110 and not j.asked and (d < 70 or not S.seen(j.at)) then
      j.asked = true
      vh.after(0, function()
        if E.job() ~= j then return end
        local h = hist(j.seller)
        local q, why = S.person{model = {h.look or "", ANY_LOOK[1]}, at = j.at, heading = j.heading or 0, pose = j.trap and "phone" or pick({"arms", "wait"}), name = SELLERS[j.seller][1], gone = function() j.q = nil end}
        log("meeting: " .. (q and "somebody stands there" or "nobody could come: " .. tostring(why)))
        if q then j.q, h.look = q, S.keep(q.ped) else j.nobody = true end
      end)
    end
    if d < 60 and not j.sign then
      j.near, j.sign = true, math.random(#(j.trap and BAD or CALM))
      vh.note{kind = "info", title = "You look around", text = (j.trap and BAD or CALM)[j.sign]}
      if j.trap and WHO[j.seller].talks then tell(SELLERS[j.seller][1], "Don't go there. The place is watched.") end
    elseif d < 28 and j.trap and not j.second then
      j.second = true
      vh.note{kind = "info", title = "You look around", text = BAD[j.sign % #BAD + 1]}
    elseif j.near and d > 140 then return M.turnBack("you turned back. Nothing is paid") end
    local ready = d < 12 and (j.q or j.nobody) and E.onFoot() and E.wanted() == 0
    if ready and not j.prompt then
      j.prompt = vh.prompt{text = "Talk to " .. SELLERS[j.seller][1], at = j.nobody and j.at or nil, entity = j.q and j.q.ped or nil, radius = 3.5, on_use = function() if j.kind == "loot" then M.handOver(j) else talk(j) end end}
    elseif not ready and j.prompt then vh.note_close(j.prompt); j.prompt = nil end
  end
  function M.jobOver(j)                            -- whatever ends it
    if j.asking then vh.note_close(j.asking); j.asking = nil end
    if j.q then S.leave(j.q, "done", j.trap and "flee" or "walk"); j.q = nil end
  end

  -- ---------------------------------------------------------------- the street wants its share
  local street = {at = -1e9}
  vh.on("area_name", function(_, v) if type(v) == "table" then street = {area = tostring(v.area), value = tonumber(v.value) or 50, known = v.known == true, at = vh.ticks()} end end)
  function M.toll(j, go)                           -- true: somebody asks, and go() comes later
    if not E.cfg().gang or j.tolled or vh.ticks() - street.at > 20000 or not street.known or street.value >= 30 or my().tollDay == S.day() then return false end
    j.tolled = true
    local sum = clamp(tens((j.price or j.cost or 200) / 10), 20, 400)
    local id = vh.talk{name = "Somebody from the corner", level = 1, text = "Nice bag. On this street a tenth of it is ours.", seconds = 25,
      options = {{id = "pay", text = "Pay them", right = money(sum), why = (vh.cash() or 0) < sum and "Not enough cash in your wallet" or nil}, {id = "no", text = "It is my bag", right = "one in two: they take it"}},
      on_answer = function(id)
        if E.job() ~= j then return end
        my().tollDay = S.day()
        if id == "pay" and vh.cash_take(sum) then
          vh.emit("expense", {from = "backroom", what = "a share for the street", sum = sum})
          log("share: paid " .. sum)
        elseif math.random(100) <= 50 then j.cheat, j.trap = true, false; log("share: they took it"); say("they were faster than you")
        else log("share: kept"); say("they let you go, this time") end
        go()
      end}
    if not id then j.tolled = nil end
    return id ~= nil
  end

  -- ---------------------------------------------------------------- what others bring: a big job, the dog
  local LARGE, ROOM, HOT = 5000, 4, 80             -- dollars from which a thing takes the one large place; places in all; heat from which they want nothing
  function M.lootName(t) return (t.what:gsub("^%l", string.upper)) end
  function M.lootNo(value)                         -- why they do not want it, or nil
    local m = my()
    if not m or not E.cfg().loot then return "nobody buys here" end
    if m.heat >= HOT then return "too much heat" end
    m.loot = m.loot or {}
    if #m.loot >= ROOM then return "no room" end
    if value > LARGE then for _, t in ipairs(m.loot) do if t.value > LARGE then return "something large lies there already" end end end
  end
  vh.on("loot", function(_, v)
    local value = type(v) == "table" and v.id ~= nil and math.tointeger(math.floor(tonumber(v.value) or 0))
    if not value or value < 1 or value > 200000 or not my() then return end
    local m, id = my(), tostring(v.id)
    m.lootIds = m.lootIds or {}
    for _, old in ipairs(m.lootIds) do if old == id then return vh.emit("loot_taken", {id = v.id}) end end      -- we have it: said again, kept once
    local no = M.lootNo(value)
    if no then return log("loot: " .. id .. " not taken, " .. no) end      -- no answer: whoever has it pays you
    local seller
    repeat seller = math.random(#SELLERS) until not WHO[seller].nervous
    local t = {id = id, what = tostring(v.what or "a thing"):sub(1, 40), value = value, seller = seller}
    m.loot[#m.loot + 1] = t
    table.insert(m.lootIds, id)
    if #m.lootIds > 20 then table.remove(m.lootIds, 1) end
    m.heat = math.min(100, m.heat + (value > LARGE and 10 or 3))
    E.save()
    vh.emit("loot_taken", {id = v.id})
    log(string.format("loot: %s from %s, %d, taken", id, tostring(v.from), value))
    tell(SELLERS[seller][1], M.lootName(t) .. ": it lies safe with me. Look under Backroom when you want to sell.")
  end)
  local function lootOf(id) for i, t in ipairs(my().loot or {}) do if t.id == id then return t, i end end end
  function M.lootNow(t) return tens(t.value * 0.85) end                                        -- what they give at once
  function M.lootBuyer(t) return tens(t.value * (1.1 + math.max(0, M.friend(t.seller)) / 100)) end      -- and a buyer
  local function lootPaid(t, sum, heat)
    local _, i = lootOf(t.id)
    if not i then return end
    local m = my()
    table.remove(m.loot, i)
    m.heat = math.min(100, m.heat + heat)
    m.deals = m.deals + 1
    E.grow(3)
    log(string.format("loot: %s sold for %d of %d", t.id, sum, t.value))
    E.save()
    E.earn(sum, t.what)
    vh.note{kind = "receipt", title = "Backroom", text = M.lootName(t) .. " is sold" .. (sum > 5000 and ". It comes in parts, as your wallet takes it" or ""), amount = "+ " .. money(sum)}
  end
  function M.lootSell(t) if lootOf(t.id) and not (E.job() and E.job().loot == t) then lootPaid(t, M.lootNow(t), t.value > LARGE and 10 or 3) end end
  function M.handOver(j)                           -- you stand in front of the buyer
    if E.job() ~= j then return end
    if E.wanted() > 0 then return say("not with the police behind you") end
    if M.toll(j, function() if E.job() == j then M.handOver(j) end end) then return end
    if j.trap then
      E.outcome()
      return say(j.loot.what .. " stayed under your jacket. It is still with " .. SELLERS[j.seller][1])
    end
    E.endJob()
    if j.cheat then                                -- the corner took it, you had said no
      local _, i = lootOf(j.loot.id)
      if i then table.remove(my().loot, i) end
      E.save()
      return say(j.loot.what .. " is gone, and so are they")
    end
    M.over(j, "good")
    lootPaid(j.loot, j.cost, j.loot.value > LARGE and 5 or 1)
  end

  -- ---------------------------------------------------------------- the fence
  local GROUPS = {{"valuables", 160, 1}, {"loot", 90, 1}, {"finds", 120, 2}, {"cards", 45, 2}, {"films", 40, 2}, {"reading", 25, 2}}      -- what we think one is worth; from how many on
  local A_DAY = 6
  local function bagOf() local p = S.me() local inv = p and vh.native("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", p) return inv and inv ~= 0 and inv or nil end
  local function count(inv, id) return math.tointeger(tonumber((vh.native("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", inv, id, false)) or 0)) or 0 end
  local bag, bagAt = {}, -1e9
  function M.share() return clamp(30 + my().standing * 0.3, 30, 60) end
  function M.worth(id, base) return tens(base * (0.6 + id % 81 / 100) * M.share() / 100) end      -- the same thing brings the same each time
  function M.bag()                                 -- what they would take, looked up every five seconds at most
    if vh.ticks() - bagAt < 5000 then return bag end
    bag, bagAt = {}, vh.ticks()
    local inv = vh.has("goods") and bagOf()
    if not inv then return bag end
    for _, g in ipairs(GROUPS) do
      for _, i in ipairs(vh.goods(g[1]) or {}) do
        if #bag >= 20 then return bag end
        local c = count(inv, i.hash)
        if c >= g[3] then bag[#bag + 1] = {id = i.hash, name = i.name, n = c - g[3] + 1, pay = M.worth(i.hash, g[2])} end
      end
    end
    return bag
  end
  local function fenced() local m = my() if m.fenceDay ~= S.day() then m.fenceDay, m.fenced = S.day(), 0 end return m.fenced or 0 end
  local selling
  function M.fenceWhy() return selling and "One moment" or fenced() >= A_DAY and "Enough for today" or E.notNow() end
  function M.fence(t)
    local why = M.fenceWhy()
    if why then return say(why) end
    local inv = bagOf()
    local before = inv and count(inv, t.id) or 0
    if before < 1 then return say("it is not in your bag any more") end
    local ok, no = vh.take_item(t.id, 1)
    if not ok then return say("not sold: " .. tostring(no)) end
    selling, bagAt = true, -1e9
    vh.after(1500, function()
      selling = nil
      local now = bagOf() == inv and count(inv, t.id) or before
      log(string.format("fence: 0x%X, %d before, %d now, %d dollars", t.id, before, now, t.pay))
      if now >= before then return say("the game kept it, so nothing is paid") end
      my().fenced = fenced() + 1
      my().heat = math.min(100, my().heat + 2)
      E.earn(t.pay, "the fence")
      vh.note{kind = "receipt", title = "Backroom", text = t.name .. " · sold", amount = "+ " .. money(t.pay)}
      E.save()
    end)
  end

  -- ---------------------------------------------------------------- pages
  function M.view(path)
    local id = path:match("^haggle:(%w+)$")
    if id then
      local o = E.offer(id)
      if not o then return end
      local p = {title = "Haggle", {kind = "head", text = BY[id].name, right = my().sold[id] and "gone" or money(o.price), sub = SELLERS[o.seller][1] .. " · " .. M.bond(o.seller)}}
      if o.said then p[#p + 1] = {kind = "text", text = SELLERS[o.seller][1] .. ": " .. o.said} end
      if not my().sold[id] then
        for i, s in ipairs(STEPS) do p[#p + 1] = {kind = "button", text = "Ask for " .. s[1] .. " % less", sub = M.odds(o, i) .. " in 100 say yes", why = M.haggleWhy(o), on = function() M.haggle(o, i) end} end
        p[#p + 1] = {kind = "text", tone = "quiet", text = "Ask for a third and they may not sell to you today at all."}
      end
      return p
    end
    id = path:match("^loot:(.+)$")
    if id then
      local t = lootOf(id)
      if not t then return {title = "Backroom", {kind = "text", text = "It is sold."}} end
      local runs = E.job() and E.job().loot == t and "It is on its way to the buyer" or nil
      return {title = "Kept for you", {kind = "head", text = M.lootName(t), right = "about " .. money(t.value), sub = "Lies with " .. SELLERS[t.seller][1]},
        {kind = "text", text = "Sell it at once and somebody else has the trouble. Or bring it to a buyer by the road: more money, and the police may sit there, as at every meeting."},
        {kind = "button", text = "At once, " .. money(M.lootNow(t)), why = runs, confirm = "Sell it for " .. money(M.lootNow(t)) .. "?", on = function() M.lootSell(t) end},
        {kind = "button", text = "To a buyer, " .. money(M.lootBuyer(t)), why = runs or E.notNow(), confirm = "Somebody waits by a road 250 to 900 m away. Look around before you go close.", on = function() E.handover(t, M.lootBuyer(t)) end}}
    end
    if path == "people" then
      local p = {title = "Who they are"}
      for i, s in ipairs(SELLERS) do p[#p + 1] = {text = s[1], sub = "Sells " .. FIELDS[WHO[i].field], right = M.bond(i), open = "who:" .. i} end
      return p
    end
    local i = tonumber(path:match("^who:(%d)$"))
    if i and SELLERS[i] then
      local h = hist(i)
      return {title = SELLERS[i][1], {kind = "head", text = M.bond(i), sub = "Sells " .. FIELDS[WHO[i].field]}, {kind = "text", text = WHO[i].about},
        {text = "Good deals", right = tostring(h.deals)}, {text = "Cheated you", right = tostring(h.bad)}, {text = "You were late", right = tostring(h.late)},
        {kind = "text", tone = "quiet", text = "What is between you moves the trust of the next offers by " .. (M.friend(i) >= 0 and "+" or "") .. M.friend(i) .. "."}}
    end
    if path == "debt" then
      local c = my().credit
      if not c then return {title = "Your debt", {kind = "text", text = "You owe nobody anything."}} end
      local left = math.max(0, c.due - S.minute())
      return {title = "Your debt", {kind = "head", text = SELLERS[c.seller][1], right = money(c.sum), sub = c.late > 0 and "late" or "due in about " .. math.max(1, left * 123 // 1440) .. " minutes"},
        {kind = "text", text = "Pay in time and it counts as a good deal. Late: a quarter on top, twice, and they sell you nothing until it is paid."},
        {kind = "button", text = "Pay " .. money(c.sum), why = (vh.cash() or 0) < c.sum and "Not enough cash in your wallet" or nil, on = M.repay}}
    end
    if path == "fence" and E.cfg().fence then
      local p = {title = "The fence", {kind = "head", text = "Doubles and valuables", right = math.floor(M.share()) .. " %", sub = "of what it is worth, " .. fenced() .. " of " .. A_DAY .. " today"}}
      for _, t in ipairs(M.bag()) do p[#p + 1] = {kind = "button", text = t.name .. (t.n > 1 and " (" .. t.n .. ")" or ""), sub = "For " .. money(t.pay), why = M.fenceWhy(), confirm = "Sell it for " .. money(t.pay) .. "?", on = function() M.fence(t) end} end
      if #p == 1 then p[2] = {kind = "text", text = "Nothing in your bag that they would take. They want valuables, and what you have twice."} end
      p[#p + 1] = {kind = "text", tone = "quiet", text = "In testing. It is paid only when the thing has really left your bag."}
      return p
    end
  end
  function M.offerPage(p, o)                       -- three more ways to buy, under the button that was always there
    local id = o.id
    p[#p + 1] = {text = "Haggle", sub = M.haggleWhy(o) or "Three steps, each with its odds", right = o.hag and "asked" or nil, tone = M.haggleWhy(o) and "quiet" or nil, open = not M.haggleWhy(o) and "haggle:" .. id or nil}
    local sum = M.creditSum(o)
    p[#p + 1] = {kind = "button", text = "On credit, " .. money(sum), why = E.blocked(o, "credit") or M.creditWhy(o), confirm = "Take it now and pay " .. money(sum) .. " within one day of the game, about two real hours?", on = function() E.buy(o, "credit") end}
    if E.cfg().meet and not BY[id].service and not BY[id].car then
      p[#p + 1] = {kind = "button", text = "Meet in person, " .. money(M.meetPrice(o)), why = E.blocked(o) or M.meetWhy(o), confirm = "They wait at a quiet place. You pay there, and you see what you buy. Look around before you go close.", on = function() E.buy(o, "meet") end}
    end
    p[#p + 1] = {text = "Who is " .. SELLERS[o.seller][1] .. "?", sub = M.bond(o.seller), open = "who:" .. o.seller}
  end
  function M.homePage(add)
    local c = my().credit
    if c then add({text = "Your debt", sub = SELLERS[c.seller][1] .. (c.late > 0 and " · late" or ""), right = money(c.sum), tone = c.late > 0 and "bad" or "warn", open = "debt"}) end
    for _, t in ipairs(my().loot or {}) do add({text = M.lootName(t), sub = "Kept for you by " .. SELLERS[t.seller][1], right = "about " .. money(t.value), tone = "good", open = "loot:" .. t.id}) end
  end
  function M.homeEnd(add)
    add({text = "Who they are", sub = "Eight people, and what is between you", open = "people"})
    if E.cfg().fence then add({text = "The fence", sub = "Takes doubles and valuables", open = "fence"}) end
  end
  return M
end

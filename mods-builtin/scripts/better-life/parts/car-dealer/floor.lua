-- Car dealers, in front of the house: somebody at the side of the road, the talks with them, and a car that is brought out. Bought, it stands there until you drive it away.
-- What stands on the yard of a dealer no mod can see. So they stand between the road and the place of the map, on the side of the house, and a car
-- comes to the road as those of Market apps do. Nothing there, no spawning, no room: a key at the same place opens the same talk, and the app
-- Showroom has all of it without a place. Where the doors are open (seen on 25 December 2026 at Status Auto Imports) and you go in, they wait
-- inside, on a spot that indoors.lua finds and tries out; without one they stay in front.

return function(vh, H)
  local F = {}
  local S, P, D, A, K, n, R = H.S, H.folk, H.deal, H.after, H.desk, H.n, H.indoors
  local NEAR, TALK, AWAY = 70, 9, 110            -- metres: somebody comes out; what counts as here; they go in again
  local places, foundAt = {}, -1e9               -- house -> {x, y, z}, from Map markers
  local at                                       -- {house, stand, q or prompt, tried}
  local show                                     -- {house, deal, till, state = "asked", "here"}
  local licence                                  -- what the part Licence says of yours, nil: nobody says anything
  vh.on("licence", function(_, v) licence = type(v) == "table" and type(v.kinds) == "table" and v.kinds.car or nil end)

  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= H.ID or type(v.list) ~= "table" then return end
    for _, p in ipairs(v.list) do local h = P.house(p.name) if h and tonumber(p.x) then if not places[h.id] then R.add(h.id, {name = h.place, x = p.x, y = p.y, z = tonumber(p.ground) or 0}) end places[h.id] = {x = p.x, y = p.y, z = tonumber(p.ground) or 0} end end
  end)
  function F.known(h) return places[h.id] ~= nil end
  function F.place(h) local p = places[h.id] return p and {name = h.place, x = p.x, y = p.y, z = p.z} or nil end      -- where a car waits that was not outside yet
  function F.near() return at and at.house or nil end
  function F.line()
    if at then return at.house.place .. ", " .. at.house.who end
    local me, best, far = S.me(), nil, 1e9
    if me then local p = S.pos(me) for id, x in pairs(places) do local d = S.far(p, x) if d < far then best, far = P.BY[id], d end end end
    local imperial = vh.has("units") and vh.units() == "imperial"
    return best and best.place .. (imperial and string.format(", %.1f mi", far / 1609.344) or string.format(", %.1f km", far / 1000)) or "none found, see the app Showroom"
  end
  function F.rudy() return H.cfg.rudy and H.my().rudy ~= nil end
  local function open() return not H.cfg.hours or H.hour() >= 9 and H.hour() < 20 end

  -- ---------------------------------------------------------------- the talks
  local asking                                   -- the panel of the last talk
  function F.turn() if asking then vh.note_close(asking) asking = nil end end      -- another one is played: it was not said to them
  local NO_WORD = "bill"                         -- the answer a dent gets when you say nothing
  local function talk(h, text, options, on, silent)      -- SILENT: what no answer means, for the one who was asked. Without it: nothing
    local q = at and at.house == h and at.q
    local who = H.who()
    asking = vh.talk{name = h.who, side = h.place, level = P.level(h), ped = q and S.alive(q.ped) and q.ped or nil, text = text, seconds = 90, options = options,
      on_answer = function(id) if H.who() ~= who then return end if id then on(id) elseif silent then on(silent) end end}
    return asking
  end
  local function later(fn) vh.after(250, function() if not H.closed() then fn() end end) end
  local function screen(h, path) later(function() local why = K.open(h, path) if why then H.note(h.who, why, "error") end end) end
  local menu, car

  function F.bargain(h, deal, way)               -- from the talk and from the desk. Answers for the desk: true, or false and what they said
    local how = D.bargain(h, deal, way)
    deal.says = P.price(h, how)
    if how == "last" then deal.final = true end
    H.log("bargain %s, %s: %s, %.3f off", deal.ref, way, how, deal.less)
    if how == "gone" then
      H.my().deals[deal.o.id] = nil
      H.sold[deal.o.id] = S.day() - 30            -- off the table until tomorrow
      F.hide()
    end
    H.save()
    if how == "yes" then return true end
    return false, deal.says
  end
  function F.extra(h, deal)
    local e = D.extra(h, deal)
    deal.says = e and e.text .. ". Good?" or "I have nothing left to give."
    H.save()
    return e ~= nil, not e and deal.says or nil
  end
  local function advice(h)
    local o = {}
    for i, u in ipairs(D.USES) do o[i] = {id = tostring(i), text = u.text} end
    talk(h, "What is it for?", o, function(use)
      later(function()
        local b = {}
        for i, x in ipairs(D.BUDGETS) do b[i] = {id = tostring(i), text = x[1]} end
        talk(h, "And what may it cost? Say it as it is, it stays between us.", b, function(top)
          local best, words = D.advise(h, H.stock(h), D.USES[tonumber(use)], D.BUDGETS[tonumber(top)][2])
          K.tip = best and best.id or nil
          H.my().last = best and best.id or H.my().last
          later(function() if best then car(h, words) else menu(h, words) end end)
        end)
      end)
    end)
  end
  local HINTS = {"At the end of the month we are counted. Whoever comes then gets more.", "Look after a car and I give you more for it. We see every crash and every service that is missing.", "Sit down after five with the tired ones. They want to go home.",
    "New cars lose a sixth when they leave the yard. A used one with a warranty is the better deal, but do not say I said that.", "Three instalments missed and the bank fetches the car. They mean it."}
  function menu(h, text)
    local m, g = P.of(h), H.garage()
    if m.cold and S.day() < m.cold then return talk(h, "I have nothing to say to you. Come back when I have forgotten it.", {{id = "bye", text = "Fine"}}, function() end) end
    local contract, last = A.of(h), H.my().last and K.find(H.my().last) == h and H.my().last or nil
    local no = H.noMarket()
    local o = {{id = "stock", text = "What do you have here?", right = g and #H.stock(h) .. " cars" or nil, why = no}, {id = "advice", text = h.yard and "I look for something" or "I need some advice", why = no}}
    local deal = last and H.my().deals[last]
    if last then local x = deal and deal.o for _, c in ipairs(x and {} or H.stock(h)) do if c.id == last then x = c end end if x then o[#o + 1] = {id = "last", text = "About the " .. x.name, why = no} end end
    if contract then o[#o + 1] = {id = "contract", text = "About the " .. contract.name .. " I bought here"} end
    o[#o + 1] = {id = "hint", text = "How is business?"}
    o[#o + 1] = {id = "bye", text = "Just looking"}
    talk(h, text or P.greet(h), o, function(id)
      if id == "stock" then screen(h) elseif id == "advice" then later(function() advice(h) end) elseif id == "last" then later(function() car(h) end)
      elseif id == "contract" then screen(h, "k:" .. contract.ref) elseif id == "hint" then later(function() menu(h, h.yard and "Business? What business? I sell what my cousin does not need any more." or HINTS[(S.day() + D.seed(h.id)) % #HINTS + 1]) end) end
    end)
  end
  F.menu = function(h, text) menu(h, text) end
  function car(h, text)                          -- about the one you looked at last
    local id = H.my().last
    local deal = id and H.dealOf(h, id)
    if not deal then return menu(h, "That one is gone. Look at the others.") end
    local busy, o = deal.signed and "The bank is booking your payment" or nil, {}
    if deal.driven or show then o[#o + 1] = {id = "end", text = "You can take it away again", why = not show and "It is away already" or nil}
    else o[#o + 1] = {id = "show", text = "Can I drive it?", right = "3 min", why = busy or F.showWhy()} end
    if h.yard then o[#o + 1] = {id = "wrong", text = "Is there anything wrong with it?", why = deal.askedWrong and "You have asked that" or nil} end
    if deal.asked < 4 and not deal.final then for _, w in ipairs({{"less", "That is too much"}, {"rival", "Another house is cheaper"}, {"walk", "Then I go"}}) do o[#o + 1] = {id = w[1], text = w[2], right = D.odds(h, deal, w[1]) .. " in 100", why = busy} end end
    if not h.yard then o[#o + 1] = {id = "extra", text = "Throw something in, and we talk", why = busy or #deal.extras >= (P.temper(h).extra and 2 or 1) and "That is all there is" or nil} end
    o[#o + 1] = {id = "desk", text = "Let us look at the numbers", right = H.money(D.price(h, deal))}
    o[#o + 1] = {id = "bye", text = "I sleep on it"}
    talk(h, text or deal.says or deal.o.name .. ", " .. H.money(D.price(h, deal)) .. ". What do you think?", o, function(a)
      if a == "show" then F.show(h, deal) elseif a == "end" then F.hide() elseif a == "desk" then screen(h, "c:" .. deal.o.id)
      elseif a == "wrong" then later(function() car(h, F.wrong(deal)) end)
      elseif D.WAYS[a] then local ok, says = F.bargain(h, deal, a) if ok or H.my().deals[deal.o.id] then later(function() car(h, deal.says) end) else H.note(h.who, says) end
      elseif a == "extra" then F.extra(h, deal) later(function() car(h, deal.says) end) end
    end)
  end

  -- ---------------------------------------------------------------- what is wrong with one of Rudy's
  local function learn(deal, share, drive)        -- what shows: nil for drive = everything
    local out = {}
    for i, id in ipairs(deal.o.hidden) do
      if not deal.known[id] and (drive == nil or (D.FAULTS[id].drive == true) == drive) and D.dice(deal.ref, "learn", id, tostring(drive))() < share then deal.known[id] = true out[#out + 1] = D.FAULTS[id].text end
    end
    H.save()
    return out
  end
  function F.wrong(deal)
    deal.askedWrong = true
    local told = learn(deal, 0.35)
    return #told > 0 and "You have good eyes, you would have seen it anyway. " .. told[1] .. ". Apart from that it is a dream." or "Wrong? With this one? My grandmother drove it, on Sundays."
  end
  function F.expert(deal)
    if deal.checked then return "She has looked at it" end
    local ok, why = vh.cash_take(120)
    if not ok then return tostring(why or "Not enough money in the wallet") end
    vh.emit("expense", {from = H.ID, what = "Ines looks at a car", sum = 120, kind = "car"})
    deal.checked = true
    local told = learn(deal, 2)
    H.note("Ines", #told > 0 and table.concat(told, ". ") .. ". Do not pay what he wants." or "I have looked everywhere. For once he tells the truth.")
  end

  -- ---------------------------------------------------------------- a car outside
  function F.showWhy()
    if licence and licence ~= "valid" then return "They want to see a driving licence first" end
    return show and "One stands outside already" or H.garage() and H.garage().out == "view" and "You are looking at another car" or nil
  end
  function F.show(h, deal)
    H.my().last = deal.o.id
    H.save()
    show = {house = h, deal = deal, since = vh.ticks()}
    K.close()
    local o = deal.o
    vh.after(400, function() if show and show.deal == deal then vh.emit("garage_show", {id = deal.ref, seller = h.who, car = {model = o.model, name = o.name, state = o.state, miles = o.miles, faults = o.faults, hidden = o.hidden}}) end end)
  end
  function F.hide() local s = show show = nil if s then vh.emit("garage_show_end", {id = s.deal.ref}) end end
  local bill = load(vh.read_file("billed.lua"), "=billed")()(vh)
  local function dents(h, deal, lost)            -- you hit something with a car that is not yours
    local sum = math.min(2500, D.round(lost / 100 * 0.25 * deal.o.price))
    P.like(h, -1)
    local rich = (vh.cash() or 0) >= sum
    talk(h, "You have dented it. I have eyes in my head, that makes " .. H.money(sum) .. ".", {{id = "pay", text = "I am sorry. Here", right = H.money(sum), why = not rich and "Not enough money in the wallet" or nil}, {id = "bill", text = "Send me the bill"}, {id = "no", text = "It was like that before"}}, function(a)
      if a == "pay" and vh.cash_take(sum) then
        vh.emit("expense", {from = H.ID, what = "A dent at " .. h.place, sum = sum, kind = "car"})
        P.like(h, 1)
        return later(function() car(h, "That is decent of you. So, how does it drive?") end)
      end
      if a == "bill" or a == "pay" then bill({from = h.place, what = "A dent from a test drive", amount = sum, kind = "damage"}) return end
      P.like(h, -1)
      P.of(h).cold = S.day() + 3
      H.save()
      vh.emit("claim", {from = H.ID, id = deal.ref .. ":dent", who = h.who, what = "A dent from a test drive at " .. h.place, sum = sum, mine = false, proof = 1})
      H.note(h.who, "Then we see each other in court. Out of my house!", "alarm")
    end, NO_WORD)                                -- no word is no way out (until 2026-12-26 a dent you said nothing to cost nothing): the bill comes
  end
  vh.on("garage_view", function(_, v)
    if type(v) ~= "table" or not show or v.id ~= show.deal.ref then return end
    local h, deal = show.house, show.deal
    if v.what == "no" then show = nil return H.note(h.who, tostring(v.why or "It does not come out now"), "error") end
    if v.what == "here" then H.note(h.who, "The " .. deal.o.name .. " stands at the road, the key is in it. Three minutes, and in one piece, please.")
    elseif v.what == "looked" then
      deal.looked = true
      local told = learn(deal, 0.6, false)
      H.note(deal.o.name, #told > 0 and table.concat(told, ". ") .. ". He did not say that." or "Nothing to be seen that you were not told")
    elseif v.what == "driven" then
      deal.driven = true
      local told = learn(deal, 0.6, true)
      if #told > 0 then H.note(deal.o.name, table.concat(told, ". ") .. ". You feel it in the wheel.", "alarm") else H.save() end
    elseif v.what == "back" then
      local lost = tonumber(v.lost) or 0
      if lost > 2 then dents(h, deal, lost) else later(function() car(h, h.yard and "And? Runs, does it not?" or "Back in one piece. And, how does it feel?") end) end
    elseif v.what == "over" then
      show = nil
      if v.why == "kept" then
        local m = P.of(h)
        m.cold, m.like = S.day() + 10, math.max(-5, m.like - 4)
        H.my().deals[deal.o.id], H.sold[deal.o.id] = nil, S.day()
        H.save()
        vh.emit("offence", {id = deal.ref .. ":kept", from = H.ID, what = "driving off in a car you were to test", grade = 2, seen = "witness", evidence = 70, who = h.who, fine = 800, area = S.area(), day = S.day()})
        H.note(h.who, "That was no test drive any more. I have called the police.", "alarm")
      end
    end
  end)
  function F.closed() end                        -- the screen was left: the talk goes on when you press the key again

  -- ---------------------------------------------------------------- somebody in front of the house
  function F.leave()
    if not at then return end
    local a = at
    at = nil
    if a.prompt then vh.note_close(a.prompt) end
    if a.q then S.leave(a.q, "over", "stay") end
    R.drop(a.house.id)
    K.close()
  end
  local function stand(p)                        -- between the road and the place of the map, 6 m off the middle of the lane at most
    local r = vh.has("road_near") and vh.road_near({x = p.x, y = p.y, z = p.z}, 80)
    local d = r and S.far(r, p)
    if not d or d > 80 or d < 7 then return {x = p.x, y = p.y, z = p.z}, 0 end
    local k = math.min(7, d * 0.6) / d
    return {x = r.x + (p.x - r.x) * k, y = r.y + (p.y - r.y) * k, z = r.z}, math.atan(-(r.x - p.x), r.y - p.y)      -- looking at the road
  end
  local function begin(h)
    H.ask(h)
    local text = P.greet(h)
    P.of(h).met = P.of(h).met + 1
    H.save()
    later(function() menu(h, text) end)
  end
  local function somebody(h)
    return {model = P.model(h), pose = D.seed(h.id) % 2 == 0 and "clipboard" or "arms", name = h.who, text = "Talk to " .. h.who, radius = 3.5, on_use = function() begin(h) end, gone = function(how) if how == "dead" then P.died(h) end end}
  end
  local function indoors()                       -- you went in, or come back to a house where a spot is known
    local mine, h = at, at.house
    if not H.cfg.people or not H.cfg.inside then return R.drop(h.id) end
    local q = R.look(h.id, somebody(h))
    if not q or mine.q == q then return end
    if mine.q then S.leave(mine.q, "inside now") end
    if mine.prompt then vh.note_close(mine.prompt) mine.prompt = nil end
    mine.q, mine.empty = q, nil
  end
  local function come(h, p)
    local spot, way = stand(p)
    at = {house = h, stand = spot}
    H.ask(h)
    local mine = at
    vh.after(0, function()
      if at ~= mine then return end
      local why = "off"
      if H.cfg.people then
        local o = somebody(h)
        o.at, o.heading = spot, way
        local lost = o.gone
        o.gone = function(how) lost(how) mine.q = nil if how == "dead" or how == "lost" then mine.empty = vh.ticks() end end
        mine.q, why = S.person(o)
      end
      H.log("%s: %s", h.place, mine.q and "somebody stands in front" or "nobody in front: " .. tostring(why))
      if not mine.q then mine.prompt = vh.prompt{text = "Ask for " .. h.who, at = spot, radius = 3, on_use = function() begin(h) end} end
    end)
  end
  function F.tick(now)
    if now - foundAt > 60000 then foundAt = now vh.emit("place_find", {["for"] = H.ID, kinds = {"dealer"}, from = 0, to = 12000, most = 12}) end
    F.write()
    local me = S.me()
    if not me then return end
    local here = S.pos(me)
    if show and now - show.since > 20000 and H.garage() and H.garage().out ~= "view" then show = nil end      -- the car is gone and nobody said so
    if at then
      local p = places[at.house.id]
      if S.far(here, p) > AWAY or not open() and not K.open_now then return F.leave() end
      if at.empty and now - at.empty > 60000 then return F.leave() end
      if at.q and at.q.over then at.q, at.empty = nil, now end      -- the one inside is gone
      return indoors()
    end
    if not S.free() or not open() then return end
    for id, p in pairs(places) do if S.far(here, p) < NEAR and math.abs(here.z - p.z) < 30 and not P.shut(P.BY[id]) then return come(P.BY[id], p) end end
  end

  -- ---------------------------------------------------------------- Rudy writes, and people in Contacts
  function F.write()
    local my = H.my()
    if not H.cfg.rudy or my.rudy or not H.garage() then return end
    my.seen = my.seen or S.day()
    if S.day() < my.seen + 1 then return end      -- on the second day
    my.rudy = S.day()
    H.save()
    vh.emit("mail", {from = H.ID, sender = "R. V.", subject = "Cars, cheap", text = "Heard you are looking at cars. The houses with the flags want twice of what I want. I have three in the yard, every three days others. No papers, no questions. You find me in Contacts, Rudy.", app = H.ID .. ".showroom", path = "h:rudy"})
    F.contacts()
  end
  function F.contacts()
    local list = {}
    local function person(h, sub, say) list[#list + 1] = {id = h.id, name = h.who, sub = sub, say = say, acts = {{act = "talk", text = "Talk"}, {act = "open", text = "Show me the cars"}}} end
    if F.rudy() then person(P.RUDY, "Cars for cash", "What do you need? No names on the phone.") end
    for _, h in ipairs(P.HOUSES) do if P.of(h).bought > 0 and #list < 6 then person(h, h.place, P.greet(h)) end end
    vh.emit("contacts", {from = H.ID, list = list})
  end
  vh.on("contacts_ask", function() if H.who() then F.contacts() end end)
  vh.on("contact_call", function(_, v)
    local h = type(v) == "table" and v.from == H.ID and P.BY[v.id]
    if not h or H.closed() then return end
    H.ask(h)
    if v.act == "open" and vh.has("phone_open") and vh.phone_open("showroom", "h:" .. h.id) then return end
    local text = P.greet(h)
    P.of(h).met = P.of(h).met + 1
    later(function() menu(h, text) end)
  end)
  function F.bought(ref) if show and show.deal.ref == ref then show = nil end end      -- it stays where it stands, and is yours
  return F
end

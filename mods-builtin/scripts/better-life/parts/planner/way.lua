-- The long way: eight chapters from a motel room to something big of your own, and what comes after them. What is told stands in way_story.lua.
-- Off until it is begun on the page or on the phone. A chapter is fulfilled by what the player does in other mods, heard through their
-- events; then somebody asks something, by letter, at a place where they stand, on the phone or on the page, whichever is used first. The
-- answers stay and come back later. The way belongs to both Jason and Lucia: it counts whoever is played, and tells it to the other one
-- (event "life_news", for Two lives; without that part as a note of its own).
--   state     "off", "on" (chapters), "after" (the room next door), "over"; paused: nothing is sent, asked or looked at
--   phase     "open" (to be fulfilled), "ask" (somebody waits for an answer), "rest" (until seven o'clock of the next day)
-- Nothing here can be failed. A chapter that nothing can fulfil with the mods that are on, or that has been open for a week, may be left out.
return function(vh, S, H)                        -- H: ID, whose, goals, note(line of the diary)
  local W = {}
  local ID, whose, goals = H.ID, H.whose, H.goals
  local L = load(vh.read_file("letters.lua"), "=letters")()(vh, ID, S)
  local Y = load(vh.read_file("way_story.lua"), "=way_story")()()
  local V = load(vh.read_file("vouch.lua"), "=vouch")()(vh, ID)      -- bookings of the account
  W.story = Y
  local NAMES = {jason = "Jason", lucia = "Lucia"}
  local WEEK, LAST = 7, #Y.CHAPTERS
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("planner, long way: " .. string.format(...)) end
  local function tr(t) return vh.translate and vh.translate(t) or t end
  local function money(v) return "$" .. tostring(math.floor(v + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "") end
  W.money = money
  local my = vh.store.get("way", nil)
  if type(my) ~= "table" then my = {state = "off", run = 0} end
  local function save() vh.store.set("way", my) end
  local dirty = false
  local function active() return (my.state == "on" or my.state == "after") and not my.paused end
  local function mission() return vh.has("mission") and vh.mission() ~= false end
  local function chapter() return Y.CHAPTERS[my.ch] end
  local function person(id) return Y.PEOPLE[id] or {name = NAMES[id] or tostring(id), sub = "Your other half"} end
  local function say(t) vh.notify("The long way: " .. t) end

  -- Texts: one or two pieces, each a whole one the menu knows. They are put together in the player's own language.
  local G
  local function pieces(t) if type(t) ~= "function" then return {t} end local a, b = t(my, G()) return {a, b} end
  local function join(list) local out = {} for i, p in ipairs(list) do out[i] = tr(p) end return table.concat(out, " ") end
  local function parts(text, most)                -- a longer text in pieces that fit a panel, cut behind a sentence
    local out, line = {}, ""
    for s in (text .. " "):gmatch("(.-[%.%?!][\"']?)%s+") do
      if line ~= "" and #line + #s + 1 > most then out[#out + 1], line = line, "" end
      line = line == "" and s or line .. " " .. s
    end
    if line ~= "" then out[#out + 1] = line end
    return out
  end
  W.parts = parts
  local function told(name, text, kind) for _, p in ipairs(parts(text, 290)) do vh.note{kind = kind or "info", title = name, text = p} end end

  -- ---------------------------------------------------------------- what counts
  local heard = {}                                -- mods that have said something since the start: these are on
  local own = type(my.own) == "table" and my.own or {}      -- what the two own, as told last
  my.own = own
  local function runs(part) return vh.better ~= nil and vh.better.running ~= nil and vh.better.running(part) == true end
  local function stained() return my.stain ~= nil and my.n.good - my.stain < 2 end
  G = function()
    local c = my.n or {}
    local function old(k) return math.max(0, goals.have(k) - (tonumber(my.base and my.base[k]) or 0)) end      -- the first time with all from before
    local g = {homes = own.homes or goals.have("homes"), nights = old("nights"), jobs = math.max(old("jobs"), c.jobs or 0), good = math.max(old("good"), c.good or 0), earned = c.earned or 0, sales = c.sales or 0,
      along = c.along or 0, talks = c.talks or 0, known = goals.have("known"), areas = goals.have("knownAreas"), shops = own.shops or 0, worth = own.worth or 0, taxi = own.taxi or 0, rank = own.rank or 0,
      house = own.house or 0, land = own.land or 0, boats = own.boats or 0, planes = own.planes or 0, bank = vh.bank and vh.bank() or 0, settled = my.settled and 1 or 0, stained = my.n ~= nil and stained()}
    g.steady = own.steady and (own.steady.jason or own.steady.lucia or own.steady.you) and 1 or 0
    local both = my.both or {}
    g.both = (both.jason and 1 or 0) + (both.lucia and 1 or 0)
    local seen = my.seen or {}
    if seen.jason and seen.lucia and NAMES[whose.now()] then g.other = whose.now() == "jason" and "lucia" or "jason" end      -- both have been played on this way
    return g
  end
  W.G = G
  function W.at(w, g)                             -- how far a way is, and how far it goes
    g = g or G()
    local v, need = w.have(g), w.need + (w.work and stained() and 2 or 0)
    if w.fresh then v = (my.n[w.fresh] or 0) - (my.at[w.fresh] or 0) end
    return math.max(0, math.min(need, v)), need
  end
  function W.open(w)                              -- can it be gone with what is switched on?
    if w.always then return true end
    if w.two and not NAMES[whose.now()] then return false end
    if W.at(w) > 0 then return true end
    for _, p in ipairs(w.parts) do if runs(p) then return true end end
    for _, m in ipairs(w.mods) do if heard[m] then return true end end
    return false
  end
  function W.mayPass()
    if my.state ~= "on" or my.phase ~= "open" or my.ch >= LAST then return false end
    if S.day() - my.since >= WEEK then return true end
    for _, w in ipairs(chapter().ways) do if W.open(w) and not w.always then return false end end
    return true
  end

  -- ---------------------------------------------------------------- money
  local function pay(sum, what, back)             -- the wallet first, then the account; true when it is on its way
    local ok, why
    if sum <= 20000 and (vh.cash() or 0) >= sum then ok, why = vh.cash_take(sum, what)
    elseif vh.bank_take and (vh.bank() or 0) > sum then ok, why = V.take(sum, what)
    else return false, "Not enough money" end
    if not ok then return false, tostring(why or "Not now") end
    if back then vh.emit("untaxed", {amount = -sum, what = what}) end
    vh.emit("expense", {from = ID, what = what, sum = sum, free = back or nil})
    return true
  end
  local function give(sum, what)
    local ok = sum <= 5000 and (vh.cash() or 0) + sum <= 20000 and vh.cash_add(sum, what) or vh.bank_add ~= nil and V.add(sum, what)
    if ok then vh.emit("untaxed", {amount = sum, what = what}) end
    return ok and true or false
  end
  local function has(sum) return sum <= 20000 and (vh.cash() or 0) >= sum or (vh.bank and vh.bank() or 0) > sum end

  -- An older save without the menu's own store for it: the money is back, so what was paid for is taken back, too. The way itself stays.
  local OTHERWISE = {rent = "word", yard = "speak", motel = "together"}      -- without the money it was help all the same
  local function mine(d) return my.run == d.run and my.state ~= "off" and my.state ~= "over" end
  local R = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
    way = {has = function(d) return mine(d) and my.picks[d.key] ~= nil end, undo = function(d)
      if my.phase == "rest" and my.state == "on" and chapter().ask and chapter().ask.key == d.key then my.picks[d.key], my.phase, my.sent = nil, "ask", nil
      else my.picks[d.key].id = OTHERWISE[d.key] or my.picks[d.key].id end
      save()
    end},
    bill = {has = mine, undo = function(d) my.debt, my.settled = d.debt, nil save() end},
    loan = {has = mine, undo = function() my.debt, my.lent = nil, nil if my.picks.loan then my.picks.loan.id = "no" end save() end},
    next = {has = function(d) return mine(d) and my.after ~= nil and my.after.helped[d.id] ~= nil end, undo = function(d) my.after.helped[d.id] = nil save() end},
    tin = {has = function(d) return mine(d) and my.after ~= nil end, undo = function(d) my.after.tin = math.max(0, my.after.tin - d.sum) save() end},
  })

  -- ---------------------------------------------------------------- letters: one at a time, when nobody else has just come
  -- my.post = {{id, who, subject, text, answers, money}, ...}: written, not sent yet
  local function key(what) return string.format("way:%d:%s", my.run, what) end
  local function post(what, who, subject, list, answers, sum)
    for i = #my.post, 1, -1 do if my.post[i].id == key(what) then table.remove(my.post, i) end end
    my.post[#my.post + 1] = {id = key(what), who = who, subject = subject, text = join(list), answers = answers, money = sum}
    dirty = true
  end
  local function between(k, who) local b = Y.BETWEEN[k] post(k .. (who or ""), who or b[1], b[2], {b[3]}, nil, k == "dale" and 4000 or nil) end
  local function unpost(what)
    for i = #my.post, 1, -1 do if my.post[i].id == key(what) then table.remove(my.post, i) return end end
    L.drop(key(what))
  end
  local function send()
    local p = my.post[1]
    if not p or not S.mayCall() then return end
    if p.money and not give(p.money, "Back from Dale Huckaby") then return end      -- the wallet is full: another time
    if p.money then my.repaid, my.things.compass = true, true end
    table.remove(my.post, 1)
    if p.id == key("c" .. (my.ch or 0) .. "open") then my.opened = true end
    S.called()
    L.send{id = p.id, sender = person(p.who).name, subject = p.subject, text = p.text, answers = p.answers, app = "browser", path = "planner"}
    log("letter %s", p.id)
    save()
  end

  -- ---------------------------------------------------------------- what the one tells the other
  local function news(text, big)
    local w = whose.now()
    if not NAMES[w] then return end
    local o = w == "jason" and "lucia" or "jason"
    if not big and my.tell[o] and my.tell[o].big then return end
    my.tell[o], dirty = {text = text, big = big or nil}, true
  end
  local handing                                   -- who is being told right now
  whose.turn(function(who)
    if not active() then return end
    handing = nil
    if NAMES[who] then my.seen[who], dirty = true, true end
    if not my.tell[who] then return end
    local t = my.tell[who]
    vh.after(1500, function()
      if whose.now() ~= who or not my.tell or my.tell[who] ~= t then return end
      vh.emit("life_news", {from = ID, to = who, text = tr(t.text)})
      vh.after(800, function() if my.tell and my.tell[who] == t and whose.now() == who then if t.big then handing = who else my.tell[who] = nil end end end)
    end)
  end)
  vh.on("life_news_kept", function(_, v) if type(v) == "table" and v["for"] == ID and my.tell and my.tell[v.to] then my.tell[v.to], dirty = nil, true end end)
  local function handOver()                       -- no Two lives, or the other one was gone too short a time: a note of our own
    local w = whose.now()
    if handing ~= w or not my.tell[w] or not S.free() then return end
    vh.note{kind = "info", title = NAMES[w == "jason" and "lucia" or "jason"], text = tr(my.tell[w].text) .. "."}
    my.tell[w], handing, dirty = nil, nil, true
  end

  -- ---------------------------------------------------------------- the person who waits
  local stand = {}                                -- {q = person, tries, spot, alone, waited, talk}
  local function dismiss(how)
    if stand.talk then vh.note_close(stand.talk) end
    if stand.q then S.leave(stand.q, "done", how) end
    for _, g in pairs(stand.table or {}) do S.leave(g, "done", how) end
    if stand.led then vh.emit("guide_off", {from = "The long way"}) end
    stand = {}
  end
  local function find(kinds) my.place = nil vh.emit("place_find", {["for"] = ID .. ":way", kinds = kinds, from = 120, to = 5000, most = 8}) end
  vh.on("place_found", function(_, v)
    if type(v) ~= "table" or v["for"] ~= ID .. ":way" or type(v.list) ~= "table" or not my.post or my.place then return end
    local p = v.list[#v.list > 0 and S.day() % math.min(3, #v.list) + 1 or 1]
    if type(p) ~= "table" or not tonumber(p.x) or not tonumber(p.y) then return end
    my.place, dirty = {name = tostring(p.name):sub(1, 60), x = p.x + 0.0, y = p.y + 0.0, z = (tonumber(p.ground) or 0) + 0.0}, true
  end)
  local function spot(pl)                         -- a place is a point on a map, often in a house: people stand between it and the road
    if stand.spot then return stand.spot end
    local r, deg = vh.road_near({x = pl.x, y = pl.y, z = pl.z})
    local d = r and S.far(r, pl)
    local h = math.rad(deg or 0)
    stand.side = {x = -math.sin(h), y = math.cos(h)}      -- along the road
    stand.spot = r and d <= 90 and S.beside(r, pl, deg, 6.5) or {x = pl.x, y = pl.y, z = pl.z}
    stand.road = r
    return stand.spot
  end
  local function whoAsks() local w = chapter().ask and chapter().ask.who; if type(w) == "function" then w = w(my, G()) end return w end
  W.whoAsks = whoAsks
  local function whoOpens() local w = chapter().who; if type(w) == "function" then w = w(my, G()) end return w end
  local function hurt(name)
    my.hurt[name], dirty = true, true
    between("hurt", name)
    log("%s was killed, and writes from now on", name)
  end
  -- Somebody of the story at the place; nil while it does not work. Called from a timer.
  local function bring(name, at, text, on_use)
    if my.hurt[name] or stand.alone or not S.free() then return end
    local d = S.far(S.pos(S.me()), at)
    if d > 90 or d < 8 then return end
    if S.seen(at) and d < 60 and (stand.waited or 0) < 5 then stand.waited = (stand.waited or 0) + 1 return end      -- nobody appears before your eyes; after ten seconds they do
    if S.room() == 0 then return end
    local r = stand.road or S.pos(S.me())
    local p = person(name)
    local tag = stand
    local q, why = S.person{model = p.look, at = at, heading = math.atan(-(r.x - at.x), r.y - at.y), pose = p.pose, name = p.name, text = text, on_use = on_use, far = 160, gone = function(reason, q)
      if tag.q == q then tag.q = nil end
      for k, g in pairs(tag.table or {}) do if g == q then tag.table[k] = nil end end
      if reason == "dead" then if n("PED::GET_PED_SOURCE_OF_DEATH", q.ped) == S.me() then hurt(name) else tag.alone = true end end
    end}
    if not q then
      stand.tries = (stand.tries or 0) + 1
      if stand.tries >= 3 then stand.alone = true log("%s cannot stand there: %s", name, tostring(why)) end
    end
    return q
  end
  function W.where()                              -- the way to whoever waits
    if not my.place then return say("they have no place to meet. Answer here") end
    local p = stand.spot or my.place
    stand.led = true
    vh.emit("guide_to", {name = my.place.name, x = p.x, y = p.y, z = p.z, from = "The long way"})
    say(my.place.name)
  end

  -- ---------------------------------------------------------------- the question of a chapter
  local function options()
    local a = chapter().ask
    return a and (type(a.options) == "function" and a.options(my, G()) or a.options) or {}
  end
  local function price(o) return o.cost and (o.fixed and o.cost or S.cost(o.cost)) or o.debt and my.bill or nil end
  local function whyNot(o)
    if o.loan and my.lent then return "He does not lend twice" end
    local p = price(o)
    if p and not has(p) then return "Not enough money" end
  end
  function W.options()                            -- for the page, the phone and the panel
    if my.state ~= "on" or my.phase ~= "ask" then return {} end
    local out = {}
    for i, o in ipairs(options()) do local p = price(o) out[i] = {id = o.id, text = o.text, right = p and money(p) or nil, why = whyNot(o)} end
    return out
  end
  local function title(t) for _, x in ipairs(my.titles or {}) do if x == t then return end end my.titles = my.titles or {} my.titles[#my.titles + 1] = t goals.wear(t) end
  function W.titles() return my.titles or {} end
  local enter
  function W.answer(id)
    if my.state ~= "on" or my.phase ~= "ask" or my.paused then return false end
    local ch, a, o = chapter(), chapter().ask, nil
    for _, x in ipairs(options()) do if x.id == id then o = x end end
    if not o then return false end
    local why = whyNot(o)
    if why then say(why) return false end
    local who, g = whoAsks(), G()
    local sum = price(o)
    if sum then
      local ok, no = pay(sum, person(who).name, o.debt)
      if not ok then say(no) return false end
      if o.debt then R.bought("bill", sum, "Paid to " .. person(who).name, {run = my.run, debt = my.debt}) my.settled = true
      else R.bought("way", sum, a.subject, {run = my.run, key = a.key}) end
    elseif o.loan then
      if not give(o.loan, "Lent by Curtis Vane") then say("Not now") return false end
      my.debt, my.lent = {sum = 6000, lent = o.loan}, true
      R.sold("loan", o.loan, "Lent by Curtis Vane", {run = my.run})
    end
    local weak = o.weak and o.weak(g, my) or nil
    my.picks[a.key] = {id = o.id, who = whose.now(), day = S.day(), warm = o.warm, weak = weak, sum = o.sum}
    if a.key == "bill" then my.debt = nil end
    unpost("c" .. my.ch .. "ask")
    told(person(who).name, tr(weak and o.weakSay or o.say))
    H.note(o.sum:gsub("%.$", ""))
    if a.key == "motel" and o.id ~= "let" then my.things.key = true end
    if Y.TITLES[my.ch] and not my.done[tostring(my.ch)].passed then title(Y.TITLES[my.ch]) end
    log("chapter %d, %s: %s%s", my.ch, a.key, o.id, weak and " (weak)" or "")
    my.phase, my.since, my.sent = "rest", S.day(), nil
    dismiss()
    save()
    return true
  end
  local function talk(q)                          -- face to face: piece by piece, then the question
    if stand.talk or my.phase ~= "ask" then return end
    local a = chapter().ask
    local list = parts(join(pieces(a.text)), 250)
    local more = type(a.more) == "function" and a.more(my) or a.more
    local tag, page = stand, nil
    local function panel(o) o.ped, o.name = q.ped, q.name tag.talk = vh.talk(o) end
    local function ask(text, asked)
      local all = W.options()
      if more and not asked then all[#all + 1] = {id = "more", text = more[1]} end
      all[#all + 1] = {id = "later", text = "I need to think about it"}
      panel{text = text, options = all, on_answer = function(id)
        tag.talk = nil
        if id == "more" then ask(tr(more[2]), true) elseif id and id ~= "later" then W.answer(id) end
      end}
    end
    page = function(i)
      if i >= #list then return ask(list[#list]) end
      panel{text = list[i], options = {{id = "on", text = "Go on"}}, on_answer = function(id) tag.talk = nil if id then page(i + 1) end end}
    end
    page(1)
  end
  W.talk = talk

  -- ---------------------------------------------------------------- from chapter to chapter
  local function fulfilled(w)
    local ch = chapter()
    my.done[tostring(my.ch)] = {way = w and w.id, text = w and w.text, who = whose.now(), day = S.day(), passed = not w or nil}
    if w then
      H.note("The long way: " .. ch.title)
      vh.note{kind = "receipt", title = "The long way, chapter " .. my.ch .. " of " .. LAST, text = ch.title}
      news(ch.told, true)
      if my.ch == 3 then my.things.ledger = true end
    else my.passed = my.passed + 1 end
    log("chapter %d is done: %s", my.ch, w and w.id or "left out")
    my.phase, my.since, my.sent = "ask", S.day(), nil
    unpost("c" .. my.ch .. "open")
    dismiss()
    find(ch.ask.at)
    save()
  end
  function W.pass() if not W.mayPass() then return false end fulfilled(nil) return true end
  enter = function(i)
    my.ch, my.phase, my.since, my.place, my.sent, my.opened, my.both = i, "open", S.day(), nil, nil, nil, {}
    my.at = {} for k, v in pairs(my.n) do my.at[k] = v end
    dismiss()
    local ch = chapter()
    if i == 3 and my.debt then between("loan") end
    if i == 5 then
      my.trouble, my.settled = Y.trouble(my), nil
      my.bill = Y.BILL[my.trouble]
      if my.debt then my.debt.sum = my.bill end
    end
    if i == 7 and my.picks.yard and my.picks.yard.id == "lend" and not my.repaid then between("dale") end
    if i == LAST then find(Y.MORE_AT) end
    post("c" .. i .. "open", whoOpens(), ch.title, pieces(ch.open))
    vh.emit("craft_ask", {})
    log("chapter %d: %s", i, ch.title)
    save()
  end
  function W.begin()
    if my.state == "on" or my.state == "after" then return false end
    local again = (my.run or 0) > 0
    local base = {}
    if again then for _, k in ipairs({"nights", "jobs", "good"}) do base[k] = goals.have(k) end end      -- the second time everything begins anew, but what you own is yours
    my = {state = "on", run = (my.run or 0) + 1, start = S.day(), last = S.day(), rested = 0, passed = 0, base = base, n = {jobs = 0, good = 0, earned = 0, sales = 0, along = 0, talks = 0}, at = {}, picks = {}, done = {}, post = {}, tell = {}, seen = {},
      did = {}, hurt = {}, own = own, things = my.things or {}, titles = my.titles or {}, lent = my.lent}
    if NAMES[whose.now()] then my.seen[whose.now()] = true end
    vh.emit("job_ask", {}) vh.emit("taxi_firm_ask", {}) vh.emit("contacts_ask", {})      -- who is on?
    H.note("Began the long way")
    enter(1)
    return true
  end
  function W.pause(on)
    if my.state ~= "on" and my.state ~= "after" or (my.paused ~= nil) == on then return end
    if on then my.paused = S.day() dismiss()
    else
      local days = math.max(0, S.day() - my.paused)
      my.rested, my.since, my.paused = my.rested + days, my.since + days, nil
      if my.after then my.after.last = my.after.last + days end
    end
    save()
  end
  function W.stop()                               -- the end of it, at any time
    if my.state ~= "on" and my.state ~= "after" then return end
    if my.debt then                               -- only what he lent, and only as far as it is there
      local sum = math.min(my.debt.lent or 5000, math.max(math.floor(vh.cash() or 0), math.floor((vh.bank and vh.bank() or 0) - 1)))
      if sum > 0 then pay(sum, "Back to Curtis Vane", true) end
      my.debt = nil
    end
    dismiss()
    for _, k in ipairs({"c" .. (my.ch or 0) .. "open", "c" .. (my.ch or 0) .. "ask"}) do L.drop(key(k)) end
    if my.after and my.after.open then L.drop(key("n" .. my.after.open)) end
    my.state, my.post, my.paused = "over", {}, nil
    log("over")
    save()
  end
  function W.payable() return my.state == "on" and (my.debt and my.debt.sum or my.ch == 5 and my.phase == "open" and not my.settled and my.bill) or nil end
  function W.settle()                             -- the debt on any day, or the bill of chapter five
    local sum = not my.paused and W.payable()
    if not sum then return false end
    local ok, why = pay(sum, my.trouble == "till" and "The till" or "Curtis Vane", true)
    if not ok then say(why) return false end
    R.bought("bill", sum, my.trouble == "till" and "The till" or "Curtis Vane", {run = my.run, debt = my.debt})
    if my.ch >= 5 then my.settled = true elseif my.debt then between("paid") end
    my.debt = nil
    say(money(sum) .. " are paid")
    save()
    return true
  end

  -- ---------------------------------------------------------------- the last evening
  local function finish(how)
    my.state, my.phase, my.ended = "after", nil, S.day()
    my.done[tostring(LAST)] = {way = how, who = whose.now(), day = S.day()}
    my.things.photo = true
    local name = Y.title(my)
    title(name)
    H.note("The long way is done. They call me: " .. name)
    vh.note{kind = "receipt", title = "The long way is done", text = "You are now called: " .. name}
    my.after = {last = S.day(), next = 1, helped = {}, back = {}, tin = 0, spent = 0}
    post("after", "consuelo", "The room next door", {my.picks.motel and my.picks.motel.id == "let" and Y.ELSEWHERE or Y.FIRST})
    dismiss()
    log("done: %s, %s, %d days", how, name, W.days())
    save()
  end
  function W.guests() return Y.guests(my) end
  local function sitDown()                        -- Consuelo counts it all up
    local tag, list = stand, parts(tr(Y.last(my)), 250)
    local q = tag.table and tag.table[1]
    tag.talk = vh.talk{ped = q and q.ped, name = person("consuelo").name, text = list[1], options = {{id = "stay", text = "Stay for a while"}, {id = "later", text = "Go round once more"}}, on_answer = function(id)
      tag.talk = nil
      if id == "stay" and my.ch == LAST and my.state == "on" then finish("table") end
    end}
  end
  local function speak(i, g)
    if stand.talk then return end
    local tag = stand
    tag.talk = vh.talk{ped = tag.table[i] and tag.table[i].ped, name = person(g[1]).name, text = tr(g[2]), options = {{id = "ok", text = i == 1 and "Sit down" or "It is good to see you"}}, on_answer = function(id)
      tag.talk = nil
      if i == 1 and id then sitDown() end
    end}
  end
  function W.letters()                            -- you stay at home: they write instead, and it ends as well
    if my.state ~= "on" or my.ch ~= LAST or my.paused then return false end
    for _, g in ipairs(Y.guests(my)) do told(person(g[1]).name, tr(g[2])) end
    told(person("consuelo").name, tr(Y.last(my)))
    finish("letters")
    return true
  end
  local function evening()
    if not my.place then return end
    local at = spot(my.place)
    stand.table = stand.table or {}
    for i, g in ipairs(Y.guests(my)) do
      if not stand.table[i] and not my.hurt[g[1]] then
        local by = (i - 2) * 1.7
        local q = bring(g[1], {x = at.x + stand.side.x * by, y = at.y + stand.side.y * by, z = at.z}, "Talk to " .. person(g[1]).name, function() speak(i, g) end)
        if q then stand.table[i] = q end
        return                                    -- one each time
      end
    end
  end
  W.speak = function(i) local g = Y.guests(my)[i] if g then speak(i, g) end end

  function W.days() return math.max(1, (my.ended or S.day()) - my.start - my.rested + 1) end
  function W.lines()                              -- what it was, for the page and the phone
    local out = {string.format("Time taken, in days of the game: %d", W.days())}
    local by = {jason = 0, lucia = 0, you = 0}
    for _, ch in ipairs(Y.CHAPTERS) do local p = ch.ask and my.picks[ch.ask.key] if p then by[p.who] = (by[p.who] or 0) + 1 end end
    if by.jason + by.lucia > 0 then out[#out + 1] = string.format("Decisions: Jason %d, Lucia %d", by.jason, by.lucia) end
    if my.passed > 0 then out[#out + 1] = string.format("Chapters left out: %d", my.passed) end
    for _, ch in ipairs(Y.CHAPTERS) do local p = ch.ask and my.picks[ch.ask.key] if p then out[#out + 1] = p.sum end end
    return out
  end

  -- ---------------------------------------------------------------- the room next door
  local function newcomer(id) for i, x in ipairs(Y.NEXT) do if x.id == id then return x, i end end end
  function W.waiting() return my.state == "after" and my.after.open and newcomer(my.after.open) or nil end
  function W.help(yes)
    local x = W.waiting()
    if not x or my.paused then return false end
    if yes then
      local sum = x.cost                          -- the letter names the sum
      local ok, why = pay(sum, x.subject)
      if not ok then say(why) return false end
      my.after.helped[x.id] = S.day()
      my.after.spent = my.after.spent + sum
      R.bought("next", sum, x.subject, {run = my.run, id = x.id})
      told(person("consuelo").name, tr("I shall put it into the book. Without your name, if you like. But I know whose hand it was."))
      H.note("Helped somebody from the room next door")
      news("Helped somebody from the room next door")
    else told(person("consuelo").name, tr("Good. You do not have to carry all of them. I shall ask somebody else.")) end
    unpost("n" .. x.id)
    my.after.open = nil
    save()
    return true
  end
  function W.tin(sum)
    if my.state ~= "after" or my.paused then return false end
    local ok, why = pay(sum, "The tin by the door")
    if not ok then say(why) return false end
    local a = my.after
    local was = a.tin
    a.tin, a.spent = was + sum, a.spent + sum
    R.bought("tin", sum, "The tin by the door", {run = my.run, sum = sum})
    for _, h in ipairs(Y.HOUSE) do if was < h[1] and a.tin >= h[1] then vh.note{kind = "receipt", title = "The tin by the door", text = h[2]} H.note("From the tin: " .. h[2]) end end
    save()
    return true
  end
  function W.house()                              -- what the tin has paid for; the next thing and how much it still needs; or how many weeks are paid
    local a, have = my.after, {}
    for _, h in ipairs(Y.HOUSE) do if a.tin >= h[1] then have[#have + 1] = h[2] end end
    local nextOne = Y.HOUSE[#have + 1]
    return have, nextOne and nextOne[2], nextOne and nextOne[1] - a.tin, not nextOne and math.floor((a.tin - Y.HOUSE[#Y.HOUSE][1]) / Y.KEEP)
  end
  local function after()
    local a = my.after
    if #my.post > 0 or S.day() - a.last < WEEK then return end
    a.last = S.day()
    if a.tin - Y.KEEP >= Y.HOUSE[#Y.HOUSE][1] then a.tin = a.tin - Y.KEEP end      -- the house lives on the tin, and only once all five things are there
    if a.open then unpost("n" .. a.open) a.open = nil end                             -- somebody else has helped
    for _, x in ipairs(Y.NEXT) do
      if a.helped[x.id] and not a.back[x.id] and S.day() - a.helped[x.id] >= WEEK * 2 - 1 then
        a.back[x.id] = true
        post("b" .. x.id, "consuelo", "Something for your book", {x.with and a.helped[x.with[1]] and x.with[2] or x.back})
        return save()
      end
    end
    local x = Y.NEXT[a.next]
    if x then
      a.next, a.open = a.next + 1, x.id
      post("n" .. x.id, "consuelo", x.subject, {x.text}, {{id = "yes", text = "I pay it: " .. money(x.cost)}, {id = "no", text = "Not this time"}})
    end
    save()
  end

  L.answered(function(id, what)
    local run, k = tostring(id):match("^way:(%d+):(.+)$")
    if tonumber(run) ~= my.run or not active() then return end
    if k == "c" .. (my.ch or 0) .. "ask" then W.answer(what)
    elseif my.after and my.after.open and k == "n" .. my.after.open then W.help(what == "yes") end
  end)

  -- ---------------------------------------------------------------- every two seconds
  local function clock()                          -- an older save, or a clock set back: no day of ours lies ahead
    local d = S.day()
    if d < (my.last or d) then
      my.start, my.since = math.min(my.start, d), math.min(my.since or d, d)
      if my.paused then my.paused = math.min(my.paused, d) end
      if my.after then my.after.last = math.min(my.after.last, d) for k, v in pairs(my.after.helped) do my.after.helped[k] = math.min(v, d) end end
      log("the clock went back to day %d", d)
    end
    if my.last ~= d then my.last, dirty = d, true end
  end
  local savedAt = 0
  function W.look()
    if my.state ~= "on" and my.state ~= "after" then return end
    if mission() and (stand.q or stand.table) then dismiss() end      -- a scene of the story begins: nobody of ours stands there
    if active() and not mission() then
      clock()
      handOver()
      if my.stain and not stained() then my.stain = nil between("clean") end
      if my.state == "after" then after()
      elseif my.phase == "open" then
        if my.ch == LAST then evening()
        elseif my.opened or S.day() > my.since then      -- the letter comes first, also when all of it is done already
          local g = G()
          for _, w in ipairs(chapter().ways) do local v, need = W.at(w, g) if v >= need then fulfilled(w) break end end
        end
      elseif my.phase == "ask" then
        local a, who = chapter().ask, whoAsks()
        if not my.sent then
          my.sent = true
          local answers = {}
          for i, o in ipairs(options()) do if i <= 3 then answers[i] = {id = o.id, text = o.text} end end
          post("c" .. my.ch .. "ask", who, a.subject, pieces(a.text), answers)
        end
        if my.place and not NAMES[who] and not stand.q then
          local q = bring(who, spot(my.place), "Talk to " .. person(who).name, talk)
          if q then stand.q = q end
        end
      elseif my.phase == "rest" and S.day() > my.since and (S.hour() >= 7 or S.day() > my.since + 1) then enter(my.ch + 1) end
      send()
    end
    if dirty and vh.ticks() - savedAt > 5000 then dirty, savedAt = false, vh.ticks() save() end
  end

  -- ---------------------------------------------------------------- what the others tell
  local function hear(event, fn) vh.on(event, function(_, v) if type(v) == "table" then fn(v) end end) end
  for _, e in ipairs({"job_offer", "job_over", "income", "with", "craft", "contacts"}) do hear(e, function(v) if type(v.from) == "string" and v.from ~= ID then heard[v.from] = true end end) end
  local function count(k, by) if active() and not mission() then my.n[k], dirty = (my.n[k] or 0) + (by or 1), true return true end end
  local function did(text)                        -- the one who is played did something for it
    local w = whose.now()
    my.did[w] = (my.did[w] or 0) + 1
    if my.both then my.both[w] = true end
    if NAMES[w] then my.seen[w] = true end
    news(text)
  end
  hear("job_over", function(v) if v.good ~= false and count("jobs") then did("Did a job, for the two of you") end end)
  hear("deed", function(v) if (tonumber(v.points) or 0) > 0 and count("good") then did("Did somebody a good turn") end end)
  hear("income", function(v)
    local sum = tonumber(v.sum) or 0
    if sum <= 0 or v.kind == "gift" or v.from == ID or not count("earned", math.floor(sum)) then return end
    if v.kind == "sale" or v.kind == "shop" then count("sales") end
  end)
  local spoken = {}
  local function word(v) local k = tostring(v.who) if not spoken[k] and count("talks") then spoken[k] = true end end
  hear("talk_open", word) hear("talked", word)
  hear("with", function(v)                        -- once a day is enough
    if v.kind == "pet" or (tonumber(v.n) or 0) < 1 or not active() or my.alongAt == S.day() then return end
    if count("along") then my.alongAt = S.day() end
  end)
  hear("custody", function(v)
    if v.on and my.state == "on" and not my.paused and not my.arrested and my.ch > 1 and my.ch < LAST then
      my.arrested, my.stain = true, my.n.good
      between("arrest")
    end
  end)
  hear("homes", function(v)
    if not tonumber(v.count) then return end
    local k = type(v.kinds) == "table" and v.kinds or {}
    own.homes, own.house = v.count, (k.flat or 0) + (k.house or 0) + (k.villa or 0)
    own.land = (k.dock or 0) + (k.boathouse or 0) + (k.hangar or 0) + (k.airstrip or 0) + (k.helipad or 0) + (k.plot or 0) + (k.shop or 0) + math.max(0, v.count - 1)
  end)
  hear("business_state", function(v) own.shops, own.worth = tonumber(v.count) or 0, tonumber(v.worth) or 0 end)
  hear("taxi_firm", function(v) heard.taxi = true own.taxi = v.open and 1 or 0 end)
  hear("work", function(v) local best = 0 for _, r in pairs(type(v.ranks) == "table" and v.ranks or {}) do best = math.max(best, tonumber(r) or 0) end own.rank = best end)
  hear("job", function(v) own.steady = own.steady or {} own.steady[tostring(v.who)] = v.has == true or nil end)
  hear("craft", function(v) if type(v.list) == "table" and (v.kind == "boat" or v.kind == "plane") then own[v.kind .. "s"] = #v.list end end)

  -- ---------------------------------------------------------------- the people in the app Contacts
  function W.act(act)                             -- a row of the phone or an answer in Contacts
    act = tostring(act)
    if act == "begin" then W.begin() elseif act == "pause" then W.pause(true) elseif act == "goon" then W.pause(false) elseif act == "pass" then W.pass() elseif act == "where" then W.where()
    elseif act == "settle" then W.settle() elseif act == "write" then W.letters() elseif act == "yes" or act == "no" then W.help(act == "yes") elseif act:find("^tin:%d+$") then W.tin(tonumber(act:sub(5)))
    elseif act:find("^o:") then W.answer(act:sub(3)) end
  end
  function W.contacts()
    local list = {}
    if not active() then return list end
    if my.state == "after" then
      local x, acts = W.waiting(), {}
      if x then acts = {{act = "yes", text = "I pay it", right = money(x.cost), why = not has(x.cost) and "Not enough money" or nil}, {act = "no", text = "Not this time"}} end
      for _, v in ipairs({100, 1000}) do acts[#acts + 1] = {act = "tin:" .. v, text = "Put something into the tin", right = money(v), why = not has(v) and "Not enough money" or nil} end
      return {{id = "way:consuelo", name = person("consuelo").name, sub = person("consuelo").sub, say = x and x.text or nil, acts = acts}}
    end
    local who = my.phase == "ask" and whoAsks() or whoOpens()
    if not NAMES[who] then
      local acts = {}
      if (my.phase == "ask" or my.ch == LAST) and my.place and not my.hurt[who] then acts[1] = {act = "where", text = "Where are you?"} end
      for _, o in ipairs(W.options()) do acts[#acts + 1] = {act = "o:" .. o.id, text = o.text, right = o.right, why = o.why, confirm = o.right and "Pay " .. o.right .. "?" or nil} end
      list[1] = {id = "way:" .. who, name = person(who).name, sub = person(who).sub, say = my.phase == "ask" and join(pieces(chapter().ask.text)) or chapter().goal, acts = acts}
    end
    if my.debt and who ~= "vane" then list[#list + 1] = {id = "way:vane", name = person("vane").name, sub = person("vane").sub, acts = {{act = "settle", text = "Give him his money back", right = money(my.debt.sum), why = not has(my.debt.sum) and "Not enough money" or nil}}} end
    return list
  end
  vh.on("contacts_ask", function() vh.emit("contacts", {from = ID, list = W.contacts()}) end)
  hear("contact_call", function(v) if v.from == ID and tostring(v.id):find("^way:") then W.act(v.act) end end)

  function W.my() return my end
  function W.stand() return stand end
  function W.ending() return (my.state == "after" and "after") or my.ch == LAST and my.phase == "open" and "evening" or nil end
  function W.openText() return join(pieces(chapter().open)), person(whoOpens()).name end
  function W.askText() return join(pieces(chapter().ask.text)) end
  function W.sign()                               -- the page is written anew when this changes
    local s = {my.state, tostring(my.ch), tostring(my.phase), tostring(my.paused), tostring(my.debt and my.debt.sum), tostring(my.settled), tostring(my.place and my.place.name), tostring(whose.now()), tostring(W.mayPass()), tostring(#(my.titles or {}))}
    if my.after then s[#s + 1] = my.after.tin .. tostring(my.after.open) .. my.after.next end
    for k in pairs(my.things or {}) do s[#s + 1] = k end
    if my.state == "on" and my.phase == "open" then for _, w in ipairs(chapter().ways) do s[#s + 1] = tostring(W.open(w)) end end
    return table.concat(s, "|")
  end
  function W.wayText(w)                           -- "2 of 8", "$1,200 of $3,000", or what to switch on
    if not W.open(w) then return nil, w.say end
    local v, need = W.at(w)
    return w.unit and money(v) .. " of " .. money(need) or need == 1 and "not yet" or math.floor(v) .. " of " .. need
  end
  vh.on("player_spawned", function() stand = {} end)
  vh.on_stop(function() dismiss() save() end)
  return W
end

-- Friends, second file: who they are. A nature, a job, two likes and a birthday, favours in both directions, the last five things you
-- did together, small decisions at a meeting, somebody they introduce, and the way from a friend to your crew.
--   local W = load(vh.read_file("who.lua"), "=friends-who")()(vh, S, C)        C: what main.lua hands over, see there
-- Events: "night_ask" -> "night_friends" {list = {{name, model, v, likes, job}}}; "night_on" {on, names}, "night_over" {names, good, what} from
-- An evening out; "crew_add" {who, name, model, trade} -> "crew_added" {who, ok, why}; "known_add" when your own list is full.
return function(vh, S, C)
  local W = {}
  local function log(...) vh.log("friends: " .. string.format(...)) end
  local say = C.say
  W.NATURES = {"cheerful", "quiet", "proud", "reliable", "wild"}
  -- what they do, what they can do for you, and the trade they would have in your crew (Driver, Medic, Talker, Shooter)
  W.JOBS = {
    {"mechanic", "repairs the car you sit in for a third of the price", 1}, {"nurse", "patches you up and leaves you two bandages", 2}, {"barkeeper", "pours you something and listens", 3},
    {"paralegal", "talks two points off your driving licence", 3}, {"cook", "brings you a hot meal", 4}, {"teacher", "helps you to calm down", 3},
  }
  W.LIKES = {{"food", "eating out"}, {"fun", "going out"}, {"sight", "a good view"}, {"range", "shooting"}, {"stadium", "races and matches"}, {"cars", "fast cars"}, {"presents", "presents"}, {"talk", "long talks"}}

  -- ---------------------------------------------------------------- who they are
  function W.fit(f)                               -- everybody has these; who came from an older version gets them now
    if not W.NATURES[f.nature] then f.nature = math.random(#W.NATURES) end
    if not W.JOBS[f.job] then f.job = math.random(#W.JOBS) end
    if type(f.likes) ~= "table" or not W.LIKES[f.likes[1]] or not W.LIKES[f.likes[2]] or f.likes[1] == f.likes[2] then
      local a = math.random(#W.LIKES)
      f.likes = {a, (a + math.random(#W.LIKES - 1) - 1) % #W.LIKES + 1}
    end
    if math.type(f.birthday) ~= "integer" then f.birthday = S.day() + math.random(4, 16) end
    while f.birthday < S.day() - 1 do f.birthday = f.birthday + 365 end
    if type(f.log) ~= "table" then f.log = {} end
    return f
  end
  function W.likes(f, what) W.fit(f); return W.LIKES[f.likes[1]][1] == what or W.LIKES[f.likes[2]][1] == what end
  function W.about(f)
    W.fit(f)
    local days = f.birthday - S.day()
    return W.JOBS[f.job][1] .. ", " .. W.NATURES[f.nature] .. ". Likes " .. W.LIKES[f.likes[1]][2] .. " and " .. W.LIKES[f.likes[2]][2] ..
      (days == 0 and ". Has a birthday today" or days > 0 and days <= 30 and ". Birthday in " .. days .. " days" or "")
  end
  function W.remember(f, text)                    -- the last five things
    W.fit(f)
    table.insert(f.log, 1, {text = text, day = S.day()})
    f.log[6] = nil
    C.save()
  end
  function W.memory(f)
    W.fit(f)
    local x = f.log[math.random(math.max(1, #f.log))]
    if not x then return nil end
    local ago = S.day() - (tonumber(x.day) or 0)
    return (ago <= 0 and "Earlier today" or ago == 1 and "Yesterday" or ago .. " days ago") .. " " .. x.text
  end
  function W.dates() for _, f in ipairs(C.friends()) do W.fit(f); if f.birthday >= S.day() then S.date("bday-" .. f.name, f.name .. "'s birthday", f.birthday, 12) end end end
  vh.on("date_ask", W.dates)
  function W.present(f) local d = W.fit(f).birthday == S.day(); if d then f.wished = S.day(); W.remember(f, "you thought of the birthday") end return d and 6 or W.likes(f, "presents") and 2 or 0 end

  -- ---------------------------------------------------------------- what the job is good for: once in three game days
  function W.favour(f)
    W.fit(f)
    local job, me = W.JOBS[f.job][1], S.me()
    if f.v < 35 then return say(f.name .. " does not know you well enough (35 of 100)") end
    if (f.favour or -9) > S.day() - 3 then return say(f.name .. " did you a favour a short while ago") end
    if not me or not S.free() then return say(C.notNow and C.notNow() or "not now") end
    local text
    if job == "mechanic" then
      local car = S.car(me)
      if not car then return say("sit in the car that needs " .. f.name) end
      if vh.native("VEHICLE::GET_VEHICLE_BODY_HEALTH", car) >= 0.999 and vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car) >= 0.999 then return say("there is nothing to repair") end
      local ok, why = vh.cash_take(S.cost(80))
      if not ok then return say("not paid: " .. tostring(why)) end
      vh.emit("expense", {from = "friends", what = "a repair", sum = S.cost(80), kind = "car"})
      vh.native("VEHICLE::SET_VEHICLE_FIXED", car)
      text = "repairs your car for $" .. S.cost(80)
    elseif job == "nurse" then
      local most = vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", me, false)
      if most > 0 and vh.native("ENTITY::GET_ENTITY_HEALTH", me) < most * 0.8 then vh.native("ENTITY::SET_ENTITY_HEALTH", me, math.floor(most * 0.8), nil, false, false) end
      if vh.has("give_item") then vh.give_item(0xA059B91C, 2) end                    -- Gauze, the bandage of Injuries
      vh.emit("medicine", {cold = 24})
      text = "patches you up"
    elseif job == "barkeeper" then vh.emit("fed", {drink = 0.5}); vh.emit("calm", {by = 0.15}); text = "pours you something without alcohol and listens"
    elseif job == "paralegal" then vh.emit("points_gone", {points = 2}); text = "wrote a letter: two points less on your licence, if there were any"
    elseif job == "cook" then vh.emit("fed", {food = 0.6, drink = 0.2}); text = "brings you a hot meal"
    else vh.emit("calm", {by = 0.35}); text = "talks with you until you are calm" end
    f.favour = S.day()
    log("a favour of the %s", job)
    say(f.name .. " " .. text)
    W.remember(f, "I helped you out")
    C.grow(f, -2)
  end

  -- ---------------------------------------------------------------- what they ask of you: ten real minutes for it
  W.ASKS = {
    {id = "station", text = "I am at the police station. Long story. Can you get me?", yes = "On my way", done = "you got me from the station", kinds = {"police"}},
    {id = "ride", text = "My car does not start and I have to be somewhere. Can you drive me?", yes = "I'll drive you", done = "you drove me when my car was dead"},
    {id = "move", text = "I am moving house and nobody comes. Do you have an hour and a car?", yes = "I'll help", done = "you helped me move", load = 40},
    {id = "money", text = "I need $150 until the day after tomorrow. You get $170 back.", yes = "Here you are", done = "you lent me money", price = 150},
  }
  local asked, police, nextAsk, nextPolice = nil, {}, 0, 0
  local function loan() return math.max(50, math.min(500, math.tointeger(tonumber(C.cfg() and C.cfg().loan)) or 150)) end      -- the setting; $20 more comes back
  vh.on("place_found", function(_, v)
    if type(v) == "table" and v["for"] == "friends-police" and type(v.list) == "table" then police = v.list end
    if type(v) == "table" and v["for"] == "friends-more" and type(v.list) == "table" then W.more = v.list end
  end)
  W.more = {}
  local function road(from, far)
    for _ = 1, 10 do
      local a = math.random() * 2 * math.pi
      local r = vh.road_near({x = from.x + math.cos(a) * far, y = from.y + math.sin(a) * far, z = from.z})
      if r and S.far(r, from) > far * 0.6 and S.far(r, from) < far * 1.6 then return r end
    end
  end
  W.road = road
  local function back(f)                          -- what you lent comes back
    local sum = f.owes.sum
    if not vh.cash_add(sum) then return false end
    f.owes = nil
    vh.emit("untaxed", {amount = sum, what = "back from " .. f.name})
    say(f.name .. " brings back the money, $" .. sum)
    return true
  end
  -- What a friend owes you does not leave with them: when the name goes from the list (no friendship left, the number deleted, hired
  -- for the crew), the sum waits here until it fits into the wallet of the one of the two who lent it.
  local debts, nextDebt = vh.store.get("debts", {}), 0      -- {{name, sum, who, day}}
  if type(debts) ~= "table" then debts = {} end
  local function settle()
    for i = #debts, 1, -1 do
      local d = debts[i]
      local sum = type(d) == "table" and tonumber(d.sum)
      if not sum or sum <= 0 then table.remove(debts, i) vh.store.set("debts", debts)
      elseif (not d.who or d.who == S.keep(S.me()) or (tonumber(d.day) or 0) + 14 <= S.day()) and vh.cash_add(sum) then
        table.remove(debts, i)
        vh.store.set("debts", debts)
        vh.emit("untaxed", {amount = sum, what = "back from " .. tostring(d.name)})
        say(tostring(d.name) .. " brings back the money, $" .. sum)
      end
    end
  end
  function W.leaves(f)                            -- main.lua says it before the name goes
    if type(f.owes) ~= "table" then return end
    debts[#debts + 1] = {name = f.name, sum = f.owes.sum, who = f.owes.who, day = f.owes.day}
    f.owes = nil
    vh.store.set("debts", debts)
    nextDebt = 0
  end
  function W.agree(f, a, sum)                     -- you said yes; sum: what they named when they asked
    if a.price then
      sum = sum or loan()
      local ok, why = vh.cash_take(sum)
      if not ok then C.grow(f, -1); return say("not paid: " .. tostring(why)) end
      vh.emit("untaxed", {amount = -sum, what = "lent to " .. f.name})      -- it comes back
      f.owes = {sum = sum + 20, day = S.day() + 2, who = S.keep(S.me())}
      W.remember(f, a.done)
      return C.grow(f, 6)
    end
    local here = S.pos(S.me())
    local spot, place
    if a.kinds and police[1] then
      local r = vh.road_near({x = police[1].x, y = police[1].y, z = here.z})
      if r and S.far(r, police[1]) < 90 then spot, place = r, police[1].name end
    end
    spot = spot or road(here, 350)
    local to = spot and (road(spot, 700) or road(spot, 400) or road(spot, 330))      -- the game knows roads about 400 m around you
    if not to then return say("no road to it from here") end
    C.start(f, spot, place, {ask = a, to = {x = to.x, y = to.y, z = to.z}, load = a.load}, 600000)
  end
  function W.ask(f, a)
    asked = {f = f, ask = a}
    local sum = a.price and loan()
    local text = sum and "I need $" .. sum .. " until the day after tomorrow. You get $" .. sum + 20 .. " back." or a.text
    asked.panel = vh.call{name = f.name, text = text, yes = a.yes, no = "Not today", seconds = 25, on_answer = function(id, why)
      asked = nil
      if not C.index(f) then return end
      if id == "yes" then return W.agree(f, a, sum) end
      if id == "no" then C.grow(f, -1); say(f.name .. ": \"I understand\"") end
    end}
    if not asked.panel then asked = nil return false end
    return true
  end
  -- The way with them: load the car, drive, get out. true: the meeting is taken care of here.
  function W.errand(m, p, here, now)
    local e = m.errand
    if not e then return false end
    if e.load then
      local car = S.car(p)
      if not e.told then e.told = true; say(m.f.name .. ": \"The boxes stand here. Bring the car next to me\"") end
      if car and S.far(S.pos(car), m.spot) < 25 and vh.native("ENTITY::GET_ENTITY_SPEED", car) < 1 then e.load = e.load - 0.5 end
      if e.load <= 0 then e.load = nil; say(m.f.name .. ": \"That is all of it. Let's go\"") end
      return false
    end
    if not e.mark then
      e.mark = true
      C.mark(e.to, m.f.name .. "'s place")
      say(m.f.name .. ": \"Take me home? It is on your map\"")
    end
    if S.far(here, e.to) < 30 and S.far(S.pos(m.ped), here) < 25 then
      local f = m.f
      W.remember(f, e.ask.done)
      f.times = (f.times or 0) + 1
      C.part(f.name .. ": \"I will not forget that. Thank you\"")
      S.deed("favour", {points = 1, who = f.name})
      C.grow(f, 10)
      return true
    end
    return false
  end
  function W.failed(f) C.grow(f, -8) end          -- you said yes and did not come

  -- ---------------------------------------------------------------- at a meeting: two small decisions
  local ASK = {
    food = {{"What do we have?", {"The biggest plate they have", 1, "food"}, {"Something light", 0}, {"You choose for me", 1}}, {"Who pays?", {"This one is on me, $25", 3, nil, 25}, {"Everybody for themselves", 0}, {"You invited me", -1}}},
    fun = {{"Dance or bar?", {"Dance", 1, "fun"}, {"Bar, and tell me everything", 1, "talk"}, {"I only watch", 0}}, {"One more round?", {"On me, $20", 2, nil, 20}, {"Water for me", 1}, {"I should go", -1}}},
    sight = {{"What do you think when you see that?", {"That I should do this more often", 1, "sight"}, {"That somebody owns it", 0}, {"That I am hungry", 0, "food"}}, {"Take a picture of me?", {"Smile", 2}, {"Only with both of us", 2}, {"My battery is empty", -1}}},
    range = {{"First shot for ten dollars?", {"You are on, $10", 2, "range", 10}, {"I would only win", 1}, {"I do not bet", 0}}, {"How was that for a beginner?", {"You were born for it", 2}, {"Breathe out before you pull", 1}, {"I stood behind you for a reason", -1}}},
    stadium = {{"Who wins today?", {"The one at the back", 1, "stadium"}, {"The loudest one", 1, "cars"}, {"Whoever paid the most", 0}}, {"Something to drink while we watch?", {"Two, on me, $15", 2, nil, 15}, {"Later", 0}, {"I do not want to miss anything", 1, "stadium"}}},
  }
  W.questions = ASK
  function W.decide(m, number)
    local f, kind = m.f, m.place and m.place.kind
    local q = kind and ASK[kind] and ASK[kind][number]
    if not q or m.panel or C.cfg().content == false then return end
    local options = {}
    for i = 2, 4 do options[#options + 1] = {id = tostring(i), text = q[i][1]} end
    m.panel = vh.talk{ped = m.ped, name = f.name, text = q[1], seconds = 40, options = options, on_answer = function(id)
      m.panel = nil
      local o = q[tonumber(id) or 0]
      if not o or C.meet() ~= m then return end
      if o[4] then
        local ok = vh.cash_take(o[4])
        if not ok then return say("you do not have that much with you") end
        vh.emit("expense", {from = "friends", what = "treating " .. f.name, sum = o[4]})
      end
      local by = o[2] + (o[3] and W.likes(f, o[3]) and 2 or 0)
      if o[3] == "food" then vh.emit("fed", {food = 0.2}) end
      if by ~= 0 then C.grow(f, by) end
      say(f.name .. (by >= 3 and " beams at you" or by > 0 and " likes that" or by == 0 and " nods" or " looks away"))
    end}
  end
  function W.memoryLine(m)                        -- half a minute in: what you did before
    if m.recalled or math.random(100) > 60 then m.recalled = true return end
    m.recalled = true
    local t = W.memory(m.f)
    if t then say(m.f.name .. ": \"" .. t .. ". I thought about it\"") end
  end
  -- The end of a meeting: once, a good friend introduces somebody.
  function W.introduce(f)
    if f.introduced or f.v < 60 then return end
    local key = S.passer()
    if not key then return end
    f.introduced = true
    C.save()
    vh.call{name = f.name, text = "There is somebody you should get to know. Shall I give them your number?", yes = "Do that", no = "Better not", seconds = 25, on_answer = function(id)
      if id ~= "yes" then return end
      if not C.add(string.format("0x%X", key), 30) then
        vh.emit("known_add", {from = "friends", name = C.freeName(), model = string.format("0x%X", key), note = "introduced by " .. f.name})
        say("six are enough: they are among the people you know now")
      end
    end}
  end

  -- ---------------------------------------------------------------- from a friend to your crew
  local hire
  function W.hire(f)
    W.fit(f)
    if f.v < 75 then return say(f.name .. " would not work for you yet (75 of 100)") end
    hire = {f = f, who = "friends:" .. f.name}
    local mine = hire
    vh.emit("crew_add", {who = hire.who, name = f.name, model = f.model, trade = W.JOBS[f.job][3]})
    vh.after(1500, function() if hire == mine then hire = nil; say("the mod Crew is off") end end)
  end
  vh.on("crew_added", function(_, v)
    if type(v) ~= "table" or not hire or v.who ~= hire.who then return end
    local f = hire.f
    hire = nil
    if v.ok and f.owes then back(f) end           -- the list of the crew knows no debts; a full wallet: it waits (W.leaves)
    if v.ok then C.forget(f, "works for you now: see the mod Crew") else say(f.name .. " cannot join: " .. tostring(v.why)) end
  end)

  -- ---------------------------------------------------------------- An evening out, the day
  local night = false
  function W.night() return night end
  vh.on("night_ask", function()
    local list, m = {}, C.meet()                  -- in a storm nobody goes out; here: with the player already
    if C.storm() then return vh.emit("night_friends", {list = list}) end
    for _, f in ipairs(C.friends()) do W.fit(f); if f.v >= 25 then list[#list + 1] = {here = m and m.met and m.f == f or nil, name = f.name, model = f.model, v = f.v, job = W.JOBS[f.job][1], likes = {W.LIKES[f.likes[1]][1], W.LIKES[f.likes[2]][1]}} end end
    table.sort(list, function(a, b) return a.v > b.v end)
    vh.emit("night_friends", {list = list})
  end)
  vh.on("night_on", function(_, v) night = type(v) == "table" and v.on == true end)
  vh.on("night_over", function(_, v)
    if type(v) ~= "table" or v.from ~= "home" then night = false end      -- a party at your home is no evening out
    if type(v) ~= "table" or type(v.names) ~= "table" then return end
    if type(v.dead) == "string" then for _, f in ipairs(C.friends()) do if f.name == v.dead then C.died(f, v.you == true) break end end end
    for _, name in ipairs(v.names) do
      for _, f in ipairs(C.friends()) do
        if f.name == name and v.hurt == name then C.hurt(f) break end
        if f.name == name then
          f.times, f.day = (f.times or 0) + 1, C.day()
          W.remember(f, type(v.what) == "string" and v.what:sub(1, 80) or "we were out all night")
          if v.excused == true then C.save() else C.grow(f, v.good == false and -3 or 8) end      -- hospital, a cell: they know why
          break
        end
      end
    end
  end)
  local lastDay
  function W.step(now)                            -- once a second
    local today = S.day()
    if lastDay ~= today then
      lastDay = today
      for _, f in ipairs(C.friends()) do
        W.fit(f)
        if f.birthday == today - 1 and f.wished ~= today - 1 then f.wished = today - 1; C.grow(f, -3); say(f.name .. " had a birthday yesterday, and you said nothing") break end
        local o = f.owes                          -- to the one of the two who lent it; after two weeks to whoever is there (you may look different now)
        if o and o.day <= today and (not o.who or o.who == S.keep(S.me()) or o.day + 14 <= today) then back(f) end
      end
      C.save()
      W.dates()
    end
    if #debts > 0 and now >= nextDebt and S.me() and S.free() then nextDebt = now + 10000 settle() end
    if nextAsk == 0 then nextAsk, nextPolice = now + 1500000, now + 60000 end
    if now >= nextPolice then nextPolice = now + 300000; vh.emit("place_find", {["for"] = "friends-police", kinds = {"police"}, from = 0, to = 2500, most = 1}) end
    if now < nextAsk or C.cfg().asks == false or night or asked or C.meet() or C.calling() or C.storm() or #C.friends() == 0 or S.hour() < 9 or not S.mayCall(15) then return end
    nextAsk = now + 1500000 + math.random(0, 900) * 1000
    local f = C.friends()[math.random(#C.friends())]
    if C.sore(f) then return end                  -- nobody asks a favour of whoever hit them
    W.fit(f)
    local a = W.ASKS[math.random(#W.ASKS)]
    if a.price and (f.owes or (vh.cash() or 0) < loan()) then a = W.ASKS[2] end
    if W.ask(f, a) then S.called() end
  end
  -- What to do when you meet: the places of the two extra kinds come with their own question to Map markers.
  W.EXTRA = {range = {ask = "Let's shoot at something that does not shoot back", there = "Not bad. Your turn", food = 0, drink = 0, calm = 0.2},
             stadium = {ask = "There is something on at the track. Come and watch", there = "Did you see that?", food = 0.1, drink = 0.1, calm = 0.25}}
  function W.look() vh.emit("place_find", {["for"] = "friends-more", kinds = {"range", "stadium"}, from = 90, to = 3000, most = 6}) end
  function W.with()
    local m = C.meet()
    local on = m ~= nil and m.met == true
    vh.emit("with", {from = "friends", kind = "friend", n = on and 1 or 0, seats = on and 1 or 0, names = {on and m.f.name or nil}})
  end
  vh.on("with_ask", W.with)
  return W
end

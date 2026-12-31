-- Partner, second file: somebody to live with. A mood from 0 to 100, sentences for the place, the hour and the moment, one wish a
-- game day, a life at your home, a quarrel and making up, and a colleague on your shifts.
--   local L = load(vh.read_file("life.lua"), "=partner-life")()(vh, S, C)      C: what main.lua hands over, see there
return function(vh, S, C)
  local L = {}
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log("partner: " .. string.format(...)) end
  local function say(text) vh.notify(C.name() .. ": " .. text) end
  local h = vh.store.get("heart", {})             -- {mood, since, seen, wish = {kind, day, left, told}, away, called, rent, gift}
  h.mood = math.max(0, math.min(100, tonumber(h.mood) or 60))
  local function save() vh.store.set("heart", h) end
  function L.heart() return h end
  function L.word(v) return v >= 85 and "in love with life" or v >= 60 and "happy" or v >= 40 and "all right" or v >= 25 and "disappointed" or "angry" end
  function L.change(by, why)
    local was = h.mood
    h.mood = math.max(0, math.min(100, h.mood + by))
    if math.floor(was) ~= math.floor(h.mood) then log("mood %d to %d: %s", math.floor(was), math.floor(h.mood), why or "?") end
    save()
  end

  -- ---------------------------------------------------------------- the moment
  local m, bleed, bleedAt = {}, 0, -1e9           -- what is true just now
  vh.on("wounds", function(_, v) if type(v) == "table" then bleed, bleedAt = tonumber(v.bleed) or 0, vh.ticks() end end)
  local body, bodyAt = {}, -1e9
  vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
  local moved, hitAt, lastSpeed = 0, -1e9, 0
  local function look(me)
    local hour, car = S.hour(), S.car(me)
    local speed = car and n("ENTITY::GET_ENTITY_SPEED", car) or 0
    if car and lastSpeed - speed > 9 then hitAt = vh.ticks() end      -- from 35 kph to nothing within a second
    lastSpeed = speed
    local fresh = vh.ticks() - bodyAt < 8000
    m = {car = car ~= nil, fast = speed > 33, slow = car and speed < 14 and speed > 2, bump = vh.ticks() - hitAt < 4000, night = hour >= 23 or hour < 5, morning = hour >= 5 and hour < 10,
         evening = hour >= 18 and hour < 23, noon = hour >= 11 and hour < 15, rain = n("MISC::GET_RAIN_LEVEL") > 0.15, stars = n("PLAYER::GET_PLAYER_WANTED_LEVEL", me),
         beach = S.area():lower():find("beach") ~= nil or n("ENTITY::IS_ENTITY_IN_WATER", me) == true, hurt = vh.ticks() - bleedAt < 8000 and bleed > 0,
         dirty = fresh and (tonumber(body.look) or 100) < 35, drunk = fresh and (tonumber(body.drunk) or 0) > 30, speed = speed}
    m.wanted, m.foot, m.day = m.stars > 0, not m.car, not m.night
    m.poor, m.rich = (vh.cash() or 0) < 50, (vh.cash() or 0) > 10000
    m.home = L.homeNear and L.homeNear(S.pos(me), 40) ~= nil
    m.low, m.high = h.mood < 40, h.mood >= 70
    m.free = not m.wanted and not m.hurt
    return m
  end
  function L.moment() return m end

  -- what has to be true for it (all of the words), and what they say
  local LINES = {
    {"hurt", "You are bleeding. Sit down, let me see"}, {"hurt", "Stay with me. Look at me"}, {"hurt", "We need somebody who can stitch that"},
    {"wanted", "Tell me this was not your plan"}, {"wanted car", "Left. No, the other left"}, {"wanted foot", "Do not run. Fine, run"}, {"wanted", "If they ask, I have never seen you before"},
    {"wanted night", "At least they have trouble seeing us in the dark"}, {"wanted low", "And that is exactly what I meant yesterday"},
    {"bump", "The paint. Not my paint, but still"}, {"bump", "Was that the kerb or a person?"}, {"bump high", "I have still never felt so alive"},
    {"fast car", "I like it when you drive like that. Do not tell anybody"}, {"fast car rain", "The road is wet. Only saying"}, {"fast car low", "Slow down. Please"}, {"fast car night", "Watch the lights, they come faster than you think"},
    {"slow car free", "I could walk beside you, we would talk better"}, {"car free", "This song. Turn it up"}, {"car free evening", "Let's take the long way"}, {"car free morning", "Coffee first, then the world"},
    {"car free rain", "Rain on the roof. I could sit here for hours"}, {"car free high", "Wherever you are going, I am in"}, {"car free noon", "Is there something to eat on the way?"},
    {"beach free", "Smell that? Salt and sun cream"}, {"beach free evening", "Let's stay until the sun is gone"}, {"beach free foot", "Take your shoes off, just this once"}, {"beach night free", "At night the sea is louder"},
    {"beach free rain", "Only we would be at the beach in this weather"}, {"beach free morning", "Nobody here yet. The whole beach is ours"},
    {"night foot free", "Do you hear that? Nothing. I like it"}, {"night free", "We should be in bed"}, {"night free high", "The best things happen after midnight. The worst ones too"},
    {"night free low", "I am tired, and not only from walking"}, {"morning free", "You look like you have not slept"}, {"morning free high", "Good morning, you"},
    {"morning foot free", "I like the city before it is awake"}, {"noon free", "I am hungry. You are too, you only have not noticed"}, {"noon foot free", "Too hot. Shade, now"},
    {"evening free", "What are we doing tonight?"}, {"evening foot free", "Look at that sky"}, {"evening free high", "I would not want to be anywhere else"},
    {"rain foot free", "I am getting wet, and it is your fault"}, {"rain foot free high", "Dance with me. In the rain, yes"}, {"rain foot free low", "Of course it rains. Of course"},
    {"home free", "It is good to be home"}, {"home free low", "We should talk, before we go in"}, {"home evening free", "You cook, I complain?"},
    {"poor free", "We could sell something. Not me"}, {"poor free high", "We have no money and I do not mind"}, {"rich free", "Do you know what we could buy with that?"}, {"rich free low", "All that money, and still that face"},
    {"dirty free", "When did you last take a shower? Honestly"}, {"dirty free high", "You smell like work. I will survive it"}, {"drunk", "You had enough. I count, you know"}, {"drunk high", "You are funny when you are drunk. Up to a point"},
    {"free high", "I am happy. I only wanted to say it"}, {"free high foot", "Give me your hand. No reason"}, {"free", "Tell me something I do not know about you"}, {"free foot", "Slower. We are not on the run"},
    {"free foot day", "That one there has the same jacket as you"}, {"free low", "I am still here. Do not take it for granted"}, {"free low foot", "You have not asked how I am"}, {"free day", "Sometimes I wonder what we would do with a normal job"},
    {"free", "My mother asked about you. I said you are in logistics"}, {"free", "If you could live anywhere, where would it be?"}, {"free", "I read that people blink less when they lie. Look at me"}, {"free", "We never took a picture of us two"},
    {"free foot", "Somebody is grilling around here. Follow the smell"}, {"free foot", "Do you always look behind you, or only with me?"}, {"free day", "Everybody is in such a hurry here"}, {"car free", "You know the way, or do you only pretend?"}, {"car free", "Mind the pedestrians. They do not mind you"},

  }
  L.lines = LINES
  function L.fits(when) for word in when:gmatch("%a+") do if not m[word] then return false end end return true end
  local said, turn, nextLine = {}, 0, 0           -- sentence -> when it was said last
  function L.line()                               -- the one not heard for the longest time, and of those the closest to the moment
    local best, old, most = {}, nil, 0
    for i, l in ipairs(LINES) do
      if L.fits(l[1]) then
        local _, words = l[1]:gsub("%a+", "")
        local at = said[i] or 0
        if not old or at < old or at == old and words > most + 1 then best, old, most = {i}, at, words
        elseif at == old and words >= most - 1 then best[#best + 1], most = i, math.max(most, words) end
      end
    end
    if #best == 0 then return nil end
    local i = best[math.random(#best)]
    turn = turn + 1
    said[i] = turn
    return LINES[i][2]
  end

  -- ---------------------------------------------------------------- one wish a game day
  local WISHES = {
    {id = "eat", ask = "Let's eat something together today", kinds = {"food", "snack"}, stay = 60, hint = "Eat with your partner beside you, or stand at a place to eat for a minute"},
    {id = "sea", ask = "I want to see the sea today", stay = 60, hint = "A minute at a beach, or with your feet in the water"},
    {id = "walk", ask = "Come for a walk with me. No car, no hurry", stay = 240, hint = "Four minutes on foot side by side"},
    {id = "drive", ask = "Just drive me around. Gently", stay = 240, hint = "Four minutes in the car without hitting anything"},
    {id = "home", ask = "Let's be at home for once", stay = 60, home = true, hint = "A minute at the door of your home, or sleep there"},
    {id = "quiet", ask = "One quarter of an hour without sirens. Can you do that?", stay = 900, hint = "15 minutes together without a star"},
    {id = "fun", ask = "Take me somewhere people laugh", kinds = {"fun", "club", "stadium", "sight"}, stay = 60, hint = "A minute at a park, a club or a sight"},
  }
  L.wishes = WISHES
  local BY = {}
  for _, w in ipairs(WISHES) do BY[w.id] = w end
  local near, homes = {}, {}
  vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == "partner" and type(v.list) == "table" then near = v.list end end)
  vh.on("places", function(_, v)
    if type(v) ~= "table" or v.from ~= "Homes" or type(v.list) ~= "table" then return end
    homes = {}
    for _, x in ipairs(v.list) do if type(x) == "table" and tonumber(x.x) and tonumber(x.y) and not tostring(x.name):find("^For sale") then homes[#homes + 1] = x end end
  end)
  function L.homeNear(p, far) for _, x in ipairs(homes) do if S.far(p, x) < far then return x end end end
  function L.homes() return homes end
  function L.wish() return h.wish and h.wish.day == S.day() and BY[h.wish.kind] and h.wish or nil end
  function L.newWish(kind)
    if not kind then
      local t = {}
      for _, w in ipairs(WISHES) do if (not w.home or #homes > 0) and not (w.kinds and #near == 0 and w.id ~= "eat") and w.id ~= h.lastWish then t[#t + 1] = w.id end end
      kind = t[math.random(#t)]
    end
    h.wish, h.lastWish = {kind = kind, day = S.day(), left = BY[kind].stay}, kind
    save()
    say(BY[kind].ask)
  end
  local function fulfilled()
    local w = L.wish()
    if not w or w.done then return end
    w.done = true
    L.change(8, "the wish of the day")
    vh.emit("calm", {by = 0.15})
    say("That was exactly what I wanted. Thank you")
  end
  L.fulfilled = fulfilled
  local function wishStep(me, p, q)
    local w = L.wish()
    if not w or w.done then return end
    local together = S.far(p, q) < 15
    local ok = false
    if w.kind == "walk" then ok = together and m.foot and moved > 0.4
    elseif w.kind == "drive" then ok = together and m.car and m.speed > 4; if m.bump then w.left = BY.drive.stay end
    elseif w.kind == "quiet" then ok = together and not m.wanted; if m.wanted then w.left = BY.quiet.stay end
    elseif w.kind == "sea" then ok = together and m.foot and m.beach
    elseif w.kind == "home" then ok = L.homeNear(p, 25) ~= nil and together
    else for _, x in ipairs(near) do ok = ok or together and m.foot and S.far(p, x) < 25 and (w.kind == "eat") == (x.kind == "food" or x.kind == "snack") end end
    if ok then w.left = w.left - 1 end
    if w.left <= 0 then fulfilled() end
  end
  vh.on("fed", function(_, v)
    local w = L.wish()
    if type(v) == "table" and (tonumber(v.food) or 0) > 0.1 and C.partner() and w and w.kind == "eat" then fulfilled() end
  end)
  vh.on("slept", function() local w = L.wish(); if w and w.kind == "home" and #homes > 0 then fulfilled() end end)

  -- ---------------------------------------------------------------- what moves the mood
  vh.on("deed", function(_, v)
    if type(v) ~= "table" or not C.partner() then return end
    local p = tonumber(v.points) or 0
    if p >= 3 then L.change(3, "you did something good") elseif p <= -8 then L.change(-6, "that went too far") elseif p <= -3 then L.change(-3, "you did something bad") end
  end)
  vh.on("job_over", function(_, v)                -- a colleague on your shift: a tenth on top
    if type(v) ~= "table" or not C.partner() or C.cfg().colleague == false then return end
    if v.good == false then return v.why ~= "cut short" and L.change(-1, "a shift that went wrong") or nil end      -- called off: nobody's fault
    L.change(2, "a shift together")
    local sum = math.floor(math.min(500, (tonumber(v.pay) or 0) * 0.1) + 0.5)
    if sum >= 1 and (vh.cash_add(sum) or vh.bank_add(sum)) then
      vh.emit("income", {from = "partner", what = "a shift with " .. C.name(), sum = sum, kind = "wage", t = S.minute()})
      say("We are a good team. $" .. sum .. " more for two")
    end
  end)
  function L.fell() L.change(-10, "shot down beside you") end

  -- ---------------------------------------------------------------- a quarrel, and making up
  local panel
  local quarrelAt = 0                             -- not before: the game took the last question away
  function L.away() return (tonumber(h.away) or 0) > S.minute() end
  local function leave(minutes)
    h.away = S.minute() + minutes
    save()
    C.dismiss()
  end
  function L.quarrel()
    if panel then return end
    panel = vh.talk{ped = C.partner(), name = C.name(), text = "We cannot go on like this. You do not listen, you bring the police home, and I am only the one who runs along. Say something.", seconds = 45, options = {
      {id = "sorry", text = "You are right. I am sorry"}, {id = "promise", text = "One quiet day. I promise"}, {id = "back", text = "You are not easy either"}, {id = "go", text = "Then go"}}, on_answer = function(id, why)
      panel = nil
      -- A scene of the game, or they are gone: that is no answer. Until 2026-12-26 it counted as "Then go", and they were away for half a game day.
      if not id and (why == "scene" or why == "gone" or why == "unseen") then quarrelAt = vh.ticks() + 60000 return end
      vh.emit("calm", {by = -0.15})
      h.quarrel = S.day()
      log("the quarrel ended with %s", tostring(id))
      if id == "sorry" then h.mood = 40; say("All right. But show me")
      elseif id == "promise" then h.mood, h.promise = 45, S.day(); say("One day without sirens. I will count")
      elseif id == "back" then h.mood = 30; say("No. But I say it out loud"); leave(360)
      else h.mood = 20; say("I need some air"); leave(720) end
      save()
    end}
  end
  function L.makeUp()
    if panel then return end
    if h.mood >= 40 and not L.away() then return C.say("all is well between you two") end
    panel = vh.talk{name = C.name(), text = L.away() and "What do you want?" or "I am listening.", seconds = 45, options = {
      {id = "sorry", text = "I was wrong. Come home"}, {id = "flowers", text = "Flowers, and an apology", right = "$" .. S.cost(80)}, {id = "wait", text = "Later"}}, on_answer = function(id)
      panel = nil
      if id == "sorry" then
        if h.sorry == S.day() then return say("You said that this morning already") end
        h.sorry, h.away = S.day(), 0
        L.change(math.max(0, 40 - h.mood), "you said sorry")
        say("Fine. I am on my way")
      elseif id == "flowers" then
        local ok, why = vh.cash_take(S.cost(80))
        if not ok then return C.say("not paid: " .. tostring(why)) end
        vh.emit("expense", {from = "partner", what = "flowers for " .. C.name(), sum = S.cost(80), t = S.minute()})
        h.away = 0
        L.change(math.max(5, 55 - h.mood), "flowers")
        vh.emit("calm", {by = 0.1})
        say("They are beautiful. You idiot")
      end
      save()
    end}
  end
  function L.flowers()                            -- once a game day
    if h.gift == S.day() then return say("The last ones are still fresh") end
    local ok, why = vh.cash_take(S.cost(80))
    if not ok then return C.say("not paid: " .. tostring(why)) end
    vh.emit("expense", {from = "partner", what = "flowers for " .. C.name(), sum = S.cost(80), t = S.minute()})
    h.gift = S.day()
    local anniversary = L.anniversary()
    L.change(anniversary and 12 or 5, anniversary and "flowers on your day" or "flowers")
    say(anniversary and "You did not forget. You really did not forget" or "For me? What have you done?")
  end
  function L.anniversary() local d = h.since and S.day() - h.since or 0; return d > 0 and d % 7 == 0 end
  local function dates() if h.since then S.date("week", "A day for " .. C.name() .. " and you", h.since + ((S.day() - h.since) // 7 + 1) * 7, 18) end end
  vh.on("date_ask", dates)

  -- ---------------------------------------------------------------- at home: they wait at the door, call, and pay their part
  local door, doorAt, wasFar = nil, -1e9, true    -- the person at the door
  function L.door() return door end
  function L.greeting()
    if L.anniversary() and h.gift ~= S.day() then return "Do you know what day it is?" end
    if h.mood >= 70 then return m.night and "I stayed awake for you" or "There you are. I missed you" end
    if h.mood >= 40 then return m.night and "It is late. Come in" or "You are back. How was it?" end
    return "Oh. You"
  end
  local function atDoor(me, now)
    if door and (door.over or not S.alive(door.ped)) then door = nil end
    local p = S.pos(me)
    local x = L.homeNear(p, 90)
    if not x then wasFar = true end
    if door then
      if not door.hello and S.far(S.pos(door.ped), p) < 7 then
        door.hello = true
        S.pose(door.ped, "wait")
        say(L.greeting())
        L.change(1, "you came home")
      end
      return
    end
    if not x or not wasFar or C.partner() or L.away() or C.cfg().live == false or now - doorAt < 300000 or S.far(p, x) < 14 or not S.free() then return end
    local at = {x = x.x, y = x.y, z = tonumber(x.z) or tonumber(x.ground) or p.z}
    if S.seen(at) and S.far(p, at) < 60 then return end
    doorAt, wasFar = now, false
    vh.after(0, function()
      local key = C.model()
      if not key then return end
      local q, why = S.person{model = key, at = at, heading = math.atan(-(p.x - at.x), p.y - at.y), pose = "arms", guest = true, name = C.name(), text = "Talk to " .. C.name(), stay = 240000, on_use = function(o)
        vh.talk{ped = o.ped, name = C.name(), text = L.greeting(), seconds = 30, options = {{id = "come", text = "Come along"}, {id = "in", text = "I only wanted to see you"}, {id = "wish", text = "What would you like to do today?"}}, on_answer = function(id)
          if id == "come" then S.leave(o, "comes along", "now"); door = nil; C.call()
          elseif id == "in" then L.change(o.kind and 0 or 1, "a kind word"); o.kind = true; say("Come to bed some time")
          elseif id == "wish" then if L.wish() then say(BY[L.wish().kind].ask) else L.newWish() end end
        end}
      end}
      door = q
      log("at the door: %s", q and "there" or why)
    end)
  end
  local coming, ringAt = false, -1e9
  local LIVED = 2400                              -- a share of the rent for a day that was lived: 40 minutes of play, not one slept away
  local lived = tonumber(vh.store.get("rent_lived", LIVED)) or LIVED
  -- once a minute, not every 20 s: each write of the store alone is a write to the disk
  vh.every(60000, function() if lived < LIVED and not vh.paused() then lived = lived + 60; vh.store.set("rent_lived", lived) end end)
  local function newDay()
    local today = S.day()
    if h.day == today then return end
    if h.day then
      if h.wish and h.wish.day == h.day and not h.wish.done and (h.together or 0) > 300 then L.change(-3, "the wish was forgotten") end
      if h.promise and h.promise < today then L.change(4, "a promise kept"); h.promise = nil end
      if h.seen and today - h.seen > 1 then L.change(-2, "a day without you") end
      if lived >= LIVED and C.cfg().rent ~= false and #homes > 0 and h.since and h.mood >= 40 and not L.away() and vh.mission() == false then
        local sum = S.wage(120)
        if vh.cash_add(sum) then
          lived = 0
          vh.store.set("rent_lived", 0)
          vh.emit("income", {from = "partner", what = "a part of the rent", sum = sum, kind = "rent", t = S.minute()})
          say("My part of the rent is on the table, $" .. sum)
        end
      end
    end
    h.day, h.together, h.called = today, 0, nil
    save()
    dates()
  end
  local CALLS = {{"It is quiet here without you. Shall I come along?", "Come along", "Not now"}, {"I am bored. Do you need company?", "Always", "Not now"}, {"I dreamt of you. Can I join you?", "Yes, come", "Later"}}
  local function phone(now, me)
    if C.partner() or door or h.called or not h.since or L.away() or C.cfg().calls == false or now - ringAt < 600000 or S.hour() < 8 or not S.mayCall() then return end
    ringAt = now
    if math.random(100) > 40 then return end
    local c = CALLS[math.random(#CALLS)]
    local id = vh.call{name = C.name(), text = c[1], yes = c[2], no = c[3], seconds = 25, on_answer = function(a)
      if a == "yes" then L.change(2, "you said yes"); coming = true elseif a == "no" then L.change(-1, "not now") end
    end}
    if id then h.called = true; save(); S.called() end
  end

  -- ---------------------------------------------------------------- the short right click
  function L.talk()
    local ped = C.partner()
    if not ped then return false end
    local w = L.wish()
    return vh.talk{ped = ped, name = C.name(), level = math.max(1, math.min(5, math.floor(h.mood / 20) + 1)), text = L.line() or "I am listening.", seconds = 30, options = {
      {id = "how", text = "How are you?"},
      {id = "nice", text = "I am glad you are here", why = h.nice == S.day() and "Once a game day" or nil},
      {id = "flowers", text = "These are for you", right = "$" .. S.cost(80), why = h.gift == S.day() and "Once a game day" or nil},
      {id = "wish", text = w and not w.done and "What was it you wanted today?" or "What would you like to do today?", why = w and w.done and "Done for today" or nil},
      {id = "home", text = "Go home for now"}}, on_answer = function(id)
      if id == "how" then C.say(C.name() .. " is " .. L.word(h.mood))
      elseif id == "nice" then h.nice = S.day(); L.change(2, "a kind word"); say("So am I")
      elseif id == "flowers" then L.flowers()
      elseif id == "wish" then if w then say(BY[w.kind].ask .. ". " .. BY[w.kind].hint) else L.newWish() end
      elseif id == "home" then C.dismiss() end
    end} ~= nil
  end

  -- ---------------------------------------------------------------- once a second
  local lastPos, askedAt, savedAt, minute = nil, -1e9, 0, 0
  function L.step(now)
    local me = S.me()
    if not me or not S.alive(me) then return end
    if now - askedAt > 60000 then
      askedAt = now
      vh.emit("places_ask", {})
      vh.emit("place_find", {["for"] = "partner", kinds = {"food", "snack", "fun", "club", "stadium", "sight"}, from = 0, to = 400, most = 20})
    end
    newDay()
    look(me)
    local ped = C.partner()
    local p = S.pos(me)
    moved = lastPos and S.far(p, lastPos) or 0
    lastPos = p
    if coming and not ped and S.free() and m.speed < 3 then coming = false; C.call() end
    if vh.has("mission") and vh.mission() ~= false then return end
    if not ped then atDoor(me, now); return phone(now, me) end
    if not h.since then h.since = S.day(); dates() end
    h.seen, h.together, minute = S.day(), (h.together or 0) + 1, minute + 1
    if minute >= 60 then                          -- a minute together
      minute = 0
      if m.wanted then L.change(-1, "the police again"); if h.promise then h.promise = nil; L.change(-12, "a promise broken") end
      elseif h.together % 300 < 60 then L.change(1, "time together") end
    end
    if now - savedAt > 30000 then savedAt = now; save() end
    if not L.wish() and h.together > 120 and S.free() and h.mood >= 25 then L.newWish() end
    wishStep(me, p, S.pos(ped))
    if h.mood < 25 and h.quarrel ~= S.day() and now >= quarrelAt and S.free() and not S.car(me) and not C.busy() then return L.quarrel() end
    if C.cfg().talks ~= false and now >= nextLine and not C.busy() then
      nextLine = now + math.random(240, 360) * 1000
      local text = L.line()
      if text then say(text) end
    end
  end
  vh.on("player_spawned", function() lastPos, door, coming, wasFar = nil, nil, false, true end)
  -- Somebody who lives with you gives their word for you, before a clerk or a judge ("vouch_ask" -> "vouch"): when you two get on, and
  -- not while they do not speak to you. The mood is the trust, and below 50 nobody counts it.
  vh.on("vouch_ask", function(_, v)
    if type(v) ~= "table" or v.id == nil or not h.since or h.mood < 50 or L.away() then return end
    vh.emit("vouch", {id = v.id, list = {{name = C.name(), from = "partner", trust = math.floor(h.mood)}}})
  end)
  function L.days() return h.since and math.max(0, S.day() - h.since) or nil end
  vh.on("day_ask", function() if h.since then vh.emit("day_line", {from = C.name(), text = L.away() and "is not speaking to you" or L.word(h.mood)}) end end)
  function L.stop() save() end
  return L
end

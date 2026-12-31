-- Friends, third file: what you say to each other. main.lua loads it after who.lua.
--   on the phone    after "a good talk": two or three lines with answers. What happened to you comes first, then what is on their mind
--   a worry         some days something is wrong with one of them. They ask what you would do, do it, and tell you a day or two later what
--                   came of it. It ends well or badly, and they remember which advice it was
--   together        at the place you meet they eat, dance or take a picture, and once in a meeting something small happens
--   for you         they vouch for you (event "vouch_ask"), and hold it against you when you let them down; they come when you are locked up,
--                   get you afterwards, and lend a hand in your shop (event "shop_help", answered by the part Shops)
-- No answer costs nothing, walking off neither. C: what main.lua hands over; W: who.lua.
return function(vh, S, C, W)
  local K = {}
  local say = C.say
  local function log(...) vh.log("friends: " .. string.format(...)) end
  local function on(k) return C.cfg()[k] ~= false end
  local function chance(p) return math.random(100) <= p end

  -- ---------------------------------------------------------------- what is on their mind: a line, answers, and where each leads
  -- An answer: {text, next line, chance in 100, next line otherwise}. A line with "good" or "bad" is the last one.
  K.WORRIES = {
    boss = {title = "Trouble at work", first = "start", lines = {
      start = {"My boss wants me to work on Sunday for nothing. What would you do?", {"Say no, and say it loud", "loud", 55, "cold"}, {"Do it once, then ask for a day off", "deal", 65, "used"}, {"Look for something better", "leave"}},
      cold = {"I said no. Now nobody at work talks to me.", {"Give them time", "thaw", 70, "fired"}, {"Tell them why you did it", "thaw"}},
      used = {"I worked that Sunday. Now I'm down for the next one as well.", {"Now say no", "loud", 70, "fired"}, {"Then leave, and leave proudly", "leave"}},
      leave = {"I wrote to three places. One of them wants to see me tomorrow. What do I say about the old boss?", {"The truth, in one sentence", "newjob", 75, "nojob"}, {"Nothing bad about anybody", "newjob"}},
      loud = {"I said no, and guess what: the others said no as well. Sunday is Sunday again.", good = "you told me to say no at work"},
      deal = {"I got the day off, and it was my idea. Thanks to you.", good = "your deal with my boss worked"},
      thaw = {"They talk to me again. One of them even said I was right.", good = "you told me to give them time"},
      newjob = {"I have the job! It starts on Monday, and there are no Sundays.", good = "you made me look for a better job"},
      nojob = {"They took somebody else. I'm still where I was.", bad = "the new job came to nothing"},
      fired = {"I'm out. He said I don't fit into the team.", bad = "I lost my job"}}},
    rent = {title = "The rent goes up", first = "start", lines = {
      start = {"My rent goes up by a third, from next month. Can they do that?", {"Not without a letter. Ask for it", "letter"}, {"Talk to the neighbours first", "house"}, {"Move somewhere else", "move"}},
      letter = {"They sent the letter. It is full of mistakes, a child could see it.", {"Write back and list them", "won", 80, "lost"}, {"Take it to a lawyer", "won"}},
      house = {"We are eleven in the building now. Somebody wants to stop paying altogether.", {"Pay the old rent, all of you", "won"}, {"Stop paying", "lost", 60, "won"}},
      move = {"I saw a flat. Small and dry, but it is an hour from work.", {"An hour is a lot. Keep looking", "letter"}, {"Dry is worth an hour", "moved"}},
      won = {"The rent stays as it is. In writing!", good = "you helped me with the rent"},
      moved = {"I sleep, and nobody shouts upstairs. The hour is not that bad.", good = "you talked me into the new flat"},
      lost = {"I pay the third more. I'll have to sell the guitar.", bad = "the rent went up after all"}}},
    sister = {title = "The sister", first = "start", lines = {
      start = {"My sister has not talked to me for two years. Today I saw her in the supermarket, and I hid behind the melons.", {"Call her", "called", 50, "hung"}, {"Write to her", "wrote"}, {"Some things are over", "over"}},
      called = {"We talked for two hours. She asked whether I still can't cook.", {"Then cook for her", "dinner", 70, "burnt"}, {"Meet in the middle", "dinner"}},
      hung = {"She hung up when she heard my voice.", {"Then write to her", "wrote"}, {"You tried. Leave it", "over"}},
      wrote = {"She wrote back. Three lines, but she wrote back.", {"Ask her for a coffee", "dinner"}, {"Wait until she asks", "dinner", 50, "over"}},
      dinner = {"We ate, we cried, we laughed. She is coming to my birthday.", good = "you got me to talk to my sister"},
      burnt = {"I burnt everything. We ate cold pizza on the floor. It was perfect.", good = "you told me to cook for my sister"},
      over = {"I left it. Every time I buy melons I think of it.", bad = "I never talked to my sister"}}},
    debt = {title = "The wrong people", first = "start", lines = {
      start = {"I borrowed money from somebody I should not have asked. They want it back twice.", {"Pay it in parts, with a witness", "parts", 75, "threat"}, {"Go to the police", "police"}, {"Leave town for a week", "gone"}},
      threat = {"Somebody stood in front of my door last night. All night.", {"Now go to the police", "police"}, {"Stay with your family for a while", "gone"}},
      police = {"I told them everything. The officer wrote it down and did not laugh.", {"Keep it up. Do not take it back", "free"}, {"Be careful who knows about it", "free", 80, "threat"}},
      gone = {"I'm at my cousin's. It is quiet here, but I can't stay forever.", {"Then pay it in parts", "parts"}, {"Then go to the police", "police"}},
      parts = {"The last part is paid. I counted it twice, and so did they.", good = "you got me out of that debt"},
      free = {"They picked him up this morning. I slept until noon.", good = "you sent me to the police, and it was right"}}},
  }
  -- One line and one answer each: small talk. {line, {answer, points, what they like, what they say}}
  K.SMALL = {
    {"Tell me one good thing that happened to you today.", {"You picked up", 2, "talk", "Oh, stop it. Go on"}, {"I'm still alive", 1, nil, "In this city that counts"}, {"Nothing", 0, nil, "Then tomorrow owes you two"}},
    {"If you could leave tomorrow, where would you go?", {"Somewhere cold", 1, nil, "You would be back in a week"}, {"Nowhere. I like it here", 1, "sight", "Me too. Don't tell anybody"}, {"Wherever you go", 2, "talk", "Careful, I might pack"}},
    {"I can't decide what to eat. Say something.", {"Cuban sandwich", 1, "food", "You know me too well"}, {"Whatever is in the fridge", 0, nil, "A lemon and a battery"}, {"I'll take you out soon", 2, "food", "I'm writing that down"}},
    {"Did you see that car on the news? They drove it into the sea.", {"I hope it was not mine", 1, "cars", "Ha! Go and look"}, {"What a waste", 1, "cars", "That is what I said"}, {"I don't watch the news", 0, nil, "Healthy"}},
    {"I was at a party yesterday and knew nobody.", {"Next time take me along", 2, "fun", "Deal. Wear something loud"}, {"That's the best kind", 1, "fun", "You think so? I left at ten"}, {"Poor you", 0, nil, "I ate all the shrimps, so"}},
    {"Do you sometimes think we should do something decent with our lives?", {"All the time", 1, nil, "Good. Then I'm not the only one"}, {"This is decent enough", 1, "talk", "I like how you see things"}, {"No", 0, nil, "Honest, at least"}},
  }
  -- What they heard about you: it is the first thing they ask.
  local HEARD = {
    hospital = {"I heard you were in hospital! Are you all right?", {"It looks worse than it is", 1, nil, "You always say that. Take care of yourself"}, {"I could use some company", 2, "talk", "Then we meet. Soon"}, {"I don't want to talk about it", 0, nil, "Okay. I'm here"}},
    arrest = {"Somebody said the police had you. Is that true?", {"A misunderstanding", 0, nil, "It always is, isn't it?"}, {"Yes, and I deserved it", 2, nil, "At least you say so"}, {"Who said that?", -1, nil, "Never mind who"}},
    free = {"You are out! Say something, so that I know it is you.", {"It is good to hear you", 2, "talk", "You too. Come and eat something"}, {"Never again", 1, nil, "I'll remind you"}, {"It was not that bad", 0, nil, "You are a terrible liar"}},
    night = {"My head ... what did we do last night?", {"You sang", 1, "fun", "Did anybody film it?"}, {"Drink some water", 1, nil, "I drank the vase already"}, {"I have pictures", 0, "fun", "Delete them. All of them"}},
    job_hired = {"I hear you have a real job now! With hours and everything?", {"With hours and everything", 2, "talk", "I'm proud of you. Don't tell anybody"}, {"Let's see how long", 1, nil, "Longer than the last one, I hope"}, {"It is only money", 0, nil, "Then the first round is on you"}},
    job_raise = {"Somebody got a raise, I hear?", {"Dinner is on me", 3, "food", "I'll be hungry, I promise"}, {"I worked for it", 1, nil, "You did"}, {"Who tells you such things?", 0, nil, "Everybody. All the time"}},
    job_sacked = {"They let you go? What happened?", {"It was my own fault", 2, nil, "Then you know what to do better"}, {"They never liked me", 0, nil, "Hm. Is that all of it?"}, {"Do you know anybody who is looking?", 1, nil, "I'll ask around"}},
    job_left = {"You quit? Just like that?", {"Just like that", 1, nil, "I would not have the nerve"}, {"I want something else", 2, "talk", "Then tell me what. I have time"}, {"Don't ask", 0, nil, "All right. I won't"}},
    storm = {"Did the storm hit you? My whole street was dark.", {"We are fine", 1, nil, "Good. I was worried"}, {"Do you need anything?", 3, nil, "That's kind. A torch, and you with it"}, {"What storm?", 0, nil, "You are impossible"}},
  }
  local MISSED = {"I waited for you. Eight minutes, like an idiot. What happened?", {"I'm sorry. That was not fair", 5, nil, "No, it was not. But thank you for saying it"}, {"Something came up", 1, nil, "Then send me a word next time"}, {"Did I say I would come?", -3, nil, "You did. Never mind"}}
  local news, newsDay = nil, nil                 -- the last of these, and its day
  local function heard(what) news, newsDay = what, S.day() end
  function K.heard(what) heard(what) end

  -- ---------------------------------------------------------------- the talk itself
  local talk                                     -- {f, panel}
  local function hang(quiet) local t = talk; talk = nil; if t and t.panel then vh.note_close(t.panel) end if t and not quiet then log("the talk ends") end end
  local function ask(f, text, options, hear)
    local t = talk
    if not t then return end
    t.panel = vh.talk{name = f.name, side = W.JOBS[W.fit(f).job][1], level = math.max(1, math.min(5, f.v // 20 + 1)), text = text, options = options, seconds = 40, on_answer = function(id)
      t.panel = nil
      if talk ~= t then return end
      if not id or not C.index(f) then talk = nil return end      -- put down: costs nothing. Or the number is gone meanwhile
      hear(tonumber(id))
    end}
    if not t.panel then talk = nil end
  end
  local function texts(line) local o = {} for i = 2, #line do o[#o + 1] = {id = tostring(i), text = line[i][1]} end return o end
  local function bye(f, text) ask(f, text, nil, function() end); talk = nil end
  local function small(f, line, rounds)
    ask(f, line[1], texts(line), function(i)
      local a = line[i]
      if not a then talk = nil return end
      local by = a[2] + (a[3] and W.likes(f, a[3]) and 1 or 0)
      if by ~= 0 then C.grow(f, by) end
      if not C.index(f) then talk = nil return end
      if rounds > 1 and by > 0 then
        local next = K.SMALL[math.random(#K.SMALL)]
        if next ~= line then return ask(f, a[4] or "Mm", {{id = "2", text = "What else is new?"}, {id = "3", text = "I have to go"}}, function(j) if j == 2 then small(f, next, rounds - 1) else talk = nil end end) end
      end
      bye(f, a[4] or "Mm")
    end)
  end
  local function worryLine(f)                    -- today's line of their worry, when it is time for it
    local w = f.worry
    local tale = type(w) == "table" and K.WORRIES[w.id]
    if not tale or not tale.lines[w.at] then f.worry = nil return nil end
    return S.day() >= (tonumber(w.day) or 0) and tale.lines[w.at] or nil, tale
  end
  local function worried(f, line)
    ask(f, line[1], line.good and {{id = "2", text = "I'm happy for you"}} or line.bad and {{id = "2", text = "I'm sorry. I meant well"}} or texts(line), function(i)
      local w = f.worry
      if not w then talk = nil return end
      if line.good or line.bad then
        f.worry, f.worries = nil, (f.worries or 0) + 1
        W.remember(f, line.good or line.bad)
        log("%s: the worry %s ends %s", f.name, w.id, line.good and "well" or "badly")
        talk = nil
        vh.emit("calm", {by = line.good and 0.15 or 0.02})
        return C.grow(f, line.good and 7 or 2)     -- you listened: that counts, whatever came of it
      end
      local a = line[i]
      if not a then talk = nil return end
      w.at, w.day = (not a[3] or chance(a[3])) and a[2] or a[4], S.day() + math.random(1, 2)
      C.grow(f, 1)
      log("%s: advice on %s, it goes on with %s on day %d", f.name, w.id, w.at, w.day)
      bye(f, "All right. I'll do it, and I'll tell you what came of it")
    end)
  end
  -- On the phone with F, after main.lua has said that it was a good talk. true: a panel is open.
  function K.phone(f)
    if not on("talks") or talk or C.meet() and C.meet().panel then return false end
    W.fit(f)
    talk = {f = f}
    local missed, late = f.waited, f.out         -- the days: they waited for you; you were out together
    f.waited, f.out = nil, nil
    if missed and S.day() - missed <= 5 then
      small(f, MISSED, 1)
    elseif late and S.day() - late <= 2 then
      small(f, HEARD.night, 2)
    elseif news and S.day() - newsDay <= 2 and f.told ~= newsDay .. news then
      f.told = newsDay .. news
      small(f, HEARD[news], 2)
    else
      local line = worryLine(f)
      if not line and not f.worry and f.v >= 30 and chance(45) and S.day() >= (f.calmTill or 0) then
        local ids = {"boss", "rent", "sister", "debt"}
        local id = ids[(W.fit(f).job + (f.worries or 0)) % #ids + 1]
        f.worry, f.calmTill = {id = id, at = K.WORRIES[id].first, day = S.day()}, S.day() + 9
        line = worryLine(f)
        log("%s has something on their mind: %s", f.name, id)
      end
      if line then worried(f, line) else small(f, K.SMALL[math.random(#K.SMALL)], 2) end
    end
    return talk ~= nil and talk.panel ~= nil
  end
  function K.worry(f)                            -- for the page
    if type(f.worry) ~= "table" or not K.WORRIES[f.worry.id] then return "nothing" end
    local left = f.worry.day - S.day()
    return K.WORRIES[f.worry.id].title .. (left > 0 and ", you hear more in " .. left .. (left == 1 and " day" or " days") or ", call them")
  end
  -- Once a minute: somebody has news about their worry and rings. At most one uninvited thing of all mods in ten minutes.
  function K.look()
    if talk or C.meet() or C.calling() or not on("talks") or S.hour() < 9 or not S.mayCall() then return end
    for _, f in ipairs(C.friends()) do
      if f.worry and f.worry.rang ~= f.worry.day and not C.sore(f) and worryLine(f) and S.day() > 0 and f.chat ~= C.day() then
        f.worry.rang = f.worry.day
        S.called()
        vh.call{name = f.name, text = "Do you have a minute? It went on, with what I told you.", yes = "Tell me", no = "Later", seconds = 25, on_answer = function(id)
          if id ~= "yes" or not C.index(f) or talk then return end
          local line = worryLine(f)
          if line then talk = {f = f}; worried(f, line) end
        end}
        C.save()
        return
      end
    end
  end

  -- ---------------------------------------------------------------- together: what it looks like, and one small thing that happens
  local POSE = {food = "eat", fun = "dance", sight = "photo", range = "cheer", stadium = "cheer"}
  function K.scene(m, now)                       -- at the place itself: they do what one does there, for a quarter of a minute
    local name = m.place and POSE[m.place.kind]
    if not name or not on("scenes") or S.car(m.ped) then return end
    m.posing = now + 16000
    m.task = m.posing                            -- nobody follows you meanwhile
    S.pose(m.ped, name, function(got, ok) log("at %s: posture %s %s", m.place.name, got, ok and "runs" or "does not run") end)
  end
  function K.still(m) if m.posing then m.posing = nil; if S.alive(m.ped) then S.still(m.ped) end end end
  -- {line, {answer, points, natures it suits, dollars, what comes of it}}
  K.INCIDENTS = {
    {"That one just ran into me and did not say a word.", {"Let it go", 1, "quiet reliable", nil, "You are right. Not worth it"}, {"Hey! Say sorry!", 1, "proud wild", nil, "They looked back. That was enough"}, {"Are you hurt?", 2, "cheerful quiet", nil, "Only my pride. Thanks for asking"}},
    {"Oh no. I left my purse at home.", {"Here, $20. No need to give it back", 3, "", 20, "You are the best"}, {"Then I'll pay for both of us, $15", 2, "cheerful", 15, "Next time it's on me. Really"}, {"Again?", -1, "wild", nil, "Yes. Again"}},
    {"Work is calling. Should I answer?", {"Answer it, it may matter", 1, "reliable proud", nil, "It was the wrong number. Of course"}, {"Today is ours", 2, "wild cheerful", nil, "I like how you think"}, {"As you like", 0, "quiet", nil, "Then it rings"}},
    {"Can I tell you something that nobody knows?", {"Of course", 3, "quiet proud", nil, "... And now you know it. Please keep it to yourself"}, {"Better not", -1, "", nil, "All right. Forget I said it"}, {"Only if I may tell you something, too", 2, "cheerful wild", nil, "Deal. You first"}},
    {"Look, that dog has nobody. What do we do?", {"Ask around whose it is", 2, "reliable", nil, "The kiosk knows it. It lives there"}, {"Give it something to eat, $5", 2, "cheerful", 5, "Now we have a third one"}, {"Dogs know the way", 0, "wild", nil, "This one does. There it goes"}},
  }
  function K.incident(m)
    if m.incident or m.panel or not on("content") then return end
    m.incident = true
    local f = m.f
    local x = K.INCIDENTS[math.random(#K.INCIDENTS)]
    local options = {}
    for i = 2, #x do options[#options + 1] = {id = tostring(i), text = x[i][1]} end
    m.panel = vh.talk{ped = m.ped, name = f.name, text = x[1], seconds = 40, options = options, on_answer = function(id)
      m.panel = nil
      local a = x[tonumber(id) or 0]
      if not a or C.meet() ~= m then return end
      if a[4] then
        if not vh.cash_take(a[4]) then return say("you do not have that much with you") end
        vh.emit("expense", {from = "friends", what = "helping out " .. f.name, sum = a[4]})
      end
      say(f.name .. ": \"" .. a[5] .. "\"")
      if x[1]:find("nobody knows", 1, true) and a[2] == 3 then W.remember(f, "I told you my secret") end
      local by = a[2] + (a[3]:find(W.NATURES[W.fit(f).nature], 1, true) and 1 or 0)
      if by ~= 0 then C.grow(f, by) end
    end}
  end

  -- ---------------------------------------------------------------- one of them is dead
  function K.lost(name, byYou)                    -- byYou: then nobody rings to ask how you are
    vh.emit("calm", {by = -0.35})
    log("%s is dead, %d are left", name, #C.friends())
    for _, f in ipairs(C.friends()) do W.remember(f, "we lost " .. name) end
    local best = K.best(20)
    if not best or byYou then return end
    vh.after(45000, function()
      if not C.index(best) or not S.free() then return end
      vh.call{name = best.name, text = "I heard about " .. name .. ". I can't believe it. How are you?", yes = "Not good", no = "I can't talk now", seconds = 30, on_answer = function(id)
        if id == "yes" and C.index(best) then vh.emit("calm", {by = 0.2}); say(best.name .. ": \"Then we are two. Come by when you want to\""); C.grow(best, 3) end
      end}
    end)
  end
  function K.best(least)
    local best
    for _, f in ipairs(C.friends()) do if f.v >= least and not C.sore(f) and (not best or f.v > best.v) then best = f end end
    return best
  end

  -- ---------------------------------------------------------------- they vouch for you
  vh.on("vouch_ask", function(_, v)
    if type(v) ~= "table" then return end
    local list, today = {}, S.day()
    for _, f in ipairs(C.friends()) do
      if f.v >= 50 and today >= (tonumber(f.burnt) or 0) and not C.sore(f) then list[#list + 1] = {name = f.name, from = "friends", trust = math.floor(f.v)} end
    end
    table.sort(list, function(a, b) return a.trust > b.trust end)
    for i, x in ipairs(list) do if i <= (tonumber(v.n) or 2) then for _, f in ipairs(C.friends()) do if f.name == x.name then f.vouched = {day = today, what = tostring(v["for"] or "you"):sub(1, 40)} end end end end
    if #list > 0 then C.save(); log("%d could vouch for you", #list) end
    vh.emit("vouch", {id = v.id, list = list})
  end)
  local WORSE = {note = 1, record = 2, conviction = 3}
  local function letDown(why)                    -- they gave their word for you, and ten days later this
    for _, f in ipairs(C.friends()) do
      local x = f.vouched
      if type(x) == "table" and S.day() - (tonumber(x.day) or -99) <= 10 then
        f.vouched, f.burnt = nil, S.day() + 14
        W.remember(f, "I gave my word for you, and you let me down")
        say(f.name .. ": \"I gave my word for you. And then this\"")
        log("%s vouched for you and was let down: %s", f.name, why)
        C.grow(f, -12)
      end
    end
  end
  vh.on("register_changed", function(_, v) if type(v) == "table" and (WORSE[v.to] or 0) > (WORSE[v.from] or 0) and (WORSE[v.to] or 0) >= 2 then letDown("the register") end end)
  vh.on("verdict", function(_, v) if type(v) == "table" and type(v.result) == "string" and v.result ~= "free" and v.from ~= "friends" then letDown("a verdict") end end)

  -- ---------------------------------------------------------------- locked up: they come to see you, and they get you afterwards
  local inside                                   -- {since, visited}
  local function visit(f)
    talk = {f = f}
    ask(f, "They took my phone, my belt and my pen. How are you holding up?", {{id = "2", text = "It is hard, but I manage"}, {id = "3", text = "Say hello to the others"}, {id = "4", text = "Bring me something to eat next time"}, {id = "5", text = "Why did you come?"}}, function(i)
      talk = nil
      W.remember(f, "I came to see you inside")
      vh.emit("calm", {by = i == 2 and 0.25 or 0.15})
      if i == 3 then for _, o in ipairs({table.unpack(C.friends())}) do if o ~= f then C.grow(o, 1) end end
      elseif i == 4 then vh.emit("fed", {food = 0.2}) end
      say(f.name .. ": \"" .. ({[2] = "You look tired. I'm counting the days with you", [3] = "I will. They all ask about you", [4] = "I have a bar of chocolate. Quick, he is looking away", [5] = "Because you would come, too"})[i] .. "\"")
      if i then C.grow(f, i == 5 and 1 or 3) end
    end)
  end
  local function fetch(text)                     -- a friend offers to come and get you
    local best = K.best(50)
    if not best or C.meet() or not S.free() or S.car(S.me()) then return end
    vh.call{name = best.name, text = text, yes = "Please", no = "I manage", seconds = 25, on_answer = function(id)
      if id ~= "yes" or C.meet() or not C.index(best) then return end
      local here = S.pos(S.me())
      local r = vh.road_near(here) or here
      W.remember(best, "I got you from the station")
      vh.emit("calm", {by = 0.2})
      C.start(best, r, nil, nil, 300000)
    end}
  end
  vh.on("own_arrest_end", function(_, v)          -- with "prison" you are not free yet: the end of the sentence is what counts
    heard("arrest")
    if type(v) == "table" and v.how == "prison" then return end
    vh.after(20000, function() if not inside then fetch("I heard about it. Shall I come and get you?") end end)
  end)
  vh.on("custody", function(_, v)
    if type(v) ~= "table" then return end
    local now = vh.ticks()
    if v.on ~= true then
      if inside then inside = nil; heard("free"); vh.after(20000, function() if not inside then fetch("They say you are out. Shall I come and get you?") end end) end
      return
    end
    inside = inside or {since = now}
    inside.at = now
    if inside.asked == S.day() or now - inside.since < 60000 or talk or not on("talks") then return end
    local best = K.best(40)
    if not best then return end
    inside.asked = S.day()
    log("%s comes to see you inside", best.name)
    vh.call{name = best.name, text = "I am at the gate. Do you want to see me?", yes = "Yes, please", no = "Not like this", seconds = 25, on_answer = function(id) if id == "yes" and inside and C.index(best) then visit(best) end end}
  end)
  vh.on("hospital_state", function(_, v) if type(v) == "table" and v.state == "treated" and v.who ~= "person" then heard("hospital") end end)
  vh.on("night_over", function(_, v)              -- only who was there can ask that, and a night in a tent is no reason for a sore head
    if type(v) ~= "table" or type(v.names) ~= "table" or v.from ~= "night-out" and v.from ~= "home" or v.excused == true then return end      -- a hospital or a cell is another story
    for _, name in ipairs(v.names) do for _, f in ipairs(C.friends()) do if f.name == name then f.out = S.day() end end end
    C.save()
  end)
  vh.on("job_change", function(_, v) if type(v) == "table" and C.cfg().deeds ~= false and HEARD["job_" .. tostring(v.what)] then heard("job_" .. v.what) end end)
  vh.on("storm_state", function(_, v) if type(v) == "table" and v.state == "over" then heard("storm") end end)

  -- ---------------------------------------------------------------- a hand in your shop
  local helping
  function K.shop(f)
    W.fit(f)
    if f.v < 50 then return say(f.name .. " does not know you well enough (50 of 100)") end
    if (f.shop or -9) > S.day() - 2 then return say(f.name .. " helped you there a short while ago") end
    if not S.free() then return say(C.notNow and C.notNow() or "not now") end
    local mine = {f = f, id = "friends:" .. f.name .. ":" .. vh.ticks()}
    helping = mine
    vh.emit("shop_help", {id = mine.id, name = f.name, job = W.JOBS[f.job][1], trust = math.floor(f.v), days = 1})
    vh.after(1200, function() if helping == mine then helping = nil; say("you have no shop that needs a hand") end end)
  end
  vh.on("shop_helped", function(_, v)
    if type(v) ~= "table" or not helping or v.id ~= helping.id then return end
    local f = helping.f
    helping = nil
    if not v.ok then return say(f.name .. " can't help there: " .. tostring(v.why or "not today")) end
    f.shop = S.day()
    W.remember(f, "I stood behind your counter")
    say(f.name .. " helps out today" .. (type(v.place) == "string" and " at " .. v.place or ""))
    log("%s helps in the shop", f.name)
    C.grow(f, W.NATURES[f.nature] == "reliable" and 1 or -1)
  end)

  function K.stop() hang(true); inside, helping = nil, nil end
  return K
end

-- The people behind the counter. Each place has two of them, one for the day and one for the evening: a name, a nature and a mood. The place
-- remembers how often you came, what you like, what you spent and what you did there.
--   my.shops[key]   {visits, spent, stamps, like = 0..100, angry = 0..3, till = the day they serve you again, day = last visit, usual, name}
--   angry 1         cold words, no favours, 15 % more      2  the same, and no talk      3  nobody serves you
--   the way back    say sorry and pay for it, or stay away for some days
return function(vh, H)
  local P = {}
  local my, S, cfg = H.my, H.S, H.cfg
  my.shops = type(my.shops) == "table" and my.shops or {}
  local NAMES = {"Alicia", "Bernie", "Carmen", "Dale", "Esteban", "Fay", "Gus", "Hanna", "Ivo", "Jolene", "Kenji", "Lupe", "Marv", "Nell", "Ozzie", "Pilar", "Quincy", "Ruthie", "Silvio", "Tamika", "Ulises", "Viv", "Walt", "Yara", "Zeb"}
  local NATURES = {"warm", "dry", "chatty", "grumpy"}
  local LINES = {
    first = {warm = {"Hello! I haven't seen you here before. Take your time.", "Welcome in. Shout if you need me."}, dry = {"Evening. Or whatever it is.", "New face. All right."},
      chatty = {"Come in, come in! Is it still this hot out there?", "Oh, a customer! I was talking to the fridge."}, grumpy = {"Yes?", "If you break it, you buy it."}},
    again = {warm = {"Good to see you again.", "There you are. How are you?"}, dry = {"You again. Fine.", "Back already."},
      chatty = {"You again! You won't believe what somebody wanted to return yesterday.", "Hey! I just told my sister about you. Only good things."}, grumpy = {"Hm. You.", "Make it quick."}},
    regular = {warm = {"My favourite customer. What will it be?", "For you there is always something under the counter."}, dry = {"Your spot is free.", "I'd ask, but I know."},
      chatty = {"Finally somebody with taste!", "Sit down, tell me everything. Or just buy something."}, grumpy = {"You're all right. Don't tell anybody.", "Hm. You I don't mind."}},
    cold = {"I know who you are. Pay and go.", "I haven't forgotten. What do you want?"},
    drunk = {"You've had a few. Mind the shelf.", "Easy. Hold on to the counter."},
    dirty = {"You're dripping on my floor.", "Rough day? There's a tap out the back."},
    long = {"Long time no see!", "I thought you had moved away."},
    thanks = {"Thanks. See you.", "There you go. Take care.", "Keep the receipt."},
    broke = {"Come back when you can pay.", "That doesn't work with air."},
    storm_warning = {"There's a storm coming. We close when it starts.", "Water is going fast today. Take what you need and get home."},
    storm_on = {"You came out in this? Come in, quickly.", "Mind the door, the wind takes it. What do you need?"},
    storm_shut = {"Closed! Get home before a roof comes down on you.", "We're closed until it is over. You should be inside, too."},
    storm_now = "It's starting. Pay for what you have, then we lock up.",
    tip = {"Oh. That's kind of you!", "You didn't have to. Thank you."},
    nice = {warm = "That's sweet of you.", dry = "Hm. Thanks, I suppose.", chatty = "Stop it! No, go on.", grumpy = "What do you want?"},
    day = {warm = "Busy, but the good kind. And yours?", dry = "It has hours. All of them.", chatty = "My knee hurts, my cousin wants to be a wrestler, and the ice machine is broken. Otherwise fine!", grumpy = "It was quiet until now."},
    rebuff = {"I have to work, you know.", "Another time."},
    less = "All right. Five per cent, because it's you. Today only.",
    noless = "The price is on the shelf. It has been there all day.",
    insult = "Say that again and you're out.",
    out = "You're not getting anything here. There is the door.",
    sorry = "All right. We forget about it. But I'm watching you.",
  }
  local body, bodyAt, register, registerAt, heard = {}, -1e9, {}, -1e9, {}
  vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
  vh.on("register", function(_, v) if type(v) == "table" then register, registerAt = v, vh.ticks() end end)
  vh.on("news", function(_, v)
    if type(v) == "table" and type(v.text) == "string" and v.from ~= H.ID then table.insert(heard, 1, v.text:sub(1, 200)); heard[4] = nil end
  end)
  function P.body()                               -- Needs tells it from 0 to 100; the counters ask for shares, 0 to 1
    if not H.fresh(bodyAt, 15000) then return {} end
    local function share(v) return (tonumber(v) or 0) / 100 end
    return {drunk = share(body.drunk), blood = share(body.blood), dirt = share(body.dirt)}
  end
  local function one(list, seed) return list[seed % #list + 1] end

  function P.of(place)                            -- what this place remembers
    local m = my.shops[place.key]
    if not m then
      m = {visits = 0, spent = 0, stamps = 0, like = 40, angry = 0, day = S.day(), name = place.name}
      my.shops[place.key] = m
      local count, oldest, key = 0, nil, nil
      for k, x in pairs(my.shops) do
        count = count + 1
        if k ~= place.key and (x.angry or 0) == 0 and (not oldest or x.day < oldest) then oldest, key = x.day, k end
      end
      if count > 80 and key then my.shops[key] = nil end
    end
    if m.angry > 0 and m.till and S.day() >= m.till then m.angry, m.till = m.angry - 1, m.angry > 1 and S.day() + 3 or nil end      -- time heals
    return m
  end
  function P.who(place)
    local late = S.hour() >= 16 or S.hour() < 4
    local seed = H.mix(place.key, late and "late" or "early")
    return one(NAMES, seed), one(NATURES, seed // 32)
  end
  function P.regular(m) return cfg.moods and m.visits >= 5 and m.like >= 55 and m.angry == 0 end
  function P.factor(v)                            -- what their opinion of you does to the price, and why
    if not cfg.moods or v.k.staff == false then return 1 end
    local m = P.of(v.place)
    if m.angry > 0 then return 1.15, "They charge you more here" end
    if m.less == S.day() then return 0.9 + (P.regular(m) and 0 or 0.05), "A price between friends" end
    if P.regular(m) then return 0.95, "Regulars pay a little less" end
    return 1
  end
  function P.enter(v)
    if v.k.staff == false then return end
    local m, today = P.of(v.place), S.day()
    local name, nature = P.who(v.place)
    v.who, v.nature, v.asked = name, nature, {}
    local seed, away, b = H.mix(v.place.key, today, S.hour()), today - m.day, P.body()
    if not cfg.moods then v.says = one(LINES.first[nature], seed)
    elseif m.angry > 0 then v.says = m.angry >= 3 and LINES.out or one(LINES.cold, seed)
    elseif (b.drunk or 0) >= 0.4 then v.says = one(LINES.drunk, seed)
    elseif H.storm() then v.says = one(LINES["storm_" .. H.storm()], seed)
    elseif (b.blood or 0) > 0.4 or (b.dirt or 0) > 0.7 then v.says = one(LINES.dirty, seed)
    elseif m.visits == 0 then v.says = H.fresh(registerAt, 30000) and register.violent == true and "I've seen your face in the news. No trouble, please." or one(LINES.first[nature], seed)
    elseif away >= 14 then v.says = one(LINES.long, seed)
    elseif P.regular(m) then v.says = m.usual and seed % 2 == 0 and "The usual? " .. m.usual .. "?" or one(LINES.regular[nature], seed)
    else v.says = one(LINES.again[nature], seed) end
    if m.day ~= today or m.visits == 0 then m.visits = m.visits + 1; m.like = math.min(100, m.like + 1) end
    if away > 0 then m.like = math.max(math.min(m.like, 40), m.like - away // 4) end      -- whoever stays away is forgotten a little
    m.day, m.name = today, v.place.name
    H.save()
  end
  function P.stormShut(s) return P.who(s) .. ": \"" .. one(LINES.storm_shut, H.mix(s.key, S.day())) .. "\"" end      -- through the locked door
  function P.stormNow() local v = H.visit if v and v.k.staff ~= false then H.tell(LINES.storm_now) end end
  function P.card(v) return {name = v.who or "Somebody", says = v.says or ""} end
  function P.bought(v, sum, usual)                -- after a payment. Answers how many stamps the card has now, or nil
    if v.k.staff == false then return end
    local m = P.of(v.place)
    m.spent, m.like = m.spent + sum, math.min(100, m.like + (sum >= 50 and 2 or 1))
    m.usual = usual or m.usual
    v.says = one(LINES.thanks, H.mix(m.spent, v.place.key))
    if cfg.stamps and sum >= 5 and m.angry == 0 then m.stamps = math.min(10, m.stamps + ((my.gadgets or {}).stamps and 2 or 1)) end
    H.save()
    return m.stamps
  end
  function P.broke(v, why)
    if H.visit ~= v then return H.say(why) end
    v.says = v.k.staff ~= false and one(LINES.broke, H.mix(vh.ticks())) .. " " .. why or why
    v.tone = "bad"
    H.refresh()
  end

  -- ---------------------------------------------------------------- what you did there
  function P.wrong(place, grade, why)
    if not cfg.moods then return end
    local m = P.of(place)
    m.angry, m.like, m.till, m.why = math.min(3, math.max(m.angry, grade)), math.max(0, m.like - 15 * grade), S.day() + 2 + 3 * grade, why
    H.save()
    H.log("%s remembers: %s (%d)", place.name, why, m.angry)
  end
  local function counterNear(p, within)           -- the till where you are served, else the place on the map
    local s, d = H.nearest(p, within, function(q) return H.BY[q.kind] and H.BY[q.kind].staff ~= false end)
    local till, t = H.real.near(p, within)
    return till and (not s or s.kind == till.kind or t <= d) and till or s
  end
  local GRADE = {theft = 2, threat = 2, shooting = 3, robbery = 3, murder = 3, cheated = 1}
  -- What the page says they remember: until 2026-12-31 it was the word of the event, "They remember: threaten".
  local WHY = {theft = "something was stolen", threat = "a weapon was pulled", shooting = "shots were fired", robbery = "a robbery", murder = "somebody was killed", cheated = "you cheated them",
    insult = "an insult", threaten = "you threatened them"}
  local doneAt = -1e9                             -- one deed is often told twice
  vh.on("deed", function(_, v)
    if type(v) ~= "table" or v.from == H.ID or not GRADE[v.what] or (tonumber(v.points) or 0) > 0 or type(v.at) ~= "table" or type(v.at.x) ~= "number" or type(v.at.y) ~= "number" or type(v.at.z) ~= "number" then return end
    if H.inMission() then return end
    local s = counterNear(v.at, 20)
    if s then doneAt = vh.ticks(); P.wrong(s, GRADE[v.what], v.what) end
  end)
  vh.on("talked", function(_, v)
    if type(v) ~= "table" or v.what ~= "insult" and v.what ~= "threaten" or H.inMission() or H.fresh(doneAt, 3000) then return end
    local p = S.me() and S.pos(S.me())
    local s = p and counterNear(p, 12)
    local inside = (H.n("INTERIOR::GET_INTERIOR_FROM_ENTITY", S.me()) or 0) ~= 0      -- else it was somebody on the pavement
    if s and (inside or H.fresh(H.leftAt or -1e9, 60000)) then P.wrong(s, v.what == "threaten" and 2 or 1, v.what) end
  end)
  function P.left(v, why)
    if v.k.staff == false then return end
    local me = S.me()
    if why == "danger" and me and vh.has("aimed_entity") and vh.aimed_entity(3000) and H.n("WEAPON::IS_PED_ARMED", me, 4) == true then      -- a gun in somebody's face
      P.wrong(v.place, 3, "a weapon at the counter")
      S.deed("threat", {points = -4, seen = "camera", who = v.who})
      S.news("Somebody pulled a weapon at the counter of " .. v.place.name .. ".", {kind = "crime"})
    end
  end
  function P.amends(m) return 60 * m.angry * m.angry end
  local function sorry(v)
    local m = P.of(v.place)
    local sum = P.amends(m)
    local why = H.till.pay{sum = sum, what = "Making up with " .. v.place.name, kind = "way", how = v.how, done = function(ok, no)
      if not ok then return H.tell(no, "bad") end
      m.angry, m.till, m.like = 0, nil, math.max(m.like, 25)
      H.save()
      H.tell(LINES.sorry)
    end}
    if why then H.tell(why, "bad") end
  end
  local function row(v) local m = P.of(v.place) return {kind = "button", text = "Say sorry and pay for it", right = H.money(P.amends(m)), why = H.till.why(P.amends(m), v.how), on = function() sorry(v) end} end
  function P.shut(v)                              -- the page of somebody who is not served, or nil
    if not cfg.moods or v.k.staff == false then return end
    local m = P.of(v.place)
    if m.angry < 3 then return end
    return {title = v.place.name, {kind = "head", text = "You are not served here", sub = m.why and "They remember: " .. (WHY[m.why] or m.why) or nil},
      {kind = "text", text = string.format("In %d days they will talk to you again. Or you make up for it now.", math.max(1, (m.till or S.day() + 1) - S.day()))}, row(v), H.till.ways(v)}
  end

  -- ---------------------------------------------------------------- a word at the counter
  function P.say(v, text) v.says = text; H.refresh() end
  local function once(v, key, fn) return function() if v.asked[key] then return P.say(v, one(LINES.rebuff, H.mix(key))) end v.asked[key] = true; fn(P.of(v.place)); H.save() end end
  function P.page(v)
    local m = P.of(v.place)
    local p = {title = v.who, {kind = "head", text = v.who, sub = v.place.name, right = m.angry > 0 and "angry" or P.regular(m) and "knows you well" or m.visits > 1 and "knows you" or "new to you"}}
    local function add(key, text, sub, fn, more)
      local r = {kind = "button", text = text, sub = sub, on = once(v, key, fn)}
      for k, x in pairs(more or {}) do r[k] = x end
      p[#p + 1] = r
    end
    if m.angry > 0 then p[#p + 1] = row(v) end
    if m.angry < 2 then
      add("day", "How is your day?", nil, function() m.like = math.min(100, m.like + 2); P.say(v, LINES.day[v.nature]) end)
      add("nice", "Say something nice", nil, function() m.like = math.min(100, m.like + (v.nature == "grumpy" and 0 or 3)); P.say(v, LINES.nice[v.nature]) end)
      add("news", "What do people talk about?", nil, function() P.say(v, heard[1] and "Did you hear? " .. heard[1] or "Nothing new. That is the best kind of news.") end)
      if v.k.special then add("good", "What is good today?", nil, function() P.say(v, v.k.special(v) or "Everything. I have to say that.") end) end
      add("price", "Can you do something about the price?", "Better ask when they like you", function()
        if m.angry == 0 and m.like >= 55 and H.mix(v.place.key, S.day(), "less") % 4 > 0 then m.less = S.day(); P.say(v, LINES.less) else m.like = math.max(0, m.like - 3); P.say(v, LINES.noless) end
        if v.k.fresh then v.k.fresh(v) end
      end)
    end
    p[#p + 1] = {kind = "button", text = "Leave a tip", right = "$5", why = H.till.why(5, "cash"), on = function()
      if H.till.pay{sum = 5, what = "a tip", kind = "fun", how = "cash", done = function() m.like = math.min(100, m.like + 4); H.save(); P.say(v, one(LINES.tip, H.mix(m.like))) end} then P.say(v, LINES.rebuff[1]) end
    end}
    add("rude", "Tell them what you think of this place", "They will not forget it", function() P.wrong(v.place, 1, "an insult"); P.say(v, LINES.insult) end, {danger = true})
    if m.stamps > 0 then p[#p + 1] = {text = "Stamp card", sub = "Ten stamps: $10 off", right = m.stamps .. " of 10"} end
    if m.spent > 0 then p[#p + 1] = {text = "Spent here so far", sub = "Visits: " .. m.visits, right = H.money(m.spent)} end      -- counted since the first day, and never shown
    return p
  end
  function P.talkRow(v) return {text = "Talk to " .. v.who, sub = P.of(v.place).angry > 0 and "They are angry with you" or nil, open = "talk"} end
  return P
end

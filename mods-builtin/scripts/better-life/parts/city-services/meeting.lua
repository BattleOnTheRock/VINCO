-- City services, the town meeting: every ten days five councillors decide one thing, and it holds until the next one. Loaded by town.lua.
--   before     two days ahead a letter: what it is about, and who is for it. You can vote in writing with your answer
--   the day    between 17 and 21 at the town hall: speak for or against it, choose what you say, and answer when they want half of it.
--              That can turn the vote. In writing it counts less, and without you they decide alone
--   after      "town_rule" {id, till, text}: the parts that can hear it obey. "town_rule_ask" asks for it again. A part that obeys says so with
--              "town_rule_obey" {from, ids = {...}}, and only what somebody obeys is voted on
-- One city, one council: both characters share it.

return function(vh, H, T)
  local S, ID, M = H.S, H.ID, {}
  local EVERY, FROM, TO, NEAR = 10, 17, 21, 70    -- days; hours; metres from the town hall
  local TOPICS = {
    {id = "fares", title = "Half fare on bus and rail", yes = "A single fare on bus and rail costs half.", pro = "\"My cleaners take three buses a day\", says a woman from a hotel", con = "\"And who pays the drivers?\" asks the man from the bus company"},
    {id = "stalls", title = "Street stalls without a fee", yes = "A permit for a stall costs nothing.", pro = "\"Every shop on this street began as a table\", says an old man", con = "\"I pay rent, and they stand before my door\", says a shopkeeper"},
    {id = "quiet", title = "Quiet after midnight", yes = "Bars and clubs close at midnight.", pro = "\"I get up at five\", says a nurse", con = "\"Midnight is when we begin to earn\", says a barman"},
    {id = "cars", title = "Fewer cars in the streets", yes = "A fifth of the cars stay at home.", pro = "\"My daughter walks to school there\", says a father", con = "\"And how do my goods get in?\" asks a grocer"},
    {id = "rents", title = "A limit on rents", yes = "Rents are a fifth lower, and tenants pay on time.", pro = "\"Half of my wage is the rent\", says a cook", con = "\"Then nobody repairs a roof any more\", says a landlady"},
    {id = "patrols", title = "More police in the streets", yes = "More patrols are on the road.", pro = "\"They broke in twice this month\", says a jeweller", con = "\"They stop my boys at every corner\", says a mother"},
    {id = "tax", title = "A lower sales tax", yes = "Everything you buy is taxed less.", pro = "\"People drive to the next county to shop\", says a grocer", con = "\"And the school roof?\" asks a teacher"},
  }
  local BY = {}
  for _, t in ipairs(TOPICS) do BY[t.id] = t end
  local SPEECH = {{id = "facts", text = "I have the numbers here"}, {id = "story", text = "Let me tell you what happened to me"}, {id = "loud", text = "Enough talk. Do it or leave it"}}
  local TASTE = {"facts", "story", "facts", "loud", "story"}      -- what each of the five listens to
  local st = vh.store.get("meeting", {})          -- {next, topic, seats = five numbers from -2 to 2, told, side, vote, last, rule = {id, till}}
  if type(st) ~= "table" then st = {} end
  local function save() vh.store.set("meeting", st) end
  local function log(...) H.log("town meeting: " .. string.format(...)) end
  local function days(d) return d < 1 and "today" or d == 1 and "tomorrow" or "in " .. d .. " days" end
  local obey = {fares = {[ID] = 1e18}}            -- rule -> part -> when it said so
  vh.on("town_rule_obey", function(_, v)
    if type(v) ~= "table" or type(v.from) ~= "string" or type(v.ids) ~= "table" then return end
    for _, id in ipairs(v.ids) do if BY[id] then obey[id] = obey[id] or {}; obey[id][v.from] = vh.ticks() end end
  end)
  local function obeyed(id) for _, at in pairs(obey[id] or {}) do if at > 1e17 or vh.ticks() - at < 900000 then return true end end return false end
  M.obeyed = obeyed

  -- ---------------------------------------------------------------- what holds now
  function M.rule(id) return H.cfg.meeting ~= false and st.rule ~= nil and st.rule.id == id and S.day() <= st.rule.till end
  local function tell()
    local r = st.rule
    local on = r and BY[r.id] and M.rule(r.id)
    vh.emit("town_rule", {id = on and r.id or nil, till = on and r.till or nil, text = on and BY[r.id].yes or nil})
  end
  vh.on("town_rule_ask", tell)
  function M.at() return H.office({"City Hall", "Town Hall"}) end

  -- ---------------------------------------------------------------- the vote
  local function count(seats) local c = 0 for _, v in ipairs(seats) do if v > 0 then c = c + 1 end end return c end
  local function result(half)
    local t = BY[st.topic]
    if not t then return end
    local seats = {}
    for i, v in ipairs(st.seats) do seats[i] = v + (half and v == 0 and 1 or 0) end
    if st.vote and not st.side then               -- in writing: it moves the one who is nearest to you, by one
      local best
      for i, v in ipairs(seats) do local away = st.vote == "yes" and v <= 0 and -v or st.vote == "no" and v > 0 and v; if away and (not best or away < best[2]) then best = {i, away} end end
      if best then seats[best[1]] = seats[best[1]] + (st.vote == "yes" and 1 or -1) end
    end
    local yes = count(seats) >= 3
    local mine = st.side or st.vote
    st.last = {topic = t.id, yes = yes, votes = count(seats), day = S.day(), mine = mine}
    st.rule = yes and {id = t.id, till = S.day() + (half and EVERY // 2 or EVERY)} or nil
    st.topic, st.seats, st.told, st.side, st.vote, st.next = nil, nil, nil, nil, nil, S.day() + EVERY
    save()
    T.L.unvisit("meeting")
    T.L.drop("meeting")
    local text = t.title .. ": " .. count(seats) .. " of 5 for it. " .. (yes and t.yes .. (half and " For five days, as a trial." or " For ten days.") or "Nothing changes.")
    vh.note{kind = "info", title = "Town meeting", text = text, seconds = 12}
    S.news("The town meeting decided: " .. t.title:gsub("^%u", string.lower) .. (yes and ", yes" or ", no"), {kind = "city", big = true})
    if mine then S.deed("town_meeting", {points = 1, seen = "witness"}) end
    vh.emit("town_meeting", {topic = t.id, title = t.title, yes = yes, mine = mine})
    log("%s: %d of 5, %s, you: %s", t.id, count(seats), yes and "yes" or "no", tostring(mine))
    tell()
  end
  M.result = result
  function M.whyNot()
    if not st.topic then return "No meeting is called" end
    if st.day > S.day() then return "It is " .. days(st.day - S.day()) end
    if S.hour() < FROM or S.hour() >= TO then return "Between 17 and 21" end
    local s, d = M.at()
    if not s then return "Needs the part Map markers" end
    if d > NEAR then return "Come to the town hall" end
    return H.busy()
  end
  local busy = false
  function M.go()                                 -- inside: three things to decide
    local why = M.whyNot()
    if why or busy then return H.say(why or "one moment") end
    local t = BY[st.topic]
    busy = true
    local function stop() busy = false H.say("they go on without you for now. It ends at nine") end
    local function ask(o, fn)
      o.seconds = 90
      o.on_answer = function(id) if not id or st.topic ~= t.id then return stop() end vh.after(300, function() fn(id) end) end
      if not vh.talk(o) then busy = false; H.say("not now. Try again in a moment") end
    end
    ask({name = "The chair", side = "Town meeting", text = t.title .. "? " .. t.pro .. ". " .. t.con .. ". Who else wants to speak?", options = {{id = "yes", text = "I am for it"}, {id = "no", text = "I am against it"}, {id = "hear", text = "I only listen"}}}, function(side)
      if side == "hear" then busy = false return result() end
      ask({name = "The chair", side = "Town meeting", text = "Two minutes. Go ahead.", options = SPEECH}, function(how)
        if st.side == nil then
          for i, v in ipairs(st.seats) do if TASTE[i] == how then st.seats[i] = math.max(-2, math.min(2, v + (side == "yes" and 2 or -2))) end end
          st.side, st.how = side, how
          save()
        end
        local c = count(st.seats)
        if side == "yes" and c < 3 or side == "no" and c >= 3 then
          return ask({name = "The chair", side = "Town meeting", text = "It is close. Some of us would try it for five days and look again. What do you say?", options = {{id = "half", text = "Five days are better than nothing"}, {id = "all", text = "All or nothing"}}}, function(what) busy = false result(what == "half") end)
        end
        busy = false
        result()
      end)
    end)
  end

  -- ---------------------------------------------------------------- the calendar
  local function call()                           -- the next one: in two days, or later when that day is taken
    local list = {}
    for _, t in ipairs(TOPICS) do if obeyed(t.id) and (not st.last or st.last.topic ~= t.id) then list[#list + 1] = t end end
    if #list == 0 then list[1] = TOPICS[1] end
    local t = list[math.random(#list)]
    st.topic, st.seats, st.side, st.vote = t.id, {}, nil, nil
    for i = 1, 5 do st.seats[i] = math.random(-1, 1) end
    st.day = T.L.visit("meeting", "Town meeting: " .. t.title, S.day() + 2, 18, M.at())
    save()
    T.L.send{id = "meeting", sender = "Town hall", subject = "Town meeting: " .. t.title:gsub("^%u", string.lower), due = st.day, app = ID .. ".city", path = "meeting", answers = {{id = "yes", text = "I am for it"}, {id = "no", text = "I am against it"}},
      text = "It is " .. days(st.day - S.day()) .. ", between 17 and 21 at the town hall. " .. t.pro .. ". " .. t.con .. ". What is decided holds for ten days. Come and speak, or vote in writing: that counts less."}
    log("%s on day %d", t.id, st.day)
  end
  M.call = call
  T.L.answered(function(id, what)
    if id ~= "meeting" or not st.topic or st.side or what ~= "yes" and what ~= "no" then return end
    st.vote = what
    save()
    H.say("your vote is in. You can still come and speak")
  end)
  local seen
  function M.tick()                               -- every few seconds
    if H.cfg.meeting == false or H.mission() or not H.me() then return end
    local today = S.day()
    if seen ~= today then
      if seen == nil or today < seen then         -- a start or an older save: nothing lies further ahead than it can
        if st.next then st.next = math.min(st.next, today + EVERY) end
        if st.day then st.day = math.min(st.day, today + 14) end
        if st.rule then st.rule.till = math.min(st.rule.till, today + EVERY) end
      end
      seen = today
      vh.emit("town_rule_ask", {})
      save()
      vh.after(1500, tell)
    end
    if not st.next then st.next = today + 3; save() end      -- not only on a new day: what was kept may come back without it
    if st.topic and not BY[st.topic] then st.topic = nil end
    if st.topic and not busy and (today > st.day or today == st.day and S.hour() >= TO) then return result() end
    if not st.topic and today >= st.next - 2 and S.hour() >= 9 and vh.ticks() > 20000 then call() end
  end
  vh.on("date_ask", function() if st.topic then T.L.again("meeting", "Town meeting: " .. BY[st.topic].title, st.day, 18, M.at()) end end)
  function M.stop() busy = false end
  function M.reload() local now = vh.store.get("meeting", {}) if type(now) == "table" then st, seen = now, nil end end
  function M.off() if st.topic then T.L.unvisit("meeting"); T.L.drop("meeting") end st.topic, st.rule = nil, nil; save(); tell() end
  function M.text()
    if st.topic then return BY[st.topic].title .. ", " .. days(st.day - S.day()) end
    return "the next one is called " .. days(math.max(0, (st.next or S.day() + 3) - 2 - S.day()))
  end
  function M.page()                               -- in the City app
    local p = {title = "Town meeting"}
    local function add(i) p[#p + 1] = i end
    local r = st.rule and M.rule(st.rule.id) and BY[st.rule.id]
    add({kind = "head", text = r and r.title or "No rule holds now", right = r and "until " .. (st.rule.till == S.day() and "tonight" or days(st.rule.till - S.day())) or nil, sub = r and r.yes or "Every ten days the town decides one thing.", tone = r and "good" or nil})
    local t = st.topic and BY[st.topic]
    if t then
      add({kind = "section", text = "The next one: " .. days(st.day - S.day())})
      add({text = t.title, sub = "Yes means: " .. t.yes, right = st.side and "you spoke" or st.vote and "you voted " .. st.vote or nil})
      add({kind = "text", text = t.pro .. ". " .. t.con .. "."})
      add({kind = "button", text = "Go in and speak", why = M.whyNot(), on = M.go})
      if not st.side then
        add({kind = "button", text = "Vote yes in writing", why = st.vote and "You have voted" or nil, on = function() st.vote = "yes"; save() end})
        add({kind = "button", text = "Vote no in writing", why = st.vote and "You have voted" or nil, on = function() st.vote = "no"; save() end})
      end
      add({kind = "text", tone = "quiet", text = "What you say there counts more than a letter. It takes a minute."})
    else add({text = "The next one is called", right = days(math.max(0, (st.next or S.day() + 3) - 2 - S.day()))}) end
    if st.last and BY[st.last.topic] then add({kind = "section", text = "The last one"}); add({text = BY[st.last.topic].title, right = st.last.yes and "yes" or "no", sub = st.last.votes .. " of 5 for it"}) end
    return p
  end
  return M
end

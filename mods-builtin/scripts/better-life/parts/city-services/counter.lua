-- City services, the counters: while an office is open, somebody stands outside it with a clipboard. You take a number, wait until it is
-- called, and do there what else the phone does: the day pass costs less, a report is taken in person, and lost property is handled
-- here only. The clerk is one person of the stage (stage.lua), is placed while you do not look, and goes when you are gone.
--   lost property   things out of your bag that you do not want to keep (the groups "loot" and "valuables" of vh.goods). After a night the
--                   owner may have come: a finder's reward. Otherwise it is yours again after three days, for the asking

return function(vh, H)
  local n, cfg, S = H.n, H.cfg, H.S
  local function log(...) H.log(string.format(...)) end
  local NEAR, SERVE, LEAVE = 90, 6000, 25        -- metres: the clerk comes; ms for each number; metres: you gave up the queue
  local PASS, SEND = 7, 5                        -- dollars: the day pass at the counter; having a reward sent
  local KEEP_DAYS, MOST = 3, 8
  local CLERKS = {
    office = {"s_f_x_aa_officeworkermid_00", "s_m_x_aa_officeworkermid_00", "s_f_x_aa_officeworkercasual_00", "s_m_x_aa_officeworkercasual_00"},
    police = {"s_f_x_aa_officeworkersecurityreception_00", "s_m_x_aa_officeworkersecurityreception_00"},
  }
  local lost, lastNo = {}, 0                     -- {no, id, name, day, out = "owner"/"nobody", told, reward}
  local clerk, queue                             -- {office, place, q}; {office, number, serving, nextAt}
  local building, tryAt = false, 0
  local F = {PASS = PASS}

  local function load_()
    lost = {}
    for _, l in ipairs(vh.store.get("lost", {}) or {}) do if type(l) == "table" and tonumber(l.day) and type(l.name) == "string" and type(l.id) == "string" then lost[#lost + 1] = l end end
    lastNo = tonumber(vh.store.get("lost.last", 0)) or 0
  end
  local function save() vh.store.set("lost", lost) vh.store.set("lost.last", lastNo) end
  load_()

  -- ---------------------------------------------------------------- lost property
  local function key(text) return math.tointeger(tonumber(text)) end
  local function inBag()                         -- up to six things in your bag that somebody may miss
    local out = {}
    local inv = vh.has("goods") and n("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", H.me())
    if not inv or inv == 0 then return out end
    for _, group in ipairs({"valuables", "loot"}) do
      for _, i in ipairs(vh.goods(group) or {}) do
        local c = #out < 6 and tonumber((n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", inv, i.hash, false))) or 0
        if c > 0 then out[#out + 1] = {hash = i.hash, name = i.name, count = c} end
      end
    end
    return out
  end
  local function handIn(i)
    if #lost >= MOST then return H.say("the shelf is full: ask about the things that lie there first") end
    local ok, why = vh.take_item(i.hash, 1)
    if not ok then return H.say("that did not work: " .. tostring(why)) end
    lastNo = lastNo + 1
    table.insert(lost, 1, {no = lastNo, id = string.format("0x%X", i.hash), name = i.name, day = S.day(), out = math.random(100) <= 60 and "owner" or "nobody"})
    save()
    S.deed("lost_property", {points = 2, seen = "witness"})
    log("lost property %d: %s", lastNo, i.name)
    vh.note{kind = "receipt", title = "Lost property", text = i.name .. " is handed in. We write to you when somebody asks for it."}
  end
  local function state(l)                        -- "waits", "reward" or "yours"
    local days = math.abs(S.day() - l.day)       -- an older save: the days still pass
    if l.out == "owner" and days >= 1 then return "reward" end
    if l.out == "nobody" and days >= KEEP_DAYS then return "yours" end
    return "waits", KEEP_DAYS - days
  end
  local function drop(l) for i, o in ipairs(lost) do if o == l then table.remove(lost, i) return save() end end end
  local function fetch(l, sent)                  -- what has become of it is handed to you
    local s = state(l)
    if s == "reward" then
      local sum = math.max(1, S.wage(l.reward or 40) - (sent and SEND or 0))
      local ok, why = vh.cash_add(sum)
      if not ok then return H.say("the reward could not be paid: " .. tostring(why)) end
      vh.emit("income", {from = H.ID, what = "Finder's reward", sum = sum, kind = "prize"})
      vh.note{kind = "receipt", title = "Lost property", text = "The owner of " .. l.name .. " thanks you.", amount = "+ $" .. sum}
    elseif s == "yours" then
      if sent then return H.say("fetch it at a counter") end
      local ok, why = vh.give_item(key(l.id), 1)
      if not ok then return H.say("that did not work: " .. tostring(why)) end
      vh.note{kind = "receipt", title = "Lost property", text = l.name .. " is yours: nobody has asked for it."}
    else return end
    log("lost property %d: %s", l.no, s)
    drop(l)
  end
  local function letters()                       -- something has become of it
    if S.hour() < 8 or not S.me() then return end
    for _, l in ipairs(lost) do
      if not l.told and state(l) ~= "waits" then
        l.told = true
        if l.out == "owner" then l.reward = math.random(2, 9) * 10 end
        save()
        local text = l.out == "owner" and "The owner of " .. l.name .. " has been here and left a reward for you. Fetch it at a counter, or have it sent for $" .. SEND .. "."
          or "Nobody has asked for " .. l.name .. ". You may fetch it at a counter, it is yours."
        if H.runs("phone") then vh.emit("mail", {from = H.ID, sender = "Lost property office", subject = "About " .. l.name:sub(1, 50), text = text, app = H.ID .. ".city", path = "lost"})
        else vh.note{kind = "info", title = "Lost property", text = text} end
      end
    end
  end
  vh.every(20000, letters)
  F.letters = letters
  function F.page()                              -- in the City app
    local p = {title = "Lost property", {kind = "text", text = "What you found and do not want to keep is handed in at a counter: town hall, tax office or police station, while they are open."}}
    for _, l in ipairs(lost) do
      local s, more = state(l)
      p[#p + 1] = {text = l.name, sub = s == "waits" and (l.out == "nobody" and more or KEEP_DAYS) .. " days at most" or s == "reward" and "A reward waits for you" or "Yours: fetch it at a counter",
        right = s == "waits" and "nobody yet" or s == "reward" and "have it sent" or "yours", tone = s ~= "waits" and "good" or nil, on = s == "reward" and function() fetch(l, true) end or nil,
        confirm = s == "reward" and "Have the reward sent to you? It costs $" .. SEND .. "." or nil}
    end
    if #lost == 0 then p[#p + 1] = {kind = "text", text = "Nothing of yours lies here."} end
    return p
  end
  function F.waiting() local c = 0 for _, l in ipairs(lost) do if state(l) ~= "waits" then c = c + 1 end end return c end

  -- ---------------------------------------------------------------- at the counter
  local function talk(text, options, fn)
    local c = clerk
    if not c then return end
    c.panel = vh.talk{ped = c.q.ped, name = c.office.name, text = text, options = options, seconds = 60, on_answer = function(id) if clerk == c then c.panel = nil end if id then fn(id) end end}
  end
  local function handInTalk()
    local list, options = inBag(), {}
    if #list == 0 then return talk("There is nothing in your bag that anybody would miss.", {{id = "ok", text = "All right"}}, function() end) end
    for i, l in ipairs(list) do options[i] = {id = tostring(i), text = l.name, right = l.count > 1 and "x " .. l.count or nil} end
    options[#options + 1] = {id = "no", text = "I keep them"}
    talk("What did you find?", options, function(id) local i = list[tonumber(id) or 0]; if i then handIn(i) end end)
  end
  local function served()                        -- your number is called
    local c = clerk
    if not c then return end
    local o, options = c.office, {}
    if o.id == "police" then
      options[#options + 1] = {id = "report", text = "I want to report a crime", why = H.report.why()}
    else options[#options + 1] = {id = "pass", text = "A day pass for bus and rail", right = "$" .. PASS, why = H.hasPass() and "You have one" or nil} end
    options[#options + 1] = {id = "hand", text = "I found something"}
    for _, l in ipairs(lost) do if #options < 6 and state(l) ~= "waits" then options[#options + 1] = {id = "lost" .. l.no, text = "About " .. l.name:sub(1, 50)} end end
    if vh.has("phone_open") then options[#options + 1] = {id = "phone", text = o.link .. " on the phone"} end
    options[#options + 1] = {id = "bye", text = "Nothing, thank you"}
    talk("What can I do for you?", options, function(id)
      if id == "pass" then H.buyPass(PASS)
      elseif id == "report" then H.report.start()
      elseif id == "hand" then vh.after(300, handInTalk)
      elseif id == "phone" then H.go(o.app, o.path, o.needs)
      else for _, l in ipairs(lost) do if id == "lost" .. l.no then return fetch(l) end end end
    end)
  end
  local function takeNumber()
    local c = clerk
    if not c or c.panel then return end
    if c.served and vh.ticks() - c.served < 60000 then return served() end       -- just been there: no second wait
    if queue then return end
    local serving = math.random(20, 79)
    queue = {clerk = c, serving = serving, number = serving + math.random(1, 3), nextAt = vh.ticks() + SERVE}
    log("counter %s: number %d, %d is served", c.office.id, queue.number, serving)
  end
  local function leaveQueue() if queue then queue = nil; vh.task_line("counter") end end
  local function gone(why)
    local c = clerk
    clerk = nil
    leaveQueue()
    if c and c.panel then vh.note_close(c.panel) end
    if c and why then S.leave(c.q, why) end
  end
  local function place(o, s)                     -- somebody comes to stand there
    building = true
    vh.after(0, function()
      local at, road = H.roadside(s, s.ground or S.pos(S.me()).z)
      local me = S.me()
      if at and me and S.seen(at) and S.far(at, S.pos(me)) < 45 then building = false return end      -- you would see them appear
      local q, why
      if at then
        q, why = S.person{model = o.id == "police" and CLERKS.police or CLERKS.office, at = at, heading = math.atan(-(road.x - at.x), road.y - at.y), pose = "clipboard", name = o.name,
          text = "Take a number", radius = 3, on_use = takeNumber, gone = function(reason) if clerk and clerk.office == o then clerk.q.over = true; gone() log("counter %s: %s", o.id, tostring(reason)) end end}
      end
      building = false
      if q then clerk = {office = o, place = s, q = q}; log("counter %s: somebody stands there, %.0f m away", o.id, S.far(at, S.pos(S.me())))
      else tryAt = vh.ticks() + 60000; log("counter %s: nobody (%s)", o.id, at and tostring(why) or "no road") end
    end)
  end
  vh.every(2000, function()
    local now, me = vh.ticks(), S.me()
    if not me then return end
    local here = S.pos(me)
    if clerk then
      local _, open = H.hours(clerk.office)
      if not open or not cfg.counter then return gone(cfg.counter and "closed" or "switched off") end
      if S.far(S.pos(clerk.q.ped), here) > NEAR + 30 then gone("you left") end
      return
    end
    if building or not cfg.counter or now < tryAt or n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) ~= 0 or S.car(me) or H.mission() then return end
    for _, o in ipairs(H.OFFICES) do
      if o.counter then
        local s, d = H.office(o.words)
        local _, open = H.hours(o)
        if s and d < NEAR and open and S.room() > 0 then return place(o, s) end
      end
    end
  end)
  vh.every(500, function()                       -- the queue
    local q = queue
    if not q then return end
    local me, now = S.me(), vh.ticks()
    if not me or q.clerk ~= clerk or not S.alive(clerk.q.ped) or S.far(S.pos(me), S.pos(clerk.q.ped)) > LEAVE then leaveQueue() return end
    if now >= q.nextAt then q.serving, q.nextAt = q.serving + 1, now + SERVE end
    if q.serving >= q.number then clerk.served = now; leaveQueue() return served() end
    vh.task_line("counter", {left = clerk.office.name, mid = "Your number is " .. q.number, right = "now " .. q.serving})
  end)
  function F.text()
    if queue then return "you wait, number " .. queue.number end
    return clerk and clerk.office.name .. ": somebody is there" or "nobody near you"
  end
  function F.stop(why) gone(why or "stopped") end
  return F
end

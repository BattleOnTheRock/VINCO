-- The people you know. Part of Conversations (main.lua loads it). VINCO, PolyForm Noncommercial 1.0.0.
-- Whoever tells you their name, or talks with you for longer, is remembered, up to sixty: look, name, place, hour, what you had with each other, how they feel. That
-- stays over a restart of the game. You meet them again only in two ways: by appointment, or at their usual place at about the same
-- hour, one a day. They are made out of sight by stage.lua, and none of them during a mission.
-- Stories: some have something on their mind, told over three to five meetings. What is said stands in talk_stories.txt as moments
-- st_<story>_<meeting>; the word do=next makes the next appointment, do=close ends the story well, do=drop ends it.
-- Events: "known_add" {from, who, name, model, note}, "known_ask" -> "known" {list}; "headlines" are what people talk about;
-- "case_open", "job_ask"/"job_offer"/"job_take" for work they know of; "contacts" for the phone, dates for Planner.
return function(vh, kit, S)
  local P = kit.people
  local K = {}
  local talk                                     -- set by bind()
  local MOST, WAIT = 60, 3                       -- how many are kept; appointments missed before a story ends
  local list = vh.store.get("known", {})
  if type(list) ~= "table" then list = {} end
  local number = 0
  for i = #list, 1, -1 do
    local r = list[i]
    if type(r) ~= "table" or type(r.id) ~= "string" or type(r.name) ~= "string" then table.remove(list, i)
    else
      r.flags, r.done = type(r.flags) == "table" and r.flags or {}, type(r.done) == "table" and r.done or {}
      number = math.max(number, tonumber(r.id:match("%d+")) or 0)
    end
  end
  local here                                     -- who stands there now because of us: {q, r}
  local function save() vh.store.set("known", list) end
  local function set(name) return kit.set and kit.set[name] end
  local function log(...) vh.log("talk: " .. string.format(...)) end
  local function tr(text) return vh.translate and vh.translate(text) or text end
  local function clamp(v, a, b) return math.max(a, math.min(b, v)) end

  K.stories = {                                  -- in the order of talk_stories.txt: how many meetings
    {id = "brother", title = "The lost brother", n = 4}, {id = "recipe", title = "Grandma's recipe", n = 3}, {id = "rent", title = "The rent", n = 4},
    {id = "song", title = "The unfinished song", n = 3}, {id = "boat", title = "The old boat", n = 4}, {id = "letter", title = "The old letter", n = 3},
    {id = "interview", title = "The interview", n = 3}, {id = "cat", title = "The cat upstairs", n = 3}, {id = "run", title = "The big run", n = 4},
    {id = "stall", title = "The food stall", n = 5}, {id = "seen", title = "What they saw", n = 3}, {id = "exam", title = "The driving test", n = 3},
  }
  local BY = {}
  for _, s in ipairs(K.stories) do BY[s.id] = s end

  -- ---------------------------------------------------------------- the list
  local LONG = 5                                 -- that many lines are a longer talk
  local function worth(r) return (r.story and 1000000 or 0) + (r.date and 500000 or 0) + (r.unnamed and -100000 or 0) + (tonumber(r.last) or 0) end
  local function called(r) return r.unnamed and tr("Somebody you talked to") or r.name end
  local function put(r)
    list[#list + 1] = r
    while #list > MOST do                         -- the one you have not seen for longest makes room
      local low
      for i, o in ipairs(list) do if o ~= r and (not low or worth(o) < worth(list[low])) then low = i end end
      table.remove(list, low)
    end
    return r
  end
  local function place(r)                        -- where and when you meet: their usual place from now on
    local p = S.me()
    if not p then return end
    local at = S.pos(p)
    r.x, r.y, r.z, r.place, r.hour = math.floor(at.x * 10) / 10, math.floor(at.y * 10) / 10, math.floor(at.z * 10) / 10, S.area(at), S.hour()
  end
  function K.learn(p, m, note)                   -- P: the person, M: their mind in talk.lua
    if m.rec then return m.rec end
    if kit.arrest and p and kit.arrest.has(p) then return nil end
    number = number + 1
    local r = {id = "k" .. number, name = m.name, key = p and S.keep(p) or nil, kind = m.who and m.who.kind, mood = m.mood, met = m.met, last = S.day(), note = note or "", flags = {}, done = {}}
    place(r)
    m.rec = put(r)
    save()
    log("you know %s now (%s), %d in all", r.name, r.place, #list)
    return r
  end
  vh.on("known_add", function(_, v)
    if type(v) ~= "table" or type(v.name) ~= "string" or v.name == "" then return end
    local m = type(v.who) == "string" and talk and talk.mind(v.who)
    local r = m and m.rec
    for _, o in ipairs(list) do if not r and o.name == v.name and o.key == v.model then r = o end end
    if not r then
      number = number + 1
      r = {id = "k" .. number, key = type(v.model) == "string" and v.model or nil, mood = 0, met = 1, last = S.day(), flags = {}, done = {}}
      place(r)
      put(r)
      if m then m.rec = r end
    end
    r.unnamed = nil
    r.name, r.note = v.name:sub(1, 24), tostring(v.note or r.note or ""):sub(1, 90)
    if m then m.name, m.flags.named, m.flags.known = r.name, true, true end
    save()
  end)
  function K.list()
    local out = {}
    for _, r in ipairs(list) do if not r.unnamed then out[#out + 1] = {id = r.id, name = r.name, model = r.key, place = r.place, hour = r.hour, note = r.note, mood = r.mood} end end
    return out
  end
  vh.on("known_ask", function() vh.emit("known", {list = K.list()}) end)
  function K.count() return #list end
  function K.clear()
    for _, r in ipairs(list) do if r.date then S.undate(r.id) end end
    if here then S.leave(here.q, "forgotten") end
    list = {}
    save()
  end

  -- ---------------------------------------------------------------- what talk.lua asks
  function K.mine(p) return here ~= nil and here.q.ped == p end      -- ours, not somebody of the game's story
  function K.adopt(p, m)                         -- a mind begins: is it somebody you know?
    if not K.mine(p) then return end
    local r = here.r
    m.rec, m.name, m.mood, m.met = r, r.name, clamp(math.floor(tonumber(r.mood) or 0), -4, 4), math.max(1, tonumber(r.met) or 1)
    m.flags.named, m.flags.known = not r.unnamed or nil, true
    if m.who and r.kind then m.who.kind = r.kind end
    for w in pairs(r.flags) do m.flags[w] = true end
  end
  local rumours, rumoursAt, told = {}, -1e9, 0
  local lost = vh.store.get("lost", nil)         -- {name, day, place, letter}: the last one of them who died
  if type(lost) ~= "table" or type(lost.name) ~= "string" or not tonumber(lost.day) then lost = nil end
  vh.on("headlines", function(_, v) if type(v) == "table" and type(v.list) == "table" then rumours, rumoursAt = v.list, vh.ticks() end end)
  local function rumour()                        -- the text; and 1 or -1 when it is a story about you and the paper knows your face
    if #rumours == 0 or vh.ticks() - rumoursAt > 180000 then return nil end
    local h = rumours[told % #rumours + 1]
    if type(h) ~= "table" or type(h.text) ~= "string" or h.text == "" then return nil end
    return h.text, (tonumber(h.step) or 0) >= 2 and tonumber(h.side) or 0
  end
  local function untold()                        -- the stories nobody has told you yet; at most three run at a time
    local free, taken, running = {}, {}, 0
    for _, o in ipairs(list) do if o.story then taken[o.story] = true; running = running + 1 end for id in pairs(o.done) do taken[id] = true end end
    if not set("stories") or running >= 3 then return free end
    for _, s in ipairs(K.stories) do if not taken[s.id] then free[#free + 1] = s end end
    return free
  end
  function K.facts(m, f)
    local r = m.rec
    f.known, f.st_on = m.flags.known, r ~= nil and r.story ~= nil
    if m.tale == nil then m.tale = (kit.dice or math.random)() < 0.6 end      -- not everybody has something on their mind
    f.tale = m.tale and not f.st_on and m.mood >= 0 and m.who and m.who.kind ~= "gang" and m.who.kind ~= "police" and #untold() > 0 or false
    f.date_set, f.date_now = r ~= nil and r.date ~= nil, here ~= nil and here.r == r and here.date or nil
    f.missed = f.date_now ~= nil and (tonumber(r.missed) or 0) > 0 or nil
    local text, side = rumour()
    f.rumour, f.rumour_good, f.rumour_bad = text ~= nil, text ~= nil and side > 0, text ~= nil and side < 0
    f.mourning = f.known and lost ~= nil and S.day() - lost.day <= 3 or nil
  end
  function K.flag(m, w) if m.rec and w:sub(1, 2) == "s_" then m.rec.flags[w] = true end end
  function K.side(m)                             -- beside the name when a talk begins: what you had with each other
    local r = m.rec
    if not r or not m.flags.known then return nil end
    if r.story and BY[r.story] then return tr(BY[r.story].title) end
    return (tr("Seen {n} times"):gsub("{n}", tostring(m.met + 1)))
  end
  function K.moment(m, book)                     -- where the talk begins: their story, when it is time for it
    local r = m.rec                              -- not while they are angry with you
    if not r or not r.story or not BY[r.story] or (tonumber(r.told) or 0) >= S.day() or (tonumber(m.mood) or 0) <= -2 then return nil end
    local name = "st_" .. r.story .. "_" .. r.step
    return book.moments[name] and name or nil
  end
  local quit
  function K.over(t)                             -- a talk has ended
    local m = t.m
    if not m.rec and (m.flags.named or m.mood >= 3 or t.turns >= LONG and m.mood >= 0) and set("known") then
      local new = K.learn(t.p, m)
      if new and not m.flags.named then new.unnamed = true end
    end
    local r = m.rec
    if not r then return end
    if m.flags.named then r.unnamed = nil end
    r.mood, r.met, r.last = m.mood, m.met, S.day()
    if here and here.r == r then
      r.seen = S.day()
      if r.date and here.date and not here.next then r.date, r.missed = nil, nil; S.undate(r.id) end      -- you came: that appointment is kept
      if r.mood <= -3 and (r.story or r.date) then quit(r, "you fell out")      -- nobody comes back to somebody they cannot stand
      elseif r.story and not r.date then K.date(r, 1) end      -- the story goes on tomorrow
      local h = here
      vh.after(4000, function() if here == h and not talk.busy() then S.leave(h.q, "parted") end end)
    end
    save()
  end

  -- ---------------------------------------------------------------- appointments
  function K.date(r, days, away)                 -- AWAY: not where you stand, but where they always are
    if not away or not r.x then place(r) end
    r.date = {day = S.day() + (days or 1), hour = r.hour}
    if here and here.r == r then here.next = true end
    S.date(r.id, tr("Meet") .. " " .. r.name, r.date.day, r.date.hour, {x = r.x, y = r.y, z = r.z})
    save()
  end
  local function tell() for _, r in ipairs(list) do if r.date and r.x then S.date(r.id, tr("Meet") .. " " .. r.name, r.date.day, r.date.hour, {x = r.x, y = r.y, z = r.z}) end end end
  vh.on("date_ask", tell)
  function quit(r, why)
    if r.story then r.done[r.story] = true; log("the story %s with %s ends: %s", r.story, r.name, why) end
    r.story, r.step, r.told, r.missed, r.date = nil, nil, nil, nil, nil
    S.undate(r.id)
    save()
  end
  local function late(r)                         -- nobody came
    if r.date and r.date.story then              -- a mission kept you: that is nobody's fault. Tomorrow at the same hour, and nothing is counted
      K.date(r, 1, true)
      vh.emit("mail", {from = "conversations", sender = r.name, subject = "Another day", text = "I heard you could not get away. Tomorrow at the same time, at the same place?"})
      return log("%s waited through a mission: excused", r.name)
    end
    r.missed = (tonumber(r.missed) or 0) + 1
    r.mood = clamp((tonumber(r.mood) or 0) - 1, -4, 4)
    if r.story and r.missed < WAIT then
      K.date(r, 1, true)
      vh.emit("mail", {from = "conversations", sender = r.name, subject = "You did not come", text = "I waited for you. Tomorrow at the same time, at the same place? After that I'll stop asking."})
    else quit(r, "you did not come") end
    log("%s waited for nothing, %d times", r.name, r.missed or WAIT)
  end
  local function hours(r)                        -- minutes until the appointment, below 0 when it has begun
    return r.date.day * 1440 + r.date.hour * 60 - S.minute()
  end

  -- ---------------------------------------------------------------- they stand there
  local function hidden(at, from)                -- a place out of sight near AT: there, or where a passer-by stands now
    local d = S.far(at, from)
    if d > 25 and (d > 70 or not S.seen(at)) then return at end
    for _, p in ipairs(vh.nearby_people(70, 24)) do
      local q = S.pos(p)
      if S.far(q, from) > 18 and S.far(q, at) < 90 and not S.car(p) and not S.seen(q) then return {x = q.x + 1, y = q.y, z = q.z} end
    end
  end
  -- Somebody you know by name has died: the paper has a line, their people write the next day, and the others you know speak of it for three days.
  function K.mourn(r, byYou)
    lost = {name = r.name, day = S.day(), place = r.place, letter = not byYou}
    vh.store.set("lost", lost)
    vh.emit("diary_line", {from = "conversations", text = byYou and r.name .. " is dead. I was there. I do not want to write more about it" or r.name .. " is dead. We talked " .. (tonumber(r.met) or 1) .. " times"})
    S.news("Flowers lie at the roadside in " .. S.area() .. ". " .. r.name .. " was known to everybody here", {kind = "people"})
    log("%s is dead%s", r.name, byYou and ", through you" or "")
  end
  local function letter()                        -- the next day
    if not lost or not lost.letter or S.day() <= lost.day then return end
    lost.letter = false
    vh.store.set("lost", lost)
    vh.emit("mail", {from = "conversations", sender = "The family", subject = "news of " .. lost.name,
      text = "We found your name in the notebook, with a little star beside it. " .. lost.name .. " talked about you. We wanted you to hear it from us, and to say thank you for the time."})
  end
  local function come(r, date)
    if here or not r.key or S.room() == 0 then return false, "full" end
    local at = {x = r.x, y = r.y, z = r.z}
    local from = hidden(at, S.pos(S.me()))
    if not from then return false, "seen" end
    local h = {r = r, date = date or nil, walks = S.far(from, at) > 3 and at or nil}
    local q, why = S.person{model = r.key, at = from, pose = not h.walks and "wait" or nil, name = called(r), text = tr("Talk to") .. " " .. called(r), radius = 2.5,
      on_use = function(o) if talk and not talk.busy() then talk.open(o.ped) end end,
      stay = 600000, gone = function(reason, q0)
        if here == h then here = nil; log("%s is gone: %s", r.name, tostring(reason)) end
        if reason == "dead" then                 -- nobody meets them again, and their story ends here
          quit(r, "dead")
          for i = #list, 1, -1 do if list[i] == r then table.remove(list, i) end end
          save()
          vh.emit("calm", {by = -0.15})
          if not r.unnamed then K.mourn(r, q0 and S.there(q0.ped) and vh.native("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q0.ped, S.me(), true, false) == true) end
        end
      end}
    if not q then return false, why end
    h.q, here = q, h
    local timer, aims                             -- cower.lua leaves the people of a mod alone, so a gun or a blow between two talks is looked at here
    timer = vh.every(500, function()
      if here ~= h then return vh.cancel(timer) end
      local p, you = q.ped, S.me()
      if not S.alive(p) or not you or talk and talk.busy() then return end      -- in a talk talk.lua sees to it
      local hit = vh.native("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", p, you, true, false) == true
      if not hit and vh.native("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", vh.native("PLAYER::GET_PLAYER_INDEX"), p) ~= true then aims = nil return end
      aims = (aims or 0) + 1
      if not hit and aims < 2 then return end
      r.mood = clamp((tonumber(r.mood) or 0) - (hit and 4 or 3), -4, 4)
      local m = talk and talk.mind(tostring(p))
      if m then m.mood = r.mood end
      if r.mood <= -3 then quit(r, "you frightened them away") else save() end
      if vh.has("say") then vh.say(p, "shocked_loud") end
      S.leave(q, hit and "hit" or "gun", "flee")
    end)
    if h.walks then vh.native("TASK::TASK_GO_TO_ENTITY", q.ped, S.me(), -1, 2.5, 1.4) end      -- you are there already: they come to you
    r.seen = S.day()
    log("%s is at %s, %s", r.name, r.place or "their place", date and "as agreed" or "as always")
    vh.emit("known", {list = K.list()})
    return true
  end
  function K.look()                              -- every few seconds: is one of them where you are?
    letter()
    if here then return end
    if not set("known") or #list == 0 then return end
    if not S.free() then                         -- a mission, or the police after you: nobody comes. An appointment that falls into
      if vh.has("mission") and vh.mission() == true then      -- a mission is remembered as that (see late())
        for _, r in ipairs(list) do if r.date and hours(r) <= 60 and hours(r) >= -180 then r.date.story = true end end
      end
      return
    end
    local today, hour, me = S.day(), S.hour(), S.pos(S.me())
    for _, r in ipairs(list) do                  -- who waits for you comes first
      if r.date then
        local left = hours(r)
        if left < -180 then return late(r) end
        if left <= 60 and S.far(r, me) < 110 and come(r, true) then return end
      end
    end
    for _, r in ipairs(list) do
      if r.x and not r.date and (tonumber(r.last) or today) < today and r.seen ~= today and math.min((hour - r.hour) % 24, (r.hour - hour) % 24) <= 1 then
        local d = S.far(r, me)
        if d > 25 and d < 110 and come(r, false) then return end
      end
    end
  end
  function K.now()                               -- the row: the next one comes at once
    if here then return vh.notify(called(here.r) .. " is here already") end
    local best
    for _, r in ipairs(list) do if r.key and (not best or r.date and not best.date) then best = r end end
    if not best then return vh.notify("You know nobody yet. Ask people for their name") end
    vh.after(100, function()
      place(best)
      local ok, why = come(best, best.date ~= nil)
      if not ok then vh.notify(why == "seen" and "They can't come unseen here. Try another street" or "Too many people around") end
    end)
  end
  function K.stop() if here then S.leave(here.q, "stopped") end end

  -- ---------------------------------------------------------------- what a line can do
  local job                                      -- the work somebody knows of: {from, id, title, pay}
  function K.bind(people)
    talk = people
    local ACT, FILL = talk.acts, talk.fills
    for w, weight in pairs({known = 2, st_on = 6, tale = 6, date_set = 1, date_now = 3, missed = 4, rumour = 0, rumour_good = 5, rumour_bad = 5, mourning = 3.5, cases = 0}) do talk.words[w] = weight end
    FILL.rumour = function() local text = rumour() return text and tr(text) end
    FILL.lost = function() return lost and lost.name end
    FILL.job = function() return job and tr(job.title) end
    FILL.pay = function() return job and "$" .. job.pay end
    function ACT.story(t, _, done)               -- something is on their mind: one nobody has told you yet
      local r = t.m.rec
      if r and r.story then return done(true) end
      local free = untold()
      if #free == 0 then return done(false) end
      r = r or K.learn(t.p, t.m)
      if not r then return done(false) end
      t.m.flags.named, t.m.flags.known = true, true
      r.story, r.step, r.told = free[(kit.dice or math.random)(#free)].id, 1, nil
      r.note = BY[r.story].title
      save()
      log("a story begins: %s with %s", r.story, r.name)
      done(true)
    end
    function ACT.next(t, arg, done)              -- the next meeting: tomorrow, or in as many days
      local r = t.m.rec
      if r and r.story then
        r.told, r.step, r.missed = S.day(), r.step + 1, nil
        if r.step > BY[r.story].n then quit(r, "told") else K.date(r, tonumber(arg) or 1) end
      end
      done(true)
    end
    function ACT.close(t, _, done)               -- the story is told to its end
      local r = t.m.rec
      if r and r.story then
        S.deed("listened", {points = 3, seen = "witness", at = S.pos(S.me())})
        quit(r, "told to its end")
      end
      done(true)
    end
    function ACT.drop(t, _, done) if t.m.rec then quit(t.m.rec, "not your thing") end done(true) end
    function ACT.meet(t, _, done)
      if not set("known") then return done(false) end
      local r = t.m.rec or K.learn(t.p, t.m)
      if not r then return done(false) end
      t.m.flags.named, t.m.flags.known = true, true
      K.date(r, 1)
      vh.notify(tr("Tomorrow at the same time, right here") .. ": " .. r.name)
      done(true)
    end
    function ACT.case(t, _, done)                -- Cases takes it from here
      if not (vh.better and vh.better.running("cases")) then return done(false) end
      local r = t.m.rec
      vh.emit("case_open", {id = "talk-" .. (r and r.id or "x"), title = r and r.story and BY[r.story].title or "What they saw"})
      done(true)
    end
    local waiting
    vh.on("job_offer", function(_, v)
      if waiting and type(v) == "table" and v.ok ~= false and type(v.title) == "string" and type(v.from) == "string" and tonumber(v.pay) then waiting[#waiting + 1] = v end
    end)
    function ACT.job(_, _, done)                 -- the job mods are asked what there is
      waiting, job = {}, nil
      local mine = waiting
      vh.emit("job_ask", {})
      vh.after(600, function()
        if waiting ~= mine then return done(false) end
        waiting = nil
        local v = #mine > 0 and mine[(kit.dice or math.random)(#mine)] or nil
        if v then job = {from = v.from, id = v.id, title = v.title:sub(1, 60), pay = math.floor(tonumber(v.pay))} end
        done(job ~= nil)
      end)
    end
    function ACT.job_take(_, _, done)
      if not job then return done(false) end
      vh.emit("job_take", {from = job.from, id = job.id})
      log("work through somebody: %s, %s", job.from, tostring(job.id))
      job = nil
      done(true)
    end
    function ACT.heard(_, _, done) told = told + 1 done(true) end      -- the next one tells you something else
  end

  -- ---------------------------------------------------------------- the phone, the page
  local function when(r)
    if not r.hour then return tr(r.place or "") end
    return (r.place or "") .. ", " .. string.format("%d:00", r.hour)
  end
  vh.on("contacts_ask", function()
    local out, order = {}, {}
    for _, r in ipairs(list) do if not r.unnamed then order[#order + 1] = r end end      -- without a name there is no number either
    if #order == 0 then return end
    table.sort(order, function(a, b) local x, y = worth(a), worth(b) if x ~= y then return x > y end return a.id < b.id end)
    for i = 1, math.min(12, #order) do
      local r = order[i]
      local acts = {}
      if r.key and r.x then
        if r.date then acts[1] = {act = "drop", text = r.story and "I can't help any more" or "Call it off", confirm = "They will not wait for you any more."}
        else acts[1] = {act = "meet", text = "Meet tomorrow", right = string.format("%d:00", r.hour)} end
        acts[#acts + 1] = {act = "way", text = "Lead me there"}
      end
      out[i] = {id = r.id, name = r.name, sub = (r.note ~= "" and tr(r.note) .. ", " or "") .. when(r), acts = acts}
    end
    vh.emit("contacts", {from = "conversations", list = out})
  end)
  vh.on("contact_call", function(_, v)
    if type(v) ~= "table" or v.from ~= "conversations" then return end
    for _, r in ipairs(list) do
      if r.id == v.id then
        if v.act == "drop" then quit(r, "called off") elseif v.act == "meet" and r.x then K.date(r, 1, true)
        elseif v.act == "way" and r.x then vh.emit("guide_to", {name = r.name, x = r.x, y = r.y, z = r.z, from = "Conversations"}) end
        return
      end
    end
  end)
  function K.text()
    if not set("known") then return "off" end
    local names = 0
    for _, r in ipairs(list) do if not r.unnamed then names = names + 1 end end
    return #list == 0 and "nobody yet" or names == #list and tostring(#list) or names .. " by name, " .. #list - names .. " by sight"
  end
  function K.nextText()
    local best
    for _, r in ipairs(list) do if r.date and (not best or r.date.day * 24 + r.date.hour < best.date.day * 24 + best.date.hour) then best = r end end
    if not best then return "none" end
    local left = best.date.day - S.day()
    return best.name .. ", " .. (left <= 0 and "today" or left == 1 and "tomorrow" or "later") .. " " .. when(best)
  end
  function K.storyText()
    local n = {}
    for _, r in ipairs(list) do if r.story and BY[r.story] then n[#n + 1] = BY[r.story].title .. " " .. math.min(r.step, BY[r.story].n) .. "/" .. BY[r.story].n end end
    return #n > 0 and table.concat(n, ", ") or "none"
  end
  function K.get() return list, here end         -- for the test
  return K
end

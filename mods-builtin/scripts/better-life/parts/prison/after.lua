-- Prison, what comes after: probation, the people you met in there, a sentence the court gave you, and the search after a way out.
--   probation      three to six days of the game, after a killing up to 38. No weapon in your hand while an officer looks (you are warned first), report twice at a
--                  police station (stations.txt), and one evening somebody looks whether you are at home. The first breach is a warning,
--                  the second one goes to court (event "offence"), and probation is over with it
--   at home        inside, or within 60 m of one of the homes of Home and sleep (event "places"). Without a home of yours that evening
--                  is left out
--   the court      event "verdict": result "prison" is asked once, and stays on the page for a day of the game. Not begun by then: a warrant
--   acquaintances  "known_add", and in Contacts for a week: a friend can join your crew ("crew_add"), a dealer sells you a bandage, an enemy
--                  may come once, if the switch for it is on
--   the search     after a way out: three days. An officer who sees you for five seconds knows you: two stars, once in twenty minutes.
--                  With Police Supremacy the warrant does it instead
--   the people     your officer, the fresh start, the bail office and day release: aid.lua
-- Everything is kept for each of the two ("after_jason", "after_lucia"); what both shared before 1.1 goes to the one who is played first.
--   not served     a sentence of the court that was begun and ended in any way but served, bail or a way out (Stop it, the switch, a
--                  mission, another character, the game closed in the middle) waits again with the minutes that were left: "serving"
--   away           while the other one is played (or this part is off) the days of this one wait: nobody misses a report, an evening
--                  or the day to begin a sentence because they were not there ("on": the last day they were)
--   owed           money this part could not hand over (a full wallet and an account that says no, save protection) is tried again

return function(vh, H, S)
  local n, cfg = H.n, H.cfg
  local A = {}
  local GAUZE = 0xA059B91C
  local my, whose, B
  -- The court's sentence was begun and not served: what is left of it waits again. left: milliseconds; nil: as the last room noted it.
  local function back(left)
    local q = my.serving
    my.serving = nil
    if type(q) ~= "table" or my.due then return nil end
    my.due = {id = q.id, what = q.what, minutes = math.max(1, math.ceil((tonumber(left) or tonumber(q.left) or 60000) / 60000)), till = math.max(tonumber(q.till) or 0, S.day() + 1), bond = q.bond, after = q.after, killing = q.killing, asked = true}
    return my.due
  end
  local function open(raw)
    my = type(raw) == "table" and raw or {}
    my.moved = nil
    my.met = type(my.met) == "table" and my.met or {}
    A.my = my
    if my.serving and not (H.running and H.running()) then back() end      -- the game ended in the middle of it
  end
  open(nil)
  local function save() if whose then vh.store.set("after_" .. whose, my) end end
  A.save = save
  local function whoPlays()
    local ped = S.me()
    if not ped or ped == 0 then return nil end
    local name = tostring(vh.model_name(vh.model_key(ped) or 0) or ""):lower()
    return name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason" or "you"
  end
  local function waited()                         -- so many days nobody played this one: whatever has a day waited as long
    local today = S.day()
    local away = tonumber(my.on) and today - my.on or 0
    my.on = today
    if away < 1 or away > 2000 then return 0 end
    local function later(t, ...) if type(t) == "table" then for _, k in ipairs({...}) do if tonumber(t[k]) then t[k] = t[k] + away end end end end
    later(my.due, "till") later(my.prob, "from", "till", "home", "reported") later(my.release, "from", "last", "evening", "worked")
    later(my.fresh, "till") later(my.search, "till") later(my.word, "day")
    for _, m in ipairs(my.met) do later(m, "day") end
    vh.log(string.format("prison: nobody played this one for %d days: reports, evenings and the day to begin a sentence waited", away))
    return away
  end
  function A.turn()                              -- somebody else is played now. True when it was another one before
    local now = whoPlays()
    if not now or now == whose or H.running and H.running() then return false end
    local first = whose == nil
    if not first then my.on = S.day(); save() end      -- from today on their days wait
    whose = now
    local raw = vh.store.get("after_" .. now, nil)
    if type(raw) ~= "table" then
      local old = vh.store.get("after", nil)
      if type(old) == "table" and not old.moved then
        raw = {}
        for k, v in pairs(old) do raw[k] = v end
        old.moved = now
        vh.store.set("after", old)
      end
    end
    open(raw)
    my.who = now
    waited()
    save()
    if first then return false end
    if A.hide then A.hide() end
    for _, id in ipairs({"report-1", "report-2", "home", "evening"}) do S.undate(id) end
    local p = my.prob
    if p and p.reports < 1 then S.date("report-1", "Report to a police station", p.from + math.max(1, (p.till - p.from) // 2), 20) end
    if p and p.reports < 2 then S.date("report-2", "Report to a police station again", p.till, 20) end
    if my.release then S.date("evening", "Back at a police station", S.day(), 20) end
    return true
  end
  A.turn()
  vh.on("save_loaded", function() if whose then local raw = vh.store.get("after_" .. whose, nil); if type(raw) == "table" then open(raw) end end end)
  local function log(text, ...) vh.log("prison: " .. string.format(text, ...)) end
  local function say(text) vh.notify("Prison: " .. text) end
  local function letter(subject, text) vh.emit("mail", {from = "prison", sender = "Leonida Corrections", subject = subject, text = text}) end
  local stations = {}
  for line in (vh.read_file("stations.txt") or ""):gmatch("[^\r\n]+") do
    local x, y, z, name = line:match("^police|([-%d.]+)|([-%d.]+)|([-%d.]+)|(.+)$")
    if x then stations[#stations + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
  end
  A.stations = stations
  local homes = {}
  vh.on("places", function(_, v)
    if type(v) ~= "table" or v.from ~= "Homes" or type(v.list) ~= "table" then return end
    homes = {}
    for _, h in ipairs(v.list) do if type(h) == "table" and tonumber(h.x) and tonumber(h.y) and not tostring(h.name):find("^For sale") then homes[#homes + 1] = {x = h.x, y = h.y, z = tonumber(h.z) or 0} end end
  end)
  local supremeAt = -1e9
  vh.on("record", function(_, v) if type(v) == "table" and v.from == "police-supremacy" then supremeAt = vh.ticks() end end)
  local function officerSees(ped, radius)
    for _, q in ipairs(vh.nearby_people(radius, 24)) do
      if n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", q) == H.cop and S.alive(q) and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", q, ped, true, false) then return true end
    end
    return false
  end

  -- ---------------------------------------------------------------- probation
  function A.probation(days, why)
    days = math.max(3, math.min(40, math.floor(tonumber(days) or 3)))
    local today = S.day()
    if my.prob then days = math.max(days, math.min(40, my.prob.till - today)) end      -- a short one never ends a long one
    my.prob = {from = today, till = today + days, reports = 0, breaches = 0, home = today + math.max(1, days // 2), why = why, trust = 50, lies = 0, jobs = 0}
    save()
    vh.emit("places_ask", {})
    vh.emit("record_set", {probation = days})
    S.date("report-1", "Report to a police station", today + math.max(1, days // 2), 20)
    S.date("report-2", "Report to a police station again", today + days, 20)
    letter("Your probation", string.format("Probation for %d days of the game. No weapon in your hand when an officer looks. Report at a police station twice: until day %d and until the last day. One evening at 23:00 somebody looks whether you are at home. You hear of it that evening, from 21:00 on. Your officer is %s: be honest, and it helps you later.", days, math.max(1, days // 2), B.name()))
    say("probation for " .. days .. " days. The rules are in a letter")
    log("probation: %d days, %s", days, tostring(why))
  end
  local function endProbation(text, kept)
    if my.prob then B.ended(my.prob, kept) end
    my.prob = nil
    save()
    vh.emit("record_set", {probation = 0})
    S.undate("report-1"); S.undate("report-2"); S.undate("home")
    if text then say(text); letter("Your probation", text:gsub("^%l", string.upper) .. ".") end
  end
  A.endProbation = endProbation
  function A.breach(what)
    local p = my.prob
    if not p then return end
    p.breaches = p.breaches + 1
    save()
    log("probation, breach %d: %s", p.breaches, what)
    if p.breaches == 1 then
      say(what .. ". This time it stays at a warning. The next one goes to court")
      return letter("Probation: a warning", what .. ". The next breach goes to court.")
    end
    vh.emit("offence", {id = "prison:" .. S.minute(), from = "prison", what = "a breach of probation", grade = 2, seen = "officer", evidence = 70, fine = 0, area = S.area(), day = S.day()})
    vh.emit("register_do", {act = "breach", from = "prison"})
    endProbation("the second breach. The court decides now")
  end
  local gunSince, promptAt, prompt, told = nil, nil, nil, nil
  local function nearest(list, p, most)
    local best, d
    for _, s in ipairs(list) do local far = S.far(p, s); if far <= most and (not d or far < d) then best, d = s, far end end
    return best, d
  end
  A.nearest = nearest
  function A.report()
    local p = my.prob
    if not p then return say("nobody expects a report from you") end
    if p.reported == S.day() then return say("you have reported today") end
    if p.reports >= 2 then return say("both reports are done") end
    p.reports, p.reported = p.reports + 1, S.day()
    save()
    S.undate("report-" .. p.reports)
    log("probation: report %d", p.reports)
    vh.emit("register_do", {act = "report", from = "prison"})
    say(p.reports == 2 and "reported, that was the last time" or "reported. Once more until the last day")
    vh.after(600, function() if my.prob == p then B.talk() end end)
  end
  local function hidePrompt() if prompt then vh.note_close(prompt); prompt, promptAt = nil, nil end end
  A.hide = function() hidePrompt(); if B then B.hide() end end
  function A.atHome(p)                            -- true, false, or nil when no home of yours is known
    local room = #homes == 0 and B.room()
    if room and S.far(p, room) < 60 then return true end
    if #homes == 0 then return nil end
    return nearest(homes, p, 60) ~= nil
  end
  local function probationTick(now, ped, at)
    local p = my.prob
    if not p then return hidePrompt() end
    local today, hour = S.day(), S.hour()
    if today < p.from then endProbation(); return end      -- an older save: this probation has not been given yet
    local half = p.from + math.max(1, (p.till - p.from) // 2)
    if today > half and p.reports < 1 and not p.missed then p.missed = true; return A.breach("You did not report at the police station") end
    if today > p.till then
      if p.reports < 2 and not p.late then p.late = true; A.breach("You did not report the second time") end
      if my.prob then endProbation("probation is over. You are free of it", my.prob.breaches == 0) end
      return
    end
    -- the weapon: seen, warned, eight seconds to put it away
    local gun = not H.unarmed[vh.weapon(ped) or 0x5595784F] and vh.weapon(ped) ~= 0
    if gun and (gunSince or now - (told or -1e9) > 60000) and officerSees(ped, 40) then
      if not gunSince then gunSince = now; say("an officer sees your weapon. Put it away, you are on probation")
      elseif now - gunSince > 8000 then gunSince, told = nil, now; return A.breach("A weapon in your hand, and an officer saw it") end
    elseif not gun then gunSince = nil end
    -- the evening at home
    if today == p.home and not p.looked then
      if hour >= 21 and not p.homeTold then
        p.homeTold = true
        if A.atHome(at) == nil then p.looked = true; log("probation: no home is known, the evening is left out")
        else
          local left = math.floor((23 * 60 - (S.minute() % 1440)) * 2 / 60 + 0.5)
          say("somebody looks at 23:00 whether you are at home. That is about " .. (left <= 1 and "one real minute" or left .. " real minutes") .. " from now")
        end
        save()
      elseif hour >= 23 then
        p.looked = true
        save()
        if A.atHome(at) == false and n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) == 0 then return A.breach("You were not at home in the evening") end
        say("they have looked. You are at home, all is well")
      end
    elseif today > p.home and not p.looked then p.looked = true; save() end      -- slept through: nobody was missed
    local s = p.reports < 2 and p.reported ~= today and n("PED::IS_PED_ON_FOOT", ped) and nearest(stations, at, 60) or nil
    if s ~= promptAt then
      hidePrompt()
      if s then promptAt = s; prompt = vh.prompt{text = "Report to the police station", at = {x = s.x, y = s.y, z = at.z}, radius = 35, on_use = function() A.report(); hidePrompt() end} end
    end
  end
  function A.guide(at)                            -- the way to the nearest one
    local s = nearest(stations, at, 1e9)
    if not s then return say("no police station is known") end
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z, from = "prison"})
  end

  -- ---------------------------------------------------------------- a sentence the court gave
  vh.on("verdict", function(_, v)
    if type(v) ~= "table" then return end
    A.turn()
    if v.result == "probation" and v.from ~= "prison" then return A.probation(v.days, v.what) end
    if v.result ~= "prison" then return end
    my.due = {id = v.id, what = tostring(v.what or "an offence"):sub(1, 60), minutes = math.max(3, math.min(25, math.floor(tonumber(v.minutes) or (tonumber(v.days) or 1) * 5))), till = S.day() + 1, after = tonumber(v.after), killing = v.killing == true or nil}
    save()
    vh.after(4000, function() A.askDue() end)
  end)
  function A.askDue()
    local q = my.due
    if not q or q.asked then return end
    q.asked = true
    save()
    local id = not H.why() and H.decide{title = "Prison", text = "The court: " .. q.minutes .. " minutes of prison for " .. q.what .. ". Do you want to begin now?", note = "Until tomorrow evening you can begin it on the page of Prison. After that there is a warrant for you.",
      options = {{id = "go", text = "Begin now", right = q.minutes .. " min"}, {id = "day", text = "Day release: only the evenings", right = math.ceil(q.minutes / 5) .. "x", why = B.releaseWhy()}, {id = "bond", text = "Bail office: three more days", right = "$" .. B.bondPrice()}, {id = "later", text = "Later"}}, confirm = "Confirm", cancel = "Later", seconds = 45, on_answer = function(a) if a == "go" then A.serve() elseif a == "day" then B.release() elseif a == "bond" then B.bond() end end}
    if not id then letter("Your sentence", q.minutes .. " minutes of prison for " .. q.what .. ". Begin it on the page of Prison until tomorrow evening. After that there is a warrant for you.") end
  end
  function A.serve()
    local q = my.due
    if not q then return say("the court has no sentence for you") end
    if H.begin(q.minutes, q.id) then A.begun() end
  end
  function A.begun(left)                          -- the court's sentence is being served: an overdue one takes its warrant along
    local q = my.due
    local late = q and q.late
    my.due = nil
    my.serving = q and {id = q.id, what = q.what, till = q.till, bond = q.bond, after = q.after, killing = q.killing, left = left or q.minutes * 60000} or nil
    save()
    if late then vh.emit("record_set", {warrant = false}) end
  end
  function A.noted(left)                          -- a new room: so much of it is left, for a game that ends in the middle
    if my.serving then my.serving.left = left; save() end
  end
  -- The sentence that ran is over. served: to its end, with bail or by a way out; else what is left of the court's sentence waits again.
  function A.court(c, served)
    if not my.serving then return end
    if served then A.after = tonumber(my.serving.after); my.serving = nil; return save() end
    local q = back(c.left)
    save()
    if not q then return end
    log("the sentence of the court was not served: %d minutes wait again", q.minutes)
    say("the sentence of the court is not served. " .. q.minutes .. (q.minutes == 1 and " minute of it waits" or " minutes of it wait") .. ": begin again until tomorrow evening, or there is a warrant")
  end
  function A.still()                              -- arrested and let go with a fine
    vh.emit("record_set", {warrant = true})
    say("the sentence of the court still waits: " .. my.due.minutes .. " minutes. Until you begin it there is a warrant for you")
  end
  vh.on("record_set", function(_, v)              -- the bondsman at the court took care of the warrant: with it goes the sentence behind it
    if type(v) == "table" and v.warrant == false and v.bail == true and my.due and my.due.late then my.due = nil; save(); log("the bondsman settled the overdue sentence") end
  end)

  -- ---------------------------------------------------------------- outside again. was: the day (or nil), c: the sentence, how: free, stopped, escaped
  -- Money for you: into the wallet, else onto the account. Does neither take it (save protection, a game that is busy), it is owed and
  -- tried again every ten seconds, also after the next start. kind: what Economy hears ("income"), nil for money that only comes back;
  -- text, bank: what you hear when it is in the wallet, or on the account.
  local function hand(o)
    local sum = o.sum
    local where = sum <= 5000 and vh.cash_add(sum, o.what) and "wallet" or vh.has("bank_add") and vh.bank_add(sum, o.what) and "bank" or nil
    if not where then return false end
    if o.kind then vh.emit("income", {from = "prison", what = o.what, sum = sum, kind = o.kind, t = S.minute()}) end
    local text = where == "bank" and o.bank or o.text
    if text then say(text) end
    return true
  end
  function A.give(sum, what, kind, text, bank)
    local o = {sum = math.floor(sum), what = what, kind = kind, text = text, bank = bank}
    if o.sum < 1 or hand(o) then return true end
    my.owed = type(my.owed) == "table" and my.owed or {}
    if #my.owed < 8 then my.owed[#my.owed + 1] = o end
    save()
    log("$%d for %s could not be handed over: it is owed", o.sum, what)
    return false
  end
  local owedAt = 0
  local function owedTick(now)
    if type(my.owed) ~= "table" or now - owedAt < 10000 then return end
    owedAt = now
    local o = my.owed[1]
    if type(o) == "table" and tonumber(o.sum) and not hand(o) then return end
    table.remove(my.owed, 1)
    if #my.owed == 0 then my.owed = nil end
    save()
  end
  function A.finish(was, c, how)
    if c.try then return end
    if was and was.wage > 0 then A.give(was.wage, "work in prison", "wage", "your wage from inside: $" .. was.wage, "your wage from inside is on the account: $" .. was.wage) end
    local note = {friend = "you met in Hamlet", dealer = "sells things, from Hamlet", enemy = "holds a grudge, from Hamlet"}
    for kind, m in pairs(was and was.met or {}) do
      local model = type(m.model) == "string" and m.model:match("^0x") and m.model or nil
      vh.emit("known_add", {from = "prison", who = "prison-" .. kind, name = m.name, model = model, note = note[m.how] .. ": " .. m.note})
      for i = #my.met, 1, -1 do if my.met[i].name == m.name then table.remove(my.met, i) end end
      table.insert(my.met, 1, {name = m.name, model = model, how = m.how, day = S.day()})
    end
    while #my.met > 6 do table.remove(my.met) end
    save()
    if how == "free" and (c.court or c.total >= 600000) then B.fresh() end
    local after = c.court and A.after              -- what the court said, else by the length
    A.after = nil
    if how == "free" and cfg.probation and (c.total >= 600000 or c.court) then A.probation(after or c.total >= 1200000 and 6 or c.total >= 600000 and 4 or 3, "after the sentence") end
  end
  local fledNo = 0                                 -- a load or a new sentence calls the three stars off
  vh.on("player_spawned", function() fledNo = fledNo + 1 end)
  function A.fled(id, c)                          -- after a way out; the player said yes to all of this
    fledNo = fledNo + 1
    local mine = fledNo
    my.search = {till = S.day() + 3, way = id}
    save()
    vh.emit("offence", {id = "prison:" .. S.minute(), from = "prison", what = "breaking out of prison", grade = 3, seen = "officer", evidence = 70, fine = 0, area = "Hamlet", day = S.day()})
    vh.emit("record_set", {warrant = true})
    S.news("Somebody broke out of the prison in Hamlet", {kind = "police", area = "Hamlet"})
    S.deed("breakout", {points = 2, seen = "officer", area = "Hamlet"})
    vh.after(2500, function() local p = S.me(); if mine == fledNo and not H.running() and p and S.alive(p) and vh.mission() ~= true and n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) < 3 then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, 3) end end)
    log("on the run: %s", id)
  end
  local seenSince, knownAt = nil, -1e9
  local function searchTick(now, ped)
    local s = my.search
    if not s then return end
    if S.day() >= s.till or S.day() < s.till - 3 then my.search = nil; save(); if S.day() >= s.till then say("they have stopped looking for you") end return end
    if now - supremeAt < 15000 or now - knownAt < 1200000 or not S.free() then seenSince = nil; return end
    if officerSees(ped, 25) then
      if not seenSince then seenSince = now; say("an officer looks at you. They still have your picture")
      elseif now - seenSince > 5000 then seenSince, knownAt = nil, now; n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ped, 2); log("recognised on the run") end
    else seenSince = nil end
  end

  -- ---------------------------------------------------------------- old acquaintances
  local grudge                                     -- {q, m, at}: an enemy who has found you
  function A.enemy()                               -- answers whether somebody comes
    local m
    for _, o in ipairs(my.met) do if o.how == "enemy" and not o.came then m = o break end end
    local ped = S.me()
    if not m or grudge or not ped or not n("PED::IS_PED_ON_FOOT", ped) then return false end
    local p, h = S.pos(ped), n("ENTITY::GET_ENTITY_HEADING", ped)
    local at = vh.road_near{x = p.x + math.sin(h) * 35, y = p.y - math.cos(h) * 35, z = p.z}      -- behind you
    if not at or S.far(at, p) < 15 or S.seen(at) then return false end
    local q = S.person{model = m.model or "s_m_x_aa_prisoner_00", at = {x = at.x, y = at.y, z = at.z}, heading = h, name = m.name, stay = 90000, gone = function() grudge = nil end}
    if not q then return false end
    m.came = true
    save()
    grudge = {q = q, m = m, at = vh.ticks()}
    n("TASK::TASK_GO_TO_ENTITY", q.ped, ped, -1, 1.6, 1.4)
    log("an old enemy comes")
    return true
  end
  local function grudgeTick(now, at)
    local g = grudge
    if not g or g.asked then return end
    if S.far(S.pos(g.q.ped), at) > 3.5 then return end
    g.asked = true
    local sum = S.cost(100)
    local function off(text) say(text); vh.after(1500, function() S.leave(g.q, "done") end) end
    local id = vh.talk{ped = g.q.ped, name = g.m.name, side = "From Hamlet", text = "Remember me? I had a hard time in there because of you.", seconds = 25, options = {
      {id = "pay", text = "Settle it", right = "$" .. sum, why = (vh.cash() or 0) < sum and "Not enough cash" or nil}, {id = "firm", text = "Stand firm"}, {id = "police", text = "Call the police"}, {id = "away", text = "Walk away"}},
      on_answer = function(a)
        if a == "pay" and vh.cash_take(sum, "An old quarrel") then vh.emit("expense", {from = "prison", what = "an old quarrel", sum = sum, t = S.minute()}); g.m.how = "friend"; save(); off("that is settled. He nods and goes")
        elseif a == "police" then off("he hears the word and is gone")
        elseif a == "firm" then off("he thinks about it, and then he goes")
        else off("you leave him standing there") end
      end}
    if not id then S.leave(g.q, "no panel") end
  end
  local function contacts()
    local list = {}
    for i, m in ipairs(my.met) do
      if S.day() - m.day <= 7 then
        local acts = {}
        if m.how == "friend" then acts[1] = {act = "crew", text = "Work for me", why = m.crew and "They have your word already" or not m.model and "You do not know where they are" or nil}
        elseif m.how == "dealer" then acts[1] = {act = "gauze", text = "Buy a bandage", right = "$" .. S.cost(60), confirm = "A bandage for $" .. S.cost(60) .. "?"}
        else acts[1] = {act = "sorry", text = "Say sorry"} end
        list[#list + 1] = {id = "met-" .. i, name = m.name, sub = m.how == "friend" and "A friend from Hamlet" or m.how == "dealer" and "A dealer from Hamlet" or "Holds a grudge", acts = acts}
      end
    end
    if my.prob or my.fresh or my.release then
      local acts = {{act = "way", text = "Way to the nearest station"}, {act = "work", text = "Help me find work"}}
      if my.fresh and my.fresh.parcel then acts[#acts + 1] = {act = "parcel", text = "Where is my parcel?"} end
      if my.release then acts[#acts + 1] = {act = "sign", text = "Sign in for the night", why = "Come to a police station between 19 and 23 h"} end
      list[#list + 1] = {id = "officer", name = B.name(), sub = my.prob and "Your probation officer. Reports done: " .. my.prob.reports .. " of 2" or my.release and "Day release: " .. B.left(my.release) .. " evenings left" or "Your officer", acts = acts}
    end
    if #list > 0 then vh.emit("contacts", {from = "prison", list = list}) end
  end
  vh.on("contacts_ask", contacts)
  vh.on("contact_call", function(_, v)
    if type(v) ~= "table" or v.from ~= "prison" then return end
    if v.act == "work" then return vh.notify(B.name() .. ": they ask no questions: " .. B.offerWork()) elseif v.act == "parcel" then return B.parcel() end
    if v.act == "way" then local p = S.me(); if p then A.guide(S.pos(p)) end return end
    local m = my.met[tonumber(tostring(v.id):match("^met%-(%d+)$")) or 0]
    if not m then return end
    if v.act == "crew" and m.how == "friend" and m.model and not m.crew then vh.emit("crew_add", {who = "prison:" .. m.name, name = m.name, model = m.model}); m.asked = vh.ticks()
      vh.after(1500, function() if not m.crew and m.asked then m.asked = nil; vh.notify(m.name .. ": you have no crew I could join") end end)
    elseif v.act == "gauze" and m.how == "dealer" then
      local sum = S.cost(60)
      if not vh.cash_take(sum, "A bandage") then return vh.notify(m.name .. ": come back with money") end
      local ok = vh.has("give_item") and vh.give_item(GAUZE, 1)
      if ok then vh.emit("expense", {from = "prison", what = "a bandage", sum = sum, kind = "health", t = S.minute()}); vh.notify(m.name .. ": it is in your bag") else A.give(sum, "money back"); vh.notify(m.name .. ": I have none left") end
    elseif v.act == "sorry" and m.how == "enemy" then m.how = "friend"; save(); vh.notify(m.name .. ": forget it. It was not easy in there") end
  end)
  vh.on("crew_added", function(_, v)
    if type(v) ~= "table" then return end
    for _, m in ipairs(my.met) do
      if v.who == "prison:" .. m.name and m.asked then
        m.asked = nil
        if v.ok then m.crew = true; save(); vh.notify(m.name .. ": I am in") else vh.notify(m.name .. ": your crew has no room, " .. tostring(v.why)) end
      end
    end
  end)

  -- ---------------------------------------------------------------- once a second, while no sentence runs
  function A.tick(now)
    local ped = S.me()
    if not ped or not S.alive(ped) or vh.paused() or vh.mission() == true then return end
    if A.turn() then return end
    if my.on ~= S.day() then my.on = S.day(); save() end      -- once a day of the game: they were there
    owedTick(now)
    local at = S.pos(ped)
    probationTick(now, ped, at)
    B.tick(at)
    searchTick(now, ped)
    grudgeTick(now, at)
    if cfg.grudge and not grudge and now - (A.lookAt or 0) > 60000 then
      A.lookAt = now
      if S.mayHarm() and A.enemy() then S.called(true) end
    end
    local q = my.due
    if q and not q.late and S.day() > q.till then      -- it does not go away by waiting: until 2026-12-25 not coming was cheaper than coming
      q.late = true
      save()
      vh.emit("record_set", {warrant = true})
      say("you did not begin your sentence. There is a warrant for you now")
      letter("Your sentence", "You did not begin your sentence in time. There is a warrant for you now. Begin it on the page of Prison, and the warrant is gone.")
    elseif q and not q.late and S.day() < q.till - (q.bond and 4 or 1) then my.due = nil; save() end      -- an older save
  end
  B = load(vh.read_file("aid.lua"), "=aid")()(vh, H, S, A)
  A.aid = B
  return A
end

-- Work, third file: the people behind the board. Corinne Vale, the adviser at the job centre: a contact on the phone, who says what stands
-- between you and better work, puts you down for a job and writes a reference. And the foremen of the small jobs, who wait at the place,
-- remember how you did last time and may put in a word for you.
--   why        each change of your reliability has a reason (my.why), the newest first
--   miss       a small job you broke off or never came to: nobody gives you the pick of the day or a reference until it is made good. The way
--              back: do the same job once more, for half the pay. After seven days they forget it
--   reference  from a reliability of 60 and five jobs done, with nothing missed: a paper in Documents, and the answer to "vouch_ask"
-- return function(vh, S, E) -> the table main.lua calls.
return function(vh, S, E)
  local M = {}
  local say, log, clamp = E.say, E.log, E.clamp
  local ADVISER, PLACE = "Corinne Vale", "Job centre"
  local FOREMAN = {crates = "Walt Brunner", sweep = "Dora Lind", guard = "Ray Osei", wash = "Pilar Reyes"}
  local GOOD, DONE, FORGET = 60, 5, 7             -- a reference: reliability, jobs done; days until a missed job is forgotten
  local LOOKS = {"a_m_y_aa_genpop_casual_mixed_mid_00", "a_f_x_aa_genpop_casual_mixed_mid_00"}
  M.ADVISER, M.FOREMAN = ADVISER, FOREMAN

  -- ---------------------------------------------------------------- your name, and why it is what it is
  function M.change(by, text)
    local my = E.my()
    if not my then return end
    my.name = clamp(my.name + by, 0, 100)
    table.insert(my.why, 1, {text = text:sub(1, 90), by = by, day = S.day()})
    while #my.why > 8 do table.remove(my.why) end
  end
  local function when(day) local d = S.day() - day return d <= 0 and "today" or d == 1 and "yesterday" or d .. " days ago" end
  local function points(by) return by == 0 and "no harm" or string.format("%+d", by) end
  function M.lastWhy()
    local w = E.my() and E.my().why[1]
    return w and string.format("%s (%s), %s", w.text, points(w.by), when(w.day)) or "nothing yet"
  end
  function M.reasons(items)                       -- for the page of the work record
    local my = E.my()
    if #my.why == 0 then return end
    items[#items + 1] = {kind = "section", text = "Why your name is what it is"}
    for _, w in ipairs(my.why) do items[#items + 1] = {text = w.text, sub = when(w.day), right = points(w.by), tone = w.by < 0 and "bad" or w.by > 0 and "good" or nil} end
  end

  -- ---------------------------------------------------------------- a missed job, and the way back
  function M.missed()
    local my = E.my()
    local m = my and my.miss
    if m and S.day() - m.day > FORGET then my.miss = nil; E.save(); m = nil end
    return m
  end
  function M.miss(id, title)
    local my = E.my()
    if not my or not FOREMAN[id] and id ~= "escort" then return end
    my.miss = {id = id, title = title, day = S.day()}
    E.save()
  end
  function M.makesGood(id) local m = M.missed() return m ~= nil and m.id == id end
  local function who(id) return FOREMAN[id] or "Your passenger" end

  -- ---------------------------------------------------------------- the foremen
  local function book(id)
    local my = E.my()
    if type(my.fore[id]) ~= "table" then my.fore[id] = {good = 0, bad = 0} end
    return my.fore[id]
  end
  function M.did(id, good)                        -- a small job is over
    if not FOREMAN[id] then return end
    local b = book(id)
    if good then b.good = b.good + 1 else b.bad = b.bad + 1 end
    b.last = good and "good" or "bad"
  end
  local function greet(id)
    local b = book(id)
    if M.makesGood(id) then return "You are back. Half the pay today, and then we are even." end
    if not b.last then return "You are the new one? Good. The work is over there." end
    if b.last == "bad" then return "Last time you left me standing. Not today, please." end
    return b.good >= 5 and "There you are! With you here I can go home on time." or "Good work last time. The same again, please."
  end
  local function askWord(q, id)
    local my, b = E.my(), book(id)
    local text
    if b.good < 2 then text = "I hardly know you. Do a few jobs for me first."
    elseif b.last == "bad" or M.missed() then text = "After you left the work lying? Finish one, then ask me again."
    elseif (my.word or -1) >= S.day() then text = "One good word a day, that has to do."
    else
      my.word = S.day()
      M.change(2, FOREMAN[id] .. " put in a good word for you")
      E.save()
      text = "I will tell Corinne that you can be relied on."
    end
    vh.talk{name = q.name, ped = q.ped, seconds = 8, text = text, options = {}}
  end
  function M.talk(q, id, about)
    vh.talk{name = q.name, ped = q.ped, seconds = 25, text = greet(id),
      options = {{id = "what", text = "What is there to do?"}, {id = "word", text = "Would you put in a good word for me?"}, {id = "bye", text = "I will get on with it"}},
      on_answer = function(answer)
        if q.over then return end
        if answer == "what" then vh.talk{name = q.name, ped = q.ped, seconds = 10, text = about, options = {}}
        elseif answer == "word" then askWord(q, id) end
      end}
  end
  local looks = vh.store.get("looks", {})          -- the same face at the same job, each time
  function M.foreman(id, at, heading, about)      -- from a timer. -> the person, or nil: nobody has time
    if not FOREMAN[id] or not E.cfg().foreman or S.room() == 0 or S.seen(at) then return end
    local q = S.person{model = looks[id] and {looks[id], LOOKS[1], LOOKS[2]} or S.passer(90) or LOOKS, at = at, heading = heading, pose = "clipboard", name = FOREMAN[id]}
    if not q then return end
    if not looks[id] then looks[id] = S.keep(q.ped); vh.store.set("looks", looks) end
    S.offer(q, "Talk to " .. FOREMAN[id], function(p) M.talk(p, id, about) end)
    return q
  end

  -- ---------------------------------------------------------------- the reference
  local function done() local sum = 0 for _, j in pairs(E.my().jobs) do sum = sum + j.good end return sum end
  function M.noReference()                        -- what is missing for it; nil: she writes it
    local my = E.my()
    if M.missed() then return "First make good the job you missed" end
    if my.name < GOOD then return "From a reliability of " .. GOOD end
    local d = done()
    if d < DONE then return string.format("After %d jobs done, you have %d", DONE, d) end
  end
  function M.paper(list)                          -- into Documents
    if M.noReference() then return end
    local my = E.my()
    list[#list + 1] = {id = "reference", name = "Reference", group = "Work", sub = ADVISER .. ", " .. PLACE, tone = "good", items = {
      {kind = "card", text = "Reference", sub = ADVISER .. ", " .. PLACE, fields = {{"Reliability", my.name .. " of 100"}, {"Jobs done", tostring(done())}}},
      {kind = "text", text = my.name >= 85 and "Comes when called, finishes what was begun. I would give this person any job I have." or "Finishes what was begun. I can recommend this person."}}}
  end
  vh.on("vouch_ask", function(_, v)
    if type(v) ~= "table" or not (type(v.id) == "string" or tonumber(v.id)) or not E.my() or M.noReference() then return end
    vh.emit("vouch", {from = E.ID, id = v.id, list = {{name = ADVISER, from = E.ID, trust = E.my().name}}})
  end)

  -- ---------------------------------------------------------------- the adviser
  function M.registered()
    local e = E.eco()
    if not e or type(e.employed) ~= "boolean" then return "nobody has asked yet" end
    return e.employed and "employed" or "self-employed"
  end
  function M.remark()                             -- what she sees when she looks at your papers
    local my, m = E.my(), M.missed()
    if not my then return "One moment." end
    if m then return string.format("%s waited for you: %s. Do it once for half the pay, then nobody talks about it any more.", who(m.id), m.title) end
    if my.owed > 0 then return string.format("%s in wages lie here for you. Your wallet was full.", E.money(my.owed)) end
    local steady = E.remark and E.remark()
    if steady then return steady end
    if my.name < 25 then return "The good offers go to others for now. Finish two or three small jobs, and they come back." end
    if my.name < 50 then return "People are careful with you. Finish what you start, that is all they want." end
    if not M.noReference() then return "I have written you a reference. It is in your documents." end
    local why = E.clean()
    if why then return "The police do not take you at the moment. " .. why .. ". Everybody else does." end
    return my.name >= 70 and "They ask for you by name. Look at the pick of the day." or "You are doing well. A few more good jobs, and I write you a reference."
  end
  local function best()                           -- the best paid offer that nothing speaks against; first of all what has to be made good
    local m, top = M.missed(), nil
    for _, o in ipairs(E.board()) do
      if not E.against(o) then
        if m and o.from == E.ID and o.id == m.id then return o end
        if E.isPick(o) then top = o break end
        if not top or (o.pay or 0) > (top.pay or 0) then top = o end
      end
    end
    return top
  end
  local function put(o, first)
    local text = string.format("%s%s, %s. Shall I put you down for it?", first or "", o.title, o.pay and E.money(o.pay) or "paid by the hour")
    vh.call{name = ADVISER, text = text, yes = "Put me down", no = "Not now", seconds = 20, on_answer = function(id)
      if id == "yes" and E.my() then E.take(o) end
    end}
  end
  function M.advise()                             -- "What do you have for me?"
    if not E.my() then return end
    E.ask()
    vh.after(600, function()                       -- the jobs answer a moment later
      if not E.my() then return end
      if vh.has("mission") and vh.mission() then return say("not during a mission") end
      local o = best()
      if o then put(o) else say(ADVISER .. ": nothing for you at the moment. " .. M.remark()) end
    end)
  end
  function M.callPick()                           -- once a day she calls by herself
    local my = E.my()
    if not my or not E.cfg().calls or my.called == S.day() or my.day ~= S.day() or my.served or S.hour() < 7 or S.hour() > 20 then return end
    local o
    for _, x in ipairs(E.board()) do if E.isPick(x) then o = x end end
    if not o or E.against(o) or not S.mayCall(15) then return end
    my.called = S.day()
    E.save()
    S.called()
    log("%s calls about the pick of the day", ADVISER)
    put(o, "They ask for somebody reliable, a quarter more for good work. ")
  end
  vh.on("contacts_ask", function()
    if not E.my() then return end
    local owed = E.my().owed
    local acts = {{act = "job", text = "What do you have for me?", why = E.running() and "You are working already" or nil}, {act = "why", text = "What do they say about me?"}}
    if owed > 0 then acts[3] = {act = "wages", text = "I want to fetch my wages", right = E.money(owed)} end
    acts[#acts + 1] = {act = "centre", text = "Where do I find you?"}
    local list = {{id = "adviser", name = ADVISER, sub = PLACE, say = M.remark(), acts = acts}}
    if E.boss then E.boss(list) end               -- the boss of your steady job
    vh.emit("contacts", {from = E.ID, list = list})
  end)
  vh.on("contact_call", function(_, v)
    if type(v) ~= "table" or v.from ~= E.ID or v.id ~= "adviser" or not E.my() then return end
    if v.act == "job" then M.advise()
    elseif v.act == "centre" then E.act("centre")
    elseif v.act == "wages" then vh.after(0, function() E.fetch(true) end)
    elseif v.act == "why" then vh.note{kind = "info", title = ADVISER, text = string.format("%d of 100. The last thing I heard: %s", E.my().name, M.lastWhy())} end
  end)
  function M.link(t) E.act, E.boss, E.remark = t.act, t.boss, t.remark end      -- what steady.lua and centre.lua add
  return M
end

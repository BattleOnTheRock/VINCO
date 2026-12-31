-- Prison, the people who help you afterwards. Nothing here is a bar that fills: you talk to somebody, or you decide.
--   the officer    has a name and keeps it. Each of the two reports is a talk. Asked is whether you work and whether anything happened;
--                  what is known is the truth: jobs you finished ("job_over") and offences that were noticed ("offence"). A lie comes out in
--                  six of ten cases, always when it stands in the record. The first one costs trust, the second one is a breach. Who asks
--                  for work hears of three firms
--   fresh start    after a sentence that was served: seven days in which three firms that ask no questions pay $100 more for the first job
--                  each, a room for people without a home, and a parcel: a bandage, something to eat, $40
--   bail office    pays for you, once for each sentence: three more days to begin it
--   day release    a sentence of up to 15 minutes in the evenings: work by day, and between 19 and 23 h you come to a police station. As
--                  many evenings as it has five minutes; a good day at work takes one off. One evening may be missed, the second is a warrant
-- A: after.lua. A.my is kept for each of the two.

return function(vh, H, S, A)
  local n, B = H.n, {}
  local OFFICERS = {"Renata Solis", "Walter Pike", "Ama Boateng", "Luis Ferrer"}
  local FIRMS = {taxi = "the taxi company", courier = "the courier service", ["city-jobs"] = "the city depot", work = "the small jobs board", harbour = "the harbour", ["city-careers"] = "a firm of City careers"}
  local ORDER = {"taxi", "courier", "city-jobs", "work", "harbour", "city-careers"}
  local START, EXTRA = 7, 100
  local function log(text, ...) vh.log("prison: " .. string.format(text, ...)) end
  local function say(text) vh.notify("Prison: " .. text) end
  local function letter(sender, subject, text) vh.emit("mail", {from = "prison", sender = sender, subject = subject, text = text}) end
  local function days(d) return d == 1 and "1 day" or d .. " days" end
  local function pay(sum, what)
    local ok = false
    if (vh.cash() or 0) >= sum and sum <= 20000 then ok = vh.cash_take(sum, what) == true elseif vh.has("bank_take") and (vh.bank() or 0) >= sum then ok = vh.bank_take(sum, what) == true end
    if ok then vh.emit("expense", {from = "prison", what = what, sum = sum, t = S.minute()}) end
    return ok
  end
  B.pay = pay

  -- ---------------------------------------------------------------- the officer
  function B.name()
    local my = A.my
    if not OFFICERS[tonumber(my.officer) or 0] then my.officer = (my.who == "lucia" and 1 or my.who == "jason" and 2 or 3) A.save() end
    return OFFICERS[my.officer]
  end
  -- What is known about you since the probation began.
  vh.on("job_over", function(_, v)
    if type(v) ~= "table" or v.good ~= true or (tonumber(v.pay) or 0) <= 0 then return end
    A.turn()
    local my, today = A.my, S.day()
    if my.prob then my.prob.jobs = math.min(99, (tonumber(my.prob.jobs) or 0) + 1) end
    if my.release and my.release.worked ~= today then my.release.worked = today; my.release.off = (my.release.off or 0) + 1 end
    local f = my.fresh
    if f and type(f.firms) == "table" and f.firms[v.from] == true and today < f.till then
      f.firms[v.from] = "done"
      local text = FIRMS[v.from] .. " took you on. $" .. EXTRA .. " from the release fund"
      A.give(EXTRA, "a fresh start", "aid", text, text)
    end
    A.save()
  end)
  vh.on("offence", function(_, v)
    if type(v) ~= "table" or type(v.what) ~= "string" or v.from == "prison" or vh.mission() == true then return end
    A.turn()
    local p = A.my.prob
    if p then p.trouble = v.what:sub(1, 60); A.save() end
  end)
  local talking, key = false, nil                -- a talk is open, and which
  local function lie(p, about, sure)             -- the ear for lies
    if not sure and math.random(100) > 60 then return false end
    p.lies = (tonumber(p.lies) or 0) + 1
    p.trust = math.max(0, (tonumber(p.trust) or 50) - 25)
    A.save()
    log("the officer hears a lie about %s, number %d", about, p.lies)
    if p.lies >= 2 then A.breach("You lied to your officer again") return true end
    say(B.name() .. ": that is not true, and we both know it. Don't do that again")
    return true
  end
  function B.offerWork()                         -- three firms that ask no questions, known ones first
    local my, list = A.my, {}
    for _, id in ipairs(ORDER) do if #list < 3 and (vh.better == nil or not vh.better.running or vh.better.running(id) or id == "taxi" or id == "courier" or id == "city-jobs") then list[#list + 1] = id end end
    my.fresh = my.fresh or {till = S.day() + START, firms = {}}
    my.fresh.till = math.max(my.fresh.till, S.day() + 3)
    local names = {}
    for _, id in ipairs(list) do my.fresh.firms[id] = my.fresh.firms[id] or true; names[#names + 1] = FIRMS[id] end
    A.save()
    vh.emit("job_ask", {})
    return table.concat(names, ", ")
  end
  local function second(p, first)
    if A.my.prob ~= p then return end
    talking = true
    key = vh.talk{name = B.name(), side = "Your officer", text = first .. " Did anything happen since we last met? The police, I mean.", seconds = 60, options = {{id = "no", text = "Nothing at all"}, {id = "yes", text = "There was something"}, {id = "help", text = "I need help with work"}},
      on_answer = function(id)
        talking = false
        if A.my.prob ~= p or not id then return end
        if id == "help" then return say(B.name() .. ": go to one of these, they ask no questions: " .. B.offerWork()) end
        if id == "no" and p.trouble then if lie(p, "trouble", true) then return end
        elseif id == "yes" and p.trouble then p.trust, p.trouble = math.min(100, (tonumber(p.trust) or 50) + 15), nil; A.save(); return say(B.name() .. ": thank you for telling me. That counts more than you think") end
        p.trust = math.min(100, (tonumber(p.trust) or 50) + 5)
        A.save()
        say(B.name() .. ": good. Keep it like that")
      end}
    if not key then talking = false end
  end
  function B.talk()                              -- after a report; the report counts whatever you say
    local p = A.my.prob
    if not p or talking then return false end
    talking = true
    key = vh.talk{name = B.name(), side = "Your officer", text = (p.reports == 1 and "Sit down. We see each other twice, so let's be honest. " or "The last time, if all goes well. ") .. "Do you have work?", seconds = 60, options = {
        {id = "work", text = "Yes, I work"}, {id = "look", text = "Not yet, I am looking"}, {id = "not", text = "That is none of your business"}},
      on_answer = function(id)
        talking = false
        if A.my.prob ~= p or not id then return end
        local first = "Good."
        if id == "work" and (p.jobs or 0) == 0 then
          if lie(p, "work", false) then if A.my.prob ~= p then return end first = "Let's try again." end
        elseif id == "work" then p.trust, first = math.min(100, (tonumber(p.trust) or 50) + 10), "I know, they are happy with you."
        elseif id == "look" then first = "Tell me if you need help with that."
        else p.trust, first = math.max(0, (tonumber(p.trust) or 50) - 10), "As you like." end
        A.save()
        vh.after(700, function() second(p, first) end)
      end}
    if not key then talking = false return false end
    return true
  end
  vh.on("vouch_ask", function(_, v)              -- your officer speaks for you when you were honest
    if type(v) ~= "table" or v.id == nil then return end
    A.turn()
    local w = A.my.word
    if w and S.day() - w.day < 60 and w.trust >= 60 then vh.emit("vouch", {id = v.id, list = {{name = B.name(), from = "prison", trust = w.trust}}}) end
  end)
  function B.ended(p, kept)                      -- probation is over
    if kept then A.my.word = {day = S.day(), trust = math.max(0, math.min(100, tonumber(p.trust) or 50))} end
    if talking and key then vh.note_close(key) end
    talking, key = false, nil
  end

  -- ---------------------------------------------------------------- a fresh start
  function B.fresh()
    local my, today = A.my, S.day()
    my.fresh = {till = today + START, firms = {}, parcel = true, room = true}
    local names = B.offerWork()
    letter("Release fund", "A fresh start", "Three firms take people from Hamlet and ask no questions: " .. names .. ". The first job at each pays $" .. EXTRA .. " more, for " .. days(START) .. ". A parcel waits for you at the release fund, and a room if you have no home. All of it stands on the page of Prison and with your officer in Contacts.")
    log("a fresh start: %s", names)
  end
  function B.parcel()
    local f = A.my.fresh
    if not f or not f.parcel then return say("there is no parcel for you") end
    f.parcel = nil
    A.save()
    A.give(40, "a parcel", "aid")
    local gauze = vh.has("give_item") and vh.give_item(0xA059B91C, 1)
    vh.emit("fed", {food = 0.4, drink = 0.3})
    say("your parcel: $40, something to eat" .. (gauze and " and a bandage" or ""))
  end
  function B.room()                              -- the room: an address, and where they look in the evening
    local f, q = A.my.fresh, nil
    if not f or not f.room or S.day() >= f.till then return nil end
    for _, s in ipairs(A.stations) do local d = S.far(s, H.gate) if not q or d < q.d then q = {x = s.x, y = s.y, z = s.z, d = d} end end
    return q
  end

  -- ---------------------------------------------------------------- the bail office, and day release
  function B.bondPrice() local q = A.my.due return q and S.cost(100 * q.minutes) or 0 end
  function B.bond()
    local q = A.my.due
    if not q then return say("the court has no sentence for you") end
    if q.late then return say("the bail office does not stand for an overdue sentence. Begin it, or see the bondsman at the court") end
    if q.bond then return say("the bail office has paid for this one already") end
    local sum = B.bondPrice()
    if not pay(sum, "the bail office") then return say("you do not have $" .. sum) end
    q.bond, q.till = true, q.till + 3
    A.save()
    say("the bail office stands for you. You have three more days to begin")
    letter("Bail office", "We stand for you", "You begin your sentence of " .. q.minutes .. " minutes within " .. days(q.till - S.day()) .. ". If you don't come, there is a warrant.")
    log("bail office: three more days, $%d", sum)
  end
  function B.releaseWhy()
    local q = A.my.due
    if A.my.release then return "You are on day release already" end
    return not q and "The court has no sentence for you" or q.late and "Not for an overdue sentence" or q.killing and "Not for a killing" or q.minutes > 15 and "Only up to 15 minutes" or nil
  end
  function B.release()
    local q, why = A.my.due, B.releaseWhy()
    if why then return say(why:sub(1, 1):lower() .. why:sub(2)) end
    A.my.due = nil
    A.my.release = {id = q.id, what = q.what, after = q.after, need = math.max(1, math.ceil(q.minutes / 5)), came = 0, off = 0, missed = 0, from = S.day(), last = S.day() - (S.hour() >= 19 and 0 or 1)}
    A.save()
    S.date("evening", "Back at a police station", S.day() + (S.hour() >= 23 and 1 or 0), 20)
    letter("Leonida Corrections", "Day release", "You keep your work and your bed by day. Between 19 and 23 h you come to a police station, " .. days(A.my.release.need):gsub("day", "evening") .. " in all. A good day at work takes one off. Miss it twice, and there is a warrant.")
    say("day release: be at a police station between 19 and 23 h")
    log("day release: %d evenings", A.my.release.need)
  end
  local function left(r) return math.max(0, r.need - r.came - r.off) end
  B.left = left
  local function done(r)
    A.my.release = nil
    A.save()
    S.undate("evening")
    if r.id then vh.emit("record_set", {id = r.id, state = "closed"}) end
    say("your sentence is served. You are free")
    letter("Leonida Corrections", "Your sentence is served", "Day release is over. Nothing is left of " .. r.what .. " but the entry in your register.")
    if r.need >= 2 then B.fresh() end
    if r.after and H.cfg.probation then A.probation(r.after, "after the sentence") end
  end
  function B.come()
    local r, today = A.my.release, S.day()
    if not r then return say("nobody expects you tonight") end
    if r.evening == today then return say("you were here today") end
    if S.hour() < 19 or S.hour() >= 23 then return say("between 19 and 23 h") end
    r.evening, r.came, r.last = today, r.came + 1, today
    A.save()
    if left(r) == 0 then return done(r) end
    S.date("evening", "Back at a police station", today + 1, 20)
    say("signed in for the night. " .. left(r) .. " more to go")
  end
  local prompt, promptAt
  function B.hide() if prompt then vh.note_close(prompt); prompt, promptAt = nil, nil end end
  function B.tick(at)
    local r, today, my = A.my.release, S.day(), A.my
    if my.fresh and (today >= my.fresh.till or today < my.fresh.till - START - 1) then my.fresh = nil; A.save() end
    if my.word and today < my.word.day then my.word.day = today end
    if not r then return B.hide() end
    if today < r.from then r.from, r.last, r.evening = today, today - 1, nil; A.save() end      -- an older save
    if left(r) == 0 then return done(r) end
    if today - r.last > 1 then                   -- last night nobody came
      r.last, r.missed = today - 1, r.missed + 1
      A.save()
      if r.missed >= 2 then
        my.release = nil
        A.save()
        S.undate("evening")
        vh.emit("record_set", {warrant = true})
        letter("Leonida Corrections", "Day release is over", "You missed the second evening. There is a warrant for you now. Pay the bail or wait for the police.")
        return say("you missed the second evening. There is a warrant for you")
      end
      say("you were missed last night. The next time there is a warrant")
      S.date("evening", "Back at a police station", today, 20)
    end
    local s = S.hour() >= 19 and S.hour() < 23 and r.evening ~= today and n("PED::IS_PED_ON_FOOT", S.me()) and A.nearest(A.stations, at, 60) or nil
    if s ~= promptAt then
      B.hide()
      if s then promptAt = s; prompt = vh.prompt{text = "Sign in for the night", at = {x = s.x, y = s.y, z = at.z}, radius = 35, on_use = function() B.come(); B.hide() end} end
    end
  end
  return B
end

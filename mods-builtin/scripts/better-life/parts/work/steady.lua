-- Work, fourth file: a steady job. One at a time, for each character: an application, a contract, a trial, a boss with a name and a temper,
-- about three shifts in a week of the game, days off, sick days, talk about pay, a warning, a dismissal and a reference.
--   the work itself   is done by the mod it belongs to (City careers, Taxi fares, Courier jobs, City jobs, our own small jobs). It pays as always; we
--                     pay what was agreed on top. "job_over" tells us that it was done. A piece of work counts one shift, or a few of them do (per)
--   how strict        "tone" of the register, or the setting. Relaxed: whenever you like, from the day before until the day after. Serious: from two hours before to
--                     four hours after. Strict: an hour before and after, and the application is made in person
--   a missed shift    first a word, then a warning, then the end. A mission, a holiday of the city, a storm: the shift is moved and nobody minds
--   you in the shift  in hospital: it is moved, and the boss rings once. A real cold ("body"): the sick call is free and never pretended. A cell: once
--                     they are patient. Filthy or bloody at work: a remark, the second time within ten days a warning (job_trouble with grade 0 is the remark)
--   what you kept quiet about   a conviction you did not mention may come out. It is decided when you sign, so a load does not change it
-- Events: "job" as the answer to "job_ask", when it changes and every ten seconds; "job_change", "job_reference", "vouch_broken". Heard: "job_on",
-- "job_over", "job_trouble", "register", "register_changed", "tone", "city_day", "custody", "hospital_state", "body", "vouch", "sick_note", "courses" is ours (courses.lua).
return function(vh, S, E, R)
  local M = {}
  local say, log, money, clamp = E.say, E.log, E.money, E.clamp
  local function whole(v) return math.floor(tonumber(v) or 0) end
  local function word(v, most) return type(v) == "string" and v ~= "" and v:sub(1, most) or nil end
  -- temper: how often they put up with something (warnings until the end), and how they talk
  local TEMPER = {
    patient = {word = "patient", most = 3, raise = 0, first = "It happens. Tell me before, next time.", warned = "I do not like writing this. Please make it the last one.",
      jail = "I heard where you were. That can happen to a person once. I moved your shift.", again = "Locked up again? I wish you had rung me.", bed = "I heard about the hospital. Get well first, the work will wait for you.", out = "I tried. I really did. I wish you luck."},
    gruff = {word = "gruff", most = 2, raise = 1, first = "You were not here. The work was.", warned = "This is a warning. I do not write a second one.",
      jail = "Locked up. I do not want to know why. This once I moved your shift, and never again.", again = "Behind bars again. I told you: once.", bed = "I heard. Get well. A sick hand is no use to me.", out = "That is it. Leave the key on the table."},
    exact = {word = "exact", most = 2, raise = 1, first = "Your shift began without you. I have noted the time.", warned = "This is a formal warning. A copy is in your file.",
      jail = "You were in custody during your shift. I note it as excused, this one time.", again = "In custody during your shift, for the second time. I have noted it.", bed = "I heard that you are in hospital. Get well. Your shift is moved, nothing is noted against you.", out = "Your contract ends today. The reasons are in the letter."},
  }
  local FIRMS = {
    {id = "postal", from = "city-careers", firm = "Go Postal", title = "Postal worker", boss = "Marlene Pike", temper = "exact", hour = 8, kind = "people", ask = true},
    {id = "server", from = "city-careers", firm = "Dunmore Process Service", title = "Process server", boss = "Ellis Dunmore", temper = "exact", hour = 9, kind = "people", ask = true},
    {id = "guard", from = "city-careers", firm = "Bayline Security", title = "Security guard", boss = "Otto Brandt", temper = "gruff", hour = 18, kind = "watch", ask = true},
    {id = "refuse", from = "city-careers", firm = "City Sanitation", title = "Refuse collector", boss = "Bea Lindgren", temper = "patient", hour = 7, kind = "hands"},
    {id = "lorry", from = "city-careers", firm = "Coastline Freight", title = "Lorry driver", boss = "Hank Dorsey", temper = "gruff", hour = 8, kind = "wheel", ask = true},
    {id = "taxi", from = "taxi", per = 3, wage = 600, firm = "Sunline Cabs", title = "Taxi driver", boss = "Gus Moreno", temper = "patient", hour = 14, kind = "wheel"},
    {id = "courier", from = "courier", per = 3, wage = 600, firm = "Quick Parcel", title = "Courier", boss = "Tess Halloran", temper = "gruff", hour = 10, kind = "wheel"},
    {id = "city", from = "city-jobs", per = 1, wage = 700, firm = "City Service", title = "Service worker", boss = "Ruth Amado", temper = "exact", hour = 12, kind = "people", ask = true},
    {id = "yard", from = "work", per = 2, wage = 460, firm = "Brunner Yard Services", title = "Yard hand", boss = "Walt Brunner", temper = "gruff", hour = 9, kind = "hands"},
  }
  local BY = {}
  for _, f in ipairs(FIRMS) do BY[f.id] = f end
  M.FIRMS, M.BY, M.TEMPER = FIRMS, BY, TEMPER
  local TONES = {
    relaxed = {before = nil, after = nil, trial = 2, need = 3},
    serious = {before = 120, after = 240, trial = 3, need = 4},
    strict = {before = 60, after = 60, trial = 4, need = 5, person = true},
  }
  local QUESTIONS = {                             -- the second question, by the kind of work; the first answer is the good one, the last the bad one
    people = {{"Somebody is angry, and it is not your fault. What do you do?", "I let them finish, then I say what I can do", "I send them to the office", "I tell them that it is not my fault"},
      {"You notice in the evening that you made a mistake at noon.", "I say so and put it right", "I put it right and say nothing", "I hope nobody sees it"}},
    watch = {{"Two in the morning, a noise, you are alone.", "I call it in, then I go and look", "I go and look", "I turn the radio up"},
      {"A friend wants to come in for a minute. Only a minute.", "Not without a pass, friend or not", "I ask the shift leader", "A minute hurts nobody"}},
    hands = {{"The last box is heavy and everybody has gone.", "I get the trolley, or I wait for somebody", "I try it slowly", "I leave it for the morning"},
      {"It rains, and there is an hour to go.", "Then I work in the rain", "I ask whether it can wait", "I go home, it is only rain"}},
    wheel = {{"You are ten minutes late, the road is clear.", "I ring them and drive as I always do", "I drive a little faster", "I make it up at the lights"},
      {"The car makes a noise it did not make yesterday.", "I stop and look before I go on", "I tell the workshop in the evening", "Music helps"}},
  }
  M.QUESTIONS = QUESTIONS

  -- ---------------------------------------------------------------- what is kept
  local function ids(list, most)
    local out = {}
    for _, v in ipairs(type(list) == "table" and list or {}) do if tonumber(v) and #out < most then out[#out + 1] = whole(v) end end
    return out
  end
  function M.read(my, s)                          -- out of the store, made whole: my is the new table, s the old one
    local j = s.steady
    if type(j) == "table" and BY[j.id] then
      local sec = type(j.secret) == "table" and word(j.secret.what, 60) and j.secret or nil
      my.steady = {id = j.id, since = whole(j.since), trial = tonumber(j.trial), done = math.max(0, whole(j.done)), row = math.max(0, whole(j.row)), missed = math.max(0, whole(j.missed)), warned = math.max(0, whole(j.warned)), raise = clamp(whole(j.raise), 0, 20),
        asked = math.max(0, whole(j.asked)), pay = math.max(0, whole(j.pay)), used = math.max(0, whole(j.used)), sick = ids(j.sick, 6), day = whole(j.day), minute = clamp(whole(j.minute), 0, 1439), count = math.max(0, whole(j.count)), on = j.on == true or nil, excused = j.excused == true or nil,
        custody = j.custody == true or nil, jailed = tonumber(j.jailed), bed = j.bed == true or nil, ill = j.ill == true or nil, wasIll = j.wasIll == true or nil, moved = tonumber(j.moved), heard = tonumber(j.heard), foul = tonumber(j.foul), stay = tonumber(j.stay), talk = tonumber(j.talk), worst = whole(j.worst), vouch = word(j.vouch, 40), vouchFrom = word(j.vouchFrom, 40), pretend = tonumber(j.pretend), secret = sec and {what = word(sec.what, 60), grade = clamp(whole(sec.grade), 1, 3), at = tonumber(sec.at)} or nil, told = tonumber(j.told)}
    end
    my.refs = {}
    for _, r in ipairs(type(s.refs) == "table" and s.refs or {}) do
      if type(r) == "table" and word(r.firm, 60) and word(r.text, 300) and #my.refs < 8 then my.refs[#my.refs + 1] = {id = word(r.id, 20) or "", firm = word(r.firm, 60), title = word(r.title, 40) or "", text = word(r.text, 300), good = r.good == true, day = whole(r.day), done = whole(r.done), how = word(r.how, 10) or "left"} end
    end
    my.refused = {}
    for id, day in pairs(type(s.refused) == "table" and s.refused or {}) do if BY[id] and tonumber(day) then my.refused[id] = whole(day) end end
    my.fresh = tonumber(s.fresh)
  end

  -- ---------------------------------------------------------------- what we hear
  local tone, register, registerAt, city = "relaxed", nil, -1e9, nil
  vh.on("tone", function(_, v) if type(v) == "table" and TONES[v.value] then tone = v.value end end)
  vh.on("register", function(_, v) if type(v) == "table" and type(v.entries) == "table" then register, registerAt = v, vh.ticks() end end)
  vh.on("city_day", function(_, v) if type(v) == "table" then city = v end end)
  function M.tone()
    local own = ({nil, "relaxed", "serious", "strict"})[whole(E.cfg().strict)]
    return own or tone
  end
  local function rules() return TONES[M.tone()] end
  -- A storm ("storm_state"): firms whose work is in the street stay at home. Taxi, parcels, the city's service and the guard have more to do than ever.
  local storm, stormAt = false, -1e9
  local STAY = {postal = "The post stays in the bags today. So do you.", server = "Nobody opens a door in this weather. Stay at home.", refuse = "The bins fly by themselves today. Stay at home.",
    lorry = "The bridges are shut for lorries. Stay at home.", yard = "The yard is under water. Stay at home."}
  vh.on("storm_state", function(_, v) if type(v) == "table" then storm, stormAt = v.state == "on", vh.ticks() end end)
  vh.after(5000, function() vh.emit("storm_ask", {from = "work"}) end)      -- switched on in the middle of a storm: Storm season says it again
  local function stormy(j) return storm and vh.ticks() - stormAt < 3600000 and E.cfg().storm ~= false and STAY[j.id] or nil end
  local function notices() return E.cfg().notice ~= false end
  local note                                     -- a sick note of the hospital: {day, till}, said again every minute while it lasts
  vh.on("sick_note", function(_, v) if type(v) == "table" then note = {day = whole(v.day), till = whole(v.till)} end end)
  vh.after(4000, function() vh.emit("sick_note_ask", {from = "work"}) end)      -- one from before you switched this on
  function M.noted() return notices() and note ~= nil and S.day() >= note.day and S.day() <= note.till end
  function M.ill()                                -- a sick note, a real cold, or something you ate: Needs says so
    if M.noted() then return true end
    local b = notices() and E.body and E.body()
    return b and (whole(b.cold) > 0 or b.ill == true or whole(b.ill) > 0) or false
  end
  local function convictions()                    -- of the register, the heaviest first
    local out = {}
    if register and vh.ticks() - registerAt < 60000 then for _, e in ipairs(register.entries) do if type(e) == "table" and e.level == "conviction" and word(e.what, 60) then out[#out + 1] = e end end end
    table.sort(out, function(a, b) return whole(a.grade) > whole(b.grade) end)
    return out
  end
  M.convictions = convictions
  function M.fresh() local my = E.my() return my ~= nil and my.fresh ~= nil and S.day() - my.fresh >= 0 and S.day() - my.fresh < 7 end      -- the week after prison

  -- ---------------------------------------------------------------- telling the others
  local function person() return S.who() or "you" end
  M.person = person
  local function wage(f) local j = E.my().steady return j and j.pay > 0 and j.pay or f.wage and S.wage(f.wage) or 0 end
  function M.tell()
    local my = E.my()
    if not my then return end
    local j = my.steady
    if not j then return vh.emit("job", {who = person(), has = false}) end
    local f = BY[j.id]
    vh.emit("job", {who = person(), has = true, id = j.id, firm = f.firm, title = f.title, boss = f.boss, since = j.since, trial = j.trial ~= nil, wage = wage(f), next = {day = j.day, minute = j.minute}, missed = j.missed, guard = j.id == "guard"})
  end
  local function change(what, why, id) vh.emit("job_change", {who = person(), id = id or E.my().steady.id, what = what, why = why}) M.tell() end
  local function letter(f, subject, text) vh.emit("mail", {from = E.ID, sender = f.boss .. ", " .. f.firm, subject = subject, text = text}) end
  function M.guard() local my = E.my() return my ~= nil and my.steady ~= nil and my.steady.id == "guard" end

  -- ---------------------------------------------------------------- when the next one is
  local function clock(minute) return string.format("%d:%02d", minute // 60, minute % 60) end
  local function dayWord(day) local d = day - S.day() return d <= 0 and "today" or d == 1 and "tomorrow" or "in " .. d .. " days" end
  local function window(j)                        -- -> from, to in minutes since day 0
    local r, start = rules(), j.day * 1440 + j.minute
    if not r.before then return (j.day - 1) * 1440, (j.day + 2) * 1440 end
    return start - r.before, start + r.after
  end
  M.window = window
  local function plan(j, day)
    local f = BY[j.id]
    j.day, j.minute, j.count, j.on, j.excused, j.custody, j.told, j.bed, j.ill = day, f.hour * 60, 0, nil, nil, nil, nil, nil, nil
    S.date("shift", f.title .. ", " .. f.firm, day, f.hour)
  end
  function M.date(my)                             -- the calendar has one line for the shift: it is the one of whoever is played, said again when the Planner asks
    local j = my and my.steady
    local f = j and BY[j.id]
    if f and j.day and j.day >= S.day() then S.date("shift", f.title .. ", " .. f.firm, j.day, f.hour) else S.undate("shift") end
  end
  vh.on("date_ask", function() M.date(E.my()) end)
  local function onward(j) plan(j, S.day() + ((j.done + j.used) % 3 == 2 and 3 or 2)) end     -- two days, two days, three days: three in a week
  function M.away(my)                             -- the other character was played meanwhile: a shift that fell into that time is moved, nobody missed you
    local j = my.steady
    if not j then return end
    local _, to = window(j)
    if S.minute() <= to then return end
    if j.on then                                  -- it had begun: whatever comes of the rest of it, nobody holds it against you
      if not j.excused then j.excused = true log("%s: the other one was played in the middle of the shift", j.id) end
      return
    end
    onward(j)
    log("%s: you were not played on the day of the shift, it is moved", j.id)
  end
  function M.next()
    local j = E.my() and E.my().steady
    if not j then return "no steady job" end
    return dayWord(j.day) .. (rules().before and ", " .. clock(j.minute) or ", whenever you like") .. (j.count > 0 and string.format(", %d of %d done", j.count, BY[j.id].per or 1) or "")
  end

  -- ---------------------------------------------------------------- how it ends
  local function ends(how, why)                   -- how: "sacked" or "left"
    local my = E.my()
    local j = my.steady
    local f = BY[j.id]
    local good = how == "left" and j.done >= 3 and j.warned == 0 or how == "sacked" and false
    local text = j.done < 3 and string.format("Worked for us for %d shifts. That is too short to say more.", j.done)
      or good and (j.missed == 0 and "Always there, always on time. We are sorry to lose this person." or "Reliable and pleasant. We would take this person again.")
      or how == "sacked" and "Worked for us until we ended the contract." or "Did the work, most of the time."
    table.insert(my.refs, 1, {id = f.id, firm = f.firm, title = f.title, text = text, good = good, day = S.day(), done = j.done, how = how})
    while #my.refs > 8 do table.remove(my.refs) end
    my.steady = nil
    S.undate("shift")
    log("%s: %s after %d shifts, %s", f.id, how, j.done, why)
    change(how, why, f.id)
    vh.emit("job_reference", {who = person(), firm = f.firm, text = text, good = good})
    if how == "sacked" then
      E.desk.change(-6, f.firm .. " let you go")
      if j.vouch then vh.emit("vouch_broken", {from = j.vouchFrom, name = j.vouch, why = "you lost the job at " .. f.firm}) end
      letter(f, "your contract ends", TEMPER[f.temper].out .. " Reason: " .. why .. ".")
      vh.note{kind = "alarm", title = f.firm, text = "You have lost your job: " .. why .. ". The job centre pays for a while, and other firms look for people.", seconds = 12}
    end
    if E.lost then E.lost(how) end
    E.save()
  end
  local function trouble(why, heavy)              -- a warning, or the end
    local j = E.my().steady
    local f = BY[j.id]
    local t = TEMPER[f.temper]
    j.warned, j.row = j.warned + (heavy and 2 or 1), 0
    if j.warned >= t.most or j.trial and heavy then return ends("sacked", why) end
    log("%s: warned (%d of %d), %s", f.id, j.warned, t.most, why)
    E.desk.change(-2, "A warning from " .. f.firm)
    letter(f, "a warning", t.warned .. " It is about this: " .. why .. ".")
    vh.note{kind = "alarm", title = f.boss, text = t.warned, seconds = 10}
    change("warned", why)
    E.save()
  end
  M.trouble = trouble
  local function missed(why, own)                 -- own: what they say about it, when it is not simply that you were not there
    local j = E.my().steady
    local f = BY[j.id]
    j.missed, j.row = j.missed + 1, 0
    log("%s: a shift was missed (%d), %s", f.id, j.missed, why)
    E.desk.change(-4, "A shift missed at " .. f.firm)
    change("missed", why)
    if j.trial and j.missed >= 2 then return ends("sacked", "two shifts missed in the trial") end
    j.wasIll = not own and j.ill or nil           -- until they have asked
    onward(j)
    if j.missed >= 2 then return trouble("shifts missed: " .. j.missed) end
    letter(f, "your shift", (own or TEMPER[f.temper].first) .. " The next one is " .. dayWord(j.day) .. " at " .. clock(j.minute) .. ".")
    vh.note{kind = "info", title = f.boss, text = own or TEMPER[f.temper].first, seconds = 8}
    j.talk = not own and S.day() or nil           -- they want to know why
    E.save()
  end
  local function locked(j)                        -- a cell instead of the shift: the first time they are patient
    local f = BY[j.id]
    local t = TEMPER[f.temper]
    if not notices() then return missed("you were locked up") end
    if j.jailed then return missed("you were locked up", t.again) end
    j.jailed = S.day()
    onward(j)
    E.save()
    log("%s: locked up during the shift, forgiven once", f.id)
    letter(f, "your shift", t.jail .. " The next one is " .. dayWord(j.day) .. " at " .. clock(j.minute) .. ".")
    vh.note{kind = "info", title = f.boss, text = t.jail, seconds = 9}
    M.tell()
  end
  local FOUL = 10                                 -- days until a remark is forgotten
  function M.sloppy(what)                         -- filthy or bloody at work: a remark, the second time trouble
    local j = E.my().steady
    if not j then return E.desk.change(-1, "A remark at work: " .. what) end
    if j.foul and S.day() - j.foul >= 0 and S.day() - j.foul < FOUL then j.foul = nil return trouble(what .. ", for the second time") end
    j.foul = S.day()
    E.desk.change(-1, "A remark from " .. BY[j.id].firm .. ": " .. what)
    E.save()
  end

  -- ---------------------------------------------------------------- a shift was done
  local function comesOut(j, f)                   -- what you kept quiet about
    local s = j.secret
    if not s or not s.at or j.done < s.at then return end
    j.secret = nil
    local still
    for _, c in ipairs(convictions()) do if c.what == s.what then still = true end end
    if not still then return log("%s: %s is out of the register, nobody will hear of it", f.id, s.what) end
    log("%s: it comes out: %s, grade %d", f.id, s.what, s.grade)
    if f.temper == "patient" and s.grade == 1 then
      vh.note{kind = "info", title = f.boss, text = "I heard about " .. s.what .. ". You could have told me. I would have said: start on Monday.", seconds = 10}
      return
    end
    trouble("you kept quiet about a conviction for " .. s.what, s.grade >= 3 or s.grade == 2 and M.tone() == "strict")
  end
  local function shiftDone(pay)
    local my = E.my()
    local j = my.steady
    local f = BY[j.id]
    j.done, j.row, j.count = j.done + 1, j.row + 1, 0
    j.pay = j.pay > 0 and math.floor((j.pay * 2 + pay) / 3 + 0.5) or pay
    if j.row >= 5 and (j.missed > 0 or j.warned > 0) then j.missed, j.warned, j.row = 0, math.max(0, j.warned - 1), 0 log("%s: five in a row, the old things are forgotten", f.id) end
    if j.raise > 0 and pay > 0 then
      local more = math.min(5000, math.floor(pay * j.raise / 100 + 0.5))
      if more > 0 and E.pay(more, "agreed pay, " .. f.firm) then vh.note{kind = "receipt", title = f.firm, text = "What you agreed on, " .. j.raise .. " percent", amount = "+ " .. money(more)} end
    end
    onward(j)
    log("%s: shift %d done, the next one %s", f.id, j.done, dayWord(j.day))
    if j.trial and j.done >= j.trial then
      j.trial = nil
      E.desk.change(3, "Trial passed at " .. f.firm)
      vh.note{kind = "info", title = f.boss, text = "The trial is over. You stay.", seconds = 8}
      change("trial_over", "trial passed")
    else M.tell() end
    comesOut(j, f)
    E.save()
  end
  local function inTime(j) local a, b = window(j) local now = S.minute() return now >= a and now <= b end
  vh.on("job_on", function(_, v)                  -- the shift has begun: from now on nobody misses you
    local j = E.my() and E.my().steady
    if type(v) ~= "table" or v.on ~= true or not j or v.from ~= BY[j.id].from or not (BY[j.id].per or v.id == j.id) then return end      -- a fare, a parcel, a small job: whatever that mod calls it
    if j.moved and not inTime(j) then             -- moved because of the hospital, and there you are after all
      local d = S.day() - j.moved
      if d >= 0 and d <= 1 then plan(j, S.day()) j.on = true end
      j.moved = nil
    end
    if j.on or inTime(j) then j.on = true E.save() end
  end)
  function M.over(v, pay)                         -- a "job_over", from main.lua, after your name was looked after
    local my = E.my()
    local j = my.steady
    if not j then return end
    local f = BY[j.id]
    local ours = v.from == f.from and (f.per or v.id == f.id)
    if not ours then
      if v.good == true and pay > 0 and j.sick[#j.sick] == S.day() and not j.pretend then      -- ill, but working somewhere else
        j.pretend = math.random(100) <= 50 and S.day() or -1
        E.save()
      end
      return
    end
    if not j.on and not inTime(j) then return log("%s: work outside your shift, it does not count for it", f.id) end
    if v.good ~= true then
      if v.why == "cut short" then                -- called off, nobody's fault: a whole shift is moved, single jobs go on counting
        if not f.per then onward(j) E.save() log("%s: the shift was cut short, moved", f.id) M.tell() end
        return
      end
      if v.why == "drunk" and not (j.excused and not f.per) then return missed("you came drunk", "You came drunk. Sleep it off, and never again.") end
      if f.per or j.excused or j.bed then return end      -- one fare gone wrong is not a missed shift; and what a mission interrupted is nobody's fault
      if v.why == "arrested" then return locked(j) end
      if v.why == "licence" then onward(j) E.save() log("%s: the licence was gone, the shift is moved", f.id) return M.tell() end      -- without a licence you cannot come to the next one either: that one counts
      return missed("you left in the middle")
    end
    j.on, j.count = true, j.count + 1
    if j.count >= (f.per or 1) then return shiftDone(pay * (f.per or 1)) end
    E.save()
    say(string.format("%s: %d of %d for today's shift", f.firm, j.count, f.per))
  end

  -- ---------------------------------------------------------------- every few seconds
  function M.tick()
    local my = E.my()
    local j = my and my.steady
    if not j then return end
    local f = BY[j.id]
    local now, today = S.minute(), S.day()
    local from, to = window(j)
    if today - j.day < -14 then plan(j, today + 1) E.save() return end      -- the clock was turned back
    local story = vh.has("mission") and vh.mission() == true
    if j.bed and not (j.on and not f.per) and not story and not M.lying() then      -- out of hospital: moved at once. A shift of City careers that has begun waits for you there
      j.moved = j.day
      onward(j)
      j.heard = today
      E.save()
      log("%s: moved, you were in hospital", f.id)
      return M.tell()
    end
    if j.heard and today - j.heard > 1 then j.heard = nil letter(f, "get well", TEMPER[f.temper].bed .. " The next shift is " .. dayWord(j.day) .. ".") E.save() end
    if j.heard and not story and S.mayCall(1) then
      j.heard = nil
      S.called()
      E.save()
      vh.call{name = f.boss, text = TEMPER[f.temper].bed .. " The next shift is " .. dayWord(j.day) .. ".", yes = "Thank you", no = "I can come sooner", seconds = 20, on_answer = function(a)
        if a ~= "no" or not E.my() or E.my().steady ~= j or j.on or j.day <= S.day() + 1 then return end
        plan(j, S.day() + 1)
        E.save()
        vh.notify(f.boss .. ": tomorrow, then. But only when you can stand")
        M.tell()
      end}
    end
    local stay = today == j.day and now <= to and not j.on and j.count == 0 and j.stay ~= today and not story and not j.excused and stormy(j)
    if stay then                                  -- the storm: tomorrow, unless you say that you come all the same
      plan(j, today + 1)
      E.save()
      log("%s: a storm, moved to tomorrow", f.id)
      M.tell()
      local text = stay .. " We do it tomorrow at " .. clock(j.minute) .. "."
      if not S.mayCall(1) then return vh.note{kind = "info", title = f.boss, text = text, seconds = 9} end
      S.called()
      return vh.call{name = f.boss, text = text, yes = "Until tomorrow", no = "I'll come all the same", seconds = 20, on_answer = function(a)
        if a ~= "no" or not E.my() or E.my().steady ~= j or j.on or j.day ~= today + 1 or S.day() ~= today then return end
        plan(j, today)
        j.stay = today
        E.desk.change(1, "You came to work in a storm")
        E.save()
        vh.notify(f.boss .. ": you are mad. Good. Drive slowly")
        M.tell()
      end}
    end
    if today == j.day and now <= to and not j.on and not j.ill and M.ill() then j.ill = true E.save() end      -- so "I was ill" is true afterwards
    if now >= from and now <= to and not j.excused then
      if story then j.excused = true log("%s: a mission runs during the shift", f.id) E.save() end
    end
    if story then return end
    if now > to then
      if j.on and today <= j.day + 2 and (not f.per or today == j.day) then return end      -- begun in time, and still at it
      local closed = city and city.day == j.day and city.closed == true and f.id ~= "guard" and f.id ~= "city"
      if j.excused or j.bed or closed then
        log("%s: moved, %s", f.id, closed and "a holiday" or j.bed and "the hospital" or "a mission")
        local bed = j.bed
        onward(j)
        E.save()
        M.tell()
        return say(f.boss .. " moved your shift: " .. (closed and "a holiday" or bed and "you were in hospital" or "something came in between") .. ". The next one is " .. dayWord(j.day))
      end
      if j.custody then return locked(j) end
      return missed(j.count > 0 and "only " .. j.count .. " of " .. f.per .. " done" or "you did not come")
    end
    if j.pretend and j.pretend > 0 and today > j.pretend then j.pretend = nil return trouble("ill in the morning, working somewhere else at noon") end
    if j.told ~= j.day and today == j.day and now >= math.max(from, j.day * 1440 + j.minute - 60) and not j.on and S.free() then      -- an hour before
      j.told = j.day
      E.save()
      vh.note{kind = "info", title = f.firm, text = string.format("Your shift is today%s. %s", rules().before and " at " .. clock(j.minute) or "", f.from == "city-careers" and "Take it on the Job board, or on the page of City careers." or "It counts when you have done " .. (f.per or 1) .. (f.per == 1 and " job" or " jobs") .. " there."), seconds = 10}
    end
    if j.talk and today - j.talk > 2 then j.talk = nil end
    if j.talk and E.cfg().calls and S.mayCall() then      -- where were you?
      local ill = j.wasIll
      j.talk, j.wasIll = nil, nil
      S.called()
      E.save()
      vh.call{name = f.boss, text = "You were not here. Were you ill?", yes = "It was my fault", no = "Yes, I was ill", seconds = 20, on_answer = function(a)
        local k = E.my() and E.my().steady
        if k ~= j or not a then return end
        if a == "yes" then
          if f.temper ~= "gruff" and not j.owned then j.missed = math.max(0, j.missed - 1) j.owned = true vh.notify(f.boss .. ": at least you say so. Forgotten, this once") else vh.notify(f.boss .. ": then do better") end
        elseif ill then j.missed = math.max(0, j.missed - 1) vh.notify(f.boss .. ": I can hear it. A cold is a cold. Ring me before the shift next time")
        elseif M.sickLeft() > 0 then j.sick[#j.sick + 1] = today j.missed = math.max(0, j.missed - 1) vh.notify(f.boss .. ": call before the shift next time. I put it down as a sick day")
        else vh.notify(f.boss .. ": ill again? I have run out of sick days for you") end
        E.save()
        M.tell()
      end}
    end
  end
  vh.on("custody", function(_, v)
    local j = E.my() and E.my().steady
    if type(v) == "table" and v.on == true and j and not j.custody and inTime(j) then j.custody = true E.save() end
  end)
  -- Hospital. Looked after in the street and on your feet again is no reason; the ride and the ward are.
  local BED, bedAt = {lifting = true, dark = true, driving = true, arrived = true, waking = true}, -1e9
  function M.lying() return vh.ticks() - bedAt < 600000 end
  vh.on("player_spawned", function() bedAt = -1e9 end)
  vh.on("hospital_state", function(_, v)
    if type(v) ~= "table" or v.who ~= "player" then return end
    if not BED[v.state] then if v.state ~= "coming" and v.state ~= "loading" then bedAt = -1e9 end return end
    bedAt = vh.ticks()
    local j = E.my() and E.my().steady
    if j and notices() and not j.bed and inTime(j) and (j.on or S.day() >= j.day or rules().before) then j.bed = true E.save() end
  end)
  vh.on("job_trouble", function(_, v)
    local j = E.my() and E.my().steady
    if type(v) == "table" and v.grade == 0 and E.my() then return E.desk.change(-1, "A remark at work: " .. (word(v.what, 60) or "something was not right")) end      -- not worth a warning yet
    if type(v) == "table" and j and v.from == BY[j.id].from and v.id == j.id then trouble(word(v.what, 80) or "trouble at work", whole(v.grade) >= 3) end
  end)
  vh.on("register_changed", function(_, v)        -- a new conviction while you have the job: it stands in the papers
    local j = E.my() and E.my().steady
    if type(v) ~= "table" or v.to ~= "conviction" or not j or not BY[j.id].ask then return end
    local grade = 1
    for _, c in ipairs(convictions()) do if c.id == v.id or c.what == v.what then grade = whole(c.grade) end end
    if grade >= 2 then trouble("a conviction for " .. (word(v.what, 60) or "an offence"), grade >= 3) end
  end)

  -- ---------------------------------------------------------------- days off, sick days, pay, leaving
  function M.sickLeft() local j = E.my().steady local c = 0 for _, d in ipairs(j.sick) do if S.day() - d < 14 then c = c + 1 end end return math.max(0, 2 - c) end
  function M.offLeft() local j = E.my().steady return math.max(0, math.min(3, j.done // 4 - j.used)) end
  local function paid(share, what) local j = E.my().steady local sum = math.floor(wage(BY[j.id]) * share + 0.5) if sum > 0 then if E.pay(sum, what) then vh.note{kind = "receipt", title = BY[j.id].firm, text = what, amount = "+ " .. money(sum)} else say(money(sum) .. " are kept for you, the wallet is full") end end end
  function M.why(act)                             -- why not, for each of the rows; nil: go on
    local my = E.my()
    local j = my and my.steady
    if not j then return "You have no steady job" end
    if act == "sick" or act == "off" then
      if j.on then return "Your shift has begun" end
      if S.minute() > select(2, window(j)) then return "Too late for that" end
      if act == "sick" and M.sickLeft() == 0 and not M.ill() then return "Two sick days in two weeks, both are used" end
      if act == "sick" and S.day() < j.day then return "Call on the day of the shift" end
      if act == "off" and M.offLeft() == 0 then return "One day off for four shifts done, at most three" end
    elseif act == "raise" then
      if j.trial then return "Not in the trial" end
      if j.raise >= 20 then return "Twenty percent is the most" end
      if j.done - j.asked < 5 then return string.format("After %d more shifts", 5 - (j.done - j.asked)) end
    end
    return nil
  end
  function M.sick()
    local no = M.why("sick")
    if no then return say(no) end
    local j = E.my().steady
    local real = M.ill()                          -- they can hear it: it costs no sick day, and nobody doubts it afterwards
    j.pretend = nil
    if not real then j.sick[#j.sick + 1] = S.day() end
    while #j.sick > 6 do table.remove(j.sick, 1) end
    paid(0.6, "Sick pay")
    onward(j)
    E.save()
    log("%s: sick%s, %d left", j.id, real and " indeed" or "", M.sickLeft())
    if M.noted() then say(BY[j.id].boss .. ": the note is here. Get well first. The next shift is " .. dayWord(j.day)) return M.tell() end
    if real then say(BY[j.id].boss .. ": I can hear it. Stay in bed, tea and sleep. The next shift is " .. dayWord(j.day)) return M.tell() end
    say(BY[j.id].boss .. ": get well. The next shift is " .. dayWord(j.day) .. ". Do not let me hear that you worked somewhere else today")
    M.tell()
  end
  function M.off()
    local no = M.why("off")
    if no then return say(no) end
    local j = E.my().steady
    j.used = j.used + 1
    paid(0.6, "Holiday pay")
    onward(j)
    E.save()
    say(BY[j.id].boss .. ": enjoy it. The next shift is " .. dayWord(j.day))
    M.tell()
  end
  function M.quit()
    local no = M.why("quit")
    if no then return say(no) end
    local f = BY[E.my().steady.id]
    ends("left", "you handed in your notice")
    say(f.boss .. ": a pity. Your reference is in your documents")
  end
  function M.raise()                              -- three arguments, and the facts behind them
    local no = M.why("raise")
    if no then return say(no) end
    if E.elsewhere() then return say("first finish the job you are doing") end
    if R.now() or E.busy() then return say("one thing after the other") end
    if not S.free() then return say(E.notNow()) end
    local j = E.my().steady
    local f = BY[j.id]
    R.start({title = "Talk about pay"}, function(c)
      local a = R.ask{name = f.boss, text = "More money. I see. Why?", options = {
        {id = "work", text = "I am always there, and always on time"}, {id = "offer", text = "Others would take me, too"}, {id = "need", text = "I need it. Life is expensive"}}}
      local points = a == "work" and (j.missed == 0 and j.warned == 0 and 3 or 0) or a == "offer" and (E.my().name >= 70 and 3 or 1) or a == "need" and (f.temper == "patient" and 2 or 0) or 0
      if a == nil then return end
      local b = R.ask{name = f.boss, text = "And how much did you think of?", options = {{id = "5", text = "Five percent"}, {id = "10", text = "Ten percent"}, {id = "20", text = "Twenty. I know what I am worth"}}}
      if not b then return end
      local want = math.min(20 - j.raise, whole(b))
      points = points + (j.done >= 15 and 1 or 0) - TEMPER[f.temper].raise
      c.gets = points >= 3 and math.min(want, 10) or points >= 2 and 5 or points >= 1 and want <= 5 and 5 or 0
      c.why = a == "work" and points < 1 and "Always there? I have a list here that says something else." or a == "offer" and points < 1 and "Then go to them. I have asked around: they do not ring." or "Everybody needs money. That is why we work."
    end, function(c, why)
      if E.my().steady ~= j or why or not c.gets then return end
      j.asked = j.done
      if c.gets > 0 then
        j.raise = math.min(20, j.raise + c.gets)
        log("%s: a raise, %d percent in all", f.id, j.raise)
        vh.note{kind = "info", title = f.boss, text = string.format("All right. %d percent more, from the next shift.", c.gets), seconds = 8}
        change("raise", c.gets .. " percent more")
      else vh.note{kind = "info", title = f.boss, text = c.why .. " Ask me again after five shifts.", seconds = 9} end
      E.save()
    end)
  end

  -- ---------------------------------------------------------------- applying
  local vouched = {}                              -- question -> {name, from, trust}
  vh.on("vouch", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" or v.id ~= "work:apply" then return end
    for _, p in ipairs(v.list) do if type(p) == "table" and word(p.name, 40) and whole(p.trust) >= 50 and p.from ~= E.ID then vouched[#vouched + 1] = {name = word(p.name, 40), from = word(p.from, 40), trust = whole(p.trust)} end end
  end)
  function M.offer(f)                             -- the offer of that firm on the board, or nil: nobody there has work
    for _, o in ipairs(E.board()) do if o.from == f.from and (f.per or o.id == f.id) then return o end end
  end
  function M.against(f)                           -- why this firm does not talk to you now
    local my = E.my()
    if my.steady then return my.steady.id == f.id and "You work there" or "Hand in your notice first" end
    if my.refused[f.id] == S.day() then return "They said no today. Ask again tomorrow" end
    for _, r in ipairs(my.refs) do if r.id == f.id and r.how == "sacked" and S.day() - r.day < 10 then return string.format("They let you go. %d more days", 10 - (S.day() - r.day)) end end
    if f.from == "work" then return nil end        -- our own small jobs are always there
    local o = M.offer(f)
    if not o then return "Nobody answers there. Is that mod on?" end
    local why = E.against(o)
    if why == "Not now" or why == "You are working already" or why == "Get into a car first" or why and (why:find("^Only with a contract") or why:lower():find("first finish the job", 1, true)) then return nil end      -- that is about this minute, not about you
    return why
  end
  function M.suits()                              -- three firms that suit you, the best first
    local my, out = E.my(), {}
    for _, f in ipairs(FIRMS) do
      if M.offer(f) or f.from == "work" then
        local why = M.against(f)
        local o = M.offer(f)
        local points = (why and -100 or 0) + (f.wage and f.wage * 1.0 or o and o.pay or 0) / 100 + (my.jobs[f.from] and math.min(10, my.jobs[f.from].good) or 0) + (M.fresh() and not f.ask and 20 or 0)
        out[#out + 1] = {f = f, why = why, points = points}
      end
    end
    table.sort(out, function(a, b) if a.points ~= b.points then return a.points > b.points end return a.f.id < b.f.id end)
    return out
  end
  function M.payOf(f) local o = M.offer(f) return f.per and S.wage(f.wage) or o and o.pay or 0 end
  local function interview(c, f)
    local my, r = E.my(), rules()
    local ped
    if r.person then                              -- strict: they want to see you
      local at, way = R.spot(200, 450, 5)
      local q = R.go(at, f.firm .. ", the interview", {radius = 6, foot = true, meet = {at = R.beside(at, way, 2, 1), heading = way, pose = "clipboard", name = f.boss}})
      R.key(at, "Go to the interview", 5)
      ped = q and q.ped
    end
    local function ask(text, options) return R.ask{name = f.boss .. ", " .. f.firm, text = text, ped = ped, options = options, seconds = 90} end
    local points, worst, low = 0, nil, 9
    local function add(p, why) points = points + p if p < low then low, worst = p, why end end
    -- one: the past
    local past = convictions()
    if f.ask or #past > 0 and not M.fresh() then
      local options = {{id = "no", text = "Nothing. My register is empty"}}
      if #past > 0 then options[2] = {id = "yes", text = "Yes. " .. past[1].what:sub(1, 1):upper() .. past[1].what:sub(2, 50)} end
      options[#options + 1] = {id = "pass", text = "I would rather not say"}
      local a = ask("Before we begin: is there anything I should know? Convictions, for example.", options)
      if not a then return end
      if a == "yes" then add(f.temper == "patient" and 2 or 1, "the conviction. It is good that you said it, but they took somebody else")
      elseif a == "pass" then add(0, "you did not want to say what is in your register")
      else
        add(2)
        if #past > 0 then c.secret = {what = past[1].what:sub(1, 60), grade = whole(past[1].grade), at = math.random(100) <= 70 and math.random(2, 8) or nil} end
      end
    else add(2) end
    -- two: the work
    local q = QUESTIONS[f.kind][math.random(#QUESTIONS[f.kind])]
    local order = {{id = "2", text = q[2]}, {id = "1", text = q[3]}, {id = "0", text = q[4]}}
    for i = 3, 2, -1 do local k = math.random(i) order[i], order[k] = order[k], order[i] end
    local b = ask(q[1], order)
    if not b then return end
    add(whole(b), "your answer about the work")
    -- three: you
    local last = my.refs[1]
    if last and S.day() - last.day < 20 then
      local d = ask("Why are you no longer with " .. last.firm .. "?", last.how == "sacked" and {{id = "true", text = "They let me go. It was my fault"}, {id = "blame", text = "The boss there could not stand me"}, {id = "lie", text = "I wanted something new"}}
        or {{id = "true", text = "I wanted something new"}, {id = "blame", text = "The boss there could not stand me"}, {id = "lie", text = "They let me go"}})
      if not d then return end
      local lie = d == "lie" and last.how == "sacked"
      add(d == "true" and 2 or lie and 0 or 1, lie and "they rang " .. last.firm .. ", and heard something else" or "what you said about your last firm")
    else
      local d = ask("And why should I take you?", {{id = "2", text = "I finish what I begin. Ask those I worked for"}, {id = "1", text = "I learn fast"}, {id = "0", text = "I need the money"}})
      if not d then return end
      local proof = my.name >= 40
      add(d == "2" and (proof and 2 or 0) or whole(d), d == "2" and "they asked those you worked for" or "why they should take you")
    end
    -- and what others say
    if my.name >= 60 then add(1) elseif my.name < 30 then points = points - 1 worst = worst or "your name at work" end
    if last and last.good then points = points + 1 end
    if #my.courses > 0 then points = points + 1 end
    if vouched[1] then points = points + 1 c.vouch = vouched[1] end
    local need = r.need - (M.fresh() and not f.ask and 1 or 0)
    c.points, c.need = points, need
    log("%s: interview, %d points, %d wanted", f.id, points, need)
    if points < need then c.no = worst or "they took somebody else" R.tell(f.boss, "Thank you for coming. We will not take you this time. The reason: " .. c.no .. ".", ped) return end
    local trial = r.trial
    local pay = M.payOf(f)
    local a = R.ask{name = f.boss .. ", " .. f.firm, ped = ped, seconds = 110, text = string.format("%s. About %s a shift, three shifts in a week, %s. Trial: %d shifts. Two sick days in two weeks, a day off for four shifts.", f.title, money(pay), r.before and "from " .. clock(f.hour * 60) or "whenever you like", trial),
      options = {{id = "sign", text = "I sign"}, {id = "no", text = "I have to think about it"}}}
    c.signed = a == "sign"
  end
  function M.apply(id)
    local f, my = BY[id], E.my()
    if not f or not my then return end
    if E.elsewhere() then return say("first finish the job you are doing") end
    if R.now() or E.busy() then return say("one thing after the other") end
    if not S.free() then return say(E.notNow()) end
    local why = M.against(f)
    if why then return say(f.firm .. ": " .. why) end
    vouched = {}
    vh.emit("vouch_ask", {id = "work:apply", ["for"] = "a job at " .. f.firm, n = 1})
    if E.applied then E.applied() end
    log("%s: applies", f.id)
    R.start({title = "Application"}, function(c) R.nap(600) interview(c, f) end, function(c, over)
      my = E.my()
      if over or not my then if over and over ~= "switched off" then say("the interview is off. Nobody holds it against you, ask again") end return end
      if c.no then
        my.refused[f.id] = S.day()
        E.save()
        return vh.note{kind = "info", title = f.firm, text = "Not this time: " .. c.no .. ". Ask again tomorrow, or somewhere else today.", seconds = 10}
      end
      if not c.signed then return say(f.firm .. ": think about it. The door stays open") end
      local worst = convictions()[1]
      my.steady = {id = f.id, since = S.day(), trial = rules().trial, done = 0, row = 0, missed = 0, warned = 0, raise = 0, asked = 0, pay = 0, used = 0, sick = {}, count = 0, worst = worst and whole(worst.grade) or 0, secret = c.secret, vouch = c.vouch and c.vouch.name, vouchFrom = c.vouch and c.vouch.from}
      plan(my.steady, S.day() + 1)
      my.refused = {}
      E.desk.change(2, "Taken on at " .. f.firm)
      E.save()
      log("%s: hired, trial of %d shifts, first shift day %d", f.id, my.steady.trial, my.steady.day)
      vh.note{kind = "info", title = f.firm, text = "You have the job. Your first shift is tomorrow" .. (rules().before and " at " .. clock(f.hour * 60) or "") .. ". " .. f.boss .. " is " .. TEMPER[f.temper].word .. ".", seconds = 12}
      letter(f, "welcome", "Your contract is in your Documents. Come on time, call when you are ill, and say so when something is wrong.")
      if E.hired then E.hired() end
      change("hired", f.title)
    end)
  end

  -- ---------------------------------------------------------------- papers, and a good word
  function M.papers(list)
    local my = E.my()
    local j = my.steady
    if j then
      local f = BY[j.id]
      list[#list + 1] = {id = "contract", name = "Contract of employment", group = "Work", sub = f.title .. ", " .. f.firm, tone = j.warned > 0 and "warn" or "good", items = {
        {kind = "card", text = f.title, sub = f.firm, fields = {{"Boss", f.boss}, {"Since", (S.day() - j.since) .. " days"}, {"Trial", j.trial and string.format("%d of %d shifts", j.done, j.trial) or "passed"}, {"Agreed on top", j.raise .. " %"}, {"Sick days left", tostring(M.sickLeft())}, {"Days off left", tostring(M.offLeft())}, {"Shifts missed", tostring(j.missed)}, {"Warnings", tostring(j.warned)}}},
        {text = "Next shift", right = M.next()}}}
    end
    for i, r in ipairs(my.refs) do
      if i <= 4 then list[#list + 1] = {id = "ref" .. i, name = "Reference, " .. r.firm, group = "Work", sub = r.title .. ", " .. r.done .. (r.done == 1 and " shift" or " shifts"), tone = r.good and "good" or "warn", items = {{kind = "card", text = r.title, sub = r.firm, fields = {{"Shifts", tostring(r.done)}, {"Ended", r.how == "sacked" and "by the firm" or "by you"}}}, {kind = "text", text = r.text}}} end
    end
  end
  vh.on("vouch_ask", function(_, v)               -- a boss who has seen you work
    local j = E.my() and E.my().steady
    if type(v) ~= "table" or not v.id or v.id == "work:apply" or not j or j.done < 6 or j.warned > 0 then return end
    vh.emit("vouch", {from = E.ID, id = v.id, list = {{name = BY[j.id].boss, from = E.ID, trust = clamp(55 + j.done, 0, 85)}}})
  end)
  function M.remark()                             -- what the adviser says about it
    local my = E.my()
    local j = my.steady
    if j and j.warned > 0 then return BY[j.id].boss .. " rang me. You have a warning. Five shifts without a word, and it is forgotten." end
    if M.fresh() and not j then return "Good that you are out. The first seven days I put those first who do not ask. And one course is free." end
    if j then return "You are with " .. BY[j.id].firm .. " now. The next shift: " .. M.next() .. "." end
    local r = my.refs[1]
    if r and r.how == "sacked" and S.day() - r.day < 7 then return r.firm .. " let you go. That is not the end. Three others are looking for somebody." end
  end
  function M.contact(list)                        -- your boss is in your contacts
    local j = E.my().steady
    if not j then return end
    local f = BY[j.id]
    list[#list + 1] = {id = "boss", name = f.boss, sub = f.firm, say = "Your next shift: " .. M.next() .. ".", acts = {{act = "sick", text = "I am ill today", why = M.why("sick")}, {act = "off", text = "I would like a day off", why = M.why("off")},
      {act = "raise", text = "I want to talk about my pay", why = M.why("raise")}, {act = "quit", text = "I hand in my notice", confirm = "Leave " .. f.firm .. "?"}}}
  end
  vh.on("contact_call", function(_, v)
    if type(v) ~= "table" or v.from ~= E.ID or v.id ~= "boss" or not E.my() then return end
    local act = {sick = M.sick, off = M.off, raise = M.raise, quit = M.quit}
    if act[v.act] then act[v.act]() end
  end)
  return M
end

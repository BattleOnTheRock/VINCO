-- The register: what a deed means afterwards, and how it goes away again. It builds on record.lua. The same file lies in Police
-- Supremacy, which keeps the record, and in Record and court, which does so while Police Supremacy is off (tests look at both).
--   local reg = load(vh.read_file("register.lua"), "=register")()(vh, "my-mod", book, o)
-- o: {S = stage.lua, cfg = fn -> {tone, stays}, running = fn(part) -> bool, wallet = fn -> last event "licence" or nil, guns = fn -> last
--     "gun_law" or nil, pay = fn(sum, what) -> bool, offend = fn(what, e), economy = fn -> bool, court = fn -> bool, roll = fn(n) -> 1..n}
--   levels       note        a warning, self-defence, a check: known in that district only, five days
--                record      something was written down; every check of the police sees it
--                conviction  after a verdict, a penalty order or giving yourself up. Employers and the bank see it, too
--                A small matter is a record and never a conviction. A sealed conviction is a record again: only police and gun office see it
--   ways out     waiting; good conduct (a third shorter); a course (a quarter shorter); an appeal (Record and court); sealing, once for
--                each character; a pardon; a bribe, which comes out one time in four
--   clean days   days with nothing open. A small matter takes two of them, anything else all of them
-- Nobody is ever stuck: whatever has no end can be pardoned, a pardon takes all convictions at once, a pardon refused twice is granted the third time, and whoever
-- does not know three people who vouch needs five more clean days for each one missing.
-- Events in: "register_ask", "may_ask", "tone_ask", "vouch", "register_do" {act, id, ...}. Out: "register", "register_changed", "may",
-- "tone", "vouch_ask", "gun_ban_set" {days or good, why, id, exact, more = so many days longer than it was}, "gun_ban_lift" {why, id}, "talk_fact".

return function(vh, ID, book, o)
  local G = {}
  local S, roll = o.S, o.roll or function(n) return math.random(n) end
  local TONES = {"relaxed", "serious", "strict"}
  local GRADE = {[0] = "Note", "Minor", "Offence", "Crime"}
  local NOTE, NOTES, MORE = 5, 20, 40            -- days a note stays, how many, and how many of any other list
  local SEAL, PARDON, AGAIN = 10, 25, 10         -- clean days for sealing and for a pardon; days between two requests
  local POLICE = {["police-duty"] = true, ["police-supremacy"] = true, ["gun-law"] = true, licence = true, court = true, prison = true, ["traffic-stop"] = true, ["traffic-law"] = true}
  G.GRADE, G.SEAL, G.PARDON = GRADE, SEAL, PARDON

  -- ---------------------------------------------------------------- what is kept, for each of the two
  local function list(t, k) if type(t[k]) ~= "table" then t[k] = {} end return t[k] end
  local function reg()
    local b = book.book
    if type(b.reg) ~= "table" then b.reg = {} end
    local r = b.reg
    r.clean = math.max(0, math.floor(tonumber(r.clean) or 0))
    list(r, "notes") list(r, "bribes") list(r, "work") list(r, "courses")
    return r
  end
  G.reg = reg
  function G.take(raw)                           -- what the register of the other part has, for whoever takes it over. Lists stay as short as ever
    if type(raw) ~= "table" then return end
    local r = reg()
    local function add(k, most) for _, x in ipairs(type(raw[k]) == "table" and raw[k] or {}) do if #r[k] < most then table.insert(r[k], x) end end end
    for _, m in ipairs(type(raw.notes) == "table" and raw.notes or {}) do
      if type(m) == "table" and type(m.what) == "string" and tonumber(m.day) and #r.notes < NOTES then r.no = (tonumber(r.no) or 0) + 1; table.insert(r.notes, 1, {id = "note:" .. r.no, what = m.what:sub(1, 90), day = m.day, area = tostring(m.area)}) end
    end
    add("work", MORE) add("bribes", 5)
    for id, k in pairs(type(raw.courses) == "table" and raw.courses or {}) do if not r.courses[id] and type(k) == "table" and tonumber(k.done) and tonumber(k.day) then r.courses[id] = k end end
    if type(raw.done) == "table" then r.done = type(r.done) == "table" and r.done or {} for id, d in pairs(raw.done) do r.done[id] = r.done[id] or d end end
    r.seal, r.pardon, r.sealed = r.seal or raw.seal, r.pardon or raw.pardon, r.sealed or raw.sealed
    r.reports = math.max(tonumber(r.reports) or 0, tonumber(raw.reports) or 0)
    if tonumber(r.reports) == 0 then r.reports = nil end
  end
  local function save() book.save() end
  local function plural(d, one, many) return d == 1 and "1 " .. one or d .. " " .. (many or one .. "s") end
  local function days(d) return plural(d, "day") end
  local function capital(t) return (tostring(t):gsub("^%l", string.upper)) end
  local function letter(subject, text, from) vh.emit("mail", {from = ID, sender = from or "Register office", subject = subject, text = text, app = "phone.docs", path = "d:" .. ID .. "|register"}) end
  local function log(text, ...) vh.log("register: " .. string.format(text, ...)) end
  function G.tone() return TONES[o.cfg().tone] or "relaxed" end
  -- How long everything stays: with the tone, or chosen by itself. nil: for ever.
  function G.factor()
    local c = o.cfg()
    if c.stays == 5 then return nil end
    return ({[2] = 0.5, [3] = 1, [4] = 2})[c.stays] or ({0.5, 1, 2})[c.tone] or 0.5
  end
  local dirty = true
  function G.changed(id, what, from, to, why)
    dirty = true
    vh.emit("register_changed", {id = id, what = what, from = from, to = to, why = why})
    log("%s: %s -> %s (%s)", tostring(what), tostring(from), tostring(to), tostring(why))
  end

  -- ---------------------------------------------------------------- what stands in it
  local function level(c) return (c.grade == 1 or c.sealed) and "record" or "conviction" end
  local function open(e) return e.state == "open" or e.state == "court" end
  G.level = level
  -- Everything, the heaviest and newest first. all: also what only the police see.
  function G.entries()
    local out, seen, today, f = {}, {}, S.day(), G.factor() or 2
    for _, c in ipairs(book.book.convictions) do
      local left = book.left(c)
      if left ~= 0 then
        seen[c.id] = true
        out[#out + 1] = {id = c.id, what = c.what, level = level(c), grade = c.grade, day = c.day, till = left and today + left or nil, left = left, area = c.area, state = c.sealed and "sealed" or book.stopped() and "stopped" or "runs",
                         violent = c.violent == true, gun = c.gun == true, sealed = c.sealed or nil, worst = c.worst}
      end
    end
    for _, e in ipairs(book.list) do
      if not seen[e.id] and not e.part then
        local keeps = math.max(0, math.ceil((e.grade == 1 and 7 or 20) * f) - (today - e.day))
        local ends = not open(e) and keeps or nil
        out[#out + 1] = {id = e.id, what = e.what, level = "record", grade = e.grade, day = e.day, till = ends and today + ends or nil, left = ends, area = e.area, state = e.state, violent = book.violent(e), gun = book.gun(e), due = e.due > 0 and e.due or nil}
      end
    end
    for _, m in ipairs(reg().notes) do
      out[#out + 1] = {id = m.id, what = m.what, level = "note", grade = 0, day = m.day, till = m.day + NOTE, left = math.max(0, m.day + NOTE - today), area = m.area, state = "note", violent = false, gun = false}
    end
    return out
  end
  local function find(id) for _, e in ipairs(G.entries()) do if e.id == id then return e end end end
  G.find = find
  local function visible(police)                 -- the worst conviction somebody sees: {what, grade, left}, and how many
    local best, count = nil, 0
    for _, c in ipairs(book.book.convictions) do
      if c.grade > 1 and (police or not c.sealed) and book.left(c) ~= 0 then
        count = count + 1
        if not best or c.grade > best.grade or c.grade == best.grade and (book.left(c) or 1e6) > (book.left(best) or 1e6) then best = c end
      end
    end
    return best, count
  end
  G.visible = visible
  -- What you are worth to people who do not know you, 0 to 100. Worked out anew each time, so it can never run away.
  function G.standing()
    local r, v = reg(), 60
    v = v - 12 * math.min(3, book.open()) - (book.book.warrant and 20 or 0) + math.min(25, r.clean) + math.min(15, 3 * #r.work)
    for _, c in ipairs(book.book.convictions) do if book.left(c) ~= 0 then v = v - (c.sealed and 0 or c.worst and 40 or ({4, 12, 25})[c.grade]) end end
    return math.max(0, math.min(100, v))
  end
  function G.say()
    dirty = false
    local worst, count = visible(false)
    local violent, out = false, G.entries()
    for _, e in ipairs(out) do violent = violent or e.level == "conviction" and e.violent end
    while #out > MORE do table.remove(out) end
    vh.emit("register", {from = ID, who = book.who(), entries = out, worst = worst and worst.grade or 0, convictions = count, violent = violent, open = book.open(), probation = book.probation(), clean_days = reg().clean,
                         standing = G.standing(), warrant = book.book.warrant == true, dates = G.dates()})
    -- How people speak to you: lines for it stand in talk_lines below. The other side of town likes to hear what an employer does not.
    vh.emit("talk_fact", {name = "convicted", value = worst ~= nil})
    vh.emit("talk_fact", {name = "criminal", value = worst ~= nil and worst.grade == 3})
    vh.emit("talk_fact", {name = "respected", value = worst == nil and book.open() == 0 and G.standing() >= 80})
  end

  -- ---------------------------------------------------------------- written down
  function G.note(what, area)                    -- known in this district only
    local r = reg()
    r.no = (tonumber(r.no) or 0) + 1
    local m = {id = "note:" .. r.no, what = tostring(what):sub(1, 90), day = S.day(), area = area or S.area()}
    table.insert(r.notes, 1, m)
    while #r.notes > NOTES do table.remove(r.notes) end
    save()
    G.changed(m.id, m.what, nil, "note", "an officer remembers it in " .. m.area)
    return m
  end
  function G.known(area) local c = 0 for _, m in ipairs(reg().notes) do if m.area == area then c = c + 1 end end return c end
  function G.written(e)                          -- an entry was added to the record
    if e.state == "paid" and e.grade == 1 then reg().clean = math.max(0, reg().clean - 2) else reg().clean = 0 end
    local s = reg().seal
    if s and e.grade > 1 then
      reg().seal = nil
      letter("Sealing is off", "Something new came into your register: " .. e.what .. ". The certificate is worth nothing now. After ten clean days you can ask again.")
    end
    local p = reg().pardon
    if p and p.day and e.grade > 1 then
      reg().pardon = {tries = p.tries, again = S.day() + AGAIN}
      letter("Your request for a pardon", "Something new came into your register: " .. e.what .. ". The town hall put your request aside.", "Town hall")
    end
    save()
    dirty = true
    vh.emit("register_changed", {id = e.id, what = e.what, to = "record", why = e.seen == "nobody" and "a suspicion" or "seen by " .. ({officer = "an officer", witness = "a witness", camera = "a camera"})[e.seen or ""] or "it was noticed"})
  end
  local function banDays(c)                      -- how long no gun: {days} or {good}, nil for none
    if c.grade == 1 then return nil end
    local crimes = 0
    for _, x in ipairs(book.book.convictions) do if x.grade == 3 and (x == c or book.left(x) ~= 0) then crimes = crimes + 1 end end
    if c.grade == 3 then
      local left = book.left(c)
      if c.worst or crimes > 1 or not left then return {good = true} end
      return {days = left + 5}
    end
    return (c.violent or c.gun) and {days = 10} or nil
  end
  -- c.ban: "good" or days, c.banTill: the day it ends. how: "exact" after a way out, also when it is less than before; "rest" when another ban was lifted.
  local function ban(c, how)
    local b, today = banDays(c), S.day()
    if not b then return end
    if c.grade == 2 then                         -- ten days once, whatever becomes of the entry
      if c.banTill and (how ~= "rest" or c.banTill <= today) then return end
      if c.banTill then b = {days = c.banTill - today} end
    end
    vh.emit("gun_ban_set", {days = b.days, good = b.good, why = c.what, id = c.id, exact = how == "exact" or nil})
    c.ban, c.banTill, c.lag = b.good and "good" or b.days, b.days and today + b.days or nil, nil
    c.deaf = o.guns() == nil or nil                -- nobody heard it: Gun permits is off, or you have not chosen there yet
    log("gun ban for %s: %s", c.what, tostring(c.ban))
  end
  -- The clock of the entry stood still for some days, so its ban lasts as much longer: only that is told. What you had taken off it at
  -- Gun permits (a course, somebody who vouched, the court) stays off.
  local function longer(c, b)
    vh.emit("gun_ban_set", {more = c.lag, days = b.days, why = c.what, id = c.id})
    log("gun ban for %s: %d days longer", c.what, c.lag)
    c.ban, c.banTill, c.lag = b.days, S.day() + b.days, nil
  end
  function G.guilty(c)                           -- a new conviction (record.lua calls it)
    ban(c)
    save()
    local left = book.left(c)
    local why = c.grade == 1 and "a small matter: never a conviction" or "guilty"
    G.changed(c.id, c.what, "record", level(c), why)
    if c.grade > 1 then
      letter("Entry in the register", capital(c.what) .. " stands in your register now, as " .. (c.grade == 3 and "a crime" or "an offence") .. ". " .. (left and "It goes after " .. days(left) .. " in which nothing is open" or "It stays until a pardon") ..
        ". Police, employers and the bank see it. What you can do about it stands in Documents, Register.")
    end
  end
  function G.ended(c)                            -- its days are over
    if c.ban == "good" then vh.emit("gun_ban_lift", {why = "the entry is gone", id = c.id}) end
    G.over(c, "its time is over")
  end
  function G.over(c, why, to)                    -- a conviction ended, whatever the way
    if c.grade > 1 then
      letter("Out of the register", capital(c.what) .. " is not in your register any more: " .. why .. ".")
      vh.note{kind = "info", title = "Register", text = capital(c.what) .. " is gone: " .. why}
    end
    G.changed(c.id, c.what, level(c), to or "gone", why)
  end
  local function lift(c, why)                    -- the gun ban goes with it. What another entry asks for is said again at once
    if not c.ban then return end
    vh.emit("gun_ban_lift", {why = why, id = c.id})
    for _, x in ipairs(book.book.convictions) do if x ~= c and x.ban and book.left(x) ~= 0 then ban(x, "rest") end end
  end
  local function take(id) local c, i = book.conviction(id) if c then table.remove(book.book.convictions, i) save() end return c end
  function G.free(id, why)                       -- not guilty, or an appeal was won
    local c = take(id)
    local e = book.find(id)
    book.cleared(id)
    if c then lift(c, why); G.over(c, why, "cleared") elseif e then G.changed(id, e.what, "record", "cleared", why) end
    return c ~= nil or e ~= nil
  end

  -- ---------------------------------------------------------------- the ways out
  local DRIVE = {"speed", "driv", "light", "licence", "pavement", "traffic", "drunk", "wheel", "vehicle", "race", "stop"}
  local function courseOf(c)
    if c.violent then return "anger" end
    local t = c.what:lower()
    for _, w in ipairs(DRIVE) do if t:find(w, 1, true) then return "drive" end end
  end
  local COURSE = {drive = "a driving course", anger = "a course against violence"}
  -- Relaxed: everything by phone. Else at the courthouse, when somebody can bring you to the door there.
  function G.byPhone() return G.tone() == "relaxed" or not o.court() end
  local holiday                                  -- {day, name}: City rhythm knows the days on which the offices stay shut; the phone never closes
  vh.on("city_day", function(_, v) if type(v) == "table" then holiday = v.closed == true and tonumber(v.day) and {day = v.day, name = type(v.holiday) == "string" and v.holiday or "a holiday"} or nil end end)
  vh.after(8000, function() vh.emit("city_day_ask", {}) end)
  function G.shut()                              -- why nobody is there now, or nil
    if holiday and holiday.day == S.day() and not G.byPhone() then return "Closed today, " .. holiday.name:sub(1, 30) .. ". Open again tomorrow" end
    local h = S.hour()
    return (h < 9 or h >= 17) and "Between 9 and 17" or nil
  end
  local function place() return G.byPhone() and "By phone, between 9 and 17" or "At the courthouse, between 9 and 17" end
  local function goodWork(c) local n = 0 for _, d in ipairs(reg().work) do if d >= c.day then n = n + 1 end end return n end      -- since then
  local function good(c)                         -- good conduct: what is missing, as words, or nil
    local r, miss = reg(), {}
    if c.breach then return "Probation was broken" end
    if c.probation and (r.reports or 0) < 2 then miss[#miss + 1] = "reports " .. (r.reports or 0) .. " of 2" end
    if goodWork(c) < 4 then miss[#miss + 1] = "good working days " .. goodWork(c) .. " of 4" end
    if #miss == 0 and book.stopped() then return "Something is still open, or probation runs" end
    return #miss > 0 and table.concat(miss, ", "):gsub("^%l", string.upper) or nil
  end
  local function bribePrice(c) return S.cost(c.worst and 12000 or c.grade == 3 and 8000 or 4000) end
  local function vouched() local v = G.vouches return v and vh.ticks() - v.at < 600000 and #v.list or 0 end
  local function needsVouch() return o.running("friends") or o.running("work") or o.running("home") or (G.vouches and #G.vouches.list > 0) or false end
  local function pardonDays() return PARDON + (needsVouch() and 5 * math.max(0, 3 - vouched()) or 5) end      -- five more clean days for each who is missing, so that a pardon is never out of reach; nobody to ask: five
  -- What can be done about one entry: {{act, text, sub, right, why, confirm}}. act nil: only to read. why: not now, and what is missing.
  function G.ways(id)
    local e, r, today, out = find(id), reg(), S.day(), {}
    if not e then return out end
    local function add(w) out[#out + 1] = w end
    if e.level == "note" then add{text = "Wait", sub = "It is forgotten in " .. days(e.left)} return out end
    local c = book.conviction(id)
    if not c then
      if e.due then add{act = "pay", text = "Pay the fine", right = "$" .. e.due, why = o.economy() and "It is a bill: pay it in the bank app" or nil}
      elseif e.state == "court" then add{text = "Go to your hearing", sub = "Documents, Court. A lawyer makes a conviction less likely"}
      elseif e.state == "open" then add{text = o.court() and "Wait for the summons" or "Wait for the penalty order", sub = o.court() and "A judge decides. Not guilty clears it" or "Pay it, and the matter is settled"}
      else add{text = "Wait", sub = "It goes in " .. days(e.left or 0)} end
      return out
    end
    local left = e.left
    add{text = "Wait", right = left and days(left) or "no end", sub = not left and "This one stays until a pardon" or book.stopped() and "The clock stands still while something is open or probation runs" or "The clock runs. Something new stops it"}
    if c.cut then add{text = "Good conduct", right = "done", sub = "A third shorter"}
    elseif left then add{act = "good", text = "Good conduct", sub = "A third shorter", why = good(c)} end
    local kind = courseOf(c)
    if kind and left then
      local k = r.courses[c.id]
      if c.course[kind] then add{text = capital(COURSE[kind]), right = "done", sub = "A quarter shorter"}
      elseif k then add{act = G.byPhone() and "session" or nil, text = "Session " .. k.done + 1 .. " of 3", sub = place(), why = k.day > today and "The next one is tomorrow" or G.shut()}
      else add{act = "course", text = capital(COURSE[kind]), right = "$" .. S.cost(300), sub = "Three sessions on three days, a quarter shorter"} end
    end
    if c.verdict and not c.appealed then
      add{act = "appeal", text = "Appeal", right = "$" .. S.cost(1500), sub = "It can also get worse", why = not o.court() and "Needs the part Record and court" or today - c.day >= 7 and "Only within seven days of the verdict" or nil,
          confirm = "Bring the matter before the court again? It can also get worse."}
    end
    if c.grade > 1 and not c.sealed then
      local s = r.seal
      if s and s.id == c.id then
        add{act = s.step == "judge" and G.byPhone() and "judge" or nil, text = s.step == "judge" and "See the judge about it" or "The certificate is on its way", sub = s.step == "judge" and place() or "It comes tomorrow", why = s.step == "judge" and (s.day > today and "Not before tomorrow" or G.shut()) or nil}
      else
        add{act = "seal", text = "Have it sealed", right = "$" .. S.cost(75), sub = "Employers and the bank no longer see it. Works only once",
            why = r.sealed and "You had one sealed already" or c.worst and "Not for the worst crimes" or s and "Another one is being sealed" or book.stopped() and "Something is still open, or probation runs" or r.clean < SEAL and "Clean days: " .. r.clean .. " of " .. SEAL or nil,
            confirm = "This works once for each character. Have this one sealed?"}
      end
    end
    if c.grade == 3 or not left then
      local p = r.pardon
      if p and p.day and p.id == c.id then add{text = "Your request for a pardon", sub = "The answer comes in " .. days(math.max(0, p.day - today))}
      else
        local need = pardonDays()
        add{act = "pardon", text = "Ask for a pardon", sub = needsVouch() and "For all of it. People who vouch for you: " .. vouched() .. " of 3. Each one missing: five more days" or "For all of it. The town hall decides in three days",
            why = p and p.day and "Another request is running" or p and p.again and p.again > today and "Again in " .. days(p.again - today) or book.stopped() and "Something is still open, or probation runs" or r.clean < need and "Clean days: " .. r.clean .. " of " .. need or nil}
      end
    end
    if c.grade > 1 and o.running("backroom") then
      add{act = "bribe", text = "Somebody at the register office", right = "$" .. bribePrice(c), danger = true, sub = "It vanishes. One time in four it comes out", why = #r.bribes > 0 and "He is still busy with the last one" or nil,
          confirm = "Pay a clerk to lose this entry? If it comes out, it is back, and a crime with it."}
    end
    return out
  end
  -- What it does, in one line, as the page shows it.
  function G.does(e)
    if e.level == "note" then return "Officers in " .. tostring(e.area) .. " remember it" end
    if e.sealed then return "Only police, court and gun office see it" end
    if e.level == "record" then return (e.state == "open" or e.state == "court") and "More checks. Offices and money jobs wait for the end of it" or "Every check of the police sees it" end
    return e.grade == 3 and "Many checks, always a search. No guard, police, rescue or school work. Half the loan, a higher deposit, no gun" or "More checks. No guard or cash transport work, a dearer loan" .. ((e.violent or e.gun) and ", no gun for a time" or "")
  end

  local QUESTION = {                             -- one for each session: the text, and the answers with the right one first
    drive = {{"Why does a road have a limit?", "Because somebody can always step out", "Because of the fines"}, {"You had two beers. What now?", "I leave the car and take a taxi", "I drive slowly"}, {"Somebody cuts you off. What do you do?", "I let them go", "I go after them"}},
    anger = {{"What happens just before you hit somebody?", "I get hot, and I stop thinking", "Nothing. They ask for it"}, {"Somebody insults you in a bar.", "I pay and I leave", "I wait for them outside"}, {"Whom did it hurt, in the end?", "Them, their people, and me", "Nobody I know"}},
  }
  local talking = false
  local function ask(name, text, options, fn)    -- the right answer comes first in options; they are shown mixed
    if talking then return false, "One talk at a time" end
    local first = roll(2) == 1
    local a, b = {id = "right", text = options[1]}, {id = "wrong", text = options[2]}
    talking = true
    local key = vh.talk{name = name, text = text, seconds = 60, options = first and {a, b} or {b, a}, on_answer = function(id) talking = false; fn(id) end}
    if not key then talking = false return false, "Not now. Try again in a moment" end
    return true
  end
  local function session(id)
    local r, c = reg(), book.conviction(id)
    local k = r.courses[id]
    if not c or not k then return false, "There is no course" end
    if k.day > S.day() then return false, "The next session is tomorrow" end
    if G.shut() then return false, G.shut() end
    local q = QUESTION[k.kind][k.done + 1]
    return ask("Course leader Ansah", "Session " .. k.done + 1 .. " of 3. " .. q[1], {q[2], q[3]}, function(answer)
      if answer == nil or not book.conviction(id) or r ~= reg() or r.courses[id] ~= k then return end
      k.day = S.day() + 1
      if answer ~= "right" then save(); dirty = true return vh.notify("Register: think about it, and come back tomorrow") end
      k.done = k.done + 1
      if k.done < 3 then save(); dirty = true return vh.notify("Register: session " .. k.done .. " of 3 is done. The next one is tomorrow") end
      r.courses[id] = nil
      G.course(id, k.kind)
    end)
  end
  function G.shorter(c, how)                     -- the days a way out takes off, told by letter
    if c.grade == 3 then ban(c, "exact") end
    save()
    local left = book.left(c)
    letter("Your register", capital(c.what) .. ": " .. how .. ". " .. (left and left > 0 and "It goes after " .. days(left) .. " now." or "It is over with that."))
    vh.note{kind = "info", title = "Register", text = capital(how) .. (left and ": " .. days(left) .. " left" or "")}
    G.changed(c.id, c.what, level(c), level(c), how)
  end
  function G.course(id, kind)
    local c = book.conviction(id)
    if not c or c.course[kind] or not COURSE[kind] then return false end
    c.course[kind] = true
    reg().passed = reg().passed or {}
    reg().passed[kind] = S.day()
    G.shorter(c, COURSE[kind] .. " is done")
    return true
  end
  local function judge(id)
    local r, c = reg(), book.conviction(id)
    local s = r.seal
    if not c or not s or s.id ~= id or s.step ~= "judge" then return false, "There is no appointment" end
    if s.day > S.day() then return false, "Not before tomorrow" end
    if G.shut() then return false, G.shut() end
    return ask("Judge Whitmore", "You want this closed: " .. c.what .. ". Why should I?", {"It was my fault, and I have changed", "It was a long time ago, who cares"}, function(answer)
      if answer == nil or r ~= reg() or r.seal ~= s or not book.conviction(id) then return end
      if answer ~= "right" then
        s.day = S.day() + 2
        save()
        dirty = true
        return vh.notify("Register: the judge wants to hear more than that. Come back in two days")
      end
      r.seal, r.sealed, c.sealed = nil, true, true
      save()
      letter("Sealed", capital(c.what) .. " is sealed. Employers and the bank see nothing of it any more. Police, court and gun office still do.", "Court")
      vh.note{kind = "info", title = "Register", text = capital(c.what) .. " is sealed"}
      G.changed(c.id, c.what, "conviction", "record", "sealed")
    end)
  end
  local function pay(sum, what) local ok, why = o.pay(sum, what) if ok then return true end return false, why and "It was not paid: " .. tostring(why) or "You do not have $" .. sum end
  -- One step on one of these ways. Answers true, or false and why.
  function G.act(act, id)
    local r, today = reg(), S.day()
    local way
    for _, w in ipairs(G.ways(id)) do if w.act == act then way = w end end
    if not way then return false, "This is not possible now" end
    if way.why then return false, way.why end
    local c = book.conviction(id)
    dirty = true
    if act == "good" then c.cut, r.work, r.reports = true, {}, 0; G.shorter(c, "a third shorter for good conduct") return true
    elseif act == "course" then
      local ok, why = pay(S.cost(300), "a course")
      if not ok then return ok, why end
      r.courses[id] = {kind = courseOf(c), done = 0, day = today}
      save()
      return true, "You are signed up. " .. place()
    elseif act == "session" then return session(id)
    elseif act == "judge" then return judge(id)
    elseif act == "appeal" then vh.emit("appeal_ask", {id = id, what = c.what, grade = c.grade, violent = c.violent, day = c.day}) return true
    elseif act == "seal" then
      local ok, why = pay(S.cost(75), "a certificate")
      if not ok then return ok, why end
      r.seal = {id = id, step = "certificate", day = today + 1}
      save()
      return true, "The certificate comes tomorrow"
    elseif act == "pardon" then
      local p = r.pardon or {}
      r.pardon = {id = id, day = today + 3, tries = p.tries or 0, names = {}}
      for i, v in ipairs(G.vouches and G.vouches.list or {}) do if i <= 3 then r.pardon.names[i] = v.name end end
      save()
      return true, "The town hall answers in three days"
    elseif act == "bribe" then
      local ok, why = pay(bribePrice(c), "a clerk")
      if not ok then return ok, why end
      take(id)
      r.bribes[#r.bribes + 1] = {c = c, day = today + 1 + roll(5), out = roll(4) == 1}
      save()
      lift(c, "the entry is not there")
      G.changed(id, c.what, level(c), "gone", "a clerk lost it")
      log("a bribe for %s, known on day %d", c.what, r.bribes[#r.bribes].day)
      return true, "Nothing stands there any more"
    end
    return false, "This is not possible now"
  end
  function G.go(act, id) if act == "session" then return session(id) elseif act == "judge" then return judge(id) end return false end      -- at the door of the courthouse
  -- Where somebody has to go: for Record and court, which has the door. {{act, id, text}}
  function G.dates()
    local r, today, out = reg(), S.day(), {}
    if G.byPhone() then return out end
    if r.seal and r.seal.step == "judge" and r.seal.day <= today then out[1] = {act = "judge", id = r.seal.id, text = "See the judge about the sealing"} end
    for id, k in pairs(r.courses) do if k.day <= today and #out < 4 then out[#out + 1] = {act = "session", id = id, text = "Go in to session " .. k.done + 1 .. " of the course"} end end
    return out
  end

  -- ---------------------------------------------------------------- others say something about you
  function G.report() local r = reg() r.reports = math.min(9, (tonumber(r.reports) or 0) + 1) save() dirty = true end      -- a meeting with the probation officer, kept
  function G.breach() for _, c in ipairs(book.book.convictions) do if c.probation then c.breach = true end end reg().reports = 0 save() dirty = true end
  function G.worked()                            -- a good day at work: each day counts once
    local r, today = reg(), S.day()
    for _, d in ipairs(r.work) do if d == today then return end end
    table.insert(r.work, today)
    while #r.work > 6 do table.remove(r.work, 1) end
    save()
    dirty = true
  end
  function G.onProbation(id) local c = book.conviction(id) if c then c.probation = true save() end end
  local asked, number = {}, 0                    -- requests for people who vouch: id -> {list, till, fn}
  function G.vouch(what, n, fn)                  -- fn(list) after half a second
    number = number + 1
    local id = ID .. ":" .. number
    asked[id] = {list = {}, names = {}}
    vh.emit("vouch_ask", {id = id, ["for"] = what, n = n})
    vh.after(500, function()
      local a = asked[id]
      asked[id] = nil
      if a and fn then fn(a.list) end
    end)
  end
  function G.onVouch(v)
    local a = type(v) == "table" and asked[v.id]
    if not a or type(v.list) ~= "table" then return end
    for _, p in ipairs(v.list) do
      local name = type(p) == "table" and type(p.name) == "string" and p.name:sub(1, 40)
      if name and not a.names[name] and #a.list < 12 and (tonumber(p.trust) or 100) >= 50 then a.names[name] = true; a.list[#a.list + 1] = {name = name, from = tostring(p.from or ""):sub(1, 40), trust = tonumber(p.trust)} end
    end
  end
  function G.askVouch() G.vouch("a pardon", 3, function(l) G.vouches = {at = vh.ticks(), list = l}; dirty = true end) end

  -- ---------------------------------------------------------------- may somebody do something: the one place that answers
  local STATE = {none = "You need a licence for this", suspended = "Your licence is suspended", expired = "Your licence has run out"}
  local CLASS = {none = "You need a gun permit for this", applied = "Your gun permit is still being checked", rests = "Your gun permit rests", expired = "Your gun permit has run out"}
  G.closed = {}                                  -- what was refused last: what -> {why, help, at}
  function G.check(need, police, n)              -- nil: nothing speaks against it; else why, help. n: how many vouch
    need = type(need) == "table" and need or {}
    local strict = need.clean == true
    if strict or tonumber(need.grade) then
      if book.book.warrant then return "The police are looking for you", book.due() > 0 and "Pay what you owe: Documents, Police record" or "Begin your sentence, or see a bondsman at the court" end
      if book.open() > 0 and strict then return "Something is open in your record", "Settle it first: Documents, Register" end
      local c = visible(police)
      if c and (strict or c.grade > tonumber(need.grade)) then
        local left = book.left(c)
        return "Convicted: " .. c.what:sub(1, 40) .. ". " .. (left and days(left) .. " to go" or "Until a pardon"), "What you can do stands in Documents, Register"
      end
      if strict and book.probation() then return "You are on probation: " .. days(book.probation()) .. " to go", "Keep the meetings, and it ends by itself" end
    end
    local wallet, guns = o.wallet(), o.guns()
    if need.licence and wallet and type(wallet.kinds) == "table" and STATE[wallet.kinds[need.licence]] then return STATE[wallet.kinds[need.licence]], "Licence and wallet, on your phone" end
    if need.gun then
      if guns and guns.ban then return "No gun for you" .. (tonumber(guns.ban.left) and ": " .. days(guns.ban.left) .. " to go" or ""), "A pardon or time ends the ban" end
      local class = guns and type(guns.classes) == "table" and guns.classes[need.gun]
      if CLASS[class] then return CLASS[class], "Ask for it in a gun shop or on your phone" end
    end
    if need.course and not (reg().passed and reg().passed[need.course]) and not (type(reg().done) == "table" and reg().done[need.course]) then return "You need a course for this: " .. tostring(need.course):sub(1, 30), "Take the course first" end
    if tonumber(need.vouch) and (n or 0) < need.vouch then return "People who vouch for you: " .. (n or 0) .. " of " .. math.floor(need.vouch), "Friends, neighbours and people you work for" end
  end
  function G.onMay(v)
    if type(v) ~= "table" or v.id == nil then return end
    local need = type(v.need) == "table" and v.need or {}
    local function answer(n)
      local why, help = G.check(need, POLICE[v.from], n)
      local what = tostring(v.what or v.from or "this"):sub(1, 40)
      if why then
        local c = 0
        for _ in pairs(G.closed) do c = c + 1 end
        if c < 20 or G.closed[what] then G.closed[what] = {why = why, help = help, at = vh.ticks(), day = S.day()} end
      else G.closed[what] = nil end
      vh.emit("may", {id = v.id, ok = why == nil, why = why, help = help})
    end
    if tonumber(need.vouch) and not G.check({clean = need.clean, grade = need.grade, licence = need.licence, gun = need.gun, course = need.course}, POLICE[v.from]) then G.vouch(tostring(v.what or "you"), need.vouch, function(l) answer(#l) end)
    else answer(0) end
  end
  function G.coursed(id) local r = reg() r.done = type(r.done) == "table" and r.done or {} local c = 0 for _ in pairs(r.done) do c = c + 1 end if c < MORE then r.done[tostring(id)] = S.day() save() end end

  -- ---------------------------------------------------------------- the day turns
  function G.tick()
    local r, today = reg(), S.day()
    if r.seen and today < r.seen then            -- an older save: nothing lies in the future
      for _, m in ipairs(r.notes) do m.day = math.min(m.day, today) end
      for i, d in ipairs(r.work) do r.work[i] = math.min(d, today) end
      for _, k in pairs(r.courses) do k.day = math.min(k.day, today + 1) end
      if r.seal then r.seal.day = math.min(r.seal.day, today + 2) end
      if r.pardon then r.pardon.day = r.pardon.day and math.min(r.pardon.day, today + 3); r.pardon.again = r.pardon.again and math.min(r.pardon.again, today + AGAIN) end
      for _, b in ipairs(r.bribes) do b.day = math.min(b.day, today + 6) end
      r.seen = today
    end
    if o.guns() then                             -- Gun permits is there now: a ban it could not hear is told again, with what is left of it
      for _, c in ipairs(book.book.convictions) do
        local left = c.deaf and tonumber(c.banTill) and c.banTill - today
        if c.deaf and (c.ban == "good" or left and left > 0) then vh.emit("gun_ban_set", {days = left or nil, good = c.ban == "good" or nil, why = c.what, id = c.id}) log("gun ban for %s: told again", c.what) end
        if c.deaf then c.deaf = nil; save() end
      end
    end
    if r.seen == today then return false end
    local gone = r.seen and today - r.seen or 0
    r.seen = today
    if gone > 0 and book.open() == 0 then r.clean = math.min(999, r.clean + gone) end
    for i = #r.notes, 1, -1 do if today - r.notes[i].day >= NOTE then table.remove(r.notes, i) end end
    for i = #r.work, 1, -1 do if today - r.work[i] > 20 then table.remove(r.work, i) end end
    for id in pairs(r.courses) do if not book.conviction(id) then r.courses[id] = nil end end
    for _, c in ipairs(book.book.convictions) do      -- the clock of the entry stood still: the ban outlasts it by five days, said again before it runs out
      local b = c.ban and c.grade == 3 and banDays(c)
      if b then
        if book.stopped() then c.lag = (c.lag or 0) + gone end
        if (b.good == true) ~= (c.ban == "good") then ban(c, b.days and "exact" or nil) elseif b.days and (c.lag or 0) > 0 and (c.lag >= 5 or not book.stopped()) then longer(c, b) end
      end
    end
    if r.seal then
      local c = book.conviction(r.seal.id)
      if not c then r.seal = nil
      elseif r.seal.step == "certificate" and today >= r.seal.day then
        r.seal.step, r.seal.day = "judge", today
        letter("Your certificate", "The state police certify that " .. c.what .. " can be sealed. One thing is left: a short appointment with the judge. " .. place() .. ".", "State police")
        vh.note{kind = "info", title = "Register", text = "Your certificate is there. The judge wants to see you"}
      end
    end
    local p = r.pardon
    if p and p.day and today >= p.day then
      local c = book.conviction(p.id)
      if not c then r.pardon = nil
      else
        local chance = p.tries >= 2 and 100 or math.max(10, math.min(95, 45 + 25 * p.tries + (r.clean - PARDON) + 5 * #(p.names or {})))
        local yes = roll(100) <= chance
        log("pardon for %s: chance %d, %s", c.what, chance, yes and "granted" or "refused")
        if yes then
          r.pardon = nil
          local banned, others = c.ban ~= nil, 0
          take(c.id)
          for i = #book.book.convictions, 1, -1 do      -- a pardon is for all of it: nobody asks for each one by itself
            local x = book.book.convictions[i]
            if x.grade > 1 then
              table.remove(book.book.convictions, i)
              banned, others = banned or x.ban ~= nil, others + 1
              G.changed(x.id, x.what, level(x), "pardoned", "a pardon is for all of it")
            end
          end
          if banned then vh.emit("gun_ban_lift", {why = "pardon", id = c.id}) end
          G.over(c, "you were pardoned" .. (others > 0 and ", for this and " .. others .. " more" or ""), "pardoned")
          S.deed("pardon", {points = 2, seen = "witness"})
        else
          r.pardon = {tries = p.tries + 1, again = today + AGAIN}
          letter("Your request for a pardon", "The town hall refused it this time: " .. c.what .. ". Stay clean, and ask again in ten days. The chance is better then.", "Town hall")
          vh.note{kind = "alarm", title = "Register", text = "No pardon this time. You can ask again in ten days"}
        end
      end
    end
    for i = #r.bribes, 1, -1 do
      local b = r.bribes[i]
      if today >= b.day then
        table.remove(r.bribes, i)
        if b.out then
          b.c.ban, b.c.banTill = nil, nil
          table.insert(book.book.convictions, 1, b.c)
          ban(b.c)
          letter("A clerk was arrested", "He took money for making entries vanish. " .. capital(b.c.what) .. " stands in your register again, and bribing him is a crime of its own.")
          vh.note{kind = "alarm", title = "Register", text = "The bribe came out. The entry is back"}
          G.changed(b.c.id, b.c.what, "gone", level(b.c), "the bribe came out")
          o.offend("bribing a clerk", {keys = {"bribe"}, grade = 3, seen = "witness", evidence = 60, state = "open"})
        else log("the bribe for %s stays unknown", b.c.what) end
      end
    end
    save()
    dirty = true
    G.askVouch()
    return true
  end
  function G.fresh() return dirty end

  -- ---------------------------------------------------------------- the paper on the phone
  local chosen                                   -- the entry whose page is open
  local STATUS = {open = "open", court = "in court", paid = "settled", closed = "settled", sealed = "sealed"}
  function G.right(e) return (e.state == "open" or e.state == "court") and STATUS[e.state] or not e.left and "no end" or days(e.left) end
  function G.paper()
    local list_, r, items = G.entries(), reg(), {}
    local e = chosen and find(chosen)
    if e then
      items[1] = {kind = "card", text = capital(e.what):sub(1, 70), sub = e.level == "note" and "A note" or e.level == "conviction" and "A conviction" or e.sealed and "Sealed" or "In the record", right = G.right(e), tone = e.level == "conviction" and "warn" or "quiet",
        fields = {{"Grade", e.worst and "Worst" or GRADE[e.grade]}, {"Since", S.day() - e.day < 1 and "today" or days(S.day() - e.day)}, {"Where", tostring(e.area):sub(1, 40)}, {"Goes in", e.left and days(e.left) or open(e) and "once it is settled" or "no end"}}}
      items[2] = {kind = "text", text = "What it does: " .. G.does(e) .. "."}
      items[3] = {kind = "section", text = "What can I do?"}
      for _, w in ipairs(G.ways(e.id)) do items[#items + 1] = {kind = w.act and "button" or nil, text = w.text, sub = w.sub, right = w.right, why = w.why, confirm = w.confirm, danger = w.danger, act = w.act and "way:" .. w.act or nil} end
      items[#items + 1] = {text = "Back to the register", act = "back"}
    else
      chosen = nil
      if not r.told and not o.chosen() then
        items[1] = {kind = "section", text = "How strict should life be?"}
        items[2] = {text = "Relaxed", sub = "Entries go twice as fast, offices by phone", act = "tone:1"}
        items[3] = {text = "Serious", sub = "Half of it at a counter, normal times", act = "tone:2"}
        items[4] = {text = "Strict", sub = "Everything takes twice as long and counts", act = "tone:3"}
      end
      local worst, count = visible(false)
      items[#items + 1] = {kind = "card", text = "Register", sub = worst and "Convicted of " .. worst.what:sub(1, 50) or book.open() > 0 and "Something is open" or "Clean", right = G.standing() .. " of 100", tone = (worst or book.open() > 0) and "warn" or "good",
        fields = {{"Convictions", tostring(count)}, {"Open matters", tostring(book.open())}, {"Clean days", tostring(r.clean)}, {"Probation", book.probation() and days(book.probation()) or "none"}, {"How strict", capital(G.tone())}}}
      if book.stopped() and #book.book.convictions > 0 then items[#items + 1] = {kind = "text", text = "Something is open, or probation runs: the clocks of older entries stand still until then."} end
      for _, k in ipairs({{"conviction", "Convictions: police, employers and the bank see them"}, {"record", "Record: every check of the police sees it"}, {"note", "Notes: only officers of that district know them"}}) do
        local head = false
        for _, x in ipairs(list_) do
          if x.level == k[1] and #items < 36 then
            if not head then items[#items + 1] = {kind = "section", text = k[2]}; head = true end
            items[#items + 1] = {text = capital(x.what):sub(1, 70), sub = (x.worst and "Worst" or GRADE[x.grade]) .. ", " .. tostring(x.area):sub(1, 40), right = G.right(x), tone = x.level == "conviction" and "warn" or "quiet", act = "entry:" .. x.id:sub(1, 80)}
          end
        end
      end
      if #list_ == 0 then items[#items + 1] = {kind = "text", text = "Nothing stands in it. Only what somebody noticed gets in here, never what happens in a mission."} end
    end
    local worst = visible(false)
    return {id = "register", group = "Police", name = "Register", sub = worst and "Convicted of " .. worst.what:sub(1, 40) or book.open() > 0 and book.open() .. " open" or "Clean", tone = (worst or book.open() > 0) and "warn" or "good", items = items}
  end
  function G.press(act)                          -- a row of the paper. True when it was one of ours
    act = tostring(act or "")
    local id = act:match("^entry:(.*)$")
    if id then chosen = nil for _, e in ipairs(G.entries()) do if e.id:sub(1, 80) == id then chosen = e.id end end return true end
    if act == "back" then chosen = nil return true end
    local tone = tonumber(act:match("^tone:(%d)$"))
    if tone then reg().told = true save() o.setTone(tone) return true end
    local way = act:match("^way:(%l+)$")
    if not way then return false end
    if way == "pay" then return false, "pay" end
    if chosen then
      local ok, text = G.act(way, chosen)
      if text then vh.notify("Register: " .. text) elseif not ok then vh.notify("Register: this is not possible now") end
    end
    return true
  end
  function G.choose(id) chosen = id end
  -- The same in the menu, on a page of its own. Filled again only when something changed.
  local shown
  function G.page(page)
    if not page.clear then return end
    local e, rows, mark = chosen and find(chosen), {}, {}
    if not e then
      chosen = nil
      for _, x in ipairs(G.entries()) do if #rows < 40 then rows[#rows + 1] = x; mark[#mark + 1] = x.id .. x.level .. G.right(x) end end
    else
      rows = G.ways(e.id)
      mark = {"one", e.id, e.level, G.right(e)}
      for _, w in ipairs(rows) do mark[#mark + 1] = w.text .. (w.right or "") .. (w.why or "") .. (w.sub or "") end
    end
    mark = table.concat(mark, "|") .. G.tone()
    if mark == shown then return end
    shown = mark
    page:clear()
    if e then
      page:section(capital(e.what):sub(1, 60))
      page:status("Grade", function() return e.worst and "Worst" or GRADE[e.grade] end)
      page:status("Goes in", function() local x = find(e.id) return x and G.right(x) or "it is gone" end)
      page:info("What it does: " .. G.does(e) .. ".")
      page:section("What can I do?")
      for _, w in ipairs(rows) do
        if w.act then
          page:action(w.text .. (w.right and " (" .. w.right .. ")" or ""), function()
            if w.why then return vh.notify("Register: " .. w.why) end
            local function go()
              if w.act == "pay" then return o.payFine() end
              local ok, text = G.act(w.act, e.id)
              if text then vh.notify("Register: " .. text) elseif not ok then vh.notify("Register: this is not possible now") end
              G.page(page)
            end
            if not w.confirm then return go() end
            vh.decide{title = w.text, text = w.confirm, confirm = "Yes", on_answer = function(id) if id == "yes" then go() end end}
          end)
          page:help((w.why and "Not now: " .. w.why .. ". " or "") .. (w.sub and w.sub .. "." or ""))
        else page:info(w.text .. (w.right and ": " .. w.right or "") .. (w.sub and ". " .. w.sub or "") .. ".") end
      end
      page:action("Back to the register", function() chosen = nil; G.page(page) end)
      return
    end
    page:section("Register")
    page:status("What people see", function() local w, c = visible(false) return w and c .. ", the worst: " .. w.what or "no conviction" end)
    page:status("Clean days", function() return reg().clean end)
    page:status("Your standing", function() return G.standing() .. " of 100" end)
    for _, k in ipairs({{"conviction", "Convictions"}, {"record", "Record"}, {"note", "Notes"}}) do
      local head = false
      for _, x in ipairs(rows) do
        if x.level == k[1] then
          if not head then page:section(k[2]); head = true end
          page:action(capital(x.what):sub(1, 60) .. ": " .. G.right(x), function() chosen = x.id; G.page(page) end)
          page:help((x.worst and "Worst" or GRADE[x.grade]) .. ", " .. tostring(x.area) .. ". Press it to see what it does and what you can do.")
        end
      end
    end
    if #rows == 0 then page:info("Nothing stands in it. Only what somebody noticed gets in here, never what happens in a mission.") end
  end
  function G.chosen() return chosen end

  -- ---------------------------------------------------------------- how people speak to you (Conversations)
  -- when | what they say | what it does. Words of our own: convicted, criminal, respected.
  G.LINES = [[
@ask
> [convicted/respected] Do you know who I am? | once -> register_know
@register_know
* | Should I?
police convicted | I read your file this morning. Keep your hands where I see them | mood-1
police criminal | Oh, I know you. Give me one reason, just one | mood-2
police respected | Nothing in the file. I wish there were more like you | mood+1
crook convicted | People talk. They say you kept your mouth shut in there | mood+2
gang criminal | Everybody knows. If you need something, you ask me | mood+2
crook respected | You are too clean for this street | mood-1
office convicted | I would need a clean record for anything I could offer you
shop convicted | I know the name. I keep an eye on the till, no offence
old respected | You are the one who never makes trouble. That is rare | mood+1
]]
  function G.lines(on) vh.emit("talk_lines", {from = "Register", words = {"convicted", "criminal", "respected"}, text = on and G.LINES or nil}) end
  function G.stop() G.lines(false); for _, w in ipairs({"convicted", "criminal", "respected"}) do vh.emit("talk_fact", {name = w, value = false}) end end
  return G
end

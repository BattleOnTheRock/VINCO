-- The record: what the police know about you. The same file lies in Police Supremacy, which owns it, and in Record and court, which
-- keeps one of its own while Police Supremacy is off (tests of both parts look at it).
--   local book = load(vh.read_file("record.lua"), "=record")()(vh, "my-mod", {day = fn, area = fn, tell = fn(what, entry), who = fn})
-- who answers "jason", "lucia" or "you" (somebody else), nil while nobody plays: each has a book of their own. The one book of the
-- versions before 1.0.1 goes to the one who is played first.
-- An entry: {id, from, what, keys, grade 1 to 3, seen, evidence, who, fine, due, area, day, state, confessed, asked (a detective was there)}
--   state   open (not paid), court (a hearing is set), paid, closed (a verdict, or served)
--   worst       killing an officer, several dead; dead: somebody died of it; gun: with a gun; own: the other one began; part: the matter of the same pursuit it went into
-- Small entries go after 7 days of the game, the others after 20, times what the player chose (o.factor, 1 without it). What is not
-- paid or waits for the court stays, and so does a severe one until it is closed.
-- What is not paid: a reminder on the next day, a second one on the day after, and then a warrant.
-- A conviction is kept apart from the entries: {id, what, grade, violent, gun, worst, day, area, base, gone, fixed, cut, course, sealed}.
--   base   days it stays: 7 (small: only an entry, never a conviction), 12 or 30, times the factor; the worst until a pardon
--   gone   days that went by. Only days count on which nothing is open and no probation runs: a new matter stops the clock
--   fixed  from before 1.1: it keeps the days it had left, whatever is chosen
-- The register (register.lua) builds on this: the levels, the ways out, who asks.

return function(vh, ID, o)
  local R = {}
  local KEEP, MOST = {7, 20, 20}, 40
  local STAYS = {7, 12, 30}
  local ORDER = {150, 600, 2500}                 -- what a small, a middle and a severe matter costs without a judge
  local book, list, whose = {}, {}, nil
  local function entry(e)                        -- a damaged one is made whole or left out
    if type(e) ~= "table" or type(e.what) ~= "string" then return nil end
    e.id = tostring(e.id or ID .. ":" .. e.what)
    e.grade = math.max(1, math.min(3, math.floor(tonumber(e.grade) or 1)))
    e.fine, e.due, e.day = math.floor(tonumber(e.fine) or 0), math.max(0, math.floor(tonumber(e.due) or 0)), math.floor(tonumber(e.day) or o.day())
    e.evidence = tonumber(e.evidence) or 50
    e.area = type(e.area) == "string" and e.area or "the city"
    e.state = ({open = 1, court = 1, paid = 1, closed = 1})[e.state] and e.state or "paid"
    e.keys = type(e.keys) == "table" and e.keys or {}
    e.dead = e.dead == true or nil
    e.worst, e.gun, e.own = e.worst == true or nil, e.gun == true or nil, e.own == true or nil
    return e
  end
  local function whole(c)                        -- a conviction, and one of the older versions: {id, what, grade, violent, till}
    if type(c) ~= "table" or type(c.what) ~= "string" then return nil end
    c.id, c.grade = tostring(c.id or c.what), math.max(1, math.min(3, math.floor(tonumber(c.grade) or 1)))
    if not tonumber(c.base) then
      if not tonumber(c.till) then return nil end
      c.base, c.gone, c.fixed, c.till = math.max(0, math.min(60, math.floor(tonumber(c.till)) - o.day())), 0, true, nil
    end
    c.base, c.gone = math.max(0, tonumber(c.base)), math.max(0, math.floor(tonumber(c.gone) or 0))
    c.day, c.area = math.floor(tonumber(c.day) or o.day()), type(c.area) == "string" and c.area or "the city"
    c.course = type(c.course) == "table" and c.course or {}
    return c
  end
  local function open(raw)                       -- a book out of the store, made whole
    book, list = type(raw) == "table" and raw or {}, {}
    book.moved = nil
    book.no = tonumber(book.no) or 0
    book.reminders = tonumber(book.reminders) or 0
    for _, k in ipairs{"seen", "remindedOn", "probation"} do if book[k] ~= nil and math.type(book[k]) == nil then book[k] = nil end end      -- days: anything else is not one
    for _, e in ipairs(type(book.list) == "table" and book.list or {}) do list[#list + 1] = entry(e) end
    local kept = {}
    for _, c in ipairs(type(book.convictions) == "table" and book.convictions or {}) do
      kept[#kept + 1] = whole(c)
    end
    book.list, book.convictions = list, kept
    R.book, R.list = book, list
  end
  open(nil)
  function R.save() if whose then vh.store.set("book_" .. whose, book) end end
  -- Handing over: what one part wrote down while the other one was off (event "record_carry"). Nothing is told twice: an id that is
  -- there already stays as it is, only a matter that was closed meanwhile is closed.
  function R.hand()
    local r = type(book.reg) == "table" and book.reg or {}
    local some = r.seal or r.pardon or r.sealed or false
    for _, k in ipairs({"notes", "work", "bribes", "courses", "done"}) do some = some or type(r[k]) == "table" and next(r[k]) ~= nil end
    if #list == 0 and #book.convictions == 0 and not some and not book.probation then return nil end
    return {who = whose, list = list, convictions = book.convictions, probation = book.probation, reg = book.reg}
  end
  function R.take(v)                             -- how many were new
    local new = 0
    for _, e in ipairs(type(v.list) == "table" and v.list or {}) do
      e = entry(e)
      local have = e and R.find(e.id)
      if have then if e.state == "closed" and have.state ~= "closed" then have.state, have.due = "closed", 0 end
      elseif e and #list < MOST then list[#list + 1] = e; new = new + 1 end
    end
    for i = 2, #list do local e, k = list[i], i - 1 while k > 0 and list[k].day < e.day do list[k + 1] = list[k]; k = k - 1 end list[k + 1] = e end      -- the newest first
    for _, c in ipairs(type(v.convictions) == "table" and v.convictions or {}) do
      c = whole(c)
      if c and not R.conviction(c.id) and #book.convictions < MOST then table.insert(book.convictions, 1, c); new = new + 1 end
    end
    if tonumber(v.probation) then book.probation = math.max(book.probation or 0, math.floor(tonumber(v.probation))) end
    R.save()
    return new
  end
  function R.who() return whose end
  function R.turn()                              -- somebody else is played now: their book. True when it was another one before
    local now = "you"
    if o.who then now = o.who() end
    if not now or now == whose then return false end
    local first = whose == nil
    whose = now
    local raw = vh.store.get("book_" .. now, nil)
    if type(raw) ~= "table" then
      local old = vh.store.get("book", nil)       -- the one both shared
      if type(old) == "table" and not old.moved then
        raw = {}
        for k, v in pairs(old) do raw[k] = v end
        old.moved = now
        vh.store.set("book", old)
      end
    end
    open(raw)
    local away = tonumber(book.seen) and o.day() - book.seen or 0      -- so many days nobody played this one (or the part was off): their days waited
    if away > 0 and away < 2000 then
      for _, e in ipairs(list) do e.day = e.day + away; if e.billed then e.billed = e.billed + away end end
      for _, c in ipairs(book.convictions) do c.day = c.day + away end
      if book.probation then book.probation = book.probation + away end
      if book.remindedOn then book.remindedOn = book.remindedOn + away end
      book.seen = o.day()
    end
    R.save()
    return not first
  end
  R.turn()
  function R.reload() if whose then local raw = vh.store.get("book_" .. whose, nil); if type(raw) == "table" then open(raw) end end end      -- the store belongs to another save now
  function R.find(id) for i, e in ipairs(list) do if e.id == id then return e, i end end end

  -- e: {what, keys, grade, seen, evidence, who, fine, due, area, state}; the same id twice is one entry
  function R.add(e)
    if e.id and R.find(tostring(e.id)) then return R.find(tostring(e.id)) end
    if not e.id then book.no = book.no + 1; e.id = ID .. ":" .. book.no end
    e.from, e.day, e.area = e.from or ID, e.day or o.day(), e.area or o.area()
    e.seen, e.state = e.seen or "nobody", e.state or (tonumber(e.due) or 0) > 0 and "open" or "paid"
    e = entry(e)
    if e.due > 0 then e.billed = e.day end
    table.insert(list, 1, e)
    while #list > MOST do                        -- the oldest that is settled makes room, else the oldest
      local at = #list
      for i = #list, 2, -1 do if list[i].state == "paid" or list[i].state == "closed" then at = i break end end
      table.remove(list, at)
    end
    R.save()
    if o.added then o.added(e) end
    return e
  end
  function R.cleared(id)                         -- not guilty: the matter goes, and what went into it. True when there was one
    local found = false
    for i = #list, 1, -1 do if list[i].id == id or list[i].part == id then table.remove(list, i); found = true end end
    if found then R.save() end
    return found
  end
  -- With violence or a gun: by its key, or by what other mods call it.
  local ROUGH = {"robbery", "robbing", "shoot", "attack", "threat", "kill", "hurting", "assault"}
  local ARMED = {"shoot", "gun", "armed"}
  local function called(e, key, words)
    for _, k in ipairs(e.keys or {}) do if k == key then return true end end
    local text = tostring(e.what):lower()
    for _, w in ipairs(words) do if text:find(w, 1, true) then return true end end
    return false
  end
  function R.violent(e) return e.violent == true or called(e, "violence", ROUGH) end
  function R.killing(e) return e.worst == true or e.dead == true or (tonumber(e.grade) or 1) >= 3 and tostring(e.what):find("^killing ") ~= nil end
  function R.gun(e) return e.gun == true or called(e, "gun", ARMED) end
  -- The matters of one pursuit are one matter, with its worst charge. ids: a set. Answers it, and the ids that went into it.
  function R.merge(ids)
    local top, gone = nil, {}
    local function weight(e) return (e.worst and 5 or R.killing(e) and 4 or e.grade) * 2 + (R.violent(e) and 1 or 0) end
    for i = #list, 1, -1 do
      local e = list[i]
      if ids[e.id] and e.state == "open" and e.due == 0 and e.grade > 1 and (not top or weight(e) > weight(top)) then top = e end
    end
    for _, e in ipairs(list) do
      if top and e ~= top and ids[e.id] and e.state == "open" and e.due == 0 and e.grade > 1 then
        e.state, e.part, top.also, top.gun = "closed", top.id, (tonumber(top.also) or 0) + 1, top.gun or R.gun(e) or nil
        gone[#gone + 1] = e.id
      end
    end
    if #gone > 0 then R.save() end
    return top, gone
  end
  function R.factor() if o.factor then return o.factor() end return 1 end      -- a half, 1, 2; nil: for ever
  function R.left(c)                             -- the days it still stays; nil: until a pardon
    if c.worst then return nil end
    local days = c.base
    if not c.fixed then
      local f = R.factor()
      if not f then if c.grade > 1 then return nil end f = 2 end      -- a small one is never for ever
      days = days * f
    end
    if c.cut then days = days * 2 / 3 end        -- good conduct
    for _ in pairs(c.course) do days = days * 3 / 4 end
    return math.max(0, math.ceil(days - 0.001) - c.gone)
  end
  function R.conviction(id) for i, c in ipairs(book.convictions) do if c.id == id then return c, i end end end
  function R.stopped() return R.open() > 0 or R.probation() ~= nil end      -- the clocks of the convictions stand still
  function R.convict(v)                          -- {id, what, grade, violent, gun, worst}: once for each matter
    local e = v.id ~= nil and R.find(tostring(v.id)) or nil
    if e and e.part and R.find(e.part) then e = R.find(e.part) end
    local what = type(v.what) == "string" and v.what or e and e.what
    if not what then return end
    local id = tostring(e and e.id or v.id or what)
    if R.conviction(id) then return (R.conviction(id)) end
    local grade = math.max(1, math.min(3, math.floor(tonumber(v.grade) or e and e.grade or 1)))
    local c = whole{id = id, what = what:sub(1, 90), grade = grade, violent = v.violent == true or R.violent(e or {what = what}), gun = v.gun == true or R.gun(e or {what = what}) or nil,
      worst = (v.worst == true or e and e.worst) and grade == 3 or nil, base = STAYS[grade], gone = 0, area = e and e.area or o.area(), day = o.day()}
    table.insert(book.convictions, 1, c)
    while #book.convictions > MOST do            -- the one that ends first makes room
      local at, least = #book.convictions, math.huge
      for i, x in ipairs(book.convictions) do local d = R.left(x) or 1e6 if d < least then at, least = i, d end end
      table.remove(book.convictions, at)
    end
    R.save()
    if o.guilty then o.guilty(c) end
    return c
  end
  function R.convicted()                         -- the heaviest that counts: {what, grade, days, violent, good}, or nil. A small one is none.
    local best, violent = nil, false             -- good: until a pardon, days is 0 then
    local function weight(c) local d = R.left(c) return d and c.grade * 1000 + math.min(999, d) or 9000 end
    for _, c in ipairs(book.convictions) do
      if c.grade > 1 and R.left(c) ~= 0 then
        violent = violent or c.violent == true
        if not best or weight(c) > weight(best) then best = c end
      end
    end
    return best and {what = best.what, grade = best.grade, days = R.left(best) or 0, good = R.left(best) == nil or nil, violent = violent} or nil
  end
  -- Paying a penalty order, or giving yourself up, says that it was you.
  local function settled(e) if e.ordered and e.grade > 1 and not e.part then e.ordered = nil; R.convict{id = e.id} end end
  R.settled = settled
  -- Nobody brings it before a judge: a day later each open matter without a sum gets one, and paying it closes the matter.
  -- price(sum) answers what it costs here; hold(e), may be left out: true, and it waits (a detective wants to ask first). Whoever said that
  -- it was them pays less. Answers the entries that got one.
  function R.order(price, hold)
    local today, got = o.day(), {}
    for _, e in ipairs(list) do
      if e.due == 0 and (e.state == "open" or e.state == "court") and today > e.day and not (hold and hold(e)) then
        e.due = math.max(0, math.floor(price(math.max(e.fine, ORDER[e.grade]) * (e.confessed and 0.7 or 1))))
        e.fine, e.billed = math.max(e.fine, e.due), today
        e.state, e.ordered = e.due > 0 and "open" or "paid", true
        got[#got + 1] = e
      end
    end
    for _, e in ipairs(got) do if e.due == 0 then settled(e) end end
    if #got > 0 then R.save() end
    return got
  end
  function R.times(key, within)                  -- how often this is in the book, or since so many days
    local c, today = 0, o.day()
    for _, e in ipairs(list) do
      if not within or today - e.day < within then for _, k in ipairs(e.keys) do if k == key then c = c + 1; break end end end
    end
    return c
  end
  function R.dearer(key) return 1 + 0.25 * math.min(4, R.times(key)) end      -- each time before makes it a quarter dearer, at most double
  function R.due() local sum = 0; for _, e in ipairs(list) do if e.state == "open" then sum = sum + e.due end end return sum end
  function R.paid(sum)                           -- the oldest first; without a sum all of it. Answers what changed, for the event record_set
    local left, told = sum or math.huge, {}
    for i = #list, 1, -1 do
      local e = list[i]
      if e.state == "open" and e.due > 0 then
        local part = math.min(left, e.due)
        e.due, left = math.floor(e.due - part), left - part
        if e.due < 1 then e.state = "paid"; settled(e) end
        if part > 0 then told[#told + 1] = {id = e.id, state = e.state, due = e.due, paid = math.max(0, e.fine - e.due)} end
      end
    end
    if R.due() == 0 then book.reminders, book.remindedOn = 0, nil end
    R.save()
    return told
  end
  function R.set(v)                              -- the event record_set
    if type(v) ~= "table" then return end
    if v.id ~= nil then
      local e = R.find(tostring(v.id))
      if e and not e.part and ({open = 1, court = 1, paid = 1, closed = 1})[v.state] and not (e.state == "court" and v.state == "paid") then      -- paying does not call a hearing off
        e.state = v.state
        if v.state ~= "open" then e.due = 0 elseif tonumber(v.due) then e.due, e.billed = math.max(0, math.floor(tonumber(v.due))), e.billed or o.day() end
        if v.state == "paid" then settled(e) end
      end
    end
    if type(v.warrant) == "boolean" then
      book.warrant = v.warrant or nil
      if not v.warrant then book.reminders, book.remindedOn = 0, nil end
    end
    if tonumber(v.probation) then book.probation = tonumber(v.probation) > 0 and o.day() + math.floor(tonumber(v.probation)) or nil end
    R.save()
  end
  function R.probation() local left = book.probation and book.probation - o.day() or 0; return left > 0 and left or nil end
  function R.open() local c = 0; for _, e in ipairs(list) do if e.state == "open" or e.state == "court" then c = c + 1 end end return c end

  -- Once in a while: what is too old goes, what is not paid is reminded of. due: the sum still owed, when somebody else keeps the
  -- bills (Economy) and says so; nil: the book's own.
  function R.tick(remind)
    local today, changed = o.day(), false
    if book.seen and today < book.seen then      -- an older save was loaded: nothing lies in the future
      for _, e in ipairs(list) do
        if e.day > today then e.day = today end
        if e.billed and e.billed > today then e.billed = today end
      end
      for _, c in ipairs(book.convictions) do c.day = math.min(c.day, today) end      -- the days it still stays are counted, not dated
      if book.remindedOn and book.remindedOn > today then book.remindedOn = today end
      if book.probation and book.probation - today > 60 then book.probation = nil end
      changed = true
    end
    if book.seen == today and not changed then return end
    local gone = book.seen and math.max(0, today - book.seen) or 0
    book.seen = today
    if book.probation and book.probation <= today then      -- the clocks go on from the day it ended
      gone = math.min(gone, today - book.probation)
      book.probation = nil
      if o.tell then o.tell("probation") end
    end
    if gone > 0 and not R.stopped() then
      for _, c in ipairs(book.convictions) do         -- never more days than it is old: a fresh one was over at once when the clock had leapt (2026-12-27)
        c.gone = c.gone + math.min(gone, math.max(0, today - (tonumber(c.day) or 0)))
      end
    end
    local factor = R.factor() or 2
    for i = #list, 1, -1 do
      local e = list[i]
      local busy = e.state == "court" or e.state == "open" and (e.due > 0 or e.grade == 3)
      if not busy and today - e.day >= math.ceil(KEEP[e.grade] * factor) then table.remove(list, i); if o.tell then o.tell("gone", e) end end
    end
    for i = #book.convictions, 1, -1 do local c = book.convictions[i]; if R.left(c) == 0 then table.remove(book.convictions, i); if o.tell then o.tell("clean", c) end end end
    local owed, oldest = R.due(), nil
    for _, e in ipairs(list) do if e.state == "open" and e.due > 0 then local since = e.billed or e.day; oldest = math.min(oldest or since, since) end end
    if remind and owed > 0 and oldest and today > oldest and today > (book.remindedOn or oldest) and not book.warrant then
      book.remindedOn = today
      if book.reminders < 2 then
        book.reminders = book.reminders + 1
        if o.tell then o.tell("reminder", {no = book.reminders, sum = owed}) end
      else
        book.warrant = true
        if o.tell then o.tell("warrant", {sum = owed}) end
      end
    end
    R.save()
  end
  function R.clear() for i = #list, 1, -1 do list[i] = nil end; for i = #book.convictions, 1, -1 do book.convictions[i] = nil end; book.warrant, book.probation, book.reminders, book.remindedOn, book.reg = nil, nil, 0, nil, nil; R.save() end
  function R.say()                               -- the event record
    local last = {}
    for _, e in ipairs(list) do if not e.part and #last < 10 then last[#last + 1] = {id = e.id, what = e.what, grade = e.grade, day = e.day, area = e.area, state = e.state} end end
    local waiting = {}                           -- what a court could take: open, and no sum to pay
    for _, e in ipairs(list) do
      if e.state == "open" and e.due == 0 and #waiting < 10 then
        waiting[#waiting + 1] = {id = e.id, from = e.from, what = e.what, grade = e.grade, seen = e.seen, who = e.who, fine = e.fine, area = e.area, day = e.day, violent = R.violent(e), own = e.own, worst = e.worst, dead = e.dead, gun = e.gun}
      end
    end
    local before = {}                            -- what waits for a hearing: the court knows better whether there is one
    for _, e in ipairs(list) do if e.state == "court" and #before < 10 then before[#before + 1] = e.id end end
    vh.emit("record", {from = ID, who = whose, court = before, open = R.open(), count = #list, warrant = book.warrant == true, probation = R.probation(), convicted = R.convicted(), last = last, waiting = waiting})
  end
  return R
end

-- The record: what the police know about you. The same file lies in Police Supremacy, which owns it, and in Record and court, which
-- keeps one of its own while Police Supremacy is off (tests of both parts look at it).
--   local book = load(vh.read_file("record.lua"), "=record")()(vh, "my-mod", {day = fn, area = fn, tell = fn(what, entry)})
-- An entry: {id, from, what, keys, grade 1 to 3, seen, evidence, who, fine, due, area, day, state, confessed}
--   state   open (not paid), court (a hearing is set), paid, closed (a verdict, or served)
-- Small entries go after 7 days of the game, middle ones after 20. What is not paid or waits for the court stays, and so does a
-- severe one until it is closed; then it goes after 20 days as well.
-- What is not paid: a reminder on the next day, a second one on the day after, and then a warrant.

return function(vh, ID, o)
  local R = {}
  local KEEP, MOST = {7, 20, 20}, 40
  local raw = vh.store.get("book", nil)
  local book = type(raw) == "table" and raw or {}
  book.no = tonumber(book.no) or 0
  book.reminders = tonumber(book.reminders) or 0
  local function entry(e)                        -- a damaged one is made whole or left out
    if type(e) ~= "table" or type(e.what) ~= "string" then return nil end
    e.id = tostring(e.id or ID .. ":" .. e.what)
    e.grade = math.max(1, math.min(3, math.floor(tonumber(e.grade) or 1)))
    e.fine, e.due, e.day = math.floor(tonumber(e.fine) or 0), math.max(0, math.floor(tonumber(e.due) or 0)), math.floor(tonumber(e.day) or o.day())
    e.evidence = tonumber(e.evidence) or 50
    e.area = type(e.area) == "string" and e.area or "the city"
    e.state = ({open = 1, court = 1, paid = 1, closed = 1})[e.state] and e.state or "paid"
    e.keys = type(e.keys) == "table" and e.keys or {}
    return e
  end
  local list = {}
  for _, e in ipairs(type(book.list) == "table" and book.list or {}) do list[#list + 1] = entry(e) end
  book.list = list
  R.book, R.list = book, list
  function R.save() vh.store.set("book", book) end
  function R.find(id) for i, e in ipairs(list) do if e.id == id then return e, i end end end

  -- e: {what, keys, grade, seen, evidence, who, fine, due, area, state}; the same id twice is one entry
  function R.add(e)
    if e.id and R.find(tostring(e.id)) then return R.find(tostring(e.id)) end
    if not e.id then book.no = book.no + 1; e.id = ID .. ":" .. book.no end
    e.from, e.day, e.area = e.from or ID, e.day or o.day(), e.area or o.area()
    e.seen, e.state = e.seen or "nobody", e.state or (tonumber(e.due) or 0) > 0 and "open" or "paid"
    e = entry(e)
    table.insert(list, 1, e)
    while #list > MOST do table.remove(list) end
    R.save()
    return e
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
  function R.paid(sum)                           -- the oldest first; without a sum all of it
    local left = sum or math.huge
    for i = #list, 1, -1 do
      local e = list[i]
      if e.state == "open" and e.due > 0 then
        local part = math.min(left, e.due)
        e.due, left = math.floor(e.due - part), left - part
        if e.due < 1 then e.state = "paid" end
      end
    end
    if R.due() == 0 then book.reminders, book.remindedOn = 0, nil end
    R.save()
  end
  function R.set(v)                              -- the event record_set
    if type(v) ~= "table" then return end
    if v.id ~= nil then
      local e = R.find(tostring(v.id))
      if e and ({open = 1, court = 1, paid = 1, closed = 1})[v.state] then
        e.state = v.state
        if v.state ~= "open" then e.due = 0 end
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
      for _, e in ipairs(list) do if e.day > today then e.day = today end end
      if book.remindedOn and book.remindedOn > today then book.remindedOn = today end
      if book.probation and book.probation - today > 20 then book.probation = nil end
      changed = true
    end
    if book.seen == today and not changed then return end
    book.seen = today
    for i = #list, 1, -1 do
      local e = list[i]
      local busy = e.state == "court" or e.state == "open" and (e.due > 0 or e.grade == 3)
      if not busy and today - e.day >= KEEP[e.grade] then table.remove(list, i); if o.tell then o.tell("gone", e) end end
    end
    if book.probation and book.probation <= today then book.probation = nil; if o.tell then o.tell("probation") end end
    local owed, oldest = R.due(), nil
    for _, e in ipairs(list) do if e.state == "open" and e.due > 0 then oldest = math.min(oldest or e.day, e.day) end end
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
  function R.clear() for i = #list, 1, -1 do list[i] = nil end; book.warrant, book.probation, book.reminders, book.remindedOn = nil, nil, 0, nil; R.save() end
  function R.say()                               -- the event record
    local last = {}
    for i = 1, math.min(10, #list) do local e = list[i]; last[i] = {id = e.id, what = e.what, grade = e.grade, day = e.day, area = e.area, state = e.state} end
    vh.emit("record", {from = ID, open = R.open(), count = #list, warrant = book.warrant == true, probation = R.probation(), last = last})
  end
  return R
end

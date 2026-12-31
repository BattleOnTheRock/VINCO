-- Speedometer and trip computer, the logbook: each drive with from, to, distance, time, private or work, and how far each car has gone in
-- all (car-care and whoever else likes to know hear it with "trip"). A drive ends when you have been out of the car for a minute; get back
-- into the same car before that and it goes on, as a courier's round does.
--   "trip" {from, to, metres, seconds, work, car, total, id, day, t}   once, when the drive is over; car: its model key as text, total: metres of
--                                                              that car; id: its number in the book, day and t: the game's day and minute
--   "trip_fix" {from, id, metres, work, hand, day, t}          you wrote that drive down as work, or as private, after all
--   "logbook_ask" {days} -> "logbook" {from, days, all, work, hand, drives}   metres of the last days (7, at most 14); hand: work by your word only
-- Work is a drive between "job_take" and "job_over", or one that a "job_over" {minutes} says was spent on it. In the phone (Documents) and on
-- the page you can say it yourself. Jason and Lucia have a book each.

return function(vh, H)
  local n, cfg = H.n, H.cfg
  local F = {}
  local ID = "dashboard"
  local PAUSE, LEAST, KEEP = 60000, 200, 40       -- ms out of the car, metres a drive has at least, entries kept
  local WEEK, DAYS = 7, 14
  local book, days = {}, {}                       -- book, newest first: {from, to, m, s, work, own, id, d, why, job, day, at = minutes of the day, name};
                                                  -- own: what it was before you said something else. days: day -> {all, work, hand, n}
  local cars = vh.store.get("cars", {})           -- model key as text -> {m, t}
  local cur, working = nil, nil                   -- the drive that runs: {from, m, ms, key, name, out, work, since}; working: {from, since}

  local function clock()
    local d = (n("CLOCK::GET_CLOCK_YEAR") or 0) * 400 + (n("CLOCK::GET_CLOCK_MONTH") or 0) * 32 + (n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1)
    return d, (n("CLOCK::GET_CLOCK_HOURS") or 0) * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0)
  end
  local function today()                          -- days since a fixed one: the end of a month does not matter
    local y, m, d = n("CLOCK::GET_CLOCK_YEAR") or 0, (n("CLOCK::GET_CLOCK_MONTH") or 0) + 1, n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1
    if m <= 2 then y = y - 1 end                 -- the game counts months from 0
    local era = y // 400
    local yoe = y - era * 400
    return era * 146097 + yoe * 365 + yoe // 4 - yoe // 100 + (153 * (m + (m > 2 and -3 or 9)) + 2) // 5 + d - 1
  end
  local function minute() local _, at = clock() return today() * 1440 + at end
  local function cut(s, most)                     -- never through the middle of a letter
    if #s <= most then return s end
    return (s:sub(1, (utf8.offset(s, 0, most + 1) or most + 1) - 1))
  end
  local whose                                     -- "jason", "lucia" or "you"
  local ped                                       -- the one the book was looked up for
  local function key(name) return (whose == nil or whose == "you") and name or name .. "_" .. whose end
  local function place(e)
    if not vh.has("street") then return "somewhere", nil end
    local p = n("ENTITY::GET_ENTITY_COORDS", e, true)
    if not p then return "somewhere" end
    local road, _, area, region = vh.street(p)
    return road and area and road .. ", " .. area or road or area or region or "somewhere"
  end
  local function save() vh.store.set(key("book"), book); vh.store.set(key("days"), days); vh.store.set("cars", cars) end
  local function newId()
    local id = math.max(100, math.floor(tonumber(vh.store.get("last_id", 100)) or 100)) + 1
    vh.store.set("last_id", id)
    return id
  end
  local function count(b, sign)                   -- a drive goes into the sums of its day, or out of them
    local k = tostring(b.d)
    local s = days[k]
    if not s then
      if sign < 0 then return end
      s = {all = 0, work = 0, hand = 0, n = 0}
      days[k] = s
      for old in pairs(days) do if (tonumber(old) or 0) <= b.d - DAYS then days[old] = nil end end
    end
    s.all, s.n = math.max(0, s.all + sign * b.m), math.max(0, s.n + sign)
    if b.work then
      s.work = math.max(0, s.work + sign * b.m)
      if b.own == false then s.hand = math.max(0, s.hand + sign * b.m) end
    end
  end
  local function week(many)                       -- the last days, today is one of them
    local sum, last = {all = 0, work = 0, hand = 0, n = 0}, today()
    for k, s in pairs(days) do
      local d = tonumber(k)
      if d and d <= last and d > last - (many or WEEK) and type(s) == "table" then for what in pairs(sum) do sum[what] = sum[what] + (tonumber(s[what]) or 0) end end
    end
    return sum
  end

  local function total(key, m)
    local c = cars[key]
    if not c then
      c = {m = 0}
      cars[key] = c
      local count, oldest, old = 0, nil, nil
      for k, v in pairs(cars) do count = count + 1; if k ~= key and (not oldest or (v.t or 0) < oldest) then oldest, old = v.t or 0, k end end
      if count > 24 and old then cars[old] = nil end
    end
    c.m, c.t = c.m + m, os.time()
    return c.m
  end
  function F.finish(quiet)                        -- the drive is over: written down and told. quiet: it was the other one's
    local c = cur
    cur = nil
    if not c or c.m < LEAST then if c and c.m > 0 then total(c.key, c.m); save() end return end
    if not c.gone and c.last and n("ENTITY::DOES_ENTITY_EXIST", c.last) then c.to = place(c.last) end      -- it ends at the wheel: another car, the part goes off
    local day, at = clock()
    local all = total(c.key, c.m)
    local b = {from = c.from, to = c.to or c.from, m = math.floor(c.m), s = math.floor(c.ms / 1000), work = c.work == true, own = c.work == true, job = c.job, why = c.why,
      day = day, at = at, name = c.name, id = newId(), d = today()}
    table.insert(book, 1, b)
    book[KEEP + 1] = nil
    count(b, 1)
    save()
    if not quiet then
      vh.emit("trip", {from = b.from, to = b.to, metres = b.m, seconds = b.s, work = b.work, car = c.key, total = math.floor(all), id = b.id, day = b.d, t = b.d * 1440 + at})
    end
    vh.log(string.format("dashboard: a drive of %d m in %d s, %s", c.m // 1, c.ms // 1000, c.work and "work" or "private"))
  end
  function F.turn()                               -- somebody else is played now: their book
    local me = n("PLAYER::PLAYER_PED_ID")
    if not me or me == ped then return end
    ped = me
    local ok, name = pcall(function() return tostring(vh.model_name(vh.model_key(me) or 0) or ""):lower() end)
    local now = ok and (name:find("lucia", 1, true) and "lucia" or name:find("jason", 1, true) and "jason") or "you"
    if now == whose then return end
    if cur then F.finish(true) end
    whose = now
    local function kept(what)                     -- before 0.5 both shared one: it goes to the one who is played first
      local t = vh.store.get(key(what), nil)
      if t == nil and now ~= "you" then
        t = vh.store.get(what, nil)
        if t ~= nil then vh.store.set(what, nil); vh.store.set(key(what), t) end
      end
      return type(t) == "table" and t or {}
    end
    local list = kept("book")
    book, days = {}, kept("days")
    for _, b in ipairs(list) do
      if type(b) == "table" and type(b.from) == "string" and type(b.to) == "string" and tonumber(b.m) and tonumber(b.s) and tonumber(b.at) then
        b.id, b.name = b.id or newId(), tostring(b.name or "A car")
        book[#book + 1] = b
      end
    end
  end
  function F.tick(v, metres, ms)                  -- four times a second; v: the car you drive, or nil
    F.turn()
    if not cfg.book then cur = nil return end
    local now = vh.ticks()
    if cur and (not v and now - cur.out > PAUSE or v and tostring(vh.model_key(v)) ~= cur.key) then F.finish() end
    if not v then
      if cur and not cur.gone then cur.gone = true; cur.to = cur.last and n("ENTITY::DOES_ENTITY_EXIST", cur.last) and place(cur.last) or cur.to end
      return
    end
    if not cur then
      local key = vh.model_key(v)
      cur = {from = place(v), m = 0, ms = 0, key = tostring(key), name = tostring(vh.model_name(key) or "A car"), work = working ~= nil}
    end
    cur.out, cur.last, cur.gone = now, v, false
    if metres > 0 then cur.m, cur.ms = cur.m + metres, cur.ms + ms end
    if working and now - working.since > 5400000 then working = nil end   -- a job that never said it was over
    if working then cur.work, cur.job = true, tostring(working.from) end
  end

  vh.on("job_take", function(_, v)
    if type(v) == "table" and v.from ~= nil then working = {from = v.from, since = vh.ticks()}; if cur then cur.work, cur.job = true, tostring(v.from) end end
  end)
  vh.on("job_over", function(_, v)
    if type(v) ~= "table" then return end
    working = nil
    local why = type(v.title) == "string" and v.title ~= "" and cut(v.title, 40) or nil
    if cur and (tonumber(v.minutes) or 0) > 0 then cur.work, cur.why = true, cur.why or why end
    if why and v.from ~= nil then                 -- what the drives of this job were for
      local d, some = today(), false
      for i = 1, math.min(12, #book) do
        local b = book[i]
        if b.job == tostring(v.from) and not b.why and (tonumber(b.d) or 0) >= d - 1 then b.why, some = why, true end
      end
      if some then save() end
    end
  end)

  -- ---------------------------------------------------------------- reading it
  function F.flip(i)
    local b = book[i]
    if not b then return end
    if b.own == nil then b.own = b.work == true end
    if b.d then count(b, -1) end
    b.work = not b.work
    if b.d then count(b, 1) end
    save()
    if b.d then vh.emit("trip_fix", {from = ID, id = b.id, metres = b.m, work = b.work, hand = b.work ~= b.own, day = b.d, t = minute()}) end
    return b
  end
  F.week, F.cut = week, cut
  vh.on("logbook_ask", function(_, v)
    if not cfg.book then return end
    local many = math.max(1, math.min(DAYS, math.floor(type(v) == "table" and tonumber(v.days) or WEEK)))
    local s = week(many)
    vh.emit("logbook", {from = ID, days = many, all = s.all, work = s.work, hand = s.hand, drives = s.n})
  end)
  function F.sum(what)                            -- metres of today: all, or only work
    local day, m = clock(), 0
    for _, b in ipairs(book) do if b.day == day and (what ~= "work" or b.work) then m = m + b.m end end
    if cur and (what ~= "work" or cur.work) then m = m + cur.m end
    return m
  end
  function F.total(v) local c = v and cars[tostring(vh.model_key(v))]; return (c and c.m or 0) + (cur and v and cur.m or 0) end
  function F.first(i) return book[i or 1] end
  function F.now() return cur end
  local function line(b) return b.from == b.to and b.from .. ", there and back" or b.from .. " to " .. b.to end
  F.line = line
  vh.on("docs_ask", function()
    if not cfg.book then return end
    local w, now = week(), today()
    local items = {{kind = "card", text = "Logbook", sub = "Every drive of 200 m and more", fields = {{"Today", H.dist(F.sum())}, {"Of it for work", H.dist(F.sum("work"))},
      {"The last 7 days", H.dist(w.all)}, {"Of that for work", H.dist(w.work)}, {"Work by your word only", H.dist(w.hand)}}}}
    if #book == 0 then items[2] = {kind = "text", text = "No drive written down yet. One ends a minute after you got out."}
    else items[2] = {kind = "section", text = "Drives"} end
    for i = 1, math.min(12, #book) do
      local b = book[i]
      local ago = b.d and now - b.d
      local when = not ago and "earlier" or ago <= 0 and "today" or ago == 1 and "yesterday" or ago .. " days ago"
      items[#items + 1] = {text = cut(line(b), 70), sub = cut(string.format("%s %02d:%02d, %s, %s, %s", when, b.at // 60, b.at % 60, b.name, H.time(b.s * 1000), b.work and (b.why and "work: " .. b.why or "work") or "private"), 90),
        right = H.dist(b.m), tone = b.work and "good" or "quiet", act = "flip:" .. b.id, confirm = b.work and "Write it down as private?" or "Write it down as work?"}
    end
    vh.emit("docs", {from = ID, list = {{id = "book", group = "Vehicles", name = "Logbook", sub = #book > 0 and cut(line(book[1]), 60) or "No drive yet", tone = "quiet", items = items}}})
  end)
  vh.on("doc_do", function(_, v)
    local i = type(v) == "table" and v.from == ID and tostring(v.act):match("^flip:(%d+)$")
    for at, b in ipairs(i and book or {}) do if b.id == tonumber(i) then F.flip(at) break end end      -- by its number: a drive may have ended meanwhile
  end)
  vh.on("player_died", function() if cfg.book then F.finish() end end)      -- as far as you came
  vh.on("save_loaded", function(_, v)             -- an older save: drives that lie ahead of it did not happen
    if type(v) ~= "table" or not v.older then return end
    ped = nil
    F.turn()
    local now, some = minute(), false
    for i = #book, 1, -1 do
      local b = book[i]
      if b.d and b.d * 1440 + b.at > now then count(b, -1); table.remove(book, i); some = true end
    end
    if some then save() end
  end)
  function F.drop() cur, working = nil, nil end    -- a load: that drive did not happen
  function F.stop() F.finish() end
  F.turn()
  return F
end

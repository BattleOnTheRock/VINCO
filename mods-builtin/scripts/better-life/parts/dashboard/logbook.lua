-- Speedometer and trip computer, the logbook: each drive with from, to, distance, time, private or work, and how far each car has gone in
-- all (car-care and whoever else likes to know hear it with "trip"). A drive ends when you have been out of the car for a minute; get back
-- into the same car before that and it goes on, as a courier's round does.
--   "trip" {from, to, metres, seconds, work, car, total}      once, when the drive is over; car: its model key as text, total: metres of that car
-- Work is a drive between "job_take" and "job_over", or one that a "job_over" {minutes} says was spent on it. In the phone (Documents) and on
-- the page you can say it yourself.

return function(vh, H)
  local n, cfg = H.n, H.cfg
  local F = {}
  local ID = "dashboard"
  local PAUSE, LEAST, KEEP = 60000, 200, 40       -- ms out of the car, metres a drive has at least, entries kept
  local book = vh.store.get("book", {})           -- newest first: {from, to, m, s, work, day, at = minutes of the day, car, name}
  local cars = vh.store.get("cars", {})           -- model key as text -> {m, t}
  local cur, working = nil, nil                   -- the drive that runs: {from, m, ms, key, name, out, work, since}; working: {from, since}

  local function clock()
    local d = (n("CLOCK::GET_CLOCK_YEAR") or 0) * 400 + (n("CLOCK::GET_CLOCK_MONTH") or 0) * 32 + (n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1)
    return d, (n("CLOCK::GET_CLOCK_HOURS") or 0) * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0)
  end
  local function place(e)
    if not vh.has("street") then return "somewhere", nil end
    local p = n("ENTITY::GET_ENTITY_COORDS", e, true)
    if not p then return "somewhere" end
    local road, _, area, region = vh.street(p)
    return road and area and road .. ", " .. area or road or area or region or "somewhere"
  end
  local function save() vh.store.set("book", book); vh.store.set("cars", cars) end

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
  function F.finish()                             -- the drive is over: written down and told
    local c = cur
    cur = nil
    if not c or c.m < LEAST then if c and c.m > 0 then total(c.key, c.m); save() end return end
    local day, at = clock()
    local all = total(c.key, c.m)
    table.insert(book, 1, {from = c.from, to = c.to or c.from, m = math.floor(c.m), s = math.floor(c.ms / 1000), work = c.work == true, day = day, at = at, name = c.name})
    book[KEEP + 1] = nil
    save()
    vh.emit("trip", {from = c.from, to = c.to or c.from, metres = math.floor(c.m), seconds = math.floor(c.ms / 1000), work = c.work == true, car = c.key, total = math.floor(all)})
    vh.log(string.format("dashboard: a drive of %d m in %d s, %s", c.m // 1, c.ms // 1000, c.work and "work" or "private"))
  end
  function F.tick(v, metres, ms)                  -- four times a second; v: the car you drive, or nil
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
    if working then cur.work = true end
  end

  vh.on("job_take", function(_, v)
    if type(v) == "table" and v.from ~= nil then working = {from = v.from, since = vh.ticks()}; if cur then cur.work = true end end
  end)
  vh.on("job_over", function(_, v)
    if type(v) ~= "table" then return end
    working = nil
    if cur and (tonumber(v.minutes) or 0) > 0 then cur.work = true end
  end)

  -- ---------------------------------------------------------------- reading it
  function F.flip(i)
    local b = book[i]
    if b then b.work = not b.work; save() end
    return b
  end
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
    local items = {{kind = "card", text = "Logbook", sub = "Every drive of 200 m and more", fields = {{"Today", H.dist(F.sum())}, {"Of it for work", H.dist(F.sum("work"))}}}}
    if #book == 0 then items[2] = {kind = "text", text = "No drive written down yet. One ends a minute after you got out."}
    else items[2] = {kind = "section", text = "Drives"} end
    for i = 1, math.min(12, #book) do
      local b = book[i]
      items[#items + 1] = {text = line(b):sub(1, 70), sub = string.format("%02d:%02d, %s, %s, %s", b.at // 60, b.at % 60, b.name, H.time(b.s * 1000), b.work and "work" or "private"), right = H.dist(b.m), tone = b.work and "good" or "quiet",
        act = "flip:" .. i, confirm = b.work and "Write it down as private?" or "Write it down as work?"}
    end
    vh.emit("docs", {from = ID, list = {{id = "book", group = "Vehicles", name = "Logbook", sub = #book > 0 and line(book[1]):sub(1, 60) or "No drive yet", tone = "quiet", items = items}}})
  end)
  vh.on("doc_do", function(_, v)
    local i = type(v) == "table" and v.from == ID and tostring(v.act):match("^flip:(%d+)$")
    if i then F.flip(tonumber(i)) end
  end)
  function F.drop() cur, working = nil, nil end    -- a load: that drive did not happen
  function F.stop() F.finish() end
  return F
end

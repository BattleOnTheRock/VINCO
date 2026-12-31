-- Planner, the calendar: the dates of all mods, kept over a restart, a reminder in real minutes, and the way there.
--   "date_add" {from, id, title, day, hour, at}   "date_drop" {from, id}   we ask "date_ask" at the start
--   "date_due" {from, id, title, minutes}         ours, once for each date, about six real minutes before
-- A date of a part of Better Life that is switched off rests: it is not shown, nobody is reminded of it, and when its time is over it goes
-- without a line in the diary. Switched on again before that, it is there as before. Other mods cannot be asked whether they run.
return function(vh, S, H)                        -- H: ID, cfg(), log(...), over(date, how), busy() (a mission runs: say nothing now)
  local ID, MOST = H.ID, 60
  local THERE, EARLY, LATE = 60, 90, 60          -- metres; game minutes around a date in which being there counts
  local M, list = {}, {}
  local lead                                     -- where we lead to: {key, title, at, mark, since}

  -- ---------------------------------------------------------------- real minutes
  -- A game hour is not one length: measured over 23 recordings, a night hour takes about 3 real minutes, an evening hour 7. The
  -- clock here corrects that by what it sees, so other mods that change the pace of time are taken along.
  local pace = {}                                -- hour 0 to 23 is at 1 to 24
  for h = 0, 23 do pace[h + 1] = (h >= 21 or h < 5) and 3 or h < 9 and 6.5 or h < 17 and 5.6 or 7 end
  local kept = vh.store.get("pace", nil)
  for h = 1, 24 do local v = type(kept) == "table" and tonumber(kept[h]); if v and v >= 0.2 and v <= 60 then pace[h] = v end end
  local seen                                     -- {minute, at, from (a whole hour began then), jumped}
  function M.pace(now, ticks)
    if not seen or now < seen.minute or now - seen.minute > 20 then seen = {minute = now, at = ticks} return end      -- slept, or loaded
    if now // 60 ~= seen.minute // 60 then
      if seen.from then
        local h = seen.minute // 60 % 24 + 1
        pace[h] = (pace[h] + math.max(0.2, math.min(60, (ticks - seen.from) / 60000))) / 2
        vh.store.set("pace", pace)
      end
      seen.from = ticks
    end
    seen.minute, seen.at = now, ticks
  end
  vh.on("waiting", function() seen = nil end)     -- Home and sleep: the clock runs fast because you wait, that is not its pace
  function M.left(till, now)                     -- game minutes -> real minutes
    now = now or S.minute()
    if till <= now then return 0 end
    local sum, days = 0, (till - now) // 1440
    if days > 0 then
      for h = 1, 24 do sum = sum + pace[h] end
      sum, now = sum * days, now + days * 1440
    end
    while now < till do
      local step = math.min(till - now, 60 - now % 60)
      sum, now = sum + step / 60 * pace[now // 60 % 24 + 1], now + step
    end
    return sum
  end

  -- ---------------------------------------------------------------- the list
  local shown                                    -- the dates whose part runs, made anew when something changed and every two seconds
  local function save() table.sort(list, function(a, b) if a.minute ~= b.minute then return a.minute < b.minute end return a.key < b.key end); vh.store.set("dates", list); shown = nil end
  local function partOn(id) return vh.better ~= nil and vh.better.running ~= nil and vh.better.running(id) == true end
  local function rests(d) return d.part == true and vh.better ~= nil and vh.better.running ~= nil and not partOn(d.from) end
  local function text(v, most) return (type(v) == "string" or type(v) == "number") and tostring(v) ~= "" and tostring(v):sub(1, most) or nil end
  local function read(v)
    if type(v) ~= "table" then return nil end
    local from, id, title, day, hour = text(v.from, 40), text(v.id, 60), text(v.title, 70), math.tointeger(v.day), tonumber(v.hour)
    if not (from and id and title and day and hour and hour >= 0 and hour <= 24) then return nil end
    local at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and {x = v.at.x + 0.0, y = v.at.y + 0.0, z = (tonumber(v.at.z) or 0) + 0.0} or nil
    return {key = from .. "|" .. id, from = from, id = id, title = title, minute = day * 1440 + math.floor(hour * 60 + 0.5), at = at, part = partOn(from) or nil}
  end
  for _, d in ipairs(vh.store.get("dates", {})) do
    if type(d) == "table" and type(d.key) == "string" and type(d.title) == "string" and math.type(d.minute) == "integer" then list[#list + 1] = d end
  end
  function M.add(v)
    local new = read(v)
    if not new then H.log("a date without a title, a day or an hour is left out") return false end
    for i, d in ipairs(list) do
      if d.key == new.key then
        if d.minute == new.minute then new.told, new.kept = d.told, d.kept end      -- told again at our question, not a new one
        if d.minute == new.minute and d.title == new.title and (d.at and d.at.x) == (new.at and new.at.x) and d.part == new.part then return true end
        list[i] = new
        save()
        return true
      end
    end
    if #list >= MOST then H.log("the calendar is full") return false end
    list[#list + 1] = new
    save()
    H.log("date: %s, day %d at %02d:%02d, about %.0f real minutes", new.title, new.minute // 1440, new.minute // 60 % 24, new.minute % 60, M.left(new.minute))
    return true
  end
  local function take(d) for i, x in ipairs(list) do if x == d then table.remove(list, i) save() return end end end
  local function stopLead()
    if not lead then return end
    if lead.mark then vh.marker_remove(lead.mark) end
    vh.emit("guide_off", {from = "Planner"})
    vh.task_line("way")
    lead = nil
  end
  function M.drop(from, id)
    local key = tostring(from) .. "|" .. tostring(id)
    for _, d in ipairs(list) do
      if d.key == key then
        local off = S.minute() - d.minute
        take(d)
        if lead and lead.key == key then stopLead() end
        if off >= -EARLY and off <= LATE and (not d.at or d.kept) then H.over(d, "kept") end      -- called off long before: nothing to write down; nor when it had a place and you never were there
        return true
      end
    end
    return false
  end
  function M.all()                               -- what the pages show: without the dates of parts that are switched off
    if shown then return shown end
    shown = list                                 -- nothing rests: the list itself
    for _, d in ipairs(list) do
      if rests(d) then
        shown = {}
        for _, x in ipairs(list) do if not rests(x) then shown[#shown + 1] = x end end
        break
      end
    end
    return shown
  end
  function M.kept() return list end              -- all of them, as the store has them
  function M.find(key) for _, d in ipairs(list) do if d.key == key then return d end end end
  function M.clear() for i = #list, 1, -1 do if list[i].from == ID then table.remove(list, i) end end save() end
  function M.when(d, now)                        -- "today, 14:00"
    local days = d.minute // 1440 - (now or S.minute()) // 1440
    local clock = string.format("%02d:%02d", d.minute // 60 % 24, d.minute % 60)
    return days == 0 and "today, " .. clock or days == 1 and "tomorrow, " .. clock or days > 1 and string.format("in %d days, %s", days, clock) or "over"
  end
  function M.mins(d) local m = math.floor(M.left(d.minute) + 0.5) return m < 1 and "now" or m < 90 and string.format("in about %d min", m) or string.format("in about %d h", (m + 30) // 60) end

  -- ---------------------------------------------------------------- the way there
  function M.lead(d)
    if not d.at then return vh.notify("Planner: this date has no place") end
    stopLead()
    lead = {key = d.key, title = d.title, at = d.at, mark = vh.marker_add(d.at, "objective"), since = vh.ticks()}
    if lead.mark then vh.marker_colour(lead.mark, "gold") end
    vh.emit("guide_to", {name = d.title, x = d.at.x, y = d.at.y, z = d.at.z, from = "Planner"})
    H.log("the way to %s", d.title)
  end
  function M.leading() return lead and lead.title end
  M.stopLead = stopLead
  local function metres(m) return vh.units() == "imperial" and (m < 300 and string.format("%d yd", math.floor(m * 1.0936)) or string.format("%.1f mi", m / 1609.344)) or m < 1000 and string.format("%d m", math.floor(m)) or string.format("%.1f km", m / 1000) end
  M.metres = metres
  function M.way(p)                              -- twice a second, only while we lead
    if not lead then return end
    local d = S.far(S.pos(p), lead.at)
    if d < 25 or vh.ticks() - lead.since > 1200000 then return stopLead() end
    local arrows = vh.has("better.running") and vh.better.running("map-markers")
    if not arrows and vh.has("task_line") then vh.task_line("way", {left = lead.title, right = metres(d)}) end      -- Map markers has an arrow for it
  end

  -- ---------------------------------------------------------------- the clock
  local function remind(d, left)
    local minutes = math.max(1, math.floor(left + 0.5))
    vh.emit("date_due", {from = d.from, id = d.id, title = d.title, minutes = minutes})
    H.log("reminder: %s, %.1f real minutes before", d.title, left)
    d.ask = true
    save()
  end
  local function ask(d, left)
    d.ask = nil
    save()
    if not H.cfg().remind then return end
    local words = string.format("%s at %02d:%02d, in about %d min", d.title, d.minute // 60 % 24, d.minute % 60, math.max(1, math.floor(left + 0.5)))
    local shown = d.at and vh.call{name = "Planner", text = words, yes = "Lead me there", no = "I know", seconds = 25, on_answer = function(id)
      if id == "yes" and M.find(d.key) then M.lead(d) end
    end}
    if not shown then vh.note{kind = "info", title = "Planner", text = words, seconds = 10} end
  end
  function M.watch(p)                            -- every two seconds
    local now = S.minute()
    M.pace(now, vh.ticks())
    shown = nil
    if #list == 0 then return end
    local here = S.pos(p)
    for i = #list, 1, -1 do
      local d = list[i]
      if d then
        local off = rests(d)
        if d.told and (d.minute - now > 1440 or type(d.told) == "number" and now < d.told - 5) then d.told = nil end      -- an older save: the date lies ahead again
        if now < d.minute and not off then
          if not d.told then
            local left = M.left(d.minute, now)
            if left <= H.cfg().warn then d.told = now; remind(d, left) end
          end
          if d.ask and not H.busy() then ask(d, M.left(d.minute, now)) end
        end
        if d.at and not d.kept and not off and now >= d.minute - EARLY and S.far(here, d.at) < THERE then d.kept = true; save() end
        if now > d.minute + LATE then
          take(d)
          if lead and lead.key == d.key then stopLead() end
          -- its part is off, or the story called you away: nobody missed anything
          H.over(d, off and "off" or not d.at and "over" or d.kept and "kept" or H.story and H.story() and "mission" or "missed")
        end
      end
    end
  end

  vh.on("date_add", function(_, v) M.add(v) end)
  vh.on("date_drop", function(_, v) if type(v) == "table" then M.drop(v.from, v.id) end end)
  vh.after(1500, function() vh.emit("date_ask", {}) end)
  vh.on("player_spawned", function() seen = nil; stopLead(); vh.emit("date_ask", {}) end)
  vh.on_stop(stopLead)
  return M
end

-- Police duty, the duty book: your last 20 cases, and six awards.
--   a case     {day, hour, what, how, sum}: an arrest, a calm call, a traffic stop, or somebody who got away. What was handed back is not in it
--   an award   comes once, with a note, and lifts your standing by 3. Arrests and car chases count from your first day on; calm calls, reports
--              and shifts from the day this book was opened, because nobody counted the right ones before
--   at first   whoever has earned some already when the book is opened gets them all without a note
-- Everything lies in the store under "book". The file is written only when you press the row.
return function(vh, S, H)                         -- H: log(text, ...), arrests(), chases(), standing(by)
  local B = {}
  local MOST, LIFT = 20, 3
  local HOW = {arrest = "arrested", chase = "arrested after a car chase", distance = "arrested from a distance", dead = "stopped, dead", stun = "stunned, then arrested", right = "decided right", neither = "settled in peace", mistake = "a mistake", away = "got away", fled = "they fled", broke = "broken off, a warrant is out", gone = "nobody there any more", alarm = "a mistake of the caller"}
  local my = vh.store.get("book", nil)
  local new = type(my) ~= "table"
  if new then my = {} end
  for _, k in ipairs({"list", "count", "had"}) do if type(my[k]) ~= "table" then my[k] = {} end end
  B.my = my
  local function save() vh.store.set("book", my) end
  local function count(k) return tonumber(my.count[k]) or 0 end

  B.AWARDS = {
    {id = "bar", name = "First bar", need = 10, has = H.arrests, text = "The first bar: ten arrests. Your standing goes up by 3"},
    {id = "clasp", name = "Pursuit clasp", need = 5, has = H.chases, text = "The pursuit clasp: five car chases. Your standing goes up by 3"},
    {id = "calm", name = "Calm hand", need = 10, has = function() return count("calm") end, text = "The calm hand: ten calm calls decided right. Your standing goes up by 3"},
    {id = "pen", name = "Clear pen", need = 5, has = function() return count("reports") end, text = "The clear pen: five reports without a mistake. Your standing goes up by 3"},
    {id = "shift", name = "Model shift", need = 1, has = function() return count("shifts") end, text = "The model shift: five stars. Your standing goes up by 3"},
    {id = "long", name = "Long service", need = 50, has = H.arrests, text = "Long service: fifty arrests. Your standing goes up by 3"},
  }
  local function look(quiet)
    local got = false
    for _, a in ipairs(B.AWARDS) do
      if not my.had[a.id] and a.has() >= a.need then
        my.had[a.id], got = true, true
        H.standing(LIFT)
        H.log("award: %s%s", a.name, quiet and ", from before the book" or "")
        if not quiet then vh.note{kind = "info", title = "An award", text = a.text, seconds = 10} end
      end
    end
    if got then save() end
  end
  function B.open() if new then new = false; look(true); save() end end      -- once, when everything else is loaded
  function B.add(what, how, sum)
    my.list[#my.list + 1] = {day = S.day(), hour = S.hour(), what = what, how = how, sum = sum or 0}
    while #my.list > MOST do table.remove(my.list, 1) end
    save()
    look()
  end
  function B.count(k) my.count[k] = count(k) + 1; save(); look() end      -- "calm", "reports", "shifts"
  function B.awards()                             -- the row
    local names = {}
    for _, a in ipairs(B.AWARDS) do if my.had[a.id] then names[#names + 1] = vh.translate(a.name) end end
    return #names > 0 and table.concat(names, ", ") or "none yet"
  end
  local function words(c) return vh.translate(tostring(c.what)), vh.translate(HOW[c.how] or "-") end
  function B.line(i)                              -- the row of a case; 1: the latest
    local c = my.list[#my.list + 1 - i]
    if not c then return "-" end
    local days = S.day() - (tonumber(c.day) or 0)
    local when = vh.translate(days == 0 and "today" or days == 1 and "yesterday" or days > 1 and string.format("%d days ago", days) or "earlier")      -- earlier: an older save was loaded
    local what, how = words(c)
    return string.format("%s, %02d:00: %s, %s%s", when, tonumber(c.hour) or 0, what, how, (tonumber(c.sum) or 0) > 0 and ", $" .. c.sum or "")
  end
  function B.at(i)                                -- the same as an item of a window
    local c = my.list[#my.list + 1 - i]
    if not c then return end
    local what, how = words(c)
    local sum = tonumber(c.sum) or 0
    return {text = what, sub = how, right = sum > 0 and "$" .. c.sum or nil, tone = c.how == "mistake" and "bad" or c.how == "away" and "warn" or nil}
  end
  function B.date(day)                            -- S.day() back into year, month and day
    local era = day // 146097
    local doe = day - era * 146097
    local yoe = (doe - doe // 1460 + doe // 36524 - doe // 146096) // 365
    local doy = doe - (365 * yoe + yoe // 4 - yoe // 100)
    local m = (5 * doy + 2) // 153
    local month = m < 10 and m + 3 or m - 9
    return string.format("%04d-%02d-%02d", yoe + era * 400 + (month <= 2 and 1 or 0), month, doy - (153 * m + 2) // 5 + 1)
  end
  function B.write()                              -- into the folder of the mod; -> what to tell the player
    if #my.list == 0 then return "Police duty: your duty book is empty" end
    local out = {vh.translate("Duty book"), vh.translate("Awards") .. ": " .. vh.translate(B.awards()), ""}
    for i = #my.list, 1, -1 do
      local c = my.list[i]
      local what, how = words(c)
      out[#out + 1] = string.format("%s %02d:00 | %s | %s | $%d", B.date(math.floor(tonumber(c.day) or 0)), tonumber(c.hour) or 0, what, how, tonumber(c.sum) or 0)
    end
    local ok, why = pcall(vh.write_file, "duty-book.txt", table.concat(out, "\r\n") .. "\r\n")
    if not ok then H.log("duty book not written: %s", tostring(why)) return "Police duty: the file could not be written" end
    return string.format("Police duty: your last %d cases are in duty-book.txt, in the folder of the mod", #my.list)
  end
  return B
end

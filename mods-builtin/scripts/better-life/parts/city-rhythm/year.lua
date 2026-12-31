-- City rhythm, the year of the city: eight weeks long, so that you see all of it. Counted from the date, the same for everybody.
--   Y.of(day, weekday)   {holiday, season, payday, closed, pay, starts}: what kind of day that is
--   Y.special(day)       a race in race week, a concert in music week, or nil
--   Y.next(day, weekday) the next holiday: name, day
--   Y.tell(day, weekday) event "city_day" for everybody else, and the next holiday for the planner
-- closed: offices are shut. pay: what an hour of work is worth on that day, 2 on a holiday. The payday is every second Friday.
return function(vh, H)                           -- H: {S, venues = function}
  local S = H.S
  local Y = {LONG = 56}
  local HOLIDAYS = {[3] = "Founders' Day", [17] = "Harbour Day", [31] = "Leonida Day", [52] = "Night of Lights"}
  local SEASONS = {{"race", 7, 13}, {"music", 21, 27}, {"storm", 35, 48}}
  local NAME = {race = "Race week", music = "Music week", storm = "Storm season"}
  Y.names, Y.holidays = NAME, HOLIDAYS
  function Y.of(day, weekday)
    local p = day % Y.LONG
    local o = {holiday = HOLIDAYS[p], payday = weekday == 5 and (day // 7) % 2 == 0, pay = 1, closed = weekday == 0 or weekday == 6}
    for _, s in ipairs(SEASONS) do if p >= s[2] and p <= s[3] then o.season, o.starts = s[1], p == s[2] end end
    if o.holiday then o.closed, o.pay = true, 2 end
    return o
  end
  local function venue(day, words)
    local good = {}
    for _, v in ipairs(H.venues()) do
      local low = v.name:lower()
      for _, w in ipairs(words) do if low:find(w, 1, true) then good[#good + 1] = v break end end
    end
    return good[day % math.max(1, #good) + 1]
  end
  function Y.special(day)
    local season = Y.of(day, 1).season
    if season == "race" then
      local v = venue(day, {"speedway", "raceway", "racetrack"})
      return v and {what = "race", name = v.name, x = v.x, y = v.y, from = 14, till = 18, text = "Race week: they start at 14:00 at " .. v.name}
    elseif season == "music" then
      local v = venue(day, {"arena", "stadium", "field"})
      return v and {what = "concert", name = v.name, x = v.x, y = v.y, from = 20, till = 23, text = "Music week: a concert at " .. v.name .. ", from 20:00"}
    end
  end
  function Y.next(day)
    for i = 0, Y.LONG do local name = HOLIDAYS[(day + i) % Y.LONG] if name then return name, day + i end end
  end
  function Y.news(day, weekday)                  -- what the paper has about it, or nil
    local o = Y.of(day, weekday)
    if o.holiday then return "Today is " .. o.holiday .. ". Offices are closed, and whoever works gets double pay" end
    if o.starts then return o.season == "race" and "Race week begins: a race every afternoon" or o.season == "music" and "Music week begins: a concert every evening" or "Storm season begins. Think of your windows" end
  end
  function Y.date(day)
    local name, at = Y.next(day)
    if at - day <= 7 then S.date("holiday", "Holiday: " .. name .. ". Offices closed, double pay", at, 0) else S.undate("holiday") end
  end
  function Y.tell(day, weekday)
    local o = Y.of(day, weekday)
    local name, at = Y.next(day)
    vh.emit("city_day", {day = day, weekday = weekday, holiday = o.holiday, season = o.season, payday = o.payday, closed = o.closed, pay = o.pay, next = {name = name, day = at}})
    return o
  end
  return Y
end

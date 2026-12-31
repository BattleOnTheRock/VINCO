-- City news, what the city makes of it (main.lua loads it): a part of town is afraid for some days, three of a kind get a name, people talk.
-- Sends: "mood_of_area" {area, fear = 0 to 100, why, till}, "talk_lines" and "talk_fact" (area_afraid, area_calm, series_on) for Conversations.
-- VINCO, PolyForm Noncommercial 1.0.0.
return function(vh, H)
  local S, P = H.S, H.P
  local C = {}
  local FEAR = {murder = 70, shooting = 45, arson = 35, robbery = 30, assault = 30, hit_and_run = 20}
  local FALLS, QUICK, SPAN, THREE = 12, 30, 10, 3  -- points a day; the same once somebody is caught; days and number that make a series
  local FROM = "City news"
  local function moods() local st = H.st() if type(st.mood) ~= "table" then st.mood = {} end return st.mood end
  local function series() local st = H.st() if type(st.series) ~= "table" then st.series = {} end return st.series end
  local function on() return H.cfg("on") and H.cfg("mood") end
  local function tell(area, m) vh.emit("mood_of_area", {area = area, fear = m.fear, why = P.why[m.kind], till = S.day() + math.ceil(m.fear / m.falls)}) end
  -- An old or a broken store
  function C.mend()
    for area, m in pairs(moods()) do if type(m) ~= "table" or not tonumber(m.fear) or not tonumber(m.falls) or m.falls <= 0 or not FEAR[m.kind] then moods()[area] = nil end end
    for kind, x in pairs(series()) do if type(x) ~= "table" or type(x.name) ~= "string" or not tonumber(x.last) then series()[kind] = nil end end
  end
  function C.afraid(s)                             -- once for what it is; again when it turns out to be worse
    if not on() or s.feared == s.kind or not FEAR[s.kind] or s.area == "the city" then return end      -- the city: nobody can say where
    local m, was = moods()[s.area], s.feared
    s.feared = s.kind
    local more = m and m.fear > 0 and not was and 10 or 0
    local fear = math.min(100, math.max(m and m.fear or 0, FEAR[s.kind]) + more)
    m = {fear = fear, falls = FALLS, kind = m and m.fear > FEAR[s.kind] and m.kind or s.kind}
    moods()[s.area] = m
    tell(s.area, m)
  end
  local function same(kind)                        -- the open ones of this kind within ten days
    local t = {}
    for _, s in ipairs(H.stories.list()) do if s.kind == kind and S.day() - s.day < SPAN and s.result ~= "caught" then t[#t + 1] = s end end
    return t
  end
  function C.series(s, due)                        -- the third of a kind gets a name, and each one after it stands under it
    if s.counted == s.kind or not P.names[s.kind] then return end
    s.counted = s.kind
    local x, t = series()[s.kind], same(s.kind)
    if #t < THREE and not x then return end
    if not x then
      local names, st = P.names[s.kind], H.st()
      st.named = (tonumber(st.named) or 0) + 1
      x = {name = names[st.named % #names + 1], n = #t}
      series()[s.kind] = x
      vh.log("news: a series, " .. x.name)
    else x.n = (tonumber(x.n) or THREE) + 1 end
    x.last = S.day()
    due(s, "series", {f = {n = x.n, name = x.name}})
  end
  function C.solved(s)                             -- somebody is caught: the area breathes out, and a series is over; answers its name
    local m, x = moods()[s.area], series()[s.kind]
    if m then
      m.fear, m.falls, m.calm = m.fear // 2, QUICK, S.day()
      tell(s.area, m)
    end
    if x and s.counted == s.kind then series()[s.kind] = nil return x.name end
  end
  function C.newDay(day, days)
    for area, m in pairs(moods()) do
      m.fear = math.max(0, m.fear - m.falls * days)
      if m.fear == 0 and not (m.calm and day - m.calm <= 3 and day >= m.calm) then moods()[area] = nil end
      tell(area, m)
    end
    for kind, x in pairs(series()) do if day - x.last >= SPAN or day < x.last then series()[kind] = nil end end
  end
  function C.minute() if on() then for area, m in pairs(moods()) do if m.fear > 0 then tell(area, m) end end end end
  function C.fear(area) local m = moods()[area] return on() and m and m.fear or 0 end

  -- ---------------------------------------------------------------- what people say
  local said = {}
  local function fact(name, value) if said[name] ~= value then said[name] = value vh.emit("talk_fact", {name = name, value = value}) end end
  function C.facts()
    if not S.me() then return end
    local m = on() and moods()[S.area()] or nil
    fact("area_afraid", m ~= nil and m.fear >= 30 and not m.calm)
    fact("area_calm", m ~= nil and m.calm ~= nil and S.day() - m.calm <= 3)
    fact("series_on", on() and next(series()) ~= nil or false)
  end
  function C.lines() vh.emit("talk_lines", {from = FROM, words = P.words, text = P.talk}) said = {} C.facts() end
  function C.forget() for area in pairs(moods()) do vh.emit("mood_of_area", {area = area, fear = 0, till = S.day()}) end end
  function C.stop()
    vh.emit("talk_lines", {from = FROM})
    for _, w in ipairs(P.words) do vh.emit("talk_fact", {name = w, value = false}) end
    C.forget()
  end
  return C
end
